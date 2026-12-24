#include "mainwindow.h"

#include "chatwidget.h"
#include "discoverpage.h"
#include "friendslist.h"
#include "momentspage.h"
#include "settingswindow.h"
#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/theme.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDate>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTimer>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidgetItem>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSystemTrayIcon>
#include <QVBoxLayout>
#include <algorithm>

namespace {

QString previewText(const QString& rawContent) {
    QString content = rawContent.trimmed();
    if (content == QStringLiteral("[recalled]")) {
        return QStringLiteral("已撤回一条消息");
    }
    static const QString replyPrefix = QStringLiteral("[reply:");
    if (content.startsWith(replyPrefix)) {
        const int end = content.indexOf(QLatin1Char(']'));
        if (end > 0) {
            content = content.mid(end + 1).trimmed();
        }
    }
    static const QString emojiPrefix = QStringLiteral("[emoji:");
    if (content.startsWith(emojiPrefix)) {
        return QStringLiteral("[表情]");
    }
    static const QString filePrefix = QStringLiteral("[file]");
    if (content.startsWith(filePrefix)) {
        const QJsonDocument doc = QJsonDocument::fromJson(content.mid(filePrefix.size()).toUtf8());
        const QJsonObject object = doc.object();
        const QString kind = object.value(QStringLiteral("kind")).toString(QStringLiteral("file"));
        if (kind == QStringLiteral("image")) {
            return QStringLiteral("[图片]");
        }
        if (kind == QStringLiteral("video")) {
            return QStringLiteral("[视频]");
        }
        return QStringLiteral("[文件]");
    }
    if (content == QStringLiteral("[recalled]")) {
        return QStringLiteral("已撤回一条消息");
    }
    return content.simplified().left(80);
}

QString conversationTimeText(const QString& raw) {
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }
    const QString today = QDate::currentDate().toString(QStringLiteral("MM-dd")) + QLatin1Char(' ');
    if (trimmed.startsWith(today)) {
        return trimmed.mid(today.size());
    }
    return trimmed;
}

void styleNavButton(QToolButton* button, Theme::Icon glyph, bool active, const Theme::Palette& p) {
    if (!button) {
        return;
    }
    button->setIcon(Theme::icon(glyph, active ? QColor(QStringLiteral("#2b2118")) : QColor(p.textSecondary), 22));
    button->setIconSize(QSize(22, 22));
    if (active) {
        button->setStyleSheet(QString(
            "QToolButton {"
            "background:%1;"
            "color:#2b2118;"
            "border:2px solid #2b2118;"
            "border-right:3px solid #2b2118;"
            "border-bottom:3px solid #2b2118;"
            "border-radius:13px;"
            "padding:0;"
            "}"
            "QToolButton:hover { background:%1; }"
            "QToolButton:pressed { border-right:1px solid #2b2118; border-bottom:1px solid #2b2118; padding:1px 0 0 1px; }"
        ).arg(p.yellow, p.text));
    } else {
        button->setStyleSheet(QString(
            "QToolButton {"
            "background:transparent;"
            "color:%1;"
            "border:2px solid transparent;"
            "border-radius:13px;"
            "padding:0;"
            "}"
            "QToolButton:hover { background:%2; border:2px solid %3; }"
            "QToolButton:pressed { background:%4; color:#2b2118; border:2px solid #2b2118; padding:1px 0 0 1px; }"
        ).arg(p.text, p.surface, p.text, p.yellow));
    }
}

} // namespace

bool MainWindow::conversationLess(const ConversationInfo& left, const ConversationInfo& right) {
    if (left.lastTime != right.lastTime) {
        return left.lastTime > right.lastTime;
    }
    return left.peerStatus > right.peerStatus;
}

MainWindow::MainWindow(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(900, 600);
    buildUi();
    applyTheme();

    m_conversationRefreshTimer = new QTimer(this);
    m_conversationRefreshTimer->setSingleShot(true);
    m_conversationRefreshTimer->setInterval(25);
    connect(m_conversationRefreshTimer, &QTimer::timeout, this, &MainWindow::doRefreshConversations);

    connect(&NetworkClient::instance(), &NetworkClient::realtimeEvent, this, [this](const QJsonObject& eventObject) {
        const QString type = eventObject.value("type").toString();
        if (type == "message" || type == "message_recalled") {
            const int msgConvId = eventObject.value("conversation_id").toInt();
            if (type == "message") {
                notifyIncomingMessage(eventObject);
            }
            if (msgConvId == m_activeConversationId && isActiveWindow()) {
                NetworkClient::instance().post(
                    QString("/api/conversations/%1/read").arg(msgConvId),
                    QJsonObject(), [this](bool ok, const QJsonObject&) {
                        if (ok) refreshConversations();
                    });
            } else {
                refreshConversations();
            }
            return;
        }
        if (type == "presence") {
            refreshConversations();
            refreshFriends();
            return;
        }
        if (type == "friend_request" || type == "friend_accept" || type == "friend_reject" || type == "friend_removed") {
            refreshRequestBadge();
            refreshConversations();
            refreshFriends();
        }
    });

    connect(&NetworkClient::instance(), &NetworkClient::realtimeRestored, this, [this]() {
        refreshRequestBadge();
        refreshConversations();
        refreshFriends();
    });

    auto* findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        switchCenterPage(m_chatWidget);
        if (m_searchEdit) {
            m_searchEdit->setFocus();
            m_searchEdit->selectAll();
        }
    });
}

QSize MainWindow::sizeHint() const {
    return QSize(1180, 760);
}

