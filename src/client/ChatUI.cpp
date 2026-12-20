#include "ChatUI.h"
#include "public.h"
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace std;

namespace {

// 解析服务端返回的"内层 JSON 字符串"
// 解析失败只提示，不让整个客户端崩掉
bool parseInner(const string& s, json& out)
{
    try
    {
        out = json::parse(s);
        return true;
    }
    catch(const std::exception& e)
    {
        cout << "parse server inner json failed: " << e.what() << endl;
        return false;
    }
}

// 获取当前本地时间
string getCurrentTime()
{
    auto tt = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    struct tm tm_now;
    localtime_r(&tt, &tm_now);
    char date[60] = {0};
    sprintf(date, "%d-%02d-%02d %02d:%02d:%02d", (int)tm_now.tm_year + 1900, (int)tm_now.tm_mon + 1, (int)tm_now.tm_mday, (int)tm_now.tm_hour, (int)tm_now.tm_min, (int)tm_now.tm_sec);
    return string(date);
}

// 打印一条聊天消息
void printChat(const json& js)
{
    if(js.value("msgid", 0) == GROUP_CHAT_MSG)
    {
        cout << "群消息[" << js.value("groupid", 0) << "]:" << js.value("time", "") << " [" << js.value("id", 0) << "]" << js.value("name", "") << " said: " << js.value("msg", "") << endl;
    }
    else
    {
        cout << js.value("time", "") << " [" << js.value("id", 0) << "]" << js.value("name", "") << " said: " << js.value("msg", "") << endl;
    }
}

bool parseTwoIds(const string& str, int& a, int& b)
{
    size_t idx = str.find(':');
    if(string::npos == idx)
    {
        return false;
    }
    a = atoi(str.substr(0, idx).c_str());
    b = atoi(str.substr(idx + 1).c_str());
    return a > 0 && b > 0;
}

}

ChatUI::ChatUI(ChatClient& client) : m_client(client)
{
    sem_init(&m_rwsem, 0, 0);
    sem_init(&m_connSem, 0, 0);

    m_commandMap = {
        {"help", "显示所有支持的命令，格式 help"},
        {"chat", "一对一聊天，格式 chat:friendid:message"},
        {"addfriend", "添加好友，格式 addfriend:friendid"},
        {"creategroup", "创建群组，格式 creategroup:groupname:groupdesc"},
        {"addgroup", "加入群组，格式 addgroup:groupid"},
        {"groupchat", "群聊，格式 groupchat:groupid:message"},
        {"loginout", "注销，格式 loginout"},
        {"agreefriend", "同意好友申请，格式 agreefriend:friendid"},
        {"rejectfriend", "拒绝好友申请，格式 rejectfriend:friendid"},
        {"deletefriend", "删除好友，格式 deletefriend:friendid"},
        {"agreegroup", "同意入群申请，格式 agreegroup:groupid:userid"},
        {"rejectgroup", "拒绝入群申请，格式 rejectgroup:groupid:userid"},
        {"leavegroup", "退出群聊，格式 leavegroup:groupid"},
        {"kickmember", "群主踢出群成员，格式 kickmember:groupid:userid"},
        {"dissolvegroup", "群主解散群，格式 dissolvegroup:groupid"}
    };

    m_commandHandlerMap["help"] = [this](const string& arg) { (void)arg; help(); };
    m_commandHandlerMap["chat"] = [this](const string& arg) { chat(arg); };
    m_commandHandlerMap["addfriend"] = [this](const string& arg) { addfriend(arg); };
    m_commandHandlerMap["creategroup"] = [this](const string& arg) { creategroup(arg); };
    m_commandHandlerMap["addgroup"] = [this](const string& arg) { addgroup(arg); };
    m_commandHandlerMap["groupchat"] = [this](const string& arg) { groupchat(arg); };
    m_commandHandlerMap["loginout"] = [this](const string& arg) { loginout(arg); };
    m_commandHandlerMap["agreefriend"] = [this](const string& arg) { agreefriend(arg); };
    m_commandHandlerMap["rejectfriend"] = [this](const string& arg) { rejectfriend(arg); };
    m_commandHandlerMap["deletefriend"] = [this](const string& arg) { deletefriend(arg); };
    m_commandHandlerMap["agreegroup"] = [this](const string& arg) { agreegroup(arg); };
    m_commandHandlerMap["rejectgroup"] = [this](const string& arg) { rejectgroup(arg); };
    m_commandHandlerMap["leavegroup"] = [this](const string& arg) { leavegroup(arg); };
    m_commandHandlerMap["kickmember"] = [this](const string& arg) { kickmember(arg); };
    m_commandHandlerMap["dissolvegroup"] = [this](const string& arg) { dissolvegroup(arg); };
}

