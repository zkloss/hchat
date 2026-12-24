#include "discoverpage.h"

#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/dialoghelpers.h"
#include "../common/theme.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRandomGenerator>
#include <QStackedWidget>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVector>

namespace {
QString resolveGamePath(const QString& fileName) {
    const QString relative = QStringLiteral("assets/games/%1").arg(fileName);
    const QStringList candidates = {
        QDir::current().absoluteFilePath(relative),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(relative),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../../%1").arg(relative)),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../../../%1").arg(relative)),
#ifdef HCHAT_SOURCE_DIR
        QDir(QStringLiteral(HCHAT_SOURCE_DIR)).absoluteFilePath(relative),
#endif
    };

    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return QFileInfo(candidate).absoluteFilePath();
        }
    }
    return QString();
}

void applyPopupWindowFlags(QWidget& window) {
    window.setWindowFlags((window.windowFlags() & ~Qt::WindowContextHelpButtonHint)
        | Qt::Window
        | Qt::WindowTitleHint
        | Qt::WindowSystemMenuHint
        | Qt::WindowCloseButtonHint);
}

void showThemedInfo(QWidget* parent, const QString& title, const QString& text)
{
    const Theme::Palette p = Theme::palette();
    QMessageBox box(QMessageBox::Information, title, text, QMessageBox::Ok, parent);
    if (box.button(QMessageBox::Ok)) {
        box.button(QMessageBox::Ok)->setText(QStringLiteral("确定"));
    }
    box.setStyleSheet(QString(
        "QMessageBox { background:%1; }"
        "QMessageBox QLabel { color:%2; font-size:14px; padding:4px 8px; }"
        "QPushButton { background:%3; color:#fffdf8; border:2px solid %2; border-radius:10px; min-width:84px; min-height:32px; font-size:13px; font-weight:700; }"
    ).arg(p.surface, p.text, p.accent));
    box.exec();
}
} // namespace

DiscoverPage::DiscoverPage(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, true);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_stack = new QStackedWidget(this);
    m_stack->setStyleSheet(QStringLiteral("QStackedWidget { background:transparent; border:none; }"));
    m_stack->addWidget(buildHomePage());
    m_stack->addWidget(buildGamesPage());
    root->addWidget(m_stack);

    applyTheme();
    refreshPreview();
}

QFrame* DiscoverPage::makeWindowBar(QWidget* parent, const QString& title, const QString& hint) {
    auto* winbar = new QFrame(parent);
    winbar->setObjectName(QStringLiteral("discoverWinbar"));
    winbar->setAttribute(Qt::WA_StyledBackground, true);
    winbar->setFixedHeight(36);
    auto* layout = new QHBoxLayout(winbar);
    layout->setContentsMargins(14, 0, 14, 0);
    layout->setSpacing(8);
    layout->addWidget(new Theme::PaperDots(winbar));
    auto* titleLabel = new QLabel(title, winbar);
    titleLabel->setObjectName(QStringLiteral("discoverWinTitle"));
    layout->addWidget(titleLabel);
    layout->addStretch();
    auto* hintLabel = new QLabel(hint, winbar);
    hintLabel->setObjectName(QStringLiteral("discoverWinHint"));
    layout->addWidget(hintLabel);
    return winbar;
}