void MainWindow::updateBadge(QLabel* badge, int count) {
    if (!badge) {
        return;
    }
    if (count <= 0) {
        badge->hide();
        return;
    }
    const QString newText = count > 99 ? QStringLiteral("99+") : QString::number(count);
    badge->setText(newText);
    badge->adjustSize();
    const int w = qMax(16, badge->sizeHint().width() + 5);
    badge->setFixedSize(w, 16);
    if (QWidget* slot = badge->parentWidget()) {
        badge->move(qMax(0, slot->width() - w - 2), 2);
    }
    badge->show();
    badge->raise();
}

int MainWindow::totalUnreadCount() const {
    int total = 0;
    for (const ConversationInfo& conversation : m_conversations) {
        total += qMax(0, conversation.unreadCount);
    }
    return total;
}

void MainWindow::buildRail(QWidget* rail, QVBoxLayout* railLayout) {
    railLayout->setContentsMargins(10, 12, 10, 12);
    railLayout->setSpacing(8);

    auto* brandBadge = new QLabel(QStringLiteral("H"), rail);
    brandBadge->setObjectName(QStringLiteral("brandBadge"));
    brandBadge->setAlignment(Qt::AlignCenter);
    brandBadge->setFixedSize(44, 44);
    brandBadge->setToolTip(QStringLiteral("HChat"));
    railLayout->addWidget(brandBadge, 0, Qt::AlignHCenter);
    railLayout->addSpacing(6);

    auto makeTab = [rail](const QString& text, Theme::Icon glyph, QLabel*& badge) {
        auto* slot = new QWidget(rail);
        slot->setFixedSize(54, 54);
        auto* button = new QToolButton(slot);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(22, 22));
        button->setText(text);
        button->setToolTip(text);
        button->setFixedSize(54, 54);
        button->setCursor(Qt::PointingHandCursor);
        button->setProperty("glyph", static_cast<int>(glyph));
        badge = new QLabel(slot);
        badge->setAlignment(Qt::AlignCenter);
        badge->setFixedSize(16, 16);
        badge->move(54 - 16, 1);
        badge->hide();
        badge->raise();
        return qMakePair(slot, button);
    };

    const auto chatTab = makeTab(QStringLiteral("聊天"), Theme::Icon::Chat, m_conversationsBadge);
    m_conversationsTab = chatTab.second;
    const auto friendsTab = makeTab(QStringLiteral("联系人"), Theme::Icon::Contacts, m_friendsBadge);
    m_friendsTab = friendsTab.second;
    const auto discoverTab = makeTab(QStringLiteral("发现"), Theme::Icon::Discover, m_discoverBadge);
    m_discoverTab = discoverTab.second;
    const auto meTab = makeTab(QStringLiteral("我"), Theme::Icon::Person, m_settingsBadge);
    m_settingsTab = meTab.second;

    railLayout->addWidget(chatTab.first, 0, Qt::AlignHCenter);
    railLayout->addWidget(friendsTab.first, 0, Qt::AlignHCenter);
    railLayout->addWidget(discoverTab.first, 0, Qt::AlignHCenter);
    railLayout->addWidget(meTab.first, 0, Qt::AlignHCenter);
    railLayout->addStretch(1);

    m_themeButton = new QToolButton(rail);
    m_themeButton->setObjectName(QStringLiteral("navThemeButton"));
    m_themeButton->setFixedSize(36, 36);
    m_themeButton->setCursor(Qt::PointingHandCursor);
    m_themeButton->setToolTip(QStringLiteral("切换白天 / 夜间模式"));
    railLayout->addWidget(m_themeButton, 0, Qt::AlignHCenter);

    m_railAvatar = new QLabel(rail);
    m_railAvatar->setAlignment(Qt::AlignCenter);
    m_railAvatar->setFixedSize(36, 36);
    m_railAvatar->setCursor(Qt::PointingHandCursor);
    m_railAvatar->setToolTip(QStringLiteral("我的资料"));
    m_railAvatar->installEventFilter(this);
    railLayout->addWidget(m_railAvatar, 0, Qt::AlignHCenter);
}

