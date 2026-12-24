#include "loginwindow.h"

#include "../../core/appsettings.h"
#include "../../core/backendservice.h"
#include "../../core/networkclient.h"
#include "../common/theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QPixmap>
#include <QVBoxLayout>


LoginWindow::LoginWindow(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(880, 600);
    buildUi();
    applyTheme();
    m_rememberCheck->setChecked(AppSettings::rememberSessionEnabled());
}

QSize LoginWindow::sizeHint() const {
    return QSize(880, 600);
}

void LoginWindow::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#loginLogo { background:transparent; border:none; }"
        "#loginCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "#loginWinbar { background:%winBar%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:11px; border-top-right-radius:11px; }"
        "#loginWinTitle { color:%ink%; font-size:12px; font-weight:700; background:transparent; }"
        "QLabel#fieldLabel { color:%ink%; font-size:12px; font-weight:700; background:transparent; }"
        "QLineEdit, QComboBox { background:%surface%; border:2px solid %ink%; border-radius:10px; min-height:40px; color:%ink%; font-size:14px; padding:0 12px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "QLineEdit:hover, QComboBox:hover { border:2px solid %accent%; }"
        "QLineEdit:focus, QComboBox:focus { border:2px solid %accent%; }"
        "QComboBox QLineEdit { border:none; background:transparent; padding:0; min-height:0; }"
        "QComboBox::drop-down { border:none; background:transparent; width:28px; }"
        "QComboBox QAbstractItemView { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:8px; outline:none; selection-background-color:%yellow%; selection-color:#2b2118; padding:4px; }"
        "QCheckBox { color:%textSecondary%; font-size:12px; }"
        "QLabel#statusLabel { font-size:12px; font-weight:700; background:transparent; }"
        "QPushButton#loginButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; min-height:40px; font-size:14px; font-weight:800; }"
        "QPushButton#loginButton:hover { background:%accent2%; }"
        "QPushButton#loginButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#loginButton:disabled { background:%surfaceAlt%; color:%textMuted%; border:2px solid %hairline%; }"
        "QPushButton#registerLink { background:transparent; border:none; color:%accent%; font-size:13px; font-weight:700; padding:4px 2px; }"
        "QPushButton#registerLink:hover { color:%accent2%; }"
        "QPushButton#registerLink:pressed { color:%accent2%; }"
        "QLabel#registerHint { color:%textSecondary%; font-size:12px; background:transparent; }"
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

    Theme::applyPaperShadow(m_card, 5, 5, 44);

    if (m_loginButton) {
        m_loginButton->setIcon(Theme::icon(Theme::Icon::Send, QColor(QStringLiteral("#fffdf8")), 15));
        m_loginButton->setIconSize(QSize(15, 15));
    }
    if (m_usernameEdit) {
        QPalette pal = m_usernameEdit->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
        pal.setColor(QPalette::Text, QColor(p.text));
        m_usernameEdit->setPalette(pal);
        if (m_usernameEdit->lineEdit()) {
            m_usernameEdit->lineEdit()->setPalette(pal);
        }
    }
    if (m_passwordEdit) {
        QPalette pal = m_passwordEdit->palette();
        pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
        pal.setColor(QPalette::Text, QColor(p.text));
        m_passwordEdit->setPalette(pal);
    }
    update();
}

void LoginWindow::setStatusMessage(const QString& message, bool error) {
    if (message.isEmpty()) {
        m_statusLabel->clear();
        m_statusLabel->hide();
        return;
    }

    const Theme::Palette p = Theme::palette();
    m_statusLabel->setText(message);
    m_statusLabel->setStyleSheet(QString("QLabel { color:%1; font-size:12px; font-weight:500; background:transparent; }")
        .arg(error ? p.danger : p.success));
    m_statusLabel->show();
}

