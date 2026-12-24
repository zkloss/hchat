#include "chatwidget.h"

#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/dialoghelpers.h"
#include "../common/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QEnterEvent>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMediaPlayer>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QMimeType>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QProcess>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSettings>
#include <QStyle>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextCursor>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVideoFrame>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAudioOutput>
#include <QVideoSink>
#else
#include <QVideoProbe>
#endif

#include <functional>

namespace {

// 消息行：鼠标悬停时才显示右侧的操作按钮（不占位跳动）
class MessageRow : public QWidget {
public:
    explicit MessageRow(QWidget* parent = nullptr) : QWidget(parent) {}

    void setActionButton(QToolButton* button) {
        m_action = button;
        if (m_action) {
            m_icon = m_action->icon();
            m_action->setIcon(QIcon());
        }
    }

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent* event) override {
        QWidget::enterEvent(event);
        if (m_action) {
            m_action->setIcon(m_icon);
        }
    }
#else
    void enterEvent(QEvent* event) override {
        QWidget::enterEvent(event);
        if (m_action) {
            m_action->setIcon(m_icon);
        }
    }
#endif
    void leaveEvent(QEvent* event) override {
        QWidget::leaveEvent(event);
        if (m_action) {
            m_action->setIcon(QIcon());
        }
    }

private:
    QPointer<QToolButton> m_action;
    QIcon m_icon;

};

struct FileMessageInfo {
    qint64 attachmentId = 0;
    QString name;
    QString path;
    QString kind;
    QString mimeType;
    QString data;
    QString url;
    qint64 size = 0;
};

struct EmojiItem {
    const char* file;
    const char* tip;
};

struct EmojiCategory {
    const char* name;
    const EmojiItem* items;
    int count;
};

// 表情包：AI 生成的手绘蜡笔贴纸风（assets/emoji/d_*.png，详见 assets/emoji/CREDITS.md）
// 旧版 OpenMoji 表情文件仍保留在资源中，仅用于兼容历史消息
const EmojiItem kEmojiSmileys[] = {
    {"d_happy.png", "大笑"}, {"d_smile.png", "微笑"}, {"d_wink.png", "眨眼"}, {"d_heart_eyes.png", "花痴"}
};
const EmojiItem kEmojiMoods[] = {
    {"d_angry.png", "生气"}, {"d_cry.png", "大哭"}, {"d_sad.png", "委屈"}, {"d_shocked.png", "震惊"}
};
const EmojiItem kEmojiGestures[] = {
    {"d_thumbsup.png", "点赞"}, {"d_fingerheart.png", "比心"}, {"d_clap.png", "鼓掌"}, {"d_ok.png", "OK"}
};
const EmojiItem kEmojiAnimals[] = {
    {"d_cat.png", "猫猫"}, {"d_dog.png", "狗狗"}, {"d_rabbit.png", "兔兔"}, {"d_panda.png", "熊猫"}
};
const EmojiItem kEmojiFoods[] = {
    {"d_coffee.png", "咖啡"}, {"d_milktea.png", "奶茶"}, {"d_cake.png", "蛋糕"}, {"d_watermelon.png", "西瓜"}
};
const EmojiItem kEmojiDaily[] = {
    {"d_sun.png", "太阳"}, {"d_moon.png", "晚安"}, {"d_gift.png", "礼物"}, {"d_heart.png", "爱心"}
};
const EmojiCategory kEmojiCategories[] = {
    {"笑脸", kEmojiSmileys, 4},
    {"情绪", kEmojiMoods, 4},
    {"手势", kEmojiGestures, 4},
    {"动物", kEmojiAnimals, 4},
    {"食物", kEmojiFoods, 4},
    {"日常", kEmojiDaily, 4}
};

bool isEmojiContent(const QString& content, QString* fileName = nullptr) {
    static const QRegularExpression pattern(QStringLiteral("^\\[emoji:([A-Za-z0-9_.-]+)\\]$"));
    const QRegularExpressionMatch match = pattern.match(content.trimmed());
    if (!match.hasMatch()) {
        return false;
    }
    if (fileName) {
        *fileName = match.captured(1);
    }
    return true;
}

bool parseFileMessage(const QString& content, FileMessageInfo* fileInfo = nullptr) {
    static const QString prefix = QStringLiteral("[file]");
    const QString trimmed = content.trimmed();
    if (!trimmed.startsWith(prefix)) {
        return false;
    }

    const QJsonDocument document = QJsonDocument::fromJson(trimmed.mid(prefix.size()).toUtf8());
    if (!document.isObject()) {
        return false;
    }

    if (fileInfo) {
        const QJsonObject object = document.object();
        fileInfo->attachmentId = object.value("attachment_id").toVariant().toLongLong();
        fileInfo->name = object.value("name").toString();
        fileInfo->path = object.value("path").toString();
        fileInfo->kind = object.value("kind").toString(QStringLiteral("file"));
        fileInfo->mimeType = object.value("mime").toString();
        fileInfo->data = object.value("data").toString();
        fileInfo->url = object.value("url").toString();
        fileInfo->size = object.value("size").toVariant().toLongLong();
    }
    return true;
}