void MainWindow::buildUi() {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 14);
    root->setSpacing(10);

    auto* rail = new QFrame(this);
    rail->setObjectName(QStringLiteral("leftRail"));
    rail->setAttribute(Qt::WA_StyledBackground, true);
    rail->setFixedWidth(76);
    auto* railLayout = new QVBoxLayout(rail);
    buildRail(rail, railLayout);
    root->addWidget(rail, 0);

    auto* body = new QWidget(this);
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 2, 0, 2);
    bodyLayout->setSpacing(14);
    root->addWidget(body, 1);

    m_listPanel = new QFrame(body);
    m_listPanel->setObjectName(QStringLiteral("listPanel"));
    m_listPanel->setFixedWidth(312);
    auto* listLayout = new QVBoxLayout(m_listPanel);
    listLayout->setContentsMargins(14, 12, 14, 12);
    listLayout->setSpacing(10);

    auto* titleRow = new QHBoxLayout();
    titleRow->setContentsMargins(2, 0, 0, 0);
    titleRow->setSpacing(8);

    titleRow->addWidget(new Theme::PaperDots(m_listPanel));

    m_listTitle = new QLabel(QStringLiteral("消息"), m_listPanel);
    m_listTitle->setObjectName(QStringLiteral("listTitle"));
    titleRow->addWidget(m_listTitle);

    m_listUnreadLabel = new QLabel(m_listPanel);
    m_listUnreadLabel->setObjectName(QStringLiteral("listUnreadPill"));
    m_listUnreadLabel->hide();
    titleRow->addWidget(m_listUnreadLabel);
    titleRow->addStretch();

    m_addFriendButton = new QPushButton(m_listPanel);
    m_addFriendButton->setObjectName(QStringLiteral("addFriendButton"));
    m_addFriendButton->setFixedSize(32, 32);
    m_addFriendButton->setCursor(Qt::PointingHandCursor);
    m_addFriendButton->setToolTip(QStringLiteral("添加好友"));
    titleRow->addWidget(m_addFriendButton);
    listLayout->addLayout(titleRow);

    m_searchEdit = new QLineEdit(m_listPanel);
    m_searchEdit->setObjectName(QStringLiteral("listSearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索会话"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(QIcon(), QLineEdit::LeadingPosition);
    listLayout->addWidget(m_searchEdit);

    auto* filterRow = new QHBoxLayout();
    filterRow->setContentsMargins(0, 0, 0, 0);
    filterRow->setSpacing(8);
    m_allFilterButton = new QPushButton(QStringLiteral("全部"), m_listPanel);
    m_allFilterButton->setObjectName(QStringLiteral("filterChip"));
    m_allFilterButton->setCheckable(true);
    m_allFilterButton->setChecked(true);
    m_allFilterButton->setCursor(Qt::PointingHandCursor);
    m_unreadFilterButton = new QPushButton(QStringLiteral("未读"), m_listPanel);
    m_unreadFilterButton->setObjectName(QStringLiteral("filterChip"));
    m_unreadFilterButton->setCheckable(true);
    m_unreadFilterButton->setCursor(Qt::PointingHandCursor);
    filterRow->addWidget(m_allFilterButton);
    filterRow->addWidget(m_unreadFilterButton);
    filterRow->addStretch();
    m_requestsButton = new QPushButton(QStringLiteral("好友申请"), m_listPanel);
    m_requestsButton->setObjectName(QStringLiteral("requestsButton"));
    m_requestsButton->setCursor(Qt::PointingHandCursor);
    filterRow->addWidget(m_requestsButton);
    listLayout->addLayout(filterRow);

    m_conversationList = new QListWidget(m_listPanel);
    m_conversationList->setObjectName(QStringLiteral("conversationList"));
    m_conversationList->setFrameShape(QFrame::NoFrame);
    m_conversationList->setSpacing(2);
    m_conversationList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_conversationList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_conversationList->setStyleSheet(QStringLiteral("QListWidget { background:transparent; border:none; outline:none; }"));
    listLayout->addWidget(m_conversationList, 1);

    m_listEmptyWidget = new QWidget(m_listPanel);
    auto* emptyLayout = new QVBoxLayout(m_listEmptyWidget);
    emptyLayout->setContentsMargins(16, 30, 16, 30);
    emptyLayout->setSpacing(8);
    emptyLayout->addStretch();
    auto* emptyIcon = new QLabel(m_listEmptyWidget);
    emptyIcon->setObjectName(QStringLiteral("emptyIcon"));
    emptyIcon->setAlignment(Qt::AlignCenter);
    emptyIcon->setFixedSize(64, 64);
    emptyLayout->addWidget(emptyIcon, 0, Qt::AlignHCenter);
    auto* emptyTitle = new QLabel(QStringLiteral("还没有会话"), m_listEmptyWidget);
    emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    auto* emptyHint = new QLabel(QStringLiteral("添加好友后就可以开始聊天了"), m_listEmptyWidget);
    emptyHint->setObjectName(QStringLiteral("emptyHint"));
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->setWordWrap(true);
    emptyLayout->addWidget(emptyHint);
    auto* emptyAction = new QPushButton(QStringLiteral("去添加好友"), m_listEmptyWidget);
    emptyAction->setObjectName(QStringLiteral("emptyActionButton"));
    emptyAction->setCursor(Qt::PointingHandCursor);
    emptyAction->setFixedHeight(34);
    emptyLayout->addWidget(emptyAction, 0, Qt::AlignHCenter);
    emptyLayout->addStretch();
    m_listEmptyWidget->hide();
    listLayout->addWidget(m_listEmptyWidget, 1);

    auto* contentShell = new QFrame(this);
    contentShell->setObjectName(QStringLiteral("contentShell"));
    auto* contentLayout = new QVBoxLayout(contentShell);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    m_centerStack = new QStackedWidget(contentShell);
    m_chatWidget = new ChatWidget(contentShell);
    m_friendsWidget = new FriendsList(contentShell);
    m_discoverWidget = new DiscoverPage(contentShell);
    m_momentsWidget = new MomentsPage(contentShell);
    m_settingsWidget = new SettingsWindow(contentShell);

    m_mePage = new QWidget(contentShell);
    m_mePage->setObjectName(QStringLiteral("mePage"));
    auto* meLayout = new QVBoxLayout(m_mePage);
    meLayout->setContentsMargins(0, 0, 0, 0);
    meLayout->setSpacing(0);
    meLayout->addWidget(m_settingsWidget, 1);

    m_centerStack->addWidget(m_chatWidget);
    m_centerStack->addWidget(m_friendsWidget);
    m_centerStack->addWidget(m_discoverWidget);
    m_centerStack->addWidget(m_momentsWidget);
    m_centerStack->addWidget(m_mePage);
    contentLayout->addWidget(m_centerStack);
    contentShell->setMinimumWidth(440);

    bodyLayout->addWidget(m_listPanel);
    bodyLayout->addWidget(contentShell, 1);

    connect(m_conversationsTab, &QToolButton::clicked, this, [this]() {
        switchCenterPage(m_chatWidget);
    });
    connect(m_friendsTab, &QToolButton::clicked, this, [this]() {
        refreshFriends();
        switchCenterPage(m_friendsWidget);
    });
    connect(m_discoverTab, &QToolButton::clicked, this, [this]() {
        switchCenterPage(m_discoverWidget);
        m_discoverWidget->refreshPreview();
    });
    connect(m_settingsTab, &QToolButton::clicked, this, [this]() {
        m_settingsWidget->reloadProfile();
        refreshProfileSummary();
        switchCenterPage(m_mePage);
    });
    connect(m_themeButton, &QToolButton::clicked, this, &MainWindow::toggleTheme);

    connect(m_addFriendButton, &QPushButton::clicked, this, [this]() {
        refreshFriends();
        switchCenterPage(m_friendsWidget);
        m_friendsWidget->showAddFriendDialog();
    });
    if (auto* emptyAction = m_listEmptyWidget->findChild<QPushButton*>(QStringLiteral("emptyActionButton"))) {
        connect(emptyAction, &QPushButton::clicked, this, [this]() {
            refreshFriends();
            switchCenterPage(m_friendsWidget);
            m_friendsWidget->showAddFriendDialog();
        });
    }
    connect(m_requestsButton, &QPushButton::clicked, this, [this]() {
        refreshFriends();
        switchCenterPage(m_friendsWidget);
        m_friendsWidget->showFriendRequestsDialog();
        refreshRequestBadge();
    });
    connect(m_allFilterButton, &QPushButton::clicked, this, [this]() {
        m_filterUnreadOnly = false;
        m_allFilterButton->setChecked(true);
        m_unreadFilterButton->setChecked(false);
        rebuildConversationList();
    });
    connect(m_unreadFilterButton, &QPushButton::clicked, this, [this]() {
        m_filterUnreadOnly = true;
        m_unreadFilterButton->setChecked(true);
        m_allFilterButton->setChecked(false);
        rebuildConversationList();
    });

    connect(m_conversationList, &QListWidget::currentRowChanged, this, &MainWindow::openConversationAt);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::rebuildConversationList);
    connect(m_chatWidget, &ChatWidget::messageSent, this, &MainWindow::refreshConversations);
    connect(m_chatWidget, &ChatWidget::contactsRequested, this, [this]() {
        refreshFriends();
        switchCenterPage(m_friendsWidget);
    });
    connect(m_chatWidget, &ChatWidget::momentsRequested, this, [this]() {
        switchCenterPage(m_momentsWidget);
        m_momentsWidget->refresh();
    });
    connect(m_friendsWidget, &FriendsList::friendsChanged, this, [this]() {
        refreshConversations();
        refreshFriends();
        refreshRequestBadge();
    });
    connect(m_friendsWidget, &FriendsList::chatRequested, this, &MainWindow::openChatWithFriend);
    connect(m_friendsWidget, &FriendsList::simulationRequested, this, &MainWindow::startSimulation);
    connect(m_chatWidget, &ChatWidget::peerMessageArrived, this, [this]() {
        emit chatPeerMessageArrived();
        if (!m_simActive || m_simMeIndex >= 3) {
            return;
        }
        static const QString meLines[] = {
            QStringLiteral("测试一下实时收发：这条和下一条应该都同步出现在两个窗口里。"),
            QStringLiteral("那就先这样，晚上八点一起开黑？")
        };
        const int index = m_simMeIndex - 1;
        ++m_simMeIndex;
        const QString line = meLines[qBound(0, index, 1)];
        QTimer::singleShot(800, this, [this, line]() {
            if (m_simActive) {
                sendChatText(line);
            }
        });
    });
    connect(m_settingsWidget, &SettingsWindow::profileUpdated, this, [this]() {
        refreshProfileSummary();
        applyTheme();
    });
    connect(m_settingsWidget, &SettingsWindow::appearanceApplied, this, [this]() {
        applyTheme();
        rebuildConversationList();
        update();
    });
    connect(m_settingsWidget, &SettingsWindow::logoutRequested, this, &MainWindow::logoutRequested);
    connect(m_settingsWidget, &SettingsWindow::switchAccountRequested, this, &MainWindow::switchAccountRequested);

    connect(m_discoverWidget, &DiscoverPage::momentsRequested, this, [this]() {
        switchCenterPage(m_momentsWidget);
        m_momentsWidget->refresh();
    });
    connect(m_momentsWidget, &MomentsPage::backRequested, this, [this]() {
        switchCenterPage(m_discoverWidget);
        m_discoverWidget->refreshPreview();
    });
}

