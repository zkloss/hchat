#pragma once

#include <QJsonObject>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>

class QLabel;
class QNetworkAccessManager;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QTimer;
class QVBoxLayout;

struct SimIdentity {
    int userId = 0;
    QString username;
    QString nickname;
};

class SimChatWindow : public QWidget {
    Q_OBJECT
public:
    struct Message {
        int id = 0;
        int senderId = 0;
        QString content;
        QString time;
    };

    SimChatWindow(const SimIdentity& viewer, const SimIdentity& other, bool viewerIsMe, QWidget* parent = nullptr);

    void setMessages(const QVector<Message>& messages);
    void setStatusText(const QString& text);

signals:
    void messageSubmitted(const QString& text);
    void closedByUser();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void applyTheme();
    void render();
    void submit();

    SimIdentity m_viewer;
    SimIdentity m_other;
    bool m_viewerIsMe = true;
    QVector<Message> m_messages;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_content = nullptr;
    QVBoxLayout* m_messagesLayout = nullptr;
    QPlainTextEdit* m_input = nullptr;
    QPushButton* m_sendButton = nullptr;
    QLabel* m_statusPill = nullptr;
    QLabel* m_hint = nullptr;
};

class SimChatSession : public QObject {
    Q_OBJECT
public:
    SimChatSession(const SimIdentity& me, const SimIdentity& peer, const QString& myToken, QWidget* parent = nullptr);
    ~SimChatSession() override;

    void start();

private:
    void loginPeer();
    void startConversation();
    void createWindows();
    void refreshFromServer(std::function<void()> done = nullptr);
    void scheduleNext(int delayMs);
    void sendNext();
    void sendFromWindow(bool fromMe, const QString& content, std::function<void(bool)> done = nullptr);
    void appendLocal(bool fromMe, const QString& content);
    void finish();
    void updateStatusText(const QString& text);
    void checkWindowsClosed();
    bool windowsAlive() const;
    bool senderIsMe(const QString& id) const;

    SimIdentity m_me;
    SimIdentity m_peer;
    QString m_myToken;
    QString m_peerToken;
    QString m_baseUrl;
    QNetworkAccessManager* m_network = nullptr;
    QVector<SimChatWindow::Message> m_messages;
    QString m_historySignature;
    QVector<QPair<bool, QString>> m_script;
    int m_step = 0;
    int m_localId = -1;
    int m_conversationId = 0;
    bool m_live = false;
    bool m_finished = false;
    QPointer<SimChatWindow> m_leftWindow;
    QPointer<SimChatWindow> m_rightWindow;
    QTimer* m_pollTimer = nullptr;
};
