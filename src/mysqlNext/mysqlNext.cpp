#include "mysqlNext.hpp"

mysqlConnect::mysqlConnect(const char *host, const int &port, const char *user, const char *password, const char *&ec) {
    ec = nullptr;

    conn.reset(mysql_init(nullptr));
    if (!conn) {
        ec = "mysql_init failed";
        return;
    }

    my_bool reconnect = 1;
    mysql_options(conn.get(), MYSQL_OPT_RECONNECT, &reconnect);

    if (!mysql_real_connect(conn.get(), host, user, password, nullptr, static_cast<unsigned int>(port), nullptr, 0)) {
        ec = mysql_error(conn.get());
        return;
    }
}


mysqlResult *mysqlConnect::mysqlExe(const std::string &query, const resultType returnType, const char *&ec) const {
    try {
        mysql_query(conn.get(), query.c_str());
        switch (returnType) {
            case resultType::JSON: {
                const auto result = new mysqlResult(resultType::JSON, conn.get());
                return result;
            }

            case resultType::YAML: {
                const auto result = new mysqlResult(resultType::YAML, conn.get());
                return result;
            }
        }
    } catch (std::exception &error) {
        ec = error.what();
    }
    return nullptr;
}

mysqlResult *mysqlConnect::mysqlExe(const mysqlPrepareQuery &query, resultType returnType, const char *&ec) {
    try {
        if (mysql_stmt_bind_param(query.stmt.get(), const_cast<MYSQL_BIND *>(query.binds.data()))) {
            throw std::runtime_error(mysql_stmt_error(query.stmt.get()));
        }
        if (mysql_stmt_execute(query.stmt.get())) {
            throw std::runtime_error(mysql_stmt_error(query.stmt.get()));
        }
        switch (returnType) {
            case resultType::JSON: {
                return new mysqlResult(resultType::JSON, query.stmt.get());
            }

            case resultType::YAML: {
                return new mysqlResult(resultType::YAML, query.stmt.get());
            }
        }
    } catch (std::exception &error) {
        ec = error.what();
    }
    return nullptr;
}

void mysqlConnect::mysqlSwitchDB(const char *db) const {
    if (mysql_select_db(conn.get(), db) != 0) {
        throw std::runtime_error(getMysqlError(conn.get()));
    }
}

void mysqlConnect::reconnect() {
    if (mariadb_reconnect(conn.get()) != 0) {
        const std::string message = getMysqlError(conn.get());
        conn.reset();
        throw std::runtime_error(message);
    }
}


mysqlPrepareQuery::mysqlPrepareQuery(const std::string &sql, const mysqlConnect &conn) {
    stmt.reset(mysql_stmt_init(conn.conn.get()));
    if (mysql_stmt_prepare(stmt.get(), sql.c_str(), sql.size())) {
        throw std::runtime_error(mysql_stmt_error(stmt.get()));
    }

    //获取占位符数量
    const unsigned int paramCount = mysql_stmt_param_count(stmt.get());
    binds.resize(paramCount);
    bindsValue.resize(paramCount);
}

void mysqlPrepareQuery::mysqlBindArgus(unsigned int bindIndex, const std::string &argus) {
    //存储绑定参数值 防止argus销毁
    bindsValue[bindIndex] = argus;

    binds[bindIndex].buffer_type = MYSQL_TYPE_STRING;
    binds[bindIndex].buffer = bindsValue[bindIndex].data();
    binds[bindIndex].buffer_length = bindsValue[bindIndex].size();
}

void mysqlPipeLine::doPipeLine(mysqlConnect &conn, const resultType type) {
    results.clear();
    results.reserve(sqlDeque.size());

    try {
        for (const auto &sql: sqlDeque) {
            if (mysql_send_query(&*conn, sql.c_str(), sql.size()) != 0) {
                throw std::runtime_error(getMysqlError(&*conn));
            }
        }
        const auto cnt = sqlDeque.size();

        for (size_t i = 0; i < cnt; ++i) {
            if (mysql_read_query_result(&*conn) != 0) {
                throw std::runtime_error(getMysqlError(&*conn));
            }
            if (MYSQL_RES *res = mysql_store_result(&*conn)) {
                results.emplace_back(std::make_unique<mysqlResult>(type, res));
            } else if (mysql_field_count(&*conn) == 0) {
                //没有结果集的语句也占位，保持 results 下标和 sqlDeque 一致
                results.emplace_back(nullptr);
            } else {
                throw std::runtime_error(getMysqlError(&*conn));
            }
        }
    } catch (...) {
        results.clear();
        //连接里可能还有没读完的响应，先重连；重连失败会抛异常并丢弃连接
        conn.reconnect();
        throw;
    }
}

mysqlResult *mysqlPipeLine::getResult(const unsigned int index) {
    return results.at(index).get();
}
