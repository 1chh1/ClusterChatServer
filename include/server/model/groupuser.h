#pragma once

#include "user.h"

// 群成员：继承 user，增加角色字段
class groupuser : public user{
public:
    // 设置 / 获取群内角色
    void setRole(string role) { this->m_role = role; }
    string getRole() const { return this->m_role; }

private:
    string m_role; // 对应 groupuser.grouprole 字段
};
