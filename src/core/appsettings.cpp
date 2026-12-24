#include "appsettings.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QPalette>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleHints>

#include "../ui/common/theme.h"

namespace {
QColor accentColorForName(const QString& accent) {
    // 四种手绘主题色：柿子橙（默认）/ 番茄红 / 草绿 / 湖水蓝
    if (accent == QStringLiteral("番茄红")) {
        return QColor(0xe5, 0x38, 0x3b);
    }
    if (accent == QStringLiteral("草绿") || accent == QStringLiteral("松石绿") || accent == QStringLiteral("青绿") || accent == QStringLiteral("松绿") || accent == QStringLiteral("青绿色")) {
        return QColor(0x4f, 0x9e, 0x58);
    }
    if (accent == QStringLiteral("湖水蓝") || accent == QStringLiteral("湖蓝") || accent == QStringLiteral("烟紫") || accent == QStringLiteral("暖粉色")) {
        return QColor(0x4b, 0x8f, 0xa8);
    }
    // 柿子橙（默认）& 旧名 晴空蓝/钴蓝/天空蓝/朱砂/暖橙/暖棕/琥珀/橙黄色
    return QColor(0xeb, 0x68, 0x34);
}

QString rgbaString(const QColor& color, int alpha) {
    return QString("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(alpha);
}

QString systemUiFontFamily() {
    const QStringList available = QFontDatabase::families();
#if defined(Q_OS_WIN)
    const QStringList candidates = {
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("MiSans")
    };
#elif defined(Q_OS_MACOS)
    const QStringList candidates = {
        QStringLiteral("PingFang SC"),
        QStringLiteral("Hiragino Sans GB"),
        QStringLiteral("MiSans")
    };
#else
    const QStringList candidates = {
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("WenQuanYi Micro Hei"),
        QStringLiteral("MiSans")
    };
#endif
    for (const QString& candidate : candidates) {
        if (available.contains(candidate)) {
            return candidate;
        }
    }
    return QStringLiteral("MiSans");
}
}

QString AppSettings::accentPrimary() {
    return accentColorForName(appearanceAccent()).name();
}

QString AppSettings::accentSecondary() {
    return accentColorForName(appearanceAccent()).darker(114).name();
}

QString AppSettings::accentSoftBackground() {
    return rgbaString(accentColorForName(appearanceAccent()), 38);
}

QString AppSettings::appearanceFontFamily() {
    QSettings settings("hchat", "hchat");
    const QString stored = settings.value("appearance/font_family", QString()).toString().trimmed();
    // 旧版本默认把 MiSans 当正文界面字体，但内置的 Regular 字重在 13px 下笔画偏细、容易发虚，
    // 这里迁移到系统 UI 字体（Windows 为微软雅黑 UI），保证小字号清晰。仍然允许手动选择其它字体。
    if (stored.isEmpty() || stored == QStringLiteral("MiSans") || stored == QStringLiteral("系统默认")) {
        return systemUiFontFamily();
    }
    return stored;
}

QString AppSettings::appearanceAccent() {
    QSettings settings("hchat", "hchat");
    return settings.value("appearance/accent", "柿子橙").toString();
}

bool AppSettings::appearanceLightMode() {
    QSettings settings("hchat", "hchat");
    return settings.value("appearance/light_mode", true).toBool();
}

bool AppSettings::appearanceFollowSystem() {
    QSettings settings("hchat", "hchat");
    return settings.value("appearance/follow_system", false).toBool();
}

bool AppSettings::appearanceDarkMode() {
    if (appearanceFollowSystem()) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
        return false;
#endif
    }
    return !appearanceLightMode();
}

void AppSettings::setAppearanceFontFamily(const QString& fontFamily) {
    QSettings settings("hchat", "hchat");
    settings.setValue("appearance/font_family", fontFamily);
}

void AppSettings::setAppearanceAccent(const QString& accent) {
    QSettings settings("hchat", "hchat");
    settings.setValue("appearance/accent", accent);
}

void AppSettings::setAppearanceLightMode(bool enabled) {
    QSettings settings("hchat", "hchat");
    settings.setValue("appearance/light_mode", enabled);
}

void AppSettings::setAppearanceFollowSystem(bool enabled) {
    QSettings settings("hchat", "hchat");
    settings.setValue("appearance/follow_system", enabled);
}