QString createFileMessageContent(const QJsonObject& attachment) {
    QJsonObject object;
    object.insert("attachment_id", attachment.value("attachment_id"));
    object.insert("name", attachment.value("name"));
    object.insert("path", attachment.value("name"));
    object.insert("kind", attachment.value("kind"));
    object.insert("mime", attachment.value("mime"));
    object.insert("size", attachment.value("size"));
    object.insert("url", attachment.value("url"));
    return QStringLiteral("[file]") + QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QString formatFileSize(qint64 size) {
    if (size < 1024) {
        return QStringLiteral("%1 B").arg(size);
    }
    if (size < 1024 * 1024) {
        return QStringLiteral("%1 KB").arg(QString::number(size / 1024.0, 'f', 1));
    }
    if (size < 1024ll * 1024ll * 1024ll) {
        return QStringLiteral("%1 MB").arg(QString::number(size / 1024.0 / 1024.0, 'f', 1));
    }
    return QStringLiteral("%1 GB").arg(QString::number(size / 1024.0 / 1024.0 / 1024.0, 'f', 1));
}

QString attachmentKindName(const QString& kind) {
    if (kind == QStringLiteral("image")) {
        return QStringLiteral("图片");
    }
    if (kind == QStringLiteral("video")) {
        return QStringLiteral("视频");
    }
    return QStringLiteral("文件");
}

QString formatMessageTime(const QString& createdAt) {
    const QString trimmed = createdAt.trimmed();
    const int idx = trimmed.lastIndexOf(QLatin1Char(' '));
    return idx >= 0 ? trimmed.mid(idx + 1) : trimmed;
}

QString dateTitle(const QString& dateKey) {
    const QDate date = QDate::fromString(dateKey, QStringLiteral("yyyy-MM-dd"));
    if (!date.isValid()) {
        return dateKey;
    }
    const QDate today = QDate::currentDate();
    if (date == today) {
        return QStringLiteral("今天");
    }
    if (date == today.addDays(-1)) {
        return QStringLiteral("昨天");
    }
    if (date.year() == today.year()) {
        return QStringLiteral("%1月%2日").arg(date.month()).arg(date.day());
    }
    return QStringLiteral("%1年%2月%3日").arg(date.year()).arg(date.month()).arg(date.day());
}

void loadImagePreview(QToolButton* button, const QString& localPath, const QSize& maxSize) {
    if (!button) {
        return;
    }
    QPixmap pixmap(localPath);
    if (pixmap.isNull()) {
        return;
    }
    const QPixmap preview = pixmap.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    button->setIcon(QIcon(preview));
    button->setIconSize(preview.size());
    button->setText(QString());
}

void loadVideoPreview(QToolButton* button, const QString& localPath, const QSize& maxSize) {
    if (!button) {
        return;
    }

    const QString ffmpegPath = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (!ffmpegPath.isEmpty()) {
        const QString previewPath = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("hchat_video_%1.jpg").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
        auto* process = new QProcess(button);
        QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            button, [button, process, previewPath, maxSize](int exitCode, QProcess::ExitStatus status) {
                if (status == QProcess::NormalExit && exitCode == 0) {
                    loadImagePreview(button, previewPath, maxSize);
                }
                QFile::remove(previewPath);
                process->deleteLater();
            });
        QObject::connect(process, &QProcess::errorOccurred, button, [process, previewPath](QProcess::ProcessError) {
            QFile::remove(previewPath);
            process->deleteLater();
        });
        process->start(ffmpegPath, {
            QStringLiteral("-y"),
            QStringLiteral("-ss"), QStringLiteral("0"),
            QStringLiteral("-i"), localPath,
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            QStringLiteral("-q:v"), QStringLiteral("2"),
            previewPath
        });
        return;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    auto* player = new QMediaPlayer(button);
    auto* audioOutput = new QAudioOutput(player);
    auto* sink = new QVideoSink(player);
    player->setAudioOutput(audioOutput);
    audioOutput->setMuted(true);
    player->setVideoSink(sink);
    QObject::connect(sink, &QVideoSink::videoFrameChanged, button, [button, player, sink, maxSize](const QVideoFrame& frame) mutable {
        if (!frame.isValid()) {
            return;
        }
        const QImage image = frame.toImage();
        if (!image.isNull()) {
            const QPixmap pixmap = QPixmap::fromImage(image).scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if (!pixmap.isNull()) {
                button->setText(QString());
                button->setIcon(QIcon(pixmap));
                button->setIconSize(pixmap.size());
            }
        }
        player->stop();
        sink->deleteLater();
        player->deleteLater();
    });
    player->setSource(QUrl::fromLocalFile(localPath));
    player->play();
    QTimer::singleShot(3000, player, [player, sink]() {
        if (player) {
            player->stop();
            sink->deleteLater();
            player->deleteLater();
        }
    });
#else
    auto* player = new QMediaPlayer(button);
    auto* probe = new QVideoProbe(player);
    QObject::connect(probe, &QVideoProbe::videoFrameProbed, button, [button, player, probe, maxSize](const QVideoFrame& frame) mutable {
        QVideoFrame copy(frame);
        if (!copy.map(QAbstractVideoBuffer::ReadOnly)) {
            return;
        }
        const QImage::Format format = QVideoFrame::imageFormatFromPixelFormat(copy.pixelFormat());
        if (format != QImage::Format_Invalid) {
            QImage image(copy.bits(), copy.width(), copy.height(), copy.bytesPerLine(), format);
            QPixmap pixmap = QPixmap::fromImage(image.copy()).scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if (!pixmap.isNull()) {
                button->setText(QString());
                button->setIcon(QIcon(pixmap));
                button->setIconSize(pixmap.size());
            }
        }
        copy.unmap();
        player->stop();
        probe->deleteLater();
        player->deleteLater();
    });
    if (!probe->setSource(player)) {
        player->deleteLater();
        return;
    }
    player->setMuted(true);
    player->setMedia(QUrl::fromLocalFile(localPath));
    player->play();
    QTimer::singleShot(3000, player, [player, probe]() {
        if (player) {
            player->stop();
            probe->deleteLater();
            player->deleteLater();
        }
    });
#endif
}

QString plainMessagePreview(QString content) {
    if (content == QStringLiteral("[recalled]")) {
        return QStringLiteral("已撤回一条消息");
    }
    static const QRegularExpression replyPattern(QStringLiteral("^\\[reply:[^\\]]*\\](.*)$"),
        QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch replyMatch = replyPattern.match(content);
    if (replyMatch.hasMatch()) {
        content = replyMatch.captured(1).trimmed();
    }
    QString emojiFileName;
    FileMessageInfo fileInfo;
    if (isEmojiContent(content, &emojiFileName)) {
        Q_UNUSED(emojiFileName)
        return QStringLiteral("[表情]");
    }
    if (parseFileMessage(content, &fileInfo)) {
        if (fileInfo.kind == QStringLiteral("image")) {
            return QStringLiteral("[图片]");
        }
        if (fileInfo.kind == QStringLiteral("video")) {
            return QStringLiteral("[视频]");
        }
        return QStringLiteral("[文件]");
    }
    return content.left(80);
}

bool splitReplyContent(const QString& content, QString* quote, QString* body) {
    static const QRegularExpression pattern(QStringLiteral("^\\[reply:([^\\]]*)\\](.*)$"),
        QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = pattern.match(content);
    if (!match.hasMatch()) {
        return false;
    }
    if (quote) {
        *quote = match.captured(1);
    }
    if (body) {
        *body = match.captured(2).trimmed();
    }
    return true;
}
} // namespace

ChatWidget::ChatWidget(QWidget* parent) : QWidget(parent) {
    buildUi();
    applyTheme();

    m_typingHideTimer = new QTimer(this);
    m_typingHideTimer->setSingleShot(true);
    m_typingHideTimer->setInterval(2600);
    connect(m_typingHideTimer, &QTimer::timeout, this, [this]() {
        m_peerTyping = false;
        updateHeader();
    });

    m_typingDotsTimer = new QTimer(this);
    m_typingDotsTimer->setInterval(420);
    connect(m_typingDotsTimer, &QTimer::timeout, this, [this]() {
        if (!m_peerTyping) {
            m_typingDotsTimer->stop();
            return;
        }
        m_typingDotsPhase = (m_typingDotsPhase + 1) % 3;
        updateHeader();
    });

    connect(&NetworkClient::instance(), &NetworkClient::realtimeEvent, this, [this](const QJsonObject& eventObject) {
        if (m_currentConversation.conversationId <= 0) {
            return;
        }

        const QString type = eventObject.value("type").toString();
        if (type == QStringLiteral("typing")) {
            if (eventObject.value("conversation_id").toInt() != m_currentConversation.conversationId) {
                return;
            }
            if (eventObject.value("user_id").toInt() == NetworkClient::instance().userId()) {
                return;
            }
            if (!m_peerTyping) {
                m_typingDotsPhase = 0;
            }
            m_peerTyping = true;
            updateHeader();
            m_typingHideTimer->start();
            return;
        }

        if (eventObject.value("conversation_id").toInt() != m_currentConversation.conversationId) {
            return;
        }

        if (type == QStringLiteral("message_recalled")) {
            loadInitialHistory();
            scrollToBottom();
            return;
        }

        if (type != QStringLiteral("message")) {
            return;
        }

        const MessageInfo message = messageFromJson(eventObject.value("message").toObject());
        if (message.senderId == NetworkClient::instance().userId()) {
            return;
        }
        if (message.messageId <= m_lastMessageId) {
            return;
        }
        m_peerTyping = false;
        if (m_typingHideTimer) {
            m_typingHideTimer->stop();
        }
        updateHeader();
        if (parseFileMessage(message.content, nullptr)) {
            loadInitialHistory();
            scrollToBottom();
            return;
        }
        addMessage(message);
        emit peerMessageArrived();
        if (m_searchEdit && !m_searchEdit->text().trimmed().isEmpty()) {
            applySearchFilter(m_searchEdit->text());
        }
    });
}

bool ChatWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_input && (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)) {
        if (QWidget* card = m_input->parentWidget()) {
            card->setProperty("focused", event->type() == QEvent::FocusIn);
            card->style()->unpolish(card);
            card->style()->polish(card);
            card->update();
        }
        return false;
    }
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const bool isEnter = keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter;
        if (isEnter && !(keyEvent->modifiers() & Qt::ShiftModifier) && !keyEvent->isAutoRepeat()) {
            sendMessage();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

QWidget* ChatWidget::buildEmptyPage() {
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("chatEmptyPage"));
    page->setAttribute(Qt::WA_StyledBackground, false);
    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(28, 28, 28, 28);
    outer->setSpacing(0);
    outer->addStretch(1);

    auto* panel = new QFrame(page);
    panel->setObjectName(QStringLiteral("chatEmptyPanel"));
    panel->setAttribute(Qt::WA_StyledBackground, true);
    panel->setMaximumWidth(640);
    panel->setMinimumHeight(390);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(30, 28, 30, 28);
    layout->setSpacing(10);

    auto* icon = new QLabel(panel);
    icon->setObjectName(QStringLiteral("chatEmptyIcon"));
    icon->setAlignment(Qt::AlignCenter);
    icon->setFixedSize(68, 68);
    layout->addWidget(icon, 0, Qt::AlignHCenter);

    auto* title = new QLabel(QStringLiteral("选择一个对话开始聊天"), panel);
    title->setObjectName(QStringLiteral("chatEmptyTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto* subtitle = new QLabel(QStringLiteral("从左侧挑一个会话，或者去联系人里找朋友开聊。每一条消息都会实时送达。"), panel);
    subtitle->setObjectName(QStringLiteral("chatEmptySubtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);
    subtitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(subtitle);

    struct EmptyFeature {
        Theme::Icon glyph;
        QString title;
        QString desc;
    };
    const EmptyFeature features[] = {
        {Theme::Icon::Chat, QStringLiteral("即时聊天"), QStringLiteral("消息实时送达")},
        {Theme::Icon::Image, QStringLiteral("图片视频"), QStringLiteral("文件随手就发")},
        {Theme::Icon::Emoji, QStringLiteral("表情互动"), QStringLiteral("聊天更有趣")}
    };
    auto* featureRow = new QHBoxLayout();
    featureRow->setContentsMargins(0, 8, 0, 0);
    featureRow->setSpacing(10);
    for (const EmptyFeature& feature : features) {
        auto* tile = new QFrame(panel);
        tile->setObjectName(QStringLiteral("chatEmptyFeature"));
        tile->setAttribute(Qt::WA_StyledBackground, true);
        tile->setMinimumHeight(104);
        auto* tileLayout = new QVBoxLayout(tile);
        tileLayout->setContentsMargins(12, 12, 12, 12);
        tileLayout->setSpacing(4);
        tileLayout->setAlignment(Qt::AlignCenter);
        auto* tileIcon = new QLabel(tile);
        tileIcon->setObjectName(QStringLiteral("chatEmptyFeatureIcon"));
        tileIcon->setProperty("glyph", static_cast<int>(feature.glyph));
        tileIcon->setAlignment(Qt::AlignCenter);
        tileIcon->setFixedSize(34, 34);
        tileLayout->addWidget(tileIcon, 0, Qt::AlignHCenter);
        auto* tileTitle = new QLabel(feature.title, tile);
        tileTitle->setObjectName(QStringLiteral("chatEmptyFeatureTitle"));
        tileTitle->setAlignment(Qt::AlignCenter);
        tileLayout->addWidget(tileTitle);
        auto* tileDesc = new QLabel(feature.desc, tile);
        tileDesc->setObjectName(QStringLiteral("chatEmptyFeatureDesc"));
        tileDesc->setAlignment(Qt::AlignCenter);
        tileDesc->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        tileLayout->addWidget(tileDesc);
        featureRow->addWidget(tile, 1);
    }
    layout->addLayout(featureRow);

    auto* actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 10, 0, 0);
    actionRow->setSpacing(10);
    actionRow->addStretch();
    auto* friendsButton = new QPushButton(QStringLiteral("去联系人"), panel);
    friendsButton->setObjectName(QStringLiteral("chatEmptyPrimary"));
    friendsButton->setCursor(Qt::PointingHandCursor);
    friendsButton->setFixedHeight(38);
    friendsButton->setIcon(Theme::icon(Theme::Icon::Contacts, QColor(QStringLiteral("#fffdf8")), 15));
    friendsButton->setIconSize(QSize(15, 15));
    connect(friendsButton, &QPushButton::clicked, this, [this]() { emit contactsRequested(); });
    actionRow->addWidget(friendsButton);
    auto* momentsButton = new QPushButton(QStringLiteral("看看朋友圈"), panel);
    momentsButton->setObjectName(QStringLiteral("chatEmptySecondary"));
    momentsButton->setCursor(Qt::PointingHandCursor);
    momentsButton->setFixedHeight(38);
    momentsButton->setIcon(Theme::icon(Theme::Icon::Moments, QColor(Theme::palette().text), 15));
    momentsButton->setIconSize(QSize(15, 15));
    connect(momentsButton, &QPushButton::clicked, this, [this]() { emit momentsRequested(); });
    actionRow->addWidget(momentsButton);
    actionRow->addStretch();
    layout->addLayout(actionRow);

    outer->addWidget(panel, 0, Qt::AlignHCenter);
    outer->addStretch(1);
    return page;
}

QWidget* ChatWidget::buildConversationPage() {
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("chatPage"));
    auto* pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(0);

    auto* header = new QFrame(page);
    header->setObjectName(QStringLiteral("chatHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 10, 16, 10);
    headerLayout->setSpacing(10);

    headerLayout->addWidget(new Theme::PaperDots(header));

    m_headerAvatarWrap = new QWidget(header);
    m_headerAvatarWrap->setFixedSize(40, 40);
    m_headerAvatarWrap->setStyleSheet(QStringLiteral("background:transparent;"));
    m_headerAvatarLabel = new QLabel(m_headerAvatarWrap);
    m_headerAvatarLabel->setAlignment(Qt::AlignCenter);
    m_headerAvatarLabel->setFixedSize(40, 40);
    m_headerAvatarLabel->move(0, 0);
    m_headerDot = new QLabel(m_headerAvatarWrap);
    m_headerDot->setFixedSize(10, 10);
    m_headerDot->move(30, 30);
    m_headerDot->raise();
    headerLayout->addWidget(m_headerAvatarWrap);

    auto* titleColumn = new QVBoxLayout();
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(2);
    m_titleLabel = new QLabel(QStringLiteral("消息会话"), header);
    m_titleLabel->setObjectName(QStringLiteral("chatTitle"));
    titleColumn->addWidget(m_titleLabel);
    m_statusLabel = new QLabel(header);
    m_statusLabel->setObjectName(QStringLiteral("chatStatus"));
    titleColumn->addWidget(m_statusLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    m_searchToggleButton = new QToolButton(header);
    m_searchToggleButton->setObjectName(QStringLiteral("ghostIconButton"));
    m_searchToggleButton->setFixedSize(34, 34);
    m_searchToggleButton->setCheckable(true);
    m_searchToggleButton->setCursor(Qt::PointingHandCursor);
    m_searchToggleButton->setToolTip(QStringLiteral("搜索聊天记录"));
    headerLayout->addWidget(m_searchToggleButton);

    m_clearButton = new QPushButton(QStringLiteral("清空记录"), header);
    m_clearButton->setObjectName(QStringLiteral("headerDangerButton"));
    m_clearButton->setFixedHeight(32);
    m_clearButton->setCursor(Qt::PointingHandCursor);
    headerLayout->addWidget(m_clearButton);
    pageLayout->addWidget(header);

    m_searchBar = new QFrame(page);
    m_searchBar->setObjectName(QStringLiteral("chatSearchBar"));
    auto* searchLayout = new QHBoxLayout(m_searchBar);
    searchLayout->setContentsMargins(20, 8, 20, 10);
    searchLayout->setSpacing(8);
    m_searchEdit = new QLineEdit(m_searchBar);
    m_searchEdit->setObjectName(QStringLiteral("chatSearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索当前会话的消息…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(QIcon(), QLineEdit::LeadingPosition);
    searchLayout->addWidget(m_searchEdit, 1);
    m_searchCountLabel = new QLabel(m_searchBar);
    m_searchCountLabel->setObjectName(QStringLiteral("chatSearchCount"));
    m_searchCountLabel->hide();
    searchLayout->addWidget(m_searchCountLabel);
    m_searchCloseButton = new QToolButton(m_searchBar);
    m_searchCloseButton->setObjectName(QStringLiteral("ghostIconButton"));
    m_searchCloseButton->setFixedSize(28, 28);
    m_searchCloseButton->setCursor(Qt::PointingHandCursor);
    searchLayout->addWidget(m_searchCloseButton);
    m_searchBar->hide();
    pageLayout->addWidget(m_searchBar);

    m_scrollArea = new QScrollArea(page);
    m_scrollArea->setObjectName(QStringLiteral("chatScroll"));
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->viewport()->setAutoFillBackground(false);

    m_messagesHost = new QWidget(this);
    m_messagesHost->setObjectName(QStringLiteral("messagesHost"));
    m_messagesLayout = new QVBoxLayout(m_messagesHost);
    m_messagesLayout->setContentsMargins(20, 14, 20, 16);
    m_messagesLayout->setSpacing(0);
    m_messagesLayout->addStretch();
    m_scrollArea->setWidget(m_messagesHost);
    pageLayout->addWidget(m_scrollArea, 1);

    m_replyBar = new QFrame(page);
    m_replyBar->setObjectName(QStringLiteral("replyBar"));
    auto* replyLayout = new QHBoxLayout(m_replyBar);
    replyLayout->setContentsMargins(20, 6, 20, 6);
    replyLayout->setSpacing(10);
    m_replyLabel = new QLabel(m_replyBar);
    m_replyLabel->setObjectName(QStringLiteral("replyLabel"));
    m_replyLabel->setWordWrap(true);
    replyLayout->addWidget(m_replyLabel, 1);
    m_replyCloseButton = new QPushButton(m_replyBar);
    m_replyCloseButton->setObjectName(QStringLiteral("replyCloseButton"));
    m_replyCloseButton->setFixedSize(26, 26);
    m_replyCloseButton->setCursor(Qt::PointingHandCursor);
    m_replyCloseButton->setFlat(true);
    replyLayout->addWidget(m_replyCloseButton);
    m_replyBar->hide();
    pageLayout->addWidget(m_replyBar);

    m_emojiPanel = new QFrame(page);
    m_emojiPanel->setObjectName(QStringLiteral("emojiPanel"));
    m_emojiPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* emojiPanelLayout = new QVBoxLayout(m_emojiPanel);
    emojiPanelLayout->setContentsMargins(16, 10, 16, 12);
    emojiPanelLayout->setSpacing(8);

    auto* emojiTabRow = new QHBoxLayout();
    emojiTabRow->setContentsMargins(0, 0, 0, 0);
    emojiTabRow->setSpacing(6);

    auto* emojiPages = new QStackedWidget(m_emojiPanel);
    emojiPages->setObjectName(QStringLiteral("emojiPages"));

    const int categoryCount = static_cast<int>(sizeof(kEmojiCategories) / sizeof(kEmojiCategories[0]));
    for (int c = 0; c < categoryCount; ++c) {
        const EmojiCategory& category = kEmojiCategories[c];
        auto* tabButton = new QPushButton(QString::fromUtf8(category.name), m_emojiPanel);
        tabButton->setObjectName(QStringLiteral("emojiTabButton"));
        tabButton->setCheckable(true);
        tabButton->setAutoExclusive(true);
        tabButton->setCursor(Qt::PointingHandCursor);
        tabButton->setChecked(c == 0);
        emojiTabRow->addWidget(tabButton);
        connect(tabButton, &QPushButton::clicked, this, [emojiPages, c]() { emojiPages->setCurrentIndex(c); });

        auto* pageWidget = new QWidget(emojiPages);
        auto* grid = new QGridLayout(pageWidget);
        grid->setContentsMargins(0, 2, 0, 0);
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(6);
        for (int i = 0; i < category.count; ++i) {
            const QString fileName = QString::fromLatin1(category.items[i].file);
            auto* button = new QToolButton(pageWidget);
            button->setObjectName(QStringLiteral("emojiItemButton"));
            button->setIcon(QIcon(QStringLiteral(":/assets/emoji/%1").arg(fileName)));
            button->setIconSize(QSize(52, 52));
            button->setFixedSize(62, 62);
            button->setCursor(Qt::PointingHandCursor);
            button->setToolTip(QString::fromUtf8(category.items[i].tip));
            grid->addWidget(button, i / 6, (i % 6) + 1);
            connect(button, &QToolButton::clicked, this, [this, fileName]() {
                hideEmojiPanel();
                sendEmoji(fileName);
            });
        }
        // 两侧留伸缩列，让每页的表情在面板里居中
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(7, 1);
        emojiPages->addWidget(pageWidget);
    }
    emojiTabRow->addStretch();
    auto* emojiHint = new QLabel(QStringLiteral("点击表情直接发送"), m_emojiPanel);
    emojiHint->setObjectName(QStringLiteral("emojiPanelHint"));
    emojiTabRow->addWidget(emojiHint);
    emojiPanelLayout->addLayout(emojiTabRow);
    emojiPanelLayout->addWidget(emojiPages);
    m_emojiPanel->hide();
    pageLayout->addWidget(m_emojiPanel);

    m_attachPanel = new QFrame(page);
    m_attachPanel->setObjectName(QStringLiteral("attachPanel"));
    auto* attachLayout = new QHBoxLayout(m_attachPanel);
    attachLayout->setContentsMargins(18, 10, 18, 12);
    attachLayout->setSpacing(10);
    auto addAttachAction = [this, attachLayout](const QString& text, Theme::Icon glyph, const std::function<void()>& handler) {
        auto* button = new QToolButton(m_attachPanel);
        button->setObjectName(QStringLiteral("attachItemButton"));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setText(text);
        button->setIconSize(QSize(26, 26));
        button->setProperty("glyph", static_cast<int>(glyph));
        button->setFixedSize(92, 74);
        button->setCursor(Qt::PointingHandCursor);
        attachLayout->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, handler]() {
            hideAttachPanel();
            handler();
        });
    };
    addAttachAction(QStringLiteral("图片"), Theme::Icon::Image, [this]() { sendImage(); });
    addAttachAction(QStringLiteral("视频"), Theme::Icon::Video, [this]() { sendVideo(); });
    addAttachAction(QStringLiteral("文件"), Theme::Icon::File, [this]() { sendFile(); });
    attachLayout->addStretch();
    m_attachPanel->hide();
    pageLayout->addWidget(m_attachPanel);

    auto* composerHost = new QWidget(page);
    composerHost->setObjectName(QStringLiteral("composerHost"));
    auto* composerHostLayout = new QHBoxLayout(composerHost);
    composerHostLayout->setContentsMargins(18, 8, 18, 14);
    composerHostLayout->setSpacing(0);

    auto* composerCard = new QFrame(composerHost);
    composerCard->setObjectName(QStringLiteral("composerCard"));
    auto* composerLayout = new QVBoxLayout(composerCard);
    composerLayout->setContentsMargins(12, 8, 12, 8);
    composerLayout->setSpacing(6);

    m_input = new QTextEdit(composerCard);
    m_input->setObjectName(QStringLiteral("messageInput"));
    m_input->setFrameShape(QFrame::NoFrame);
    m_input->setAcceptRichText(false);
    m_input->setPlaceholderText(QStringLiteral("输入消息…"));
    m_input->setFixedHeight(44);
    m_input->setTabChangesFocus(true);
    m_input->installEventFilter(this);

    // 顶部工具栏（表情、附件、提示），下方输入区，发送按钮在右下角
    auto* toolRow = new QHBoxLayout();
    toolRow->setContentsMargins(0, 0, 0, 0);
    toolRow->setSpacing(4);

    m_emojiButton = new QToolButton(composerCard);
    m_emojiButton->setObjectName(QStringLiteral("composerIconButton"));
    m_emojiButton->setFixedSize(34, 34);
    m_emojiButton->setCheckable(true);
    m_emojiButton->setCursor(Qt::PointingHandCursor);
    m_emojiButton->setToolTip(QStringLiteral("表情"));
    toolRow->addWidget(m_emojiButton);

    m_attachButton = new QToolButton(composerCard);
    m_attachButton->setObjectName(QStringLiteral("composerIconButton"));
    m_attachButton->setFixedSize(34, 34);
    m_attachButton->setCheckable(true);
    m_attachButton->setCursor(Qt::PointingHandCursor);
    m_attachButton->setToolTip(QStringLiteral("发送图片、视频或文件"));
    toolRow->addWidget(m_attachButton);
    toolRow->addStretch();
    composerLayout->addLayout(toolRow);

    composerLayout->addWidget(m_input);

    auto* sendRow = new QHBoxLayout();
    sendRow->setContentsMargins(0, 0, 0, 0);
    sendRow->setSpacing(10);
    sendRow->addStretch();

    auto* hint = new QLabel(QStringLiteral("Enter 发送 · Shift+Enter 换行"), composerCard);
    hint->setObjectName(QStringLiteral("composerHint"));
    sendRow->addWidget(hint, 0, Qt::AlignVCenter);

    m_sendButton = new QPushButton(QStringLiteral("发送"), composerCard);
    m_sendButton->setObjectName(QStringLiteral("sendButton"));
    m_sendButton->setFixedHeight(34);
    m_sendButton->setMinimumWidth(98);
    m_sendButton->setCursor(Qt::PointingHandCursor);
    sendRow->addWidget(m_sendButton);
    composerLayout->addLayout(sendRow);

    composerHostLayout->addWidget(composerCard);
    pageLayout->addWidget(composerHost);

    m_emptyLabel = new QLabel(QStringLiteral("暂无消息"), m_messagesHost);
    m_emptyLabel->setObjectName(QStringLiteral("messagesEmptyLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(QStringLiteral("background:transparent;"));
    m_emptyLabel->hide();
    m_messagesLayout->insertWidget(0, m_emptyLabel);

    connect(m_clearButton, &QPushButton::clicked, this, &ChatWidget::confirmClearHistory);
    connect(m_searchToggleButton, &QToolButton::clicked, this, [this](bool checked) { toggleSearchBar(checked); });
    connect(m_searchCloseButton, &QToolButton::clicked, this, [this]() {
        m_searchToggleButton->setChecked(false);
        toggleSearchBar(false);
    });
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ChatWidget::applySearchFilter);
    connect(m_replyCloseButton, &QPushButton::clicked, this, &ChatWidget::clearReply);
    connect(m_sendButton, &QPushButton::clicked, this, &ChatWidget::sendMessage);
    connect(m_input, &QTextEdit::textChanged, this, &ChatWidget::onInputChanged);
    connect(m_emojiButton, &QToolButton::clicked, this, &ChatWidget::showEmojiPanel);
    connect(m_attachButton, &QToolButton::clicked, this, &ChatWidget::showAttachmentMenu);
    return page;
}

void ChatWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    const Theme::Palette p = Theme::palette();
    const bool dark = AppSettings::appearanceDarkMode();
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing, true);
    const QRectF card = QRectF(rect()).adjusted(4, 4, -14, -14);
    if (card.width() < 40 || card.height() < 40) {
        return;
    }
    // 硬偏移阴影
    g.setPen(Qt::NoPen);
    g.setBrush(dark ? QColor(0, 0, 0, 140) : QColor(43, 33, 24, 46));
    g.drawRoundedRect(card.translated(5, 5), 14, 14);
    // 格纹纸内页
    QPainterPath clip;
    clip.addRoundedRect(card, 14, 14);
    g.save();
    g.setClipPath(clip);
    g.fillRect(card, QColor(p.gridBg));
    g.setPen(QPen(QColor(p.gridLine), 1));
    const int step = 22;
    for (qreal x = card.left() + step; x < card.right(); x += step) {
        g.drawLine(QPointF(x, card.top()), QPointF(x, card.bottom()));
    }
    for (qreal y = card.top() + step; y < card.bottom(); y += step) {
        g.drawLine(QPointF(card.left(), y), QPointF(card.right(), y));
    }
    g.restore();
    // 墨线外框
    g.setBrush(Qt::NoBrush);
    g.setPen(QPen(QColor(p.text), 2));
    g.drawRoundedRect(card, 14, 14);
}

void ChatWidget::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 16, 16);
    root->setSpacing(0);

    m_stack = new QStackedWidget(this);
    m_stack->setStyleSheet(QStringLiteral("QStackedWidget { background:transparent; border:none; }"));
    m_emptyPage = buildEmptyPage();
    m_conversationPage = buildConversationPage();
    m_stack->addWidget(m_emptyPage);
    m_stack->addWidget(m_conversationPage);
    m_stack->setCurrentWidget(m_emptyPage);
    root->addWidget(m_stack);
}

void ChatWidget::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#chatEmptyPage { background:transparent; }"
        "#chatEmptyPanel { background:%surface%; border:2px solid %ink%; border-radius:16px; }"
        "QLabel#chatEmptyIcon { background:%yellow%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:18px; }"
        "QLabel#chatEmptyTitle { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "QLabel#chatEmptySubtitle { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QFrame#chatEmptyFeature { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:12px; }"
        "QLabel#chatEmptyFeatureIcon { background:%surface%; border:1.5px solid %ink%; border-radius:10px; }"
        "QLabel#chatEmptyFeatureTitle { color:%ink%; font-size:13px; font-weight:800; background:transparent; }"
        "QLabel#chatEmptyFeatureDesc { color:%textSecondary%; font-size:11px; background:transparent; }"
        "QPushButton#chatEmptyPrimary { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 18px; font-size:13px; font-weight:800; }"
        "QPushButton#chatEmptyPrimary:hover { background:%accent2%; }"
        "QPushButton#chatEmptyPrimary:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#chatEmptySecondary { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 18px; font-size:13px; font-weight:800; }"
        "QPushButton#chatEmptySecondary:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#chatEmptySecondary:pressed { background:%yellow%; color:#2b2118; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#chatPage { background:transparent; }"
        "#chatHeader { background:%winBar%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:11px; border-top-right-radius:11px; }"
        "#chatTitle { color:%ink%; font-size:16px; font-weight:800; background:transparent; }"
        "#chatStatus { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QToolButton#ghostIconButton { background:%surface%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0; }"
        "QToolButton#ghostIconButton:hover { background:%yellow%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; }"
        "QToolButton#ghostIconButton:checked { background:%yellow%; border:2px solid %ink%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QToolButton#ghostIconButton:pressed { background:%yellow%; border:2px solid %ink%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#headerDangerButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 10px; font-size:12px; font-weight:700; }"
        "#headerDangerButton:hover { background:%yellow%; color:#2b2118; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; }"
        "#headerDangerButton:pressed { background:%yellow%; color:#2b2118; border:2px solid %ink%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#chatSearchBar { background:%winBar%; border-bottom:2px solid %ink%; }"
        "#chatSearchEdit { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:16px; min-height:30px; padding:0 10px 0 6px; font-size:13px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "#chatSearchEdit:focus { border:2px solid %accent%; }"
        "#chatSearchCount { color:%textSecondary%; font-size:12px; background:transparent; font-weight:600; }"
        "QScrollArea#chatScroll { background:transparent; border:none; }"
        "#chatScroll > QWidget > QWidget { background:transparent; }"
        "QScrollBar:vertical { width:10px; background:transparent; margin:2px; }"
        "QScrollBar::handle:vertical { background:%winBar%; border:2px solid %ink%; border-radius:5px; min-height:32px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }"
        "#messagesHost { background:transparent; }"
        "#messagesEmptyLabel { color:%ink%; background:%surface%; border:2px solid %ink%; border-radius:14px; padding:8px 16px; font-size:13px; font-weight:600; }"
        "#dateSeparator { color:#2b2118; background:%yellow%; border:2px solid #2b2118; border-radius:12px; padding:2px 10px; font-size:11px; font-weight:700; }"
        "#replyBar { background:%winBar%; border-top:2px solid %ink%; }"
        "#replyLabel { background:%surface%; border:2px solid %ink%; border-left:4px solid %accent%; border-radius:8px; padding:5px 10px; color:%ink%; font-size:12px; font-weight:600; }"
        "#replyCloseButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:8px; padding:0; }"
        "#replyCloseButton:hover { background:%yellow%; }"
        "#replyCloseButton:pressed { background:%yellow%; border:2px solid %ink%; }"
        "#emojiPanel, #attachPanel { background:%surface%; border-top:2px solid %ink%; border-bottom-left-radius:11px; border-bottom-right-radius:11px; }"
        "#emojiPanelHint { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QPushButton#emojiTabButton { background:transparent; color:%textSecondary%; border:2px solid transparent; border-radius:10px; padding:0 11px; min-height:26px; font-size:12px; font-weight:700; }"
        "QPushButton#emojiTabButton:hover { color:%ink%; border:2px solid %hairline%; }"
        "QPushButton#emojiTabButton:checked { color:#2b2118; background:%yellow%; border:2px solid #2b2118; }"
        "QPushButton#emojiTabButton:pressed { background:%yellow%; color:#2b2118; }"
        "QStackedWidget#emojiPages { background:transparent; border:none; }"
        "QToolButton#emojiItemButton { background:transparent; border:2px solid transparent; border-radius:11px; padding:2px; }"
        "QToolButton#emojiItemButton:hover { background:%yellow%; border:2px solid %ink%; }"
        "QToolButton#emojiItemButton:pressed { background:%surfaceHover%; border:2px solid %ink%; }"
        "QToolButton#attachItemButton { background:%surface%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:12px; padding:6px 8px; color:%ink%; font-size:12px; font-weight:700; }"
        "QToolButton#attachItemButton:hover { background:%yellow%; color:#2b2118; border-right:4px solid %ink%; border-bottom:4px solid %ink%; }"
        "QToolButton#attachItemButton:pressed { background:%yellow%; color:#2b2118; border-right:2px solid %ink%; border-bottom:2px solid %ink%; }"
        "#composerHost { background:transparent; }"
        "#composerCard { background:%surface%; border:2px solid %ink%; border-radius:12px; }"
        "#composerCard[focused=\"true\"] { border:2px solid %accent%; }"
        "#messageInput { background:transparent; border:none; color:%ink%; font-size:14px; padding:2px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "#composerHint { color:%textMuted%; font-size:11px; font-weight:600; background:%winBar%; border-radius:9px; padding:3px 9px; }"
        "QToolButton#composerIconButton { background:%surface%; border:2px solid %ink%; border-radius:10px; padding:0; }"
        "QToolButton#composerIconButton:hover { background:%yellow%; border:2px solid %ink%; }"
        "QToolButton#composerIconButton:checked { background:%yellow%; border:2px solid %ink%; }"
        "QToolButton#composerIconButton:pressed { background:%yellow%; border:2px solid %ink%; }"
        "#sendButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:800; }"
        "#sendButton:hover { background:%accent2%; }"
        "#sendButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#sendButton:disabled { background:%surfaceAlt%; color:%textMuted%; border:2px solid %hairline%; }"
    );
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%text%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%accentSoft%"), p.accentSoft);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    style.replace(QStringLiteral("%danger%"), p.danger);
    setStyleSheet(style);

    if (auto* emptyIcon = findChild<QLabel*>(QStringLiteral("chatEmptyIcon"))) {
        emptyIcon->setPixmap(Theme::iconPixmap(Theme::Icon::Chat, QColor(QStringLiteral("#2b2118")), 34));
    }
    for (QLabel* featureIcon : findChildren<QLabel*>(QStringLiteral("chatEmptyFeatureIcon"))) {
        const auto glyph = static_cast<Theme::Icon>(featureIcon->property("glyph").toInt());
        featureIcon->setPixmap(Theme::iconPixmap(glyph, QColor(QStringLiteral("#2b2118")), 19));
    }
    if (auto* primary = findChild<QPushButton*>(QStringLiteral("chatEmptyPrimary"))) {
        primary->setIcon(Theme::icon(Theme::Icon::Contacts, QColor(QStringLiteral("#fffdf8")), 15));
    }
    if (auto* secondary = findChild<QPushButton*>(QStringLiteral("chatEmptySecondary"))) {
        secondary->setIcon(Theme::icon(Theme::Icon::Moments, QColor(p.text), 15));
    }
    if (m_headerAvatarLabel) {
        updateHeaderAvatar();
    }
    if (m_searchToggleButton) {
        m_searchToggleButton->setIcon(Theme::icon(Theme::Icon::Search, QColor(p.text), 18));
    }
    if (m_searchCloseButton) {
        m_searchCloseButton->setIcon(Theme::icon(Theme::Icon::Close, QColor(p.text), 13));
    }
    if (m_searchEdit && !m_searchEdit->actions().isEmpty()) {
        m_searchEdit->actions().first()->setIcon(Theme::icon(Theme::Icon::Search, QColor(p.textMuted), 14));
    }
    if (m_searchEdit) {
        QPalette pal = m_searchEdit->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
        pal.setColor(QPalette::Text, QColor(p.text));
        m_searchEdit->setPalette(pal);
    }
    if (m_input) {
        QPalette pal = m_input->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
        pal.setColor(QPalette::Text, QColor(p.text));
        m_input->setPalette(pal);
    }
    if (m_clearButton) {
        m_clearButton->setIcon(Theme::icon(Theme::Icon::Trash, QColor(p.text), 14));
    }
    if (m_replyCloseButton) {
        m_replyCloseButton->setIcon(Theme::icon(Theme::Icon::Close, QColor(p.text), 11));
    }
    if (m_emojiButton) {
        m_emojiButton->setIcon(Theme::icon(Theme::Icon::Emoji, QColor(p.text), 20));
    }
    if (m_attachButton) {
        m_attachButton->setIcon(Theme::icon(Theme::Icon::Attach, QColor(p.text), 20));
    }
    if (m_sendButton) {
        m_sendButton->setIcon(Theme::icon(Theme::Icon::Send, QColor(QStringLiteral("#fffdf8")), 15));
    }
    if (m_attachPanel) {
        for (QToolButton* button : m_attachPanel->findChildren<QToolButton*>(QStringLiteral("attachItemButton"))) {
            const auto glyph = static_cast<Theme::Icon>(button->property("glyph").toInt());
            button->setIcon(Theme::icon(glyph, QColor(p.text), 26));
        }
    }
    updateHeader();
    updateSendButtonState();

    if (!m_messages.isEmpty()) {
        const QVector<MessageInfo> cached = m_messages;
        clearMessages();
        if (m_emptyLabel) {
            m_emptyLabel->hide();
        }
        m_suppressMessageAnim = true;
        for (const MessageInfo& message : cached) {
            addMessage(message);
        }
        m_suppressMessageAnim = false;
        applySearchFilter(m_searchEdit ? m_searchEdit->text() : QString());
        scrollToBottom();
    }
}

void ChatWidget::updateHeaderAvatar() {
    if (!m_headerAvatarLabel || !m_headerDot) {
        return;
    }
    const Theme::Palette p = Theme::palette();
    const QString name = Theme::displayName(m_currentConversation.peerNickname, m_currentConversation.peerUsername);
    const QString seed = m_currentConversation.peerUsername.isEmpty() ? name : m_currentConversation.peerUsername;
    m_headerAvatarLabel->setText(name.left(1).toUpper());
    m_headerAvatarLabel->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("chat") : seed, 40, 16));
    const bool online = m_currentConversation.peerStatus == 1;
    m_headerDot->setStyleSheet(QString("QLabel { background:%1; border:2px solid %2; border-radius:5px; }")
        .arg(online ? QStringLiteral("#35a474") : p.textMuted, p.surface));
}

