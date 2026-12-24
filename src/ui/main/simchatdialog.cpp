#include "simchatdialog.h"

#include "../../core/networkclient.h"
#include "../common/theme.h"

#include <QCloseEvent>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {

QString identityName(const SimIdentity& identity) {
    const QString name = Theme::displayName(identity.nickname, identity.username);
    return name.isEmpty() ? QStringLiteral("用户") : name;
}

void requestJson(QNetworkAccessManager* network,
                 const QString& method,
                 const QString& url,
                 const QString& token,
                 const QJsonObject& body,
                 QObject* context,
                 std::function<void(bool, const QJsonObject&)> callback) {
    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (!token.isEmpty()) {
        request.setRawHeader("Authorization", QByteArray("Bearer ") + token.toUtf8());
    }
    QNetworkReply* reply = method == QStringLiteral("POST")
        ? network->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact))
        : network->get(request);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, callback]() {
        const bool networkOk = reply->error() == QNetworkReply::NoError;
        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
        const QJsonObject object = document.object();
        const bool ok = networkOk && document.isObject()
            && object.value(QStringLiteral("code")).toInt(-1) == 0;
        if (callback) {
            callback(ok, object);
        }
        reply->deleteLater();
    });
}

class GridCanvas : public QFrame {
public:
    explicit GridCanvas(QWidget* parent = nullptr) : QFrame(parent) {
        setAttribute(Qt::WA_StyledBackground, false);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event)
        const Theme::Palette p = Theme::palette();
        QPainter painter(this);
        painter.fillRect(rect(), QColor(p.gridBg));
        painter.setPen(QPen(QColor(p.gridLine), 1));
        const int step = 22;
        for (int x = step; x < width(); x += step) {
            painter.drawLine(x, 0, x, height());
        }
        for (int y = step; y < height(); y += step) {
            painter.drawLine(0, y, width(), y);
        }
    }
};

} // namespace

SimChatWindow::SimChatWindow(const SimIdentity& viewer, const SimIdentity& other, bool viewerIsMe, QWidget* parent)
    : QWidget(parent, Qt::Window), m_viewer(viewer), m_other(other), m_viewerIsMe(viewerIsMe) {
    setObjectName(QStringLiteral("simChatWindow"));
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(QStringLiteral("%1（%2） · 模拟聊天")
        .arg(identityName(viewer), viewerIsMe ? QStringLiteral("我") : QStringLiteral("好友")));
    resize(540, 720);
    setMinimumSize(420, 520);
    buildUi();
    applyTheme();
}

