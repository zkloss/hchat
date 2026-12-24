#include "friendslist.h"

#include "../../core/appsettings.h"
#include "../../core/networkclient.h"
#include "../common/dialoghelpers.h"
#include "../common/theme.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

namespace {

class AddFriendDialog : public QDialog {
public:
    explicit AddFriendDialog(QWidget* parent = nullptr) : QDialog(parent) {
        const Theme::Palette p = Theme::palette();
        setWindowTitle(QStringLiteral("添加好友"));
        setModal(true);
        enableStandardDialogButtons(*this);
        resize(440, 320);
        setStyleSheet(QString(
            "QDialog { background:%1; }"
            "QLabel { color:%2; background:transparent; }"
            "QLabel#dlgTitle { font-size:16px; font-weight:600; }"
            "QLabel#dlgHint { color:%3; font-size:12px; }"
            "QLabel#fieldLabel { color:%3; font-size:12px; font-weight:500; }"
            "QLineEdit, QPlainTextEdit { background:%4; border:1px solid %5; border-radius:8px; color:%2; font-size:13px; padding:8px 10px; selection-background-color:%6; }"
            "QLineEdit:focus, QPlainTextEdit:focus { border:1px solid %6; }"
            "QPushButton { border-radius:8px; min-height:34px; min-width:84px; padding:0 16px; font-size:13px; font-weight:600; }"
            "QPushButton#cancelButton { background:%1; color:%2; border:1px solid %5; }"
            "QPushButton#cancelButton:hover { background:%7; }"
            "QPushButton#sendButton { background:%8; color:#ffffff; border:none; }"
        ).arg(p.surface, p.text, p.textSecondary, p.inputBg, p.border, p.accent, p.surfaceAlt, p.accent));

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 20, 22, 20);
        layout->setSpacing(10);

        auto* title = new QLabel(QStringLiteral("添加好友"), this);
        title->setObjectName(QStringLiteral("dlgTitle"));
        layout->addWidget(title);

        auto* hint = new QLabel(QStringLiteral("输入对方的用户名、邮箱或昵称进行查找"), this);
        hint->setObjectName(QStringLiteral("dlgHint"));
        layout->addWidget(hint);

        auto* keywordLabel = new QLabel(QStringLiteral("好友账号"), this);
        keywordLabel->setObjectName(QStringLiteral("fieldLabel"));
        layout->addWidget(keywordLabel);

        m_keywordEdit = new QLineEdit(this);
        m_keywordEdit->setPlaceholderText(QStringLiteral("请输入用户名 / 邮箱 / 昵称"));
        layout->addWidget(m_keywordEdit);

        auto* messageLabel = new QLabel(QStringLiteral("附加消息（可选）"), this);
        messageLabel->setObjectName(QStringLiteral("fieldLabel"));
        layout->addWidget(messageLabel);

        m_messageEdit = new QPlainTextEdit(this);
        m_messageEdit->setPlaceholderText(QStringLiteral("我是 xxx，想加你为好友"));
        m_messageEdit->setFixedHeight(84);
        layout->addWidget(m_messageEdit);

        auto* buttonRow = new QHBoxLayout();
        buttonRow->addStretch();
        auto* cancelButton = new QPushButton(QStringLiteral("取消"), this);
        cancelButton->setObjectName(QStringLiteral("cancelButton"));
        buttonRow->addWidget(cancelButton);
        auto* okButton = new QPushButton(QStringLiteral("发送申请"), this);
        okButton->setObjectName(QStringLiteral("sendButton"));
        okButton->setEnabled(false);
        buttonRow->addWidget(okButton);
        layout->addLayout(buttonRow);

        connect(m_keywordEdit, &QLineEdit::textChanged, this, [okButton](const QString& text) {
            okButton->setEnabled(!text.trimmed().isEmpty());
        });
        connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
        connect(okButton, &QPushButton::clicked, this, &QDialog::accept);
        connect(m_keywordEdit, &QLineEdit::returnPressed, this, [this, okButton]() {
            if (!m_keywordEdit->text().trimmed().isEmpty()) {
                okButton->click();
            }
        });
    }

    QString keyword() const { return m_keywordEdit->text().trimmed(); }
    QString message() const { return m_messageEdit->toPlainText().trimmed(); }

private:
    QLineEdit* m_keywordEdit = nullptr;
    QPlainTextEdit* m_messageEdit = nullptr;
};

void showInfoBox(QWidget* parent, QMessageBox::Icon icon, const QString& title, const QString& text) {
    QMessageBox box(icon, title, text, QMessageBox::Ok, parent);
    if (box.button(QMessageBox::Ok)) {
        box.button(QMessageBox::Ok)->setText(QStringLiteral("确定"));
    }
    box.exec();
}

} // namespace

bool FriendsList::friendOnlineFirstLess(const FriendInfo& left, const FriendInfo& right) {
    if (left.status != right.status) {
        return left.status > right.status;
    }

    const QString leftDisplayName = Theme::displayName(left.nickname, left.username);
    const QString rightDisplayName = Theme::displayName(right.nickname, right.username);
    const int compareResult = QString::localeAwareCompare(leftDisplayName, rightDisplayName);
    if (compareResult != 0) {
        return compareResult < 0;
    }
    return left.userId < right.userId;
}