void ChatWidget::updateHeader() {
    if (!m_statusLabel || !m_titleLabel) {
        return;
    }
    if (m_currentConversation.conversationId <= 0) {
        return;
    }
    const Theme::Palette p = Theme::palette();
    if (m_peerTyping) {
        const int dots = (m_typingDotsPhase % 3) + 1;
        m_statusLabel->setText(QStringLiteral("对方正在输入") + QString(dots, QLatin1Char('.')));
        m_statusLabel->setStyleSheet(QString("QLabel { color:%1; font-size:12px; font-weight:700; background:transparent; }").arg(p.accent));
        if (m_typingDotsTimer && !m_typingDotsTimer->isActive()) {
            m_typingDotsTimer->start();
        }
    } else {
        if (m_typingDotsTimer) {
            m_typingDotsTimer->stop();
        }
        m_typingDotsPhase = 0;
        const bool online = m_currentConversation.peerStatus == 1;
        m_statusLabel->setText(online ? QStringLiteral("在线") : QStringLiteral("离线"));
        m_statusLabel->setStyleSheet(QString("QLabel { color:%1; font-size:12px; font-weight:600; background:transparent; }")
            .arg(online ? p.success : p.textMuted));
    }
}

void ChatWidget::updateSendButtonState() {
    if (!m_sendButton || !m_input) {
        return;
    }
    const bool canSend = m_currentConversation.peerId > 0 && !m_input->toPlainText().trimmed().isEmpty();
    const int state = canSend ? 1 : 0;
    if (state == m_sendButtonState) {
        return;
    }
    m_sendButtonState = state;
    const Theme::Palette p = Theme::palette();
    m_sendButton->setIcon(Theme::icon(Theme::Icon::Send, QColor(canSend ? QStringLiteral("#fffdf8") : p.textMuted), 15));
    m_sendButton->setEnabled(canSend);
}