void SimChatWindow::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(0);

    auto* shell = new QFrame(this);
    shell->setObjectName(QStringLiteral("simShell"));
    shell->setAttribute(Qt::WA_StyledBackground, true);
    auto* shellLayout = new QVBoxLayout(shell);
    shellLayout->setContentsMargins(2, 2, 2, 2);
    shellLayout->setSpacing(0);
    root->addWidget(shell);

    auto* header = new QFrame(shell);
    header->setObjectName(QStringLiteral("simHeader"));
    header->setAttribute(Qt::WA_StyledBackground, true);
    header->setFixedHeight(58);
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(14, 0, 14, 0);
    headerLayout->setSpacing(9);
    headerLayout->addWidget(new Theme::PaperDots(header), 0, Qt::AlignVCenter);

    const QString name = identityName(m_viewer);
    const QString seed = m_viewer.username.isEmpty() ? name : m_viewer.username;
    auto* avatar = new QLabel(name.left(1).toUpper(), header);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(34, 34);
    avatar->setStyleSheet(Theme::avatarStyle(seed, 34, 13));
    headerLayout->addWidget(avatar);

    auto* nameLabel = new QLabel(name, header);
    nameLabel->setObjectName(QStringLiteral("simName"));
    headerLayout->addWidget(nameLabel);
    auto* roleTag = new QLabel(m_viewerIsMe ? QStringLiteral("我") : QStringLiteral("好友"), header);
    roleTag->setObjectName(QStringLiteral("simRoleTag"));
    headerLayout->addWidget(roleTag, 0, Qt::AlignVCenter);
    headerLayout->addStretch();

    m_statusPill = new QLabel(QStringLiteral("准备中…"), header);
    m_statusPill->setObjectName(QStringLiteral("simPill"));
    headerLayout->addWidget(m_statusPill, 0, Qt::AlignVCenter);
    shellLayout->addWidget(header);

    auto* canvas = new GridCanvas(shell);
    auto* canvasLayout = new QVBoxLayout(canvas);
    canvasLayout->setContentsMargins(0, 0, 0, 0);
    canvasLayout->setSpacing(0);

    m_scroll = new QScrollArea(canvas);
    m_scroll->setObjectName(QStringLiteral("simScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_content = new QWidget(m_scroll);
    m_content->setObjectName(QStringLiteral("simBody"));
    m_messagesLayout = new QVBoxLayout(m_content);
    m_messagesLayout->setContentsMargins(18, 16, 18, 16);
    m_messagesLayout->setSpacing(10);
    m_messagesLayout->addStretch(1);
    m_scroll->setWidget(m_content);
    canvasLayout->addWidget(m_scroll);
    shellLayout->addWidget(canvas, 1);

    auto* composer = new QFrame(shell);
    composer->setObjectName(QStringLiteral("simComposer"));
    composer->setAttribute(Qt::WA_StyledBackground, true);
    auto* composerLayout = new QVBoxLayout(composer);
    composerLayout->setContentsMargins(12, 10, 12, 12);
    composerLayout->setSpacing(6);

    auto* inputRow = new QHBoxLayout();
    inputRow->setContentsMargins(0, 0, 0, 0);
    inputRow->setSpacing(8);
    m_input = new QPlainTextEdit(composer);
    m_input->setObjectName(QStringLiteral("simInput"));
    m_input->setPlaceholderText(QStringLiteral("以「%1」的身份输入消息…").arg(name));
    m_input->setFixedHeight(62);
    m_input->installEventFilter(this);
    inputRow->addWidget(m_input, 1);

    m_sendButton = new QPushButton(QStringLiteral("发送"), composer);
    m_sendButton->setObjectName(QStringLiteral("simSendButton"));
    m_sendButton->setCursor(Qt::PointingHandCursor);
    m_sendButton->setFixedHeight(38);
    m_sendButton->setMinimumWidth(74);
    inputRow->addWidget(m_sendButton, 0, Qt::AlignBottom);
    composerLayout->addLayout(inputRow);

    m_hint = new QLabel(QStringLiteral("当前身份：%1 · Enter 发送 · Shift+Enter 换行").arg(name), composer);
    m_hint->setObjectName(QStringLiteral("simHint"));
    composerLayout->addWidget(m_hint);
    shellLayout->addWidget(composer);

    connect(m_sendButton, &QPushButton::clicked, this, &SimChatWindow::submit);
}

void SimChatWindow::applyTheme() {
    const Theme::Palette p = Theme::palette();
    QString style = QStringLiteral(
        "QWidget#simChatWindow { background:%appBg%; }"
        "QFrame#simShell { background:%surface%; border:2px solid %text%; border-radius:14px; }"
        "QFrame#simHeader { background:%winBar%; border:none; border-bottom:2px solid %text%; border-top-left-radius:11px; border-top-right-radius:11px; }"
        "QLabel#simName { color:%text%; font-size:15px; font-weight:800; background:transparent; }"
        "QLabel#simRoleTag { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; border-radius:9px; padding:1px 8px; font-size:11px; font-weight:700; }"
        "QLabel#simPill { color:#2b2118; background:%yellow%; border:2px solid #2b2118; border-radius:10px; padding:3px 10px; font-size:11px; font-weight:700; }"
        "QScrollArea#simScroll { background:transparent; border:none; }"
        "QScrollArea#simScroll > QWidget > QWidget { background:transparent; }"
        "QFrame#simBubbleMine { background:%bubbleMine%; border:2px solid %text%; border-radius:12px; }"
        "QFrame#simBubbleOther { background:%bubbleOther%; border:2px solid %text%; border-radius:12px; }"
        "QLabel#simBubbleTextMine { color:%bubbleMineText%; font-size:13px; background:transparent; }"
        "QLabel#simBubbleTextOther { color:%bubbleOtherText%; font-size:13px; background:transparent; }"
        "QLabel#simBubbleTime { color:%textMuted%; font-size:10px; background:transparent; }"
        "QFrame#simComposer { background:%surface%; border:none; border-top:2px solid %text%; border-bottom-left-radius:11px; border-bottom-right-radius:11px; }"
        "QPlainTextEdit#simInput { background:%surface%; color:%text%; border:2px solid %text%; border-radius:10px; padding:8px 10px; font-size:13px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QPlainTextEdit#simInput:focus { border:2px solid %accent%; }"
        "QPushButton#simSendButton { background:%accent%; color:#fffdf8; border:2px solid %text%; border-right:3px solid %text%; border-bottom:3px solid %text%; border-radius:10px; padding:0 18px; font-size:13px; font-weight:800; }"
        "QPushButton#simSendButton:hover { background:%accent2%; }"
        "QPushButton#simSendButton:pressed { background:%accent2%; border-right:1px solid %text%; border-bottom:1px solid %text%; }"
        "QLabel#simHint { color:%textMuted%; font-size:11px; background:transparent; }"
        "QScrollBar:vertical { width:8px; background:transparent; margin:2px; }"
        "QScrollBar::handle:vertical { background:%surfaceAlt%; border:1.5px solid %text%; border-radius:4px; min-height:28px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }"
    );
    style.replace(QStringLiteral("%appBg%"), p.appBg);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%text%"), p.text);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    style.replace(QStringLiteral("%bubbleMine%"), p.bubbleMine);
    style.replace(QStringLiteral("%bubbleMineText%"), p.bubbleMineText);
    style.replace(QStringLiteral("%bubbleOther%"), p.bubbleOther);
    style.replace(QStringLiteral("%bubbleOtherText%"), p.bubbleOtherText);
    setStyleSheet(style);
}

void SimChatWindow::setStatusText(const QString& text) {
    if (m_statusPill) {
        m_statusPill->setText(text);
    }
}

void SimChatWindow::setMessages(const QVector<Message>& messages) {
    m_messages = messages;
    render();
}

bool SimChatWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if ((keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter)
            && !(keyEvent->modifiers() & Qt::ShiftModifier)) {
            submit();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SimChatWindow::closeEvent(QCloseEvent* event) {
    emit closedByUser();
    QWidget::closeEvent(event);
}

void SimChatWindow::submit() {
    if (!m_input) {
        return;
    }
    const QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty()) {
        return;
    }
    m_input->clear();
    emit messageSubmitted(text);
}

void SimChatWindow::render() {
    if (!m_messagesLayout || !m_content) {
        return;
    }
    while (QLayoutItem* item = m_messagesLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    const QString viewerSeed = m_viewer.username.isEmpty() ? identityName(m_viewer) : m_viewer.username;
    const QString otherSeed = m_other.username.isEmpty() ? identityName(m_other) : m_other.username;

    for (const Message& message : m_messages) {
        const bool mine = message.senderId == m_viewer.userId;
        auto* row = new QWidget(m_content);
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(8);

        const QString seed = mine ? viewerSeed : otherSeed;
        const QString senderName = mine ? identityName(m_viewer) : identityName(m_other);
        auto* avatar = new QLabel(senderName.left(1).toUpper(), row);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setFixedSize(28, 28);
        avatar->setStyleSheet(Theme::avatarStyle(seed, 28, 11));

        auto* bubble = new QFrame(row);
        bubble->setObjectName(mine ? QStringLiteral("simBubbleMine") : QStringLiteral("simBubbleOther"));
        bubble->setAttribute(Qt::WA_StyledBackground, true);
        bubble->setMaximumWidth(350);
        auto* bubbleLayout = new QVBoxLayout(bubble);
        bubbleLayout->setContentsMargins(11, 7, 11, 7);
        bubbleLayout->setSpacing(3);

        auto* text = new QLabel(message.content, bubble);
        text->setObjectName(mine ? QStringLiteral("simBubbleTextMine") : QStringLiteral("simBubbleTextOther"));
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setMaximumWidth(318);
        bubbleLayout->addWidget(text);

        auto* time = new QLabel(message.time, bubble);
        time->setObjectName(QStringLiteral("simBubbleTime"));
        bubbleLayout->addWidget(time, 0, mine ? Qt::AlignRight : Qt::AlignLeft);

        if (mine) {
            rowLayout->addStretch(1);
            rowLayout->addWidget(bubble, 0, Qt::AlignTop);
            rowLayout->addWidget(avatar, 0, Qt::AlignTop);
        } else {
            rowLayout->addWidget(avatar, 0, Qt::AlignTop);
            rowLayout->addWidget(bubble, 0, Qt::AlignTop);
            rowLayout->addStretch(1);
        }
        m_messagesLayout->addWidget(row);
    }
    m_messagesLayout->addStretch(1);

    QPointer<QScrollArea> scroll = m_scroll;
    auto scrollToBottom = [scroll]() {
        if (scroll) {
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        }
    };
    QTimer::singleShot(0, this, scrollToBottom);
    QTimer::singleShot(90, this, scrollToBottom);
    QTimer::singleShot(200, this, scrollToBottom);
}

SimChatSession::SimChatSession(const SimIdentity& me, const SimIdentity& peer, const QString& myToken, QWidget* parent)
    : QObject(parent), m_me(me), m_peer(peer), m_myToken(myToken) {
    m_baseUrl = NetworkClient::instance().baseUrl();
    m_network = new QNetworkAccessManager(this);
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(700);
    connect(m_pollTimer, &QTimer::timeout, this, [this]() {
        if (m_live && m_conversationId > 0) {
            refreshFromServer();
        }
    });

    m_script = {
        {true, QStringLiteral("在吗？我点了一下「模拟对话」，开了两个聊天窗口。")},
        {false, QStringLiteral("在的！我这边也看到第二个窗口弹出来了。")},
        {true, QStringLiteral("测试一下实时收发：这条和下一条应该会立刻出现在两边。")},
        {false, QStringLiteral("收到，两个窗口都同步显示了，延迟很低。")},
        {true, QStringLiteral("那就先这样，晚上八点一起开黑？")},
        {false, QStringLiteral("好呀，八点见！")}
    };
}

SimChatSession::~SimChatSession() {
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    if (m_leftWindow) {
        m_leftWindow->disconnect(this);
        m_leftWindow->close();
    }
    if (m_rightWindow) {
        m_rightWindow->disconnect(this);
        m_rightWindow->close();
    }
}

bool SimChatSession::windowsAlive() const {
    return m_leftWindow || m_rightWindow;
}

void SimChatSession::start() {
    if (m_myToken.isEmpty() || m_me.userId <= 0 || m_peer.userId <= 0) {
        m_live = false;
        createWindows();
        updateStatusText(QStringLiteral("离线演示"));
        scheduleNext(800);
        return;
    }
    loginPeer();
}

void SimChatSession::loginPeer() {
    const QJsonObject body{
        {QStringLiteral("username"), m_peer.username},
        {QStringLiteral("password"), QStringLiteral("123456")}
    };
    requestJson(m_network, QStringLiteral("POST"), m_baseUrl + QStringLiteral("/api/login"),
                QString(), body, this, [this](bool ok, const QJsonObject& response) {
        const QJsonObject data = response.value(QStringLiteral("data")).toObject();
        const QString token = data.value(QStringLiteral("token")).toString();
        if (ok && !token.isEmpty()) {
            m_live = true;
            m_peerToken = token;
            if (data.value(QStringLiteral("user_id")).toInt() > 0) {
                m_peer.userId = data.value(QStringLiteral("user_id")).toInt();
            }
            startConversation();
            return;
        }
        m_live = false;
        createWindows();
        updateStatusText(QStringLiteral("离线演示"));
        scheduleNext(800);
    });
}

void SimChatSession::startConversation() {
    const QJsonObject body{{QStringLiteral("friend_id"), m_peer.userId}};
    requestJson(m_network, QStringLiteral("POST"), m_baseUrl + QStringLiteral("/api/conversations/start"),
                m_myToken, body, this, [this](bool ok, const QJsonObject& response) {
        const QJsonObject data = response.value(QStringLiteral("data")).toObject();
        m_conversationId = ok ? data.value(QStringLiteral("conversation_id")).toInt() : 0;
        if (m_conversationId <= 0) {
            m_live = false;
            createWindows();
            updateStatusText(QStringLiteral("离线演示"));
            scheduleNext(800);
            return;
        }
        createWindows();
        updateStatusText(QStringLiteral("实时模拟中…"));
        if (!m_pollTimer->isActive()) {
            m_pollTimer->start();
        }
        refreshFromServer([this]() {
            scheduleNext(900);
        });
    });
}

void SimChatSession::createWindows() {
    if (m_leftWindow || m_rightWindow) {
        return;
    }
    m_leftWindow = new SimChatWindow(m_me, m_peer, true);
    m_rightWindow = new SimChatWindow(m_peer, m_me, false);
    connect(m_leftWindow, &SimChatWindow::messageSubmitted, this, [this](const QString& text) {
        sendFromWindow(true, text);
    });
    connect(m_rightWindow, &SimChatWindow::messageSubmitted, this, [this](const QString& text) {
        sendFromWindow(false, text);
    });
    connect(m_leftWindow, &QObject::destroyed, this, [this]() {
        QTimer::singleShot(0, this, &SimChatSession::checkWindowsClosed);
    });
    connect(m_rightWindow, &QObject::destroyed, this, [this]() {
        QTimer::singleShot(0, this, &SimChatSession::checkWindowsClosed);
    });

    QRect area(120, 80, 1400, 800);
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        area = screen->availableGeometry();
    }
    const int width = qMin(540, qMax(400, (area.width() - 48) / 2));
    const int height = qMin(720, qMax(480, area.height() - 70));
    const int gap = 18;
    const int startX = area.x() + qMax(0, (area.width() - (width * 2 + gap)) / 2);
    const int startY = area.y() + qMax(0, (area.height() - height) / 2);
    m_leftWindow->resize(width, height);
    m_rightWindow->resize(width, height);
    m_leftWindow->move(startX, startY);
    m_rightWindow->move(startX + width + gap, startY);
    if (!m_messages.isEmpty()) {
        m_leftWindow->setMessages(m_messages);
        m_rightWindow->setMessages(m_messages);
        m_leftWindow->setStatusText(m_live ? QStringLiteral("实时") : QStringLiteral("离线演示"));
    }
    m_leftWindow->show();
    m_rightWindow->show();
    m_leftWindow->raise();
    m_rightWindow->raise();
}

void SimChatSession::checkWindowsClosed() {
    if (windowsAlive()) {
        return;
    }
    if (m_pollTimer) {
        m_pollTimer->stop();
    }
    deleteLater();
}

void SimChatSession::updateStatusText(const QString& text) {
    if (m_leftWindow) {
        m_leftWindow->setStatusText(text);
    }
    if (m_rightWindow) {
        m_rightWindow->setStatusText(text);
    }
}

void SimChatSession::refreshFromServer(std::function<void()> done) {
    if (m_myToken.isEmpty() || m_conversationId <= 0) {
        if (done) {
            done();
        }
        return;
    }
    const QString url = m_baseUrl + QStringLiteral("/api/messages/history/%1?after_id=0&limit=200").arg(m_conversationId);
    requestJson(m_network, QStringLiteral("GET"), url, m_myToken, QJsonObject(), this,
                [this, done](bool ok, const QJsonObject& response) {
        if (ok) {
            QVector<SimChatWindow::Message> parsed;
            QString signature;
            const QJsonArray array = response.value(QStringLiteral("data")).toArray();
            for (const QJsonValue& value : array) {
                const QJsonObject item = value.toObject();
                SimChatWindow::Message message;
                message.id = item.value(QStringLiteral("message_id")).toInt();
                message.senderId = item.value(QStringLiteral("sender_id")).toInt();
                message.content = item.value(QStringLiteral("content")).toString();
                const QString createdAt = item.value(QStringLiteral("created_at")).toString();
                message.time = createdAt.contains(QLatin1Char(' ')) ? createdAt.section(QLatin1Char(' '), -1) : createdAt;
                signature += QString::number(message.id) + QLatin1Char('|');
                parsed.append(message);
            }
            if (signature != m_historySignature) {
                m_historySignature = signature;
                m_messages = parsed;
                if (m_leftWindow) {
                    m_leftWindow->setMessages(m_messages);
                }
                if (m_rightWindow) {
                    m_rightWindow->setMessages(m_messages);
                }
            }
        }
        if (done) {
            done();
        }
    });
}

void SimChatSession::scheduleNext(int delayMs) {
    QTimer::singleShot(delayMs, this, [this]() { sendNext(); });
}

void SimChatSession::sendNext() {
    if (m_finished) {
        return;
    }
    if (m_step >= m_script.size()) {
        finish();
        return;
    }
    const bool fromMe = m_script.at(m_step).first;
    const QString content = m_script.at(m_step).second;
    sendFromWindow(fromMe, content, [this](bool) {
        ++m_step;
        if (m_step >= m_script.size()) {
            finish();
        } else {
            scheduleNext(950);
        }
    });
}

void SimChatSession::sendFromWindow(bool fromMe, const QString& content, std::function<void(bool)> done) {
    const QString text = content.trimmed();
    if (text.isEmpty()) {
        if (done) {
            done(false);
        }
        return;
    }
    if (m_live && m_conversationId > 0) {
        const QString token = fromMe ? m_myToken : m_peerToken;
        const int receiverId = fromMe ? m_peer.userId : m_me.userId;
        if (!token.isEmpty()) {
            const QJsonObject body{
                {QStringLiteral("receiver_id"), receiverId},
                {QStringLiteral("content"), text}
            };
            requestJson(m_network, QStringLiteral("POST"), m_baseUrl + QStringLiteral("/api/messages/send"),
                        token, body, this, [this, fromMe, text, done](bool ok, const QJsonObject&) {
                if (ok) {
                    refreshFromServer([done]() {
                        if (done) {
                            done(true);
                        }
                    });
                    return;
                }
                appendLocal(fromMe, text);
                if (done) {
                    done(false);
                }
            });
            return;
        }
    }
    appendLocal(fromMe, text);
    if (done) {
        done(true);
    }
}

void SimChatSession::appendLocal(bool fromMe, const QString& content) {
    SimChatWindow::Message message;
    message.id = m_localId--;
    message.senderId = fromMe ? m_me.userId : m_peer.userId;
    message.content = content;
    message.time = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    m_messages.append(message);
    if (m_leftWindow) {
        m_leftWindow->setMessages(m_messages);
    }
    if (m_rightWindow) {
        m_rightWindow->setMessages(m_messages);
    }
}

void SimChatSession::finish() {
    m_finished = true;
    updateStatusText(m_live ? QStringLiteral("实时同步 · 可继续输入") : QStringLiteral("离线演示 · 可继续输入"));
}
