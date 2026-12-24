#include "backendservice.h"
#include "networkclient.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

namespace {
constexpr int kPollIntervalMs = 180;
constexpr int kLaunchTimeoutMs = 15000;
constexpr int kHealthTimeoutMs = 1500;

void hideConsoleWindow(QProcess& process) {
#ifdef Q_OS_WIN
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= 0x08000000; // CREATE_NO_WINDOW
    });
#else
    Q_UNUSED(process)
#endif
}

QString normalizedBaseUrl() {
    QString base = NetworkClient::instance().baseUrl().trimmed();
    while (base.endsWith(QLatin1Char('/'))) {
        base.chop(1);
    }
    return base;
}
} // namespace

BackendService& BackendService::instance() {
    static BackendService* service = new BackendService(qApp);
    return *service;
}

BackendService::BackendService(QObject* parent) : QObject(parent) {
    m_manager = new QNetworkAccessManager(this);
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(kPollIntervalMs);
    connect(m_pollTimer, &QTimer::timeout, this, [this]() {
        if (!m_launching) {
            m_pollTimer->stop();
            return;
        }
        if (m_launchClock.isValid() && m_launchClock.elapsed() > kLaunchTimeoutMs) {
            fail(QStringLiteral("本地服务启动超时，请检查 9600 端口是否被占用（日志：%1）").arg(m_logPath));
            return;
        }
        probe();
    });
}

bool BackendService::autoStartAllowed() const {
    const QByteArray flag = qgetenv("HCHAT_AUTO_START_BACKEND").trimmed().toLower();
    if (!flag.isEmpty() && flag != "1" && flag != "true") {
        return false;
    }
    const QUrl url(normalizedBaseUrl());
    if (!url.isValid() || url.scheme() != QStringLiteral("http")) {
        return false;
    }
    const QString host = url.host().toLower();
    const bool loopback = host == QStringLiteral("127.0.0.1") || host == QStringLiteral("localhost") || host == QStringLiteral("::1");
    return loopback && url.port() == 9600;
}

void BackendService::ensureReady(ReadyCallback callback) {
    if (m_ready) {
        if (callback) {
            callback(true, false, QString());
        }
        return;
    }
    if (callback) {
        m_pending.append(std::move(callback));
    }
    // 已有探测或启动流程在进行中，等待其完成即可
    if (m_probing || m_launching) {
        return;
    }
    probe();
}

void BackendService::probe() {
    if (m_probing) {
        return;
    }
    m_probing = true;
    probeHealth([this](bool ok) {
        m_probing = false;
        if (ok) {
            finishReady();
            return;
        }
        if (!m_launching) {
            if (!autoStartAllowed()) {
                fail(QStringLiteral("无法连接后端服务，请确认服务已启动。"));
                return;
            }
            launchBackend();
        }
    });
}

void BackendService::probeHealth(const std::function<void(bool)>& done) {
    QNetworkRequest request(QUrl(normalizedBaseUrl() + QStringLiteral("/api/health")));
    request.setTransferTimeout(kHealthTimeoutMs);
    QNetworkReply* reply = m_manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
        reply->deleteLater();
        if (done) {
            done(ok);
        }
    });
}

QString BackendService::backendDir() const {
    const QString fromEnv = qEnvironmentVariable("HCHAT_BACKEND_DIR").trimmed();
    if (!fromEnv.isEmpty()) {
        const QDir dir(fromEnv);
        if (QFileInfo::exists(dir.filePath(QStringLiteral("app.py")))) {
            return dir.absolutePath();
        }
    }

    QStringList starts;
    starts << QCoreApplication::applicationDirPath() << QDir::currentPath();
#ifdef HCHAT_SOURCE_DIR
    starts << QStringLiteral(HCHAT_SOURCE_DIR);
#endif
    for (const QString& start : starts) {
        if (start.isEmpty()) {
            continue;
        }
        QDir dir(start);
        for (int depth = 0; depth < 8; ++depth) {
            const QString direct = dir.filePath(QStringLiteral("backend/app.py"));
            if (QFileInfo::exists(direct)) {
                return QFileInfo(direct).absolutePath();
            }
            const QString nested = dir.filePath(QStringLiteral("hchat/backend/app.py"));
            if (QFileInfo::exists(nested)) {
                return QFileInfo(nested).absolutePath();
            }
            if (!dir.cdUp()) {
                break;
            }
        }
    }
    return QString();
}