FriendsList::FriendsList(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, false);
    m_myUsername = NetworkClient::instance().username();
    m_myNickname = NetworkClient::instance().nickname();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 页头：标题 + 搜索 + 添加好友
    auto* header = new QFrame(this);
    header->setObjectName(QStringLiteral("friendsHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(4, 8, 4, 8);
    headerLayout->setSpacing(12);

    headerLayout->addWidget(new Theme::PaperDots(header), 0, Qt::AlignVCenter);

    auto* titleColumn = new QVBoxLayout();
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(1);
    m_titleLabel = new QLabel(QStringLiteral("联系人"), header);
    m_titleLabel->setObjectName(QStringLiteral("pageTitle"));
    titleColumn->addWidget(m_titleLabel);
    m_subtitleLabel = new QLabel(QStringLiteral("好友列表"), header);
    m_subtitleLabel->setObjectName(QStringLiteral("pageSubtitle"));
    titleColumn->addWidget(m_subtitleLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    m_searchEdit = new QLineEdit(header);
    m_searchEdit->setObjectName(QStringLiteral("pageSearchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索好友昵称、账号或签名"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(QIcon(), QLineEdit::LeadingPosition);
    m_searchEdit->setFixedWidth(300);
    m_searchEdit->setFixedHeight(36);
    headerLayout->addWidget(m_searchEdit, 0, Qt::AlignVCenter);

    m_addButton = new QPushButton(QStringLiteral("添加好友"), header);
    m_addButton->setObjectName(QStringLiteral("primaryButton"));
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setFixedHeight(36);
    m_addButton->setIconSize(QSize(15, 15));
    headerLayout->addWidget(m_addButton, 0, Qt::AlignVCenter);
    root->addWidget(header);

    // 主体：左侧好友列表 + 右侧好友资料（主从布局）
    auto* body = new QHBoxLayout();
    body->setContentsMargins(2, 4, 2, 8);
    body->setSpacing(14);

    auto* listCard = new QFrame(this);
    listCard->setObjectName(QStringLiteral("friendListCard"));
    listCard->setAttribute(Qt::WA_StyledBackground, true);
    listCard->setFixedWidth(372);
    m_listCard = listCard;
    auto* listCardLayout = new QVBoxLayout(listCard);
    listCardLayout->setContentsMargins(12, 12, 8, 12);
    listCardLayout->setSpacing(8);

    // 新的朋友入口
    m_requestsButton = new QPushButton(listCard);
    m_requestsButton->setObjectName(QStringLiteral("newFriendsRow"));
    m_requestsButton->setCursor(Qt::PointingHandCursor);
    m_requestsButton->setFixedHeight(58);
    auto* newFriendsLayout = new QHBoxLayout(m_requestsButton);
    newFriendsLayout->setContentsMargins(10, 6, 12, 6);
    newFriendsLayout->setSpacing(10);
    auto* newFriendsIcon = new QLabel(m_requestsButton);
    newFriendsIcon->setObjectName(QStringLiteral("newFriendsIcon"));
    newFriendsIcon->setAlignment(Qt::AlignCenter);
    newFriendsIcon->setFixedSize(38, 38);
    newFriendsIcon->setPixmap(Theme::iconPixmap(Theme::Icon::Contacts, QColor(QStringLiteral("#2b2118")), 20));
    newFriendsIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    newFriendsLayout->addWidget(newFriendsIcon);
    auto* newFriendsText = new QVBoxLayout();
    newFriendsText->setContentsMargins(0, 0, 0, 0);
    newFriendsText->setSpacing(1);
    auto* newFriendsTitle = new QLabel(QStringLiteral("新的朋友"), m_requestsButton);
    newFriendsTitle->setObjectName(QStringLiteral("newFriendsTitle"));
    newFriendsTitle->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    newFriendsText->addWidget(newFriendsTitle);
    m_requestsHint = new QLabel(QStringLiteral("暂无新申请"), m_requestsButton);
    m_requestsHint->setObjectName(QStringLiteral("newFriendsSub"));
    m_requestsHint->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    newFriendsText->addWidget(m_requestsHint);
    newFriendsLayout->addLayout(newFriendsText, 1);
    m_requestsBadge = new QLabel(QStringLiteral("0"), m_requestsButton);
    m_requestsBadge->setObjectName(QStringLiteral("requestsBadge"));
    m_requestsBadge->setAlignment(Qt::AlignCenter);
    m_requestsBadge->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    newFriendsLayout->addWidget(m_requestsBadge, 0, Qt::AlignVCenter);
    listCardLayout->addWidget(m_requestsButton);

    auto* listHead = new QHBoxLayout();
    listHead->setContentsMargins(4, 4, 4, 0);
    listHead->setSpacing(8);
    auto* listTitle = new QLabel(QStringLiteral("好友列表"), listCard);
    listTitle->setObjectName(QStringLiteral("boardTitle"));
    listHead->addWidget(listTitle);
    m_listCountLabel = new QLabel(QStringLiteral("0 位"), listCard);
    m_listCountLabel->setObjectName(QStringLiteral("boardCountPill"));
    listHead->addWidget(m_listCountLabel, 0, Qt::AlignVCenter);
    listHead->addStretch();
    listCardLayout->addLayout(listHead);

    m_friendScroll = new QScrollArea(listCard);
    m_friendScroll->setObjectName(QStringLiteral("friendScroll"));
    m_friendScroll->setWidgetResizable(true);
    m_friendScroll->setFrameShape(QFrame::NoFrame);
    m_friendScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_friendScroll->viewport()->setAutoFillBackground(false);
    m_friendListHost = new QWidget(m_friendScroll);
    m_friendListHost->setObjectName(QStringLiteral("friendListHost"));
    m_friendListLayout = new QVBoxLayout(m_friendListHost);
    m_friendListLayout->setContentsMargins(0, 0, 4, 0);
    m_friendListLayout->setSpacing(4);
    m_friendListLayout->addStretch();
    m_friendScroll->setWidget(m_friendListHost);
    listCardLayout->addWidget(m_friendScroll, 1);

    // 我的名片（迷你）
    auto* myMiniCard = new QFrame(listCard);
    myMiniCard->setObjectName(QStringLiteral("myMiniCard"));
    myMiniCard->setAttribute(Qt::WA_StyledBackground, true);
    auto* miniLayout = new QHBoxLayout(myMiniCard);
    miniLayout->setContentsMargins(10, 8, 8, 8);
    miniLayout->setSpacing(10);
    m_myAvatar = new QLabel(myMiniCard);
    m_myAvatar->setAlignment(Qt::AlignCenter);
    m_myAvatar->setFixedSize(36, 36);
    miniLayout->addWidget(m_myAvatar);
    auto* miniText = new QVBoxLayout();
    miniText->setContentsMargins(0, 0, 0, 0);
    miniText->setSpacing(1);
    m_myName = new QLabel(myMiniCard);
    m_myName->setObjectName(QStringLiteral("myMiniName"));
    miniText->addWidget(m_myName);
    m_myAccount = new QLabel(myMiniCard);
    m_myAccount->setObjectName(QStringLiteral("myMiniAccount"));
    miniText->addWidget(m_myAccount);
    miniLayout->addLayout(miniText, 1);
    auto* copyButton = new QPushButton(QStringLiteral("复制"), myMiniCard);
    copyButton->setObjectName(QStringLiteral("miniCopyButton"));
    copyButton->setCursor(Qt::PointingHandCursor);
    copyButton->setFixedHeight(28);
    miniLayout->addWidget(copyButton);
    listCardLayout->addWidget(myMiniCard);

    body->addWidget(listCard, 0);

    // 右侧：好友资料
    m_detailScroll = new QScrollArea(this);
    m_detailScroll->setObjectName(QStringLiteral("friendDetailScroll"));
    m_detailScroll->setWidgetResizable(true);
    m_detailScroll->setFrameShape(QFrame::NoFrame);
    m_detailScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_detailScroll->viewport()->setAutoFillBackground(false);
    m_detailHost = new QWidget(m_detailScroll);
    m_detailHost->setObjectName(QStringLiteral("friendDetailHost"));
    m_detailLayout = new QVBoxLayout(m_detailHost);
    m_detailLayout->setContentsMargins(0, 0, 6, 6);
    m_detailLayout->setSpacing(12);
    m_detailScroll->setWidget(m_detailHost);
    body->addWidget(m_detailScroll, 1);
    root->addLayout(body, 1);

    connect(m_addButton, &QPushButton::clicked, this, &FriendsList::showAddFriendDialog);
    connect(m_requestsButton, &QPushButton::clicked, this, &FriendsList::showFriendRequestsDialog);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &FriendsList::rebuildList);
    connect(copyButton, &QPushButton::clicked, this, &FriendsList::copyMyAccount);

    applyTheme();
    applyMyCardView();
    updateRequestBadgeView();
}

void FriendsList::applyTheme() {
    const Theme::Palette p = Theme::palette();

    QString style = QStringLiteral(
        "#friendsHeader, #friendListHost, #friendDetailHost { background:transparent; border:none; }"
        "QScrollArea#friendScroll, QScrollArea#friendDetailScroll { background:transparent; border:none; }"
        "QScrollArea#friendScroll > QWidget > QWidget, QScrollArea#friendDetailScroll > QWidget > QWidget { background:transparent; }"
        "QScrollBar:vertical { width:8px; background:transparent; margin:2px; }"
        "QScrollBar::handle:vertical { background:%surfaceAlt%; border:1.5px solid %ink%; border-radius:4px; min-height:28px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }"
        "#pageTitle { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "#pageSubtitle { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "#primaryButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:700; }"
        "#primaryButton:hover { background:%accent2%; }"
        "#primaryButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "#pageSearchEdit { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:18px; min-height:32px; padding:0 12px 0 8px; font-size:13px; selection-background-color:%yellow%; selection-color:#2b2118; }"
        "#pageSearchEdit:focus { border:2px solid %accent%; }"
        "#friendListCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QPushButton#newFriendsRow { background:transparent; border:1.5px solid transparent; border-radius:12px; padding:0; text-align:left; }"
        "QPushButton#newFriendsRow:hover { background:%surfaceHover%; border:1.5px solid %hairline%; }"
        "QPushButton#newFriendsRow:pressed { background:%yellow%; border:1.5px solid #2b2118; }"
        "QLabel#newFriendsIcon { background:%yellow%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:11px; }"
        "QLabel#newFriendsTitle { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#newFriendsSub { color:%textSecondary%; font-size:11px; background:transparent; }"
        "QLabel#boardTitle { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#boardCountPill { color:%textSecondary%; background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:9px; padding:1px 8px; font-size:11px; font-weight:700; }"
        "QLabel#requestsBadge { color:%textSecondary%; background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:10px; padding:1px 8px; font-size:11px; font-weight:800; }"
        "QLabel#requestsBadge[hasNew=\"true\"] { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; }"
        "QPushButton#friendRow { background:transparent; border:2px solid transparent; border-radius:12px; padding:0; text-align:left; }"
        "QPushButton#friendRow:hover { background:%surfaceHover%; border:2px solid %hairline%; }"
        "QPushButton#friendRow[selected=\"true\"] { background:%yellow%; border:2px solid #2b2118; border-right:3px solid #2b2118; border-bottom:3px solid #2b2118; }"
        "QLabel#friendRowName { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#friendRowSignature { color:%textSecondary%; font-size:11px; background:transparent; }"
        "QLabel#friendRowStatus { border-radius:8px; padding:0 6px; font-size:10px; font-weight:700; }"
        "QLabel#friendRowStatus[online=\"true\"] { color:#2b2118; background:#fffdf8; border:1.5px solid #2b2118; }"
        "QLabel#friendRowStatus[online=\"false\"] { color:%textMuted%; background:%surfaceAlt%; border:1.5px solid %hairline%; }"
        "QPushButton#friendRow[selected=\"true\"] QLabel#friendRowStatus[online=\"false\"] { color:#2b2118; background:#fffdf8; border:1.5px solid #2b2118; }"
        "QLabel#listEmptyLabel { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QPushButton#listEmptyButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-radius:9px; padding:0 12px; min-height:28px; font-size:12px; font-weight:700; }"
        "QPushButton#listEmptyButton:hover { background:%yellow%; color:#2b2118; }"
        "#myMiniCard { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:11px; }"
        "QLabel#myMiniName { color:%ink%; font-size:12px; font-weight:800; background:transparent; }"
        "QLabel#myMiniAccount { color:%textSecondary%; font-size:11px; background:transparent; }"
        "QPushButton#miniCopyButton { background:%surface%; color:%ink%; border:1.5px solid %ink%; border-radius:8px; padding:0 10px; font-size:11px; font-weight:700; }"
        "QPushButton#miniCopyButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#miniCopyButton:pressed { background:%yellow%; color:#2b2118; }"
        "QFrame#friendProfileCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QFrame#friendProfileBanner { background:%winBar%; border:none; border-bottom:2px solid %ink%; border-top-left-radius:12px; border-top-right-radius:12px; }"
        "QLabel#friendBannerTitle { color:%ink%; font-size:12px; font-weight:800; background:transparent; }"
        "QLabel#friendBannerTag { color:%textMuted%; font-size:10px; font-weight:700; background:transparent; }"
        "QLabel#friendProfileName { color:%ink%; font-size:22px; font-weight:800; background:transparent; }"
        "QLabel#friendProfileAccount { color:%textSecondary%; font-size:12px; font-weight:600; background:transparent; }"
        "QLabel#friendProfileSignature { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QLabel#friendProfileStatus { border-radius:9px; padding:0 8px; font-size:11px; font-weight:700; }"
        "QLabel#friendProfileStatus[online=\"true\"] { color:#2b2118; background:%yellow%; border:1.5px solid #2b2118; }"
        "QLabel#friendProfileStatus[online=\"false\"] { color:%textMuted%; background:%surfaceAlt%; border:1.5px solid %hairline%; }"
        "#sideCard { background:%surface%; border:2px solid %ink%; border-radius:14px; }"
        "QLabel#sideHeading { color:%ink%; font-size:14px; font-weight:800; background:transparent; }"
        "QLabel#sideDesc { color:%textSecondary%; font-size:12px; background:transparent; }"
        "QLabel#detailInfoKey { color:%textMuted%; font-size:12px; font-weight:600; background:transparent; }"
        "QLabel#detailInfoValue { color:%ink%; font-size:13px; background:transparent; }"
        "QFrame#detailDivider { background:%hairline%; border:none; }"
        "QFrame#detailInfoTile { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:12px; }"
        "QFrame#detailChatBox { background:%surfaceAlt%; border:1.5px solid %hairline%; border-radius:12px; }"
        "QLabel#detailChatPreview { color:%ink%; font-size:13px; background:transparent; }"
        "QLabel#detailChatTime { color:%textMuted%; font-size:11px; font-weight:600; background:transparent; }"
        "QLabel#detailEmptyIcon { background:%yellow%; border:2px solid %ink%; border-right:4px solid %ink%; border-bottom:4px solid %ink%; border-radius:16px; }"
        "QLabel#detailEmptyTitle { color:%ink%; font-size:18px; font-weight:800; background:transparent; }"
        "QLabel#detailEmptyHint { color:%textSecondary%; font-size:13px; background:transparent; }"
        "QPushButton#detailPrimaryButton { background:%accent%; color:#fffdf8; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:800; }"
        "QPushButton#detailPrimaryButton:hover { background:%accent2%; }"
        "QPushButton#detailPrimaryButton:pressed { background:%accent2%; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#detailSecondaryButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 16px; font-size:13px; font-weight:800; }"
        "QPushButton#detailSecondaryButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#detailSecondaryButton:pressed { background:%yellow%; color:#2b2118; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
        "QPushButton#sideActionButton { background:%surface%; color:%ink%; border:2px solid %ink%; border-right:3px solid %ink%; border-bottom:3px solid %ink%; border-radius:10px; padding:0 12px; font-size:12px; font-weight:700; }"
        "QPushButton#sideActionButton:hover { background:%yellow%; color:#2b2118; }"
        "QPushButton#sideActionButton:pressed { background:%yellow%; color:#2b2118; border-right:1px solid %ink%; border-bottom:1px solid %ink%; }"
    );
    style.replace(QStringLiteral("%surfaceAlt%"), p.surfaceAlt);
    style.replace(QStringLiteral("%surfaceHover%"), p.surfaceHover);
    style.replace(QStringLiteral("%surface%"), p.surface);
    style.replace(QStringLiteral("%yellow%"), p.yellow);
    style.replace(QStringLiteral("%winBar%"), p.winBar);
    style.replace(QStringLiteral("%hairline%"), p.hairline);
    style.replace(QStringLiteral("%textMuted%"), p.textMuted);
    style.replace(QStringLiteral("%ink%"), p.text);
    style.replace(QStringLiteral("%textSecondary%"), p.textSecondary);
    style.replace(QStringLiteral("%accent2%"), p.accent2);
    style.replace(QStringLiteral("%accent%"), p.accent);
    setStyleSheet(style);

    if (m_searchEdit && !m_searchEdit->actions().isEmpty()) {
        m_searchEdit->actions().first()->setIcon(Theme::icon(Theme::Icon::Search, QColor(p.textMuted), 15));
    }
    if (m_addButton) {
        m_addButton->setIcon(Theme::icon(Theme::Icon::Plus, QColor(QStringLiteral("#fffdf8")), 15));
    }
    QPalette pal = m_searchEdit->palette();
    pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
    pal.setColor(QPalette::Text, QColor(p.text));
    m_searchEdit->setPalette(pal);

    if (m_listCard) {
        Theme::applyPaperShadow(m_listCard, 4, 4, 40);
    }
    rebuildList();
    applyMyCardView();
    updateRequestBadgeView();
}

void FriendsList::refresh() {
    refreshRequestBadge();
    refreshMyCard();
    refreshRecentChats();
    NetworkClient::instance().get("/api/friends", [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }

        m_friends.clear();
        const QJsonArray array = response.value("data").toArray();
        for (const QJsonValue& value : array) {
            m_friends.append(friendFromJson(value.toObject()));
        }
        std::sort(m_friends.begin(), m_friends.end(), &FriendsList::friendOnlineFirstLess);
        if (!findFriend(m_selectedFriendId)) {
            m_selectedFriendId = m_friends.isEmpty() ? 0 : m_friends.first().userId;
        }
        rebuildList();
        rebuildDetail();
    });
}

void FriendsList::refreshRequestBadge() {
    if (!NetworkClient::instance().isLoggedIn()) {
        return;
    }
    NetworkClient::instance().get("/api/friend-requests/count", [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }
        m_pendingRequestCount = response.value("data").toObject().value("count").toInt();
        updateRequestBadgeView();
    });
}

void FriendsList::updateRequestBadgeView() {
    if (!m_requestsBadge) {
        return;
    }
    m_requestsBadge->setText(m_pendingRequestCount > 99 ? QStringLiteral("99+") : QString::number(m_pendingRequestCount));
    const bool hasNew = m_pendingRequestCount > 0;
    if (m_requestsBadge->property("hasNew").toBool() != hasNew) {
        m_requestsBadge->setProperty("hasNew", hasNew);
        m_requestsBadge->style()->unpolish(m_requestsBadge);
        m_requestsBadge->style()->polish(m_requestsBadge);
    }
    if (m_requestsHint) {
        m_requestsHint->setText(hasNew
            ? QStringLiteral("%1 条新的好友申请，点击处理").arg(m_pendingRequestCount)
            : QStringLiteral("暂无新申请"));
    }
}

void FriendsList::refreshMyCard() {
    m_myUsername = NetworkClient::instance().username();
    m_myNickname = NetworkClient::instance().nickname();
    applyMyCardView();
    if (!NetworkClient::instance().isLoggedIn()) {
        return;
    }
    NetworkClient::instance().get("/api/profile", [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }
        const QJsonObject data = response.value("data").toObject();
        const QString username = data.value("username").toString();
        const QString nickname = data.value("nickname").toString();
        if (!username.isEmpty()) {
            m_myUsername = username;
        }
        if (!nickname.isEmpty()) {
            m_myNickname = nickname;
        }
        m_mySignatureText = data.value("signature").toString();
        applyMyCardView();
    });
}

