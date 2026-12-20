#pragma once

#include "hiredis/hiredis.h"
#include <thread>
#include <functional>
#include <mutex>
using namespace std;

class Redis{
public:
    Redis():m_publishContext(nullptr),
            m_subscribeContext(nullptr) {}

    ~Redis();

    // 连接 redis 服务器
    bool connect();

    // 向 redis 指定的通道 channel 发布消息
    bool publish(int channel, string message);

    // 向 redis 指定的通道 subscribe 订阅消息
    bool subscribe(int channel);

    // 向 redis 指定的通道 unsubscribe 取消订阅消息
    bool unsubscribe(int channel);

    // 在独立线程中接收订阅通道中的消息
    void observerChannelMessage();

    // 初始化向业务层上报通道消息的回调对象
    void initNotifyHandler(function<void(int, string)> fn);

private:
    // hiredis 同步上下文对象，负责 publish 消息
    redisContext* m_publishContext;

    // hiredis 同步上下文对象，负责 subscribe 消息
    redisContext* m_subscribeContext;

    // 回调操作，收到订阅的消息，给 service 层上报
    function<void(int, string)> m_notifyMessageHandler; 

    mutex m_publishMutex;
    mutex m_subscribeMutex;
    mutex m_handlerMutex;
};