QWidget* DiscoverPage::buildMomentsCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("discoverMomentsCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    card->setCursor(Qt::PointingHandCursor);
    card->setMinimumWidth(320);
    card->installEventFilter(this);
    m_entries.insert(card, QStringLiteral("朋友圈"));

    auto* outer = new QVBoxLayout(card);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(makeWindowBar(card, QStringLiteral("朋友圈"), QStringLiteral("MOMENTS")));

    auto* canvas = new Theme::GridPaper(card, 11);
    canvas->setObjectName(QStringLiteral("discoverCanvas"));
    auto* layout = new QVBoxLayout(canvas);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(14);
    auto* iconWrap = new QLabel(canvas);
    iconWrap->setObjectName(QStringLiteral("discoverIconWrap"));
    iconWrap->setAlignment(Qt::AlignCenter);
    iconWrap->setFixedSize(56, 56);
    iconWrap->setProperty("glyph", static_cast<int>(Theme::Icon::Moments));
    topRow->addWidget(iconWrap, 0, Qt::AlignTop);

    auto* titleColumn = new QVBoxLayout();
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(5);
    auto* titleRow = new QHBoxLayout();
    titleRow->setSpacing(8);
    auto* title = new QLabel(QStringLiteral("朋友圈"), canvas);
    title->setObjectName(QStringLiteral("momentBigTitle"));
    titleRow->addWidget(title);
    auto* tag = new QLabel(QStringLiteral("已开放"), canvas);
    tag->setObjectName(QStringLiteral("momentTag"));
    titleRow->addWidget(tag, 0, Qt::AlignVCenter);
    titleRow->addStretch();
    titleColumn->addLayout(titleRow);
    auto* desc = new QLabel(QStringLiteral("发一条动态、配几张图，看看好友最近在忙什么。"), canvas);
    desc->setObjectName(QStringLiteral("momentDesc"));
    desc->setWordWrap(true);
    titleColumn->addWidget(desc);
    topRow->addLayout(titleColumn, 1);
    layout->addLayout(topRow);

    for (int i = 0; i < 3; ++i) {
        PreviewRow row;
        row.frame = new QFrame(canvas);
        row.frame->setObjectName(QStringLiteral("momentsPreview"));
        row.frame->setAttribute(Qt::WA_StyledBackground, true);
        auto* previewLayout = new QVBoxLayout(row.frame);
        previewLayout->setContentsMargins(12, 10, 12, 10);
        previewLayout->setSpacing(7);
        auto* previewTop = new QHBoxLayout();
        previewTop->setContentsMargins(0, 0, 0, 0);
        previewTop->setSpacing(8);
        row.avatar = new QLabel(row.frame);
        row.avatar->setAlignment(Qt::AlignCenter);
        row.avatar->setFixedSize(32, 32);
        row.avatar->setStyleSheet(Theme::avatarStyle(QStringLiteral("hchat"), 32, 12));
        previewTop->addWidget(row.avatar);
        row.author = new QLabel(row.frame);
        row.author->setObjectName(QStringLiteral("previewAuthor"));
        previewTop->addWidget(row.author);
        previewTop->addStretch();
        row.meta = new QLabel(row.frame);
        row.meta->setObjectName(QStringLiteral("previewMeta"));
        previewTop->addWidget(row.meta);
        previewLayout->addLayout(previewTop);
        row.text = new QLabel(QStringLiteral("看看好友最近分享了什么。"), row.frame);
        row.text->setObjectName(QStringLiteral("previewText"));
        row.text->setWordWrap(true);
        row.text->setMaximumHeight(40);
        previewLayout->addWidget(row.text);
        layout->addWidget(row.frame);
        m_previewRows.append(row);
    }

    layout->addStretch();

    auto* footRow = new QHBoxLayout();
    footRow->setContentsMargins(0, 0, 0, 0);
    footRow->setSpacing(8);
    auto* footHint = new QLabel(QStringLiteral("好友动态实时可见"), canvas);
    footHint->setObjectName(QStringLiteral("momentFootHint"));
    footRow->addWidget(footHint);
    footRow->addStretch();
    auto* enterButton = new QPushButton(QStringLiteral("进入朋友圈"), canvas);
    enterButton->setObjectName(QStringLiteral("momentsEnterButton"));
    enterButton->setCursor(Qt::PointingHandCursor);
    enterButton->setFixedHeight(38);
    enterButton->setIconSize(QSize(15, 15));
    footRow->addWidget(enterButton);
    layout->addLayout(footRow);
    connect(enterButton, &QPushButton::clicked, this, [this]() { emit momentsRequested(); });

    outer->addWidget(canvas, 1);
    return card;
}

