#include "grouprequestmodel.h"
#include "db.h"
#include <cstdio>
#include <cstdlib>
using namespace std;

bool grouprequestmodel::createOrReset(int groupid, int userid)
{
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "insert into group_request(groupid, userid, status) values(%d, %d, 'pending') "
             "on duplicate key update status = 'pending', createtime = current_timestamp", groupid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

bool grouprequestmodel::existsPending(int groupid, int userid)
{
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "select 1 from group_request where groupid = %d and userid = %d and status = 'pending'", groupid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            bool found = (row != nullptr);
            mysql_free_result(res);
            return found;
        }
    }
    return false;
}

bool grouprequestmodel::updateStatus(int groupid, int userid, const string& status)
{
    // 只更新仍为 pending 的记录
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "update group_request set status = '%s' "
             "where groupid = %d and userid = %d and status = 'pending'", status.c_str(), groupid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

vector<grouprequestinfo> grouprequestmodel::queryPendingForCreator(int creatorid)
{
    // 登录时使用：查出"我作为群主的那些群"里所有的待处理入群申请
    // 同时关联 allgroup 和 user，把群名、申请人名字一并取出，便于客户端直接展示
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql),
             "select gr.groupid, g.groupname, gr.userid, u.name "
             "from group_request gr "
             "join allgroup g on g.id = gr.groupid "
             "join user u on u.id = gr.userid "
             "where gr.status = 'pending' "
             "and gr.groupid in (select groupid from groupuser "
             "where userid = %d and grouprole = 'creator')", creatorid);

    vector<grouprequestinfo> vec;
    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row;
            while((row = mysql_fetch_row(res)) != nullptr)
            {
                grouprequestinfo info(atoi(row[0]), row[1], atoi(row[2]), row[3]);
                vec.push_back(info);
            }
            mysql_free_result(res);
        }
    }
    return vec;
}

bool grouprequestmodel::acceptRequest(int groupid, int userid)
{
    // 同意入群：申请状态改为 accepted，同时把用户写入 groupuser（角色为普通成员 normal）
    char updateSql[512] = {0};
    snprintf(updateSql, sizeof(updateSql),
             "update group_request set status = 'accepted' "
             "where groupid = %d and userid = %d and status = 'pending'", groupid, userid);

    char insertSql[512] = {0};
    snprintf(insertSql, sizeof(insertSql), "insert ignore into groupuser(groupid, userid, grouprole) values(%d, %d, 'normal')", groupid, userid);

    MySQL mysql;
    if(!mysql.connect())
    {
        return false;
    }
    // 事务保证"改申请状态"和"写入群成员"要么都成功、要么都回滚
    if(!mysql.update("start transaction"))
    {
        return false;
    }

    bool ok = mysql.update(updateSql) && mysql.update(insertSql);
    if(ok)
    {
        return mysql.update("commit");
    }
    mysql.update("rollback");
    return false;
}
