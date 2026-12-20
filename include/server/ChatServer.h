#pragma once

// 聊天服务器的网络层封装：把 muduo 的 TcpServer 事件回调转交给 ChatService

#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>
using namespace muduo;
using namespace muduo::net;

// 聊天服务器的主类
class ChatServer{
public:
    // 初始化聊天服务器对象
    ChatServer(EventLoop* loop, const InetAddress& listenAddr, const string& nameArg);

    // 启动服务
    // 内部调用 TcpServer::start
    // 启动 IO 线程池并开始监听
    void start();

private:
    // 连接事件回调：连接断开时触发业务层的清理逻辑
    void onConnection(const TcpConnectionPtr&);
    // 消息回调：从连接缓冲区拆帧、解析 JSON，并按 msgid 分发给 ChatService
    void onMessage(const TcpConnectionPtr&, Buffer*, Timestamp);

    TcpServer m_server;
    EventLoop* m_loop;
};
