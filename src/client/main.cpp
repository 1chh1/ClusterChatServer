#include "ChatClient.h"
#include "ChatUI.h"
#include <muduo/net/EventLoopThread.h>
#include <muduo/net/InetAddress.h>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace std;
using namespace muduo::net;

int main(int argc, char* argv[])
{
    if(argc < 3)
    {
        cout << "example : ./ChatClient 127.0.0.1 6000" << endl;
        return -1;
    }

    string ip = argv[1];
    uint16_t port = static_cast<uint16_t>(atoi(argv[2]));

    EventLoopThread loopThread;
    EventLoop* loop = loopThread.startLoop();

    int ret = 0;
    {
        InetAddress serverAddr(ip, port);
        ChatClient client(loop, serverAddr, "ChatClient");
        ChatUI ui(client);

        // 先设置回调，再发起连接
        client.setConnectionCallback([&ui](bool connected) { ui.onConnection(connected); });
        client.setMessageCallback([&ui](const json& js) { ui.onMessage(js); });

        client.connect();

        // TcpClient 连接是异步的，等连接建立（最多 10 秒）后再进入菜单
        if(!ui.waitConnected(10))
        {
            cout << "connect server timeout" << endl;
            ret = -1;
        }
        else
        {
            ret = ui.run();
        }

        // 退出前先摘掉回调，避免对象析构后仍有回调访问它们
        client.setMessageCallback(nullptr);
        client.setConnectionCallback(nullptr);
        client.disconnect();
    }

    loop->quit();
    return ret;
}