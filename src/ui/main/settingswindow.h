#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QWidget>

class SettingsWindow : public QWidget {
    Q_OBJECT
public:
    explicit SettingsWindow(QWidget* parent = nullptr);
    void reloadProfile();
    void updateProfileSummary();
    void applyTheme();
    void reloadPreferences();

signals:
    void profileUpdated();
    void appearanceApplied();
    void logoutRequested();
    void switchAccountRequested();

private:
    QWidget* createProfilePage();
    QWidget* createAppearancePage();
    QWidget* createNotificationPage();
    QWidget* createPrivacyPage();
    QWidget* createShortcutPage();
    QWidget* createAboutPage();
    QFrame* buildProfileCard();
    QFrame* buildNavCard();
    QWidget* wrapScroll(QWidget* page);
    void switchPage(const QString& key);
    void refreshMenuIcons();
    void loadPreferences();
    void saveProfile();

    QStackedWidget* m_stack = nullptr;
    QMap<QString, QPushButton*> m_menuButtons;

    QFrame* m_profileCard = nullptr;
    QFrame* m_navCard = nullptr;
    QLabel* m_profileAvatar = nullptr;
    QLabel* m_profileName = nullptr;
    QLabel* m_profileStatus = nullptr;
    QLabel* m_profileAccount = nullptr;
    QLabel* m_profileSignature = nullptr;
    QLabel* m_previewAvatar = nullptr;
    QLabel* m_previewName = nullptr;
    QLabel* m_previewAccount = nullptr;
    QLabel* m_previewSignature = nullptr;
    QPushButton* m_switchAccountButton = nullptr;
    QPushButton* m_logoutButton = nullptr;
    QString m_signatureText;

    QLineEdit* m_usernameEdit = nullptr;
    QLineEdit* m_nicknameEdit = nullptr;
    QPlainTextEdit* m_signatureEdit = nullptr;
    QPushButton* m_profileSaveButton = nullptr;

    QCheckBox* m_darkModeCheck = nullptr;
    QCheckBox* m_followSystemCheck = nullptr;
    QMap<QString, QPushButton*> m_colorButtons;
    QString m_selectedAccent;
    QPushButton* m_appearanceSaveButton = nullptr;
    QPushButton* m_resetAppearanceButton = nullptr;
    QComboBox* m_fontCombo = nullptr;

    QCheckBox* m_soundCheck = nullptr;
    QCheckBox* m_popupCheck = nullptr;
    QCheckBox* m_flashCheck = nullptr;

    QLineEdit* m_serverEdit = nullptr;
    QCheckBox* m_rememberCheck = nullptr;
};
