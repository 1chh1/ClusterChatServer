#include "usermodel.h"
#include "db.h"
#include <iostream>
using namespace std;

bool usermodel::insert(user& usr)
{
    // 组装 sql 语句
    char sql[1024] = {0};
    snprintf(sql, 1024, "insert into user(name, password, state) values('%s', '%s', '%s')", usr.getname().c_str(), usr.getpwd().c_str(), usr.getstate().c_str());

    MySQL mysql;
    if(mysql.connect())
    {
        if(mysql.update(sql))
        {
            // 获取插入成功的用户数据生成的主键 id
            usr.setid(mysql_insert_id(mysql.getConnection()));
            return true;
        }
    }
    return false;
}

user usermodel::query(int id)
{
    char sql[1024] = {0};
    snprintf(sql, 1024, "select * from user where id = %d", id);

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            if(row != nullptr)
            {
                // 字段顺序由 user 表的列顺序决定：id、name、password、state
                user usr;
                usr.setid(atoi(row[0]));
                usr.setname(row[1]);
                usr.setpwd(row[2]);
                usr.setstate(row[3]);
                mysql_free_result(res);
                return usr;
            }
        }
    }
    // 查不到或数据库出错时返回默认 user（id = -1）
    return user();
}

bool usermodel::updateState(user usr)
{
    char sql[1024] = {0};
    snprintf(sql, 1024, "update user set state = '%s' where id = %d", usr.getstate().c_str(), usr.getid());

    MySQL mysql;
    if(mysql.connect())
    {
        if(mysql.update(sql))
        {
            return true;
        }
    }
    return false;
}

void usermodel::resetState()
{
    // 服务端退出前调用：把所有处于 online 的用户统一置回 offline
    char sql[1024] = {0};
    snprintf(sql, 1024, "update user set state = 'offline' where state = 'online'");

    MySQL mysql;
    if(mysql.connect())
    {
        mysql.update(sql);
    }
}
