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

// 一对一聊天：校验登录状态与好友关系后转发
// 对方不在线则存离线消息
void ChatService::oneChat(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, ONE_CHAT_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int peerid = js.value("to", -1);
    if(peerid <= 0)
    {
        sendResult(conn, ONE_CHAT_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(peerid == userid)
    {
        sendResult(conn, ONE_CHAT_MSG, ERR_SELF_OPERATION, "不能给自己发消息");
        return;
    }
    // 非好友不能私聊（服务端校验，客户端无法绕过）
    if(!m_friendmodel.isFriend(userid, peerid))
    {
        sendResult(conn, ONE_CHAT_MSG, ERR_NOT_FRIEND, "对方不是你的好友");
        return;
    }

    // 用连接身份覆盖消息里的发送者 id，防止伪造
    js["id"] = userid;

    {
        lock_guard<mutex> lock(m_connMutex);
        auto it = m_userConnMap.find(peerid);
        if(it != m_userConnMap.end()) // 对方在线，转发消息
        {
            sendJson(it->second, js);
            return;
        }
    }

    user usr = m_usermodel.query(peerid);
    if(usr.getstate() == "online")
    {
        m_redis.publish(peerid, js.dump());
        return;
    }

    // 对方不在线，存储离线消息
    m_offlinemessagemodel.insert(peerid, js.dump());
}