void FriendsList::applyMyCardView() {
    if (!m_myAvatar || !m_myName || !m_myAccount) {
        return;
    }
    const QString displayName = Theme::displayName(m_myNickname, m_myUsername);
    const QString seed = m_myUsername.isEmpty() ? displayName : m_myUsername;
    m_myAvatar->setText(displayName.isEmpty() ? QStringLiteral("我") : displayName.left(1).toUpper());
    m_myAvatar->setStyleSheet(Theme::avatarStyle(seed.isEmpty() ? QStringLiteral("me") : seed, 36, 13));
    m_myName->setText(displayName.isEmpty() ? QStringLiteral("当前用户") : displayName);
    m_myAccount->setText(m_myUsername.isEmpty() ? QStringLiteral("未登录") : QStringLiteral("@%1").arg(m_myUsername));
    if (m_myName->parentWidget()) {
        m_myName->parentWidget()->setToolTip(m_mySignatureText.trimmed().isEmpty()
            ? QStringLiteral("还没有签名，去「我」里写一句吧。")
            : m_mySignatureText);
    }
}

void FriendsList::copyMyAccount() {
    const QString account = m_myUsername.trimmed();
    if (account.isEmpty()) {
        Theme::showToast(this, QStringLiteral("还没有获取到账号，请稍后再试"));
        return;
    }
    QApplication::clipboard()->setText(account);
    Theme::showToast(this, QStringLiteral("账号已复制：@%1").arg(account));
}