ChatUI::~ChatUI()
{
    sem_destroy(&m_rwsem);
    sem_destroy(&m_connSem);
}

void ChatUI::onConnection(bool connected)
{
    bool was = m_connected.exchange(connected);
    if(connected)
    {
        if(!was)
        {
            cout << "connected to server" << endl;
        }
        sem_post(&m_connSem);
    }
    else if(was)
    {
        cout << "connection closed" << endl;
    }
}

bool ChatUI::waitConnected(int seconds)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += seconds;
    while(sem_timedwait(&m_connSem, &ts) == -1)
    {
        if(errno == EINTR)
        {
            continue;
        }
        return false;
    }
    return true;
}

bool ChatUI::waitResponse(int seconds)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += seconds;
    while(sem_timedwait(&m_rwsem, &ts) == -1)
    {
        if(errno == EINTR)
        {
            continue;
        }
        return false;
    }
    return true;
}

void ChatUI::onMessage(const json& js)
{
    lock_guard<recursive_mutex> lock(m_stateMutex);

    int msgtype = js.value("msgid", 0);
    switch(msgtype)
    {
        case ONE_CHAT_MSG:
        case GROUP_CHAT_MSG:
            printChat(js);
            break;

        case LOGIN_MSG_ACK:
            doLoginResponse(js);
            sem_post(&m_rwsem);
            break;

        case REG_MSG_ACK:
            doRegResponse(js);
            sem_post(&m_rwsem);
            break;

        case CMD_RESULT:
            printCmdResult(js);
            break;

        case FRIEND_APPLY_NOTIFY:
        {
            int id = js.value("id", -1);
            cout << "收到好友申请: [" << id << "] " << js.value("name", "") << "，同意: agreefriend:" << id << "，拒绝: rejectfriend:" << id << endl;
            break;
        }

        case FRIEND_RESPONSE_NOTIFY:
        {
            int id = js.value("id", -1);
            string name = js.value("name", "");
            bool accept = js.value("accept", false);
            cout << "好友申请" << (accept ? "已同意" : "被拒绝") << ": [" << id << "] " << name << endl;

            if(accept)
            {
                bool exists = false;
                for(user& usr : m_currentUserFriendList)
                {
                    if(usr.getid() == id)
                    {
                        exists = true;
                        break;
                    }
                }
                if(!exists)
                {
                    user usr;
                    usr.setid(id);
                    usr.setname(name);
                    usr.setstate(js.value("state", "offline"));
                    m_currentUserFriendList.push_back(usr);
                }
            }
            break;
        }

        case DELETE_FRIEND_NOTIFY:
        {
            int id = js.value("id", -1);
            for(auto it = m_currentUserFriendList.begin(); it != m_currentUserFriendList.end(); ++it)
            {
                if(it->getid() == id)
                {
                    m_currentUserFriendList.erase(it);
                    break;
                }
            }
            cout << "好友 [" << id << "] " << js.value("name", "") << " 已将你从好友列表中删除" << endl;
            break;
        }

        case GROUP_APPLY_NOTIFY:
        {
            int gid = js.value("groupid", -1);
            int uid = js.value("userid", -1);
            cout << "收到入群申请: 群[" << gid << "]" << js.value("groupname", "") << " 用户[" << uid << "]" << js.value("name", "") << "，同意: agreegroup:" << gid << ":" << uid << "，拒绝: rejectgroup:" << gid << ":" << uid << endl;
            break;
        }

        case GROUP_RESPONSE_NOTIFY:
        {
            bool accept = js.value("accept", false);
            cout << "群[" << js.value("groupid", 0) << "]" << js.value("groupname", "") << " 的入群申请" << (accept ? "已通过，重新登录后可看到最新群成员" : "被拒绝") << endl;
            break;
        }

        case GROUP_MEMBER_REMOVED_NOTIFY:
        {
            int gid = js.value("groupid", -1);
            int uid = js.value("userid", -1);
            for(group& grp : m_currentUserGroupList)
            {
                if(grp.getid() == gid)
                {
                    vector<groupuser>& users = grp.getusers();
                    for(auto it = users.begin(); it != users.end(); ++it)
                    {
                        if(it->getid() == uid)
                        {
                            users.erase(it);
                            break;
                        }
                    }
                    break;
                }
            }
            cout << "群[" << gid << "]" << js.value("groupname", "") << " 的成员 [" << uid << "]" << js.value("name", "") << " 已退群/被移出" << endl;
            break;
        }

        case GROUP_KICKED_NOTIFY:
        {
            int gid = js.value("groupid", -1);
            for(auto it = m_currentUserGroupList.begin(); it != m_currentUserGroupList.end(); ++it)
            {
                if(it->getid() == gid)
                {
                    m_currentUserGroupList.erase(it);
                    break;
                }
            }
            cout << "你已被移出群[" << gid << "]" << js.value("groupname", "") << endl;
            break;
        }

        case GROUP_DISSOLVED_NOTIFY:
        {
            int gid = js.value("groupid", -1);
            for(auto it = m_currentUserGroupList.begin(); it != m_currentUserGroupList.end(); ++it)
            {
                if(it->getid() == gid)
                {
                    m_currentUserGroupList.erase(it);
                    break;
                }
            }
            cout << "群[" << gid << "]" << js.value("groupname", "") << " 已被群主解散" << endl;
            break;
        }

        default:
            break;
    }
}

