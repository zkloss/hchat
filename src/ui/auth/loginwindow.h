#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QWidget>

class LoginWindow : public QWidget {
    Q_OBJECT
public:
    explicit LoginWindow(QWidget* parent = nullptr);

    QSize sizeHint() const override;
    void setStatusMessage(const QString& message, bool error = false);
    void applyTheme();

signals:
    void loginSuccess();
    void switchToRegister();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void buildUi();
    void attemptLogin();
    void onReturnPressed();

    QWidget* m_card = nullptr;
    QComboBox* m_usernameEdit = nullptr;
    QLineEdit* m_passwordEdit = nullptr;
    QCheckBox* m_rememberCheck = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_loginButton = nullptr;
    QPushButton* m_registerButton = nullptr;
};
