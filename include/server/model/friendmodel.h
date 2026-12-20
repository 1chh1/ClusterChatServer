#pragma once

// 好友关系是双向的，同意申请后会在 friend 表中写入 (A, B) 和 (B, A) 两行
// 查询 / 判断 / 删除时统一对两个方向做处理，保证数据不会出现"只有单向"的情况

#include "user.h"
#include <vector>
using namespace std;

// 好友表的数据操作类
class friendmodel{
public:
    // 添加好友
    // 只插入单向一行，建立完整的好友关系请使用 friendrequestmodel::acceptRequest
    bool insert(int userid, int friendid);

    // 删除好友
    bool remove(int userid, int friendid);

    // 判断两人是否为好友
    bool isFriend(int userid, int friendid);

    // 查询用户的好友列表
    vector<user> query(int userid);
};
