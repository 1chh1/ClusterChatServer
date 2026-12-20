// 消息从 ChatServer 进入后，按 msgid 分发到这里的各业务函数
// 登录/注册、好友申请与审批、删除好友、私聊、建群/入群审批、群聊、注销等
// 在线用户连接保存在 m_userConnMap（由 m_connMutex 保护），其余数据通过 model 访问 MySQL
// 登录成功后用户 id 会绑定到连接上下文（conn->setContext），后续业务以连接身份为准

#include "ChatService.h"
#include "public.h"
#include <muduo/base/Logging.h>
#include <arpa/inet.h>
#include <cstdint>
#include <string>
#include <vector>
#include <boost/any.hpp>
using namespace muduo;
using namespace std;

int ChatService::getLoginUserId(const TcpConnectionPtr& conn)
{
    if(conn->getContext().empty())
    {
        return -1;
    }
    return boost::any_cast<int>(conn->getContext());
}

ChatService::ChatService()
{
    // 初始化消息分发表
    m_msgHandlerMap.insert({LOGIN_MSG, std::bind(&ChatService::login, this, _1, _2, _3)});
    m_msgHandlerMap.insert({REG_MSG, std::bind(&ChatService::reg, this, _1, _2, _3)});
    m_msgHandlerMap.insert({ONE_CHAT_MSG, std::bind(&ChatService::oneChat, this, _1, _2, _3)});
    m_msgHandlerMap.insert({ADD_FRIEND_MSG, std::bind(&ChatService::addFriend, this, _1, _2, _3)});
    m_msgHandlerMap.insert({FRIEND_RESPONSE_MSG, std::bind(&ChatService::friendResponse, this, _1, _2, _3)});
    m_msgHandlerMap.insert({DELETE_FRIEND_MSG, std::bind(&ChatService::deleteFriend, this, _1, _2, _3)});
    m_msgHandlerMap.insert({CREATE_GROUP_MSG, std::bind(&ChatService::createGroup, this, _1, _2, _3)});
    m_msgHandlerMap.insert({ADD_GROUP_MSG, std::bind(&ChatService::addGroup, this, _1, _2, _3)});
    m_msgHandlerMap.insert({GROUP_RESPONSE_MSG, std::bind(&ChatService::groupResponse, this, _1, _2, _3)});
    m_msgHandlerMap.insert({GROUP_CHAT_MSG, std::bind(&ChatService::groupChat, this, _1, _2, _3)});
    m_msgHandlerMap.insert({LOGINOUT_MSG, std::bind(&ChatService::loginout, this, _1, _2, _3)});
    m_msgHandlerMap.insert({LEAVE_GROUP_MSG, std::bind(&ChatService::leaveGroup, this, _1, _2, _3)});
    m_msgHandlerMap.insert({KICK_MEMBER_MSG, std::bind(&ChatService::kickMember, this, _1, _2, _3)});
    m_msgHandlerMap.insert({DISSOLVE_GROUP_MSG, std::bind(&ChatService::dissolveGroup, this, _1, _2, _3)});

    if(m_redis.connect())
    {
        m_redis.initNotifyHandler(std::bind(&ChatService::handleRedisSubscribeMessage, this, _1, _2));
    }
}

ChatService* ChatService::instance()
{
    static ChatService service;
    return &service;
}

MsgHandler ChatService::getHandler(int msgid)
{
    auto it = m_msgHandlerMap.find(msgid);
    if(it == m_msgHandlerMap.end())
    {
        return [=](const TcpConnectionPtr& conn, json& js, Timestamp){
            LOG_ERROR << "msgid : " << msgid << " can not find handler";
        };
    }
    return it->second;
}

// 发送一帧：4 字节大端长度 + JSON 文本
void ChatService::sendJson(const TcpConnectionPtr& conn, const json& js)
{
    string body = js.dump();
    uint32_t len = htonl(static_cast<uint32_t>(body.size()));
    string frame;
    frame.reserve(sizeof(len) + body.size());
    frame.append(reinterpret_cast<const char*>(&len), sizeof(len));
    frame.append(body);
    conn->send(frame);
}