void MainWindow::refreshRequestBadge() {
    NetworkClient::instance().get("/api/friend-requests/count", [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }

        const int count = response.value("data").toObject().value("count").toInt();
        m_pendingRequestCount = count;
        if (count <= 0) {
            m_requestsButton->setText(QStringLiteral("好友申请"));
            updateBadge(m_friendsBadge, 0);
            return;
        }

        m_requestsButton->setText(QStringLiteral("好友申请 %1").arg(count > 99 ? QStringLiteral("99+") : QString::number(count)));
        updateBadge(m_friendsBadge, count);
    });
}

void MainWindow::notifyIncomingMessage(const QJsonObject& eventObject) {
    const QJsonObject messageObject = eventObject.value("message").toObject();
    const int senderId = messageObject.value("sender_id").toInt();
    if (senderId <= 0 || senderId == NetworkClient::instance().userId()) {
        return;
    }
    const int conversationId = eventObject.value("conversation_id").toInt();
    if (isActiveWindow() && conversationId == m_activeConversationId) {
        return;
    }

    QSettings settings("hchat", "hchat");
    const bool soundEnabled = settings.value("notification/sound", true).toBool();
    const bool popupEnabled = settings.value("notification/popup", true).toBool();
    const bool flashEnabled = settings.value("notification/flash", false).toBool();

    if (soundEnabled) {
        QApplication::beep();
    }
    if (flashEnabled && !isActiveWindow()) {
        QApplication::alert(this, 0);
    }
    const bool windowInBackground = !isVisible() || isMinimized();
    if (popupEnabled && QSystemTrayIcon::isSystemTrayAvailable() && windowInBackground) {
        if (!m_tray) {
            m_tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/assets/icons/chat.png")), this);
            m_tray->setToolTip(QStringLiteral("HChat"));
        }
        if (!m_tray->isVisible()) {
            m_tray->show();
        }
        const QString senderName = messageObject.value("sender_name").toString(QStringLiteral("新消息"));
        const QString preview = previewText(messageObject.value("content").toString());
        m_tray->showMessage(senderName, preview, QIcon(QStringLiteral(":/assets/icons/chat.png")), 4000);
    }
}