int ChatUI::run()
{
    while(true)
    {
        cout << "========================================" << endl;
        cout << "1. login" << endl;
        cout << "2. register" << endl;
        cout << "3. quit" << endl;
        cout << "========================================" << endl;
        cout << "choice:";

        int choice = 0;
        if(!(cin >> choice))
        {
            if(cin.eof())
            {
                break;
            }
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "invalid input" << endl;
            continue;
        }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        if(choice == 1)
        {
            int id = 0;
            cout << "userid:";
            if(!(cin >> id))
            {
                if(cin.eof())
                {
                    break;
                }
                cin.clear();
                cin.ignore(numeric_limits<streamsize>::max(), '\n');
                cout << "invalid userid" << endl;
                continue;
            }
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "userpassword:";
            string pwd;
            if(!getline(cin, pwd))
            {
                break;
            }

            json js;
            js["msgid"] = LOGIN_MSG;
            js["id"] = id;
            js["password"] = pwd;

            m_isLoginSuccess = false;
            if(!m_client.sendJson(js))
            {
                cout << "send login msg error" << endl;
                continue;
            }
            if(!waitResponse(15))
            {
                cout << "wait login response timeout" << endl;
                continue;
            }

            if(m_isLoginSuccess)
            {
                m_isMainMenuRunning = true;
                mainMenu();
            }
        }
        else if(choice == 2)
        {
            string name;
            string pwd;
            cout << "username:";
            if(!getline(cin, name))
            {
                break;
            }
            cout << "userpassword:";
            if(!getline(cin, pwd))
            {
                break;
            }

            json js;
            js["msgid"] = REG_MSG;
            js["name"] = name;
            js["password"] = pwd;

            if(!m_client.sendJson(js))
            {
                cout << "send reg msg error" << endl;
                continue;
            }
            if(!waitResponse(15))
            {
                cout << "wait register response timeout" << endl;
                continue;
            }
        }
        else if(choice == 3)
        {
            break;
        }
        else
        {
            cout << "invalid input!" << endl;
        }
    }
    return 0;
}