void LoginWindow::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(0);
    root->addStretch();

    auto* logo = new QLabel(this);
    logo->setObjectName(QStringLiteral("loginLogo"));
    logo->setAlignment(Qt::AlignCenter);
    logo->setFixedSize(88, 88);
    logo->setPixmap(QPixmap(QStringLiteral(":/assets/icons/chat.png")).scaled(88, 88, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    root->addWidget(logo, 0, Qt::AlignHCenter);
    root->addSpacing(14);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("loginCard"));
    m_card->setFixedWidth(400);
    auto* cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    auto* winbar = new QFrame(m_card);
    winbar->setObjectName(QStringLiteral("loginWinbar"));
    winbar->setFixedHeight(36);
    auto* winbarLayout = new QHBoxLayout(winbar);
    winbarLayout->setContentsMargins(14, 0, 14, 0);
    winbarLayout->setSpacing(8);
    winbarLayout->addWidget(new Theme::PaperDots(winbar));
    auto* winTitle = new QLabel(QStringLiteral("登录 HChat"), winbar);
    winTitle->setObjectName(QStringLiteral("loginWinTitle"));
    winbarLayout->addWidget(winTitle);
    winbarLayout->addStretch();
    cardLayout->addWidget(winbar);

    auto* body = new QWidget(m_card);
    auto* formLayout = new QVBoxLayout(body);
    formLayout->setContentsMargins(26, 18, 26, 22);
    formLayout->setSpacing(8);

    m_statusLabel = new QLabel(body);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(18);
    m_statusLabel->hide();
    formLayout->addWidget(m_statusLabel);

    auto* usernameLabel = new QLabel(QStringLiteral("用户名 / 邮箱"), body);
    usernameLabel->setObjectName(QStringLiteral("fieldLabel"));
    formLayout->addWidget(usernameLabel);

    m_usernameEdit = new QComboBox(body);
    m_usernameEdit->setEditable(true);
    m_usernameEdit->setInsertPolicy(QComboBox::NoInsert);
    m_usernameEdit->lineEdit()->setPlaceholderText(QStringLiteral("请输入用户名或邮箱"));
    formLayout->addWidget(m_usernameEdit);
    formLayout->addSpacing(2);

    auto* passwordLabel = new QLabel(QStringLiteral("密码"), body);
    passwordLabel->setObjectName(QStringLiteral("fieldLabel"));
    formLayout->addWidget(passwordLabel);

    m_passwordEdit = new QLineEdit(body);
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    formLayout->addWidget(m_passwordEdit);
    formLayout->addSpacing(2);

    auto* optionsRow = new QHBoxLayout();
    optionsRow->setContentsMargins(0, 0, 0, 0);
    optionsRow->setSpacing(12);
    m_rememberCheck = new QCheckBox(QStringLiteral("记住密码"), body);
    m_rememberCheck->setChecked(true);
    optionsRow->addWidget(m_rememberCheck);
    optionsRow->addStretch();
    formLayout->addLayout(optionsRow);
    formLayout->addSpacing(6);

    m_loginButton = new QPushButton(QStringLiteral("登录"), body);
    m_loginButton->setObjectName(QStringLiteral("loginButton"));
    m_loginButton->setCursor(Qt::PointingHandCursor);
    formLayout->addWidget(m_loginButton);
    formLayout->addSpacing(8);

    auto* registerRow = new QHBoxLayout();
    registerRow->setContentsMargins(0, 0, 0, 0);
    registerRow->setSpacing(2);
    registerRow->addStretch();
    auto* registerHint = new QLabel(QStringLiteral("还没有账号？"), body);
    registerHint->setObjectName(QStringLiteral("registerHint"));
    registerRow->addWidget(registerHint);
    m_registerButton = new QPushButton(QStringLiteral("立即注册"), body);
    m_registerButton->setObjectName(QStringLiteral("registerLink"));
    m_registerButton->setCursor(Qt::PointingHandCursor);
    registerRow->addWidget(m_registerButton);
    registerRow->addStretch();
    formLayout->addLayout(registerRow);

    cardLayout->addWidget(body);
    root->addWidget(m_card, 0, Qt::AlignHCenter);
    root->addStretch();

    // Populate previously remembered accounts
    QJsonArray saved = AppSettings::loadSavedAccounts();
    for (int i = 0; i < saved.size(); ++i) {
        QJsonObject acct = saved.at(i).toObject();
        QString uname = acct.value("username").toString();
        QString pwd = acct.value("password").toString();
        if (!uname.isEmpty()) {
            m_usernameEdit->addItem(uname, pwd);
        }
    }

    const bool hasSaved = m_usernameEdit->count() > 0;
    if (hasSaved) {
        m_usernameEdit->setCurrentIndex(0);
        m_passwordEdit->setText(m_usernameEdit->currentData().toString());
    } else {
        m_usernameEdit->setCurrentIndex(-1);
        m_usernameEdit->lineEdit()->clear();
        m_passwordEdit->clear();
    }

    connect(m_usernameEdit, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index >= 0) {
            m_passwordEdit->setText(m_usernameEdit->itemData(index).toString());
        }
    });

    connect(m_loginButton, &QPushButton::clicked, this, &LoginWindow::attemptLogin);
    connect(m_registerButton, &QPushButton::clicked, this, &LoginWindow::switchToRegister);
    connect(m_usernameEdit->lineEdit(), &QLineEdit::returnPressed, this, &LoginWindow::onReturnPressed);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginWindow::onReturnPressed);
}