QWidget* DiscoverPage::buildGameCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("discoverGameCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    card->setCursor(Qt::PointingHandCursor);
    card->setMinimumWidth(280);
    card->installEventFilter(this);
    m_entries.insert(card, QStringLiteral("游戏"));

    auto* outer = new QVBoxLayout(card);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(makeWindowBar(card, QStringLiteral("游戏中心"), QStringLiteral("GAME CENTER")));

    auto* canvas = new Theme::GridPaper(card, 11);
    canvas->setObjectName(QStringLiteral("discoverCanvas"));
    auto* layout = new QVBoxLayout(canvas);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(9);

    auto* iconWrap = new QLabel(canvas);
    iconWrap->setObjectName(QStringLiteral("discoverIconWrap"));
    iconWrap->setAlignment(Qt::AlignCenter);
    iconWrap->setFixedSize(56, 56);
    iconWrap->setProperty("glyph", static_cast<int>(Theme::Icon::Gamepad));
    layout->addWidget(iconWrap, 0, Qt::AlignLeft);

    auto* titleRow = new QHBoxLayout();
    titleRow->setSpacing(8);
    auto* title = new QLabel(QStringLiteral("飞机大战"), canvas);
    title->setObjectName(QStringLiteral("gameBigTitle"));
    titleRow->addWidget(title);
    auto* tag = new QLabel(QStringLiteral("内置小游戏"), canvas);
    tag->setObjectName(QStringLiteral("gameTag"));
    titleRow->addWidget(tag, 0, Qt::AlignVCenter);
    titleRow->addStretch();
    layout->addLayout(titleRow);

    auto* desc = new QLabel(QStringLiteral("经典街机风格的飞行射击，工作间隙来一局放松一下。"), canvas);
    desc->setObjectName(QStringLiteral("gameDesc"));
    desc->setWordWrap(true);
    layout->addWidget(desc);

    auto* chipsRow = new QHBoxLayout();
    chipsRow->setSpacing(8);
    for (const QString& chipText : {QStringLiteral("街机射击"), QStringLiteral("即点即玩")}) {
        auto* chip = new QLabel(chipText, canvas);
        chip->setObjectName(QStringLiteral("heroMeta"));
        chipsRow->addWidget(chip);
    }
    chipsRow->addStretch();
    layout->addLayout(chipsRow);

    const QStringList tips = {
        QStringLiteral("移动鼠标或手指，战机自动跟随"),
        QStringLiteral("自动开火，击落敌机累计得分"),
        QStringLiteral("别被撞上，生命条清空就结束")
    };
    for (const QString& tip : tips) {
        auto* bullet = new QLabel(QStringLiteral("· %1").arg(tip), canvas);
        bullet->setObjectName(QStringLiteral("gameBullet"));
        bullet->setWordWrap(true);
        bullet->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        layout->addWidget(bullet);
    }

    layout->addStretch();

    auto* startButton = new QPushButton(QStringLiteral("开始游戏"), canvas);
    startButton->setObjectName(QStringLiteral("discoverStartButton"));
    startButton->setCursor(Qt::PointingHandCursor);
    startButton->setFixedHeight(38);
    startButton->setIconSize(QSize(15, 15));
    layout->addWidget(startButton, 0, Qt::AlignLeft);
    connect(startButton, &QPushButton::clicked, this, [this]() { openGame(QStringLiteral("plane_battle.html")); });

    outer->addWidget(canvas, 1);
    return card;
}

QWidget* DiscoverPage::buildHomePage() {
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("discoverPage"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(0);

    auto* headRow = new QHBoxLayout();
    headRow->setSpacing(12);
    headRow->addWidget(new Theme::PaperDots(page), 0, Qt::AlignVCenter);
    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(1);
    auto* title = new QLabel(QStringLiteral("发现"), page);
    title->setObjectName(QStringLiteral("discoverTitle"));
    titleCol->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("小游戏和朋友圈都在这里"), page);
    subtitle->setObjectName(QStringLiteral("discoverSubtitle"));
    titleCol->addWidget(subtitle);
    headRow->addLayout(titleCol);
    headRow->addStretch();
    layout->addLayout(headRow);
    layout->addSpacing(14);

    auto* columns = new QHBoxLayout();
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(14);
    columns->addWidget(buildMomentsCard(page), 11);
    columns->addWidget(buildGameCard(page), 9);
    layout->addLayout(columns, 1);
    return page;
}

