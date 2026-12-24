#pragma once

#include <QHash>
#include <QJsonArray>
#include <QPixmap>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>

class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;
class QScrollArea;

class MomentsPage : public QWidget {
    Q_OBJECT
public:
    explicit MomentsPage(QWidget* parent = nullptr);

    void refresh();
    void applyTheme();

signals:
    void backRequested();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private:
    struct MomentImage {
        int attachmentId = 0;
    };
    struct MomentLike {
        int userId = 0;
        QString nickname;
    };
    struct MomentComment {
        int commentId = 0;
        int userId = 0;
        QString nickname;
        QString content;
        QString createdAt;
    };
    struct Moment {
        int momentId = 0;
        int userId = 0;
        QString username;
        QString nickname;
        QString content;
        QString createdAt;
        QVector<MomentImage> images;
        QVector<MomentLike> likes;
        QVector<MomentComment> comments;
        bool liked = false;
        bool isMine = false;
    };

    void buildUi();
    QWidget* buildCover();
    QWidget* buildComposer();
    void rebuildFeed();
    QWidget* buildMomentCard(const Moment& moment);
    void refreshProfile();
    void pickImages();
    void rebuildComposerPreviews();
    void publishMoment();
    void uploadNextImage();
    void submitMomentRequest();
    void finishPublishing(const QString& message);
    void toggleLike(int momentId);
    void submitComment(int momentId, QLineEdit* edit);
    void deleteMoment(int momentId);
    void showImagePreview(int attachmentId);
    void updateSummary();
    void updateComposerCount();
    void refreshPixmap(int attachmentId, std::function<void(const QPixmap&)> apply);
    static QString relativeTime(const QString& raw);
    static QVector<Moment> parseMoments(const QJsonArray& array);

    QLabel* m_titleLabel = nullptr;
    QLabel* m_subtitleLabel = nullptr;
    QWidget* m_cover = nullptr;
    QToolButton* m_backButton = nullptr;
    QToolButton* m_refreshButton = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_feedHost = nullptr;
    QVBoxLayout* m_feedLayout = nullptr;
    QPlainTextEdit* m_composerEdit = nullptr;
    QWidget* m_previewRow = nullptr;
    QHBoxLayout* m_previewLayout = nullptr;
    QPushButton* m_publishButton = nullptr;
    QLabel* m_composerCountLabel = nullptr;
    QLabel* m_coverAvatar = nullptr;
    QLabel* m_coverName = nullptr;
    QLabel* m_coverSignature = nullptr;
    QLabel* m_coverStats = nullptr;

    QString m_nickname;
    QString m_username;
    QString m_signature;
    int m_myUserId = 0;
    QVector<Moment> m_moments;
    QVector<QByteArray> m_pendingImages;
    QVector<QPixmap> m_pendingPreviews;
    QVector<int> m_uploadedIds;
    QString m_publishContent;
    int m_uploadIndex = 0;
    QHash<int, QPixmap> m_pixmapCache;
    bool m_loading = false;
    bool m_publishing = false;
};