void ChatUI::showCurrentUserData()
{
    lock_guard<recursive_mutex> lock(m_stateMutex);

    cout << "====================login user====================" << endl;
    cout << "current login user => id:" << m_currentUser.getid()
         << " name:" << m_currentUser.getname() << endl;
    cout << "--------------------friend list--------------------" << endl;
    if(!m_currentUserFriendList.empty())
    {
        for(user& usr : m_currentUserFriendList)
        {
            cout << usr.getid() << " " << usr.getname() << " " << usr.getstate() << endl;
        }
    }
    cout << "----------------------group list----------------------" << endl;
    if(!m_currentUserGroupList.empty())
    {
        for(group& grp : m_currentUserGroupList)
        {
            cout << grp.getid() << " " << grp.getname() << " " << grp.getdesc() << endl;
            for(groupuser& usr : grp.getusers())
            {
                cout << usr.getid() << " " << usr.getname() << " "
                     << usr.getstate() << " " << usr.getRole() << endl;
            }
        }
    }
    cout << "========================================" << endl;
}

void ChatUI::mainMenu()
{
    help();

    string cmdbuf;
    while(m_isMainMenuRunning)
    {
        if(!m_connected)
        {
            cout << "connection closed" << endl;
            m_isMainMenuRunning = false;
            break;
        }

        if(!getline(cin, cmdbuf))
        {
            m_isMainMenuRunning = false;
            break;
        }

        string cmd; // 存储命令
        size_t idx = cmdbuf.find(':');
        if(string::npos == idx)
        {
            cmd = cmdbuf;
        }
        else
        {
            cmd = cmdbuf.substr(0, idx);
        }

        auto it = m_commandHandlerMap.find(cmd);
        if(it == m_commandHandlerMap.end())
        {
            cout << "invalid input command" << endl;
            continue;
        }

        // 如果没有冒号，参数传空串
        string arg = (string::npos == idx) ? string() : cmdbuf.substr(idx + 1);
        it->second(arg);
    }
}

void ChatUI::help()
{
    cout << "show command list >>> " << endl;
    for(auto& p : m_commandMap)
    {
        cout << p.first << " : " << p.second << endl;
    }
    cout << endl;
}

void ChatUI::doRegResponse(const json& resjs)
{
    if(0 != resjs.value("errno", -1)) // 注册失败
    {
        cout << resjs.value("errmsg", "register error") << endl;
    }
    else // 注册成功
    {
        cout << "name register success, userid is " << resjs.value("id", -1) << ", do not forget it!" << endl;
    }
}