void ChatWidget::stopRealtime() {
    saveDraft();
    m_currentConversation = ConversationInfo();
    m_lastMessageId = 0;
    m_historyLoaded = false;
    m_peerTyping = false;
    m_lastTypingSentMs = 0;
    if (m_typingHideTimer) {
        m_typingHideTimer->stop();
    }
    if (m_typingDotsTimer) {
        m_typingDotsTimer->stop();
    }
    clearReply();
    clearMessages();
    if (m_searchToggleButton) {
        m_searchToggleButton->setChecked(false);
        toggleSearchBar(false);
    }
    if (m_stack) {
        m_stack->setCurrentWidget(m_emptyPage);
    }
    if (m_input) {
        const QSignalBlocker blocker(m_input);
        m_input->clear();
    }
    updateSendButtonState();
}

void ChatWidget::openConversation(const ConversationInfo& conversation) {
    if (m_currentConversation.conversationId > 0
        && m_currentConversation.conversationId != conversation.conversationId) {
        saveDraft();
    }

    m_currentConversation = conversation;
    m_peerTyping = false;
    m_lastTypingSentMs = 0;
    if (m_typingHideTimer) {
        m_typingHideTimer->stop();
    }
    m_lastMessageId = 0;
    m_historyLoaded = false;
    m_titleLabel->setText(Theme::displayName(conversation.peerNickname, conversation.peerUsername));
    m_clearButton->show();
    if (m_searchToggleButton) {
        m_searchToggleButton->setChecked(false);
        toggleSearchBar(false);
    }
    updateHeaderAvatar();
    updateHeader();
    m_stack->setCurrentWidget(m_conversationPage);
    restoreDraft();
    loadInitialHistory();
}

