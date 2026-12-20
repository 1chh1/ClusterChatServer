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

// 加好友：现在改成"发起好友申请"，需要对方同意才成为好友
void ChatService::addFriend(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    // 校验顺序：已登录 -> 参数 -> 不能加自己 -> 已是好友 -> 用户存在 -> 是否已有待处理申请
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int friendid = js.value("friendid", -1);
    if(friendid <= 0)
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(friendid == userid)
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_SELF_OPERATION, "不能添加自己为好友");
        return;
    }
    if(m_friendmodel.isFriend(userid, friendid))
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_ALREADY_FRIEND, "对方已经是你的好友");
        return;
    }
    if(m_usermodel.query(friendid).getid() == -1)
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_NOT_FOUND, "用户不存在");
        return;
    }
    if(m_friendrequestmodel.existsPending(userid, friendid))
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_ALREADY_PENDING, "已发送过申请，请等待对方处理");
        return;
    }
    if(m_friendrequestmodel.existsPending(friendid, userid))
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_ALREADY_PENDING, "对方已向你发送好友申请，请直接处理");
        return;
    }

    if(!m_friendrequestmodel.createOrReset(userid, friendid))
    {
        sendResult(conn, ADD_FRIEND_MSG, ERR_DB, "申请失败，请稍后再试");
        return;
    }
    sendResult(conn, ADD_FRIEND_MSG, ERR_OK, "");

    json notify;
    notify["msgid"] = FRIEND_APPLY_NOTIFY;
    notify["id"] = userid;
    notify["name"] = m_usermodel.query(userid).getname();
    sendNotification(friendid, notify);
}

// 处理好友申请（被申请者同意/拒绝）
void ChatService::friendResponse(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, FRIEND_RESPONSE_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int fromid = js.value("friendid", -1);
    bool accept = js.value("accept", false);

    if(fromid <= 0)
    {
        sendResult(conn, FRIEND_RESPONSE_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(fromid == userid)
    {
        sendResult(conn, FRIEND_RESPONSE_MSG, ERR_SELF_OPERATION, "参数错误");
        return;
    }
    // 只允许处理发给自己的、仍处于 pending 状态的申请
    if(!m_friendrequestmodel.existsPending(fromid, userid))
    {
        sendResult(conn, FRIEND_RESPONSE_MSG, ERR_NO_PENDING, "没有待处理的好友申请");
        return;
    }

    bool ok;
    if(accept)
    {
        ok = m_friendrequestmodel.acceptRequest(fromid, userid);
    }
    else
    {
        ok = m_friendrequestmodel.updateStatus(fromid, userid, "rejected");
    }
    if(!ok)
    {
        sendResult(conn, FRIEND_RESPONSE_MSG, ERR_DB, "操作失败，请稍后再试");
        return;
    }
    sendResult(conn, FRIEND_RESPONSE_MSG, ERR_OK, "");

    user me = m_usermodel.query(userid);
    json notify;
    notify["msgid"] = FRIEND_RESPONSE_NOTIFY;
    notify["id"] = userid;
    notify["name"] = me.getname();
    notify["state"] = me.getstate();
    notify["accept"] = accept;
    sendNotification(fromid, notify);
}

// 删除好友
// 校验双方确实是好友后删除双向关系，清理申请记录，并通知对方
void ChatService::deleteFriend(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, DELETE_FRIEND_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int friendid = js.value("friendid", -1);
    if(friendid <= 0)
    {
        sendResult(conn, DELETE_FRIEND_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(friendid == userid)
    {
        sendResult(conn, DELETE_FRIEND_MSG, ERR_SELF_OPERATION, "参数错误");
        return;
    }
    if(!m_friendmodel.isFriend(userid, friendid))
    {
        sendResult(conn, DELETE_FRIEND_MSG, ERR_NOT_FRIEND, "对方不是你的好友");
        return;
    }
    if(!m_friendmodel.remove(userid, friendid))
    {
        sendResult(conn, DELETE_FRIEND_MSG, ERR_DB, "删除失败，请稍后再试");
        return;
    }

    // 清理这两个人之间的好友申请记录
    // 避免以后重新申请时受到旧状态影响
    m_friendrequestmodel.removeBetween(userid, friendid);

    sendResult(conn, DELETE_FRIEND_MSG, ERR_OK, "");

    json notify;
    notify["msgid"] = DELETE_FRIEND_NOTIFY;
    notify["id"] = userid;
    notify["name"] = m_usermodel.query(userid).getname();
    sendNotification(friendid, notify);
}