QWidget* DiscoverPage::buildGamesPage() {
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("discoverPage"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 8, 4, 8);
    layout->setSpacing(10);

    auto* headerRow = new QHBoxLayout();
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(10);
    auto* backButton = new QToolButton(page);
    backButton->setObjectName(QStringLiteral("discoverBackButton"));
    backButton->setFixedSize(36, 36);
    backButton->setCursor(Qt::PointingHandCursor);
    backButton->setToolTip(QStringLiteral("返回发现"));
    headerRow->addWidget(backButton);
    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(1);
    auto* title = new QLabel(QStringLiteral("游戏中心"), page);
    title->setObjectName(QStringLiteral("discoverTitle"));
    titleCol->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("选择一个游戏开始放松"), page);
    subtitle->setObjectName(QStringLiteral("discoverSubtitle"));
    titleCol->addWidget(subtitle);
    headerRow->addLayout(titleCol);
    headerRow->addStretch();
    layout->addLayout(headerRow);
    connect(backButton, &QToolButton::clicked, this, &DiscoverPage::showHomePage);

    auto* gameCard = new QFrame(page);
    gameCard->setObjectName(QStringLiteral("discoverCard"));
    gameCard->setAttribute(Qt::WA_StyledBackground, true);
    auto* cardLayout = new QHBoxLayout(gameCard);
    cardLayout->setContentsMargins(18, 16, 18, 16);
    cardLayout->setSpacing(16);

    auto* iconWrap = new QLabel(gameCard);
    iconWrap->setObjectName(QStringLiteral("discoverIconWrap"));
    iconWrap->setAlignment(Qt::AlignCenter);
    iconWrap->setFixedSize(52, 52);
    iconWrap->setProperty("glyph", static_cast<int>(Theme::Icon::Gamepad));
    cardLayout->addWidget(iconWrap);

    auto* textColumn = new QVBoxLayout();
    textColumn->setSpacing(4);
    auto* gameTitle = new QLabel(QStringLiteral("飞机大战"), gameCard);
    gameTitle->setObjectName(QStringLiteral("gameBigTitle"));
    textColumn->addWidget(gameTitle);
    auto* gameDesc = new QLabel(QStringLiteral("经典街机风格飞行射击小游戏，使用系统浏览器直接运行"), gameCard);
    gameDesc->setObjectName(QStringLiteral("gameDesc"));
    gameDesc->setWordWrap(true);
    textColumn->addWidget(gameDesc);
    cardLayout->addLayout(textColumn, 1);

    auto* startButton = new QPushButton(QStringLiteral("开始游戏"), gameCard);
    startButton->setObjectName(QStringLiteral("discoverStartButton"));
    startButton->setCursor(Qt::PointingHandCursor);
    startButton->setFixedHeight(38);
    startButton->setIconSize(QSize(15, 15));
    cardLayout->addWidget(startButton);
    connect(startButton, &QPushButton::clicked, this, [this]() { openGame(QStringLiteral("plane_battle.html")); });

    layout->addWidget(gameCard);
    layout->addStretch();
    return page;
}

void DiscoverPage::refreshPreview() {
    if (m_previewRows.isEmpty()) {
        return;
    }
    if (!NetworkClient::instance().isLoggedIn()) {
        return;
    }
    NetworkClient::instance().get(QStringLiteral("/api/moments"), [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0 || m_previewRows.isEmpty()) {
            return;
        }
        const QJsonArray moments = response.value("data").toArray();
        if (moments.isEmpty()) {
            PreviewRow& row = m_previewRows[0];
            row.frame->setVisible(true);
            row.avatar->setText(QStringLiteral("新"));
            row.avatar->setStyleSheet(Theme::avatarStyle(QStringLiteral("fresh"), 32, 12));
            row.author->setText(QStringLiteral("还没有动态"));
            row.text->setText(QStringLiteral("来做第一个分享生活的人吧。"));
            row.meta->clear();
            for (int i = 1; i < m_previewRows.size(); ++i) {
                m_previewRows[i].frame->setVisible(false);
            }
            return;
        }

        for (int i = 0; i < m_previewRows.size(); ++i) {
            PreviewRow& row = m_previewRows[i];
            if (i >= moments.size()) {
                row.frame->setVisible(false);
                continue;
            }
            row.frame->setVisible(true);
            const QJsonObject moment = moments.at(i).toObject();
            const QString username = moment.value("username").toString();
            const QString nickname = Theme::displayName(moment.value("nickname").toString(), username);
            QString content = moment.value("content").toString().trimmed();
            if (content.isEmpty()) {
                content = QStringLiteral("[图片]");
            }
            if (content.length() > 44) {
                content = content.left(44) + QStringLiteral("…");
            }
            row.avatar->setText(nickname.isEmpty() ? QStringLiteral("友") : nickname.left(1).toUpper());
            row.avatar->setStyleSheet(Theme::avatarStyle(username.isEmpty() ? nickname : username, 32, 12));
            row.author->setText(nickname);
            row.text->setText(content);
            const int likeCount = moment.value("like_count").toInt();
            const int commentCount = moment.value("comment_count").toInt();
            row.meta->setText(QStringLiteral("♥ %1 · 评论 %2").arg(likeCount).arg(commentCount));
        }
    });
}

