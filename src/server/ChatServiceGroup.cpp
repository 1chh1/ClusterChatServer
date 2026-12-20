#include "ChatService.h"
#include "public.h"
#include <string>
#include <vector>
using namespace muduo;
using namespace std;

// 创建群组：写入 allgroup 后把创建者加入群组并设为 creator，最后把新群 id 返回给客户端
void ChatService::createGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, CREATE_GROUP_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    string name = js.value("groupname", "");
    string desc = js.value("groupdesc", "");
    if(name.empty())
    {
        sendResult(conn, CREATE_GROUP_MSG, ERR_BAD_REQUEST, "群名不能为空");
        return;
    }

    group grp(-1, name, desc);
    if(!m_groupmodel.createGroup(grp))
    {
        sendResult(conn, CREATE_GROUP_MSG, ERR_DB, "创建群失败");
        return;
    }
    // 注意：建群和写入创建者目前分两步执行，未放在同一事务中
    m_groupmodel.addGroup(userid, grp.getid(), "creator");

    json res;
    res["msgid"] = CMD_RESULT;
    res["for_msgid"] = CREATE_GROUP_MSG;
    res["errno"] = ERR_OK;
    res["groupid"] = grp.getid();
    sendJson(conn, res);
}

// 申请入群：现在需要群主同意
void ChatService::addGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    // 校验：参数 -> 群存在 -> 尚未入群 -> 没有待处理的申请
    int groupid = js.value("groupid", -1);
    if(groupid <= 0)
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(!m_groupmodel.exists(groupid))
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_NOT_FOUND, "群不存在");
        return;
    }
    if(m_groupmodel.isMember(userid, groupid))
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_ALREADY_MEMBER, "你已经是群成员");
        return;
    }
    if(m_grouprequestmodel.existsPending(groupid, userid))
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_ALREADY_PENDING, "已发送过入群申请，请等待群主处理");
        return;
    }

    if(!m_grouprequestmodel.createOrReset(groupid, userid))
    {
        sendResult(conn, ADD_GROUP_MSG, ERR_DB, "申请失败，请稍后再试");
        return;
    }
    sendResult(conn, ADD_GROUP_MSG, ERR_OK, "");

    // 查询群名与群主，若群主在线则推送入群申请通知
    group grp;
    m_groupmodel.queryGroup(groupid, grp);
    int creator = m_groupmodel.queryCreator(groupid);
    if(creator != -1)
    {
        json notify;
        notify["msgid"] = GROUP_APPLY_NOTIFY;
        notify["groupid"] = groupid;
        notify["groupname"] = grp.getname();
        notify["userid"] = userid;
        notify["name"] = m_usermodel.query(userid).getname();
        sendNotification(creator, notify);
    }
}

