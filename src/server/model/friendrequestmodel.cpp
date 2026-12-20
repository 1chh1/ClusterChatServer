#include "friendrequestmodel.h"
#include "db.h"
#include <cstdio>
#include <cstdlib>
using namespace std;

bool friendrequestmodel::createOrReset(int fromid, int toid)
{
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "insert into friend_request(fromid, toid, status) values(%d, %d, 'pending') "
             "on duplicate key update status = 'pending', createtime = current_timestamp", fromid, toid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

bool friendrequestmodel::existsPending(int fromid, int toid)
{
    // 只关心"是否有一条待处理申请"
    char sql[512] = {0};
    snprintf(sql, sizeof(sql), "select 1 from friend_request where fromid = %d and toid = %d and status = 'pending'", fromid, toid);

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

vector<user> friendrequestmodel::queryPendingTo(int toid)
{
    // 登录时使用：查出所有发给 toid 且仍待处理的申请，并带上申请人的 id / name / state
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "select u.id, u.name, u.state from user u "
             "join friend_request fr on fr.fromid = u.id "
             "where fr.toid = %d and fr.status = 'pending'", toid);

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
    }
    return vec;
}

bool friendrequestmodel::updateStatus(int fromid, int toid, const string& status)
{
    // 只更新仍为 pending 的记录，避免重复处理已结束的申请
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "update friend_request set status = '%s' "
             "where fromid = %d and toid = %d and status = 'pending'", status.c_str(), fromid, toid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

bool friendrequestmodel::acceptRequest(int fromid, int toid)
{
    // 同意申请：两个方向的 pending 申请都置为 accepted
    char updateSql[512] = {0};
    snprintf(updateSql, sizeof(updateSql),
             "update friend_request set status = 'accepted' "
             "where ((fromid = %d and toid = %d) or (fromid = %d and toid = %d)) "
             "and status = 'pending'", fromid, toid, toid, fromid);

    // 同时写入双向好友关系
    char insertSql[512] = {0};
    snprintf(insertSql, sizeof(insertSql), "insert ignore into friend(userid, friendid) values(%d, %d), (%d, %d)", fromid, toid, toid, fromid);

    MySQL mysql;
    if(!mysql.connect())
    {
        return false;
    }
    // 同一条连接上的 START TRANSACTION / COMMIT / ROLLBACK 构成一个事务
    // 保证"改申请状态"和"写好友关系"要么都成功，要么都回滚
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

bool friendrequestmodel::removeBetween(int userid, int friendid)
{
    // 删除好友时清理两人之间两个方向的所有申请记录，避免以后重新申请时状态混乱
    char sql[512] = {0};
    snprintf(sql, sizeof(sql),
             "delete from friend_request "
             "where (fromid = %d and toid = %d) or (fromid = %d and toid = %d)", userid, friendid, friendid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}