void DiscoverPage::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#discoverPage { background:transparent; }"
        "#discoverTitle { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "#discoverSubtitle { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "#discoverMomentsCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#discoverMomentsCard:hover { background:%surfaceHover%; }"
        "#discoverGameCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#discoverGameCard:hover { background:%surfaceHover%; }"
        "#discoverCanvas { background:transparent; border:none; }"
        "#discoverWinbar { background:%winBar%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:12px; border-top-right-radius:12px; }"
        "#discoverWinTitle { color:%ink%; font-size:12px; font-weight:800; background:transparent; }"
        "#discoverWinHint { color:%textMuted%; font-size:10px; font-weight:700; background:transparent; }"
        "#discoverIconWrap { background:%yellow%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:14px; }"
        "QLabel#momentBigTitle { color:%ink%; font-size:23px; font-weight:800; background:transparent; }"
        "QLabel#momentTag { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; border-radius:9px; padding:2px 8px; font-size:11px; font-weight:700; }"
        "QLabel#momentDesc { color:%textSecondary%; font-size:13px; background:transparent; }"
        "#momentsPreview { background:%surface%; border:1.5px solid %ink%; border-radius:11px; }"
        "QLabel#previewAuthor { color:%ink%; font-size:12px; font-weight:800; background:transparent; }"
        "QLabel#previewMeta { color:%textSecondary%; font-size:11px; font-weight:700; background:transparent; }"
        "QLabel#previewText { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QLabel#momentFootHint { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QPushButton#momentsEnterButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:800; }"
        "QPushButton#momentsEnterButton:hover { background:%accent2%; }"
        "QPushButton#momentsEnterButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QLabel#gameBigTitle { color:%ink%; font-size:21px; font-weight:800; background:transparent; }"
        "QLabel#gameTag { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; border-radius:9px; padding:2px 8px; font-size:11px; font-weight:700; }"
        "QLabel#gameDesc { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QLabel#gameBullet { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QLabel#heroMeta { color:%textSecondary%; background:%surface%; border:1.5px solid %hairline%; border-radius:9px; padding:3px 9px; font-size:11px; font-weight:700; }"
        "QPushButton#discoverStartButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 18px; font-size:13px; font-weight:800; }"
        "QPushButton#discoverStartButton:hover { background:%accent2%; }"
        "QPushButton#discoverStartButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#discoverCard { background:%surface%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:12px; }"
        "QToolButton#discoverBackButton { background:%surface%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0; }"
        "QToolButton#discoverBackButton:hover { background:%yellow%; }"
        "QToolButton#discoverBackButton:pressed { background:%yellow%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
    );
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    setStyleSheet(style);

    if (auto* momentsCard = findChild<QFrame*>(QStringLiteral("discoverMomentsCard"))) {
        Theme::applyPaperShadow(momentsCard, 4, 4, 40);
    }
    if (auto* gameCard = findChild<QFrame*>(QStringLiteral("discoverGameCard"))) {
        Theme::applyPaperShadow(gameCard, 4, 4, 40);
    }
    if (auto* toolsCard = findChild<QFrame*>(QStringLiteral("discoverToolsCard"))) {
        Theme::applyPaperShadow(toolsCard, 4, 4, 40);
    }
    auto* backButton = findChild<QToolButton*>(QStringLiteral("discoverBackButton"));
    if (backButton) {
        backButton->setIcon(Theme::icon(Theme::Icon::Back, QColor(p.text), 18));
    }
    const QList<QLabel*> iconWraps = findChildren<QLabel*>(QStringLiteral("discoverIconWrap"));
    for (QLabel* iconWrap : iconWraps) {
        const auto glyph = static_cast<Theme::Icon>(iconWrap->property("glyph").toInt());
        const int px = iconWrap->width() >= 54 ? 30 : 26;
        iconWrap->setPixmap(Theme::iconPixmap(glyph, QColor(QStringLiteral("#2b2118")), px));
    }
    const QList<QPushButton*> startButtons = findChildren<QPushButton*>(QStringLiteral("discoverStartButton"));
    for (QPushButton* button : startButtons) {
        button->setIcon(Theme::icon(Theme::Icon::Play, QColor(QStringLiteral("#fffdf8")), 15));
    }
    if (auto* enterButton = findChild<QPushButton*>(QStringLiteral("momentsEnterButton"))) {
        enterButton->setIcon(Theme::icon(Theme::Icon::Moments, QColor(QStringLiteral("#fffdf8")), 15));
    }
    const QList<QLabel*> bulletLabels = findChildren<QLabel*>(QStringLiteral("gameBullet"));
    for (QLabel* bullet : bulletLabels) {
        bullet->setMinimumWidth(0);
    }
    const QList<QToolButton*> toolTiles = findChildren<QToolButton*>(QStringLiteral("toolTile"));
    for (QToolButton* tile : toolTiles) {
        const auto glyph = static_cast<Theme::Icon>(tile->property("glyph").toInt());
        tile->setIcon(Theme::icon(glyph, QColor(p.text), 22));
    }
}

