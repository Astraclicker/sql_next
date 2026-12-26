#pragma once

#include <memory>
#include <mysql.h>
#include <string>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <sqlBase/sqlBase.hpp>

class mysqlConnect;

//mysql准备语句
class mysqlPrepareQuery {
public:
    /**
     * @brief sql准备语句构造函数
     * @param sql sql准备语句
     * @param conn mysql接口
     */
    mysqlPrepareQuery(const std::string &sql, const mysqlConnect &conn);

    /**
     * @brief 给mysqlPrepareQuery对象绑定参数
     * @param bindIndex 绑定编号
     * @param argus 绑定参数
     */
    void mysqlBindArgus(unsigned int bindIndex, const std::string &argus);


    //指定mysql准备语句删除器
    struct StmtDeleter {
        void operator()(MYSQL_STMT *p) const noexcept {
            if (p) mysql_stmt_close(p);
        }
    };

    //mysql绑定对象数组
    std::vector<MYSQL_BIND> binds;

    //mysql绑定值数组
    std::vector<std::string> bindsValue;

    //mysql准备
    std::unique_ptr<MYSQL_STMT, StmtDeleter> stmt;
};


// mysql基础连接类
class mysqlConnect {
    friend class mysqlPrepareQuery;

public:
    /**
    * @brief 构造函数
    * @param host mysql服务器地址
    * @param port mysql监听端口
    * @param user mysql用户名
    * @param password mysql密码
    * @param ec 错误代码
    */
    mysqlConnect(
        const char *host,
        const int &port,
        const char *user,
        const char *password,
        const char *&ec
    );

    /**
    * @brief 执行常规sql语句
    * @param query sql语句
    * @param returnType 结果返回格式(json/yaml)
    * @param ec 错误代码
    */
    mysqlResult *mysqlExe(const std::string &query, resultType returnType, const char *&ec) const;

    /**
     * @brief 执行常规sql语句
     * @param query sql准备语句
     * @param returnType 结果返回格式(json/yaml)
     * @param ec 错误代码
     */
    static mysqlResult *mysqlExe(const mysqlPrepareQuery &query, resultType returnType, const char *&ec);

    /**
     * @brief 切换使用的数据库
     * @param db 数据库名
     */
    void mysqlSwitchDB(const char *db) const;

    /**
     * @brief 重新连接，失败时关闭连接并抛异常
     */
    void reconnect();


    MYSQL *operator->() const {
        return conn.get();
    }

    MYSQL &operator *() const {
        return *conn;
    }

protected:
    //指定mysql连接删除器
    struct mysqlDeleter {
        void operator()(MYSQL *p) const noexcept {
            if (p) mysql_close(p);
        }
    };

    //mysql连接
    std::unique_ptr<MYSQL, mysqlDeleter> conn;
};

//连接池中连接
struct mysqlPoolConn {
    std::unique_ptr<mysqlConnect> conn;
    //连接创建时间
    std::chrono::steady_clock::time_point idleSince;
};

//连接池向前声明
class mysqlConnPool;

//mysql连接租约
class mysqlConnLease {
public:
    /**
     * @brief mysql连接租约构造函数
     * @param _conn
     * @param _poll
     */
    mysqlConnLease(std::unique_ptr<mysqlConnect> _conn, mysqlConnPool &_poll) : pool(_poll),
        conn(std::move(_conn)) {
    }

    //禁用拷贝
    mysqlConnLease(const mysqlConnLease &) = delete;

    mysqlConnLease &operator =(const mysqlConnLease &) = delete;

    //禁用默认构造
    mysqlConnLease() = delete;

    //重载移动构造
    mysqlConnLease(mysqlConnLease &&other) noexcept : pool(other.pool), conn(std::move(other.conn)) {
    }

    //返回mysql接口
    mysqlConnect *operator->() const {
        return conn.get();
    }

    mysqlConnect &operator*() const {
        return *conn;
    }

    //判空逻辑
    explicit operator bool() const {
        return conn != nullptr;
    }

private:
    //连接池接口
    mysqlConnPool &pool;

    //实际mysql连接
    std::unique_ptr<mysqlConnect> conn;
};


//mysql连接池
class mysqlConnPool {
public:
    /**
     * @brief 获取连接池接口
     * @return 连接池引用
     */
    static mysqlConnPool &instance() {
        static auto *pool = new mysqlConnPool;
        return *pool;
    }

    /**
     * @brief 初始化连接池
     * @param _host mysql host
     * @param _port mysql port
     * @param _userName mysql 用户名
     * @param _password mysql 密码
     * @param _minConnectNums 最小连接数
     * @param _maxConnectNums 最大连接数
     * @param ec 错误代码
     * @param callbackSuccess 执行成功回调函数
     */
    template<typename callbackFunc>
    static void initMySQLConnPoll(
        const char *_host,
        unsigned int _port,
        const char *_userName,
        const char *_password,
        unsigned long long _minConnectNums,
        unsigned long long _maxConnectNums,
        const char *&ec,
        callbackFunc &&callbackSuccess
    ) {
        instance()._initMySQLConnPoll(
            _host,
            _port,
            _userName,
            _password,
            _minConnectNums,
            _maxConnectNums,
            ec,
            callbackSuccess
        );
    }

