#include "ChatServer.h"
#include "ChatService.h"
#include "config.h"
#include <iostream>
#include <signal.h>
using namespace std;

void resetHandler(int op)
{
    ChatService::instance()->reset();
    exit(0);
}

int main(int argc, char* argv[])
{
    signal(SIGINT, resetHandler);

    if(argc < 3)
    {
        cout << "example : ./ChatSever 127.0.0.1 6000" << endl;
        return -1;
    }

    string ip = argv[1];
    uint16_t port = static_cast<uint16_t>(atoi(argv[2]));

    std::string configPath = (argc >= 4) ? argv[3] : "config/server.json";
    if(!loadServerConfig(configPath))
    {
        return -1;
    }

    EventLoop loop;
    InetAddress addr(ip, port);
    ChatServer server(&loop, addr, "ChatServer");

    server.start();
    loop.loop();

    return 0;
}
