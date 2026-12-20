#pragma once

enum MsgType{
    LOGIN_MSG = 1, // 登录消息
    LOGIN_MSG_ACK, // 登录响应消息
    REG_MSG,  // 注册消息
    REG_MSG_ACK, // 注册响应消息
    ONE_CHAT_MSG, // 聊天消息
    ADD_FRIEND_MSG, // 添加好友消息
    CREATE_GROUP_MSG, // 创建群组
    ADD_GROUP_MSG, // 加入群组
    GROUP_CHAT_MSG, // 群聊天
    LOGINOUT_MSG, // 注销消息
    CMD_RESULT, // 通用命令结果
    FRIEND_APPLY_NOTIFY, // 服务器 -> 被申请者
    FRIEND_RESPONSE_MSG, // 被申请者 -> 服务器
    FRIEND_RESPONSE_NOTIFY, // 服务器 -> 申请者
    DELETE_FRIEND_MSG, // 客户端 -> 服务器
    DELETE_FRIEND_NOTIFY, // 服务器 -> 被删除者
    GROUP_APPLY_NOTIFY, // 服务器 -> 群主
    GROUP_RESPONSE_MSG, // 群主 -> 服务器
    GROUP_RESPONSE_NOTIFY, // 服务器 -> 申请者
    LEAVE_GROUP_MSG, // 成员退出群聊
    KICK_MEMBER_MSG, // 群主踢出成员
    DISSOLVE_GROUP_MSG, // 群主解散群
    GROUP_MEMBER_REMOVED_NOTIFY, // 服务器 -> 群内其余成员：有人退群 / 被踢
    GROUP_KICKED_NOTIFY, // 服务器 -> 被踢出的成员
    GROUP_DISSOLVED_NOTIFY // 服务器 -> 群内其余成员：群已解散
};

// 错误码
enum Errno{
    ERR_OK, // 成功
    ERR_LOGIN_FAILED, // 用户名或密码错误
    ERR_ALREADY_LOGIN, // 已登录
    ERR_BAD_REQUEST, // 参数不合法
    ERR_NOT_FRIEND, // 不是好友
    ERR_ALREADY_FRIEND, // 已经是好友
    ERR_SELF_OPERATION, // 对自己操作
    ERR_NOT_FOUND, // 对象不存在
    ERR_ALREADY_PENDING, // 已有待处理申请
    ERR_NO_PENDING, // 没有待处理申请
    ERR_NO_PERMISSION, // 没有权限
    ERR_ALREADY_MEMBER, // 已经是群成员
    ERR_DB, // 数据库操作失败
    ERR_NOT_LOGIN, // 尚未登录
    ERR_NOT_MEMBER // 不是该群成员
};