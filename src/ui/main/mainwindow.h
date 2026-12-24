#pragma once

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QVector>
#include <QWidget>

#include "../../models/models.h"

class QSystemTrayIcon;
class ChatWidget;
class FriendsList;
class SettingsWindow;
class DiscoverPage;
class MomentsPage;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    QSize sizeHint() const override;
    void refreshConversations();
    void refreshFriends();
    void refreshProfileSummary();
    void refreshRequestBadge();
    void applyTheme();
    void stopRealtime();
    void openChatWithFriend(int friendUserId);
    void sendChatText(const QString& text);
    void startSimulation(int friendUserId, const QString& friendUsername);

signals:
    void logoutRequested();
    void switchAccountRequested();
    void chatPeerMessageArrived();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    static bool conversationLess(const ConversationInfo& left, const ConversationInfo& right);
    void buildUi();
    void buildRail(QWidget* rail, class QVBoxLayout* railLayout);
    void updateNavState();
    void rebuildConversationList();
    QWidget* buildConversationCard(const ConversationInfo& conversation) const;
    void updateBadge(QLabel* badge, int count);
    void openConversationAt(int index);
    void switchCenterPage(QWidget* page);
    int totalUnreadCount() const;
    void toggleTheme();
    void notifyIncomingMessage(const QJsonObject& eventObject);
    void updateListEmptyState();
    void doRefreshConversations();

    QLabel* m_railAvatar = nullptr;
    QLabel* m_listTitle = nullptr;
    QLabel* m_listUnreadLabel = nullptr;
    QWidget* m_listPanel = nullptr;
    QWidget* m_listEmptyWidget = nullptr;
    QListWidget* m_conversationList = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QPushButton* m_allFilterButton = nullptr;
    QPushButton* m_unreadFilterButton = nullptr;
    QPushButton* m_requestsButton = nullptr;
    QPushButton* m_addFriendButton = nullptr;
    QStackedWidget* m_centerStack = nullptr;
    QToolButton* m_conversationsTab = nullptr;
    QToolButton* m_friendsTab = nullptr;
    QToolButton* m_discoverTab = nullptr;
    QToolButton* m_settingsTab = nullptr;
    QToolButton* m_themeButton = nullptr;
    QLabel* m_conversationsBadge = nullptr;
    QLabel* m_friendsBadge = nullptr;
    QLabel* m_discoverBadge = nullptr;
    QLabel* m_settingsBadge = nullptr;
    ChatWidget* m_chatWidget = nullptr;
    FriendsList* m_friendsWidget = nullptr;
    SettingsWindow* m_settingsWidget = nullptr;
    DiscoverPage* m_discoverWidget = nullptr;
    MomentsPage* m_momentsWidget = nullptr;
    QWidget* m_mePage = nullptr;
    QSystemTrayIcon* m_tray = nullptr;
    QVector<ConversationInfo> m_conversations;
    int m_activeConversationId = 0;
    int m_pendingPeerId = 0;
    int m_pendingRequestCount = 0;
    bool m_filterUnreadOnly = false;
    bool m_handlingSessionExpiry = false;
    bool m_simActive = false;
    int m_simMeIndex = 0;
    QTimer* m_conversationRefreshTimer = nullptr;
    QString m_conversationListSignature;
};
