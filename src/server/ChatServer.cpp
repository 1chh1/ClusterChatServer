#include "ChatServer.h"
#include "ChatService.h"
#include "json.hpp"
#include <muduo/base/Logging.h>
#include <cstdint>
#include <functional>
#include <string>
using namespace std;
using namespace placeholders;
using json = nlohmann::json;

namespace{
// 帧格式，4 字节大端 body 长度 + body
const size_t kHeaderLen = sizeof(int32_t);
const size_t kMaxBodyLen = 64 * 1024;   // 单条消息上限 64KB
}

ChatServer::ChatServer(EventLoop* loop, const InetAddress& listenAddr, const string& nameArg):m_server(loop, listenAddr, nameArg),
                                                                                              m_loop(loop)
{
    // 注册连接断开回调
    m_server.setConnectionCallback(std::bind(&ChatServer::onConnection, this, _1));

    // 注册用户读写事件回调
    m_server.setMessageCallback(std::bind(&ChatServer::onMessage, this, _1, _2, _3));

    m_server.setThreadNum(3);
}

void ChatServer::start()
{
    m_server.start();
}

void ChatServer::onConnection(const TcpConnectionPtr& conn)
{
    if(!conn->connected())
    {
        ChatService::instance()->clientCloseException(conn);
        conn->shutdown();
    }
}

void ChatServer::onMessage(const TcpConnectionPtr& conn, Buffer* buffer, Timestamp time)
{
    // 循环处理缓冲区里所有完整的帧（解决粘包/半包）
    while(buffer->readableBytes() >= kHeaderLen)
    {
        // peekInt32 按大端（网络字节序）读取 4 字节长度，但不移动读指针
        // 校验通过后才会真正消费掉帧头
        int32_t bodyLen = buffer->peekInt32();
        if(bodyLen <= 0 || static_cast<size_t>(bodyLen) > kMaxBodyLen)
        {
            // 帧长度非法说明后续字节的边界已不可信，直接关闭连接
            // 打印来源地址便于定位异常的客户端
            LOG_ERROR << "invalid frame length " << bodyLen << " from " << conn->peerAddress().toIpPort();
            conn->shutdown();
            return;
        }

        if(buffer->readableBytes() < kHeaderLen + static_cast<size_t>(bodyLen))
        {
            break; // 半包，等下一次读事件
        }

        // 帧已完整：先消费 4 字节帧头，再取出 body
        buffer->retrieve(kHeaderLen);
        string body = buffer->retrieveAsString(static_cast<size_t>(bodyLen));

        json js;
        try
        {
            js = json::parse(body);
        }
        catch(const std::exception& e)
        {
            LOG_ERROR << "json parse error: " << e.what() << " body: " << body;
            continue;   // 丢弃这一个坏包，不影响同一连接上的后续消息
        }

        // 校验消息结构，保证后面 get<int>() 不会抛异常
        if(!js.is_object() || !js.contains("msgid") || !js["msgid"].is_number_integer())
        {
            LOG_ERROR << "invalid message (missing msgid): " << body;
            continue;
        }

        // 取出消息类型，查表找到处理函数；handler 在当前 IO 线程中同步执行
        int msgid = js["msgid"].get<int>();
        auto msgHandler = ChatService::instance()->getHandler(msgid);
        msgHandler(conn, js, time);
    }
}
