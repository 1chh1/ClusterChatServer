#pragma once

// 离线消息以完整的 JSON 字符串形式保存
// 用户登录时由 login 业务取出并随登录响应返回，随后删除

#include <string>
#include <vector>
using namespace std;

// 提供离线消息表的操作接口方法
class offlinemessagemodel{
public:
    // 存储用户的离线消息
    void insert(int userid, string msg);

    // 删除用户的离线消息
    void remove(int userid);

    // 查询用户的离线消息
    vector<string> query(int userid);
};