// 群主处理入群申请
// 校验群主权限与待处理申请后，同意则事务写入群成员，拒绝则只修改申请状态
void ChatService::groupResponse(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, GROUP_RESPONSE_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int groupid = js.value("groupid", -1);
    int applicant = js.value("userid", -1);
    bool accept = js.value("accept", false);

    if(groupid <= 0 || applicant <= 0)
    {
        sendResult(conn, GROUP_RESPONSE_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    // 权限校验：只有该群的 creator 才可以审批
    if(!m_groupmodel.isCreator(userid, groupid))
    {
        sendResult(conn, GROUP_RESPONSE_MSG, ERR_NO_PERMISSION, "只有群主可以审批入群申请");
        return;
    }
    if(!m_grouprequestmodel.existsPending(groupid, applicant))
    {
        sendResult(conn, GROUP_RESPONSE_MSG, ERR_NO_PENDING, "没有待处理的入群申请");
        return;
    }

    bool ok;
    if(accept)
    {
        ok = m_grouprequestmodel.acceptRequest(groupid, applicant);
    }
    else
    {
        ok = m_grouprequestmodel.updateStatus(groupid, applicant, "rejected");
    }
    if(!ok)
    {
        sendResult(conn, GROUP_RESPONSE_MSG, ERR_DB, "操作失败，请稍后再试");
        return;
    }
    sendResult(conn, GROUP_RESPONSE_MSG, ERR_OK, "");

    group grp;
    m_groupmodel.queryGroup(groupid, grp);
    json notify;
    notify["msgid"] = GROUP_RESPONSE_NOTIFY;
    notify["groupid"] = groupid;
    notify["groupname"] = grp.getname();
    notify["accept"] = accept;
    sendNotification(applicant, notify);
}

// 群聊：查询群内成员（不含自己），在线的转发、不在线的存离线消息
void ChatService::groupChat(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, GROUP_CHAT_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    js["id"] = userid;

    int groupid = js.value("groupid", -1);
    if(groupid <= 0)
    {
        sendResult(conn, GROUP_CHAT_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }

    // 只有群成员才能发送群消息（退群或被踢后不能再发）
    if(!m_groupmodel.isMember(userid, groupid))
    {
        sendResult(conn, GROUP_CHAT_MSG, ERR_NOT_MEMBER, "你不是该群成员");
        return;
    }

    vector<int> useridVec = m_groupmodel.queryGroupUsers(userid, groupid);
    for(int id : useridVec)
    {
        TcpConnectionPtr target = findOnlineConn(id);
        if(target)
        {
            // 转发群消息
            sendJson(target, js);
        }
        else
        {
            user usr = m_usermodel.query(id);
            if(usr.getstate() == "online")
            {
                m_redis.publish(id, js.dump());
            }
            else
            {
                // 存储离线群消息
                m_offlinemessagemodel.insert(id, js.dump());
            }
        }
    }
}

// 成员退出群聊
void ChatService::leaveGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, LEAVE_GROUP_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int groupid = js.value("groupid", -1);
    if(groupid <= 0)
    {
        sendResult(conn, LEAVE_GROUP_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(!m_groupmodel.isMember(userid, groupid))
    {
        sendResult(conn, LEAVE_GROUP_MSG, ERR_NOT_MEMBER, "你不是该群的成员");
        return;
    }
    if(m_groupmodel.isCreator(userid, groupid))
    {
        sendResult(conn, LEAVE_GROUP_MSG, ERR_NO_PERMISSION, "群主不能退群，请先解散群");
        return;
    }
    if(!m_groupmodel.removeMember(userid, groupid))
    {
        sendResult(conn, LEAVE_GROUP_MSG, ERR_DB, "退群失败，请稍后再试");
        return;
    }

    json res;
    res["msgid"] = CMD_RESULT;
    res["for_msgid"] = LEAVE_GROUP_MSG;
    res["errno"] = ERR_OK;
    res["groupid"] = groupid;
    sendJson(conn, res);

    group grp;
    m_groupmodel.queryGroup(groupid, grp);
    vector<int> otherVec = m_groupmodel.queryGroupUsers(userid, groupid);
    for(int id : otherVec)
    {
        json notify;
        notify["msgid"] = GROUP_MEMBER_REMOVED_NOTIFY;
        notify["groupid"] = groupid;
        notify["groupname"] = grp.getname();
        notify["userid"] = userid;
        notify["name"] = m_usermodel.query(userid).getname();
        sendNotification(id, notify);
    }
}

// 群主踢出群成员
void ChatService::kickMember(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int groupid = js.value("groupid", -1);
    int targetid = js.value("userid", -1);
    if(groupid <= 0 || targetid <= 0)
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    // 只有群主有踢人权限
    if(!m_groupmodel.isCreator(userid, groupid))
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_NO_PERMISSION, "只有群主可以踢出成员");
        return;
    }
    if(targetid == userid)
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_SELF_OPERATION, "群主不能踢出自己");
        return;
    }
    if(!m_groupmodel.isMember(targetid, groupid))
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_NOT_MEMBER, "对方不是该群成员");
        return;
    }
    if(!m_groupmodel.removeMember(targetid, groupid))
    {
        sendResult(conn, KICK_MEMBER_MSG, ERR_DB, "踢人失败，请稍后再试");
        return;
    }

    json res;
    res["msgid"] = CMD_RESULT;
    res["for_msgid"] = KICK_MEMBER_MSG;
    res["errno"] = ERR_OK;
    res["groupid"] = groupid;
    res["userid"] = targetid;
    sendJson(conn, res);

    group grp;
    m_groupmodel.queryGroup(groupid, grp);
    string targetName = m_usermodel.query(targetid).getname();

    // 通知被踢的人
    json kickedNotify;
    kickedNotify["msgid"] = GROUP_KICKED_NOTIFY;
    kickedNotify["groupid"] = groupid;
    kickedNotify["groupname"] = grp.getname();
    sendNotification(targetid, kickedNotify);

    // 通知群内其余在线成员更新成员列表
    vector<int> otherVec = m_groupmodel.queryGroupUsers(userid, groupid);
    for(int id : otherVec)
    {
        json notify;
        notify["msgid"] = GROUP_MEMBER_REMOVED_NOTIFY;
        notify["groupid"] = groupid;
        notify["groupname"] = grp.getname();
        notify["userid"] = targetid;
        notify["name"] = targetName;
        sendNotification(id, notify);
    }
}

// 群主解散群
void ChatService::dissolveGroup(const TcpConnectionPtr& conn, json& js, Timestamp time)
{
    int userid = getLoginUserId(conn);
    if(userid == -1)
    {
        sendResult(conn, DISSOLVE_GROUP_MSG, ERR_NOT_LOGIN, "请先登录");
        return;
    }

    int groupid = js.value("groupid", -1);
    if(groupid <= 0)
    {
        sendResult(conn, DISSOLVE_GROUP_MSG, ERR_BAD_REQUEST, "参数错误");
        return;
    }
    if(!m_groupmodel.isCreator(userid, groupid))
    {
        sendResult(conn, DISSOLVE_GROUP_MSG, ERR_NO_PERMISSION, "只有群主可以解散群");
        return;
    }

    group grp;
    m_groupmodel.queryGroup(groupid, grp);
    // 成员列表必须在删除前查询
    vector<int> otherVec = m_groupmodel.queryGroupUsers(userid, groupid);

    if(!m_groupmodel.dissolveGroup(groupid))
    {
        sendResult(conn, DISSOLVE_GROUP_MSG, ERR_DB, "解散失败，请稍后再试");
        return;
    }

    // 结果里带上 groupid，客户端据此从本地群列表移除该群
    json res;
    res["msgid"] = CMD_RESULT;
    res["for_msgid"] = DISSOLVE_GROUP_MSG;
    res["errno"] = ERR_OK;
    res["groupid"] = groupid;
    sendJson(conn, res);

    // 通知群内其余在线成员：群已解散
    for(int id : otherVec)
    {
        json notify;
        notify["msgid"] = GROUP_DISSOLVED_NOTIFY;
        notify["groupid"] = groupid;
        notify["groupname"] = grp.getname();
        sendNotification(id, notify);
    }
}
