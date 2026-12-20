#pragma once

#include "ChatClient.h"
#include "user.h"
#include "group.h"
#include <semaphore.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// 客户端界面与业务状态
//   - 负责登录/注册/聊天主菜单以及各命令的解析和发送
//   - 接收 ChatClient 回调的消息（网络线程），更新本地状态并通知主线程
class ChatUI {
public:
    explicit ChatUI(ChatClient& client);
    ~ChatUI();

    // 以下两个由 ChatClient 的网络线程调用
    void onMessage(const json& js);
    void onConnection(bool connected);

    // 主线程
    // 等待第一次连接建立
    bool waitConnected(int seconds);

    // 主线程：顶层菜单（登录 / 注册 / 退出）
    int run();

private:
    // 菜单与响应处理
    void mainMenu();
    void showCurrentUserData();
    void help();
    void printCmdResult(const json& js);
    void doRegResponse(const json& resjs);
    void doLoginResponse(const json& resjs);

    // 命令处理函数
    void chat(const std::string& str);
    void addfriend(const std::string& str);
    void creategroup(const std::string& str);
    void addgroup(const std::string& str);
    void groupchat(const std::string& str);
    void loginout(const std::string& str);
    void agreefriend(const std::string& str);
    void rejectfriend(const std::string& str);
    void deletefriend(const std::string& str);
    void agreegroup(const std::string& str);
    void rejectgroup(const std::string& str);
    void leavegroup(const std::string& str);
    void kickmember(const std::string& str);
    void dissolvegroup(const std::string& str);

    // 等待登录 / 注册响应
    bool waitResponse(int seconds);

    ChatClient& m_client;

    user m_currentUser;
    std::vector<user> m_currentUserFriendList;
    std::vector<group> m_currentUserGroupList;

    sem_t m_rwsem;   // 登录 / 注册响应
    sem_t m_connSem; // 连接建立
    std::atomic_bool m_isLoginSuccess{false};
    std::atomic_bool m_connected{false};
    bool m_isMainMenuRunning = false;

    // 主线程与网络线程都会访问会话状态，用递归锁保护
    std::recursive_mutex m_stateMutex;

    std::unordered_map<std::string, std::string> m_commandMap;
    std::unordered_map<std::string, std::function<void(const std::string&)>> m_commandHandlerMap;
};