void ChatUI::doLoginResponse(const json& resjs)
{
    lock_guard<recursive_mutex> lock(m_stateMutex);

    if(0 != resjs.value("errno", -1)) // 登录失败
    {
        cout << resjs.value("errmsg", "login error") << endl;
        m_isLoginSuccess = false;
        return;
    }

    m_currentUser.setid(resjs.value("id", -1));
    m_currentUser.setname(resjs.value("name", ""));
    m_currentUser.setstate("online");

    // 每次都先清空，避免上一个账号的数据残留
    m_currentUserFriendList.clear();
    m_currentUserGroupList.clear();

    if(resjs.contains("friends") && resjs["friends"].is_array())
    {
        vector<string> vec1 = resjs["friends"];
        for(string& str : vec1)
        {
            json js;
            if(!parseInner(str, js)) continue;
            user usr;
            usr.setid(js.value("id", -1));
            usr.setname(js.value("name", ""));
            usr.setstate(js.value("state", "offline"));
            m_currentUserFriendList.push_back(usr);
        }
    }

    if(resjs.contains("groups") && resjs["groups"].is_array())
    {
        vector<string> vec2 = resjs["groups"];
        for(string& grpstr : vec2)
        {
            json grpjs;
            if(!parseInner(grpstr, grpjs)) continue;
            group grp;
            grp.setid(grpjs.value("id", -1));
            grp.setname(grpjs.value("groupname", ""));
            grp.setdesc(grpjs.value("groupdesc", ""));

            vector<string> vec3 = grpjs["users"];
            for(string& userstr : vec3)
            {
                json js;
                if(!parseInner(userstr, js)) continue;
                groupuser usr;
                usr.setid(js.value("id", -1));
                usr.setname(js.value("name", ""));
                usr.setstate(js.value("state", "offline"));
                usr.setRole(js.value("role", "normal"));
                grp.getusers().push_back(usr);
            }
            m_currentUserGroupList.push_back(grp);
        }
    }

    // 显示登录用户的基本信息
    showCurrentUserData();

    // 待处理的好友申请
    if(resjs.contains("friendrequests") && resjs["friendrequests"].is_array())
    {
        vector<string> vec5 = resjs["friendrequests"];
        for(string& str : vec5)
        {
            json js;
            if(!parseInner(str, js)) continue;
            int id = js.value("id", -1);
            cout << "待处理好友申请: [" << id << "] " << js.value("name", "") << "，同意: agreefriend:" << id << "，拒绝: rejectfriend:" << id << endl;
        }
    }

    // 待处理的入群申请（我是群主）
    if(resjs.contains("grouprequests") && resjs["grouprequests"].is_array())
    {
        vector<string> vec6 = resjs["grouprequests"];
        for(string& str : vec6)
        {
            json js;
            if(!parseInner(str, js)) continue;
            int gid = js.value("groupid", -1);
            int uid = js.value("userid", -1);
            cout << "待处理入群申请: 群[" << gid << "]" << js.value("groupname", "") << " 用户[" << uid << "]" << js.value("name", "") << "，同意: agreegroup:" << gid << ":" << uid << "，拒绝: rejectgroup:" << gid << ":" << uid << endl;
        }
    }

    // 显示当前用户的离线消息：私聊消息和群消息
    if(resjs.contains("offlinemsg") && resjs["offlinemsg"].is_array())
    {
        vector<string> vec4 = resjs["offlinemsg"];
        for(string& str : vec4)
        {
            json js;
            if(!parseInner(str, js)) continue;
            printChat(js);
        }
    }

    m_isLoginSuccess = true;
}

