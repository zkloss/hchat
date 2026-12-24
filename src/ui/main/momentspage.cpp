#include "momentspage.h"

#include "../../core/networkclient.h"
#include "../common/dialoghelpers.h"
#include "../common/theme.h"

#include <QBuffer>
#include <QDateTime>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int kMaxContentLength = 500;
constexpr int kMaxImages = 9;

QFrame* makeFrame(const QString& objectName, QWidget* parent = nullptr) {
    auto* frame = new QFrame(parent);
    frame->setObjectName(objectName);
    frame->setAttribute(Qt::WA_StyledBackground, true);
    return frame;
}

QLabel* makeAvatar(const QString& displayName, const QString& seed, int size, QWidget* parent) {
    auto* avatar = new QLabel(parent);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(size, size);
    avatar->setText(displayName.isEmpty() ? QStringLiteral("我") : displayName.left(1).toUpper());
    avatar->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("me") : seed, size, qMax(11, size / 3)));
    return avatar;
}

QPixmap coverSquare(const QPixmap& source, int size, int radius = 10) {
    if (source.isNull()) {
        return QPixmap();
    }
    const int px = size * 2;
    QPixmap scaled = source.scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(2.0);
    QPixmap result(px, px);
    result.setDevicePixelRatio(2.0);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, size, size), radius, radius);
    painter.setClipPath(clip);
    const qreal w = scaled.width() / 2.0;
    const qreal h = scaled.height() / 2.0;
    painter.drawPixmap(QPointF((size - w) / 2.0, (size - h) / 2.0), scaled);
    painter.end();
    return result;
}

} // namespace

MomentsPage::MomentsPage(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, false);
    m_myUserId = NetworkClient::instance().userId();
    m_username = NetworkClient::instance().username();
    m_nickname = Theme::displayName(NetworkClient::instance().nickname(), m_username);
    buildUi();
    applyTheme();
}

