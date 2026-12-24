#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>
#include <QWidget>

#include "../common/theme.h"

class QFrame;
class QLabel;
class QStackedWidget;

class DiscoverPage : public QWidget {
    Q_OBJECT
public:
    explicit DiscoverPage(QWidget* parent = nullptr);
    void applyTheme();
    void refreshPreview();

signals:
    void momentsRequested();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private:
    QWidget* buildHomePage();
    QWidget* buildGamesPage();
    QWidget* buildMomentsCard(QWidget* parent);
    QWidget* buildGameCard(QWidget* parent);
    QFrame* makeWindowBar(QWidget* parent, const QString& title, const QString& hint);
    void showHomePage();
    void showGamesPage();
    void showPlaceholderDialog(const QString& entry);
    void openGame(const QString& fileName);

    QStackedWidget* m_stack = nullptr;
    QHash<QObject*, QString> m_entries;

    struct PreviewRow {
        QFrame* frame = nullptr;
        QLabel* avatar = nullptr;
        QLabel* author = nullptr;
        QLabel* meta = nullptr;
        QLabel* text = nullptr;
    };
    QVector<PreviewRow> m_previewRows;
};