void ChatWidget::updateConversationMeta(const ConversationInfo& conversation) {
    if (m_currentConversation.conversationId <= 0
        || m_currentConversation.conversationId != conversation.conversationId) {
        return;
    }
    m_currentConversation.peerStatus = conversation.peerStatus;
    m_currentConversation.peerNickname = conversation.peerNickname;
    m_currentConversation.peerUsername = conversation.peerUsername;
    updateHeaderAvatar();
    updateHeader();
}

void ChatWidget::saveDraft() {
    if (m_currentConversation.conversationId <= 0 || !m_input) {
        return;
    }
    QSettings settings("hchat", "hchat");
    const QString key = QStringLiteral("draft/%1").arg(m_currentConversation.conversationId);
    const QString text = m_input->toPlainText();
    if (text.trimmed().isEmpty()) {
        settings.remove(key);
    } else {
        settings.setValue(key, text);
    }
}

void ChatWidget::scheduleDraftSave() {
    if (!m_draftSaveTimer) {
        m_draftSaveTimer = new QTimer(this);
        m_draftSaveTimer->setSingleShot(true);
        m_draftSaveTimer->setInterval(400);
        connect(m_draftSaveTimer, &QTimer::timeout, this, &ChatWidget::saveDraft);
    }
    m_draftSaveTimer->start();
}

void ChatWidget::restoreDraft() {
    if (!m_input) {
        return;
    }
    QString draft;
    if (m_currentConversation.conversationId > 0) {
        draft = QSettings("hchat", "hchat").value(QStringLiteral("draft/%1").arg(m_currentConversation.conversationId)).toString();
    }
    {
        const QSignalBlocker blocker(m_input);
        m_input->setPlainText(draft);
        QTextCursor cursor = m_input->textCursor();
        cursor.movePosition(QTextCursor::End);
        m_input->setTextCursor(cursor);
    }
    const int height = qBound(44, int(m_input->document()->size().height()) + 16, 110);
    m_input->setFixedHeight(height);
    updateSendButtonState();
}

void ChatWidget::onInputChanged() {
    if (m_input) {
        const int height = qBound(44, int(m_input->document()->size().height()) + 16, 110);
        if (m_input->height() != height) {
            m_input->setFixedHeight(height);
        }
    }
    updateSendButtonState();
    scheduleDraftSave();

    if (m_currentConversation.conversationId > 0 && m_input && !m_input->toPlainText().trimmed().isEmpty()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastTypingSentMs > 1400) {
            m_lastTypingSentMs = now;
            QJsonObject event;
            event.insert("type", "typing");
            event.insert("conversation_id", m_currentConversation.conversationId);
            NetworkClient::instance().sendRealtimeEvent(event);
        }
    }
}

void ChatWidget::toggleSearchBar(bool visible) {
    if (!m_searchBar || !m_searchEdit) {
        return;
    }
    m_searchBar->setVisible(visible);
    if (visible) {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    } else {
        const QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->clear();
        applySearchFilter(QString());
    }
}

void ChatWidget::applySearchFilter(const QString& keyword) {
    const QString kw = keyword.trimmed();
    int matches = 0;
    for (const QPointer<QWidget>& row : m_messageRows) {
        if (!row) {
            continue;
        }
        const bool match = kw.isEmpty()
            || row->property("searchText").toString().contains(kw, Qt::CaseInsensitive);
        row->setVisible(match);
        if (!kw.isEmpty() && match) {
            ++matches;
        }
    }

    if (!m_emptyLabel || !m_searchCountLabel) {
        return;
    }

    if (kw.isEmpty()) {
        m_searchCountLabel->clear();
        m_searchCountLabel->hide();
        if (m_messageRows.isEmpty()) {
            if (m_historyLoaded && m_currentConversation.conversationId > 0) {
                m_emptyLabel->setText(QStringLiteral("暂无消息"));
                m_emptyLabel->show();
            }
        } else {
            m_emptyLabel->hide();
        }
        return;
    }

    m_searchCountLabel->setText(matches > 0 ? QStringLiteral("%1 条匹配").arg(matches) : QStringLiteral("无匹配"));
    m_searchCountLabel->show();
    if (matches == 0) {
        m_emptyLabel->setText(QStringLiteral("没有找到匹配的消息"));
        m_emptyLabel->show();
    } else {
        m_emptyLabel->hide();
    }
}

QWidget* ChatWidget::buildDateSeparator(const QString& dateKey) {
    auto* wrap = new QWidget(this);
    wrap->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* layout = new QHBoxLayout(wrap);
    layout->setContentsMargins(0, 10, 0, 10);
    layout->setSpacing(0);
    layout->addStretch();
    auto* chip = new QLabel(dateTitle(dateKey), wrap);
    chip->setObjectName(QStringLiteral("dateSeparator"));
    layout->addWidget(chip);
    layout->addStretch();
    return wrap;
}

