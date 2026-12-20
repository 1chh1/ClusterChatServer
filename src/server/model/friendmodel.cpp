#include "friendmodel.h"
#include "db.h"
#include <cstdio>
#include <cstdlib>
using namespace std;

bool friendmodel::insert(int userid, int friendid)
{
    // 只插入单向一行
    // 同意好友申请时会由 friendrequestmodel::acceptRequest 同时插入双向两行
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "insert into friend values(%d, %d)", userid, friendid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

bool friendmodel::remove(int userid, int friendid)
{
    // 删除时两个方向都删
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "delete from friend where (userid = %d and friendid = %d) or (userid = %d and friendid = %d)", userid, friendid, friendid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        // 返回值只表示 SQL 是否执行成功，不区分是否真的删除了行
        return mysql.update(sql);
    }
    return false;
}

bool friendmodel::isFriend(int userid, int friendid)
{
    // 对两个方向都查
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "select 1 from friend where (userid = %d and friendid = %d) or (userid = %d and friendid = %d)", userid, friendid, friendid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            bool found = (row != nullptr);
            mysql_free_result(res); // 必须释放结果集
            return found;
        }
    }
    return false;
}

vector<user> friendmodel::query(int userid)
{
    // 通过 friend 表关联 user 表，取出好友的 id / name / state
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "select a.id, a.name, a.state from user a " 
                               "inner join friend b on b.friendid = a.id where b.userid = %d", userid);

    vector<user> vec;
    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row;
            while((row = mysql_fetch_row(res)) != nullptr)
            {
                user usr;
                usr.setid(atoi(row[0]));
                usr.setname(row[1]);
                usr.setstate(row[2]);
                vec.push_back(usr);
            }
            mysql_free_result(res);
        }
        return vec;
    }
    return vec;
}
