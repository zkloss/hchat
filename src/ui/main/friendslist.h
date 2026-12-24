#pragma once

#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVector>
#include <QWidget>
#include <functional>

#include "../../models/models.h"

class QFrame;
class QScrollArea;
class QVBoxLayout;

class FriendsList : public QWidget {
    Q_OBJECT
public:
    explicit FriendsList(QWidget* parent = nullptr);

    void refresh();
    void refreshRequestBadge();
    void refreshMyCard();
    void showAddFriendDialog();
    void showFriendRequestsDialog();
    void applyTheme();

signals:
    void friendsChanged();
    void chatRequested(int friendUserId);
    void simulationRequested(int friendUserId, const QString& friendUsername);

private:
    static bool friendOnlineFirstLess(const FriendInfo& left, const FriendInfo& right);
    void rebuildList();
    void rebuildDetail();
    void selectFriend(int userId);
    void refreshRecentChats();
    void fetchFriendRequests(std::function<void(const QVector<FriendRequestInfo>& requests)> callback);
    void showFriendActions(const FriendInfo& friendInfo);
    void copyMyAccount();
    void updateStats();
    void updateRequestBadgeView();
    void applyMyCardView();
    QWidget* buildFriendRow(const FriendInfo& friendInfo);
    QWidget* buildFriendDetail(const FriendInfo& friendInfo);
    QWidget* buildEmptyDetail();
    const FriendInfo* findFriend(int userId) const;
    static QString messagePreview(const QString& content);

    QLabel* m_titleLabel = nullptr;
    QLabel* m_subtitleLabel = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QPushButton* m_addButton = nullptr;

    QFrame* m_listCard = nullptr;
    QLabel* m_listCountLabel = nullptr;
    QPushButton* m_requestsButton = nullptr;
    QLabel* m_requestsHint = nullptr;
    QLabel* m_requestsBadge = nullptr;
    QScrollArea* m_friendScroll = nullptr;
    QWidget* m_friendListHost = nullptr;
    QVBoxLayout* m_friendListLayout = nullptr;
    QHash<int, QPushButton*> m_rowButtons;

    QScrollArea* m_detailScroll = nullptr;
    QWidget* m_detailHost = nullptr;
    QVBoxLayout* m_detailLayout = nullptr;

    QLabel* m_myAvatar = nullptr;
    QLabel* m_myName = nullptr;
    QLabel* m_myAccount = nullptr;

    QVector<FriendInfo> m_friends;
    QVector<ConversationInfo> m_recentChats;
    QString m_myUsername;
    QString m_myNickname;
    QString m_mySignatureText;
    int m_pendingRequestCount = 0;
    int m_selectedFriendId = 0;
};
