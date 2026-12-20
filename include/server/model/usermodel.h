#pragma once

// user 表的数据访问层：注册，按 id 查询，更新在线状态

#include "user.h"

// 用户表的数据操作类
class usermodel{
public:
    // 增加方法
    bool insert(user& usr);

    // 根据用户号码查询用户信息
    user query(int id);

    // 更新用户的状态信息
    bool updateState(user usr);

    // 重置用户的状态信息
    void resetState();
};
