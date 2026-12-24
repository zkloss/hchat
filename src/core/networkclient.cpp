#include "networkclient.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QtWebSockets/QWebSocket>

namespace {
QString networkErrorMessage(QNetworkReply::NetworkError error, const QString& fallback) {
    switch (error) {
    case QNetworkReply::ConnectionRefusedError:
        return QStringLiteral("无法连接后端服务，请确认服务已启动。");
    case QNetworkReply::RemoteHostClosedError:
        return QStringLiteral("后端服务已断开连接，请稍后重试。");
    case QNetworkReply::HostNotFoundError:
        return QStringLiteral("找不到后端服务地址。");
    case QNetworkReply::TimeoutError:
        return QStringLiteral("请求超时，请稍后重试。");
    case QNetworkReply::OperationCanceledError:
        return QStringLiteral("请求已取消。");
    case QNetworkReply::SslHandshakeFailedError:
        return QStringLiteral("安全连接失败。");
    case QNetworkReply::AuthenticationRequiredError:
        return QStringLiteral("需要身份验证。");
    case QNetworkReply::ContentAccessDenied:
        return QStringLiteral("没有权限访问该内容。");
    case QNetworkReply::ContentNotFoundError:
        return QStringLiteral("请求的内容不存在。");
    case QNetworkReply::InternalServerError:
        return QStringLiteral("后端服务内部错误。");
    case QNetworkReply::ServiceUnavailableError:
        return QStringLiteral("后端服务暂不可用。");
    default:
        return fallback.isEmpty() ? QStringLiteral("网络请求失败。") : fallback;
    }
}
}

NetworkClient& NetworkClient::instance() {
    static NetworkClient client;
    return client;
}

NetworkClient::NetworkClient(QObject* parent)
    : QObject(parent), m_baseUrl("http://127.0.0.1:9600") {
    m_webSocket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setInterval(1500);
    m_reconnectTimer->setSingleShot(false);

    connect(m_reconnectTimer, &QTimer::timeout, this, [this]() {
        if (!isLoggedIn()) {
            m_reconnectTimer->stop();
            return;
        }
        if (m_webSocket->state() == QAbstractSocket::UnconnectedState) {
            m_webSocket->open(websocketUrl());
        }
    });

    connect(m_webSocket, &QWebSocket::textMessageReceived, this, [this](const QString& text) {
        const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
        if (document.isObject()) {
            const QJsonObject object = document.object();
            if (object.value("type").toString() == QStringLiteral("session_kicked")) {
                emit sessionKicked(object.value("reason").toString(QStringLiteral("账号已在其他设备登录。")));
                clearSession();
                return;
            }
            emit realtimeEvent(object);
        }
    });

    connect(m_webSocket, &QWebSocket::connected, this, [this]() {
        if (m_reconnectTimer) {
            m_reconnectTimer->stop();
        }
        emit realtimeRestored();
    });

    connect(m_webSocket, &QWebSocket::disconnected, this, [this]() {
        scheduleReconnect();
    });

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(m_webSocket, &QWebSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) { scheduleReconnect(); });
#else
    connect(m_webSocket,
            QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error), this,
            [this](QAbstractSocket::SocketError) { scheduleReconnect(); });
#endif
}

void NetworkClient::setBaseUrl(const QString& url) {
    m_baseUrl = url;
    if (isLoggedIn()) {
        reconnectRealtime();
    }
}

QString NetworkClient::baseUrl() const {
    return m_baseUrl;
}

void NetworkClient::setToken(const QString& token) {
    m_token = token;
    if (m_token.isEmpty()) {
        disconnectRealtime();
    } else {
        reconnectRealtime();
    }
}

QString NetworkClient::token() const {
    return m_token;
}

void NetworkClient::setUserId(int userId) {
    m_userId = userId;
}

int NetworkClient::userId() const {
    return m_userId;
}

void NetworkClient::setUsername(const QString& username) {
    m_username = username;
}

QString NetworkClient::username() const {
    return m_username;
}

