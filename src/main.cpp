#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QIcon>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStackedWidget>
#include <QStringList>
#include <QTimer>
#include <memory>

#include "core/appsettings.h"
#include "core/backendservice.h"
#include "core/networkclient.h"
#include "ui/auth/loginwindow.h"
#include "ui/auth/registerwindow.h"
#include "ui/main/mainwindow.h"
#include "ui/common/theme.h"

namespace {
void loadClientConfig() {
    const QString baseUrl = AppSettings::baseUrl();
    if (!baseUrl.isEmpty()) {
        NetworkClient::instance().setBaseUrl(baseUrl);
    }
}

void restoreSessionIfNeeded() {
    const QJsonObject session = AppSettings::loadSession();
    const QString token = session.value("token").toString();
    if (token.isEmpty()) {
        return;
    }

    NetworkClient::instance().setToken(token);
    NetworkClient::instance().setUserId(session.value("user_id").toInt());
    NetworkClient::instance().setUsername(session.value("username").toString());
    NetworkClient::instance().setNickname(session.value("nickname").toString());
}
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("hchat"));
    app.setApplicationDisplayName(QStringLiteral("hchat"));
    app.setQuitOnLastWindowClosed(true);
    int bundledFontId = QFontDatabase::addApplicationFont(":/assets/fonts/MiSans-Regular.ttf");
    if (bundledFontId < 0) {
        const QStringList fontCandidates = {
            QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("assets/fonts/MiSans-Regular.ttf"),
#ifdef HCHAT_SOURCE_DIR
            QDir(QStringLiteral(HCHAT_SOURCE_DIR)).absoluteFilePath("assets/fonts/MiSans-Regular.ttf"),
#endif
            QDir::current().absoluteFilePath("assets/fonts/MiSans-Regular.ttf")
        };
        for (const QString& candidate : fontCandidates) {
            if (QFileInfo::exists(candidate)) {
                bundledFontId = QFontDatabase::addApplicationFont(candidate);
                if (bundledFontId >= 0) {
                    break;
                }
            }
        }
    }
    app.setWindowIcon(QIcon(":/assets/icons/chat.png"));

    const QString simAccount = qEnvironmentVariable("HCHAT_SIM_ACCOUNT").trimmed();
    const QString simPassword = qEnvironmentVariable("HCHAT_SIM_PASSWORD");
    const bool simMode = !simAccount.isEmpty();
    const bool simAutoPlayFriend = qEnvironmentVariable("HCHAT_SIM_AUTOPLAY") == QStringLiteral("friend");
    const int simOpenPeerId = qEnvironmentVariableIntValue("HCHAT_SIM_OPEN_PEER_ID");

    // 便携包入口：当 exe 所在目录带有 backend/ 时（即根目录下的便携版 hchat.exe），
    // 在本地后端就绪后再额外拉起一个完全独立的客户端窗口，方便本机双开测试；
    // 子进程用 HCHAT_DUAL_CHILD 防止递归，HCHAT_NO_RESTORE 让它停在登录页以便登录另一个账号。
    const bool dualChild = qEnvironmentVariable("HCHAT_DUAL_CHILD") == QStringLiteral("1");
    const bool noSessionRestore = qEnvironmentVariable("HCHAT_NO_RESTORE") == QStringLiteral("1");
    const bool portableLayout = QFileInfo::exists(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("backend/app.py")));
    const bool dualLaunchEnabled = !simMode && !dualChild && portableLayout;
    auto siblingLaunched = std::make_shared<bool>(false);
    auto launchSiblingWindow = [dualLaunchEnabled, siblingLaunched]() {
        if (!dualLaunchEnabled || *siblingLaunched) {
            return;
        }
        *siblingLaunched = true;
        QProcess sibling;
        sibling.setProgram(QCoreApplication::applicationFilePath());
        sibling.setWorkingDirectory(QCoreApplication::applicationDirPath());
        QProcessEnvironment siblingEnv = QProcessEnvironment::systemEnvironment();
        siblingEnv.insert(QStringLiteral("HCHAT_DUAL_CHILD"), QStringLiteral("1"));
        siblingEnv.insert(QStringLiteral("HCHAT_NO_RESTORE"), QStringLiteral("1"));
        sibling.setProcessEnvironment(siblingEnv);
        sibling.startDetached();
    };

    loadClientConfig();
    AppSettings::applyAppearance(app);
    if (!simMode && !noSessionRestore) {
        restoreSessionIfNeeded();
    }

    auto* stack = new QStackedWidget();
    auto* loginWindow = new LoginWindow();
    auto* registerWindow = new RegisterWindow();
    auto* mainWindow = new MainWindow();

    stack->addWidget(loginWindow);
    stack->addWidget(registerWindow);
    stack->addWidget(mainWindow);
    stack->setWindowTitle(QStringLiteral("hchat"));
    stack->setMinimumSize(900, 600);

    const bool hasSavedSession = !simMode && !noSessionRestore && NetworkClient::instance().isLoggedIn();
    stack->setCurrentWidget(loginWindow);
    stack->resize(loginWindow->sizeHint());
    stack->show();
    Theme::fadeInWidget(stack, 260, 0.0);

    auto enterMainWindow = [stack, mainWindow](bool welcome) {
        mainWindow->refreshConversations();
        mainWindow->refreshFriends();
        mainWindow->refreshProfileSummary();
        mainWindow->refreshRequestBadge();
        stack->setCurrentWidget(mainWindow);
        if (stack->size().width() < mainWindow->sizeHint().width() || stack->size().height() < mainWindow->sizeHint().height()) {
            stack->resize(mainWindow->sizeHint());
        }
        Theme::fadeInWidget(mainWindow, 220, 0.0);
        if (welcome) {
            const QString who = NetworkClient::instance().nickname().isEmpty() ? NetworkClient::instance().username() : NetworkClient::instance().nickname();
            Theme::showToast(mainWindow, who.isEmpty() ? QStringLiteral("登录成功") : QStringLiteral("欢迎回来，%1").arg(who));
        }
    };

    QObject::connect(loginWindow, &LoginWindow::switchToRegister, stack, [stack, registerWindow]() {
        stack->setCurrentWidget(registerWindow);
        Theme::fadeInWidget(registerWindow, 180, 0.0);
    });

    QObject::connect(registerWindow, &RegisterWindow::switchToLogin, stack, [stack, loginWindow]() {
        loginWindow->setStatusMessage(QString(), false);
        stack->setCurrentWidget(loginWindow);
        Theme::fadeInWidget(loginWindow, 180, 0.0);
    });

    QObject::connect(registerWindow, &RegisterWindow::registerSuccess, stack,
        [stack, loginWindow](const QString& username, const QString& password) {
            Q_UNUSED(password)
            loginWindow->setStatusMessage(QStringLiteral("注册成功，请使用 %1 登录。").arg(username), false);
            stack->setCurrentWidget(loginWindow);
            Theme::fadeInWidget(loginWindow, 180, 0.0);
        });

    QObject::connect(loginWindow, &LoginWindow::loginSuccess, stack, [enterMainWindow]() {
        enterMainWindow(true);
    });

    QObject::connect(&NetworkClient::instance(), &NetworkClient::sessionKicked, stack,
        [stack, loginWindow, registerWindow, mainWindow](const QString& reason) {
            mainWindow->stopRealtime();
            AppSettings::clearSession();
            loginWindow->applyTheme();
            registerWindow->applyTheme();
            loginWindow->setStatusMessage(reason.isEmpty() ? QStringLiteral("账号已在其他设备登录。") : reason, true);
            stack->setCurrentWidget(loginWindow);
            Theme::fadeInWidget(loginWindow, 180, 0.0);
        });

    QObject::connect(mainWindow, &MainWindow::logoutRequested, stack, [stack, loginWindow, registerWindow, mainWindow]() {
        mainWindow->stopRealtime();
        NetworkClient::instance().post("/api/logout", QJsonObject(), [stack, loginWindow, registerWindow](bool, const QJsonObject&) {
            NetworkClient::instance().clearSession();
            AppSettings::clearSession();
            loginWindow->applyTheme();
            registerWindow->applyTheme();
            loginWindow->setStatusMessage(QStringLiteral("已退出登录。"), false);
            stack->setCurrentWidget(loginWindow);
            Theme::fadeInWidget(loginWindow, 180, 0.0);
        });
    });

    QObject::connect(mainWindow, &MainWindow::switchAccountRequested, stack, [stack, loginWindow, registerWindow, mainWindow]() {
        mainWindow->stopRealtime();
        NetworkClient::instance().post("/api/logout", QJsonObject(), [stack, loginWindow, registerWindow](bool, const QJsonObject&) {
            NetworkClient::instance().clearSession();
            AppSettings::clearSession();
            loginWindow->applyTheme();
            registerWindow->applyTheme();
            loginWindow->setStatusMessage(QStringLiteral("请登录切换账号"), false);
            stack->setCurrentWidget(loginWindow);
            Theme::fadeInWidget(loginWindow, 180, 0.0);
        });
    });

    // 本地后端服务：启动时自动探测，未运行则在后台拉起，就绪后再恢复会话或进入登录
    QObject::connect(&BackendService::instance(), &BackendService::launching, loginWindow, [loginWindow]() {
        if (loginWindow->isVisible()) {
            loginWindow->setStatusMessage(QStringLiteral("正在启动本地服务…"), false);
        }
    });

    if (hasSavedSession) {
        loginWindow->setStatusMessage(QStringLiteral("正在恢复登录状态…"), false);
    }

    BackendService::instance().ensureReady([loginWindow, mainWindow, stack, hasSavedSession, simMode, simAccount, simPassword, simAutoPlayFriend, simOpenPeerId, enterMainWindow, launchSiblingWindow](bool ok, bool started, const QString& message) {
        if (!ok) {
            if (hasSavedSession) {
                NetworkClient::instance().clearSession();
                AppSettings::clearSession();
            }
            loginWindow->setStatusMessage(message, true);
            return;
        }
        launchSiblingWindow();
        if (simMode) {
            QJsonObject payload;
            payload.insert("username", simAccount);
            payload.insert("password", simPassword);
            payload.insert("remember", true);
            loginWindow->setStatusMessage(QStringLiteral("正在以 %1 登录…").arg(simAccount), false);
            NetworkClient::instance().post("/api/login", payload, [loginWindow, mainWindow, stack, simAutoPlayFriend, simOpenPeerId, enterMainWindow](bool loginOk, const QJsonObject& response) {
                if (!loginOk || response.value("code").toInt(-1) != 0) {
                    loginWindow->setStatusMessage(response.value("msg").toString(QStringLiteral("模拟账号登录失败")), true);
                    return;
                }
                const QJsonObject data = response.value("data").toObject();
                const QString token = data.value("token").toString();
                const int userId = data.value("user_id").toInt();
                const QString username = data.value("username").toString();
                const QString nickname = data.value("nickname").toString();
                NetworkClient::instance().setToken(token);
                NetworkClient::instance().setUserId(userId);
                NetworkClient::instance().setUsername(username);
                NetworkClient::instance().setNickname(nickname);
                AppSettings::saveSession(token, userId, username, nickname);
                loginWindow->setStatusMessage(QString(), false);
                const QString shownName = Theme::displayName(nickname, username);
                stack->setWindowTitle(QStringLiteral("hchat · %1（独立客户端）").arg(shownName));
                enterMainWindow(false);
                if (simOpenPeerId > 0) {
                    QTimer::singleShot(280, mainWindow, [mainWindow, simOpenPeerId]() {
                        mainWindow->openChatWithFriend(simOpenPeerId);
                    });
                }
                if (simAutoPlayFriend) {
                    auto replyIndex = std::make_shared<int>(0);
                    const QStringList lines = {
                        QStringLiteral("在的！我这边是真·独立窗口，刚登录进来就看到你的消息了。"),
                        QStringLiteral("收到，两边都是完整客户端，实时收发没问题。"),
                        QStringLiteral("好呀，八点见！")
                    };
                    auto sendNextReply = [mainWindow, replyIndex, lines]() {
                        if (*replyIndex >= lines.size()) {
                            return;
                        }
                        const QString line = lines.at((*replyIndex)++);
                        QTimer::singleShot(900, mainWindow, [mainWindow, line]() {
                            mainWindow->sendChatText(line);
                        });
                    };
                    QObject::connect(mainWindow, &MainWindow::chatPeerMessageArrived, mainWindow, [sendNextReply]() {
                        sendNextReply();
                    });
                    QTimer::singleShot(5200, mainWindow, [replyIndex, sendNextReply]() {
                        if (*replyIndex == 0) {
                            sendNextReply();
                        }
                    });
                }
            });
            return;
        }
        if (hasSavedSession) {
            loginWindow->setStatusMessage(QString(), false);
            enterMainWindow(false);
            return;
        }
        if (started) {
            loginWindow->setStatusMessage(QString(), false);
            Theme::showToast(loginWindow, QStringLiteral("本地服务已启动"));
        }
    });

    return app.exec();
}
