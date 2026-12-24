#pragma once

#include <QApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

class AppSettings {
public:
    static QString accentPrimary();
    static QString accentSecondary();
    static QString accentSoftBackground();

    static QString appearanceFontFamily();
    static QString appearanceAccent();
    static bool appearanceLightMode();
    static bool appearanceFollowSystem();
    static bool appearanceDarkMode();

    static void setAppearanceFontFamily(const QString& fontFamily);
    static void setAppearanceAccent(const QString& accent);
    static void setAppearanceLightMode(bool enabled);
    static void setAppearanceFollowSystem(bool enabled);
    static void applyAppearance(QApplication& app);

    static QString baseUrl();
    static void setBaseUrl(const QString& baseUrl);

    static bool rememberSessionEnabled();
    static void setRememberSessionEnabled(bool enabled);

    static void saveSession(const QString& token, int userId, const QString& username, const QString& nickname);
    static void clearSession();
    static QJsonObject loadSession();

    static void saveSavedAccount(const QString& username, const QString& password);
    static QJsonArray loadSavedAccounts();
    static void deleteSavedAccount(const QString& username);

private:
    static QString configPath();
    static QJsonObject readClientConfig();
    static void writeClientConfig(const QJsonObject& object);
};