bool BackendService::pythonHasDependencies(const QString& program) {
    QProcess probe;
    probe.setProgram(program);
    probe.setArguments({QStringLiteral("-c"), QStringLiteral("import flask, websockets, werkzeug")});
    probe.setStandardInputFile(QProcess::nullDevice());
    probe.setStandardOutputFile(QProcess::nullDevice());
    probe.setStandardErrorFile(QProcess::nullDevice());
    hideConsoleWindow(probe);
    probe.start();
    if (!probe.waitForStarted(2500)) {
        return false;
    }
    if (!probe.waitForFinished(6000)) {
        probe.kill();
        probe.waitForFinished(500);
        return false;
    }
    return probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0;
}

QString BackendService::pythonExecutable(const QString& backendPath) const {
    const QString fromEnv = qEnvironmentVariable("HCHAT_PYTHON").trimmed();
    if (!fromEnv.isEmpty() && QFileInfo::exists(fromEnv)) {
        return fromEnv;
    }

    QStringList candidates;
    const QStringList venvNames = {QStringLiteral(".venv"), QStringLiteral("venv"), QStringLiteral("env")};
    auto appendVenv = [&candidates](const QDir& root, const QString& venvName) {
        const QDir venv(root.filePath(venvName));
#ifdef Q_OS_WIN
        candidates << venv.filePath(QStringLiteral("Scripts/pythonw.exe"))
                   << venv.filePath(QStringLiteral("Scripts/python.exe"));
#else
        candidates << venv.filePath(QStringLiteral("bin/python3"))
                   << venv.filePath(QStringLiteral("bin/python"));
#endif
    };
    for (const QString& venvName : venvNames) {
        appendVenv(QDir(backendPath), venvName);
    }
    QDir projectDir(backendPath);
    if (projectDir.cdUp()) {
        for (const QString& venvName : venvNames) {
            appendVenv(projectDir, venvName);
        }
    }
#ifdef Q_OS_WIN
    candidates << QStandardPaths::findExecutable(QStringLiteral("pythonw.exe"));
    candidates << QStandardPaths::findExecutable(QStringLiteral("python.exe"));
#else
    candidates << QStandardPaths::findExecutable(QStringLiteral("python3"));
    candidates << QStandardPaths::findExecutable(QStringLiteral("python"));
#endif
    for (const QString& candidate : candidates) {
        if (candidate.isEmpty() || !QFileInfo::exists(candidate)) {
            continue;
        }
        if (pythonHasDependencies(candidate)) {
            return QFileInfo(candidate).absoluteFilePath();
        }
    }
    return QString();
}

bool BackendService::launchBackend() {
    const QString backendPath = backendDir();
    if (backendPath.isEmpty()) {
        fail(QStringLiteral("未能自动启动本地服务：找不到 backend/app.py，请从完整项目目录运行客户端。"));
        return false;
    }
    const QString python = pythonExecutable(backendPath);
    if (python.isEmpty()) {
        fail(QStringLiteral("未能自动启动本地服务：找不到可用的 Python 环境，请在 backend 目录创建 .venv 并安装 requirements.txt。"));
        return false;
    }

    // 日志写在 backend 目录内，避免个别环境（受限的 %TEMP%）无法创建重定向文件
    m_logPath = QDir(backendPath).filePath(QStringLiteral("hchat-backend.log"));

    QProcess process;
    process.setProgram(python);
    process.setArguments({QStringLiteral("-u"), QStringLiteral("app.py")});
    process.setWorkingDirectory(backendPath);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("PYTHONUNBUFFERED"), QStringLiteral("1"));
    env.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    process.setProcessEnvironment(env);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardOutputFile(m_logPath, QIODevice::Truncate);
    hideConsoleWindow(process);

    qint64 pid = 0;
    if (!process.startDetached(&pid)) {
        fail(QStringLiteral("未能自动启动本地服务，请查看日志：%1").arg(m_logPath));
        return false;
    }

    m_launching = true;
    m_launchClock.restart();
    m_pollTimer->start();
    emit launching();
    return true;
}

void BackendService::finishReady() {
    const bool started = m_launching;
    m_launching = false;
    m_ready = true;
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    const QVector<ReadyCallback> pending = m_pending;
    m_pending.clear();
    for (const ReadyCallback& callback : pending) {
        if (callback) {
            callback(true, started, QString());
        }
    }
}

void BackendService::fail(const QString& message) {
    m_launching = false;
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    const QVector<ReadyCallback> pending = m_pending;
    m_pending.clear();
    for (const ReadyCallback& callback : pending) {
        if (callback) {
            callback(false, false, message);
        }
    }
}
