#pragma once

#include "json.hpp"
#include "usermodel.h"
#include "offlinemessagemodel.h"
#include "friendmodel.h"
#include "friendrequestmodel.h"
#include "groupmodel.h"
#include "grouprequestmodel.h"
#include "redis.h"
#include <muduo/net/TcpConnection.h>
#include <unordered_map>
#include <functional>
#include <memory>
#include <mutex>
using namespace std;
using namespace muduo;
using namespace muduo::net;
using json = nlohmann::json;

// 表示处理消息的事件回调方法类型
using MsgHandler = std::function<void(const TcpConnectionPtr& conn, json& js, Timestamp)>;

// 聊天服务器业务类
class ChatService {
public:
    // 获取单例对象的接口函数
    static ChatService* instance();

    // 登录 / 注册
    void login(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void reg(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 一对一聊天业务
    void oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 好友申请 / 处理好友申请 / 删除好友
    void addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void friendResponse(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void deleteFriend(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 获取消息对应的处理器
    MsgHandler getHandler(int msgid);

    // 处理客户端异常退出
    void clientCloseException(const TcpConnectionPtr& conn);

    // 服务器异常，业务重置方法
    void reset();

    // 创建群组 / 申请入群 / 群主处理入群申请 / 群聊
    void createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void groupResponse(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 退出群聊 / 群主踢出成员 / 群主解散群
    void leaveGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void kickMember(const TcpConnectionPtr& conn, json& js, Timestamp time);
    void dissolveGroup(const TcpConnectionPtr& conn, json& js, Timestamp time);

    // 注销业务
    void loginout(const TcpConnectionPtr& conn, json& js, Timestamp time);

private:
    ChatService();

    static int getLoginUserId(const TcpConnectionPtr& conn);

    // 给对端发送一条带长度前缀的 JSON 消息
    void sendJson(const TcpConnectionPtr& conn, const json& js);

    // 发送通用命令结果 CMD_RESULT
    void sendResult(const TcpConnectionPtr& conn, int forMsgid, int errnoCode, const string& errmsg);

    // 按用户 id 取出在线连接，不在线返回空
    // 返回值是 shared_ptr 的拷贝，调用方可以在锁外安全地使用它发送消息
    TcpConnectionPtr findOnlineConn(int userid);

    // 统一向某个用户投递一条服务器通知
    // 本服务器在线就直接发送
    // 不在本服务器则通过 Redis 发布到该用户频道
    void sendNotification(int userid, const json& notify);

    void handleRedisSubscribeMessage(int userid, string msg);

    // 存储消息 id 和对应的业务处理方法
    unordered_map<int, MsgHandler> m_msgHandlerMap; // 构造时注册，之后只读，无需加锁

    // 存储在线用户的通信连接
    unordered_map<int, TcpConnectionPtr> m_userConnMap; // 所有读写都必须持有 m_connMutex

    // 定义互斥锁，保证 m_userConnMap 线程安全
    mutex m_connMutex;

    // 数据操作类对象
    usermodel m_usermodel;
    offlinemessagemodel m_offlinemessagemodel;
    friendmodel m_friendmodel;
    friendrequestmodel m_friendrequestmodel;
    groupmodel m_groupmodel;
    grouprequestmodel m_grouprequestmodel;

    // redis 操作对象
    Redis m_redis;
};
