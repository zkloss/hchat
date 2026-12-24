#pragma once

#include <QJsonObject>
#include <QString>

struct UserInfo {
    int id = 0;
    QString username;
    QString email;
    QString nickname;
    QString signature;
    int status = 0;
};

struct FriendInfo {
    int userId = 0;
    QString username;
    QString nickname;
    QString signature;
    int status = 0;
};

struct FriendRequestInfo {
    int requestId = 0;
    int requesterId = 0;
    QString requesterUsername;
    QString requesterNickname;
    QString message;
    QString createdAt;
};

struct ConversationInfo {
    int conversationId = 0;
    int peerId = 0;
    QString peerNickname;
    QString peerUsername;
    QString lastContent;
    QString lastTime;
    int peerStatus = 0;
    int unreadCount = 0;
};

struct MessageInfo {
    int messageId = 0;
    int senderId = 0;
    QString senderName;
    QString content;
    QString createdAt;
};

inline UserInfo userFromJson(const QJsonObject& object) {
    UserInfo info;
    info.id = object.value("id").toInt(object.value("user_id").toInt());
    info.username = object.value("username").toString();
    info.email = object.value("email").toString();
    info.nickname = object.value("nickname").toString();
    info.signature = object.value("signature").toString();
    info.status = object.value("status").toInt();
    return info;
}

inline FriendInfo friendFromJson(const QJsonObject& object) {
    FriendInfo info;
    info.userId = object.value("user_id").toInt(object.value("id").toInt());
    info.username = object.value("username").toString();
    info.nickname = object.value("nickname").toString();
    info.signature = object.value("signature").toString();
    info.status = object.value("status").toInt();
    return info;
}

inline ConversationInfo conversationFromJson(const QJsonObject& object) {
    ConversationInfo info;
    info.conversationId = object.value("conversation_id").toInt();
    info.peerId = object.value("peer_id").toInt();
    info.peerNickname = object.value("peer_nickname").toString();
    info.peerUsername = object.value("peer_username").toString();
    info.lastContent = object.value("last_content").toString();
    info.lastTime = object.value("last_time").toString();
    info.peerStatus = object.value("peer_status").toInt();
    info.unreadCount = object.value("unread_count").toInt();
    return info;
}

inline FriendRequestInfo friendRequestFromJson(const QJsonObject& object) {
    FriendRequestInfo info;
    info.requestId = object.value("request_id").toInt(object.value("id").toInt());
    info.requesterId = object.value("requester_id").toInt();
    info.requesterUsername = object.value("requester_username").toString(object.value("username").toString());
    info.requesterNickname = object.value("requester_nickname").toString(object.value("nickname").toString());
    info.message = object.value("message").toString();
    info.createdAt = object.value("created_at").toString();
    return info;
}

inline MessageInfo messageFromJson(const QJsonObject& object) {
    MessageInfo info;
    info.messageId = object.value("message_id").toInt();
    info.senderId = object.value("sender_id").toInt();
    info.senderName = object.value("sender_name").toString();
    info.content = object.value("content").toString();
    info.createdAt = object.value("created_at").toString();
    return info;
}
