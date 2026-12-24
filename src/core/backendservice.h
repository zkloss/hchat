#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVector>
#include <functional>

QT_FORWARD_DECLARE_CLASS(QNetworkAccessManager)
QT_FORWARD_DECLARE_CLASS(QTimer)

// 本地后端服务管理：客户端启动或登录前探测 127.0.0.1:9600，
// 若未运行则自动在后台拉起 backend/app.py 并等待健康检查通过。
class BackendService : public QObject {
    Q_OBJECT
public:
    // ok: 服务是否可用；startedByApp: 是否由本次调用新拉起；message: 失败原因
    using ReadyCallback = std::function<void(bool ok, bool startedByApp, const QString& message)>;

    static BackendService& instance();

    void ensureReady(ReadyCallback callback);
    bool autoStartAllowed() const;
    bool isReady() const { return m_ready; }

signals:
    void launching();

private:
    explicit BackendService(QObject* parent = nullptr);

    void probe();
    void probeHealth(const std::function<void(bool)>& done);
    bool launchBackend();
    void fail(const QString& message);
    void finishReady();
    QString backendDir() const;
    QString pythonExecutable(const QString& backendPath) const;
    static bool pythonHasDependencies(const QString& program);

    QNetworkAccessManager* m_manager = nullptr;
    QTimer* m_pollTimer = nullptr;
    QVector<ReadyCallback> m_pending;
    QElapsedTimer m_launchClock;
    QString m_logPath;
    bool m_ready = false;
    bool m_probing = false;
    bool m_launching = false;
};