void MomentsPage::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("momentsHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(4, 8, 4, 10);
    headerLayout->setSpacing(10);

    m_backButton = new QToolButton(header);
    m_backButton->setObjectName(QStringLiteral("momentsBackButton"));
    m_backButton->setFixedSize(36, 36);
    m_backButton->setCursor(Qt::PointingHandCursor);
    m_backButton->setToolTip(QStringLiteral("返回发现"));
    headerLayout->addWidget(m_backButton, 0, Qt::AlignVCenter);
    headerLayout->addWidget(new Theme::PaperDots(header), 0, Qt::AlignVCenter);

    auto* titleColumn = new QVBoxLayout();
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(1);
    m_titleLabel = new QLabel(QStringLiteral("朋友圈"), header);
    m_titleLabel->setObjectName(QStringLiteral("momentsTitle"));
    titleColumn->addWidget(m_titleLabel);
    m_subtitleLabel = new QLabel(QStringLiteral("记录此刻，看看好友在忙什么"), header);
    m_subtitleLabel->setObjectName(QStringLiteral("momentsSubtitle"));
    titleColumn->addWidget(m_subtitleLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    m_refreshButton = new QToolButton(header);
    m_refreshButton->setObjectName(QStringLiteral("momentsRefreshButton"));
    m_refreshButton->setFixedSize(36, 36);
    m_refreshButton->setCursor(Qt::PointingHandCursor);
    m_refreshButton->setToolTip(QStringLiteral("刷新动态"));
    headerLayout->addWidget(m_refreshButton, 0, Qt::AlignVCenter);
    root->addWidget(header);

    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("momentsScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);

    auto* host = new QWidget(m_scroll);
    host->setObjectName(QStringLiteral("momentsHost"));
    auto* hostLayout = new QHBoxLayout(host);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->setSpacing(0);

    auto* content = new QWidget(host);
    content->setObjectName(QStringLiteral("momentsContent"));
    content->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* contentLayout = new QHBoxLayout(content);
    contentLayout->setContentsMargins(4, 0, 10, 24);
    contentLayout->setSpacing(18);

    auto* mainColumn = new QWidget(content);
    mainColumn->setObjectName(QStringLiteral("momentsMainColumn"));
    mainColumn->setMinimumWidth(420);
    mainColumn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* mainLayout = new QVBoxLayout(mainColumn);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(12);
    mainLayout->addWidget(buildCover());
    mainLayout->addWidget(buildComposer());
    m_feedLayout = new QVBoxLayout();
    m_feedLayout->setContentsMargins(0, 0, 0, 0);
    m_feedLayout->setSpacing(12);
    mainLayout->addLayout(m_feedLayout, 1);

    contentLayout->addWidget(mainColumn, 1);
    hostLayout->addWidget(content);
    m_scroll->setWidget(host);
    root->addWidget(m_scroll, 1);

    connect(m_backButton, &QToolButton::clicked, this, &MomentsPage::backRequested);
    connect(m_refreshButton, &QToolButton::clicked, this, [this]() {
        refresh();
        Theme::showToast(this, QStringLiteral("已刷新"));
    });
}

QWidget* MomentsPage::buildCover() {
    auto* cover = makeFrame(QStringLiteral("momentsCover"));
    m_cover = cover;
    cover->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* layout = new QVBoxLayout(cover);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* banner = makeFrame(QStringLiteral("momentsCoverBanner"), cover);
    banner->setFixedHeight(84);
    auto* bannerLayout = new QHBoxLayout(banner);
    bannerLayout->setContentsMargins(20, 0, 18, 0);
    bannerLayout->setSpacing(12);
    auto* bannerTitle = new QLabel(QStringLiteral("生活碎片"), banner);
    bannerTitle->setObjectName(QStringLiteral("coverBannerTitle"));
    bannerLayout->addWidget(bannerTitle);
    auto* bannerTag = new QLabel(QStringLiteral("记录 · 分享 · 被看见"), banner);
    bannerTag->setObjectName(QStringLiteral("coverBannerTag"));
    bannerLayout->addWidget(bannerTag, 0, Qt::AlignVCenter);
    bannerLayout->addStretch();
    auto* glyph = new QLabel(banner);
    glyph->setObjectName(QStringLiteral("coverGlyph"));
    glyph->setAlignment(Qt::AlignCenter);
    glyph->setFixedSize(48, 48);
    bannerLayout->addWidget(glyph, 0, Qt::AlignVCenter);
    layout->addWidget(banner);

    auto* info = makeFrame(QStringLiteral("momentsCoverInfo"), cover);
    auto* infoLayout = new QHBoxLayout(info);
    infoLayout->setContentsMargins(20, 14, 20, 16);
    infoLayout->setSpacing(14);

    m_coverAvatar = makeAvatar(m_nickname, m_username, 62, info);
    infoLayout->addWidget(m_coverAvatar);

    auto* nameColumn = new QVBoxLayout();
    nameColumn->setContentsMargins(0, 0, 0, 0);
    nameColumn->setSpacing(4);
    auto* nameRow = new QHBoxLayout();
    nameRow->setSpacing(8);
    m_coverName = new QLabel(info);
    m_coverName->setObjectName(QStringLiteral("coverName"));
    nameRow->addWidget(m_coverName);
    auto* homeTag = new QLabel(QStringLiteral("我的主页"), info);
    homeTag->setObjectName(QStringLiteral("coverHomeTag"));
    nameRow->addWidget(homeTag, 0, Qt::AlignVCenter);
    nameRow->addStretch();
    nameColumn->addLayout(nameRow);
    m_coverSignature = new QLabel(info);
    m_coverSignature->setObjectName(QStringLiteral("coverSignature"));
    m_coverSignature->setWordWrap(true);
    nameColumn->addWidget(m_coverSignature);
    infoLayout->addLayout(nameColumn, 1);

    m_coverStats = new QLabel(info);
    m_coverStats->setObjectName(QStringLiteral("coverStats"));
    infoLayout->addWidget(m_coverStats, 0, Qt::AlignVCenter);
    layout->addWidget(info);
    return cover;
}

QWidget* MomentsPage::buildComposer() {
    auto* card = makeFrame(QStringLiteral("momentComposer"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto* inputRow = new QHBoxLayout();
    inputRow->setContentsMargins(0, 0, 0, 0);
    inputRow->setSpacing(12);
    inputRow->addWidget(makeAvatar(m_nickname, m_username, 42, card), 0, Qt::AlignTop);
    m_composerEdit = new QPlainTextEdit(card);
    m_composerEdit->setObjectName(QStringLiteral("composerEdit"));
    m_composerEdit->setPlaceholderText(QStringLiteral("分享这一刻的想法…"));
    m_composerEdit->setFixedHeight(74);
    inputRow->addWidget(m_composerEdit, 1);
    layout->addLayout(inputRow);

    m_previewRow = new QWidget(card);
    m_previewRow->setObjectName(QStringLiteral("composerPreviewRow"));
    m_previewLayout = new QHBoxLayout(m_previewRow);
    m_previewLayout->setContentsMargins(54, 0, 0, 0);
    m_previewLayout->setSpacing(8);
    layout->addWidget(m_previewRow);

    auto* footer = new QHBoxLayout();
    footer->setContentsMargins(54, 0, 0, 0);
    footer->setSpacing(10);
    auto* hint = new QLabel(QStringLiteral("最多 9 张图 · 支持 JPG / PNG / GIF"), card);
    hint->setObjectName(QStringLiteral("composerHint"));
    footer->addWidget(hint);
    footer->addStretch();
    m_composerCountLabel = new QLabel(QStringLiteral("0 / 500"), card);
    m_composerCountLabel->setObjectName(QStringLiteral("composerCount"));
    footer->addWidget(m_composerCountLabel);
    m_publishButton = new QPushButton(QStringLiteral("发布"), card);
    m_publishButton->setObjectName(QStringLiteral("momentsPublishButton"));
    m_publishButton->setCursor(Qt::PointingHandCursor);
    m_publishButton->setFixedHeight(36);
    m_publishButton->setIconSize(QSize(15, 15));
    footer->addWidget(m_publishButton);
    layout->addLayout(footer);

    connect(m_composerEdit, &QPlainTextEdit::textChanged, this, &MomentsPage::updateComposerCount);
    connect(m_publishButton, &QPushButton::clicked, this, &MomentsPage::publishMoment);
    rebuildComposerPreviews();
    return card;
}

void MomentsPage::refresh() {
    if (m_loading) {
        return;
    }
    m_loading = true;
    refreshProfile();
    NetworkClient::instance().get(QStringLiteral("/api/moments"), [this](bool ok, const QJsonObject& response) {
        m_loading = false;
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }
        const int scrollValue = m_scroll ? m_scroll->verticalScrollBar()->value() : 0;
        m_moments = parseMoments(response.value("data").toArray());
        rebuildFeed();
        updateSummary();
        if (m_scroll) {
            QTimer::singleShot(0, this, [this, scrollValue]() {
                if (m_scroll) {
                    m_scroll->verticalScrollBar()->setValue(scrollValue);
                }
            });
        }
    });
}

void MomentsPage::refreshProfile() {
    if (!NetworkClient::instance().isLoggedIn()) {
        updateSummary();
        return;
    }
    NetworkClient::instance().get(QStringLiteral("/api/profile"), [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            updateSummary();
            return;
        }
        const QJsonObject data = response.value("data").toObject();
        const QString username = data.value("username").toString();
        const QString nickname = data.value("nickname").toString();
        if (!username.isEmpty()) {
            m_username = username;
        }
        m_nickname = Theme::displayName(nickname, m_username);
        m_signature = data.value("signature").toString();
        m_myUserId = NetworkClient::instance().userId();
        updateSummary();
    });
}

void MomentsPage::updateSummary() {
    const QString seed = m_username.isEmpty() ? m_nickname : m_username;
    const QString initial = m_nickname.isEmpty() ? QStringLiteral("我") : m_nickname.left(1).toUpper();
    if (m_coverAvatar) {
        m_coverAvatar->setText(initial);
        m_coverAvatar->setStyleSheet(Theme::avatarStyle(seed, 62, 22));
    }
    if (m_coverName) {
        m_coverName->setText(m_nickname.isEmpty() ? QStringLiteral("当前用户") : m_nickname);
    }
    const QString signature = m_signature.trimmed().isEmpty() ? QStringLiteral("还没有签名，去「我」里写一句吧。") : m_signature;
    if (m_coverSignature) {
        m_coverSignature->setText(signature);
    }

    int myMoments = 0;
    int myLikes = 0;
    int myComments = 0;
    for (const Moment& moment : m_moments) {
        if (moment.isMine) {
            ++myMoments;
            myLikes += moment.likes.size();
            myComments += moment.comments.size();
        }
    }
    if (m_coverStats) {
        m_coverStats->setText(QStringLiteral("%1 条动态 · %2 个赞").arg(myMoments).arg(myLikes));
    }
}

void MomentsPage::applyTheme() {
    const Theme::Palette p = Theme::palette();
    QString style = QStringLiteral(
        "QScrollArea#momentsScroll { background:transparent; border:none; }"
        "QScrollArea#momentsScroll > QWidget > QWidget { background:transparent; }"
        "QLabel#momentsTitle { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "QLabel#momentsSubtitle { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QToolButton#momentsBackButton, QToolButton#momentsRefreshButton { background:%surface%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0; }"
        "QToolButton#momentsBackButton:hover, QToolButton#momentsRefreshButton:hover { background:%yellow%; }"
        "QToolButton#momentsBackButton:pressed, QToolButton#momentsRefreshButton:pressed { background:%yellow%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#momentsCover { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#momentsCoverBanner { background:%yellow%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:12px; border-top-right-radius:12px; }"
        "QLabel#coverBannerTitle { color:#2b2118; font-size:26px; font-weight:800; background:transparent; }"
        "QLabel#coverBannerTag { color:#2b2118; background:#fffdf8; border:1.5px solid #2b2118; border-radius:9px; padding:2px 9px; font-size:11px; font-weight:700; }"
        "QLabel#coverGlyph { background:transparent; }"
        "#momentsCoverInfo { background:transparent; border:none; }"
        "QLabel#coverName { color:%ink%; font-size:19px; font-weight:800; background:transparent; }"
        "QLabel#coverHomeTag { color:%textSecondary%; background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:9px; padding:1px 8px; font-size:11px; font-weight:700; }"
        "QLabel#coverSignature { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QLabel#coverStats { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; border-radius:10px; padding:5px 11px; font-size:12px; font-weight:700; }"
        "#momentComposer { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QPlainTextEdit#composerEdit { background:transparent; border:none; color:%ink%; font-size:14px; padding:4px 0; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QLabel#composerHint { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QLabel#composerCount { color:%textMuted%; font-size:11px; font-weight:700; background:transparent; }"
        "QLabel#composerCount[over=\"true\"] { color:%danger%; }"
        "QPushButton#momentsPublishButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 18px; font-size:13px; font-weight:800; }"
        "QPushButton#momentsPublishButton:hover { background:%accent2%; }"
        "QPushButton#momentsPublishButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#momentsPublishButton:disabled { background:%surfaceAlt%; color:%textMuted%; border:2px solid %hairline%; }"
        "QToolButton#composerAddImage { background:%surfaceAlt%; color:%textSecondary%; border:2px dashed %hairline%; border-radius:10px; font-size:22px; font-weight:700; }"
        "QToolButton#composerAddImage:hover { background:%yellow%; color:#2b2118; border:2px dashed #2b2118; }"
        "QToolButton#composerThumb { background:%surfaceAlt%; border:2px solid %ink%; border-radius:10px; padding:2px; }"
        "QToolButton#composerThumb:hover { border:2px solid %danger%; }"
        "#momentCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QLabel#momentAuthor { color:%ink%; font-size:15px; font-weight:800; background:transparent; }"
        "QLabel#momentMineTag { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; border-radius:8px; padding:1px 6px; font-size:10px; font-weight:700; }"
        "QLabel#momentTime { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QToolButton#momentDeleteButton { background:transparent; border:1.5px solid transparent; border-radius:8px; padding:3px; }"
        "QToolButton#momentDeleteButton:hover { background:%dangerSoft%; border:1.5px solid %danger%; }"
        "QLabel#momentText { color:%ink%; font-size:14px; background:transparent; }"
        "QLabel#momentImageTile { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:12px; }"
        "QPushButton#momentLikeButton { background:%surface%; color:%textSecondary%; border:1.5px solid %hairline%; border-radius:11px; padding:0 12px; min-height:28px; font-size:12px; font-weight:700; }"
        "QPushButton#momentLikeButton:hover { border:1.5px solid %ink%; color:%ink%; }"
        "QPushButton#momentLikeButton[liked=\"true\"] { background:%dangerSoft%; color:%danger%; border:1.5px solid %danger%; }"
        "QPushButton#momentCommentButton { background:%surface%; color:%textSecondary%; border:1.5px solid %hairline%; border-radius:11px; padding:0 12px; min-height:28px; font-size:12px; font-weight:700; }"
        "QPushButton#momentCommentButton:hover { border:1.5px solid %ink%; color:%ink%; }"
        "QLabel#momentLikes { color:%textSecondary%; font-size:11px; font-weight:700; background:transparent; }"
        "#momentCommentBox { background:%surfaceAlt%; border:none; border-radius:10px; }"
        "QLabel#commentName { color:%ink%; font-size:12px; font-weight:800; background:transparent; }"
        "QLabel#commentText { color:%ink%; font-size:12px; background:transparent; }"
        "QLabel#commentTime { color:%textMuted%; font-size:10px; font-weight:600; background:transparent; }"
        "QLineEdit#momentCommentEdit { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:16px; min-height:30px; padding:0 12px; font-size:12px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QLineEdit#momentCommentEdit:focus { border:2px solid %accent%; }"
        "QPushButton#momentCommentSend { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:14px; padding:0 14px; min-height:30px; font-size:12px; font-weight:700; }"
        "QPushButton#momentCommentSend:hover { background:%accent2%; }"
        "QPushButton#momentCommentSend:pressed { border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#momentEmptyCard { background:transparent; border:2px dashed %hairline%; border-radius:14px; }"
        "QLabel#momentEmptyIcon { background:%yellow%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:16px; }"
        "QLabel#momentEmptyTitle { color:%ink%; font-size:17px; font-weight:800; background:transparent; }"
        "QLabel#momentEmptyHint { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QPushButton#momentPromptChip { background:%surface%; color:%ink%; border:1.5px solid %ink%; border-radius:14px; padding:0 14px; font-size:12px; font-weight:700; }"
        "QPushButton#momentPromptChip:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#momentPromptChip:pressed { background:%yellow%; border:1.5px solid #2b2118; }"
        "#sideMark { background:%yellow%; border:2px solid %ink%; border-radius:3px; }"
        "QLabel#sideHeading { color:%ink%; font-size:13px; font-weight:800; background:transparent; }"
    );
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%dangerSoft%"), p.dangerSoft);
    style.replace(QStringLiteral("%danger%"), p.danger);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    setStyleSheet(style);

    if (m_backButton) {
        m_backButton->setIcon(Theme::icon(Theme::Icon::Back, QColor(p.text), 18));
    }
    if (m_refreshButton) {
        m_refreshButton->setIcon(Theme::icon(Theme::Icon::Refresh, QColor(p.text), 17));
    }
    if (m_publishButton) {
        m_publishButton->setIcon(Theme::icon(Theme::Icon::Send, QColor(QStringLiteral("#fffdf8")), 15));
    }
    if (auto* glyph = findChild<QLabel*>(QStringLiteral("coverGlyph"))) {
        glyph->setPixmap(Theme::iconPixmap(Theme::Icon::Moments, QColor(QStringLiteral("#2b2118")), 34));
    }
    if (m_cover) {
        Theme::applyPaperShadow(m_cover, 4, 4, 40);
    }
    const QList<QFrame*> cards = findChildren<QFrame*>(QStringLiteral("momentCard"));
    for (QFrame* card : cards) {
        Theme::applyPaperShadow(card, 3, 3, 34);
    }
    const QList<QFrame*> sideCards = findChildren<QFrame*>(QStringLiteral("sideCard"));
    for (QFrame* card : sideCards) {
        Theme::applyPaperShadow(card, 3, 3, 34);
    }
    rebuildFeed();
    updateSummary();
}

QString MomentsPage::relativeTime(const QString& raw) {
    QDateTime dt = QDateTime::fromString(raw, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    if (!dt.isValid()) {
        return raw;
    }
    const QDateTime now = QDateTime::currentDateTime();
    qint64 secs = dt.secsTo(now);
    if (secs < 0) {
        secs = 0;
    }
    if (secs < 60) {
        return QStringLiteral("刚刚");
    }
    if (secs < 3600) {
        return QStringLiteral("%1 分钟前").arg(secs / 60);
    }
    if (dt.date() == now.date()) {
        return QStringLiteral("%1 小时前").arg(secs / 3600);
    }
    if (dt.date() == now.date().addDays(-1)) {
        return QStringLiteral("昨天 %1").arg(dt.toString(QStringLiteral("HH:mm")));
    }
    if (dt.date().year() == now.date().year()) {
        return dt.toString(QStringLiteral("MM-dd HH:mm"));
    }
    return dt.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QVector<MomentsPage::Moment> MomentsPage::parseMoments(const QJsonArray& array) {
    QVector<Moment> list;
    list.reserve(array.size());
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        Moment moment;
        moment.momentId = object.value("moment_id").toInt();
        moment.userId = object.value("user_id").toInt();
        moment.username = object.value("username").toString();
        moment.nickname = Theme::displayName(object.value("nickname").toString(), moment.username);
        moment.content = object.value("content").toString();
        moment.createdAt = object.value("created_at").toString();
        moment.liked = object.value("liked").toBool();
        moment.isMine = object.value("is_mine").toBool();
        for (const QJsonValue& imageValue : object.value("images").toArray()) {
            MomentImage image;
            image.attachmentId = imageValue.toObject().value("attachment_id").toInt();
            if (image.attachmentId > 0) {
                moment.images.append(image);
            }
        }
        for (const QJsonValue& likeValue : object.value("likes").toArray()) {
            const QJsonObject likeObject = likeValue.toObject();
            MomentLike like;
            like.userId = likeObject.value("user_id").toInt();
            like.nickname = Theme::displayName(likeObject.value("nickname").toString(), likeObject.value("username").toString());
            moment.likes.append(like);
        }
        for (const QJsonValue& commentValue : object.value("comments").toArray()) {
            const QJsonObject commentObject = commentValue.toObject();
            MomentComment comment;
            comment.commentId = commentObject.value("comment_id").toInt();
            comment.userId = commentObject.value("user_id").toInt();
            comment.nickname = Theme::displayName(commentObject.value("nickname").toString(), commentObject.value("username").toString());
            comment.content = commentObject.value("content").toString();
            comment.createdAt = commentObject.value("created_at").toString();
            moment.comments.append(comment);
        }
        list.append(moment);
    }
    return list;
}

void MomentsPage::refreshPixmap(int attachmentId, std::function<void(const QPixmap&)> apply) {
    if (attachmentId <= 0) {
        return;
    }
    auto it = m_pixmapCache.find(attachmentId);
    if (it != m_pixmapCache.end()) {
        if (apply) {
            apply(it.value());
        }
        return;
    }
    NetworkClient::instance().download(
        QStringLiteral("/api/attachments/%1/download").arg(attachmentId),
        [this, attachmentId, apply](bool ok, const QByteArray& data, const QString&) {
            if (!ok || data.isEmpty()) {
                return;
            }
            QPixmap pixmap;
            if (!pixmap.loadFromData(data)) {
                return;
            }
            m_pixmapCache.insert(attachmentId, pixmap);
            if (apply) {
                apply(pixmap);
            }
        });
}

void MomentsPage::rebuildFeed() {
    if (!m_feedLayout) {
        return;
    }
    while (QLayoutItem* item = m_feedLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    if (m_moments.isEmpty()) {
        auto* empty = makeFrame(QStringLiteral("momentEmptyCard"));
        empty->setMinimumHeight(340);
        empty->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        auto* layout = new QVBoxLayout(empty);
        layout->setContentsMargins(24, 24, 24, 24);
        layout->setSpacing(10);
        layout->addStretch(1);
        auto* icon = new QLabel(empty);
        icon->setObjectName(QStringLiteral("momentEmptyIcon"));
        icon->setAlignment(Qt::AlignCenter);
        icon->setFixedSize(60, 60);
        icon->setPixmap(Theme::iconPixmap(Theme::Icon::Moments, QColor(QStringLiteral("#2b2118")), 32));
        layout->addWidget(icon, 0, Qt::AlignHCenter);
        auto* title = new QLabel(QStringLiteral("还没有动态"), empty);
        title->setObjectName(QStringLiteral("momentEmptyTitle"));
        title->setAlignment(Qt::AlignCenter);
        layout->addWidget(title);
        auto* hint = new QLabel(QStringLiteral("写下第一条动态，或者从下面挑一句开始吧。"), empty);
        hint->setObjectName(QStringLiteral("momentEmptyHint"));
        hint->setAlignment(Qt::AlignCenter);
        hint->setWordWrap(true);
        layout->addWidget(hint);

        auto* promptRow = new QHBoxLayout();
        promptRow->setContentsMargins(0, 8, 0, 0);
        promptRow->setSpacing(8);
        promptRow->addStretch(1);
        const QStringList prompts = {
            QStringLiteral("今天有什么开心的事？"),
            QStringLiteral("分享一张此刻的照片"),
            QStringLiteral("记录一件小确幸")
        };
        for (const QString& prompt : prompts) {
            auto* chip = new QPushButton(prompt, empty);
            chip->setObjectName(QStringLiteral("momentPromptChip"));
            chip->setCursor(Qt::PointingHandCursor);
            chip->setFixedHeight(32);
            connect(chip, &QPushButton::clicked, this, [this, prompt]() {
                if (m_composerEdit) {
                    m_composerEdit->setPlainText(prompt);
                    m_composerEdit->moveCursor(QTextCursor::End);
                    m_composerEdit->setFocus();
                    if (m_scroll) {
                        m_scroll->verticalScrollBar()->setValue(0);
                    }
                }
            });
            promptRow->addWidget(chip);
        }
        promptRow->addStretch(1);
        layout->addLayout(promptRow);
        layout->addStretch(1);
        m_feedLayout->addWidget(empty);
        return;
    }

    for (const Moment& moment : m_moments) {
        QWidget* card = buildMomentCard(moment);
        Theme::applyPaperShadow(card, 3, 3, 34);
        m_feedLayout->addWidget(card);
    }
}

QWidget* MomentsPage::buildMomentCard(const Moment& moment) {
    const Theme::Palette p = Theme::palette();
    auto* card = makeFrame(QStringLiteral("momentCard"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(12);
    auto* avatar = makeAvatar(moment.nickname, moment.username, 44, card);
    topRow->addWidget(avatar, 0, Qt::AlignTop);

    auto* body = new QVBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(7);

    auto* nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(8);
    auto* author = new QLabel(moment.nickname, card);
    author->setObjectName(QStringLiteral("momentAuthor"));
    nameRow->addWidget(author, 0, Qt::AlignVCenter);
    if (moment.isMine) {
        auto* mineTag = new QLabel(QStringLiteral("我"), card);
        mineTag->setObjectName(QStringLiteral("momentMineTag"));
        nameRow->addWidget(mineTag, 0, Qt::AlignVCenter);
    }
    auto* timeLabel = new QLabel(relativeTime(moment.createdAt), card);
    timeLabel->setObjectName(QStringLiteral("momentTime"));
    nameRow->addWidget(timeLabel, 0, Qt::AlignVCenter);
    nameRow->addStretch();
    if (moment.isMine) {
        auto* deleteButton = new QToolButton(card);
        deleteButton->setObjectName(QStringLiteral("momentDeleteButton"));
        deleteButton->setFixedSize(28, 28);
        deleteButton->setCursor(Qt::PointingHandCursor);
        deleteButton->setToolTip(QStringLiteral("删除动态"));
        deleteButton->setIcon(Theme::icon(Theme::Icon::Trash, QColor(p.danger), 15));
        deleteButton->setIconSize(QSize(15, 15));
        nameRow->addWidget(deleteButton, 0, Qt::AlignVCenter);
        connect(deleteButton, &QToolButton::clicked, this, [this, moment]() { deleteMoment(moment.momentId); });
    }
    body->addLayout(nameRow);

    if (!moment.content.trimmed().isEmpty()) {
        auto* text = new QLabel(moment.content, card);
        text->setObjectName(QStringLiteral("momentText"));
        text->setWordWrap(true);
        text->setTextFormat(Qt::PlainText);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        body->addWidget(text);
    }

    if (!moment.images.isEmpty()) {
        auto* grid = new QGridLayout();
        grid->setContentsMargins(0, 2, 0, 2);
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(6);
        const int count = moment.images.size();
        const int columns = count == 1 ? 1 : ((count == 2 || count == 4) ? 2 : 3);
        const int cell = count == 1 ? 236 : (columns == 2 ? 140 : 112);
        for (int i = 0; i < count; ++i) {
            auto* tile = new QLabel(card);
            tile->setObjectName(QStringLiteral("momentImageTile"));
            tile->setFixedSize(cell, cell);
            tile->setAlignment(Qt::AlignCenter);
            tile->setCursor(Qt::PointingHandCursor);
            tile->setToolTip(QStringLiteral("点击查看大图"));
            const int attachmentId = moment.images.at(i).attachmentId;
            tile->setProperty("attachmentId", attachmentId);
            tile->installEventFilter(this);
            grid->addWidget(tile, i / columns, i % columns, Qt::AlignLeft | Qt::AlignTop);
            QPointer<QLabel> safeTile(tile);
            refreshPixmap(attachmentId, [safeTile, cell](const QPixmap& pixmap) {
                if (!safeTile) {
                    return;
                }
                safeTile->setPixmap(coverSquare(pixmap, cell, 12));
            });
        }
        grid->setColumnStretch(columns, 1);
        body->addLayout(grid);
    }

    auto* actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(8);
    auto* likeButton = new QPushButton(card);
    likeButton->setObjectName(QStringLiteral("momentLikeButton"));
    likeButton->setCursor(Qt::PointingHandCursor);
    likeButton->setFixedHeight(30);
    likeButton->setProperty("liked", moment.liked);
    if (moment.liked) {
        likeButton->setText(QStringLiteral("♥ 已赞")); // 有数字时下面统一补
        if (!moment.likes.isEmpty()) {
            likeButton->setText(QStringLiteral("♥ 已赞 %1").arg(moment.likes.size()));
        }
    } else {
        likeButton->setText(moment.likes.isEmpty() ? QStringLiteral("♡ 赞") : QStringLiteral("♡ 赞 %1").arg(moment.likes.size()));
    }
    actionRow->addWidget(likeButton);
    auto* commentButton = new QPushButton(card);
    commentButton->setObjectName(QStringLiteral("momentCommentButton"));
    commentButton->setCursor(Qt::PointingHandCursor);
    commentButton->setFixedHeight(30);
    commentButton->setIcon(Theme::icon(Theme::Icon::Chat, QColor(p.textSecondary), 14));
    commentButton->setIconSize(QSize(14, 14));
    commentButton->setText(moment.comments.isEmpty() ? QStringLiteral("评论") : QStringLiteral("评论 %1").arg(moment.comments.size()));
    actionRow->addWidget(commentButton);
    actionRow->addStretch();
    body->addLayout(actionRow);

    if (!moment.likes.isEmpty()) {
        QStringList names;
        for (const MomentLike& like : moment.likes) {
            names.append(like.nickname);
        }
        auto* likesLabel = new QLabel(QStringLiteral("♥ %1 觉得很赞").arg(names.join(QStringLiteral("、"))), card);
        likesLabel->setObjectName(QStringLiteral("momentLikes"));
        likesLabel->setWordWrap(true);
        body->addWidget(likesLabel);
    }

    if (!moment.comments.isEmpty()) {
        auto* commentBox = makeFrame(QStringLiteral("momentCommentBox"), card);
        auto* commentLayout = new QVBoxLayout(commentBox);
        commentLayout->setContentsMargins(12, 9, 12, 9);
        commentLayout->setSpacing(6);
        for (const MomentComment& comment : moment.comments) {
            auto* row = new QHBoxLayout();
            row->setContentsMargins(0, 0, 0, 0);
            row->setSpacing(6);
            auto* name = new QLabel(comment.nickname + QStringLiteral("："), commentBox);
            name->setObjectName(QStringLiteral("commentName"));
            row->addWidget(name, 0, Qt::AlignTop);
            auto* content = new QLabel(comment.content, commentBox);
            content->setObjectName(QStringLiteral("commentText"));
            content->setWordWrap(true);
            content->setTextFormat(Qt::PlainText);
            content->setTextInteractionFlags(Qt::TextSelectableByMouse);
            row->addWidget(content, 1);
            auto* time = new QLabel(relativeTime(comment.createdAt), commentBox);
            time->setObjectName(QStringLiteral("commentTime"));
            row->addWidget(time, 0, Qt::AlignTop);
            commentLayout->addLayout(row);
        }
        body->addWidget(commentBox);
    }

    auto* inputRow = new QHBoxLayout();
    inputRow->setContentsMargins(0, 0, 0, 0);
    inputRow->setSpacing(8);
    auto* edit = new QLineEdit(card);
    edit->setObjectName(QStringLiteral("momentCommentEdit"));
    edit->setPlaceholderText(QStringLiteral("说点什么…"));
    edit->setClearButtonEnabled(true);
    inputRow->addWidget(edit, 1);
    auto* sendButton = new QPushButton(QStringLiteral("发送"), card);
    sendButton->setObjectName(QStringLiteral("momentCommentSend"));
    sendButton->setCursor(Qt::PointingHandCursor);
    sendButton->setFixedHeight(32);
    inputRow->addWidget(sendButton);
    body->addLayout(inputRow);

    const int momentId = moment.momentId;
    connect(likeButton, &QPushButton::clicked, this, [this, momentId]() { toggleLike(momentId); });
    connect(commentButton, &QPushButton::clicked, this, [edit]() { edit->setFocus(); });
    connect(sendButton, &QPushButton::clicked, this, [this, momentId, edit]() { submitComment(momentId, edit); });
    connect(edit, &QLineEdit::returnPressed, this, [this, momentId, edit]() { submitComment(momentId, edit); });

    topRow->addLayout(body, 1);
    layout->addLayout(topRow);
    return card;
}

void MomentsPage::pickImages() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this,
        QStringLiteral("选择图片"),
        QString(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp *.webp *.gif)"));
    if (files.isEmpty()) {
        return;
    }
    int skipped = 0;
    for (const QString& path : files) {
        if (m_pendingImages.size() >= kMaxImages) {
            ++skipped;
            continue;
        }
        QImage image(path);
        if (image.isNull()) {
            ++skipped;
            continue;
        }
        if (image.width() > 1280 || image.height() > 1280) {
            image = image.scaled(1280, 1280, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, "JPG", 86) || bytes.isEmpty()) {
            ++skipped;
            continue;
        }
        m_pendingImages.append(bytes);
        m_pendingPreviews.append(QPixmap::fromImage(image));
    }
    if (skipped > 0) {
        Theme::showToast(this, QStringLiteral("已跳过 %1 个文件（最多 9 张）").arg(skipped));
    }
    rebuildComposerPreviews();
}

void MomentsPage::rebuildComposerPreviews() {
    if (!m_previewLayout) {
        return;
    }
    while (QLayoutItem* item = m_previewLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    for (int i = 0; i < m_pendingPreviews.size(); ++i) {
        auto* thumb = new QToolButton(m_previewRow);
        thumb->setObjectName(QStringLiteral("composerThumb"));
        thumb->setFixedSize(62, 62);
        thumb->setIconSize(QSize(54, 54));
        thumb->setIcon(QIcon(coverSquare(m_pendingPreviews.at(i), 54, 8)));
        thumb->setCursor(Qt::PointingHandCursor);
        thumb->setToolTip(QStringLiteral("点击移除这张图片"));
        connect(thumb, &QToolButton::clicked, this, [this, i]() {
            if (i >= 0 && i < m_pendingImages.size()) {
                m_pendingImages.removeAt(i);
                m_pendingPreviews.removeAt(i);
                rebuildComposerPreviews();
            }
        });
        m_previewLayout->addWidget(thumb);
    }
    if (m_pendingPreviews.size() < kMaxImages) {
        auto* addButton = new QToolButton(m_previewRow);
        addButton->setObjectName(QStringLiteral("composerAddImage"));
        addButton->setFixedSize(62, 62);
        addButton->setText(QStringLiteral("＋"));
        addButton->setCursor(Qt::PointingHandCursor);
        addButton->setToolTip(QStringLiteral("添加图片"));
        connect(addButton, &QToolButton::clicked, this, &MomentsPage::pickImages);
        m_previewLayout->addWidget(addButton);
    }
    m_previewLayout->addStretch();
}

void MomentsPage::updateComposerCount() {
    if (!m_composerCountLabel || !m_composerEdit) {
        return;
    }
    const int length = m_composerEdit->toPlainText().length();
    m_composerCountLabel->setText(QStringLiteral("%1 / %2").arg(length).arg(kMaxContentLength));
    const bool over = length > kMaxContentLength;
    if (m_composerCountLabel->property("over").toBool() != over) {
        m_composerCountLabel->setProperty("over", over);
        m_composerCountLabel->style()->unpolish(m_composerCountLabel);
        m_composerCountLabel->style()->polish(m_composerCountLabel);
    }
}

void MomentsPage::publishMoment() {
    if (m_publishing) {
        return;
    }
    const QString content = m_composerEdit ? m_composerEdit->toPlainText().trimmed() : QString();
    if (content.isEmpty() && m_pendingImages.isEmpty()) {
        Theme::showToast(this, QStringLiteral("写点什么，或者选一张图片吧"));
        if (m_composerEdit) {
            Theme::shakeWidget(m_composerEdit);
            m_composerEdit->setFocus();
        }
        return;
    }
    if (content.length() > kMaxContentLength) {
        Theme::showToast(this, QStringLiteral("内容最多 %1 个字").arg(kMaxContentLength));
        return;
    }

    m_publishing = true;
    m_publishContent = content;
    m_uploadedIds.clear();
    m_uploadIndex = 0;
    if (m_publishButton) {
        m_publishButton->setEnabled(false);
        m_publishButton->setText(QStringLiteral("发布中…"));
    }
    uploadNextImage();
}

void MomentsPage::uploadNextImage() {
    if (m_uploadIndex >= m_pendingImages.size()) {
        submitMomentRequest();
        return;
    }
    QJsonObject payload;
    payload.insert("name", QStringLiteral("moment_%1_%2.jpg").arg(QDateTime::currentMSecsSinceEpoch()).arg(m_uploadIndex));
    payload.insert("mime", QStringLiteral("image/jpeg"));
    payload.insert("data", QString::fromLatin1(m_pendingImages.at(m_uploadIndex).toBase64()));
    const int currentIndex = m_uploadIndex;
    NetworkClient::instance().post(QStringLiteral("/api/attachments/upload"), payload, [this, currentIndex](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            finishPublishing(QStringLiteral("图片上传失败，请重试"));
            return;
        }
        const int attachmentId = response.value("data").toObject().value("attachment_id").toInt();
        if (attachmentId > 0) {
            m_uploadedIds.append(attachmentId);
        }
        m_uploadIndex = currentIndex + 1;
        uploadNextImage();
    });
}

void MomentsPage::submitMomentRequest() {
    QJsonObject payload;
    payload.insert("content", m_publishContent);
    QJsonArray ids;
    for (int attachmentId : m_uploadedIds) {
        ids.append(attachmentId);
    }
    payload.insert("attachment_ids", ids);
    NetworkClient::instance().post(QStringLiteral("/api/moments"), payload, [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            finishPublishing(response.value("msg").toString(QStringLiteral("发布失败，请稍后再试")));
            return;
        }
        if (m_composerEdit) {
            m_composerEdit->clear();
        }
        m_pendingImages.clear();
        m_pendingPreviews.clear();
        m_uploadedIds.clear();
        rebuildComposerPreviews();
        finishPublishing(QStringLiteral("已发布"));
        refresh();
    });
}

void MomentsPage::finishPublishing(const QString& message) {
    m_publishing = false;
    if (m_publishButton) {
        m_publishButton->setEnabled(true);
        m_publishButton->setText(QStringLiteral("发布"));
    }
    if (!message.isEmpty()) {
        Theme::showToast(this, message);
    }
}

void MomentsPage::toggleLike(int momentId) {
    NetworkClient::instance().post(QStringLiteral("/api/moments/%1/like").arg(momentId), QJsonObject(), [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            Theme::showToast(this, QStringLiteral("操作失败，请稍后再试"));
            return;
        }
        refresh();
    });
}

void MomentsPage::submitComment(int momentId, QLineEdit* edit) {
    if (!edit) {
        return;
    }
    const QString content = edit->text().trimmed();
    if (content.isEmpty()) {
        return;
    }
    edit->setEnabled(false);
    QPointer<QLineEdit> safeEdit(edit);
    NetworkClient::instance().post(QStringLiteral("/api/moments/%1/comment").arg(momentId), QJsonObject{{QStringLiteral("content"), content}}, [this, safeEdit](bool ok, const QJsonObject& response) {
        if (safeEdit) {
            safeEdit->setEnabled(true);
        }
        if (!ok || response.value("code").toInt(-1) != 0) {
            Theme::showToast(this, response.value("msg").toString(QStringLiteral("评论发送失败")));
            return;
        }
        refresh();
    });
}

void MomentsPage::deleteMoment(int momentId) {
    QMessageBox confirm(QMessageBox::Question, QStringLiteral("删除动态"), QStringLiteral("确定删除这条动态吗？删除后无法恢复。"), QMessageBox::Yes | QMessageBox::No, this);
    confirm.button(QMessageBox::Yes)->setText(QStringLiteral("删除"));
    confirm.button(QMessageBox::No)->setText(QStringLiteral("取消"));
    if (confirm.exec() != QMessageBox::Yes) {
        return;
    }
    NetworkClient::instance().post(QStringLiteral("/api/moments/%1/delete").arg(momentId), QJsonObject(), [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            Theme::showToast(this, response.value("msg").toString(QStringLiteral("删除失败，请稍后再试")));
            return;
        }
        Theme::showToast(this, QStringLiteral("动态已删除"));
        refresh();
    });
}

void MomentsPage::showImagePreview(int attachmentId) {
    refreshPixmap(attachmentId, [this](const QPixmap& pixmap) {
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("查看图片"));
        enableStandardDialogButtons(dialog);
        dialog.setStyleSheet(QStringLiteral("QDialog { background:%1; }").arg(Theme::palette().surfaceAlt));
        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(14, 14, 14, 14);
        auto* label = new QLabel(&dialog);
        label->setAlignment(Qt::AlignCenter);
        QSize maxSize(1180, 820);
        if (QScreen* screen = QGuiApplication::primaryScreen()) {
            maxSize = screen->availableGeometry().size() * 0.8;
        }
        label->setPixmap(pixmap.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        layout->addWidget(label);
        dialog.exec();
    });
}

bool MomentsPage::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::MouseButtonRelease) {
        if (auto* label = qobject_cast<QLabel*>(obj)) {
            const int attachmentId = label->property("attachmentId").toInt();
            if (attachmentId > 0) {
                showImagePreview(attachmentId);
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, event);
}