void ChatUI::printCmdResult(const json& js)
{
    lock_guard<recursive_mutex> lock(m_stateMutex);

    int forMsgid = js.value("for_msgid", 0);
    int err = js.value("errno", -1);
    string errmsg = js.value("errmsg", "");

    string op;
    switch(forMsgid)
    {
        case ADD_FRIEND_MSG:
            op = "好友申请";
            break;
        case FRIEND_RESPONSE_MSG:
            op = "好友申请处理";
            break;
        case DELETE_FRIEND_MSG:
            op = "删除好友";
            break;
        case ADD_GROUP_MSG:
            op = "入群申请";
            break;
        case GROUP_RESPONSE_MSG:
            op = "入群申请处理";
            break;
        case CREATE_GROUP_MSG:
            op = "创建群";
            break;
        case ONE_CHAT_MSG:
            op = "私聊";
            break;
        case GROUP_CHAT_MSG:
            op = "群聊";
            break;
        case LEAVE_GROUP_MSG:
            op = "退群";
            break;
        case KICK_MEMBER_MSG:
            op = "踢出群成员";
            break;
        case DISSOLVE_GROUP_MSG:
            op = "解散群";
            break;
        default:
            op = "操作";
            break;
    }

    cout << "[" << op << "] " << (err == 0 ? "成功" : "失败");
    if(!errmsg.empty())
    {
        cout << ": " << errmsg;
    }
    if(js.contains("groupid"))
    {
        cout << " 群id = " << js.value("groupid", 0);
    }
    cout << endl;

    // 操作成功后同步更新本地保存的群列表，避免界面残留过期数据
    if(err == 0)
    {
        int groupid = js.value("groupid", -1);
        if(forMsgid == LEAVE_GROUP_MSG || forMsgid == DISSOLVE_GROUP_MSG)
        {
            for(auto it = m_currentUserGroupList.begin(); it != m_currentUserGroupList.end(); ++it)
            {
                if(it->getid() == groupid)
                {
                    m_currentUserGroupList.erase(it);
                    break;
                }
            }
        }
        else if(forMsgid == KICK_MEMBER_MSG)
        {
            int uid = js.value("userid", -1);
            for(group& grp : m_currentUserGroupList)
            {
                if(grp.getid() == groupid)
                {
                    vector<groupuser>& users = grp.getusers();
                    for(auto it = users.begin(); it != users.end(); ++it)
                    {
                        if(it->getid() == uid)
                        {
                            users.erase(it);
                            break;
                        }
                    }
                    break;
                }
            }
        }
    }
}

void ChatUI::addfriend(const string& str)
{
    int friendid = atoi(str.c_str());
    json js;
    js["msgid"] = ADD_FRIEND_MSG;
    js["id"] = m_currentUser.getid();
    js["friendid"] = friendid;

    if(!m_client.sendJson(js))
    {
        cout << "send addfriend msg error" << endl;
    }
}

void ChatUI::chat(const string& str)
{
    size_t idx = str.find(':');
    if(string::npos == idx)
    {
        cout << "chat command invalid" << endl;
        return;
    }

    int friendid = atoi(str.substr(0, idx).c_str());
    string message = str.substr(idx + 1);

    json js;
    js["msgid"] = ONE_CHAT_MSG;
    js["id"] = m_currentUser.getid();
    js["name"] = m_currentUser.getname();
    js["to"] = friendid;
    js["msg"] = message;
    js["time"] = getCurrentTime();

    if(!m_client.sendJson(js))
    {
        cout << "send chat msg error" << endl;
    }
}

void ChatUI::creategroup(const string& str)
{
    size_t idx = str.find(':');
    if(string::npos == idx)
    {
        cout << "creategroup command invalid" << endl;
        return;
    }

    string groupname = str.substr(0, idx);
    string groupdesc = str.substr(idx + 1);

    json js;
    js["msgid"] = CREATE_GROUP_MSG;
    js["id"] = m_currentUser.getid();
    js["groupname"] = groupname;
    js["groupdesc"] = groupdesc;

    if(!m_client.sendJson(js))
    {
        cout << "send creategroup msg error" << endl;
    }
}

void ChatUI::addgroup(const string& str)
{
    int groupid = atoi(str.c_str());
    json js;
    js["msgid"] = ADD_GROUP_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;

    if(!m_client.sendJson(js))
    {
        cout << "send addgroup msg error" << endl;
    }
}

void ChatUI::groupchat(const string& str)
{
    size_t idx = str.find(':');
    if(string::npos == idx)
    {
        cout << "groupchat command invalid" << endl;
        return;
    }

    int groupid = atoi(str.substr(0, idx).c_str());
    string message = str.substr(idx + 1);

    json js;
    js["msgid"] = GROUP_CHAT_MSG;
    js["id"] = m_currentUser.getid();
    js["name"] = m_currentUser.getname();
    js["groupid"] = groupid;
    js["msg"] = message;
    js["time"] = getCurrentTime();

    if(!m_client.sendJson(js))
    {
        cout << "send groupchat msg error" << endl;
    }
}

