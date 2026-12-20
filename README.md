# ClusterChatServer

> 一个基于 muduo 的 C++ 集群聊天服务器：支持账号、好友、私聊、群组、离线消息，以及基于 Redis Pub/Sub 的跨服务器通信。

## 项目简介

ClusterChatServer 是一个 C++ 服务端学习项目。服务端用 muduo 处理 TCP 连接，自己实现定长的消息帧协议和业务分发，数据持久化使用 MySQL；多台 ChatServer 通过 Redis 的发布/订阅实现跨服务器消息投递，前端可以用 nginx 的 stream 模块做 TCP 负载均衡。

项目参考了集群聊天服务器的课程设计，但在协议、模块划分、好友/群管理、连接身份、客户端 muduo 化和配置外置等方面做了自己的实现和扩展。

## 功能

- **账号**：注册、登录、注销；用户 id 绑定在连接上下文里，业务以连接身份为准
- **好友**：好友申请、同意/拒绝、删除好友；申请状态持久化在 `friend_request` 表
- **私聊**：只有好友可以私聊；对方在线直接转发，跨服务器走 Redis，离线则写离线消息
- **群组**：创建群、入群申请、群主审批、群聊、成员退群、群主踢人、群主解散群
- **离线消息**：登录时一次性下发未送达的私聊/群聊消息
- **在线通知**：好友申请/处理结果、入群申请/审批结果、退群/被踢/群解散等实时通知
- **集群**：多个 ChatServer 共享 MySQL 和 Redis；用户登录时订阅自己的频道，跨服消息通过 Redis 转发
- **负载均衡**：支持 nginx `stream` 的 TCP 转发（可选）
- **客户端**：基于 muduo 的 `TcpClient`，拆成 `ChatClient`（网络）和 `ChatUI`（界面与业务状态）两层
- **配置外置**：MySQL、Redis 的连接信息从代码中移到了 `config/server.json`

## 技术栈

