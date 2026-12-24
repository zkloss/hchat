#pragma once

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QWidget>

class RegisterWindow : public QWidget {
    Q_OBJECT
public:
    explicit RegisterWindow(QWidget* parent = nullptr);

    QSize sizeHint() const override;
    void applyTheme();

signals:
    void registerSuccess(const QString& username, const QString& password);
    void switchToLogin();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void buildUi();
    void updateRules();
    void attemptRegister();

    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_cardContainer = nullptr;
    QLineEdit* m_usernameEdit = nullptr;
    QLineEdit* m_emailEdit = nullptr;
    QLineEdit* m_codeEdit = nullptr;
    QLineEdit* m_nicknameEdit = nullptr;
    QLineEdit* m_passwordEdit = nullptr;
    QLineEdit* m_confirmEdit = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_ruleUsername = nullptr;
    QLabel* m_ruleEmail = nullptr;
    QLabel* m_ruleNickname = nullptr;
    QLabel* m_ruleLength = nullptr;
    QLabel* m_ruleConfirm = nullptr;
    QPushButton* m_registerButton = nullptr;
};
