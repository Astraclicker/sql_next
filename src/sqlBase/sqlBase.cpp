#include "sqlBase.hpp"

mysqlResult::mysqlResult(const resultType type, MYSQL *conn) : type(type) {
    //获取查询结果
    MYSQL_RES *res = mysql_store_result(conn);

    //获取查询到的条目数量
    const unsigned int n = mysql_num_fields(res);

    //获取条目
    const MYSQL_FIELD *fields = mysql_fetch_fields(res);

    //数据结构体
    MYSQL_ROW row;

    //根据希望的数据类型构造不同的返回类型
    switch (type) {
        case resultType::JSON: {
            resultJson = std::make_unique<nlohmann::json>();
            while ((row = mysql_fetch_row(res))) {
                for (unsigned int i = 0; i < n; ++i) {
                    (*resultJson)[fields[i].name].push_back(row[i] ? row[i] : "nullptr");
                }
            }
            break;
        }
        case resultType::YAML: {
            resultYaml = std::make_unique<YAML::Node>();
            while ((row = mysql_fetch_row(res))) {
                for (unsigned int i = 0; i < n; ++i) {
                    (*resultYaml)[std::string(fields[i].name)].push_back(row[i] ? row[i] : "null");
                }
            }
            break;
        }
    }

    mysql_free_result(res);
}

mysqlResult::mysqlResult(const resultType type, MYSQL_STMT *stmt) : type(type) {
    //获取查询结果
    mysql_stmt_store_result(stmt);
    MYSQL_RES *res = mysql_stmt_result_metadata(stmt);

    //获取查询到的条目数量
    const unsigned int n = mysql_num_fields(res);

    //获取条目
    const MYSQL_FIELD *fields = mysql_fetch_fields(res);

    std::vector<MYSQL_BIND> binds(n);
    std::vector<unsigned long> lengths(n, 0);
    std::vector<my_bool> nulls(n, 0);
    std::vector<my_bool> errors(n, 0);

    for (unsigned int i = 0; i < n; ++i) {
        binds[i].buffer_type = MYSQL_TYPE_STRING;
        binds[i].buffer = nullptr;
        binds[i].buffer_length = 0;
        binds[i].length = &lengths[i];
        binds[i].is_null = &nulls[i];
        binds[i].error = &errors[i];
    }
    mysql_stmt_bind_result(stmt, binds.data());

    //根据希望的数据类型构造不同的返回类型
    switch (type) {
        case resultType::JSON: {
            resultJson = std::make_unique<nlohmann::json>();
            break;
        }
        case resultType::YAML: {
            resultYaml = std::make_unique<YAML::Node>();
            break;
        }
    }

    int status;
    while ((status = mysql_stmt_fetch(stmt)) == 0 || status == MYSQL_DATA_TRUNCATED) {
        for (unsigned int i = 0; i < n; ++i) {
            std::string value;
            if (nulls[i]) {
                value = type == resultType::JSON ? "nullptr" : "null";
            } else if (lengths[i] > 0) {
                value.resize(lengths[i]);
                MYSQL_BIND column{};
                column.buffer_type = MYSQL_TYPE_STRING;
                column.buffer = value.data();
                column.buffer_length = value.size();
                column.length = &lengths[i];
                mysql_stmt_fetch_column(stmt, &column, i, 0);
            }

            switch (type) {
                case resultType::JSON: {
                    (*resultJson)[fields[i].name].push_back(value);
                    break;
                }
                case resultType::YAML: {
                    (*resultYaml)[std::string(fields[i].name)].push_back(value);
                    break;
                }
            }
        }
    }

    mysql_free_result(res);
}

mysqlResult::mysqlResult(const resultType type, MYSQL_RES *res) : type(type) {
    //获取查询到的条目数量
    const unsigned int n = mysql_num_fields(res);

    //获取条目
    const MYSQL_FIELD *fields = mysql_fetch_fields(res);

    //数据结构体
    MYSQL_ROW row;

    //根据希望的数据类型构造不同的返回类型
    switch (type) {
        case resultType::JSON: {
            resultJson = std::make_unique<nlohmann::json>();
            while ((row = mysql_fetch_row(res))) {
                for (unsigned int i = 0; i < n; ++i) {
                    (*resultJson)[fields[i].name].push_back(row[i] ? row[i] : "nullptr");
                }
            }
            break;
        }
        case resultType::YAML: {
            resultYaml = std::make_unique<YAML::Node>();
            while ((row = mysql_fetch_row(res))) {
                for (unsigned int i = 0; i < n; ++i) {
                    (*resultYaml)[std::string(fields[i].name)].push_back(row[i] ? row[i] : "null");
                }
            }
            break;
        }
    }

    mysql_free_result(res);
}

std::vector<std::string> mysqlResult::get(const std::string &field) const {
    std::vector<std::string> result;

    switch (type) {
        case resultType::JSON: {
            if (!resultJson || !resultJson->contains(field)) {
                break;
            }
            const nlohmann::json &values = (*resultJson)[field];
            if (!values.is_array()) {
                break;
            }
            result.reserve(values.size());
            for (const nlohmann::json &value: values) {
                result.push_back(value.is_string() ? value.get<std::string>() : value.dump());
            }
            break;
        }
        case resultType::YAML: {
            if (!resultYaml || !resultYaml->IsMap()) {
                break;
            }
            const YAML::Node values = (*resultYaml)[field];
            if (!values || !values.IsSequence()) {
                break;
            }
            result.reserve(values.size());
            for (const YAML::Node &value: values) {
                result.push_back(value.IsNull() ? "null" : value.as<std::string>());
            }
            break;
        }
    }

    return result;
}

std::string mysqlResult::getRaw() const {
    switch (type) {
        case resultType::JSON: {
            return resultJson->dump(4);
        }
        case resultType::YAML: {
            return Dump(*resultYaml);
        }
    }
    return {};
}
