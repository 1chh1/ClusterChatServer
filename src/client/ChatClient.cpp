#include "ChatClient.h"
#include <muduo/base/Logging.h>
#include <arpa/inet.h>
#include <cstdint>
#include <exception>
#include <string>
#include <utility>

using namespace std;
using namespace muduo;
using namespace muduo::net;

namespace{
const size_t kHeaderLen = sizeof(uint32_t);
const uint32_t kMaxBodyLen = 64 * 1024;
}

ChatClient::ChatClient(EventLoop* loop, const InetAddress& serverAddr, const string& name):m_tcpClient(loop, serverAddr, name)
{
    m_tcpClient.setConnectionCallback([this](const TcpConnectionPtr& conn){ 
        onConnection(conn);
    });

    m_tcpClient.setMessageCallback([this](const TcpConnectionPtr& conn, Buffer* buffer, Timestamp time){
        onMessage(conn, buffer, time);
    });
}

void ChatClient::connect()
{
    m_tcpClient.connect();
}

void ChatClient::disconnect()
{
    m_tcpClient.disconnect();
}

void ChatClient::setMessageCallback(MessageCallback cb)
{
    lock_guard<mutex> lock(m_callbackMutex);
    m_messageCallback = std::move(cb);
}

void ChatClient::setConnectionCallback(ConnectionCallback cb)
{
    lock_guard<mutex> lock(m_callbackMutex);
    m_connectionCallback = std::move(cb);
}

void ChatClient::onConnection(const TcpConnectionPtr& conn)
{
    bool connected = conn->connected();
    {
        lock_guard<mutex> lock(m_connMutex);
        if(connected)
        {
            m_conn = conn;
        }
        else
        {
            m_conn.reset();
        }
    }

    ConnectionCallback cb;
    {
        lock_guard<mutex> lock(m_callbackMutex);
        cb = m_connectionCallback;
    }
    if(cb)
    {
        cb(connected);
    }
}

void ChatClient::onMessage(const TcpConnectionPtr& conn, Buffer* buffer, Timestamp time)
{
    (void)time;

    // 循环处理缓冲区里所有完整的帧；半包会留在 Buffer 里等下一次调用
    while(buffer->readableBytes() >= kHeaderLen)
    {
        // peek 不移动读指针，校验长度通过后再真正消费
        int32_t bodyLen = buffer->peekInt32();
        if(bodyLen <= 0 || static_cast<size_t>(bodyLen) > kMaxBodyLen)
        {
            LOG_ERROR << "invalid frame length: " << bodyLen;
            conn->shutdown();
            return;
        }
        if(buffer->readableBytes() < kHeaderLen + static_cast<size_t>(bodyLen))
        {
            break; // 半包，等下一次读事件
        }

        buffer->retrieve(kHeaderLen);
        string body = buffer->retrieveAsString(static_cast<size_t>(bodyLen));

        try
        {
            json js = json::parse(body);

            MessageCallback cb;
            {
                lock_guard<mutex> lock(m_callbackMutex);
                cb = m_messageCallback;
            }
            if(cb)
            {
                cb(js);
            }
        }
        catch(const std::exception& e)
        {
            // 单条消息解析或处理失败，不影响后续消息
            LOG_ERROR << "parse message failed: " << e.what();
        }
    }
}

bool ChatClient::sendJson(const json& js)
{
    TcpConnectionPtr conn;
    {
        lock_guard<mutex> lock(m_connMutex);
        conn = m_conn;
    }
    if(!conn || !conn->connected())
    {
        return false;
    }

    string body = js.dump();
    if(body.size() > kMaxBodyLen)
    {
        return false;
    }

    uint32_t len = htonl(static_cast<uint32_t>(body.size()));
    string frame;
    frame.reserve(kHeaderLen + body.size());
    frame.append(reinterpret_cast<const char*>(&len), kHeaderLen);
    frame.append(body);

    conn->send(frame);
    return true;
}