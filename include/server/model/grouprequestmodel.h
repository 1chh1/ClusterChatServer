#pragma once

// 入群流程：用户申请 -> pending -> 群主审批：
// accepted：同时写入 groupuser（角色为 normal）
// rejected：之后可重新申请并把状态重置为 pending

#include <string>
#include <vector>
using namespace std;

// 一条入群申请信息（群 + 申请人），用于登录展示和推送通知
class grouprequestinfo{
public:
    grouprequestinfo(int groupid = -1, string groupname = "", int userid = -1, string name = "")
    {
        this->m_groupid = groupid;
        this->m_groupname = groupname;
        this->m_userid = userid;
        this->m_name = name;
    }

    int getgroupid() const { return this->m_groupid; }
    string getgroupname() const { return this->m_groupname; }
    int getuserid() const { return this->m_userid; }
    string getname() const { return this->m_name; }

private:
    int m_groupid; // 申请加入的群 id
    string m_groupname; // 群名
    int m_userid; // 申请人 id
    string m_name; // 申请人名字
};

// 入群申请表 group_request 的数据访问层
class grouprequestmodel{
public:
    // 申请加入群：没有记录就插入 pending，已存在则重置为 pending
    bool createOrReset(int groupid, int userid);

    // 该用户对这个群的申请是否待处理
    bool existsPending(int groupid, int userid);

    // 更新申请状态（只更新 pending 状态的记录）
    bool updateStatus(int groupid, int userid, const string& status);

    // 查询 creatorid 当群主的那些群里的所有待处理申请
    vector<grouprequestinfo> queryPendingForCreator(int creatorid);

    // 同意申请：事务里把申请置 accepted，并写入 groupuser
    bool acceptRequest(int groupid, int userid);
};
