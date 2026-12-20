// MySQL 连接封装的实现：初始化 / 连接 / 查询 / 更新 / 释放

#include "db.h"
#include "config.h"
#include <muduo/base/Logging.h>

MySQL::MySQL()
{
    m_conn = mysql_init(nullptr);
}

MySQL::~MySQL()
{
    if(m_conn != nullptr)
    {
        mysql_close(m_conn);
    }
}

bool MySQL::connect()
{
    // 参数依次为：主机、用户、密码、数据库、端口、unix socket、客户端标志
    // 返回值失败时为 nullptr（mysql_real_connect 失败也会把 m_conn 用于错误信息）
    const auto& c = getServerConfig().mysql;
    MYSQL* p = mysql_real_connect(m_conn, c.host.c_str(), c.user.c_str(), c.password.c_str(), c.dbname.c_str(), c.port, nullptr, 0);
    if(p == nullptr)
    {
        LOG_ERROR << "MySQL connect false : " << mysql_error(m_conn);
        return false;
    }
    // 统一使用 utf8mb4，保证中文和 emoji 等字符正确存取
    mysql_set_character_set(m_conn, "utf8mb4");
    return true;
}

bool MySQL::update(string sql)
{
    if(mysql_query(m_conn, sql.c_str()))
    {
        LOG_INFO << __FILE__ << " : " << __LINE__ << " : " << sql << " update false";
        return false;
    }
    return true;
}

MYSQL_RES* MySQL::query(string sql)
{
    if(mysql_query(m_conn, sql.c_str()))
    {
        LOG_INFO << __FILE__ << " : " << __LINE__ << " : " << sql << " select false";
        return nullptr;
    }
    // store_result：一次性把结果集拉到客户端内存，连接随后可继续执行其它语句
    // 调用方负责在使用后 mysql_free_result
    return mysql_store_result(m_conn);
}

MYSQL* MySQL::getConnection()
{
    return m_conn;
}
