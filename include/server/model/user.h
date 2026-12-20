#pragma once

// 只是内存中的值对象：由 model 从数据库查出后填充，请求结束后即销毁

#include <string>
using namespace std;

// 用户实体类
class user{
public:
    user(int id = -1, string name = "", string pwd = "", string state = "offline")
    {
        this->m_id = id;
        this->m_name = name;
        this->m_password = pwd;
        this->m_state = state;
    }

    void setid(int id) { this->m_id = id; }
    void setname(string name) { this->m_name = name; }
    void setpwd(string pwd) { this->m_password = pwd; }
    void setstate(string state) { this->m_state = state; }

    int getid() const { return this->m_id; }
    string getname() const { return this->m_name; }
    string getpwd() const { return this->m_password; }
    string getstate() const { return this->m_state; }

private:
    int m_id; // 用户 id
    string m_name; // 用户名
    string m_password; // 密码
    string m_state; // 在线状态
};
