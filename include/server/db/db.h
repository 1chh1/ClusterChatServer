#pragma once

// 对 MySQL C API 的简单 RAII 封装
// 本类不是线程安全的，每个线程 / 每次操作应使用独立的对象

#include <mysql/mysql.h>
#include <string>
using namespace std;

class MySQL{
public:
    // 初始化数据库连接
    MySQL();

    // 释放数据库连接资源
    ~MySQL();

    // 连接数据库
    bool connect();

    // 更新操作
    bool update(string sql);

    // 查询操作
    MYSQL_RES* query(string sql);

    // 获取连接
    MYSQL* getConnection();

private:
    MYSQL* m_conn; // 底层连接句柄
};