// 发送统一结果消息
void ChatService::sendResult(const TcpConnectionPtr& conn, int forMsgid, int errnoCode, const string& errmsg)
{
    json res;
    res["msgid"] = CMD_RESULT;
    res["for_msgid"] = forMsgid;
    res["errno"] = errnoCode;
    if(!errmsg.empty())
    {
        res["errmsg"] = errmsg;
    }
    sendJson(conn, res);
}

TcpConnectionPtr ChatService::findOnlineConn(int userid)
{
    lock_guard<mutex> lock(m_connMutex);
    auto it = m_userConnMap.find(userid);
    if(it != m_userConnMap.end())
    {
        return it->second;
    }
    return TcpConnectionPtr();
}

// 统一投递服务器通知：
//  - 目标在本服务器上在线：直接发
//  - 目标不在本服务器：可能在线于其它 ChatServer，发布到该用户的 Redis 频道
//    由订阅了该频道的服务器在 handleRedisSubscribeMessage 中帧化后发给连接
//  - 目标完全离线：PUBLISH 没有订阅者，通知直接丢弃（申请/关系已持久化在 MySQL
//    用户下次登录时可从登录响应里看到待处理项；通知本身不写离线消息表）
void ChatService::sendNotification(int userid, const json& notify)
{
    TcpConnectionPtr target = findOnlineConn(userid);
    if(target)
    {
        sendJson(target, notify);
        return;
    }

    m_redis.publish(userid, notify.dump());
}

void ChatService::login(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int id = js["id"];
    string pwd = js["password"];

    user usr = m_usermodel.query(id);
    if(usr.getpwd() == pwd && usr.getid() == id)
    {
        if(usr.getstate() == "online")
        {
            json res;
            res["msgid"] = LOGIN_MSG_ACK;
            res["errno"] = ERR_ALREADY_LOGIN;
            res["errmsg"] = "该账号已经登录";
            sendJson(conn, res);
        }
        else // 登录成功
        {
            // 登录用户，保存通信连接
            {
                // 锁只保护 map 的插入，后续的数据库操作和消息发送都在锁外进行
                lock_guard<mutex> lock(m_connMutex);
                m_userConnMap.insert({id, conn});
            }

            // 向 redis 订阅 channel
            m_redis.subscribe(id);

            // 把用户 id 绑定到这条连接上，后续业务用连接身份，不再信消息里的 id
            conn->setContext(id);

            // 更新状态
            usr.setstate("online");
            m_usermodel.updateState(usr);

            json res;
            res["msgid"] = LOGIN_MSG_ACK;
            res["errno"] = ERR_OK;
            res["id"] = usr.getid();
            res["name"] = usr.getname();

            // 查询离线消息
            vector<string> vec = m_offlinemessagemodel.query(id);
            if(!vec.empty())
            {
                res["offlinemsg"] = vec;
                m_offlinemessagemodel.remove(id);
            }

            // 查询好友列表
            vector<user> userVec = m_friendmodel.query(id);
            if(!userVec.empty())
            {
                vector<string> tvec;
                for(user& friendUser : userVec)
                {
                    json jsFriend;
                    jsFriend["id"] = friendUser.getid();
                    jsFriend["name"] = friendUser.getname();
                    jsFriend["state"] = friendUser.getstate();
                    tvec.push_back(jsFriend.dump());
                }
                res["friends"] = tvec;
            }

            // 查询群列表
            vector<group> groupVec = m_groupmodel.queryGroups(id);
            if(!groupVec.empty())
            {
                vector<string> gvec;
                for(group& grp : groupVec)
                {
                    json grpjs;
                    grpjs["id"] = grp.getid();
                    grpjs["groupname"] = grp.getname();
                    grpjs["groupdesc"] = grp.getdesc();

                    vector<string> uvec;
                    for(groupuser& grpusr : grp.getusers())
                    {
                        json usrjs;
                        usrjs["id"] = grpusr.getid();
                        usrjs["name"] = grpusr.getname();
                        usrjs["state"] = grpusr.getstate();
                        usrjs["role"] = grpusr.getRole();
                        uvec.push_back(usrjs.dump());
                    }
                    grpjs["users"] = uvec;
                    gvec.push_back(grpjs.dump());
                }
                res["groups"] = gvec;
            }

            // 我收到的待处理好友申请
            vector<user> reqVec = m_friendrequestmodel.queryPendingTo(id);
            if(!reqVec.empty())
            {
                vector<string> tvec;
                for(user& reqUser : reqVec)
                {
                    json reqjs;
                    reqjs["id"] = reqUser.getid();
                    reqjs["name"] = reqUser.getname();
                    tvec.push_back(reqjs.dump());
                }
                res["friendrequests"] = tvec;
            }

            // 我当群主的群里的待处理入群申请
            vector<grouprequestinfo> greqVec = m_grouprequestmodel.queryPendingForCreator(id);
            if(!greqVec.empty())
            {
                vector<string> tvec;
                for(grouprequestinfo& info : greqVec)
                {
                    json reqjs;
                    reqjs["groupid"] = info.getgroupid();
                    reqjs["groupname"] = info.getgroupname();
                    reqjs["userid"] = info.getuserid();
                    reqjs["name"] = info.getname();
                    tvec.push_back(reqjs.dump());
                }
                res["grouprequests"] = tvec;
            }

            sendJson(conn, res);
        }
    }
    else // 登录失败
    {
        json res;
        res["msgid"] = LOGIN_MSG_ACK;
        res["errno"] = ERR_LOGIN_FAILED;
        res["errmsg"] = "用户名或密码错误";
        sendJson(conn, res);
    }
}