bool DiscoverPage::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
        auto it = m_entries.find(obj);
        if (it != m_entries.end()) {
            const QString entry = it.value();
            if (entry == QStringLiteral("游戏")) {
                showGamesPage();
            } else if (entry == QStringLiteral("朋友圈")) {
                emit momentsRequested();
            } else {
                showPlaceholderDialog(entry);
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void DiscoverPage::showHomePage() {
    if (m_stack->currentIndex() == 0) {
        return;
    }
    m_stack->setCurrentIndex(0);
    refreshPreview();
    Theme::fadeInWidget(m_stack->currentWidget(), 140, 0.0);
}

void DiscoverPage::showGamesPage() {
    if (m_stack->currentIndex() == 1) {
        return;
    }
    m_stack->setCurrentIndex(1);
    Theme::fadeInWidget(m_stack->currentWidget(), 140, 0.0);
}

void DiscoverPage::showPlaceholderDialog(const QString& entry) {
    const Theme::Palette p = Theme::palette();
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QStringLiteral("%1 - 敬请期待").arg(entry));
    dialog->setWindowIcon(QIcon(QStringLiteral(":/assets/icons/chat.png")));
    applyPopupWindowFlags(*dialog);
    dialog->setFixedSize(340, 156);
    dialog->setStyleSheet(QString(
        "QDialog { background:%1; }"
        "QLabel { background:transparent; }"
        "QLabel#placeholderTitle { color:%2; font-size:16px; font-weight:800; }"
        "QLabel#placeholderBody { color:%3; font-size:13px; }"
        "QPushButton { background:%4; color:#fffdf8; border:2px solid %2; border-right:3px solid %2; border-bottom:3px solid %2; border-radius:10px; min-height:32px; min-width:84px; padding:0 16px; font-size:13px; font-weight:700; }"
    ).arg(p.surface, p.text, p.textSecondary, p.accent));

    auto* root = new QVBoxLayout(dialog);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(10);

    auto* titleLabel = new QLabel(entry, dialog);
    titleLabel->setObjectName(QStringLiteral("placeholderTitle"));
    root->addWidget(titleLabel);

    auto* bodyLabel = new QLabel(QStringLiteral("这个小工具还在手绘中，很快就能见面。"), dialog);
    bodyLabel->setObjectName(QStringLiteral("placeholderBody"));
    bodyLabel->setWordWrap(true);
    root->addWidget(bodyLabel);
    root->addStretch();

    auto* okButton = new QPushButton(QStringLiteral("知道了"), dialog);
    QObject::connect(okButton, &QPushButton::clicked, dialog, &QDialog::accept);
    root->addWidget(okButton, 0, Qt::AlignRight);

    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void DiscoverPage::openGame(const QString& fileName) {
    const QString path = resolveGamePath(fileName);
    if (path.isEmpty()) {
        showThemedInfo(this, QStringLiteral("游戏"), QStringLiteral("没有找到游戏文件：%1").arg(fileName));
        return;
    }

    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        showThemedInfo(this, QStringLiteral("游戏"), QStringLiteral("无法打开游戏文件。"));
    }
}
