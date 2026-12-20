#pragma once

// pending -> accepted
//         -> rejected

#include "user.h"
#include <string>
#include <vector>
using namespace std;

// 好友申请表 friend_request 的数据访问层
class friendrequestmodel{
public:
    // A -> B 发起申请：没有记录就插入 pending，已存在则重置为 pending
    bool createOrReset(int fromid, int toid);

    // A -> B 是否有一条待处理的申请
    bool existsPending(int fromid, int toid);

    // 查询发给 toid 的所有待处理申请（含申请人的 id/name/state）
    vector<user> queryPendingTo(int toid);

    // 更新 A -> B 的申请状态（只更新 pending 状态的记录）
    bool updateStatus(int fromid, int toid, const string& status);

    // 同意申请：事务里把申请置 accepted，并写入双向好友关系
    bool acceptRequest(int fromid, int toid);

    // 删除两个用户之间两个方向的申请记录（删除好友时清理用）
    bool removeBetween(int userid, int friendid);
};
