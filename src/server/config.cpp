#include "config.h"
#include "json.hpp"
#include <fstream>
#include <iostream>
#include <exception>

using json = nlohmann::json;

namespace {
ServerConfig m_config;
}

bool loadServerConfig(const std::string& path)
{
    std::ifstream in(path);
    if(!in)
    {
        std::cout << "cannot open config file: " << path << std::endl;
        return false;
    }

    try
    {
        json js;
        in >> js;

        const auto& m = js.at("mysql");
        m_config.mysql.host = m.at("host").get<std::string>();
        m_config.mysql.port = m.value("port", 3306);
        m_config.mysql.user = m.at("user").get<std::string>();
        m_config.mysql.password = m.at("password").get<std::string>();
        m_config.mysql.dbname = m.at("database").get<std::string>();

        const auto& r = js.at("redis");
        m_config.redis.host = r.at("host").get<std::string>();
        m_config.redis.port = r.value("port", 6379);

        return true;
    }
    catch(const std::exception& e)
    {
        std::cout << "load config failed: " << e.what() << std::endl;
        return false;
    }
}

const ServerConfig& getServerConfig()
{
    return m_config;
}