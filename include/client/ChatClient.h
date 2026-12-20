#pragma once

#include "json.hpp"
#include <muduo/net/TcpClient.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/Buffer.h>
#include <muduo/net/TcpConnection.h>
#include <muduo/net/InetAddress.h>
#include <muduo/base/Timestamp.h>
#include <functional>
#include <mutex>
#include <string>

using json = nlohmann::json;

// 客户端网络层：封装 muduo 的 TcpClient
// 只负责建立连接、收发数据帧，并把解析出的 JSON 回调给上层
class ChatClient {
public:
    using MessageCallback = std::function<void(const json&)>;
    using ConnectionCallback = std::function<void(bool connected)>;

    ChatClient(muduo::net::EventLoop* loop, const muduo::net::InetAddress& serverAddr, const std::string& name);

    void connect();
    void disconnect();

    void setMessageCallback(MessageCallback cb);
    void setConnectionCallback(ConnectionCallback cb);

    bool sendJson(const json& js);

private:
    void onConnection(const muduo::net::TcpConnectionPtr& conn);
    void onMessage(const muduo::net::TcpConnectionPtr& conn, muduo::net::Buffer* buffer, muduo::Timestamp time);

    muduo::net::TcpClient m_tcpClient;
    muduo::net::TcpConnectionPtr m_conn; // 当前连接，用 m_connMutex 保护
    std::mutex m_connMutex;

    std::mutex m_callbackMutex; // 保护两个回调，避免退出时回调被并发读写
    MessageCallback m_messageCallback;
    ConnectionCallback m_connectionCallback;
};