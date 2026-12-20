#pragma once

#include "groupuser.h"
#include <string>
#include <vector>
using namespace std;

// 群组实体类
class group{
public:
    group(int id = -1, string name = "", string desc = "")
    {
        this->m_id = id;
        this->m_name = name;
        this->m_desc = desc;
    }

    void setid(int id) { this->m_id = id; }
    void setname(string name) { this->m_name = name; }
    void setdesc(string desc) { this->m_desc = desc; }

    int getid() const { return this->m_id; }
    string getname() const { return this->m_name; }
    string getdesc() const { return this->m_desc; }
    // 返回群成员列表的引用
    vector<groupuser>& getusers() { return this->m_users; }

private:
    int m_id;
    string m_name;
    string m_desc;
    vector<groupuser> m_users; // 仅查询群列表时填充，单独 group 对象默认为空
};