QWidget* ChatWidget::buildBubble(const MessageInfo& message) {
    const Theme::Palette p = Theme::palette();
    const bool mine = message.senderId == NetworkClient::instance().userId();

    auto* row = new MessageRow(this);
    row->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 4, 0, 4);
    rowLayout->setSpacing(8);

    const QString myUsername = NetworkClient::instance().username();
    const QString senderName = mine
        ? Theme::displayName(NetworkClient::instance().nickname(), myUsername)
        : (message.senderName.isEmpty() ? QStringLiteral("对方") : message.senderName);
    const QString avatarSeed = mine
        ? (myUsername.isEmpty() ? senderName : myUsername)
        : (m_currentConversation.peerUsername.isEmpty() ? senderName : m_currentConversation.peerUsername);

    QString searchable = plainMessagePreview(message.content);
    if (searchable.startsWith(QLatin1Char('['))) {
        searchable = message.content;
    }
    row->setProperty("searchText", senderName + QLatin1Char(' ') + searchable);

    if (message.content == QStringLiteral("[recalled]")) {
        rowLayout->addStretch();
        auto* recalled = new QLabel(QStringLiteral("消息已撤回"), row);
        recalled->setStyleSheet(QString("QLabel { background:%1; color:%2; border:2px solid %3; border-radius:11px; padding:3px 12px; font-size:11px; font-weight:600; }")
            .arg(p.winBar, p.textSecondary, p.text));
        rowLayout->addWidget(recalled);
        rowLayout->addStretch();
        return row;
    }

    auto* avatar = new QLabel(senderName.left(1).toUpper(), row);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(32, 32);
    avatar->setStyleSheet(Theme::avatarStyle(avatarSeed, 32, 13));

    auto* container = new QWidget(row);
    container->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* containerLayout = new QVBoxLayout(container);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(4);

    if (!mine) {
        auto* name = new QLabel(senderName, container);
        name->setStyleSheet(QString("QLabel { color:%1; font-size:11px; font-weight:700; background:transparent; }").arg(p.textSecondary));
        containerLayout->addWidget(name, 0, Qt::AlignLeft);
    }

    QString displayContent = message.content;
    QString replyQuote;
    const bool hasReply = splitReplyContent(message.content, &replyQuote, &displayContent);
    QString emojiFileName;
    FileMessageInfo fileInfo;
    QWidget* bubble = nullptr;

    auto makeQuoteLabel = [&p, mine](QWidget* parent, const QString& text) {
        auto* quote = new QLabel(QStringLiteral("回复：%1").arg(text), parent);
        quote->setWordWrap(true);
        quote->setTextFormat(Qt::PlainText);
        quote->setMaximumWidth(420);
        quote->setStyleSheet(QString(
            "QLabel { background:%1; color:%2; border-left:3px solid %3; border-radius:6px; padding:4px 8px; font-size:11px; font-weight:600; }"
        ).arg(mine ? QStringLiteral("rgba(43,33,24,0.08)") : p.appBg,
              p.textSecondary,
              p.accent));
        return quote;
    };

    if (parseFileMessage(displayContent, &fileInfo)) {
        if (hasReply && !replyQuote.isEmpty()) {
            containerLayout->addWidget(makeQuoteLabel(container, replyQuote), 0, mine ? Qt::AlignRight : Qt::AlignLeft);
        }
        const QString titleText = fileInfo.name.isEmpty() ? QStringLiteral("未知文件") : fileInfo.name;
        if (fileInfo.kind == QStringLiteral("image")) {
            auto* imageButton = new QToolButton(container);
            imageButton->setObjectName(QStringLiteral("mediaBubbleButton"));
            imageButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            imageButton->setText(QStringLiteral("图片加载中…"));
            imageButton->setIconSize(QSize(188, 138));
            imageButton->setFixedSize(212, 174);
            imageButton->setCursor(Qt::PointingHandCursor);
            imageButton->setStyleSheet(QString(
                "QToolButton { background:%1; border:2px solid %2; border-radius:10px; padding:6px; color:%3; font-size:12px; font-weight:600; }"
                "QToolButton:hover { border:2px solid %4; }"
            ).arg(p.surface, p.text, p.textSecondary, p.accent));
            const MessageInfo imageMessage = message;
            QPointer<QToolButton> safeImageButton(imageButton);
            downloadAttachmentToTemp(imageMessage, [safeImageButton](const QString& localPath) {
                if (!safeImageButton) {
                    return;
                }
                loadImagePreview(safeImageButton, localPath, QSize(190, 140));
                if (safeImageButton->icon().isNull()) {
                    safeImageButton->setText(QStringLiteral("无法预览图片"));
                }
            });
            QObject::connect(imageButton, &QToolButton::clicked, this, [this, imageMessage]() {
                downloadAttachmentToTemp(imageMessage, [this](const QString& localPath) {
                    if (localPath.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(localPath))) {
                        showSendFailureDialog(QStringLiteral("打开图片失败"));
                    }
                });
            });
            bubble = imageButton;
        } else if (fileInfo.kind == QStringLiteral("video")) {
            auto* videoButton = new QToolButton(container);
            videoButton->setObjectName(QStringLiteral("mediaBubbleButton"));
            videoButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            videoButton->setText(QStringLiteral("视频"));
            videoButton->setIcon(Theme::icon(Theme::Icon::Video, QColor(p.textSecondary), 40));
            videoButton->setIconSize(QSize(40, 40));
            videoButton->setFixedSize(212, 168);
            videoButton->setCursor(Qt::PointingHandCursor);
            videoButton->setStyleSheet(QString(
                "QToolButton { background:%1; border:2px solid %2; border-radius:10px; padding:6px; color:%3; font-size:12px; font-weight:600; }"
                "QToolButton:hover { border:2px solid %4; }"
            ).arg(p.surface, p.text, p.textSecondary, p.accent));
            const MessageInfo videoMessage = message;
            QPointer<QToolButton> safeVideoButton(videoButton);
            downloadAttachmentToTemp(videoMessage, [safeVideoButton](const QString& localPath) {
                if (!safeVideoButton) {
                    return;
                }
                loadVideoPreview(safeVideoButton, localPath, QSize(190, 132));
            });
            QObject::connect(videoButton, &QToolButton::clicked, this, [this, videoMessage]() {
                downloadAttachmentToTemp(videoMessage, [this](const QString& localPath) {
                    if (localPath.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(localPath))) {
                        showSendFailureDialog(QStringLiteral("打开视频失败"));
                    }
                });
            });
            bubble = videoButton;
        } else {
            auto* card = new QFrame(container);
            card->setObjectName(QStringLiteral("fileCard"));
            card->setFixedWidth(260);
            card->setStyleSheet(QString(
                "QFrame#fileCard { background:%1; border:2px solid %2; border-radius:12px; }"
                "QFrame#fileCard QLabel { background:transparent; border:none; }"
                "QLabel#fileTitle { color:%3; font-size:13px; font-weight:700; }"
                "QLabel#fileMeta { color:%4; font-size:11px; }"
                "QPushButton { background:%5; color:%6; border:2px solid %2; border-radius:8px; min-height:22px; padding:0 10px; font-size:11px; font-weight:700; }"
                "QPushButton:hover { background:%7; color:#2b2118; }"
            ).arg(mine ? p.accentSofter : p.surface, p.text, p.text, p.textSecondary, p.surface, p.text, p.yellow));

            auto* cardLayout = new QVBoxLayout(card);
            cardLayout->setContentsMargins(12, 10, 12, 10);
            cardLayout->setSpacing(8);

            auto* topRow = new QHBoxLayout();
            topRow->setSpacing(10);
            auto* icon = new QLabel(card);
            icon->setFixedSize(40, 40);
            icon->setAlignment(Qt::AlignCenter);
            icon->setPixmap(Theme::iconPixmap(Theme::Icon::File, QColor(p.accent), 28));
            topRow->addWidget(icon);

            auto* textBox = new QVBoxLayout();
            textBox->setSpacing(2);
            auto* title = new QLabel(titleText, card);
            title->setObjectName(QStringLiteral("fileTitle"));
            title->setWordWrap(true);
            textBox->addWidget(title);
            const QString kindText = attachmentKindName(fileInfo.kind);
            auto* meta = new QLabel(QStringLiteral("%1 · %2").arg(kindText, formatFileSize(fileInfo.size)), card);
            meta->setObjectName(QStringLiteral("fileMeta"));
            textBox->addWidget(meta);
            topRow->addLayout(textBox, 1);
            cardLayout->addLayout(topRow);

            auto* actionsRow = new QHBoxLayout();
            actionsRow->setSpacing(6);
            auto* openButton = new QPushButton(QStringLiteral("打开"), card);
            QObject::connect(openButton, &QPushButton::clicked, this, [this, message, kindText]() {
                downloadAttachmentToTemp(message, [this, kindText](const QString& localPath) {
                    if (localPath.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(localPath))) {
                        showSendFailureDialog(QStringLiteral("打开%1失败").arg(kindText));
                    }
                });
            });
            actionsRow->addWidget(openButton);
            auto* saveAsButton = new QPushButton(QStringLiteral("另存"), card);
            QObject::connect(saveAsButton, &QPushButton::clicked, this, [this, message, titleText]() {
                saveAttachmentAs(message, titleText);
            });
            actionsRow->addWidget(saveAsButton);
            auto* forwardButton = new QPushButton(QStringLiteral("转发"), card);
            QObject::connect(forwardButton, &QPushButton::clicked, this, [this, message]() {
                forwardMessage(message);
            });
            actionsRow->addWidget(forwardButton);
            actionsRow->addStretch();
            cardLayout->addLayout(actionsRow);
            bubble = card;
        }
    } else if (isEmojiContent(displayContent, &emojiFileName)) {
        if (hasReply && !replyQuote.isEmpty()) {
            containerLayout->addWidget(makeQuoteLabel(container, replyQuote), 0, mine ? Qt::AlignRight : Qt::AlignLeft);
        }
        auto* emojiLabel = new QLabel(container);
        emojiLabel->setAlignment(Qt::AlignCenter);
        emojiLabel->setFixedSize(92, 92);
        const QPixmap pixmap(QStringLiteral(":/assets/emoji/%1").arg(emojiFileName));
        if (!pixmap.isNull()) {
            emojiLabel->setPixmap(pixmap.scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            emojiLabel->setText(QStringLiteral("[表情]"));
        }
        emojiLabel->setStyleSheet(QString("QLabel { background:%1; border:2px solid %2; border-radius:12px; padding:7px; color:%3; font-size:13px; font-weight:600; }")
            .arg(p.surface, p.text, p.textSecondary));
        bubble = emojiLabel;
    } else {
        auto* frame = new QFrame(container);
        frame->setObjectName(QStringLiteral("bubbleFrame"));
        frame->setStyleSheet(QString(
            "QFrame#bubbleFrame { background:%1; border:2px solid %2; border-radius:13px; %3 }"
        ).arg(mine ? p.bubbleMine : p.bubbleOther,
              p.text,
              mine ? QStringLiteral("border-top-right-radius:5px;") : QStringLiteral("border-top-left-radius:5px;")));
        auto* bubbleLayout = new QVBoxLayout(frame);
        bubbleLayout->setContentsMargins(12, 8, 12, 8);
        bubbleLayout->setSpacing(6);

        if (hasReply && !replyQuote.isEmpty()) {
            bubbleLayout->addWidget(makeQuoteLabel(frame, replyQuote));
        }
        auto* textBubble = new QLabel(displayContent, frame);
        textBubble->setWordWrap(true);
        textBubble->setTextFormat(Qt::PlainText);
        textBubble->setTextInteractionFlags(Qt::TextSelectableByMouse);
        textBubble->setMaximumWidth(440);
        textBubble->setStyleSheet(QString("QLabel { background:transparent; color:%1; font-size:14px; font-weight:500; padding:1px; }")
            .arg(mine ? p.bubbleMineText : p.bubbleOtherText));
        bubbleLayout->addWidget(textBubble);
        bubble = frame;
    }

    containerLayout->addWidget(bubble, 0, mine ? Qt::AlignRight : Qt::AlignLeft);

    auto* time = new QLabel(formatMessageTime(message.createdAt), container);
    time->setStyleSheet(QString("QLabel { color:%1; font-size:11px; font-weight:600; background:transparent; }").arg(p.textSecondary));
    containerLayout->addWidget(time, 0, mine ? Qt::AlignRight : Qt::AlignLeft);

    bubble->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(bubble, &QWidget::customContextMenuRequested, this, [this, bubble, message](const QPoint&) {
        showMessageActions(bubble, message);
    });

    auto* moreButton = new QToolButton(row);
    moreButton->setIcon(Theme::icon(Theme::Icon::More, QColor(p.textSecondary), 15));
    moreButton->setFixedSize(26, 26);
    moreButton->setCursor(Qt::PointingHandCursor);
    moreButton->setToolTip(QStringLiteral("更多操作"));
    moreButton->setStyleSheet(QString("QToolButton { background:transparent; border:2px solid transparent; border-radius:8px; } QToolButton:hover { background:%1; border:2px solid %2; }").arg(p.yellow, p.text));
    connect(moreButton, &QToolButton::clicked, this, [this, bubble, message]() {
        showMessageActions(bubble, message);
    });
    row->setActionButton(moreButton);

    if (mine) {
        rowLayout->addStretch();
        rowLayout->addWidget(moreButton, 0, Qt::AlignVCenter);
        rowLayout->addWidget(container);
        rowLayout->addWidget(avatar, 0, Qt::AlignTop);
    } else {
        rowLayout->addWidget(avatar, 0, Qt::AlignTop);
        rowLayout->addWidget(container);
        rowLayout->addWidget(moreButton, 0, Qt::AlignVCenter);
        rowLayout->addStretch();
    }
    return row;
}

void ChatWidget::addMessage(const MessageInfo& message) {
    if (!m_messagesLayout) {
        return;
    }
    if (m_emptyLabel && m_emptyLabel->isVisible()) {
        m_emptyLabel->hide();
    }

    m_lastMessageId = qMax(m_lastMessageId, message.messageId);

    const QString dateKey = message.createdAt.length() >= 10 ? message.createdAt.left(10) : QString();
    if (!dateKey.isEmpty() && dateKey != m_lastMessageDate) {
        m_messagesLayout->insertWidget(m_messagesLayout->count() - 1, buildDateSeparator(dateKey));
        m_lastMessageDate = dateKey;
    }

    QWidget* row = buildBubble(message);
    m_messagesLayout->insertWidget(m_messagesLayout->count() - 1, row);
    m_messageRows.append(row);
    m_messages.append(message);
    if (!m_suppressMessageAnim && m_historyLoaded) {
        Theme::fadeInWidget(row, 170, 0.0);
    }
    scrollToBottom();
}

void ChatWidget::scrollToBottom() {
    QTimer::singleShot(0, this, [this]() {
        if (!m_scrollArea) {
            return;
        }
        QScrollBar* bar = m_scrollArea->verticalScrollBar();
        bar->setValue(bar->maximum());
    });
    QTimer::singleShot(60, this, [this]() {
        if (!m_scrollArea) {
            return;
        }
        QScrollBar* bar = m_scrollArea->verticalScrollBar();
        bar->setValue(bar->maximum());
    });
}