void MainWindow::toggleTheme() {
    const bool wasDark = AppSettings::appearanceDarkMode();
    AppSettings::setAppearanceFollowSystem(false);
    AppSettings::setAppearanceLightMode(wasDark);
    AppSettings::applyAppearance(*qApp);
    if (m_settingsWidget) {
        m_settingsWidget->reloadPreferences();
    }
    applyTheme();
    rebuildConversationList();
    update();
    Theme::showToast(this, wasDark ? QStringLiteral("已切换到浅色模式") : QStringLiteral("已切换到深色模式"));
}

void MainWindow::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.drawPixmap(0, 0, Theme::paperBackground(size(), AppSettings::appearanceDarkMode()));
}

void MainWindow::applyTheme() {
    m_conversationListSignature.clear();
    const Theme::Palette p = Theme::palette();
    const bool dark = AppSettings::appearanceDarkMode();
    const QString selBg = dark ? QStringLiteral("rgba(255,226,122,0.16)") : QStringLiteral("#fff1b8");

    QString style = QStringLiteral(
        "#leftRail { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#brandBadge { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:12px; font-size:20px; font-weight:800; }"
        "#brandName { color:%ink%; font-size:21px; font-weight:800; background:transparent; }"
        "#navThemeButton { background:%surface%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; }"
        "#navThemeButton:hover { background:%yellow%; }"
        "#navThemeButton:pressed { background:%yellow%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#listPanel { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#listTitle { color:%ink%; font-size:19px; font-weight:800; background:transparent; }"
        "#listUnreadLabel { color:#2b2118; background:%yellow%; border:2px solid #2b2118; border-radius:10px; padding:1px 7px; font-size:11px; font-weight:700; }"
        "#addFriendButton { background:%accent%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0; }"
        "#addFriendButton:hover { background:%accent2%; }"
        "#addFriendButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#listSearchEdit { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:18px; min-height:32px; padding:0 14px 0 8px; font-size:13px; selection-background-color:%yellow%; selection-color:%ink%; }"
        "#listSearchEdit:focus { border:2px solid %accent%; }"
        "#filterChip { background:%surface%; color:%textSecondary%; border:1.5px solid %hairline%; border-radius:12px; min-height:26px; padding:0 11px; font-size:12px; font-weight:700; }"
        "#filterChip:hover { color:%ink%; border:1.5px solid %ink%; }"
        "#filterChip:checked { color:#2b2118; background:%yellow%; border:2px solid #2b2118; font-weight:700; }"
        "#filterChip:pressed { background:%yellow%; color:#2b2118; }"
        "#requestsButton { background:%surface%; color:%textSecondary%; border:1.5px solid %hairline%; border-radius:12px; min-height:26px; padding:0 10px; font-size:12px; font-weight:700; }"
        "#requestsButton:hover { color:%ink%; border:1.5px solid %ink%; background:%surfaceHover%; }"
        "#requestsButton:pressed { background:%yellow%; color:#2b2118; border:2px solid #2b2118; }"
        "#conversationList { background:transparent; border:none; outline:none; }"
        "#conversationList::item { background:transparent; border:2px solid transparent; border-radius:12px; margin:1px 0; padding:0; }"
        "#conversationList::item:hover { background:%surfaceHover%; }"
        "#conversationList::item:selected { background:%selected%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; }"
        "#emptyIcon { background:%winBar%; border:2px solid %ink%; border-radius:14px; }"
        "#emptyTitle { color:%ink%; font-size:15px; font-weight:800; }"
        "#emptyHint { color:%textSecondary%; font-size:12px; }"
        "#emptyActionButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:700; }"
        "#emptyActionButton:hover { background:%accent2%; }"
        "#emptyActionButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#contentShell { background:transparent; }"
        "#mePage { background:transparent; }"
    );
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%text%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%selected%"), selBg);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    style.replace(QStringLiteral("%danger%"), p.danger);
    setStyleSheet(style);

    Theme::applyPaperShadow(m_listPanel, 5, 5, 46);
    Theme::applyPaperShadow(m_railAvatar, 2, 2, 60);

    const QString badgeStyle = QStringLiteral(
        "QLabel { background:%1; color:#fffdf8; border:2px solid %2; border-radius:8px; font-size:10px; font-weight:800; }"
    ).arg(p.accent, p.text);
    m_conversationsBadge->setStyleSheet(badgeStyle);
    m_friendsBadge->setStyleSheet(badgeStyle);
    m_discoverBadge->setStyleSheet(badgeStyle);
    m_settingsBadge->setStyleSheet(badgeStyle);
    m_conversationsBadge->raise();
    m_friendsBadge->raise();
    m_discoverBadge->raise();
    m_settingsBadge->raise();

    m_themeButton->setIcon(Theme::icon(dark ? Theme::Icon::Sun : Theme::Icon::Moon, QColor(p.text), 18));
    m_themeButton->setStyleSheet(QString(
        "QToolButton { background:%1; border:2px solid %2; border-right:3px solid %2; border-bottom:3px solid %2; border-radius:10px; }"
        "QToolButton:hover { background:%3; }"
        "QToolButton:pressed { background:%3; border-right:1px solid %2; border-bottom:1px solid %2; }"
    ).arg(p.surface, p.text, p.yellow));

    m_addFriendButton->setIcon(Theme::icon(Theme::Icon::Plus, QColor(QStringLiteral("#fffdf8")), 18));

    if (!m_searchEdit->actions().isEmpty()) {
        m_searchEdit->actions().first()->setIcon(Theme::icon(Theme::Icon::Search, QColor(p.textSecondary), 15));
    }

    if (auto* emptyIcon = m_listEmptyWidget->findChild<QLabel*>(QStringLiteral("emptyIcon"))) {
        emptyIcon->setPixmap(Theme::iconPixmap(Theme::Icon::Chat, QColor(p.text), 28));
    }

    updateNavState();
    refreshProfileSummary();
    updateBadge(m_conversationsBadge, totalUnreadCount());
    updateBadge(m_friendsBadge, m_pendingRequestCount);

    m_chatWidget->applyTheme();
    m_friendsWidget->applyTheme();
    m_discoverWidget->applyTheme();
    m_momentsWidget->applyTheme();
    m_settingsWidget->applyTheme();
    rebuildConversationList();
}

