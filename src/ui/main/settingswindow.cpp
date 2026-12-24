#include "settingswindow.h"

#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/dialoghelpers.h"
#include "../common/theme.h"

#include <QApplication>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QScrollArea>
#include <QSettings>
#include <QVBoxLayout>

namespace {

Theme::Icon menuIcon(const QString& key) {
    if (key == QStringLiteral("profile")) {
        return Theme::Icon::Person;
    }
    if (key == QStringLiteral("appearance")) {
        return Theme::Icon::Theme;
    }
    if (key == QStringLiteral("notification")) {
        return Theme::Icon::Chat;
    }
    if (key == QStringLiteral("privacy")) {
        return Theme::Icon::Switch;
    }
    if (key == QStringLiteral("shortcut")) {
        return Theme::Icon::Sliders;
    }
    return Theme::Icon::Info;
}

QFrame* makeSection(QWidget* parent, const QString& title, const QString& tag = QString()) {
    auto* box = new QFrame(parent);
    box->setObjectName(QStringLiteral("settingsSection"));
    box->setAttribute(Qt::WA_StyledBackground, true);
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(16, 13, 16, 14);
    layout->setSpacing(10);

    auto* headingRow = new QHBoxLayout();
    headingRow->setContentsMargins(0, 0, 0, 0);
    headingRow->setSpacing(8);
    auto* mark = new QFrame(box);
    mark->setObjectName(QStringLiteral("sectionMark"));
    mark->setFixedSize(10, 10);
    headingRow->addWidget(mark, 0, Qt::AlignVCenter);
    auto* heading = new QLabel(title, box);
    heading->setObjectName(QStringLiteral("sectionHeading"));
    headingRow->addWidget(heading);
    headingRow->addStretch();
    if (!tag.isEmpty()) {
        auto* tagLabel = new QLabel(tag, box);
        tagLabel->setObjectName(QStringLiteral("sectionTag"));
        headingRow->addWidget(tagLabel, 0, Qt::AlignVCenter);
    }
    layout->addLayout(headingRow);
    return box;
}

// 纵向字段：标题 + 说明 + 控件（适合输入框 / 下拉 / 选项组）
QWidget* buildField(const QString& title, const QString& hint, QWidget* control, QWidget* parent) {
    auto* field = new QWidget(parent);
    field->setObjectName(QStringLiteral("settingsRow"));
    auto* layout = new QVBoxLayout(field);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto* titleLabel = new QLabel(title, field);
    titleLabel->setObjectName(QStringLiteral("rowTitle"));
    layout->addWidget(titleLabel);

    if (!hint.isEmpty()) {
        auto* hintLabel = new QLabel(hint, field);
        hintLabel->setObjectName(QStringLiteral("rowHint"));
        hintLabel->setWordWrap(true);
        layout->addWidget(hintLabel);
    }

    layout->addWidget(control);
    return field;
}

// 横向开关行：左侧文案 + 右侧控件 + 底部分隔线
QWidget* buildToggleRow(const QString& title, const QString& hint, QWidget* control, QWidget* parent) {
    auto* row = new QWidget(parent);
    row->setObjectName(QStringLiteral("settingsRow"));
    auto* layout = new QVBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* top = new QHBoxLayout();
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(18);

    auto* textPanel = new QWidget(row);
    textPanel->setObjectName(QStringLiteral("settingsRowText"));
    auto* textLayout = new QVBoxLayout(textPanel);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(3);

    auto* titleLabel = new QLabel(title, textPanel);
    titleLabel->setObjectName(QStringLiteral("rowTitle"));
    textLayout->addWidget(titleLabel);

    auto* hintLabel = new QLabel(hint, textPanel);
    hintLabel->setObjectName(QStringLiteral("rowHint"));
    hintLabel->setWordWrap(true);
    textLayout->addWidget(hintLabel);

    top->addWidget(textPanel, 1);
    top->addWidget(control, 0, Qt::AlignRight | Qt::AlignVCenter);
    layout->addLayout(top);

    auto* divider = new QFrame(row);
    divider->setObjectName(QStringLiteral("rowDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    return row;
}

QPushButton* makePrimaryButton(const QString& text, QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setObjectName(QStringLiteral("settingsPrimaryButton"));
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QCheckBox* makeCheck(QWidget* parent) {
    auto* check = new QCheckBox(parent);
    check->setCursor(Qt::PointingHandCursor);
    return check;
}

QHBoxLayout* makeActionRow(QWidget* parent) {
    auto* actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(10);
    actionRow->addStretch();
    Q_UNUSED(parent)
    return actionRow;
}

void showSuccessDialog(QWidget* parent, const QString& title, const QString& text) {
    const Theme::Palette p = Theme::palette();
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    enableStandardDialogButtons(dialog);
    dialog.setFixedSize(360, 150);
    dialog.setStyleSheet(QString(
        "QDialog { background:%1; }"
        "QLabel#titleLabel { color:%2; font-size:16px; font-weight:600; background:transparent; }"
        "QLabel#bodyLabel { color:%3; font-size:13px; background:transparent; }"
        "QPushButton { background:%4; color:#fffdf8; border:2px solid %2; border-right:3px solid %2; border-bottom:3px solid %2; border-radius:10px; min-height:32px; min-width:84px; padding:0 16px; font-size:13px; font-weight:700; }"
    ).arg(p.surface, p.text, p.textSecondary, p.accent));

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(10);

    auto* titleLabel = new QLabel(title, &dialog);
    titleLabel->setObjectName(QStringLiteral("titleLabel"));
    root->addWidget(titleLabel);

    auto* bodyLabel = new QLabel(text, &dialog);
    bodyLabel->setObjectName(QStringLiteral("bodyLabel"));
    bodyLabel->setWordWrap(true);
    root->addWidget(bodyLabel);
    root->addStretch();

    auto* okButton = makePrimaryButton(QStringLiteral("知道了"), &dialog);
    QObject::connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    root->addWidget(okButton, 0, Qt::AlignRight);
    dialog.exec();
}

void showThemedWarning(QWidget* parent, const QString& title, const QString& text) {
    const Theme::Palette p = Theme::palette();
    QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::Ok, parent);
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

SettingsWindow::SettingsWindow(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, false);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(2, 4, 2, 8);
    root->setSpacing(14);

    // 左栏：个人名片 + 纵向设置导航
    auto* side = new QWidget(this);
    side->setObjectName(QStringLiteral("meSide"));
    side->setFixedWidth(292);
    auto* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(12);
    sideLayout->addWidget(buildProfileCard());
    sideLayout->addWidget(buildNavCard(), 1);
    root->addWidget(side, 0);

    // 右栏：限宽内容区
    auto* content = new QWidget(this);
    content->setObjectName(QStringLiteral("meContent"));
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    m_stack = new QStackedWidget(content);
    m_stack->setObjectName(QStringLiteral("settingsStack"));
    m_stack->addWidget(wrapScroll(createProfilePage()));
    m_stack->addWidget(wrapScroll(createAppearancePage()));
    m_stack->addWidget(wrapScroll(createNotificationPage()));
    m_stack->addWidget(wrapScroll(createPrivacyPage()));
    m_stack->addWidget(wrapScroll(createShortcutPage()));
    m_stack->addWidget(wrapScroll(createAboutPage()));
    contentLayout->addWidget(m_stack, 1);
    root->addWidget(content, 1);

    loadPreferences();
    reloadProfile();
    applyTheme();
    switchPage(QStringLiteral("profile"));
}

QFrame* SettingsWindow::buildProfileCard() {
    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("meProfileCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(0, 0, 0, 16);
    layout->setSpacing(0);

    auto* banner = new QFrame(card);
    banner->setObjectName(QStringLiteral("meProfileBanner"));
    banner->setFixedHeight(52);
    auto* bannerLayout = new QHBoxLayout(banner);
    bannerLayout->setContentsMargins(14, 0, 14, 0);
    bannerLayout->setSpacing(8);
    bannerLayout->addWidget(new Theme::PaperDots(banner), 0, Qt::AlignVCenter);
    bannerLayout->addStretch();
    auto* tag = new QLabel(QStringLiteral("MY CARD"), banner);
    tag->setObjectName(QStringLiteral("bannerTag"));
    bannerLayout->addWidget(tag, 0, Qt::AlignVCenter);
    layout->addWidget(banner);

    auto* body = new QVBoxLayout();
    body->setContentsMargins(16, 14, 16, 0);
    body->setSpacing(10);

    auto* headRow = new QHBoxLayout();
    headRow->setContentsMargins(0, 0, 0, 0);
    headRow->setSpacing(12);
    m_profileAvatar = new QLabel(card);
    m_profileAvatar->setAlignment(Qt::AlignCenter);
    m_profileAvatar->setFixedSize(64, 64);
    headRow->addWidget(m_profileAvatar, 0, Qt::AlignTop);

    auto* infoColumn = new QVBoxLayout();
    infoColumn->setContentsMargins(0, 0, 0, 0);
    infoColumn->setSpacing(4);
    m_profileName = new QLabel(card);
    m_profileName->setObjectName(QStringLiteral("profileName"));
    infoColumn->addWidget(m_profileName);

    auto* statusRow = new QHBoxLayout();
    statusRow->setContentsMargins(0, 0, 0, 0);
    statusRow->setSpacing(6);
    m_profileStatus = new QLabel(QStringLiteral("在线"), card);
    m_profileStatus->setObjectName(QStringLiteral("profileStatus"));
    m_profileStatus->setAlignment(Qt::AlignCenter);
    m_profileStatus->setFixedHeight(22);
    statusRow->addWidget(m_profileStatus, 0, Qt::AlignLeft);
    statusRow->addStretch();
    infoColumn->addLayout(statusRow);

    m_profileAccount = new QLabel(card);
    m_profileAccount->setObjectName(QStringLiteral("profileSub"));
    infoColumn->addWidget(m_profileAccount);
    headRow->addLayout(infoColumn, 1);
    body->addLayout(headRow);

    m_profileSignature = new QLabel(card);
    m_profileSignature->setObjectName(QStringLiteral("profileSignature"));
    m_profileSignature->setWordWrap(true);
    body->addWidget(m_profileSignature);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->setSpacing(8);
    m_switchAccountButton = new QPushButton(QStringLiteral("切换账号"), card);
    m_switchAccountButton->setObjectName(QStringLiteral("subtleButton"));
    m_switchAccountButton->setCursor(Qt::PointingHandCursor);
    m_switchAccountButton->setFixedHeight(34);
    m_switchAccountButton->setIconSize(QSize(15, 15));
    buttonRow->addWidget(m_switchAccountButton, 1);

    m_logoutButton = new QPushButton(QStringLiteral("退出登录"), card);
    m_logoutButton->setObjectName(QStringLiteral("dangerButton"));
    m_logoutButton->setCursor(Qt::PointingHandCursor);
    m_logoutButton->setFixedHeight(34);
    m_logoutButton->setIconSize(QSize(15, 15));
    buttonRow->addWidget(m_logoutButton, 1);
    body->addLayout(buttonRow);

    layout->addLayout(body);

    connect(m_switchAccountButton, &QPushButton::clicked, this, &SettingsWindow::switchAccountRequested);
    connect(m_logoutButton, &QPushButton::clicked, this, &SettingsWindow::logoutRequested);

    m_profileCard = card;
    return card;
}

QFrame* SettingsWindow::buildNavCard() {
    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("settingsNavCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(6);

    auto* head = new QHBoxLayout();
    head->setContentsMargins(2, 0, 2, 4);
    head->setSpacing(8);
    head->addWidget(new Theme::PaperDots(card), 0, Qt::AlignVCenter);
    auto* heading = new QLabel(QStringLiteral("偏好设置"), card);
    heading->setObjectName(QStringLiteral("navHeading"));
    head->addWidget(heading);
    head->addStretch();
    layout->addLayout(head);

    const QList<QPair<QString, QString>> menus = {
        {QStringLiteral("profile"), QStringLiteral("个人资料")},
        {QStringLiteral("appearance"), QStringLiteral("界面外观")},
        {QStringLiteral("notification"), QStringLiteral("消息通知")},
        {QStringLiteral("privacy"), QStringLiteral("隐私与连接")},
        {QStringLiteral("shortcut"), QStringLiteral("快捷键")},
        {QStringLiteral("about"), QStringLiteral("关于 HChat")}
    };

    for (const auto& menu : menus) {
        auto* item = new QPushButton(menu.second, card);
        item->setObjectName(QStringLiteral("settingsMenuButton"));
        item->setCheckable(true);
        item->setAutoExclusive(true);
        item->setCursor(Qt::PointingHandCursor);
        item->setIconSize(QSize(17, 17));
        item->setFixedHeight(38);
        connect(item, &QPushButton::clicked, this, [this, key = menu.first]() { switchPage(key); });
        m_menuButtons.insert(menu.first, item);
        layout->addWidget(item);
    }

    auto* version = new QLabel(QStringLiteral("HChat 2.0 · 纸感手绘版"), card);
    version->setObjectName(QStringLiteral("settingsVersion"));
    version->setAlignment(Qt::AlignRight);
    layout->addStretch(1);
    layout->addWidget(version);

    m_navCard = card;
    return card;
}

QWidget* SettingsWindow::wrapScroll(QWidget* page) {
    page->setObjectName(QStringLiteral("settingsPage"));
    page->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("settingsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);

    auto* host = new QWidget(scroll);
    host->setObjectName(QStringLiteral("settingsHost"));
    auto* hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(2, 2, 10, 10);
    hostLayout->setSpacing(0);
    hostLayout->addWidget(page, 1);
    scroll->setWidget(host);
    return scroll;
}

void SettingsWindow::reloadPreferences() {
    loadPreferences();
}

void SettingsWindow::updateProfileSummary() {
    if (!m_profileAvatar || !m_profileName || !m_profileAccount) {
        return;
    }

    const QString username = NetworkClient::instance().username();
    const QString displayName = Theme::displayName(NetworkClient::instance().nickname(), username);
    const QString seed = username.isEmpty() ? displayName : username;
    const QString initial = displayName.isEmpty() ? QStringLiteral("我") : displayName.left(1).toUpper();

    m_profileAvatar->setText(initial);
    m_profileAvatar->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("me") : seed, 64, 24));
    m_profileName->setText(displayName.isEmpty() ? QStringLiteral("当前用户") : displayName);
    m_profileAccount->setText(username.isEmpty() ? QStringLiteral("未登录") : QStringLiteral("@%1").arg(username));
    if (m_profileSignature) {
        m_profileSignature->setText(m_signatureText.trimmed().isEmpty()
            ? QStringLiteral("还没有签名，去「个人资料」写一句吧。")
            : m_signatureText.trimmed());
    }
    const QString shownStudio = displayName.isEmpty() ? QStringLiteral("当前用户") : displayName;
    const QString shownSignature = m_signatureText.trimmed().isEmpty()
        ? QStringLiteral("还没有签名，写一句介绍自己吧。")
        : m_signatureText.trimmed();
    if (m_previewAvatar) {
        m_previewAvatar->setText(initial);
        m_previewAvatar->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("me") : seed, 56, 20));
    }
    if (m_previewName) {
        m_previewName->setText(shownStudio);
    }
    if (m_previewAccount) {
        m_previewAccount->setText(username.isEmpty() ? QStringLiteral("未登录") : QStringLiteral("@%1").arg(username));
    }
    if (m_previewSignature) {
        m_previewSignature->setText(shownSignature);
    }
}

void SettingsWindow::reloadProfile() {
    if (!m_usernameEdit || !m_nicknameEdit || !m_signatureEdit) {
        return;
    }

    if (!NetworkClient::instance().isLoggedIn()) {
        m_usernameEdit->setText(NetworkClient::instance().username());
        m_nicknameEdit->setText(NetworkClient::instance().nickname());
        m_signatureEdit->clear();
        m_signatureText.clear();
        updateProfileSummary();
        return;
    }

    NetworkClient::instance().get("/api/profile", [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }

        const QJsonObject data = response.value("data").toObject();
        const QString username = data.value("username").toString();
        const QString nickname = data.value("nickname").toString();
        const QString signature = data.value("signature").toString();

        m_usernameEdit->setText(username);
        m_nicknameEdit->setText(nickname);
        m_signatureEdit->setPlainText(signature);
        m_signatureText = signature;
        NetworkClient::instance().setUsername(username);
        NetworkClient::instance().setNickname(nickname);
        updateProfileSummary();
        emit profileUpdated();
    });
}

void SettingsWindow::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#meSide, #meContent, #settingsHost, #settingsPage, #settingsRow, #settingsRowText { background:transparent; border:none; }"
        "#meProfileCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#meProfileBanner { background:%yellow%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:11px; border-top-right-radius:11px; }"
        "QLabel#bannerTag { color:#2b2118; font-size:11px; font-weight:800; background:transparent; }"
        "QLabel#profileName { color:%ink%; font-size:19px; font-weight:800; background:transparent; }"
        "QLabel#profileStatus { color:#2b2118; background:%yellow%; border:2px solid #2b2118; border-radius:10px; padding:1px 8px; font-size:11px; font-weight:700; }"
        "QLabel#profileSub { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QLabel#profileSignature { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QLabel#previewName { color:%ink%; font-size:17px; font-weight:800; background:transparent; }"
        "QLabel#previewAccount { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QLabel#previewSignature { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QLabel#previewHint { color:%textMuted%; font-size:11px; background:transparent; }"
        "QPushButton#subtleButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 10px; font-size:12px; font-weight:700; }"
        "QPushButton#subtleButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#subtleButton:pressed { border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#dangerButton { background:%surface%; color:%danger%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 10px; font-size:12px; font-weight:700; }"
        "QPushButton#dangerButton:hover { background:%danger%; color:#fffdf8; }"
        "QPushButton#dangerButton:pressed { background:%danger%; color:#fffdf8; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#settingsNavCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QLabel#navHeading { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#settingsVersion { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QPushButton#settingsMenuButton { background:transparent; color:%textSecondary%; border:2px solid transparent; border-radius:10px; padding:0 10px; font-size:13px; font-weight:700; text-align:left; }"
        "QPushButton#settingsMenuButton:hover { color:%ink%; background:%surfaceHover%; border:2px solid %hairline%; }"
        "QPushButton#settingsMenuButton:checked { color:#2b2118; background:%yellow%; border:2px solid #2b2118; border-right:3px solid #2b2118; border-bottom:3px solid #2b2118; }"
        "QPushButton#settingsMenuButton:pressed { color:#2b2118; background:%yellow%; border:2px solid #2b2118; }"
        "QStackedWidget#settingsStack { background:transparent; }"
        "QScrollArea#settingsScroll { background:transparent; border:none; }"
        "QScrollArea#settingsScroll > QWidget > QWidget { background:transparent; }"
        "QLabel#settingsPageTitle { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "QLabel#settingsPageSubtitle { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QFrame#settingsSection { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QFrame#settingsPreviewCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QFrame#notifyPreviewToast { background:%surfaceAlt%; border:1.5px solid %ink%; border-radius:12px; }"
        "QLabel#notifyPreviewName { color:%ink%; font-size:13px; font-weight:800; background:transparent; }"
        "QLabel#notifyPreviewTime { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QLabel#notifyPreviewText { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QFrame#highlightTile { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:11px; }"
        "QLabel#highlightTitle { color:%ink%; font-size:13px; font-weight:800; background:transparent; }"
        "QLabel#highlightDesc { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QFrame#sectionMark { background:%yellow%; border:2px solid %ink%; border-radius:3px; }"
        "QLabel#sectionHeading { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#sectionTag { color:%textMuted%; font-size:10px; font-weight:800; background:transparent; }"
        "QLabel#rowTitle { color:%ink%; font-size:13px; font-weight:700; background:transparent; }"
        "QLabel#rowHint { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QFrame#rowDivider { background:%hairline%; border:none; }"
        "QLabel#infoLabel { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QLabel#kbdLabel { color:%ink%; background:%surfaceAlt%; border:2px solid %ink%; border-radius:8px; padding:2px 8px; font-size:11px; font-weight:700; }"
        "QLabel#aboutBadge { background:%yellow%; border:2px solid %ink%; border-radius:12px; }"
        "QLineEdit, QPlainTextEdit { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:10px; font-size:13px; padding:8px 10px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QLineEdit { min-height:20px; }"
        "QLineEdit:focus, QPlainTextEdit:focus { border:2px solid %accent%; }"
        "QComboBox { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:10px; min-height:32px; min-width:180px; padding:0 10px; font-size:13px; font-weight:600; }"
        "QComboBox:focus { border:2px solid %accent%; }"
        "QComboBox QAbstractItemView { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:8px; outline:none; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QCheckBox { color:%ink%; font-size:13px; }"
        "QPushButton#settingsPrimaryButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; min-height:34px; padding:0 18px; font-size:13px; font-weight:700; }"
        "QPushButton#settingsPrimaryButton:hover { background:%accent2%; }"
        "QPushButton#settingsPrimaryButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#settingsPrimaryButton:disabled { background:%surfaceAlt%; color:%textMuted%; border:2px solid %hairline%; }"
        "QPushButton#settingsSecondaryButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; min-height:34px; padding:0 16px; font-size:13px; font-weight:700; }"
        "QPushButton#settingsSecondaryButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#settingsSecondaryButton:pressed { background:%yellow%; color:#2b2118; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
    );
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%danger%"), p.danger);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    setStyleSheet(style);

    const QList<QFrame*> sections = findChildren<QFrame*>(QStringLiteral("settingsSection"));
    for (QFrame* section : sections) {
        Theme::applyPaperShadow(section, 4, 4, 40);
    }
    if (m_profileCard) {
        Theme::applyPaperShadow(m_profileCard, 4, 4, 40);
    }
    if (m_navCard) {
        Theme::applyPaperShadow(m_navCard, 4, 4, 40);
    }

    if (m_switchAccountButton) {
        m_switchAccountButton->setIcon(Theme::icon(Theme::Icon::Switch, QColor(p.text), 15));
    }
    if (m_logoutButton) {
        m_logoutButton->setIcon(Theme::icon(Theme::Icon::Logout, QColor(p.danger), 15));
    }

    for (QPushButton* button : findChildren<QPushButton*>(QStringLiteral("settingsPrimaryButton"))) {
        button->setIcon(Theme::icon(Theme::Icon::Check, QColor(QStringLiteral("#fffdf8")), 15));
        button->setIconSize(QSize(15, 15));
    }
    if (m_resetAppearanceButton) {
        m_resetAppearanceButton->setIcon(Theme::icon(Theme::Icon::Refresh, QColor(p.text), 14));
        m_resetAppearanceButton->setIconSize(QSize(14, 14));
    }
    for (auto it = m_colorButtons.begin(); it != m_colorButtons.end(); ++it) {
        it.value()->setStyleSheet(QStringLiteral(
            "QPushButton { background:%1; color:%2; border:2px solid %3; border-radius:12px; padding:0 12px; font-size:12px; font-weight:700; }"
            "QPushButton:hover { border:2px solid %4; }"
            "QPushButton:checked { color:#2b2118; background:%5; border:2px solid #2b2118; border-right:3px solid #2b2118; border-bottom:3px solid #2b2118; }"
            "QPushButton:pressed { color:#2b2118; background:%5; border:2px solid #2b2118; }")
            .arg(p.surface, p.text, p.hairline, p.text, p.yellow));
    }
    for (QComboBox* combo : findChildren<QComboBox*>()) {
        QPalette pal = combo->palette();
        pal.setColor(QPalette::Text, QColor(p.text));
        pal.setColor(QPalette::ButtonText, QColor(p.text));
        combo->setPalette(pal);
    }
    for (QLabel* badge : findChildren<QLabel*>(QStringLiteral("aboutBadge"))) {
        badge->setPixmap(Theme::iconPixmap(Theme::Icon::Chat, QColor(QStringLiteral("#2b2118")), 30));
    }

    refreshMenuIcons();
    updateProfileSummary();
}

