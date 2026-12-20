#include "redis.h"
#include "config.h"
#include <iostream>
using namespace std;

Redis::~Redis()
{
    if(m_publishContext != nullptr)
    {
        redisFree(m_publishContext);
    }
    if(m_subscribeContext != nullptr)
    {
        redisFree(m_subscribeContext);
    }
}

bool Redis::connect()
{
    const auto& r = getServerConfig().redis;
    m_publishContext = redisConnect(r.host.c_str(), r.port);
    if(m_publishContext == nullptr)
    {
        cout << "connect redis false" << endl;
        return false;
    }

    m_subscribeContext = redisConnect(r.host.c_str(), r.port);
    if(m_subscribeContext == nullptr)
    {
        cout << "connect redis false" << endl;
        return false;
    }

    thread t([&](){
        observerChannelMessage();
    });
    t.detach();

    cout << "connect redis-server success" << endl;

    return true;
}

bool Redis::publish(int channel, string message)
{
    lock_guard<mutex> lock(m_publishMutex);
    redisReply* reply = (redisReply*)redisCommand(m_publishContext, "PUBLISH %d %s", channel, message.c_str());
    if(reply == nullptr)
    {
        cout << "publish command false" << endl;
        return false;
    }
    freeReplyObject(reply);
    return true;
}

bool Redis::subscribe(int channel)
{
    lock_guard<mutex> lock(m_subscribeMutex);
    if(REDIS_ERR == redisAppendCommand(this->m_subscribeContext, "SUBSCRIBE %d", channel))
    {
        cout << "subscribe command false" << endl;
        return false;
    }
    int done = 0;
    while(!done)
    {
        if(REDIS_ERR == redisBufferWrite(this->m_subscribeContext, &done))
        {
            cout << "subscribe command false" << endl;
            return false;
        }
    }

    return true;
}

bool Redis::unsubscribe(int channel)
{
    lock_guard<mutex> lock(m_subscribeMutex);
    if(REDIS_ERR == redisAppendCommand(this->m_subscribeContext, "UNSUBSCRIBE %d", channel))
    {
        cout << "unsubscribe command false" << endl;
        return false;
    }
    int done = 0;
    while(!done)
    {
        if(REDIS_ERR == redisBufferWrite(this->m_subscribeContext, &done))
        {
            cout << "unsubscribe command false" << endl;
            return false;
        }
    }

    return true;
}

void Redis::observerChannelMessage()
{
    redisReply* reply = nullptr;
    while(REDIS_OK == redisGetReply(this->m_subscribeContext, (void**)&reply))
    {
        if(reply != nullptr && reply->element[2] != nullptr && reply->element[2]->str != nullptr)
        {
            function<void(int, string)> handler;
            {
                lock_guard<mutex> lock(m_handlerMutex);
                handler = m_notifyMessageHandler;
            }
            if(handler)
            {
                handler(atoi(reply->element[1]->str), reply->element[2]->str);
            }
        }
        freeReplyObject(reply);
        reply = nullptr;
    }
}

void Redis::initNotifyHandler(function<void(int, string)> fn)
{
    lock_guard<mutex> lock(m_handlerMutex);
    this->m_notifyMessageHandler = fn;
}