void AppSettings::applyAppearance(QApplication& app) {
    const QString requestedFamily = appearanceFontFamily();
    const QStringList availableFamilies = QFontDatabase::families();
    QString family = requestedFamily;
    // 配置里的字体在本机不存在时，优先回退到系统 UI 字体，再回退到内置的 MiSans。
    if (availableFamilies.isEmpty() || !availableFamilies.contains(family)) {
        const QStringList fallbacks = {
            systemUiFontFamily(),
            QStringLiteral("Microsoft YaHei UI"),
            QStringLiteral("Microsoft YaHei"),
            QStringLiteral("PingFang SC"),
            QStringLiteral("MiSans")
        };
        for (const QString& candidate : fallbacks) {
            if (availableFamilies.contains(candidate)) {
                family = candidate;
                break;
            }
        }
    }
    QFont font = app.font();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    font.setFamilies({family, QStringLiteral("MiSans"), QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Microsoft YaHei"), QStringLiteral("PingFang SC")});
#else
    font.setFamily(family);
#endif
    app.setFont(font);

    const Theme::Palette p = Theme::palette();
    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor(p.appBg));
    palette.setColor(QPalette::WindowText, QColor(p.text));
    palette.setColor(QPalette::Base, QColor(p.inputBg));
    palette.setColor(QPalette::AlternateBase, QColor(p.surfaceAlt));
    palette.setColor(QPalette::Text, QColor(p.text));
    palette.setColor(QPalette::Button, QColor(p.surface));
    palette.setColor(QPalette::ButtonText, QColor(p.text));
    palette.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
    palette.setColor(QPalette::Highlight, QColor(p.accent));
    palette.setColor(QPalette::HighlightedText, QColor(p.onAccent));
    app.setPalette(palette);

    QString style = QStringLiteral(
        "QWidget {"
        "font-family:\"%family%\";"
        "color:%text%;"
        "font-size:13px;"
        "}"
        "QToolTip {"
        "font-family:\"%family%\";"
        "background:%ink%;"
        "color:%paper%;"
        "border:2px solid %ink%;"
        "border-radius:8px;"
        "padding:5px 9px;"
        "font-size:12px;"
        "}"
        "QMessageBox, QDialog { background:%paper%; }"
        "QMessageBox QLabel { font-family:\"%family%\"; color:%text%; font-size:14px; padding:2px 4px; }"
        "QMessageBox QPushButton {"
        "font-family:\"%family%\";"
        "background:%accent%;"
        "color:#fffdf8;"
        "border:2px solid %ink%;"
        "border-right:3px solid %ink%;"
        "border-bottom:3px solid %ink%;"
        "border-radius:10px;"
        "min-width:84px;"
        "min-height:32px;"
        "padding:0 16px;"
        "font-size:13px;"
        "font-weight:700;"
        "}"
        "QMessageBox QPushButton:hover { background:%accent2%; }"
        "QMenu {"
        "background:%surface%;"
        "border:2px solid %ink%;"
        "border-radius:12px;"
        "padding:6px;"
        "}"
        "QMenu::item {"
        "font-family:\"%family%\";"
        "padding:7px 18px 7px 12px;"
        "border-radius:8px;"
        "color:%text%;"
        "font-size:13px;"
        "font-weight:600;"
        "}"
        "QMenu::item:selected { background:%yellow%; color:#2b2118; }"
        "QMenu::separator { height:2px; background:%hairline%; margin:4px 6px; }"
        "QCheckBox { font-family:\"%family%\"; spacing:8px; color:%text%; font-size:13px; }"
        "QCheckBox::indicator { width:17px; height:17px; border-radius:4px; }"
        "QCheckBox::indicator:unchecked { background:%surface%; border:2px solid %ink%; }"
        "QCheckBox::indicator:unchecked:hover { background:%yellow%; }"
        "QCheckBox::indicator:checked { background:%accent%; border:2px solid %ink%; image:url(:/assets/icons/check.svg); }"
        "QCheckBox::indicator:disabled { background:%surfaceAlt%; border:2px solid %hairline%; }"
        "QScrollBar:vertical { width:12px; background:transparent; margin:2px; }"
        "QScrollBar::handle:vertical { background:%surfaceAlt%; border:2px solid %ink%; border-radius:6px; min-height:36px; }"
        "QScrollBar::handle:vertical:hover { background:%yellow%; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }"
        "QScrollBar:horizontal { height:12px; background:transparent; margin:2px; }"
        "QScrollBar::handle:horizontal { background:%surfaceAlt%; border:2px solid %ink%; border-radius:6px; min-width:36px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background:transparent; }"
    );
    style.replace(QStringLiteral("%family%"), family);
    style.replace(QStringLiteral("%paper%"), p.appBg);
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%text%"), p.text);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    app.setStyleSheet(style);
}

QString AppSettings::baseUrl() {
    return readClientConfig().value("base_url").toString("http://127.0.0.1:9600");
}

void AppSettings::setBaseUrl(const QString& baseUrl) {
    QJsonObject object = readClientConfig();
    object.insert("base_url", baseUrl);
    writeClientConfig(object);
}

bool AppSettings::rememberSessionEnabled() {
    return readClientConfig().value("remember_session").toBool(true);
}

void AppSettings::setRememberSessionEnabled(bool enabled) {
    QJsonObject object = readClientConfig();
    object.insert("remember_session", enabled);
    if (!enabled) {
        object.remove("session");
    }
    writeClientConfig(object);
}

void AppSettings::saveSession(const QString& token, int userId, const QString& username, const QString& nickname) {
    QJsonObject object = readClientConfig();
    object.insert("remember_session", true);

    QJsonObject session;
    session.insert("token", token);
    session.insert("user_id", userId);
    session.insert("username", username);
    session.insert("nickname", nickname);
    object.insert("session", session);
    writeClientConfig(object);
}

void AppSettings::clearSession() {
    QJsonObject object = readClientConfig();
    object.remove("session");
    writeClientConfig(object);
}

QJsonObject AppSettings::loadSession() {
    if (!rememberSessionEnabled()) {
        return QJsonObject();
    }
    return readClientConfig().value("session").toObject();
}

QString AppSettings::configPath() {
    QString relative = QStringLiteral("config/client.json");
    const QString profile = qEnvironmentVariable("HCHAT_CONFIG_PROFILE").trimmed();
    if (!profile.isEmpty()) {
        QString safe = profile;
        safe.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_\\-]")), QStringLiteral("_"));
        relative = QStringLiteral("config/client-%1.json").arg(safe);
    }
    if (QFileInfo::exists(relative)) {
        return relative;
    }
    // 便携布局：客户端配置文件与 exe 放在同一目录时，不依赖启动时的工作目录
    const QString appRelative = QDir(QCoreApplication::applicationDirPath()).filePath(relative);
    if (QFileInfo::exists(appRelative)) {
        return appRelative;
    }
#ifdef HCHAT_SOURCE_DIR
    return QDir(QStringLiteral(HCHAT_SOURCE_DIR)).filePath(relative);
#else
    return relative;
#endif
}