void ChatWidget::clearMessages() {
    while (m_messagesLayout && m_messagesLayout->count() > 2) {
        QLayoutItem* item = m_messagesLayout->takeAt(1);
        if (!item) {
            break;
        }
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    m_messageRows.clear();
    m_messages.clear();
    m_lastMessageDate.clear();
    m_lastMessageId = 0;
}

void ChatWidget::loadInitialHistory() {
    if (m_currentConversation.conversationId <= 0) {
        return;
    }

    const int requestId = ++m_historyRequestId;
    const int conversationId = m_currentConversation.conversationId;
    clearMessages();
    if (m_emptyLabel) {
        m_emptyLabel->setText(QStringLiteral("正在加载…"));
        m_emptyLabel->show();
    }

    NetworkClient::instance().get(
        QString("/api/messages/history/%1?after_id=0&limit=200").arg(conversationId),
        [this, requestId, conversationId](bool ok, const QJsonObject& response) {
            if (requestId != m_historyRequestId || conversationId != m_currentConversation.conversationId) {
                return;
            }

            if (!ok || response.value("code").toInt(-1) != 0) {
                m_historyLoaded = true;
                if (m_emptyLabel) {
                    m_emptyLabel->setText(QStringLiteral("加载失败，请检查网络连接后重试。"));
                    m_emptyLabel->show();
                }
                return;
            }

            const QJsonArray array = response.value("data").toArray();
            if (array.isEmpty()) {
                m_historyLoaded = true;
                if (m_emptyLabel) {
                    m_emptyLabel->setText(QStringLiteral("还没有消息，发一条打个招呼吧"));
                    m_emptyLabel->show();
                }
                return;
            }

            if (m_emptyLabel) {
                m_emptyLabel->hide();
            }
            for (const QJsonValue& value : array) {
                addMessage(messageFromJson(value.toObject()));
            }
            m_historyLoaded = true;
            applySearchFilter(m_searchEdit ? m_searchEdit->text() : QString());
            scrollToBottom();
        });
}

void ChatWidget::showDeletedFriendDialog() {
    const Theme::Palette p = Theme::palette();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("提示"));
    dialog.setModal(true);
    enableStandardDialogButtons(dialog);
    dialog.setFixedSize(360, 150);

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    auto* titleLabel = new QLabel(QStringLiteral("对方好友已删除"), &dialog);
    titleLabel->setStyleSheet(QString("QLabel { color:%1; font-size:16px; font-weight:600; background:transparent; }").arg(p.text));
    root->addWidget(titleLabel);

    auto* bodyLabel = new QLabel(QStringLiteral("你们已不是好友关系，无法继续发送消息。"), &dialog);
    bodyLabel->setWordWrap(true);
    bodyLabel->setStyleSheet(QString("QLabel { color:%1; font-size:13px; background:transparent; }").arg(p.textSecondary));
    root->addWidget(bodyLabel);

    auto* okButton = new QPushButton(QStringLiteral("知道了"), &dialog);
    okButton->setStyleSheet(QString("QPushButton { background:%1; color:#ffffff; border:none; border-radius:8px; min-height:34px; min-width:88px; font-size:13px; font-weight:600; }").arg(p.accent));
    QObject::connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    root->addWidget(okButton, 0, Qt::AlignRight);
    dialog.exec();
}

void ChatWidget::confirmClearHistory() {
    hideEmojiPanel();
    hideAttachPanel();
    hideMessageActions();

    const Theme::Palette p = Theme::palette();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("清空聊天记录"));
    dialog.setModal(true);
    enableStandardDialogButtons(dialog);
    dialog.setFixedSize(370, 160);

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(12);

    auto* titleLabel = new QLabel(QStringLiteral("清空聊天记录"), &dialog);
    titleLabel->setStyleSheet(QString("QLabel { color:%1; font-size:16px; font-weight:600; background:transparent; }").arg(p.text));
    root->addWidget(titleLabel);

    auto* bodyLabel = new QLabel(QStringLiteral("确定要清空这个会话的全部消息吗？此操作只影响你自己的视图。"), &dialog);
    bodyLabel->setWordWrap(true);
    bodyLabel->setStyleSheet(QString("QLabel { color:%1; font-size:13px; background:transparent; }").arg(p.textSecondary));
    root->addWidget(bodyLabel);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* noButton = new QPushButton(QStringLiteral("取消"), &dialog);
    noButton->setStyleSheet(QString("QPushButton { background:%1; color:%2; border:1px solid %3; border-radius:8px; min-height:34px; min-width:80px; font-size:13px; font-weight:600; }").arg(p.surfaceAlt, p.text, p.border));
    btnRow->addWidget(noButton);
    auto* yesButton = new QPushButton(QStringLiteral("清空"), &dialog);
    yesButton->setStyleSheet(QString("QPushButton { background:%1; color:#ffffff; border:none; border-radius:8px; min-height:34px; min-width:80px; font-size:13px; font-weight:600; }").arg(p.danger));
    btnRow->addWidget(yesButton);
    root->addLayout(btnRow);

    bool confirmed = false;
    QObject::connect(yesButton, &QPushButton::clicked, &dialog, [&]() { confirmed = true; dialog.accept(); });
    QObject::connect(noButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !confirmed) {
        return;
    }

    const int convId = m_currentConversation.conversationId;
    if (convId <= 0) {
        return;
    }

    NetworkClient::instance().post(
        QString("/api/messages/clear/%1").arg(convId),
        QJsonObject(),
        [this](bool ok, const QJsonObject& response) {
            if (!ok || response.value("code").toInt(-1) != 0) {
                return;
            }
            clearMessages();
            if (m_emptyLabel) {
                m_emptyLabel->setText(QStringLiteral("已清空消息记录"));
                m_emptyLabel->show();
            }
            m_lastMessageId = 0;
            emit messageSent();
        });
}

void ChatWidget::sendTextMessage(const QString& text) {
    hideEmojiPanel();
    hideAttachPanel();
    hideMessageActions();
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    doSendMessage(trimmed, false);
}

void ChatWidget::sendMessage() {
    hideEmojiPanel();
    hideAttachPanel();
    hideMessageActions();

    if (!m_input) {
        return;
    }
    const QString typedContent = m_input->toPlainText().trimmed();
    if (typedContent.isEmpty()) {
        return;
    }
    doSendMessage(typedContent, true);
}

void ChatWidget::doSendMessage(const QString& typedContent, bool fromInput) {
    if (m_currentConversation.peerId <= 0) {
        if (fromInput) {
            showSendFailureDialog(QStringLiteral("当前会话缺少接收方信息，请重新选择会话后再发送。"));
        }
        return;
    }
    const QString content = outgoingContent(typedContent);

    m_sendButton->setEnabled(false);

    QJsonObject payload;
    payload.insert("receiver_id", m_currentConversation.peerId);
    payload.insert("content", content);

    NetworkClient::instance().post("/api/messages/send", payload, [this, content, fromInput](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            updateSendButtonState();
            const int code = response.value("code").toInt(-1);
            if (!fromInput) {
                return;
            }
            if (code == 403) {
                showDeletedFriendDialog();
            } else {
                showSendFailureDialog(response.value("msg").toString());
            }
            return;
        }

        const QJsonObject data = response.value("data").toObject();
        MessageInfo localMessage;
        localMessage.messageId = data.value("message_id").toInt();
        localMessage.senderId = NetworkClient::instance().userId();
        localMessage.senderName = Theme::displayName(NetworkClient::instance().nickname(), NetworkClient::instance().username());
        localMessage.content = content;
        localMessage.createdAt = data.value("created_at").toString();
        if (localMessage.messageId > m_lastMessageId) {
            addMessage(localMessage);
        }
        if (fromInput) {
            const QSignalBlocker blocker(m_input);
            m_input->clear();
            m_input->setFixedHeight(44);
        }
        clearReply();
        updateSendButtonState();
        if (fromInput) {
            saveDraft();
        }
        emit messageSent();
    });
}

void ChatWidget::showEmojiPanel() {
    if (!m_emojiPanel) {
        return;
    }
    const bool willShow = !m_emojiPanel->isVisible();
    hideAttachPanel();
    m_emojiPanel->setVisible(willShow);
    if (m_emojiButton) {
        m_emojiButton->setChecked(willShow);
    }
}

void ChatWidget::showAttachmentMenu() {
    if (!m_attachPanel) {
        return;
    }
    const bool willShow = !m_attachPanel->isVisible();
    hideEmojiPanel();
    m_attachPanel->setVisible(willShow);
    if (m_attachButton) {
        m_attachButton->setChecked(willShow);
    }
}

void ChatWidget::showSendFailureDialog(const QString& message) {
    QMessageBox box(
        QMessageBox::Warning,
        QStringLiteral("提示"),
        message.isEmpty() ? QStringLiteral("操作失败，请重试。") : message,
        QMessageBox::Ok,
        this);
    box.button(QMessageBox::Ok)->setText(QStringLiteral("确定"));
    box.exec();
}

void ChatWidget::uploadAndSendAttachment(const QString& path, const QString& title) {
    hideEmojiPanel();
    hideAttachPanel();
    hideMessageActions();

    if (m_currentConversation.peerId <= 0) {
        showSendFailureDialog(QStringLiteral("请先选择一个会话"));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showSendFailureDialog(QStringLiteral("读取文件失败"));
        return;
    }

    const QByteArray rawBytes = file.readAll();
    file.close();
    if (rawBytes.isEmpty()) {
        showSendFailureDialog(QStringLiteral("不能发送空文件"));
        return;
    }

    QMimeDatabase database;
    const QMimeType mimeType = database.mimeTypeForFile(path);
    const QFileInfo fileInfo(path);

    QJsonObject uploadPayload;
    uploadPayload.insert("name", fileInfo.fileName());
    uploadPayload.insert("mime", mimeType.name());
    uploadPayload.insert("data", QString::fromLatin1(rawBytes.toBase64()));

    if (m_sendButton) {
        m_sendButton->setEnabled(false);
    }

    NetworkClient::instance().post("/api/attachments/upload", uploadPayload, [this, title](bool uploadOk, const QJsonObject& uploadResponse) {
        if (!uploadOk || uploadResponse.value("code").toInt(-1) != 0) {
            updateSendButtonState();
            showSendFailureDialog(uploadResponse.value("msg").toString(QStringLiteral("%1上传失败").arg(title)));
            return;
        }

        const QJsonObject attachment = uploadResponse.value("data").toObject();
        const QString content = outgoingContent(createFileMessageContent(attachment));

        QJsonObject payload;
        payload.insert("receiver_id", m_currentConversation.peerId);
        payload.insert("content", content);

        NetworkClient::instance().post("/api/messages/send", payload, [this, content, title](bool ok, const QJsonObject& response) {
            if (!ok || response.value("code").toInt(-1) != 0) {
                updateSendButtonState();
                const int code = response.value("code").toInt(-1);
                if (code == 403) {
                    showDeletedFriendDialog();
                } else {
                    showSendFailureDialog(response.value("msg").toString(QStringLiteral("%1发送失败").arg(title)));
                }
                return;
            }

            const QJsonObject data = response.value("data").toObject();
            MessageInfo localMessage;
            localMessage.messageId = data.value("message_id").toInt();
            localMessage.senderId = NetworkClient::instance().userId();
            localMessage.senderName = Theme::displayName(NetworkClient::instance().nickname(), NetworkClient::instance().username());
            localMessage.content = content;
            localMessage.createdAt = data.value("created_at").toString();
            if (localMessage.messageId > m_lastMessageId) {
                addMessage(localMessage);
            }
            clearReply();
            updateSendButtonState();
            emit messageSent();
        });
    });
}