void FriendsList::refreshRecentChats() {
    if (!NetworkClient::instance().isLoggedIn()) {
        m_recentChats.clear();
        rebuildDetail();
        return;
    }
    NetworkClient::instance().get(QStringLiteral("/api/conversations"), [this](bool ok, const QJsonObject& response) {
        if (!ok || response.value("code").toInt(-1) != 0) {
            return;
        }
        m_recentChats.clear();
        const QJsonArray array = response.value("data").toArray();
        for (const QJsonValue& value : array) {
            if (m_recentChats.size() >= 30) {
                break;
            }
            m_recentChats.append(conversationFromJson(value.toObject()));
        }
        rebuildDetail();
    });
}

void FriendsList::updateStats() {
    if (!m_subtitleLabel) {
        return;
    }
    int online = 0;
    for (const FriendInfo& info : m_friends) {
        if (info.status == 1) {
            ++online;
        }
    }
    m_subtitleLabel->setText(m_friends.isEmpty()
        ? QStringLiteral("还没有好友")
        : QStringLiteral("%1 位好友 · %2 位在线").arg(m_friends.size()).arg(online));
}

const FriendInfo* FriendsList::findFriend(int userId) const {
    for (const FriendInfo& info : m_friends) {
        if (info.userId == userId) {
            return &info;
        }
    }
    return nullptr;
}

QString FriendsList::messagePreview(const QString& rawContent) {
    QString content = rawContent.trimmed();
    if (content == QStringLiteral("[recalled]")) {
        return QStringLiteral("已撤回一条消息");
    }
    static const QString replyPrefix = QStringLiteral("[reply:");
    if (content.startsWith(replyPrefix)) {
        const int end = content.indexOf(QLatin1Char(']'));
        if (end > 0) {
            content = content.mid(end + 1).trimmed();
        }
    }
    if (content.startsWith(QStringLiteral("[emoji:"))) {
        return QStringLiteral("[表情]");
    }
    if (content.startsWith(QStringLiteral("[file]"))) {
        return QStringLiteral("[文件]");
    }
    return content.simplified();
}

QWidget* FriendsList::buildFriendRow(const FriendInfo& friendInfo) {
    auto* row = new QPushButton(m_friendListHost);
    row->setObjectName(QStringLiteral("friendRow"));
    row->setCursor(Qt::PointingHandCursor);
    row->setFixedHeight(66);
    row->setProperty("selected", friendInfo.userId == m_selectedFriendId);

    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(11);

    const QString displayName = Theme::displayName(friendInfo.nickname, friendInfo.username);
    const QString seed = friendInfo.username.isEmpty() ? displayName : friendInfo.username;
    const bool online = friendInfo.status == 1;

    auto* avatarWrap = new QWidget(row);
    avatarWrap->setFixedSize(42, 42);
    avatarWrap->setStyleSheet(QStringLiteral("background:transparent;"));
    avatarWrap->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto* avatar = new QLabel(displayName.left(1).toUpper(), avatarWrap);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(42, 42);
    avatar->setStyleSheet(Theme::avatarStyle(seed, 42, 15));
    avatar->move(0, 0);
    avatar->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto* dot = new QLabel(avatarWrap);
    dot->setFixedSize(11, 11);
    dot->setStyleSheet(QString("QLabel { background:%1; border:2px solid %2; border-radius:6px; }")
        .arg(online ? QStringLiteral("#5fb55a") : Theme::palette().textMuted, Theme::palette().surface));
    dot->move(31, 31);
    dot->raise();
    dot->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    layout->addWidget(avatarWrap);

    auto* textColumn = new QVBoxLayout();
    textColumn->setContentsMargins(0, 0, 0, 0);
    textColumn->setSpacing(3);
    auto* nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(6);
    auto* name = new QLabel(displayName, row);
    name->setObjectName(QStringLiteral("friendRowName"));
    name->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    nameRow->addWidget(name, 0, Qt::AlignVCenter);
    auto* status = new QLabel(online ? QStringLiteral("在线") : QStringLiteral("离线"), row);
    status->setObjectName(QStringLiteral("friendRowStatus"));
    status->setProperty("online", online);
    status->setAlignment(Qt::AlignCenter);
    status->setFixedHeight(18);
    status->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    nameRow->addWidget(status, 0, Qt::AlignVCenter);
    nameRow->addStretch();
    textColumn->addLayout(nameRow);

    const QString signatureText = friendInfo.signature.trimmed().isEmpty()
        ? QStringLiteral("还没有设置签名")
        : friendInfo.signature.trimmed();
    auto* signature = new QLabel(row);
    signature->setObjectName(QStringLiteral("friendRowSignature"));
    signature->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    signature->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    QFont previewFont = signature->font();
    previewFont.setPixelSize(11);
    signature->setText(QFontMetrics(previewFont).elidedText(signatureText.simplified(), Qt::ElideRight, 214));
    signature->setToolTip(signatureText);
    textColumn->addWidget(signature);
    layout->addLayout(textColumn, 1);

    const int userId = friendInfo.userId;
    connect(row, &QPushButton::clicked, this, [this, userId]() { selectFriend(userId); });
    return row;
}