QJsonObject AppSettings::readClientConfig() {
    const QString path = configPath();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QFile exampleFile(QFileInfo(path).dir().filePath(QStringLiteral("client.example.json")));
        if (exampleFile.open(QIODevice::ReadOnly)) {
            const QJsonDocument document = QJsonDocument::fromJson(exampleFile.readAll());
            return document.isObject() ? document.object() : QJsonObject();
        }
        return QJsonObject();
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    return document.isObject() ? document.object() : QJsonObject();
}

void AppSettings::writeClientConfig(const QJsonObject& object) {
    QFileInfo info(configPath());
    QDir().mkpath(info.absolutePath());

    QFile file(configPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
}

void AppSettings::saveSavedAccount(const QString& username, const QString& password) {
    QJsonObject object = readClientConfig();
    QJsonArray accounts = object.value("saved_accounts").toArray();

    // Remove if already exists to update
    for (int i = 0; i < accounts.size(); ++i) {
        if (accounts.at(i).toObject().value("username").toString() == username) {
            accounts.removeAt(i);
            break;
        }
    }

    QJsonObject newAccount;
    newAccount.insert("username", username);
    newAccount.insert("password", password);
    accounts.prepend(newAccount); // Add to top

    object.insert("saved_accounts", accounts);
    writeClientConfig(object);
}

QJsonArray AppSettings::loadSavedAccounts() {
    return readClientConfig().value("saved_accounts").toArray();
}

void AppSettings::deleteSavedAccount(const QString& username) {
    QJsonObject object = readClientConfig();
    QJsonArray accounts = object.value("saved_accounts").toArray();
    for (int i = 0; i < accounts.size(); ++i) {
        if (accounts.at(i).toObject().value("username").toString() == username) {
            accounts.removeAt(i);
            break;
        }
    }
    object.insert("saved_accounts", accounts);
    writeClientConfig(object);
}