QWidget* SettingsWindow::createProfilePage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("个人资料"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("更新你的公开资料，保存后会同步到服务器"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* section = makeSection(page, QStringLiteral("账号信息"), QStringLiteral("PROFILE"));
    auto* sectionLayout = qobject_cast<QVBoxLayout*>(section->layout());

    m_usernameEdit = new QLineEdit(NetworkClient::instance().username(), section);
    m_usernameEdit->setPlaceholderText(QStringLiteral("登录用户名"));
    m_nicknameEdit = new QLineEdit(NetworkClient::instance().nickname(), section);
    m_nicknameEdit->setPlaceholderText(QStringLiteral("展示给好友的昵称"));
    m_signatureEdit = new QPlainTextEdit(section);
    m_signatureEdit->setPlaceholderText(QStringLiteral("写一点个性签名…"));
    m_signatureEdit->setFixedHeight(72);

    auto* fieldRow = new QHBoxLayout();
    fieldRow->setContentsMargins(0, 0, 0, 0);
    fieldRow->setSpacing(16);
    fieldRow->addWidget(buildField(QStringLiteral("登录用户名"), QStringLiteral("用于登录，也会同步到服务器。"), m_usernameEdit, section), 1);
    fieldRow->addWidget(buildField(QStringLiteral("显示昵称"), QStringLiteral("主界面、会话列表和好友列表中展示的名字。"), m_nicknameEdit, section), 1);
    sectionLayout->addLayout(fieldRow);
    sectionLayout->addWidget(buildField(QStringLiteral("个性签名"), QStringLiteral("展示在好友资料卡与朋友圈名片中，最多 255 个字符。"), m_signatureEdit, section));

    m_profileSaveButton = makePrimaryButton(QStringLiteral("保存资料"), section);
    auto* actionRow = makeActionRow(section);
    actionRow->addWidget(m_profileSaveButton);
    sectionLayout->addLayout(actionRow);
    connect(m_profileSaveButton, &QPushButton::clicked, this, &SettingsWindow::saveProfile);
    layout->addWidget(section);

    auto* preview = makeSection(page, QStringLiteral("好友看到的名片"), QStringLiteral("PREVIEW"));
    auto* previewLayout = qobject_cast<QVBoxLayout*>(preview->layout());
    auto* previewRow = new QHBoxLayout();
    previewRow->setContentsMargins(0, 0, 0, 0);
    previewRow->setSpacing(16);
    m_previewAvatar = new QLabel(preview);
    m_previewAvatar->setAlignment(Qt::AlignCenter);
    m_previewAvatar->setFixedSize(56, 56);
    previewRow->addWidget(m_previewAvatar, 0, Qt::AlignTop);

    auto* previewInfo = new QVBoxLayout();
    previewInfo->setContentsMargins(0, 0, 0, 0);
    previewInfo->setSpacing(4);
    auto* previewNameRow = new QHBoxLayout();
    previewNameRow->setContentsMargins(0, 0, 0, 0);
    previewNameRow->setSpacing(8);
    m_previewName = new QLabel(preview);
    m_previewName->setObjectName(QStringLiteral("previewName"));
    previewNameRow->addWidget(m_previewName, 0, Qt::AlignVCenter);
    auto* previewStatus = new QLabel(QStringLiteral("在线"), preview);
    previewStatus->setObjectName(QStringLiteral("profileStatus"));
    previewStatus->setAlignment(Qt::AlignCenter);
    previewStatus->setFixedHeight(22);
    previewNameRow->addWidget(previewStatus, 0, Qt::AlignVCenter);
    previewNameRow->addStretch();
    previewInfo->addLayout(previewNameRow);
    m_previewAccount = new QLabel(preview);
    m_previewAccount->setObjectName(QStringLiteral("previewAccount"));
    previewInfo->addWidget(m_previewAccount);
    m_previewSignature = new QLabel(preview);
    m_previewSignature->setObjectName(QStringLiteral("previewSignature"));
    m_previewSignature->setWordWrap(true);
    m_previewSignature->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    previewInfo->addWidget(m_previewSignature);
    previewRow->addLayout(previewInfo, 1);

    auto* previewHint = new QLabel(QStringLiteral("保存资料后，好友在联系人页看到的就是这张名片。"), preview);
    previewHint->setObjectName(QStringLiteral("previewHint"));
    previewHint->setWordWrap(true);
    previewHint->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    previewHint->setFixedWidth(320);
    previewRow->addWidget(previewHint, 0, Qt::AlignVCenter);
    previewLayout->addLayout(previewRow);
    layout->addWidget(preview);

    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::createAppearancePage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("界面外观"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("选择喜欢的主题模式、强调色和字体，应用后即时生效"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* theme = makeSection(page, QStringLiteral("主题模式"), QStringLiteral("THEME"));
    auto* themeLayout = qobject_cast<QVBoxLayout*>(theme->layout());
    m_darkModeCheck = makeCheck(theme);
    m_followSystemCheck = makeCheck(theme);
    themeLayout->addWidget(buildToggleRow(QStringLiteral("深色模式"), QStringLiteral("使用深色界面风格，适合夜间或低光环境。"), m_darkModeCheck, theme));
    themeLayout->addWidget(buildToggleRow(QStringLiteral("跟随系统"), QStringLiteral("开启后根据操作系统的深色 / 浅色设置自动切换。"), m_followSystemCheck, theme));
    connect(m_followSystemCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_darkModeCheck) {
            m_darkModeCheck->setEnabled(!checked);
        }
    });
    layout->addWidget(theme);

    auto* appearance = makeSection(page, QStringLiteral("强调色与字体"), QStringLiteral("STYLE"));
    auto* appearanceLayout = qobject_cast<QVBoxLayout*>(appearance->layout());

    auto* accentRow = new QWidget(appearance);
    accentRow->setObjectName(QStringLiteral("settingsRow"));
    auto* accentRowLayout = new QHBoxLayout(accentRow);
    accentRowLayout->setContentsMargins(0, 0, 0, 0);
    accentRowLayout->setSpacing(8);
    const QList<QPair<QString, QColor>> accents = {
        {QStringLiteral("柿子橙"), QColor(0xeb, 0x68, 0x34)},
        {QStringLiteral("番茄红"), QColor(0xe5, 0x38, 0x3b)},
        {QStringLiteral("草绿"), QColor(0x4f, 0x9e, 0x58)},
        {QStringLiteral("湖水蓝"), QColor(0x4b, 0x8f, 0xa8)}
    };
    for (const auto& entry : accents) {
        auto* chip = new QPushButton(entry.first, accentRow);
        chip->setObjectName(QStringLiteral("accentChip"));
        chip->setCheckable(true);
        chip->setAutoExclusive(true);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setIcon(QIcon(Theme::dotPixmap(entry.second, 14)));
        chip->setIconSize(QSize(14, 14));
        chip->setFixedHeight(34);
        connect(chip, &QPushButton::clicked, this, [this, name = entry.first]() {
            m_selectedAccent = name;
        });
        m_colorButtons.insert(entry.first, chip);
        accentRowLayout->addWidget(chip);
    }
    accentRowLayout->addStretch();

    m_fontCombo = new QComboBox(appearance);
    m_fontCombo->addItems({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Microsoft YaHei"), QStringLiteral("PingFang SC")});
    appearanceLayout->addWidget(buildField(QStringLiteral("主题强调色"), QStringLiteral("作用于按钮、选中状态、气泡和图标高亮。"), accentRow, appearance));
    appearanceLayout->addWidget(buildField(QStringLiteral("界面字体"), QStringLiteral("应用到整个客户端，下次启动仍然保持。"), m_fontCombo, appearance));

    auto* actionRow = makeActionRow(appearance);
    m_resetAppearanceButton = new QPushButton(QStringLiteral("恢复默认"), appearance);
    m_resetAppearanceButton->setObjectName(QStringLiteral("settingsSecondaryButton"));
    m_resetAppearanceButton->setCursor(Qt::PointingHandCursor);
    m_resetAppearanceButton->setFixedHeight(34);
    actionRow->addWidget(m_resetAppearanceButton);
    m_appearanceSaveButton = makePrimaryButton(QStringLiteral("应用外观"), appearance);
    m_appearanceSaveButton->setFixedHeight(34);
    actionRow->addWidget(m_appearanceSaveButton);
    appearanceLayout->addLayout(actionRow);

    connect(m_appearanceSaveButton, &QPushButton::clicked, this, [this]() {
        const bool followSystem = m_followSystemCheck->isChecked();
        const bool darkMode = m_darkModeCheck->isChecked();
        AppSettings::setAppearanceFontFamily(m_fontCombo->currentText());
        AppSettings::setAppearanceAccent(m_selectedAccent);
        AppSettings::setAppearanceFollowSystem(followSystem);
        AppSettings::setAppearanceLightMode(!darkMode);
        AppSettings::applyAppearance(*qApp);
        applyTheme();
        emit appearanceApplied();
        const QString modeText = followSystem ? QStringLiteral("跟随系统") : (darkMode ? QStringLiteral("深色模式") : QStringLiteral("浅色模式"));
        showSuccessDialog(this, QStringLiteral("外观已更新"),
            QStringLiteral("已切换为「%1」模式，强调色「%2」，字体「%3」。").arg(modeText, m_selectedAccent, m_fontCombo->currentText()));
    });

    connect(m_resetAppearanceButton, &QPushButton::clicked, this, [this]() {
        m_selectedAccent = QStringLiteral("柿子橙");
        if (m_colorButtons.contains(m_selectedAccent)) {
            m_colorButtons.value(m_selectedAccent)->setChecked(true);
        }
        if (m_fontCombo) {
            m_fontCombo->setCurrentText(QStringLiteral("Microsoft YaHei UI"));
        }
        if (m_followSystemCheck) {
            m_followSystemCheck->setChecked(false);
        }
        if (m_darkModeCheck) {
            m_darkModeCheck->setChecked(false);
        }
        AppSettings::setAppearanceFontFamily(QStringLiteral("Microsoft YaHei UI"));
        AppSettings::setAppearanceAccent(m_selectedAccent);
        AppSettings::setAppearanceFollowSystem(false);
        AppSettings::setAppearanceLightMode(true);
        AppSettings::applyAppearance(*qApp);
        applyTheme();
        emit appearanceApplied();
        Theme::showToast(this, QStringLiteral("已恢复默认外观"));
    });

    layout->addWidget(appearance);
    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::createNotificationPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("消息通知"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("控制收到新消息时的提醒方式"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* section = makeSection(page, QStringLiteral("通知偏好"), QStringLiteral("NOTIFY"));
    auto* sectionLayout = qobject_cast<QVBoxLayout*>(section->layout());
    m_soundCheck = makeCheck(section);
    m_popupCheck = makeCheck(section);
    m_flashCheck = makeCheck(section);
    sectionLayout->addWidget(buildToggleRow(QStringLiteral("消息提示音"), QStringLiteral("收到新消息时播放系统提示音。"), m_soundCheck, section));
    sectionLayout->addWidget(buildToggleRow(QStringLiteral("桌面弹窗"), QStringLiteral("窗口不在前台时，通过系统托盘弹出消息通知。"), m_popupCheck, section));
    sectionLayout->addWidget(buildToggleRow(QStringLiteral("任务栏闪烁"), QStringLiteral("窗口不在前台时闪烁任务栏图标提醒。"), m_flashCheck, section));

    auto* save = makePrimaryButton(QStringLiteral("保存通知设置"), section);
    auto* actionRow = makeActionRow(section);
    actionRow->addWidget(save);
    sectionLayout->addLayout(actionRow);
    connect(save, &QPushButton::clicked, this, [this]() {
        QSettings settings("hchat", "hchat");
        settings.setValue("notification/sound", m_soundCheck->isChecked());
        settings.setValue("notification/popup", m_popupCheck->isChecked());
        settings.setValue("notification/flash", m_flashCheck->isChecked());
        showSuccessDialog(this, QStringLiteral("已保存"), QStringLiteral("通知设置已保存并立即生效。"));
    });

    layout->addWidget(section);

    auto* preview = new QFrame(page);
    preview->setObjectName(QStringLiteral("settingsPreviewCard"));
    preview->setAttribute(Qt::WA_StyledBackground, true);
    auto* previewLayout = new QVBoxLayout(preview);
    previewLayout->setContentsMargins(16, 14, 16, 16);
    previewLayout->setSpacing(10);
    auto* previewHead = new QHBoxLayout();
    previewHead->setContentsMargins(0, 0, 0, 0);
    previewHead->setSpacing(8);
    auto* previewMark = new QFrame(preview);
    previewMark->setObjectName(QStringLiteral("sectionMark"));
    previewMark->setFixedSize(10, 10);
    previewHead->addWidget(previewMark, 0, Qt::AlignVCenter);
    auto* previewTitle = new QLabel(QStringLiteral("通知预览"), preview);
    previewTitle->setObjectName(QStringLiteral("sectionHeading"));
    previewHead->addWidget(previewTitle);
    previewHead->addStretch();
    auto* previewTag = new QLabel(QStringLiteral("DESKTOP TOAST"), preview);
    previewTag->setObjectName(QStringLiteral("sectionTag"));
    previewHead->addWidget(previewTag, 0, Qt::AlignVCenter);
    previewLayout->addLayout(previewHead);

    auto* toastFrame = new QFrame(preview);
    toastFrame->setObjectName(QStringLiteral("notifyPreviewToast"));
    toastFrame->setAttribute(Qt::WA_StyledBackground, true);
    auto* toastLayout = new QHBoxLayout(toastFrame);
    toastLayout->setContentsMargins(14, 10, 14, 10);
    toastLayout->setSpacing(12);
    auto* toastAvatar = new QLabel(QStringLiteral("林"), toastFrame);
    toastAvatar->setAlignment(Qt::AlignCenter);
    toastAvatar->setFixedSize(38, 38);
    toastAvatar->setStyleSheet(Theme::avatarStyle(QStringLiteral("linxi"), 38, 14));
    toastLayout->addWidget(toastAvatar);
    auto* toastColumn = new QVBoxLayout();
    toastColumn->setContentsMargins(0, 0, 0, 0);
    toastColumn->setSpacing(2);
    auto* toastTop = new QHBoxLayout();
    toastTop->setContentsMargins(0, 0, 0, 0);
    toastTop->setSpacing(8);
    auto* toastName = new QLabel(QStringLiteral("林溪"), toastFrame);
    toastName->setObjectName(QStringLiteral("notifyPreviewName"));
    toastTop->addWidget(toastName);
    toastTop->addStretch();
    auto* toastTime = new QLabel(QStringLiteral("刚刚"), toastFrame);
    toastTime->setObjectName(QStringLiteral("notifyPreviewTime"));
    toastTop->addWidget(toastTime);
    toastColumn->addLayout(toastTop);
    auto* toastText = new QLabel(QStringLiteral("在吗？来一局飞机大战？"), toastFrame);
    toastText->setObjectName(QStringLiteral("notifyPreviewText"));
    toastText->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    toastColumn->addWidget(toastText);
    toastLayout->addLayout(toastColumn, 1);
    previewLayout->addWidget(toastFrame);
    layout->addWidget(preview);
    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::createPrivacyPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("隐私与连接"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("配置后端服务地址与登录状态保存方式"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* section = makeSection(page, QStringLiteral("会话与连接"), QStringLiteral("CONNECT"));
    auto* sectionLayout = qobject_cast<QVBoxLayout*>(section->layout());
    m_serverEdit = new QLineEdit(NetworkClient::instance().baseUrl(), section);
    m_serverEdit->setPlaceholderText(QStringLiteral("http://127.0.0.1:9600"));
    m_rememberCheck = makeCheck(section);
    sectionLayout->addWidget(buildField(QStringLiteral("后端地址"), QStringLiteral("客户端连接的 HTTP 服务地址，修改后立即重连。"), m_serverEdit, section));
    sectionLayout->addWidget(buildToggleRow(QStringLiteral("记住登录状态"), QStringLiteral("开启后下次启动自动恢复当前登录，关闭后退出登录会清除本地会话。"), m_rememberCheck, section));

    auto* save = makePrimaryButton(QStringLiteral("保存连接设置"), section);
    auto* actionRow = makeActionRow(section);
    actionRow->addWidget(save);
    sectionLayout->addLayout(actionRow);
    connect(save, &QPushButton::clicked, this, [this]() {
        const QString baseUrl = m_serverEdit->text().trimmed();
        AppSettings::setBaseUrl(baseUrl);
        AppSettings::setRememberSessionEnabled(m_rememberCheck->isChecked());
        NetworkClient::instance().setBaseUrl(baseUrl);
        showSuccessDialog(this, QStringLiteral("已保存"), QStringLiteral("连接设置已保存。"));
    });

    layout->addWidget(section);

    auto* noteSection = makeSection(page, QStringLiteral("隐私说明"), QStringLiteral("PRIVACY"));
    auto* noteLayout = qobject_cast<QVBoxLayout*>(noteSection->layout());
    const QStringList privacyNotes = {
        QStringLiteral("· 聊天记录和朋友圈内容保存在你连接的后端服务中，不会上传到其他位置。"),
        QStringLiteral("· 关闭「记住登录状态」后，退出登录会清除本机保存的会话信息。"),
        QStringLiteral("· 修改后端地址后会立即重连，请确认地址由你信任的服务提供。"),
        QStringLiteral("· 好友申请、删除好友等操作会实时同步给对方。")
    };
    for (const QString& note : privacyNotes) {
        auto* noteLabel = new QLabel(note, noteSection);
        noteLabel->setObjectName(QStringLiteral("infoLabel"));
        noteLabel->setWordWrap(true);
        noteLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        noteLayout->addWidget(noteLabel);
    }
    layout->addWidget(noteSection);
    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::createShortcutPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("快捷键"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("常用操作快捷键一览"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* section = makeSection(page, QStringLiteral("聊天与导航"), QStringLiteral("KEYS"));
    auto* sectionLayout = qobject_cast<QVBoxLayout*>(section->layout());
    const QList<QPair<QString, QString>> shortcuts = {
        {QStringLiteral("Enter"), QStringLiteral("发送当前消息")},
        {QStringLiteral("Shift + Enter"), QStringLiteral("在输入框中换行")},
        {QStringLiteral("Ctrl + F"), QStringLiteral("回到聊天页并聚焦会话搜索框")},
        {QStringLiteral("右键消息"), QStringLiteral("打开消息菜单（复制 / 回复 / 转发 / 撤回）")},
        {QStringLiteral("消息旁 ···"), QStringLiteral("快速打开消息操作菜单")}
    };
    for (const auto& pair : shortcuts) {
        auto* row = new QWidget(section);
        row->setObjectName(QStringLiteral("settingsRow"));
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(12);
        auto* key = new QLabel(pair.first, row);
        key->setObjectName(QStringLiteral("kbdLabel"));
        rowLayout->addWidget(key, 0, Qt::AlignLeft);
        auto* desc = new QLabel(pair.second, row);
        desc->setObjectName(QStringLiteral("infoLabel"));
        rowLayout->addWidget(desc, 1);
        sectionLayout->addWidget(row);
    }

    layout->addWidget(section);

    auto* tipsSection = makeSection(page, QStringLiteral("效率小技巧"), QStringLiteral("TIPS"));
    auto* tipsSectionLayout = qobject_cast<QVBoxLayout*>(tipsSection->layout());
    const QStringList usageTips = {
        QStringLiteral("· 会话列表右上角的「＋」可以直接打开添加好友。"),
        QStringLiteral("· 在联系人页的搜索框里，按昵称、账号或个性签名都能找到好友。"),
        QStringLiteral("· 点击右上角的月亮按钮，可以一键切换深色 / 浅色模式。"),
        QStringLiteral("· 在「发现」里可以进入朋友圈和飞机大战，工作间隙放松一下。")
    };
    for (const QString& tip : usageTips) {
        auto* tipLabel = new QLabel(tip, tipsSection);
        tipLabel->setObjectName(QStringLiteral("infoLabel"));
        tipLabel->setWordWrap(true);
        tipLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        tipsSectionLayout->addWidget(tipLabel);
    }
    layout->addWidget(tipsSection);
    layout->addStretch(1);
    return page;
}

QWidget* SettingsWindow::createAboutPage() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 10);
    layout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("关于 HChat"), page);
    title->setObjectName(QStringLiteral("settingsPageTitle"));
    layout->addWidget(title);
    auto* subtitle = new QLabel(QStringLiteral("轻量级桌面即时通讯客户端"), page);
    subtitle->setObjectName(QStringLiteral("settingsPageSubtitle"));
    layout->addWidget(subtitle);
    layout->addSpacing(2);
    layout->addStretch(1);

    auto* section = makeSection(page, QStringLiteral("产品信息"), QStringLiteral("ABOUT"));
    auto* sectionLayout = qobject_cast<QVBoxLayout*>(section->layout());

    auto* headRow = new QHBoxLayout();
    headRow->setContentsMargins(0, 0, 0, 0);
    headRow->setSpacing(12);
    auto* badge = new QLabel(section);
    badge->setObjectName(QStringLiteral("aboutBadge"));
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedSize(52, 52);
    headRow->addWidget(badge, 0, Qt::AlignVCenter);
    auto* headColumn = new QVBoxLayout();
    headColumn->setContentsMargins(0, 0, 0, 0);
    headColumn->setSpacing(2);
    auto* productName = new QLabel(QStringLiteral("HChat 2.0"), section);
    productName->setObjectName(QStringLiteral("rowTitle"));
    headColumn->addWidget(productName);
    auto* productSub = new QLabel(QStringLiteral("聊天 · 联系人 · 发现 · 朋友圈"), section);
    productSub->setObjectName(QStringLiteral("rowHint"));
    headColumn->addWidget(productSub);
    headRow->addLayout(headColumn, 1);
    sectionLayout->addLayout(headRow);

    const QStringList lines = {
        QStringLiteral("客户端：Qt Widgets（兼容 Qt 6.12 / Qt 5.15）"),
        QStringLiteral("服务端：Python Flask + WebSocket 实时推送"),
        QStringLiteral("数据库：SQLite（开箱即用）/ MySQL（可选）"),
        QStringLiteral("版本：2.0.0")
    };
    for (const QString& line : lines) {
        auto* label = new QLabel(line, section);
        label->setObjectName(QStringLiteral("infoLabel"));
        sectionLayout->addWidget(label);
    }

    layout->addWidget(section);

    auto* highlights = makeSection(page, QStringLiteral("版本亮点"), QStringLiteral("HIGHLIGHTS"));
    auto* highlightsLayout = qobject_cast<QVBoxLayout*>(highlights->layout());
    auto* highlightsGrid = new QGridLayout();
    highlightsGrid->setContentsMargins(0, 0, 0, 0);
    highlightsGrid->setHorizontalSpacing(10);
    highlightsGrid->setVerticalSpacing(10);
    struct HighlightItem {
        QString title;
        QString desc;
    };
    const HighlightItem highlightItems[] = {
        {QStringLiteral("即时聊天"), QStringLiteral("实时收发文字、图片、视频和文件")},
        {QStringLiteral("朋友圈"), QStringLiteral("发动态、配图、点赞与评论")},
        {QStringLiteral("内置小游戏"), QStringLiteral("飞机大战，工作间隙来一局")},
        {QStringLiteral("纸感手绘界面"), QStringLiteral("米白点阵纸底色，支持深色模式")}
    };
    int highlightIndex = 0;
    for (const HighlightItem& item : highlightItems) {
        auto* tile = new QFrame(highlights);
        tile->setObjectName(QStringLiteral("highlightTile"));
        tile->setAttribute(Qt::WA_StyledBackground, true);
        auto* tileLayout = new QVBoxLayout(tile);
        tileLayout->setContentsMargins(12, 10, 12, 10);
        tileLayout->setSpacing(2);
        auto* tileTitle = new QLabel(item.title, tile);
        tileTitle->setObjectName(QStringLiteral("highlightTitle"));
        tileLayout->addWidget(tileTitle);
        auto* tileDesc = new QLabel(item.desc, tile);
        tileDesc->setObjectName(QStringLiteral("highlightDesc"));
        tileDesc->setWordWrap(true);
        tileDesc->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        tileLayout->addWidget(tileDesc);
        highlightsGrid->addWidget(tile, highlightIndex / 2, highlightIndex % 2);
        ++highlightIndex;
    }
    highlightsGrid->setColumnStretch(0, 1);
    highlightsGrid->setColumnStretch(1, 1);
    highlightsLayout->addLayout(highlightsGrid);
    layout->addWidget(highlights);
    layout->addStretch(1);
    return page;
}

void SettingsWindow::switchPage(const QString& key) {
    const QStringList order = {"profile", "appearance", "notification", "privacy", "shortcut", "about"};
    const int index = order.indexOf(key);
    if (index < 0) {
        return;
    }
    const bool changed = m_stack->currentIndex() != index;
    m_stack->setCurrentIndex(index);
    for (auto it = m_menuButtons.begin(); it != m_menuButtons.end(); ++it) {
        it.value()->setChecked(it.key() == key);
    }
    refreshMenuIcons();
    if (changed) {
        Theme::fadeInWidget(m_stack->currentWidget(), 140, 0.0);
    }
}

void SettingsWindow::refreshMenuIcons() {
    const Theme::Palette p = Theme::palette();
    for (auto it = m_menuButtons.begin(); it != m_menuButtons.end(); ++it) {
        const bool checked = it.value()->isChecked();
        it.value()->setIcon(Theme::icon(menuIcon(it.key()),
            QColor(checked ? QStringLiteral("#2b2118") : p.textSecondary), 17));
    }
}

void SettingsWindow::loadPreferences() {
    if (m_fontCombo) {
        const QString fontFamily = AppSettings::appearanceFontFamily();
        const int fontIndex = m_fontCombo->findText(fontFamily);
        m_fontCombo->setCurrentIndex(fontIndex >= 0 ? fontIndex : 0);
    }
    const QString savedAccent = AppSettings::appearanceAccent();
    m_selectedAccent = savedAccent;
    if (!m_colorButtons.contains(m_selectedAccent)) {
        if (savedAccent.contains(QStringLiteral("绿"))) {
            m_selectedAccent = QStringLiteral("草绿");
        } else if (savedAccent.contains(QStringLiteral("蓝"))) {
            m_selectedAccent = QStringLiteral("湖水蓝");
        } else if (savedAccent.contains(QStringLiteral("红")) || savedAccent.contains(QStringLiteral("朱砂"))) {
            m_selectedAccent = QStringLiteral("番茄红");
        } else {
            m_selectedAccent = QStringLiteral("柿子橙");
        }
    }
    for (auto it = m_colorButtons.begin(); it != m_colorButtons.end(); ++it) {
        it.value()->setChecked(it.key() == m_selectedAccent);
    }
    if (m_darkModeCheck) {
        m_darkModeCheck->setChecked(AppSettings::appearanceDarkMode());
    }
    if (m_followSystemCheck) {
        m_followSystemCheck->setChecked(AppSettings::appearanceFollowSystem());
    }
    if (m_darkModeCheck && m_followSystemCheck) {
        m_darkModeCheck->setEnabled(!m_followSystemCheck->isChecked());
    }

    QSettings settings("hchat", "hchat");
    if (m_soundCheck) {
        m_soundCheck->setChecked(settings.value("notification/sound", true).toBool());
    }
    if (m_popupCheck) {
        m_popupCheck->setChecked(settings.value("notification/popup", true).toBool());
    }
    if (m_flashCheck) {
        m_flashCheck->setChecked(settings.value("notification/flash", false).toBool());
    }
    if (m_serverEdit) {
        m_serverEdit->setText(AppSettings::baseUrl());
    }
    if (m_rememberCheck) {
        m_rememberCheck->setChecked(AppSettings::rememberSessionEnabled());
    }
}

void SettingsWindow::saveProfile() {
    if (!m_usernameEdit || !m_nicknameEdit || !m_signatureEdit || !m_profileSaveButton) {
        return;
    }

    const QString username = m_usernameEdit->text().trimmed();
    const QString nickname = m_nicknameEdit->text().trimmed();
    const QString signature = m_signatureEdit->toPlainText().trimmed();

    if (username.isEmpty()) {
        showThemedWarning(this, QStringLiteral("保存失败"), QStringLiteral("用户名不能为空。"));
        return;
    }
    if (nickname.isEmpty()) {
        showThemedWarning(this, QStringLiteral("保存失败"), QStringLiteral("昵称不能为空。"));
        return;
    }

    m_profileSaveButton->setEnabled(false);
    m_profileSaveButton->setText(QStringLiteral("保存中…"));

    QJsonObject payload;
    payload.insert("username", username);
    payload.insert("nickname", nickname);
    payload.insert("signature", signature);

    NetworkClient::instance().post("/api/profile/update", payload, [this](bool ok, const QJsonObject& response) {
        m_profileSaveButton->setEnabled(true);
        m_profileSaveButton->setText(QStringLiteral("保存资料"));

        if (!ok || response.value("code").toInt(-1) != 0) {
            showThemedWarning(this, QStringLiteral("保存失败"), response.value("msg").toString(QStringLiteral("个人资料保存失败。")));
            return;
        }

        const QJsonObject data = response.value("data").toObject();
        const QString username = data.value("username").toString();
        const QString nickname = data.value("nickname").toString();
        const QString signature = data.value("signature").toString();

        m_usernameEdit->setText(username);
        m_nicknameEdit->setText(nickname);
        m_signatureEdit->setPlainText(signature);
        m_signatureText = signature;
        NetworkClient::instance().setUsername(username);
        NetworkClient::instance().setNickname(nickname);
        updateProfileSummary();
        emit profileUpdated();

        showSuccessDialog(this, QStringLiteral("保存成功"), QStringLiteral("个人资料已同步到服务器。"));
    });
}