    /**
     * @brief 获取连接租约
     * @param ec 错误代码
     * @param timeoutMs 获取连接租约超时限制
     * @param callbackSuccess 成功回调函数
     * @return mysql连接租约
     */
    template<typename callbackFunc>
    static mysqlConnLease acquire(
        const char *&ec,
        const std::chrono::milliseconds timeoutMs,
        callbackFunc &&callbackSuccess
    ) {
        return instance()._acquire(ec, timeoutMs, callbackSuccess);
    }

    /**
     * @brief 归还连接
     * @param conn mysql连接
     */
    void release(std::unique_ptr<mysqlConnect> conn) {
        if (conn == nullptr) {
            return;
        }
        std::unique_lock lock(mtx);
        connectQueue.push_back({std::move(conn), std::chrono::steady_clock::now()});
        lock.unlock();
        --currentConnectNums;
        cv.notify_one();
    }

private:
    //锁
    std::mutex mtx;

    //唤醒休眠接口
    std::condition_variable cv;

    //存放连接的队列
    std::deque<mysqlPoolConn> connectQueue;

    //构造标志
    std::atomic<bool> initialized = false;

    //最小连接数
    unsigned int minConnectNums = 4;

    //最大连接数
    unsigned int maxConnectNums = 1024;

    //当前连接数(占用)
    std::atomic<unsigned int> currentConnectNums = 0;

    //连接池中连接需重新ping的最小时间
    std::chrono::seconds idlePingThreshold{30};

    //MySQL连接参数
    const char *host = "localhost";
    unsigned int port = 3306;
    const char *userName = "root";
    const char *password = "root";

    //连接租约
    friend class mysqlConnLease;

    //构造函数
    mysqlConnPool() = default;

    //初始化连接池
    template<typename callbackFunc>
    void _initMySQLConnPoll(
        const char *_host,
        unsigned int _port,
        const char *_userName,
        const char *_password,
        unsigned long long _minConnectNums,
        unsigned long long _maxConnectNums,
        const char *&ec,
        callbackFunc &&callbackSuccess
    ) {
        ec = nullptr;
        if (!initialized) {
            this->host = _host;
            this->port = _port;
            this->userName = _userName;
            this->password = _password;
            this->minConnectNums = _minConnectNums;
            this->maxConnectNums = _maxConnectNums;

            for (auto i = 0; i < _minConnectNums; ++i) {
                auto conn = std::make_unique<mysqlConnect>(_host, _port, _userName, _password, ec);
                if (ec) {
                    return;
                }
                connectQueue.push_back({std::move(conn), std::chrono::steady_clock::now()});
            }
            initialized = true;
            callbackSuccess();
        } else {
            ec = "mysql poll has been initialized";
        }
    }

    //获取连接池中的一条连接
    template<typename callbackFunc>
    mysqlConnLease _acquire(
        const char *&ec,
        const std::chrono::milliseconds timeoutMs,
        callbackFunc &&callbackSuccess
    ) {
        ec = nullptr;
        const auto ddl = std::chrono::steady_clock::now() + timeoutMs;
        std::unique_lock lock(mtx);
        //连接池中有无空闲连接
        while (connectQueue.empty()) {
            //创建的连接数是否超出上限
            if (currentConnectNums < maxConnectNums) {
                //创建连接并分配租约
                ++currentConnectNums;
                //创建连接期间开锁
                lock.unlock();
                auto conn = std::make_unique<mysqlConnect>(host, port, userName, password, ec);
                if (ec != nullptr) {
                    --currentConnectNums;
                    return {nullptr, *this};
                }
                callbackSuccess();
                return {std::move(conn), *this};
            }
            //等待时间超时
            if (cv.wait_until(lock, ddl) == std::cv_status::timeout) {
                lock.unlock();
                ec = "acquire connection timeout";
                return {nullptr, *this};
            }
        }

        //从连接池中取出一条连接
        auto item = std::move(connectQueue.front());
        connectQueue.pop_front();

        //解锁,防止下面的网络IO占用导致阻塞
        lock.unlock();

        //连接池中的连接创建时间超过上限且与mysql连接失效
        if (std::chrono::steady_clock::now() - item.idleSince >= idlePingThreshold && mysql_ping(&**item.conn) != 0) {
            //创建新连接
            item.conn = std::make_unique<mysqlConnect>(host, port, userName, password, ec);
            if (ec != nullptr) {
                return {nullptr, *this};
            }
        }
        //更新连接活跃时间
        item.idleSince = std::chrono::steady_clock::now();
        ++currentConnectNums;
        callbackSuccess();
        return {std::move(item.conn), *this};
    }
};

//mysql管道
class mysqlPipeLine {
public:
    //构造函数
    mysqlPipeLine() = default;

    //将事务加入管道
    void pushBack(const std::string &sql) {
        sqlDeque.push_back(sql);
    }

    void pushFront(const std::string &sql) {
        sqlDeque.push_front(sql);
    }

    //执行
    void doPipeLine(mysqlConnect &conn, resultType type);

    //获取结果，无结果集的语句返回 nullptr
    mysqlResult *getResult(unsigned int index);

private:
    std::deque<std::string> sqlDeque;

    std::vector<std::unique_ptr<mysqlResult> > results;
};
