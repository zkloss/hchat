#include "registerwindow.h"

#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/theme.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QVBoxLayout>

namespace {
QString ruleChipStyle(bool ok) {
    const Theme::Palette p = Theme::palette();
    if (ok) {
        return QStringLiteral("QLabel { color:#2b2118; background:%1; border:1.5px solid #2b2118; border-radius:8px; padding:3px 8px; font-size:11px; font-weight:700; }")
            .arg(p.yellow);
    }
    return QString("QLabel { color:%1; background:transparent; border:1.5px solid transparent; border-radius:8px; padding:3px 8px; font-size:11px; font-weight:500; }")
        .arg(p.textMuted);
}
} // namespace

RegisterWindow::RegisterWindow(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(760, 540);
    buildUi();
    applyTheme();
    updateRules();
}

QSize RegisterWindow::sizeHint() const {
    return QSize(880, 620);
}

void RegisterWindow::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#registerContent, #registerScroll, #registerScroll > QWidget > QWidget { background:transparent; border:none; }"
        "#registerLogo { background:transparent; border:none; }"
        "#registerCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#regWinbar { background:%winBar%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:11px; border-top-right-radius:11px; }"
        "#regWinTitle { color:%ink%; font-size:12px; font-weight:700; background:transparent; }"
        "QLabel#fieldLabel { color:%ink%; font-size:12px; font-weight:700; background:transparent; }"
        "QLineEdit { background:%surface%; border:2px solid %ink%; border-radius:10px; min-height:38px; color:%ink%; font-size:13px; padding:0 12px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QLineEdit:hover { border:2px solid %accent%; }"
        "QLineEdit:focus { border:2px solid %accent%; }"
        "#ruleGroup { background:%surfaceAlt%; border:2px solid %ink%; border-radius:10px; }"
        "QLabel#ruleTitle { color:%textSecondary%; font-size:11px; font-weight:700; background:transparent; }"
        "QLabel#regStatus { font-size:12px; font-weight:700; background:transparent; }"
        "QPushButton#secondaryAuthButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; min-height:38px; padding:0 18px; font-size:13px; font-weight:700; }"
        "QPushButton#secondaryAuthButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#secondaryAuthButton:pressed { background:%yellow%; color:#2b2118; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#primaryAuthButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; min-height:38px; padding:0 22px; font-size:13px; font-weight:800; }"
        "QPushButton#primaryAuthButton:hover { background:%accent2%; }"
        "QPushButton#primaryAuthButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#primaryAuthButton:disabled { background:%surfaceAlt%; color:%textMuted%; border:2px solid %hairline%; }"
    );
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    setStyleSheet(style);

    Theme::applyPaperShadow(findChild<QFrame*>(QStringLiteral("registerCard")), 5, 5, 44);
    if (m_registerButton) {
        m_registerButton->setIcon(Theme::icon(Theme::Icon::Check, QColor(QStringLiteral("#fffdf8")), 15));
        m_registerButton->setIconSize(QSize(15, 15));
    }
    if (auto* backButton = findChild<QPushButton*>(QStringLiteral("secondaryAuthButton"))) {
        backButton->setIcon(Theme::icon(Theme::Icon::Back, QColor(p.text), 14));
        backButton->setIconSize(QSize(14, 14));
    }

    const QList<QLineEdit*> edits = {m_usernameEdit, m_emailEdit, m_codeEdit, m_nicknameEdit, m_passwordEdit, m_confirmEdit};
    for (QLineEdit* edit : edits) {
        if (!edit) {
            continue;
        }
        QPalette pal = edit->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
        pal.setColor(QPalette::Text, QColor(p.text));
        edit->setPalette(pal);
    }
    updateRules();
    update();
}

