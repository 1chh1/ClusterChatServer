#include "offlinemessagemodel.h"
#include "db.h"

void offlinemessagemodel::insert(int userid, string msg)
{
    // 离线消息以完整 JSON 字符串保存
    char sql[1024] = {0};
    snprintf(sql, 1024, "insert into offlinemessage(userid, message) values('%d', '%s')", userid, msg.c_str());

    MySQL mysql;
    if(mysql.connect())
    {
        mysql.update(sql);
    }
}

void offlinemessagemodel::remove(int userid)
{
    // 用户登录并取走离线消息后，删除该用户的全部离线消息
    char sql[1024] = {0};
    snprintf(sql, 1024, "delete from offlinemessage where userid = %d", userid);

    MySQL mysql;
    if(mysql.connect())
    {
        mysql.update(sql);
    }
}

vector<string> offlinemessagemodel::query(int userid)
{
    char sql[1024] = {0};
    snprintf(sql, 1024, "select message from offlinemessage where userid = %d", userid);

    vector<string> vec;
    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            // 把 userid 用户所有的离线消息放入 vec 中返回
            MYSQL_ROW row;
            while((row = mysql_fetch_row(res)) != nullptr)
            {
                vec.push_back(row[0]);
            }
            mysql_free_result(res);
            return vec;
        }
    }
    return vec;
}
