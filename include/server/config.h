#pragma once

#include <string>

struct MySQLConfig {
    std::string host;
    int port = 3306;
    std::string user;
    std::string password;
    std::string dbname;
};

struct RedisConfig {
    std::string host;
    int port = 6379;
};

struct ServerConfig {
    MySQLConfig mysql;
    RedisConfig redis;
};

// 读取配置文件
// 失败时返回 false 并打印原因
bool loadServerConfig(const std::string& path);

// 返回加载后的配置
// main 里必须先 load 成功才能调用
const ServerConfig& getServerConfig();