void RegisterWindow::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setObjectName(QStringLiteral("registerScroll"));
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->viewport()->setAutoFillBackground(false);

    m_cardContainer = new QWidget(m_scrollArea);
    m_cardContainer->setObjectName(QStringLiteral("registerContent"));
    auto* containerLayout = new QVBoxLayout(m_cardContainer);
    containerLayout->setContentsMargins(24, 16, 24, 18);
    containerLayout->setSpacing(0);
    containerLayout->addStretch();

    auto* logo = new QLabel(m_cardContainer);
    logo->setObjectName(QStringLiteral("registerLogo"));
    logo->setAlignment(Qt::AlignCenter);
    logo->setFixedSize(80, 80);
    logo->setPixmap(QPixmap(QStringLiteral(":/assets/icons/chat.png")).scaled(80, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    containerLayout->addWidget(logo, 0, Qt::AlignHCenter);
    containerLayout->addSpacing(12);

    auto* card = new QFrame(m_cardContainer);
    card->setObjectName(QStringLiteral("registerCard"));
    card->setMinimumWidth(500);
    card->setMaximumWidth(540);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    auto* winbar = new QFrame(card);
    winbar->setObjectName(QStringLiteral("regWinbar"));
    winbar->setFixedHeight(36);
    auto* winbarLayout = new QHBoxLayout(winbar);
    winbarLayout->setContentsMargins(14, 0, 14, 0);
    winbarLayout->setSpacing(8);
    winbarLayout->addWidget(new Theme::PaperDots(winbar));
    auto* winTitle = new QLabel(QStringLiteral("注册 HChat"), winbar);
    winTitle->setObjectName(QStringLiteral("regWinTitle"));
    winbarLayout->addWidget(winTitle);
    winbarLayout->addStretch();
    cardLayout->addWidget(winbar);

    auto* body = new QWidget(card);
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(26, 18, 26, 22);
    bodyLayout->setSpacing(10);

    auto* formGroup = new QFrame(body);
    formGroup->setObjectName(QStringLiteral("regFormGroup"));
    formGroup->setStyleSheet(QStringLiteral("QFrame#regFormGroup { background:transparent; border:none; }"));
    auto* formLayout = new QGridLayout(formGroup);
    formLayout->setContentsMargins(0, 0, 0, 0);
    formLayout->setHorizontalSpacing(14);
    formLayout->setVerticalSpacing(6);
    formLayout->setColumnStretch(0, 1);
    formLayout->setColumnStretch(1, 1);

    auto addField = [formLayout](int row, int column, const QString& labelText, QLineEdit*& edit, const QString& placeholder) {
        auto* label = new QLabel(labelText);
        label->setObjectName(QStringLiteral("fieldLabel"));
        formLayout->addWidget(label, row, column);
        edit = new QLineEdit();
        edit->setPlaceholderText(placeholder);
        edit->setMinimumWidth(0);
        formLayout->addWidget(edit, row + 1, column);
    };

    addField(0, 0, QStringLiteral("用户名 *"), m_usernameEdit, QStringLiteral("用于登录，建议英文或数字"));
    addField(0, 1, QStringLiteral("邮箱 *"), m_emailEdit, QStringLiteral("例如 user@chat.com"));
    addField(2, 0, QStringLiteral("昵称 *"), m_nicknameEdit, QStringLiteral("聊天时显示的名字"));
    addField(2, 1, QStringLiteral("邀请码（可选）"), m_codeEdit, QStringLiteral("没有可以留空"));
    addField(4, 0, QStringLiteral("密码 *（至少 6 位）"), m_passwordEdit, QStringLiteral("请输入密码"));
    addField(4, 1, QStringLiteral("确认密码 *"), m_confirmEdit, QStringLiteral("请再次输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_confirmEdit->setEchoMode(QLineEdit::Password);
    bodyLayout->addWidget(formGroup);

    auto* ruleGroup = new QFrame(body);
    ruleGroup->setObjectName(QStringLiteral("ruleGroup"));
    auto* ruleLayout = new QVBoxLayout(ruleGroup);
    ruleLayout->setContentsMargins(12, 10, 12, 10);
    ruleLayout->setSpacing(6);

    auto* ruleTitle = new QLabel(QStringLiteral("填写状态"), ruleGroup);
    ruleTitle->setObjectName(QStringLiteral("ruleTitle"));
    ruleLayout->addWidget(ruleTitle);

    auto* ruleGrid = new QGridLayout();
    ruleGrid->setHorizontalSpacing(6);
    ruleGrid->setVerticalSpacing(6);
    ruleGrid->setColumnStretch(0, 1);
    ruleGrid->setColumnStretch(1, 1);
    m_ruleUsername = new QLabel(ruleGroup);
    m_ruleEmail = new QLabel(ruleGroup);
    m_ruleNickname = new QLabel(ruleGroup);
    m_ruleLength = new QLabel(ruleGroup);
    m_ruleConfirm = new QLabel(ruleGroup);
    ruleGrid->addWidget(m_ruleUsername, 0, 0);
    ruleGrid->addWidget(m_ruleEmail, 0, 1);
    ruleGrid->addWidget(m_ruleNickname, 1, 0);
    ruleGrid->addWidget(m_ruleLength, 1, 1);
    ruleGrid->addWidget(m_ruleConfirm, 2, 0, 1, 2);
    ruleLayout->addLayout(ruleGrid);
    bodyLayout->addWidget(ruleGroup);

    m_statusLabel = new QLabel(body);
    m_statusLabel->setObjectName(QStringLiteral("regStatus"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->hide();
    bodyLayout->addWidget(m_statusLabel);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(10);
    auto* cancelButton = new QPushButton(QStringLiteral("返回登录"), body);
    cancelButton->setObjectName(QStringLiteral("secondaryAuthButton"));
    cancelButton->setCursor(Qt::PointingHandCursor);
    buttonRow->addWidget(cancelButton);
    buttonRow->addStretch();
    m_registerButton = new QPushButton(QStringLiteral("完成注册"), body);
    m_registerButton->setObjectName(QStringLiteral("primaryAuthButton"));
    m_registerButton->setCursor(Qt::PointingHandCursor);
    buttonRow->addWidget(m_registerButton);
    bodyLayout->addLayout(buttonRow);

    cardLayout->addWidget(body);
    containerLayout->addWidget(card, 0, Qt::AlignHCenter);
    containerLayout->addStretch();
    m_scrollArea->setWidget(m_cardContainer);
    root->addWidget(m_scrollArea, 1);

    auto update = [this]() { updateRules(); };
    connect(m_usernameEdit, &QLineEdit::textChanged, this, update);
    connect(m_emailEdit, &QLineEdit::textChanged, this, update);
    connect(m_nicknameEdit, &QLineEdit::textChanged, this, update);
    connect(m_passwordEdit, &QLineEdit::textChanged, this, update);
    connect(m_confirmEdit, &QLineEdit::textChanged, this, update);
    connect(m_registerButton, &QPushButton::clicked, this, &RegisterWindow::attemptRegister);
    connect(cancelButton, &QPushButton::clicked, this, &RegisterWindow::switchToLogin);
}

void RegisterWindow::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.drawPixmap(0, 0, Theme::paperBackground(size(), AppSettings::appearanceDarkMode()));
}

void RegisterWindow::updateRules() {
    if (!m_ruleUsername || !m_ruleEmail || !m_ruleNickname || !m_ruleLength || !m_ruleConfirm) {
        return;
    }
    const QString username = m_usernameEdit->text().trimmed();
    const QString email = m_emailEdit->text().trimmed();
    const QString nickname = m_nicknameEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    const QString confirm = m_confirmEdit->text();

    const bool usernameOk = !username.isEmpty();
    const bool emailOk = !email.isEmpty() && email.contains(QLatin1Char('@')) && email.contains(QLatin1Char('.'));
    const bool nicknameOk = !nickname.isEmpty();
    const bool passwordOk = password.size() >= 6;
    const bool confirmOk = !password.isEmpty() && password == confirm;

    m_ruleUsername->setText(QStringLiteral("%1 用户名").arg(usernameOk ? QStringLiteral("✓") : QStringLiteral("·")));
    m_ruleEmail->setText(QStringLiteral("%1 邮箱格式").arg(emailOk ? QStringLiteral("✓") : QStringLiteral("·")));
    m_ruleNickname->setText(QStringLiteral("%1 昵称").arg(nicknameOk ? QStringLiteral("✓") : QStringLiteral("·")));
    m_ruleLength->setText(QStringLiteral("%1 密码至少 6 位").arg(passwordOk ? QStringLiteral("✓") : QStringLiteral("·")));
    m_ruleConfirm->setText(QStringLiteral("%1 两次密码一致").arg(confirmOk ? QStringLiteral("✓") : QStringLiteral("·")));

    m_ruleUsername->setStyleSheet(ruleChipStyle(usernameOk));
    m_ruleEmail->setStyleSheet(ruleChipStyle(emailOk));
    m_ruleNickname->setStyleSheet(ruleChipStyle(nicknameOk));
    m_ruleLength->setStyleSheet(ruleChipStyle(passwordOk));
    m_ruleConfirm->setStyleSheet(ruleChipStyle(confirmOk));
}

void RegisterWindow::attemptRegister() {
    const Theme::Palette p = Theme::palette();
    const QString username = m_usernameEdit->text().trimmed();
    const QString email = m_emailEdit->text().trimmed();
    const QString nickname = m_nicknameEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    const QString confirm = m_confirmEdit->text();

    auto showError = [this, &p](const QString& text) {
        m_statusLabel->setText(text);
        m_statusLabel->setStyleSheet(QString("QLabel { color:%1; font-size:12px; font-weight:700; background:transparent; }").arg(p.danger));
        m_statusLabel->show();
        Theme::shakeWidget(findChild<QFrame*>(QStringLiteral("registerCard")), 6, 280);
    };

    if (username.isEmpty()) {
        showError(QStringLiteral("请输入用户名。"));
        return;
    }
    if (email.isEmpty() || !email.contains(QLatin1Char('@'))) {
        showError(QStringLiteral("请输入有效的邮箱地址。"));
        return;
    }
    if (nickname.isEmpty()) {
        showError(QStringLiteral("昵称不能为空。"));
        return;
    }
    if (password.size() < 6) {
        showError(QStringLiteral("密码长度至少为 6 位。"));
        return;
    }
    if (password != confirm) {
        showError(QStringLiteral("两次输入的密码不一致。"));
        return;
    }

    m_statusLabel->hide();
    m_registerButton->setEnabled(false);
    m_registerButton->setText(QStringLiteral("注册中…"));

    QJsonObject payload;
    payload.insert("username", username);
    payload.insert("email", email);
    payload.insert("nickname", nickname);
    payload.insert("password", password);
    payload.insert("invite_code", m_codeEdit->text().trimmed());

    NetworkClient::instance().post("/api/register", payload, [this, username, password](bool ok, const QJsonObject& response) {
        m_registerButton->setEnabled(true);
        m_registerButton->setText(QStringLiteral("完成注册"));

        if (!ok || response.value("code").toInt(-1) != 0) {
            const Theme::Palette p = Theme::palette();
            const QString message = response.value("msg").toString(QStringLiteral("注册失败，请检查后端服务和数据库配置。"));
            m_statusLabel->setText(message);
            m_statusLabel->setStyleSheet(QString("QLabel { color:%1; font-size:12px; font-weight:700; background:transparent; }").arg(p.danger));
            m_statusLabel->show();
            return;
        }

        emit registerSuccess(username, password);
    });
}