// 注册：写入 user 表，成功后把数据库生成的自增 id 返回给客户端
void ChatService::reg(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    string name = js["name"];
    string pwd = js["password"];

    user usr;
    usr.setname(name);
    usr.setpwd(pwd);
    bool check = m_usermodel.insert(usr);
    if(check) // 注册成功
    {
        json res;
        res["msgid"] = REG_MSG_ACK;
        res["errno"] = ERR_OK;
        res["id"] = usr.getid();
        sendJson(conn, res);
    }
    else // 注册失败
    {
        json res;
        res["msgid"] = REG_MSG_ACK;
        res["errno"] = ERR_BAD_REQUEST;
        res["errmsg"] = "用户名已存在或注册失败";
        sendJson(conn, res);
    }
}

// 连接断开 / 主动注销时的统一清理
// 从在线表中删除该连接对应的用户、清空连接身份、把数据库状态改为 offline
void ChatService::clientCloseException(const TcpConnectionPtr& conn)
{
    user usr;

    {
        lock_guard<mutex> lock(m_connMutex);
        for(auto it = m_userConnMap.begin(); it != m_userConnMap.end(); ++it)
        {
            if(it->second == conn)
            {
                usr.setid(it->first);
                // erase 后该迭代器失效，必须立刻 break
                m_userConnMap.erase(it);
                break;
            }
        }
    }

    m_redis.unsubscribe(usr.getid());

    // 清空连接上下文
    conn->setContext(boost::any());

    if(usr.getid() != -1)
    {
        usr.setstate("offline");
        m_usermodel.updateState(usr);
    }
}

void ChatService::reset()
{
    m_usermodel.resetState();
}

// 客户端主动注销：复用断线清理逻辑
void ChatService::loginout(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    clientCloseException(conn);
}

void ChatService::handleRedisSubscribeMessage(int userid, string msg)
{
    TcpConnectionPtr target;
    {
        lock_guard<mutex> lock(m_connMutex);
        auto it = m_userConnMap.find(userid);
        if(it != m_userConnMap.end())
        {
            target = it->second;
        }
    }

    if(target)
    {
        try
        {
            json js = json::parse(msg);
            sendJson(target, js);
        }
        catch(const std::exception& e)
        {
            LOG_ERROR << "redis message parse failed: " << e.what();
        }
        return;
    }

    // 只有聊天类消息才记离线
    // 通知类消息不要写 offlinemessage
    try
    {
        json js = json::parse(msg);
        int type = js.value("msgid", 0);
        if(type == ONE_CHAT_MSG || type == GROUP_CHAT_MSG)
        {
            m_offlinemessagemodel.insert(userid, msg);
        }
    }
    catch(const std::exception& e)
    {
        LOG_ERROR << "redis offline message parse failed: " << e.what();
    }
}