void MainWindow::updateNavState() {
    const Theme::Palette p = Theme::palette();
    QWidget* current = m_centerStack ? m_centerStack->currentWidget() : nullptr;
    styleNavButton(m_conversationsTab, Theme::Icon::Chat, current == m_chatWidget, p);
    styleNavButton(m_friendsTab, Theme::Icon::Contacts, current == m_friendsWidget, p);
    styleNavButton(m_discoverTab, Theme::Icon::Discover, current == m_discoverWidget || current == m_momentsWidget, p);
    styleNavButton(m_settingsTab, Theme::Icon::Person, current == m_mePage, p);
}

void MainWindow::stopRealtime() {
    if (m_chatWidget) {
        m_chatWidget->stopRealtime();
    }
    if (m_tray) {
        m_tray->hide();
    }
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    if (obj == m_railAvatar && event->type() == QEvent::MouseButtonPress) {
        m_settingsWidget->reloadProfile();
        refreshProfileSummary();
        switchCenterPage(m_mePage);
        return true;
    }
    return QWidget::eventFilter(obj, event);
}

void MainWindow::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if ((event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowActivate)
        && isActiveWindow() && m_activeConversationId > 0) {
        const int conversationId = m_activeConversationId;
        NetworkClient::instance().post(
            QString("/api/conversations/%1/read").arg(conversationId),
            QJsonObject(),
            [this](bool ok, const QJsonObject& response) {
                Q_UNUSED(response)
                if (ok) refreshConversations();
            });
    }
}

QWidget* MainWindow::buildConversationCard(const ConversationInfo& conversation) const {
    const Theme::Palette p = Theme::palette();
    auto* card = new QWidget();
    card->setAttribute(Qt::WA_StyledBackground, false);
    card->setStyleSheet(QStringLiteral("background:transparent;"));

    auto* layout = new QHBoxLayout(card);
    layout->setContentsMargins(9, 7, 9, 7);
    layout->setSpacing(11);

    const QString displayName = Theme::displayName(conversation.peerNickname, conversation.peerUsername);
    const QString seed = conversation.peerUsername.isEmpty() ? displayName : conversation.peerUsername;

    auto* avatarWrap = new QWidget(card);
    avatarWrap->setFixedSize(44, 44);
    avatarWrap->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* avatar = new QLabel(displayName.left(1).toUpper(), avatarWrap);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(44, 44);
    avatar->setStyleSheet(Theme::avatarStyle(seed, 44, 16));
    avatar->move(0, 0);

    const bool online = conversation.peerStatus == 1;
    auto* dot = new QLabel(avatarWrap);
    dot->setFixedSize(11, 11);
    dot->setStyleSheet(QString("QLabel { background:%1; border:2px solid %2; border-radius:6px; }")
        .arg(online ? QStringLiteral("#35a474") : p.textMuted, p.surface));
    dot->move(33, 33);
    dot->raise();
    layout->addWidget(avatarWrap);

    auto* body = new QWidget(card);
    body->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(3);

    auto* nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(6);
    auto* name = new QLabel(displayName, body);
    name->setStyleSheet(QString("QLabel { color:%1; font-size:14px; font-weight:700; background:transparent; }").arg(p.text));
    nameRow->addWidget(name);
    nameRow->addStretch();
    auto* time = new QLabel(conversationTimeText(conversation.lastTime), body);
    time->setStyleSheet(QString("QLabel { color:%1; font-size:11px; font-weight:600; background:transparent; }").arg(p.textMuted));
    nameRow->addWidget(time);
    bodyLayout->addLayout(nameRow);

    auto* previewRow = new QHBoxLayout();
    previewRow->setContentsMargins(0, 0, 0, 0);
    previewRow->setSpacing(6);
    const QString preview = conversation.lastContent.isEmpty()
        ? QStringLiteral("暂无消息")
        : previewText(conversation.lastContent);
    auto* message = new QLabel(body);
    QFont previewFont = message->font();
    previewFont.setPixelSize(12);
    message->setText(QFontMetrics(previewFont).elidedText(preview, Qt::ElideRight, 196));
    message->setToolTip(preview);
    message->setStyleSheet(QString("QLabel { color:%1; font-size:12px; background:transparent; }").arg(p.textSecondary));
    message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    previewRow->addWidget(message, 1);

    if (conversation.unreadCount > 0) {
        auto* unread = new QLabel(body);
        unread->setAlignment(Qt::AlignCenter);
        const QString text = conversation.unreadCount > 99 ? QStringLiteral("99+") : QString::number(conversation.unreadCount);
        unread->setText(text);
        unread->setFixedHeight(18);
        unread->setMinimumWidth(18);
        unread->setStyleSheet(QString("QLabel { background:%1; color:#fffdf8; border:1.5px solid %2; border-radius:9px; padding:0 5px; font-size:10px; font-weight:800; }").arg(p.accent, p.text));
        previewRow->addWidget(unread);
    }
    bodyLayout->addLayout(previewRow);
    layout->addWidget(body, 1);

    return card;
}

