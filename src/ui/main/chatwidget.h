#pragma once

#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVector>
#include <QVBoxLayout>
#include <QWidget>

#include "../../models/models.h"

class ChatWidget : public QWidget {
    Q_OBJECT
public:
    explicit ChatWidget(QWidget* parent = nullptr);

    void openConversation(const ConversationInfo& conversation);
    void updateConversationMeta(const ConversationInfo& conversation);
    void addMessage(const MessageInfo& message);
    void applyTheme();
    void stopRealtime();
    void sendTextMessage(const QString& text);

signals:
    void messageSent();
    void contactsRequested();
    void momentsRequested();
    void peerMessageArrived();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void buildUi();
    QWidget* buildEmptyPage();
    QWidget* buildConversationPage();
    void clearMessages();
    void loadInitialHistory();
    void sendMessage();
    void doSendMessage(const QString& typedContent, bool fromInput);
    void showAttachmentMenu();
    void showEmojiPanel();
    void hideAttachPanel();
    void hideEmojiPanel();
    void uploadAndSendAttachment(const QString& path, const QString& title);
    void downloadAttachmentToTemp(const MessageInfo& message, const std::function<void(const QString&)>& onReady);
    void saveAttachmentAs(const MessageInfo& message, const QString& suggestedName);
    void sendImage();
    void sendVideo();
    void sendFile();
    void sendEmoji(const QString& fileName);
    void showMessageActions(QWidget* anchor, const MessageInfo& message);
    void hideMessageActions();
    void forwardMessage(const MessageInfo& message);
    void replyToMessage(const MessageInfo& message);
    void recallMessage(const MessageInfo& message);
    void clearReply();
    QString outgoingContent(const QString& content) const;
    void confirmClearHistory();
    void showDeletedFriendDialog();
    void showSendFailureDialog(const QString& message);
    void scrollToBottom();
    QWidget* buildBubble(const MessageInfo& message);
    QWidget* buildDateSeparator(const QString& dateKey);

    void updateHeader();
    void updateHeaderAvatar();
    void updateSendButtonState();
    void onInputChanged();
    void saveDraft();
    void scheduleDraftSave();
    void restoreDraft();
    void applySearchFilter(const QString& keyword);
    void toggleSearchBar(bool visible);
    void applyPaletteToBubble(QWidget* row);

    ConversationInfo m_currentConversation;
    QStackedWidget* m_stack = nullptr;
    QWidget* m_emptyPage = nullptr;
    QWidget* m_conversationPage = nullptr;
    QWidget* m_headerAvatarWrap = nullptr;
    QLabel* m_headerAvatarLabel = nullptr;
    QLabel* m_headerDot = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QWidget* m_searchBar = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QLabel* m_searchCountLabel = nullptr;
    QToolButton* m_searchToggleButton = nullptr;
    QToolButton* m_searchCloseButton = nullptr;
    QWidget* m_messagesHost = nullptr;
    QVBoxLayout* m_messagesLayout = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QTextEdit* m_input = nullptr;
    QWidget* m_replyBar = nullptr;
    QLabel* m_replyLabel = nullptr;
    QPushButton* m_replyCloseButton = nullptr;
    QToolButton* m_emojiButton = nullptr;
    QToolButton* m_attachButton = nullptr;
    QWidget* m_emojiPanel = nullptr;
    QWidget* m_attachPanel = nullptr;
    QPushButton* m_sendButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    MessageInfo m_replyMessage;
    QVector<MessageInfo> m_messages;
    QVector<QPointer<QWidget>> m_messageRows;
    QTimer* m_typingHideTimer = nullptr;
    QTimer* m_typingDotsTimer = nullptr;
    QTimer* m_draftSaveTimer = nullptr;
    int m_sendButtonState = -1;
    QString m_lastMessageDate;
    int m_lastMessageId = 0;
    int m_historyRequestId = 0;
    bool m_historyLoaded = false;
    bool m_peerTyping = false;
    bool m_suppressMessageAnim = false;
    int m_typingDotsPhase = 0;
    qint64 m_lastTypingSentMs = 0;
};
