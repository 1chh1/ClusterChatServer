#include "groupmodel.h"
#include "db.h"
#include <cstdio>
#include <cstdlib>
using namespace std;

bool groupmodel::createGroup(group& grp)
{
    // 插入群信息，成功后把数据库生成的自增 id 回填到 grp 对象中
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), "insert into allgroup(groupname, groupdesc) values('%s', '%s')", grp.getname().c_str(), grp.getdesc().c_str());

    MySQL mysql;
    if(mysql.connect())
    {
        if(mysql.update(sql))
        {
            grp.setid(mysql_insert_id(mysql.getConnection()));
            return true;
        }
    }

    return false;
}

void groupmodel::addGroup(int userid, int groupid, string role)
{
    // 插入群成员记录
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), "insert ignore into groupuser(groupid, userid, grouprole) values(%d, %d, '%s')", groupid, userid, role.c_str());

    MySQL mysql;
    if(mysql.connect())
    {
        mysql.update(sql);
    }
}

vector<group> groupmodel::queryGroups(int userid)
{
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql),
             "select a.id, a.groupname, a.groupdesc from allgroup a "
             "inner join groupuser b on a.id = b.groupid where b.userid = %d", userid);

    vector<group> groupVec;

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row;
            while((row = mysql_fetch_row(res)) != nullptr)
            {
                group grp;
                grp.setid(atoi(row[0]));
                grp.setname(row[1]);
                grp.setdesc(row[2]);
                groupVec.push_back(grp);
            }
            mysql_free_result(res);
        }

        // 查询群组用户信息
        for(group& grp : groupVec)
        {
            snprintf(sql, sizeof(sql),
                     "select a.id, a.name, a.state, b.grouprole from user a "
                     "inner join groupuser b on b.userid = a.id where b.groupid = %d", grp.getid());

            MYSQL_RES* res = mysql.query(sql);
            if(res != nullptr)
            {
                MYSQL_ROW row;
                while((row = mysql_fetch_row(res)) != nullptr)
                {
                    groupuser usr;
                    usr.setid(atoi(row[0]));
                    usr.setname(row[1]);
                    usr.setstate(row[2]);
                    usr.setRole(row[3]);
                    grp.getusers().push_back(usr);
                }
                mysql_free_result(res);
            }
        }
    }
    return groupVec;
}

vector<int> groupmodel::queryGroupUsers(int userid, int groupid)
{
    // 查群成员 id 列表，并排除发送者本人
    char sql[1024] = {0};
    snprintf(sql, sizeof(sql), "select userid from groupuser where groupid = %d and userid != %d", groupid, userid);

    vector<int> idVec;
    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row;
            while((row = mysql_fetch_row(res)) != nullptr)
            {
                idVec.push_back(atoi(row[0]));
            }
            mysql_free_result(res);
        }
    }
    return idVec;
}

bool groupmodel::exists(int groupid)
{
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "select 1 from allgroup where id = %d", groupid);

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

bool groupmodel::isMember(int userid, int groupid)
{
    // 只要 groupuser 中有这条记录，就说明已经是群成员（不区分角色）
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "select 1 from groupuser where groupid = %d and userid = %d", groupid, userid);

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

bool groupmodel::isCreator(int userid, int groupid)
{
    // 群主权限判断：只有 grouprole = 'creator' 的用户可以审批入群申请
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "select 1 from groupuser where groupid = %d and userid = %d and grouprole = 'creator'", groupid, userid);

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

int groupmodel::queryCreator(int groupid)
{
    // 用于给群主推送"有人申请入群"的通知
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "select userid from groupuser where groupid = %d and grouprole = 'creator' limit 1", groupid);

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            int id = -1;
            if(row != nullptr)
            {
                id = atoi(row[0]);
            }
            mysql_free_result(res);
            return id;
        }
    }
    return -1;
}

bool groupmodel::queryGroup(int groupid, group& grp)
{
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "select id, groupname, groupdesc from allgroup where id = %d", groupid);

    MySQL mysql;
    if(mysql.connect())
    {
        MYSQL_RES* res = mysql.query(sql);
        if(res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            bool found = (row != nullptr);
            if(found)
            {
                grp.setid(atoi(row[0]));
                grp.setname(row[1]);
                grp.setdesc(row[2]);
            }
            mysql_free_result(res);
            return found;
        }
    }
    return false;
}

// 移除一个群成员
bool groupmodel::removeMember(int userid, int groupid)
{
    char sql[256] = {0};
    snprintf(sql, sizeof(sql), "delete from groupuser where groupid = %d and userid = %d", groupid, userid);

    MySQL mysql;
    if(mysql.connect())
    {
        return mysql.update(sql);
    }
    return false;
}

// 解散群
bool groupmodel::dissolveGroup(int groupid)
{
    char requestSql[256] = {0};
    snprintf(requestSql, sizeof(requestSql), "delete from group_request where groupid = %d", groupid);

    char memberSql[256] = {0};
    snprintf(memberSql, sizeof(memberSql), "delete from groupuser where groupid = %d", groupid);

    char groupSql[256] = {0};
    snprintf(groupSql, sizeof(groupSql), "delete from allgroup where id = %d", groupid);

    MySQL mysql;
    if(!mysql.connect())
    {
        return false;
    }
    if(!mysql.update("start transaction"))
    {
        return false;
    }

    bool ok = mysql.update(requestSql) && mysql.update(memberSql) && mysql.update(groupSql);
    if(ok)
    {
        return mysql.update("commit");
    }
    mysql.update("rollback");
    return false;
}