void ChatWidget::downloadAttachmentToTemp(const MessageInfo& message, const std::function<void(const QString&)>& onReady) {
    FileMessageInfo fileInfo;
    if (!parseFileMessage(message.content, &fileInfo)) {
        showSendFailureDialog(QStringLiteral("附件信息无效"));
        if (onReady) {
            onReady(QString());
        }
        return;
    }
    if (fileInfo.url.isEmpty()) {
        showSendFailureDialog(QStringLiteral("附件地址为空"));
        if (onReady) {
            onReady(QString());
        }
        return;
    }

    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/received_attachments");
    QDir().mkpath(baseDir);

    NetworkClient::instance().download(fileInfo.url, [this, fileInfo, baseDir, onReady](bool ok, const QByteArray& data, const QString& errorMessage) {
        if (!ok || data.isEmpty()) {
            showSendFailureDialog(errorMessage.isEmpty() ? QStringLiteral("下载附件失败") : errorMessage);
            if (onReady) {
                onReady(QString());
            }
            return;
        }

        const QString safeName = fileInfo.name.isEmpty() ? QStringLiteral("attachment") : fileInfo.name;
        const QString localPath = QDir(baseDir).filePath(QStringLiteral("%1_%2").arg(QUuid::createUuid().toString(QUuid::WithoutBraces), safeName));
        QFile outFile(localPath);
        if (!outFile.open(QIODevice::WriteOnly) || outFile.write(data) != data.size()) {
            showSendFailureDialog(QStringLiteral("保存临时文件失败"));
            if (onReady) {
                onReady(QString());
            }
            return;
        }
        outFile.close();
        if (onReady) {
            onReady(localPath);
        }
    });
}

void ChatWidget::saveAttachmentAs(const MessageInfo& message, const QString& suggestedName) {
    downloadAttachmentToTemp(message, [this, suggestedName](const QString& localPath) {
        if (localPath.isEmpty()) {
            return;
        }
        const QString target = QFileDialog::getSaveFileName(this, QStringLiteral("另存为"), suggestedName);
        if (target.isEmpty()) {
            return;
        }
        if (QFile::exists(target)) {
            QFile::remove(target);
        }
        if (!QFile::copy(localPath, target)) {
            showSendFailureDialog(QStringLiteral("保存附件失败"));
        } else {
            Theme::showToast(this, QStringLiteral("已保存文件"));
        }
    });
}

void ChatWidget::sendFile() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择文件"));
    if (path.isEmpty()) {
        return;
    }
    uploadAndSendAttachment(path, QStringLiteral("文件"));
}

void ChatWidget::sendImage() {
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择图片"),
        QString(),
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
    if (path.isEmpty()) {
        return;
    }
    uploadAndSendAttachment(path, QStringLiteral("图片"));
}

void ChatWidget::sendVideo() {
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择视频"),
        QString(),
        QStringLiteral("Videos (*.mp4 *.avi *.mov *.mkv *.wmv *.webm)"));
    if (path.isEmpty()) {
        return;
    }
    uploadAndSendAttachment(path, QStringLiteral("视频"));
}

void ChatWidget::hideEmojiPanel() {
    if (m_emojiPanel) {
        m_emojiPanel->hide();
    }
    if (m_emojiButton) {
        m_emojiButton->setChecked(false);
    }
}

void ChatWidget::hideAttachPanel() {
    if (m_attachPanel) {
        m_attachPanel->hide();
    }
    if (m_attachButton) {
        m_attachButton->setChecked(false);
    }
}

void ChatWidget::hideMessageActions() {
}

void ChatWidget::showMessageActions(QWidget* anchor, const MessageInfo& message) {
    if (!anchor) {
        return;
    }
    QMenu menu(this);

    QString emojiFileName;
    FileMessageInfo fileInfo;
    const bool isFile = parseFileMessage(message.content, &fileInfo);
    const bool isEmoji = isEmojiContent(message.content, &emojiFileName);
    const bool isRecalled = message.content == QStringLiteral("[recalled]");
    const bool isMine = message.senderId == NetworkClient::instance().userId();

    QAction* copyAction = nullptr;
    if (!isFile && !isEmoji && !isRecalled) {
        copyAction = menu.addAction(QStringLiteral("复制文本"));
    }
    QAction* replyAction = nullptr;
    QAction* forwardAction = nullptr;
    if (!isRecalled) {
        replyAction = menu.addAction(QStringLiteral("回复"));
        forwardAction = menu.addAction(QStringLiteral("转发"));
    }
    QAction* recallAction = nullptr;
    if (isMine && !isRecalled) {
        recallAction = menu.addAction(QStringLiteral("撤回"));
    }

    QAction* chosen = menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height() + 4)));
    if (!chosen) {
        return;
    }
    if (chosen == copyAction) {
        QString displayContent = message.content;
        QString quote;
        splitReplyContent(message.content, &quote, &displayContent);
        QApplication::clipboard()->setText(displayContent);
        Theme::showToast(this, QStringLiteral("已复制文本"));
    } else if (chosen == replyAction) {
        replyToMessage(message);
    } else if (chosen == forwardAction) {
        forwardMessage(message);
    } else if (chosen == recallAction) {
        recallMessage(message);
    }
}

QString ChatWidget::outgoingContent(const QString& content) const {
    if (m_replyMessage.messageId <= 0) {
        return content;
    }
    return QStringLiteral("[reply:%1]%2").arg(plainMessagePreview(m_replyMessage.content), content);
}

void ChatWidget::clearReply() {
    m_replyMessage = MessageInfo();
    if (m_replyBar) {
        m_replyBar->hide();
    }
}

void ChatWidget::replyToMessage(const MessageInfo& message) {
    if (message.content == QStringLiteral("[recalled]")) {
        return;
    }
    m_replyMessage = message;
    if (m_replyLabel) {
        m_replyLabel->setText(QStringLiteral("回复 %1：%2")
            .arg(message.senderName.isEmpty() ? QStringLiteral("对方") : message.senderName,
                 plainMessagePreview(message.content)));
    }
    if (m_replyBar) {
        m_replyBar->show();
    }
    if (m_input) {
        m_input->setFocus();
    }
}

void ChatWidget::forwardMessage(const MessageInfo& message) {
    if (message.content == QStringLiteral("[recalled]")) {
        return;
    }

    NetworkClient::instance().get("/api/friends", [this, message](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }

        const Theme::Palette p = Theme::palette();
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("转发消息"));
        dialog.setModal(true);
        dialog.resize(380, 460);
        dialog.setStyleSheet(QString(
            "QDialog { background:%1; }"
            "QLabel#dlgTitle { color:%2; font-size:16px; font-weight:600; background:transparent; }"
            "QListWidget { background:transparent; border:none; outline:none; }"
            "QListWidget::item { background:%3; border:1px solid %4; border-radius:9px; margin:3px 0; padding:10px; color:%2; font-size:13px; font-weight:500; }"
            "QListWidget::item:hover { background:%5; }"
            "QListWidget::item:selected { background:%6; border-bottom:1px solid %7; color:%2; }"
            "QPushButton { border-radius:9px; min-height:34px; padding:0 18px; font-size:13px; font-weight:600; }"
        ).arg(p.surface, p.text, p.surfaceAlt, p.border, p.surfaceHover, p.accentSoft, p.accentBorder, p.accent));

        auto* root = new QVBoxLayout(&dialog);
        root->setContentsMargins(20, 18, 20, 18);
        root->setSpacing(12);
        auto* title = new QLabel(QStringLiteral("选择转发对象"), &dialog);
        title->setObjectName(QStringLiteral("dlgTitle"));
        root->addWidget(title);

        auto* list = new QListWidget(&dialog);
        root->addWidget(list, 1);
        const QJsonArray friends = response.value("data").toArray();
        for (const QJsonValue& value : friends) {
            const QJsonObject object = value.toObject();
            const QString name = Theme::displayName(object.value("nickname").toString(), object.value("username").toString());
            const bool online = object.value("status").toInt() == 1;
            auto* item = new QListWidgetItem(QStringLiteral("%1  %2").arg(name, online ? QStringLiteral("· 在线") : QStringLiteral("· 离线")), list);
            item->setData(Qt::UserRole, object.value("user_id").toInt(object.value("id").toInt()));
            item->setSizeHint(QSize(0, 46));
        }

        auto* buttonRow = new QHBoxLayout();
        buttonRow->addStretch();
        auto* cancelButton = new QPushButton(QStringLiteral("取消"), &dialog);
        cancelButton->setStyleSheet(QString("QPushButton { background:%1; color:%2; border:1px solid %3; }").arg(p.surfaceAlt, p.text, p.border));
        buttonRow->addWidget(cancelButton);
        auto* sendButton = new QPushButton(QStringLiteral("发送"), &dialog);
        sendButton->setStyleSheet(QString("QPushButton { background:%1; color:#ffffff; border:none; }").arg(p.accent));
        buttonRow->addWidget(sendButton);
        root->addLayout(buttonRow);

        connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(sendButton, &QPushButton::clicked, &dialog, [&dialog, list]() {
            if (list->currentItem()) {
                dialog.accept();
            }
        });
        connect(list, &QListWidget::itemDoubleClicked, &dialog, [&dialog](QListWidgetItem*) { dialog.accept(); });

        if (dialog.exec() != QDialog::Accepted || !list->currentItem()) {
            return;
        }

        QJsonObject payload;
        payload.insert("receiver_id", list->currentItem()->data(Qt::UserRole).toInt());
        payload.insert("content", message.content);
        NetworkClient::instance().post("/api/messages/send", payload, [this](bool ok, const QJsonObject&) {
            if (ok) {
                emit messageSent();
                Theme::showToast(this, QStringLiteral("已转发消息"));
            }
        });
    });
}

void ChatWidget::recallMessage(const MessageInfo& message) {
    if (message.senderId != NetworkClient::instance().userId() || message.content == QStringLiteral("[recalled]")) {
        return;
    }

    NetworkClient::instance().post(QString("/api/messages/recall/%1").arg(message.messageId), QJsonObject(),
        [this](bool ok, const QJsonObject& response) {
            if (!ok) {
                QMessageBox box(QMessageBox::Information, QStringLiteral("撤回失败"),
                    response.value("msg").toString(QStringLiteral("消息只能在 3 分钟内撤回。")),
                    QMessageBox::Ok, this);
                box.button(QMessageBox::Ok)->setText(QStringLiteral("确定"));
                box.exec();
                return;
            }
            loadInitialHistory();
            scrollToBottom();
            emit messageSent();
            Theme::showToast(this, QStringLiteral("已撤回消息"));
        });
}

void ChatWidget::sendEmoji(const QString& fileName) {
    hideEmojiPanel();
    hideAttachPanel();
    hideMessageActions();

    if (m_currentConversation.peerId <= 0) {
        showSendFailureDialog(QStringLiteral("当前会话缺少接收方信息，请重新选择会话后再发送表情。"));
        return;
    }

    const QString content = outgoingContent(QStringLiteral("[emoji:%1]").arg(fileName));
    QJsonObject payload;
    payload.insert("receiver_id", m_currentConversation.peerId);
    payload.insert("content", content);

    NetworkClient::instance().post("/api/messages/send", payload, [this, content](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            const int code = response.value("code").toInt(-1);
            if (code == 403) {
                showDeletedFriendDialog();
            } else {
                showSendFailureDialog(response.value("msg").toString());
            }
            return;
        }

        const QJsonObject data = response.value("data").toObject();
        MessageInfo localMessage;
        localMessage.messageId = data.value("message_id").toInt();
        localMessage.senderId = NetworkClient::instance().userId();
        localMessage.senderName = Theme::displayName(NetworkClient::instance().nickname(), NetworkClient::instance().username());
        localMessage.content = content;
        localMessage.createdAt = data.value("created_at").toString();
        if (localMessage.messageId > m_lastMessageId) {
            addMessage(localMessage);
        }
        clearReply();
        updateSendButtonState();
        emit messageSent();
    });
}