void LoginWindow::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.drawPixmap(0, 0, Theme::paperBackground(size(), AppSettings::appearanceDarkMode()));
}

void LoginWindow::attemptLogin() {
    const QString username = m_usernameEdit->currentText().trimmed();
    const QString password = m_passwordEdit->text();

    if (username.isEmpty() || password.isEmpty()) {
        setStatusMessage(QStringLiteral("请输入用户名或邮箱，以及密码。"), true);
        Theme::shakeWidget(m_card, 6, 280);
        return;
    }

    m_loginButton->setEnabled(false);
    m_loginButton->setText(QStringLiteral("登录中…"));
    setStatusMessage(QString(), false);

    auto submitLogin = [this, username, password]() {
        QJsonObject payload;
        payload.insert("username", username);
        payload.insert("password", password);
        payload.insert("remember", m_rememberCheck->isChecked());

        NetworkClient::instance().post("/api/login", payload, [this, username, password](bool ok, const QJsonObject& response) {
            m_loginButton->setEnabled(true);
            m_loginButton->setText(QStringLiteral("登录"));

            if (!ok || response.value("code").toInt(-1) != 0) {
                setStatusMessage(response.value("msg").toString(QStringLiteral("登录失败，请检查后端服务。")), true);
                Theme::shakeWidget(m_card, 6, 280);
                return;
            }

            const QJsonObject data = response.value("data").toObject();
            NetworkClient::instance().setToken(data.value("token").toString());
            NetworkClient::instance().setUserId(data.value("user_id").toInt());
            NetworkClient::instance().setUsername(data.value("username").toString());
            NetworkClient::instance().setNickname(data.value("nickname").toString());

            AppSettings::setRememberSessionEnabled(m_rememberCheck->isChecked());
            if (m_rememberCheck->isChecked()) {
                AppSettings::saveSavedAccount(username, password);
                AppSettings::saveSession(
                    data.value("token").toString(),
                    data.value("user_id").toInt(),
                    data.value("username").toString(),
                    data.value("nickname").toString()
                );
            } else {
                AppSettings::clearSession();
            }

            setStatusMessage(QString(), false);
            emit loginSuccess();
        });
    };

    // 后端可能还没启动：先确保本地服务就绪，再提交登录
    BackendService::instance().ensureReady([this, submitLogin](bool ok, bool started, const QString& message) {
        Q_UNUSED(started)
        if (!ok) {
            m_loginButton->setEnabled(true);
            m_loginButton->setText(QStringLiteral("登录"));
            setStatusMessage(message, true);
            Theme::shakeWidget(m_card, 6, 280);
            return;
        }
        submitLogin();
    });
}

void LoginWindow::onReturnPressed() {
    if (m_usernameEdit->currentText().trimmed().isEmpty()) {
        m_usernameEdit->setFocus();
    } else if (m_passwordEdit->text().isEmpty()) {
        m_passwordEdit->setFocus();
    } else {
        attemptLogin();
    }
}