void NetworkClient::setNickname(const QString& nickname) {
    m_nickname = nickname;
}

QString NetworkClient::nickname() const {
    return m_nickname;
}

bool NetworkClient::isLoggedIn() const {
    return !m_token.isEmpty();
}

void NetworkClient::clearSession() {
    disconnectRealtime();
    m_token.clear();
    m_userId = 0;
    m_username.clear();
    m_nickname.clear();
}

void NetworkClient::get(const QString& path, JsonCallback callback) {
    request("GET", path, QJsonObject(), std::move(callback));
}

void NetworkClient::post(const QString& path, const QJsonObject& body, JsonCallback callback) {
    request("POST", path, body, std::move(callback));
}

void NetworkClient::sendRealtimeEvent(const QJsonObject& eventObject) {
    if (!m_webSocket || m_webSocket->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    m_webSocket->sendTextMessage(QString::fromUtf8(QJsonDocument(eventObject).toJson(QJsonDocument::Compact)));
}

void NetworkClient::download(const QString& path, BinaryCallback callback) {
    QUrl url(m_baseUrl + path);
    QNetworkRequest request(url);

    if (!m_token.isEmpty()) {
        request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token.toUtf8());
    }

    QNetworkReply* reply = m_manager.get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, callback]() {
        const bool ok = reply->error() == QNetworkReply::NoError;
        const QByteArray raw = reply->readAll();
        const QString errorMessage = ok ? QString() : networkErrorMessage(reply->error(), reply->errorString());
        if (callback) {
            callback(ok, raw, errorMessage);
        }
        reply->deleteLater();
    });
}

void NetworkClient::request(const QString& method, const QString& path, const QJsonObject& body, JsonCallback callback) {
    QUrl url(m_baseUrl + path);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    if (!m_token.isEmpty()) {
        request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token.toUtf8());
    }

    QNetworkReply* reply = nullptr;
    if (method == "POST") {
        reply = m_manager.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    } else {
        reply = m_manager.get(request);
    }

    connect(reply, &QNetworkReply::finished, this, [reply, callback]() {
        QJsonObject payload;
        bool ok = reply->error() == QNetworkReply::NoError;

        const QByteArray raw = reply->readAll();
        const QJsonDocument document = QJsonDocument::fromJson(raw);
        if (document.isObject()) {
            payload = document.object();
        }

        if (!ok) {
            const QString errorMessage = networkErrorMessage(reply->error(), reply->errorString());
            if (payload.isEmpty()) {
                payload.insert("code", -1);
                payload.insert("msg", errorMessage);
            } else if (!payload.contains("msg")) {
                payload.insert("msg", errorMessage);
            }
        }

        if (callback) {
            callback(ok, payload);
        }

        reply->deleteLater();
    });
}

void NetworkClient::reconnectRealtime() {
    if (m_token.isEmpty()) {
        return;
    }

    if (m_webSocket->state() != QAbstractSocket::UnconnectedState) {
        m_webSocket->abort();
    }
    m_webSocket->open(websocketUrl());
}

void NetworkClient::disconnectRealtime() {
    if (m_reconnectTimer) {
        m_reconnectTimer->stop();
    }
    if (m_webSocket && m_webSocket->state() != QAbstractSocket::UnconnectedState) {
        m_webSocket->close();
    }
}

void NetworkClient::scheduleReconnect() {
    if (!isLoggedIn() || !m_reconnectTimer) {
        return;
    }
    if (!m_reconnectTimer->isActive()) {
        m_reconnectTimer->start();
    }
}

QUrl NetworkClient::websocketUrl() const {
    QUrl httpUrl(m_baseUrl);
    QUrl wsUrl;
    wsUrl.setScheme(httpUrl.scheme() == "https" ? "wss" : "ws");
    wsUrl.setHost(httpUrl.host());
    wsUrl.setPort(9601);
    wsUrl.setPath("/ws");

    QUrlQuery query;
    query.addQueryItem("token", m_token);
    wsUrl.setQuery(query);
    return wsUrl;
}