void MainWindow::updateListEmptyState() {
    const bool empty = m_conversationList->count() == 0;
    m_conversationList->setVisible(!empty);
    m_listEmptyWidget->setVisible(empty);
}

void MainWindow::doRefreshConversations() {
    NetworkClient::instance().get("/api/conversations", [this](bool ok, const QJsonObject& response) {
        const int code = response.value("code").toInt(-1);
        if (!ok || code != 0) {
            return;
        }

        m_handlingSessionExpiry = false;
        m_conversations.clear();
        const QJsonArray array = response.value("data").toArray();
        for (const QJsonValue& value : array) {
            m_conversations.append(conversationFromJson(value.toObject()));
        }
        std::stable_sort(m_conversations.begin(), m_conversations.end(), &MainWindow::conversationLess);

        if (m_activeConversationId > 0 && m_chatWidget) {
            for (const ConversationInfo& conversation : m_conversations) {
                if (conversation.conversationId == m_activeConversationId) {
                    m_chatWidget->updateConversationMeta(conversation);
                    break;
                }
            }
        }

        const int total = totalUnreadCount();
        updateBadge(m_conversationsBadge, total);
        if (total > 0) {
            m_listUnreadLabel->setText(QStringLiteral("%1 条未读").arg(total > 99 ? QStringLiteral("99+") : QString::number(total)));
            m_listUnreadLabel->show();
        } else {
            m_listUnreadLabel->hide();
        }
        rebuildConversationList();
    });
}

void MainWindow::refreshConversations() {
    if (m_conversationRefreshTimer) {
        if (!m_conversationRefreshTimer->isActive()) {
            m_conversationRefreshTimer->start();
        }
        return;
    }
    doRefreshConversations();
}

void MainWindow::refreshFriends() {
    m_friendsWidget->refresh();
}

void MainWindow::refreshProfileSummary() {
    const QString username = NetworkClient::instance().username();
    const QString displayName = Theme::displayName(NetworkClient::instance().nickname(), username);
    const QString seed = username.isEmpty() ? displayName : username;

    const QString initial = displayName.isEmpty() ? QStringLiteral("我") : displayName.left(1).toUpper();
    if (m_railAvatar) {
        m_railAvatar->setText(initial);
        m_railAvatar->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("me") : seed, 36, 14));
    }
    if (m_settingsWidget) {
        m_settingsWidget->updateProfileSummary();
    }
}

