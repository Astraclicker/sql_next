#pragma once

#include <sqlite3.h>
#include <hiredis.h>
#include <mysql.h>

#include <json.hpp>
#include <yaml-cpp/yaml.h>

//查询语句返回的包装格式
enum class resultType {
    JSON,
    YAML
};

//返回mysql错误信息
static std::string getMysqlError(MYSQL *conn) {
    std::string ec{};
    ec += "errno=";
    ec += std::to_string(mysql_errno(conn));
    ec += "sqlstate=";
    ec += mysql_sqlstate(conn);
    ec += "error=";
    ec += mysql_error(conn);
    return ec;
}

//mysql查询执行后的返回结果
class mysqlResult {
public:
    mysqlResult(resultType, MYSQL *);

    mysqlResult(resultType, MYSQL_STMT *);

    mysqlResult(resultType, MYSQL_RES *);

    [[nodiscard]] std::vector<std::string> get(const std::string &) const;

    [[nodiscard]] std::string getRaw() const;

    ~mysqlResult() = default;

    mysqlResult(const mysqlResult &) = delete;

    mysqlResult &operator=(const mysqlResult &) = delete;

    mysqlResult(mysqlResult &&) noexcept = default;

    mysqlResult &operator=(mysqlResult &&) noexcept = default;

private:
    resultType type;

    std::unique_ptr<nlohmann::json> resultJson;
    std::unique_ptr<YAML::Node> resultYaml;
};