- C++（GCC 13）
- [muduo](https://github.com/chenshuo/muduo)：服务端与客户端共用的网络库
- MySQL 8 + MySQL C API
- Redis 7 + hiredis：跨服 Pub/Sub
- nlohmann/json（仓库内单头文件 `json.hpp`）
- nginx stream（可选，TCP 负载均衡）
- CMake

## 整体架构

```text
ChatClient（main / ChatUI / ChatClient(muduo)）
  │ TCP，4 字节长度 + JSON
  ▼
nginx stream（可选，8000 → 6000/6006）
  │
  ▼
ChatServer（muduo TcpServer：收帧 → 校验长度 → JSON 解析 → 按 msgid 分发）
  │
  ▼
ChatService（单例，业务层：登录/注册、好友、私聊、群聊、通知、注销）
  ├── model 层 → MySQL（用户、好友、群、离线消息）
  └── Redis Pub/Sub（跨 ChatServer 的消息与通知）
```

### 服务端分层

- `ChatServer`：只负责网络层。用 muduo 收字节，按 `4 字节大端长度 + JSON body` 拆帧，解析 JSON、检查 `msgid`，然后调用 `ChatService` 的 handler。
- `ChatService`：业务层。构造时把 `msgid` 和对应成员函数注册到 `m_msgHandlerMap`，用回调分发。实现按业务域拆成四个文件：
  - `ChatService.cpp`：单例、分发、发送、登录/注册/注销/断线清理
  - `ChatServiceChat.cpp`：私聊
  - `ChatServiceFriend.cpp`：好友申请、审批、删除
  - `ChatServiceGroup.cpp`：群组相关
- `model` 层：每种表一个 model 类，封装 SQL；方法内临时建立 MySQL 连接。
- `Redis` 类：两条 hiredis 连接，一条负责 `PUBLISH`，一条负责 `SUBSCRIBE` + 读线程。

### 客户端分层

- `src/client/main.cpp`：创建 `EventLoopThread`、`ChatClient`、`ChatUI`，设置回调。
- `ChatClient`：muduo `TcpClient` 的封装，只处理连接、收发帧、`sendJson`，通过回调把 JSON 交给上层。
- `ChatUI`：登录/注册/聊天菜单、命令分发、登录响应、通知处理、好友和群列表等界面状态。
- 客户端和服务端共用消息类型与错误码定义：`include/server/public.h`。

## 目录结构

```text
ClusterChatServer/
├── CMakeLists.txt
├── config/
│   └── server.example.json        # 配置模板，复制为 server.json 使用
├── include/
│   ├── client/
│   │   ├── ChatClient.h           # 客户端网络层
│   │   └── ChatUI.h               # 客户端界面/业务状态
│   └── server/
│       ├── ChatServer.h
│       ├── ChatService.h
│       ├── config.h
│       ├── public.h               # 消息类型 MsgType、错误码 Errno
│       ├── db/db.h
│       ├── model/                 # user/friend/group/... 数据访问
│       └── redis/redis.h
├── src/
│   ├── client/
│   │   ├── main.cpp
│   │   ├── ChatClient.cpp
│   │   └── ChatUI.cpp
│   └── server/
│       ├── main.cpp
│       ├── ChatServer.cpp
│       ├── ChatService.cpp
│       ├── ChatServiceChat.cpp
│       ├── ChatServiceFriend.cpp
│       ├── ChatServiceGroup.cpp
│       ├── config.cpp
│       ├── db/db.cpp
│       ├── model/
│       └── redis/redis.cpp
├── json.hpp
├── .gitignore
└── README.md
```

## 快速开始

### 1. 环境准备

以 Ubuntu 24.04 为例，需要：

- g++ 13+、CMake 3.15+
- muduo（编译安装，默认在 `/usr/local`）
- `libmysqlclient-dev`
- `libhiredis-dev`
- `libboost-dev`（muduo / `boost::any` 使用）
- `mysql-server`、`redis-server`
- 可选：nginx + `libnginx-mod-stream`

```bash
sudo apt install g++ cmake libmysqlclient-dev libhiredis-dev libboost-dev \
                 mysql-server redis-server nginx libnginx-mod-stream
```

`muduo` 需要单独按它的 README 编译安装。

### 2. 初始化数据库

创建数据库 `chat`，然后建表：

```sql
CREATE DATABASE IF NOT EXISTS chat DEFAULT CHARACTER SET utf8mb4;
USE chat;

CREATE TABLE IF NOT EXISTS user (
    id INT NOT NULL AUTO_INCREMENT,
    name VARCHAR(50) NOT NULL,
    password VARCHAR(50) NOT NULL,
    state ENUM('online','offline') DEFAULT 'offline',
    PRIMARY KEY (id),
    UNIQUE KEY name (name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS friend (
    userid INT NOT NULL,
    friendid INT NOT NULL,
    PRIMARY KEY (userid, friendid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS friend_request (
    id INT NOT NULL AUTO_INCREMENT,
    fromid INT NOT NULL,
    toid INT NOT NULL,
    status ENUM('pending','accepted','rejected') NOT NULL DEFAULT 'pending',
    createtime DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    UNIQUE KEY uk_from_to (fromid, toid),
    KEY idx_to_status (toid, status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS allgroup (
    id INT NOT NULL AUTO_INCREMENT,
    groupname VARCHAR(50) NOT NULL,
    groupdesc VARCHAR(200) DEFAULT '',
    PRIMARY KEY (id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS groupuser (
    groupid INT NOT NULL,
    userid INT NOT NULL,
    grouprole ENUM('creator','normal') DEFAULT 'normal',
    PRIMARY KEY (groupid, userid)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS group_request (
    id INT NOT NULL AUTO_INCREMENT,
    groupid INT NOT NULL,
    userid INT NOT NULL,
    status ENUM('pending','accepted','rejected') NOT NULL DEFAULT 'pending',
    createtime DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    UNIQUE KEY uk_group_user (groupid, userid),
    KEY idx_group_status (groupid, status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS offlinemessage (
    id INT NOT NULL AUTO_INCREMENT,
    userid INT NOT NULL,
    message TEXT NOT NULL,
    PRIMARY KEY (id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
```

### 3. 配置

复制配置模板，然后填入自己的 MySQL、Redis 连接信息：

```bash
cp config/server.example.json config/server.json
```

```json
{
    "mysql": {
        "host": "127.0.0.1",
        "port": 3306,
        "user": "chat_app",
        "password": "CHANGE_ME",
        "database": "chat"
    },
    "redis": {
        "host": "127.0.0.1",
        "port": 6379
    }
}
```

`config/server.json` 已写入 `.gitignore`，不要提交真实密码到仓库。

### 4. 编译

```bash
cmake -S . -B build
cmake --build build -j4
```

产物：

- `bin/ChatServer`
- `bin/ChatClient`

### 5. 启动

```bash
# 1. 确保 MySQL 和 Redis 已启动
redis-cli ping

# 2. 在项目根目录启动服务端（默认读取 config/server.json）
./bin/ChatServer 127.0.0.1 6000

# 也可以显式指定配置文件
./bin/ChatServer 127.0.0.1 6000 config/server.json

# 3. 启动客户端
./bin/ChatClient 127.0.0.1 6000
```

客户端命令：

- `help`
- `addfriend:<friendid>`
- `agreefriend:<friendid>` / `rejectfriend:<friendid>` / `deletefriend:<friendid>`
- `chat:<friendid>:<message>`
- `creategroup:<groupname>:<groupdesc>`
- `addgroup:<groupid>`
- `agreegroup:<groupid>:<userid>` / `rejectgroup:<groupid>:<userid>`
- `groupchat:<groupid>:<message>`
- `leavegroup:<groupid>`
- `kickmember:<groupid>:<userid>`
- `dissolvegroup:<groupid>`
- `loginout`

## 可选：用 nginx 做 TCP 负载均衡

先启动两台 ChatServer（都连同一个 MySQL 和 Redis）：

```bash
./bin/ChatServer 127.0.0.1 6000 &
./bin/ChatServer 127.0.0.1 6006 &
```

在 `/etc/nginx/nginx.conf` 的顶层（与 `http` 同级）加入：

```nginx
stream {
    upstream chat_servers {
        server 127.0.0.1:6000 weight=1 max_fails=3 fail_timeout=30s;
        server 127.0.0.1:6006 weight=1 max_fails=3 fail_timeout=30s;
    }

    server {
        listen 8000;
        proxy_pass chat_servers;
    }
}
```

确认 nginx 已加载 stream 模块（Ubuntu 安装 `libnginx-mod-stream` 后会在 `/etc/nginx/modules-enabled/` 下生成配置）：

```bash
sudo nginx -t
sudo systemctl reload nginx
./bin/ChatClient 127.0.0.1 8000
```

客户端连 8000 就是走 nginx；两台后端之间由 Redis Pub/Sub 完成跨服转发。

## 协议

一条帧的格式：

```text
[4 字节大端长度][UTF-8 JSON body]
```

- 长度是 body 的字节数，最大 64 KB；
- 收发两端都基于 muduo `Buffer` 处理粘包/半包；
- 非法长度会关闭连接，非法 JSON 丢弃当前消息；
- 消息类型（`MsgType`）和错误码（`Errno`）定义在 `include/server/public.h`，新增类型必须追加在枚举末尾，不能插入已有值中间。

类型大致分为：

- 登录/注册/注销：`LOGIN_MSG`、`LOGIN_MSG_ACK`、`REG_MSG`、`REG_MSG_ACK`、`LOGINOUT_MSG`
- 聊天：`ONE_CHAT_MSG`、`GROUP_CHAT_MSG`
- 好友：`ADD_FRIEND_MSG`、`FRIEND_APPLY_NOTIFY`、`FRIEND_RESPONSE_MSG`、`FRIEND_RESPONSE_NOTIFY`、`DELETE_FRIEND_MSG`、`DELETE_FRIEND_NOTIFY`
- 群组：`CREATE_GROUP_MSG`、`ADD_GROUP_MSG`、`GROUP_APPLY_NOTIFY`、`GROUP_RESPONSE_MSG`、`GROUP_RESPONSE_NOTIFY`、`LEAVE_GROUP_MSG`、`KICK_MEMBER_MSG`、`DISSOLVE_GROUP_MSG`、`GROUP_MEMBER_REMOVED_NOTIFY`、`GROUP_KICKED_NOTIFY`、`GROUP_DISSOLVED_NOTIFY`
- 通用结果：`CMD_RESULT`（带 `for_msgid`、`errno`、`errmsg`）

## 几个设计要点

- **网络与业务解耦**：`ChatServer` 不知道好友、群聊是什么；它只拆帧、解析、查表分发。`ChatService` 不知道 Buffer/EventLoop，只接收 `TcpConnectionPtr + JSON`。
- **连接身份**：登录成功后 `conn->setContext(userid)`，后续操作通过 `getLoginUserId(conn)` 获取用户；客户端请求里的 `id` 仅作兼容字段，不能被冒充。
- **统一通知投递**：本服务器在线就 `sendJson`，不在就发到目标用户的 Redis 频道；接收端在 `handleRedisSubscribeMessage` 中补帧后发送。
- **申请状态机**：好友和入群都不是直接落关系，而是先写 pending 申请；同意时在事务里改申请状态并写关系/成员。
- **群管理**：群主不能退群（要先解散）；踢人、退群、解散都有对应通知；解散群用事务删除申请、成员、群记录。
- **客户端重构**：主线程只读键盘和发请求，网络线程负责接收；登录/注册用信号量等待响应；注销后清空状态、返回登录页，不会出现老式客户端“主线程和读线程抢 recv”的卡死。
- **配置外置**：MySQL、Redis 从 `config/server.json` 读取；仓库里只提交模板。

## 已知限制

这是一个学习项目，不是生产级 IM 服务：

- 没有应用层心跳；只靠 TCP 断开来判断下线，异常断网时可能残留 online 状态
- 没有业务 ACK、消息重传、客户端排序、永久历史消息、消息撤回、消息加密
- SQL 仍通过字符串拼接构造，存在注入风险；密码明文存储；数据库错误日志可能打印完整 SQL
- 连接/登录状态存在并发竞态；`createGroup` 的两步写入未放在同一事务
- 数据库访问在 IO 线程中同步执行，每次操作新建连接；没有连接池、异步 DB、限流
- 没有仓库内置的自动化测试；主要是手工和临时脚本验证

如果继续扩展，比较自然的方向是：参数化 SQL / 密码哈希、异常边界、心跳、消息确认与重传、历史消息与撤回、TLS、连接池和异步数据库访问。

## 致谢

- [muduo](https://github.com/chenshuo/muduo)（陈硕）
- 集群聊天服务器课程（施磊）
- nlohmann/json

本项目仅用于学习与交流。