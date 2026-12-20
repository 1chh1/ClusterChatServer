#pragma once

#include "group.h"
#include <string>
#include <vector>
using namespace std;

// 群组相关数据操作类
class groupmodel{
public:
    // 创建群组
    bool createGroup(group& grp);

    // 加入群组
    void addGroup(int userid, int groupid, string role);

    // 查询用户所在的群组信息
    vector<group> queryGroups(int userid);

    // 根据指定的 groupid 查询群组用户 id 列表
    vector<int> queryGroupUsers(int userid, int groupid);

    // 判断群是否存在
    bool exists(int groupid);

    // 判断用户是否是群成员
    bool isMember(int userid, int groupid);

    // 判断用户是否是群主
    bool isCreator(int userid, int groupid);

    // 查询群主的 userid，没有找到返回 -1
    int queryCreator(int groupid);

    // 按群 id 查询群信息
    bool queryGroup(int groupid, group& grp);

    // 移除一个群成员
    bool removeMember(int userid, int groupid);

    // 解散群
    bool dissolveGroup(int groupid);
};