void ChatUI::loginout(const string& str)
{
    (void)str;

    json js;
    js["msgid"] = LOGINOUT_MSG;
    js["id"] = m_currentUser.getid();

    if(!m_client.sendJson(js))
    {
        cout << "send loginout msg error" << endl;
        return;
    }

    {
        lock_guard<recursive_mutex> lock(m_stateMutex);
        m_currentUser = user();
        m_currentUserFriendList.clear();
        m_currentUserGroupList.clear();
    }
    m_isMainMenuRunning = false;
}

void ChatUI::agreefriend(const string& str)
{
    int friendid = atoi(str.c_str());
    json js;
    js["msgid"] = FRIEND_RESPONSE_MSG;
    js["id"] = m_currentUser.getid();
    js["friendid"] = friendid;
    js["accept"] = true;

    if(!m_client.sendJson(js))
    {
        cout << "send agreefriend msg error" << endl;
    }
}

void ChatUI::rejectfriend(const string& str)
{
    int friendid = atoi(str.c_str());
    json js;
    js["msgid"] = FRIEND_RESPONSE_MSG;
    js["id"] = m_currentUser.getid();
    js["friendid"] = friendid;
    js["accept"] = false;

    if(!m_client.sendJson(js))
    {
        cout << "send rejectfriend msg error" << endl;
    }
}

void ChatUI::deletefriend(const string& str)
{
    int friendid = atoi(str.c_str());
    json js;
    js["msgid"] = DELETE_FRIEND_MSG;
    js["id"] = m_currentUser.getid();
    js["friendid"] = friendid;

    if(!m_client.sendJson(js))
    {
        cout << "send deletefriend msg error" << endl;
    }
}

void ChatUI::agreegroup(const string& str)
{
    int groupid = 0;
    int userid = 0;
    if(!parseTwoIds(str, groupid, userid))
    {
        cout << "agreegroup command invalid, format groupid:userid" << endl;
        return;
    }

    json js;
    js["msgid"] = GROUP_RESPONSE_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;
    js["userid"] = userid;
    js["accept"] = true;

    if(!m_client.sendJson(js))
    {
        cout << "send agreegroup msg error" << endl;
    }
}

void ChatUI::rejectgroup(const string& str)
{
    int groupid = 0;
    int userid = 0;
    if(!parseTwoIds(str, groupid, userid))
    {
        cout << "rejectgroup command invalid, format groupid:userid" << endl;
        return;
    }

    json js;
    js["msgid"] = GROUP_RESPONSE_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;
    js["userid"] = userid;
    js["accept"] = false;

    if(!m_client.sendJson(js))
    {
        cout << "send rejectgroup msg error" << endl;
    }
}

void ChatUI::leavegroup(const string& str)
{
    int groupid = atoi(str.c_str());
    json js;
    js["msgid"] = LEAVE_GROUP_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;

    if(!m_client.sendJson(js))
    {
        cout << "send leavegroup msg error" << endl;
    }
}

void ChatUI::kickmember(const string& str)
{
    int groupid = 0;
    int userid = 0;
    if(!parseTwoIds(str, groupid, userid))
    {
        cout << "kickmember command invalid, format groupid:userid" << endl;
        return;
    }

    json js;
    js["msgid"] = KICK_MEMBER_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;
    js["userid"] = userid;

    if(!m_client.sendJson(js))
    {
        cout << "send kickmember msg error" << endl;
    }
}

void ChatUI::dissolvegroup(const string& str)
{
    int groupid = atoi(str.c_str());
    json js;
    js["msgid"] = DISSOLVE_GROUP_MSG;
    js["id"] = m_currentUser.getid();
    js["groupid"] = groupid;

    if(!m_client.sendJson(js))
    {
        cout << "send dissolvegroup msg error" << endl;
    }
}