void MainWindow::rebuildConversationList() {
    const int previousConversationId = m_activeConversationId;
    int rowToSelect = -1;

    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    QString signature = keyword + QLatin1Char('|')
        + (m_filterUnreadOnly ? QLatin1Char('1') : QLatin1Char('0')) + QLatin1Char('|')
        + QString::number(m_pendingPeerId);
    for (const ConversationInfo& conversation : m_conversations) {
        signature += QStringLiteral(";%1|%2|%3|%4|%5|%6|%7|%8")
            .arg(conversation.conversationId)
            .arg(conversation.peerId)
            .arg(conversation.peerNickname, conversation.peerUsername, conversation.lastContent, conversation.lastTime)
            .arg(conversation.unreadCount)
            .arg(conversation.peerStatus);
    }
    if (signature == m_conversationListSignature) {
        return;
    }
    m_conversationListSignature = signature;

    {
        const QSignalBlocker blocker(m_conversationList);
        m_conversationList->clear();

        int visibleRow = 0;
        for (int i = 0; i < m_conversations.size(); ++i) {
            const ConversationInfo& conversation = m_conversations.at(i);
            if (m_filterUnreadOnly && conversation.unreadCount <= 0) {
                continue;
            }
            const QString displayName = Theme::displayName(conversation.peerNickname, conversation.peerUsername);
            if (!keyword.isEmpty()
                && !displayName.contains(keyword, Qt::CaseInsensitive)
                && !conversation.peerUsername.contains(keyword, Qt::CaseInsensitive)
                && !previewText(conversation.lastContent).contains(keyword, Qt::CaseInsensitive)) {
                continue;
            }

            auto* item = new QListWidgetItem(m_conversationList);
            item->setSizeHint(QSize(0, 68));
            item->setData(Qt::UserRole, conversation.conversationId);
            item->setData(Qt::UserRole + 1, conversation.peerId);
            m_conversationList->addItem(item);
            m_conversationList->setItemWidget(item, buildConversationCard(conversation));

            if (m_pendingPeerId > 0 && conversation.peerId == m_pendingPeerId) {
                rowToSelect = visibleRow;
            } else if (m_pendingPeerId <= 0 && previousConversationId > 0 && conversation.conversationId == previousConversationId) {
                rowToSelect = visibleRow;
            }
            ++visibleRow;
        }

        if (rowToSelect < 0 && m_conversationList->count() > 0) {
            rowToSelect = 0;
        }

        if (rowToSelect >= 0 && m_conversationList->currentRow() != rowToSelect) {
            m_conversationList->setCurrentRow(rowToSelect);
        }
    }

    updateListEmptyState();

    if (rowToSelect >= 0 && m_conversationList->item(rowToSelect)) {
        const int conversationId = m_conversationList->item(rowToSelect)->data(Qt::UserRole).toInt();
        if (previousConversationId != conversationId || m_pendingPeerId > 0) {
            openConversationAt(rowToSelect);
        }
    }
}

void MainWindow::openConversationAt(int index) {
    if (index < 0 || index >= m_conversationList->count()) {
        return;
    }

    const int selectedConversationId = m_conversationList->item(index)->data(Qt::UserRole).toInt();
    ConversationInfo conversation;
    bool found = false;
    for (const ConversationInfo& item : m_conversations) {
        if (item.conversationId == selectedConversationId) {
            conversation = item;
            found = true;
            break;
        }
    }
    if (!found) {
        return;
    }

    if (m_activeConversationId == conversation.conversationId && m_pendingPeerId == 0) {
        return;
    }

    m_activeConversationId = conversation.conversationId;
    if (m_pendingPeerId == conversation.peerId) {
        m_pendingPeerId = 0;
    }

    switchCenterPage(m_chatWidget);
    m_chatWidget->openConversation(conversation);

    NetworkClient::instance().post(
        QString("/api/conversations/%1/read").arg(conversation.conversationId),
        QJsonObject(),
        [this](bool ok, const QJsonObject&) {
            if (ok) refreshConversations();
        });
}

void MainWindow::openChatWithFriend(int friendUserId) {
    m_pendingPeerId = friendUserId;
    switchCenterPage(m_chatWidget);
    QJsonObject payload;
    payload.insert("friend_id", friendUserId);
    NetworkClient::instance().post("/api/conversations/start", payload, [this, friendUserId](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            refreshConversations();
            return;
        }

        ConversationInfo conversation = conversationFromJson(response.value("data").toObject());
        bool found = false;
        for (int i = 0; i < m_conversations.size(); ++i) {
            if (m_conversations[i].conversationId == conversation.conversationId) {
                m_conversations[i] = conversation;
                found = true;
                break;
            }
        }
        if (!found) {
            m_conversations.prepend(conversation);
        }

        m_pendingPeerId = friendUserId;
        rebuildConversationList();
        refreshConversations();
    });
}

void MainWindow::sendChatText(const QString& text) {
    if (m_chatWidget) {
        m_chatWidget->sendTextMessage(text);
    }
}

void MainWindow::startSimulation(int friendUserId, const QString& friendUsername) {
    m_simActive = true;
    m_simMeIndex = 1;
    openChatWithFriend(friendUserId);

    QString safeProfile = friendUsername;
    safeProfile.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_\\-]")), QStringLiteral("_"));

    QProcess process;
    process.setProgram(QCoreApplication::applicationFilePath());
    process.setWorkingDirectory(QCoreApplication::applicationDirPath());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("HCHAT_CONFIG_PROFILE"), QStringLiteral("sim_%1").arg(safeProfile));
    env.insert(QStringLiteral("HCHAT_SIM_ACCOUNT"), friendUsername);
    env.insert(QStringLiteral("HCHAT_SIM_PASSWORD"), QStringLiteral("123456"));
    env.insert(QStringLiteral("HCHAT_SIM_OPEN_PEER_ID"), QString::number(NetworkClient::instance().userId()));
    env.insert(QStringLiteral("HCHAT_SIM_AUTOPLAY"), QStringLiteral("friend"));
    process.setProcessEnvironment(env);
    if (!process.startDetached()) {
        m_simActive = false;
        Theme::showToast(this, QStringLiteral("无法启动第二个客户端窗口"));
        return;
    }

    Theme::showToast(this, QStringLiteral("已为「%1」打开独立客户端，正在模拟对话…").arg(friendUsername));
    const QString firstLine = QStringLiteral("在吗？我点了「模拟对话」，给你单独开了一个客户端窗口。");
    QTimer::singleShot(4200, this, [this, firstLine]() {
        if (m_simActive) {
            sendChatText(firstLine);
        }
    });
}

void MainWindow::switchCenterPage(QWidget* page) {
    const bool changed = m_centerStack->currentWidget() != page;
    m_centerStack->setCurrentWidget(page);
    m_listPanel->setVisible(page == m_chatWidget);
    updateNavState();
    if (changed) {
        Theme::fadeInWidget(page, 150, 0.0);
    }
}