void FriendsList::rebuildList() {
    if (!m_friendListLayout) {
        return;
    }
    while (QLayoutItem* item = m_friendListLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    m_rowButtons.clear();

    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    int visibleCount = 0;
    for (const FriendInfo& friendInfo : m_friends) {
        const QString haystack = friendInfo.nickname + QLatin1Char(' ') + friendInfo.username + QLatin1Char(' ') + friendInfo.signature;
        if (!keyword.isEmpty() && !haystack.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        QWidget* row = buildFriendRow(friendInfo);
        m_friendListLayout->addWidget(row);
        m_rowButtons.insert(friendInfo.userId, static_cast<QPushButton*>(row));
        ++visibleCount;
    }

    if (visibleCount == 0) {
        auto* emptyLabel = new QLabel(m_friends.isEmpty()
            ? QStringLiteral("还没有好友，点右上角「添加好友」搜一搜吧。")
            : QStringLiteral("没有找到匹配的好友，换个关键词试试。"), m_friendListHost);
        emptyLabel->setObjectName(QStringLiteral("listEmptyLabel"));
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setWordWrap(true);
        m_friendListLayout->addWidget(emptyLabel);
        if (!m_friends.isEmpty()) {
            auto* clearButton = new QPushButton(QStringLiteral("清空搜索"), m_friendListHost);
            clearButton->setObjectName(QStringLiteral("listEmptyButton"));
            clearButton->setCursor(Qt::PointingHandCursor);
            clearButton->setFixedHeight(30);
            connect(clearButton, &QPushButton::clicked, this, [this]() {
                if (m_searchEdit) {
                    m_searchEdit->clear();
                }
            });
            m_friendListLayout->addWidget(clearButton, 0, Qt::AlignHCenter);
        }
    }
    m_friendListLayout->addStretch();

    if (m_listCountLabel) {
        m_listCountLabel->setText(QStringLiteral("%1 位").arg(visibleCount));
    }
    updateStats();
}

void FriendsList::selectFriend(int userId) {
    if (m_selectedFriendId == userId) {
        return;
    }
    m_selectedFriendId = userId;
    for (auto it = m_rowButtons.begin(); it != m_rowButtons.end(); ++it) {
        QPushButton* row = it.value();
        if (!row) {
            continue;
        }
        row->setProperty("selected", it.key() == userId);
        row->style()->unpolish(row);
        row->style()->polish(row);
        row->update();
    }
    rebuildDetail();
}

QWidget* FriendsList::buildFriendDetail(const FriendInfo& friendInfo) {
    const bool online = friendInfo.status == 1;
    const QString displayName = Theme::displayName(friendInfo.nickname, friendInfo.username);
    const QString seed = friendInfo.username.isEmpty() ? displayName : friendInfo.username;

    auto* panel = new QFrame(m_detailHost);
    panel->setObjectName(QStringLiteral("friendProfileCard"));
    panel->setAttribute(Qt::WA_StyledBackground, true);
    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->setSpacing(0);

    auto* banner = new QFrame(panel);
    banner->setObjectName(QStringLiteral("friendProfileBanner"));
    banner->setAttribute(Qt::WA_StyledBackground, true);
    banner->setFixedHeight(44);
    auto* bannerLayout = new QHBoxLayout(banner);
    bannerLayout->setContentsMargins(16, 0, 16, 0);
    bannerLayout->setSpacing(8);
    bannerLayout->addWidget(new Theme::PaperDots(banner), 0, Qt::AlignVCenter);
    auto* bannerTitle = new QLabel(QStringLiteral("好友资料"), banner);
    bannerTitle->setObjectName(QStringLiteral("friendBannerTitle"));
    bannerLayout->addWidget(bannerTitle);
    bannerLayout->addStretch();
    auto* bannerTag = new QLabel(QStringLiteral("FRIEND PROFILE"), banner);
    bannerTag->setObjectName(QStringLiteral("friendBannerTag"));
    bannerLayout->addWidget(bannerTag);
    panelLayout->addWidget(banner);

    auto* bodyWrap = new QWidget(panel);
    bodyWrap->setObjectName(QStringLiteral("friendDetailHost"));
    auto* bodyLayout = new QVBoxLayout(bodyWrap);
    bodyLayout->setContentsMargins(24, 22, 24, 22);
    bodyLayout->setSpacing(0);

    // 顶部：头像 + 基础资料 + 操作按钮
    auto* topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(18);

    auto* avatarWrap = new QWidget(bodyWrap);
    avatarWrap->setFixedSize(84, 84);
    avatarWrap->setStyleSheet(QStringLiteral("background:transparent;"));
    auto* avatar = new QLabel(displayName.left(1).toUpper(), avatarWrap);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(84, 84);
    avatar->setStyleSheet(Theme::avatarStyle(seed, 84, 30));
    avatar->move(0, 0);
    auto* dot = new QLabel(avatarWrap);
    dot->setFixedSize(16, 16);
    dot->setStyleSheet(QString("QLabel { background:%1; border:2px solid %2; border-radius:8px; }")
        .arg(online ? QStringLiteral("#5fb55a") : Theme::palette().textMuted, Theme::palette().surface));
    dot->move(66, 66);
    dot->raise();
    topRow->addWidget(avatarWrap, 0, Qt::AlignVCenter);

    auto* infoColumn = new QVBoxLayout();
    infoColumn->setContentsMargins(0, 0, 0, 0);
    infoColumn->setSpacing(6);
    auto* nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(10);
    auto* name = new QLabel(displayName, bodyWrap);
    name->setObjectName(QStringLiteral("friendProfileName"));
    nameRow->addWidget(name, 0, Qt::AlignVCenter);
    auto* status = new QLabel(online ? QStringLiteral("在线") : QStringLiteral("离线"), bodyWrap);
    status->setObjectName(QStringLiteral("friendProfileStatus"));
    status->setProperty("online", online);
    status->setAlignment(Qt::AlignCenter);
    status->setFixedHeight(22);
    nameRow->addWidget(status, 0, Qt::AlignVCenter);
    nameRow->addStretch();
    infoColumn->addLayout(nameRow);
    auto* account = new QLabel(QStringLiteral("@%1").arg(friendInfo.username), bodyWrap);
    account->setObjectName(QStringLiteral("friendProfileAccount"));
    infoColumn->addWidget(account);
    const QString signatureText = friendInfo.signature.trimmed().isEmpty()
        ? QStringLiteral("这个人很懒，还没有设置签名。")
        : friendInfo.signature.trimmed();
    auto* signature = new QLabel(QStringLiteral("“%1”").arg(signatureText), bodyWrap);
    signature->setObjectName(QStringLiteral("friendProfileSignature"));
    signature->setWordWrap(true);
    signature->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    infoColumn->addWidget(signature);
    topRow->addLayout(infoColumn, 1);

    auto* actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(10);
    auto* chatButton = new QPushButton(QStringLiteral("发消息"), bodyWrap);
    chatButton->setObjectName(QStringLiteral("detailPrimaryButton"));
    chatButton->setCursor(Qt::PointingHandCursor);
    chatButton->setFixedHeight(38);
    chatButton->setIcon(Theme::icon(Theme::Icon::Chat, QColor(QStringLiteral("#fffdf8")), 14));
    chatButton->setIconSize(QSize(14, 14));
    actionRow->addWidget(chatButton);
    auto* moreButton = new QPushButton(QStringLiteral("更多操作"), bodyWrap);
    moreButton->setObjectName(QStringLiteral("detailSecondaryButton"));
    moreButton->setCursor(Qt::PointingHandCursor);
    moreButton->setFixedHeight(38);
    actionRow->addWidget(moreButton);
    auto* simButton = new QPushButton(QStringLiteral("模拟对话"), bodyWrap);
    simButton->setObjectName(QStringLiteral("detailSecondaryButton"));
    simButton->setCursor(Qt::PointingHandCursor);
    simButton->setFixedHeight(38);
    simButton->setToolTip(QStringLiteral("以好友账号打开第二个独立客户端窗口，并自动演示双端实时对话"));
    actionRow->addWidget(simButton);
    topRow->addLayout(actionRow, 0);
    bodyLayout->addLayout(topRow);

    bodyLayout->addSpacing(22);

    // 好友信息
    auto* infoHead = new QHBoxLayout();
    infoHead->setContentsMargins(0, 0, 0, 0);
    infoHead->setSpacing(8);
    infoHead->addWidget(new Theme::PaperDots(bodyWrap), 0, Qt::AlignVCenter);
    auto* infoTitle = new QLabel(QStringLiteral("好友信息"), bodyWrap);
    infoTitle->setObjectName(QStringLiteral("sideHeading"));
    infoHead->addWidget(infoTitle);
    infoHead->addStretch();
    bodyLayout->addLayout(infoHead);
    bodyLayout->addSpacing(12);

    auto* infoRow = new QHBoxLayout();
    infoRow->setContentsMargins(0, 0, 0, 0);
    infoRow->setSpacing(14);
    auto addInfoTile = [bodyWrap, infoRow](const QString& key, const QString& value) {
        auto* tile = new QFrame(bodyWrap);
        tile->setObjectName(QStringLiteral("detailInfoTile"));
        tile->setAttribute(Qt::WA_StyledBackground, true);
        auto* tileLayout = new QVBoxLayout(tile);
        tileLayout->setContentsMargins(14, 11, 14, 12);
        tileLayout->setSpacing(5);
        auto* keyLabel = new QLabel(key, tile);
        keyLabel->setObjectName(QStringLiteral("detailInfoKey"));
        tileLayout->addWidget(keyLabel);
        auto* valueLabel = new QLabel(value, tile);
        valueLabel->setObjectName(QStringLiteral("detailInfoValue"));
        valueLabel->setWordWrap(true);
        valueLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        tileLayout->addWidget(valueLabel);
        infoRow->addWidget(tile, 1);
    };
    addInfoTile(QStringLiteral("账号"), QStringLiteral("@%1").arg(friendInfo.username));
    addInfoTile(QStringLiteral("在线状态"), online
        ? QStringLiteral("在线 · 现在可以收到消息")
        : QStringLiteral("离线 · 消息会在对方上线后送达"));
    addInfoTile(QStringLiteral("好友关系"), QStringLiteral("已是好友 · 可在「更多操作」里删除"));
    bodyLayout->addLayout(infoRow);

    bodyLayout->addSpacing(22);

    // 最近聊天
    auto* chatHead = new QHBoxLayout();
    chatHead->setContentsMargins(0, 0, 0, 0);
    chatHead->setSpacing(8);
    chatHead->addWidget(new Theme::PaperDots(bodyWrap), 0, Qt::AlignVCenter);
    auto* chatTitle = new QLabel(QStringLiteral("最近聊天"), bodyWrap);
    chatTitle->setObjectName(QStringLiteral("sideHeading"));
    chatHead->addWidget(chatTitle);
    chatHead->addStretch();
    bodyLayout->addLayout(chatHead);
    bodyLayout->addSpacing(12);

    auto* chatBox = new QFrame(bodyWrap);
    chatBox->setObjectName(QStringLiteral("detailChatBox"));
    chatBox->setAttribute(Qt::WA_StyledBackground, true);
    auto* chatBoxLayout = new QVBoxLayout(chatBox);
    chatBoxLayout->setContentsMargins(14, 12, 14, 14);
    chatBoxLayout->setSpacing(10);

    const ConversationInfo* recent = nullptr;
    for (const ConversationInfo& conversation : m_recentChats) {
        if (conversation.peerId == friendInfo.userId) {
            recent = &conversation;
            break;
        }
    }
    if (recent) {
        auto* previewRow = new QHBoxLayout();
        previewRow->setContentsMargins(0, 0, 0, 0);
        previewRow->setSpacing(8);
        const QString preview = recent->lastContent.trimmed().isEmpty()
            ? QStringLiteral("还没有消息，打个招呼吧")
            : messagePreview(recent->lastContent);
        auto* previewLabel = new QLabel(QStringLiteral("“%1”").arg(preview), chatBox);
        previewLabel->setObjectName(QStringLiteral("detailChatPreview"));
        previewLabel->setWordWrap(true);
        previewLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        previewRow->addWidget(previewLabel, 1);
        auto* timeLabel = new QLabel(recent->lastTime.trimmed(), chatBox);
        timeLabel->setObjectName(QStringLiteral("detailChatTime"));
        previewRow->addWidget(timeLabel, 0, Qt::AlignTop);
        chatBoxLayout->addLayout(previewRow);
    } else {
        auto* noChat = new QLabel(QStringLiteral("还没有聊过天，发条消息打个招呼吧。"), chatBox);
        noChat->setObjectName(QStringLiteral("sideDesc"));
        noChat->setWordWrap(true);
        chatBoxLayout->addWidget(noChat);
    }
    auto* openChatButton = new QPushButton(recent ? QStringLiteral("打开会话") : QStringLiteral("发条消息"), chatBox);
    openChatButton->setObjectName(QStringLiteral("sideActionButton"));
    openChatButton->setCursor(Qt::PointingHandCursor);
    openChatButton->setFixedHeight(34);
    chatBoxLayout->addWidget(openChatButton, 0, Qt::AlignLeft);
    bodyLayout->addWidget(chatBox);
    bodyLayout->addStretch(1);

    panelLayout->addWidget(bodyWrap, 1);

    const int friendUserId = friendInfo.userId;
    const FriendInfo friendCopy = friendInfo;
    connect(chatButton, &QPushButton::clicked, this, [this, friendUserId]() { emit chatRequested(friendUserId); });
    connect(openChatButton, &QPushButton::clicked, this, [this, friendUserId]() { emit chatRequested(friendUserId); });
    connect(moreButton, &QPushButton::clicked, this, [this, friendCopy]() { showFriendActions(friendCopy); });
    connect(simButton, &QPushButton::clicked, this, [this, friendCopy]() {
        emit simulationRequested(friendCopy.userId, friendCopy.username);
    });
    return panel;
}

QWidget* FriendsList::buildEmptyDetail() {
    auto* host = new QWidget(m_detailHost);
    host->setObjectName(QStringLiteral("friendDetailHost"));
    auto* layout = new QVBoxLayout(host);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(10);
    layout->addStretch(1);
    auto* icon = new QLabel(host);
    icon->setObjectName(QStringLiteral("detailEmptyIcon"));
    icon->setAlignment(Qt::AlignCenter);
    icon->setFixedSize(64, 64);
    icon->setPixmap(Theme::iconPixmap(Theme::Icon::Contacts, QColor(QStringLiteral("#2b2118")), 30));
    layout->addWidget(icon, 0, Qt::AlignHCenter);
    auto* title = new QLabel(QStringLiteral("还没有好友"), host);
    title->setObjectName(QStringLiteral("detailEmptyTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    auto* hint = new QLabel(QStringLiteral("搜索对方的账号或昵称发出好友申请，同意后就会出现在这里。"), host);
    hint->setObjectName(QStringLiteral("detailEmptyHint"));
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(hint);
    auto* actions = new QHBoxLayout();
    actions->setContentsMargins(0, 8, 0, 0);
    actions->setSpacing(10);
    actions->addStretch();
    auto* addButton = new QPushButton(QStringLiteral("添加好友"), host);
    addButton->setObjectName(QStringLiteral("detailPrimaryButton"));
    addButton->setIcon(Theme::icon(Theme::Icon::Plus, QColor(QStringLiteral("#fffdf8")), 14));
    addButton->setIconSize(QSize(14, 14));
    addButton->setCursor(Qt::PointingHandCursor);
    addButton->setFixedHeight(36);
    connect(addButton, &QPushButton::clicked, this, &FriendsList::showAddFriendDialog);
    actions->addWidget(addButton);
    auto* copyButton = new QPushButton(QStringLiteral("复制我的账号"), host);
    copyButton->setObjectName(QStringLiteral("detailSecondaryButton"));
    copyButton->setCursor(Qt::PointingHandCursor);
    copyButton->setFixedHeight(36);
    connect(copyButton, &QPushButton::clicked, this, &FriendsList::copyMyAccount);
    actions->addWidget(copyButton);
    actions->addStretch();
    layout->addLayout(actions);
    layout->addStretch(1);
    return host;
}

void FriendsList::rebuildDetail() {
    if (!m_detailLayout) {
        return;
    }
    while (QLayoutItem* item = m_detailLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    const FriendInfo* selected = findFriend(m_selectedFriendId);
    if (!selected && !m_friends.isEmpty()) {
        m_selectedFriendId = m_friends.first().userId;
        selected = findFriend(m_selectedFriendId);
    }
    if (selected) {
        QWidget* detail = buildFriendDetail(*selected);
        detail->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_detailLayout->addWidget(detail, 1);
    } else {
        m_detailLayout->addWidget(buildEmptyDetail(), 1);
    }
}

void FriendsList::fetchFriendRequests(std::function<void(const QVector<FriendRequestInfo>& requests)> callback) {
    NetworkClient::instance().get("/api/friend-requests", [this, callback](bool ok, const QJsonObject& response) {
        QVector<FriendRequestInfo> requests;
        if (!ok || response.value("code").toInt(-1) != 0) {
            showInfoBox(this, QMessageBox::Warning, QStringLiteral("获取失败"),
                response.value("msg").toString(QStringLiteral("暂时无法获取好友申请。")));
            if (callback) {
                callback(requests);
            }
            return;
        }

        const QJsonArray array = response.value("data").toArray();
        for (const QJsonValue& value : array) {
            requests.append(friendRequestFromJson(value.toObject()));
        }
        if (callback) {
            callback(requests);
        }
    });
}

void FriendsList::showAddFriendDialog() {
    AddFriendDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString keyword = dialog.keyword();
    const QString requestMessage = dialog.message().isEmpty()
        ? QStringLiteral("来自 HChat 桌面端的好友申请")
        : dialog.message();
    const QString path = "/api/user/search?q=" + QString::fromUtf8(QUrl::toPercentEncoding(keyword));

    NetworkClient::instance().get(path, [this, requestMessage](bool okSearch, const QJsonObject& response) {
        if (!okSearch || response.value("code").toInt(-1) != 0) {
            showInfoBox(this, QMessageBox::Warning, QStringLiteral("搜索失败"),
                response.value("msg").toString(QStringLiteral("无法搜索用户。")));
            return;
        }

        const QJsonArray results = response.value("data").toArray();
        if (results.isEmpty()) {
            showInfoBox(this, QMessageBox::Information, QStringLiteral("没有找到用户"),
                QStringLiteral("没有找到匹配的用户，请检查账号是否输入正确。"));
            return;
        }

        const QJsonObject target = results.first().toObject();
        const QString displayName = Theme::displayName(target.value("nickname").toString(), target.value("username").toString());
        const QString signature = target.value("signature").toString();
        const QString confirmText = signature.isEmpty()
            ? QStringLiteral("找到用户：%1（@%2）\n现在发送好友申请吗？").arg(displayName, target.value("username").toString())
            : QStringLiteral("找到用户：%1（@%2）\n签名：%3\n\n现在发送好友申请吗？")
                .arg(displayName, target.value("username").toString(), signature);
        QMessageBox confirmBox(QMessageBox::Question, QStringLiteral("确认发送"), confirmText, QMessageBox::Yes | QMessageBox::No, this);
        confirmBox.button(QMessageBox::Yes)->setText(QStringLiteral("发送"));
        confirmBox.button(QMessageBox::No)->setText(QStringLiteral("取消"));
        if (confirmBox.exec() != QMessageBox::Yes) {
            return;
        }

        QJsonObject payload;
        payload.insert("friend_id", target.value("id").toInt());
        payload.insert("message", requestMessage);

        NetworkClient::instance().post("/api/friend-requests", payload, [this](bool okAdd, const QJsonObject& addResponse) {
            if (!okAdd || addResponse.value("code").toInt(-1) != 0) {
                showInfoBox(this, QMessageBox::Warning, QStringLiteral("发送失败"),
                    addResponse.value("msg").toString(QStringLiteral("好友申请发送失败。")));
                return;
            }
            showInfoBox(this, QMessageBox::Information, QStringLiteral("已发送"),
                addResponse.value("msg").toString(QStringLiteral("好友申请已发送，请等待对方处理。")));
        });
    });
}

void FriendsList::showFriendRequestsDialog() {
    fetchFriendRequests([this](const QVector<FriendRequestInfo>& requests) {
        const Theme::Palette p = Theme::palette();
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("好友申请"));
        dialog.setModal(true);
        enableStandardDialogButtons(dialog);
        dialog.resize(600, 480);
        dialog.setStyleSheet(QString(
            "QDialog { background:%1; }"
            "QLabel#dlgTitle { color:%2; font-size:16px; font-weight:600; background:transparent; }"
            "QLabel#dlgEmpty { color:%3; font-size:13px; background:transparent; }"
            "QListWidget { background:transparent; border:none; outline:none; }"
            "QListWidget::item { background:transparent; border:none; }"
            "QPushButton { border-radius:8px; min-height:32px; padding:0 16px; font-size:12px; font-weight:600; }"
            "QPushButton#acceptButton { background:%4; color:#fffdf8; border:2px solid %5; }"
            "QPushButton#rejectButton { background:%1; color:%3; border:1.5px solid %5; }"
            "QPushButton#closeButton { background:%1; color:%2; border:2px solid %5; min-width:84px; font-weight:700; }"
            "QPushButton#closeButton:hover { background:%6; color:#2b2118; border:2px solid %5; }"
        ).arg(p.surface, p.text, p.textSecondary, p.accent, p.border, p.yellow));

        auto* root = new QVBoxLayout(&dialog);
        root->setContentsMargins(20, 18, 20, 18);
        root->setSpacing(12);

        auto* title = new QLabel(QStringLiteral("待处理的好友申请"), &dialog);
        title->setObjectName(QStringLiteral("dlgTitle"));
        root->addWidget(title);

        if (requests.isEmpty()) {
            auto* emptyLabel = new QLabel(QStringLiteral("目前没有新的好友申请。"), &dialog);
            emptyLabel->setObjectName(QStringLiteral("dlgEmpty"));
            emptyLabel->setAlignment(Qt::AlignCenter);
            root->addWidget(emptyLabel, 1);
        } else {
            auto* list = new QListWidget(&dialog);
            list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            root->addWidget(list, 1);

            for (const FriendRequestInfo& info : requests) {
                auto* item = new QListWidgetItem(list);
                item->setSizeHint(QSize(0, 92));
                list->addItem(item);

                auto* card = new QFrame(list);
                card->setStyleSheet(QString(
                    "QFrame { background:%1; border:1px solid %2; border-radius:10px; }"
                    "QLabel { background:transparent; }"
                    "QLabel#reqName { color:%3; font-size:14px; font-weight:600; }"
                    "QLabel#reqMeta { color:%4; font-size:11px; }"
                    "QLabel#reqMessage { color:%5; font-size:12px; }"
                ).arg(p.surfaceAlt, p.border, p.text, p.textMuted, p.textSecondary));

                auto* cardLayout = new QHBoxLayout(card);
                cardLayout->setContentsMargins(12, 10, 12, 10);
                cardLayout->setSpacing(12);

                const QString displayName = Theme::displayName(info.requesterNickname, info.requesterUsername);
                auto* avatar = new QLabel(displayName.left(1).toUpper(), card);
                avatar->setAlignment(Qt::AlignCenter);
                avatar->setFixedSize(40, 40);
                avatar->setStyleSheet(Theme::avatarStyle(info.requesterUsername.isEmpty() ? displayName : info.requesterUsername, 40, 15));
                cardLayout->addWidget(avatar);

                auto* center = new QWidget(card);
                center->setStyleSheet(QStringLiteral("background:transparent;"));
                auto* centerLayout = new QVBoxLayout(center);
                centerLayout->setContentsMargins(0, 0, 0, 0);
                centerLayout->setSpacing(2);
                auto* name = new QLabel(displayName, center);
                name->setObjectName(QStringLiteral("reqName"));
                centerLayout->addWidget(name);
                auto* meta = new QLabel(QStringLiteral("@%1 · %2").arg(info.requesterUsername, info.createdAt), center);
                meta->setObjectName(QStringLiteral("reqMeta"));
                centerLayout->addWidget(meta);
                auto* message = new QLabel(info.message.isEmpty() ? QStringLiteral("这位用户没有填写附加消息。") : info.message, center);
                message->setObjectName(QStringLiteral("reqMessage"));
                message->setWordWrap(true);
                centerLayout->addWidget(message);
                cardLayout->addWidget(center, 1);

                auto* actions = new QVBoxLayout();
                actions->setSpacing(6);
                auto* acceptButton = new QPushButton(QStringLiteral("同意"), card);
                acceptButton->setObjectName(QStringLiteral("acceptButton"));
                actions->addWidget(acceptButton);
                auto* rejectButton = new QPushButton(QStringLiteral("拒绝"), card);
                rejectButton->setObjectName(QStringLiteral("rejectButton"));
                actions->addWidget(rejectButton);
                actions->addStretch();
                cardLayout->addLayout(actions);

                QPointer<QDialog> safeDialog(&dialog);
                QObject::connect(acceptButton, &QPushButton::clicked, this, [this, &dialog, info]() {
                    QJsonObject payload;
                    payload.insert("action", QStringLiteral("accept"));
                    NetworkClient::instance().post(QString("/api/friend-requests/%1").arg(info.requestId), payload,
                        [this, &dialog](bool ok, const QJsonObject& response) {
                            if (!ok || response.value("code").toInt(-1) != 0) {
                                showInfoBox(this, QMessageBox::Warning, QStringLiteral("处理失败"),
                                    response.value("msg").toString(QStringLiteral("暂时无法处理这条申请。")));
                                return;
                            }
                            refresh();
                            emit friendsChanged();
                            dialog.accept();
                        });
                });
                QObject::connect(rejectButton, &QPushButton::clicked, this, [this, &dialog, info]() {
                    QJsonObject payload;
                    payload.insert("action", QStringLiteral("reject"));
                    NetworkClient::instance().post(QString("/api/friend-requests/%1").arg(info.requestId), payload,
                        [this, &dialog](bool ok, const QJsonObject& response) {
                            if (!ok || response.value("code").toInt(-1) != 0) {
                                showInfoBox(this, QMessageBox::Warning, QStringLiteral("处理失败"),
                                    response.value("msg").toString(QStringLiteral("暂时无法处理这条申请。")));
                                return;
                            }
                            refresh();
                            emit friendsChanged();
                            dialog.accept();
                        });
                });

                list->setItemWidget(item, card);
            }
        }

        auto* closeButton = new QPushButton(QStringLiteral("关闭"), &dialog);
        closeButton->setObjectName(QStringLiteral("closeButton"));
        QObject::connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
        root->addWidget(closeButton, 0, Qt::AlignRight);

        dialog.exec();
        refreshRequestBadge();
    });
}

void FriendsList::showFriendActions(const FriendInfo& friendInfo) {
    const Theme::Palette p = Theme::palette();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("好友资料"));
    dialog.setModal(true);
    enableStandardDialogButtons(dialog);
    dialog.resize(360, 250);
    dialog.setStyleSheet(QString(
        "QDialog { background:%1; }"
        "QLabel { background:transparent; }"
        "QLabel#friendName { color:%2; font-size:16px; font-weight:600; }"
        "QLabel#friendMeta { color:%3; font-size:11px; }"
        "QLabel#friendDesc { color:%4; font-size:12px; }"
        "QPushButton { border-radius:8px; min-height:34px; font-size:13px; font-weight:600; }"
        "QPushButton#chatNowButton { background:%5; color:#ffffff; border:none; }"
        "QPushButton#removeFriendButton { background:%6; color:%7; border:1px solid transparent; }"
        "QPushButton#removeFriendButton:hover { border:1px solid %7; }"
        "QPushButton#closeFriendButton { background:%8; color:%4; border:1px solid %9; }"
    ).arg(p.surface, p.text, p.textMuted, p.textSecondary, p.accent, p.dangerSoft, p.danger, p.surfaceAlt, p.border));

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(10);

    const QString displayName = Theme::displayName(friendInfo.nickname, friendInfo.username);
    auto* headRow = new QHBoxLayout();
    headRow->setSpacing(12);
    auto* avatar = new QLabel(displayName.left(1).toUpper(), &dialog);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(48, 48);
    avatar->setStyleSheet(Theme::avatarStyle(friendInfo.username.isEmpty() ? displayName : friendInfo.username, 48, 18));
    headRow->addWidget(avatar);
    auto* headColumn = new QVBoxLayout();
    headColumn->setSpacing(2);
    auto* name = new QLabel(displayName, &dialog);
    name->setObjectName(QStringLiteral("friendName"));
    headColumn->addWidget(name);
    const bool online = friendInfo.status == 1;
    auto* meta = new QLabel(QStringLiteral("@%1 · %2").arg(friendInfo.username, online ? QStringLiteral("在线") : QStringLiteral("离线")), &dialog);
    meta->setObjectName(QStringLiteral("friendMeta"));
    headColumn->addWidget(meta);
    headRow->addLayout(headColumn, 1);
    root->addLayout(headRow);

    auto* desc = new QLabel(friendInfo.signature.isEmpty() ? QStringLiteral("这位好友还没有设置签名。") : friendInfo.signature, &dialog);
    desc->setObjectName(QStringLiteral("friendDesc"));
    desc->setWordWrap(true);
    root->addWidget(desc);
    root->addStretch();

    auto* chatButton = new QPushButton(QStringLiteral("发消息"), &dialog);
    chatButton->setObjectName(QStringLiteral("chatNowButton"));
    root->addWidget(chatButton);
    auto* removeButton = new QPushButton(QStringLiteral("删除好友"), &dialog);
    removeButton->setObjectName(QStringLiteral("removeFriendButton"));
    root->addWidget(removeButton);
    auto* closeButton = new QPushButton(QStringLiteral("关闭"), &dialog);
    closeButton->setObjectName(QStringLiteral("closeFriendButton"));
    root->addWidget(closeButton);

    QObject::connect(chatButton, &QPushButton::clicked, &dialog, [this, &dialog, friendInfo]() {
        emit chatRequested(friendInfo.userId);
        dialog.accept();
    });

    QObject::connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);

    QObject::connect(removeButton, &QPushButton::clicked, &dialog, [this, &dialog, friendInfo]() {
        QMessageBox confirmBox(QMessageBox::Question, QStringLiteral("确认删除"),
            QStringLiteral("确定要删除好友“%1”吗？").arg(Theme::displayName(friendInfo.nickname, friendInfo.username)),
            QMessageBox::Yes | QMessageBox::No, this);
        confirmBox.button(QMessageBox::Yes)->setText(QStringLiteral("删除"));
        confirmBox.button(QMessageBox::No)->setText(QStringLiteral("取消"));
        if (confirmBox.exec() != QMessageBox::Yes) {
            return;
        }

        QJsonObject payload;
        payload.insert("friend_id", friendInfo.userId);
        NetworkClient::instance().post("/api/friends/remove", payload, [this, &dialog](bool ok, const QJsonObject& response) {
            if (!ok || response.value("code").toInt(-1) != 0) {
                showInfoBox(this, QMessageBox::Warning, QStringLiteral("删除失败"),
                    response.value("msg").toString(QStringLiteral("暂时无法删除这位好友。")));
                return;
            }
            refresh();
            emit friendsChanged();
            dialog.accept();
        });
    });

    dialog.exec();
}
