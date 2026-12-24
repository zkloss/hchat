#pragma once

#include <QJsonObject>
#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <functional>

QT_FORWARD_DECLARE_CLASS(QWebSocket)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QNetworkReply)

class NetworkClient : public QObject {
    Q_OBJECT
public:
    using JsonCallback = std::function<void(bool ok, const QJsonObject& payload)>;
    using BinaryCallback = std::function<void(bool ok, const QByteArray& data, const QString& errorMessage)>;

    static NetworkClient& instance();

    void setBaseUrl(const QString& url);
    QString baseUrl() const;

    void setToken(const QString& token);
    QString token() const;

    void setUserId(int userId);
    int userId() const;

    void setUsername(const QString& username);
    QString username() const;

    void setNickname(const QString& nickname);
    QString nickname() const;

    bool isLoggedIn() const;
    void clearSession();

    void get(const QString& path, JsonCallback callback);
    void post(const QString& path, const QJsonObject& body, JsonCallback callback);
    void download(const QString& path, BinaryCallback callback);
    void sendRealtimeEvent(const QJsonObject& eventObject);

signals:
    void realtimeEvent(const QJsonObject& eventObject);
    void realtimeRestored();
    void sessionKicked(const QString& reason);

private:
    explicit NetworkClient(QObject* parent = nullptr);
    void request(const QString& method, const QString& path, const QJsonObject& body, JsonCallback callback);
    void reconnectRealtime();
    void disconnectRealtime();
    void scheduleReconnect();
    QUrl websocketUrl() const;

    QNetworkAccessManager m_manager;
    QString m_baseUrl;
    QString m_token;
    int m_userId = 0;
    QString m_username;
    QString m_nickname;
    QWebSocket* m_webSocket = nullptr;
    QTimer* m_reconnectTimer = nullptr;
};
