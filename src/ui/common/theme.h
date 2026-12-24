#pragma once

#include <QColor>
#include <QAbstractAnimation>
#include <QEasingCurve>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QRectF>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <QtMath>

#include "../../core/appsettings.h"

namespace Theme {

struct Palette {
    QString appBg;
    QString railBg;
    QString listBg;
    QString surface;
    QString surfaceAlt;
    QString surfaceHover;
    QString border;
    QString borderStrong;
    QString text;
    QString textSecondary;
    QString textMuted;
    QString accent;
    QString accent2;
    QString accentSoft;
    QString accentSofter;
    QString accentBorder;
    QString onAccent;
    QString danger;
    QString dangerSoft;
    QString success;
    QString successSoft;
    QString warning;
    QString bubbleMine;
    QString bubbleMineText;
    QString bubbleOther;
    QString bubbleOtherText;
    QString inputBg;
    // 纸感手绘风补充色
    QString hairline;
    QString yellow;
    QString redDot;
    QString lemonDot;
    QString greenDot;
    QString gridBg;
    QString gridLine;
    QString winBar;
};

inline QString colorWithAlpha(const QColor& color, int alpha) {
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(alpha);
}

inline Palette palette() {
    Palette p;
    // 纸感手绘：米白点阵纸 + 墨褐粗描边 + 荧光黄 + 柿子橙
    QColor accent(AppSettings::accentPrimary());
    QColor accent2(AppSettings::accentSecondary());
    p.accent = accent.name();
    p.accent2 = accent2.name();
    p.accentSoft = colorWithAlpha(accent, 34);
    p.accentSofter = colorWithAlpha(accent, 16);
    p.accentBorder = colorWithAlpha(accent, 150);
    p.onAccent = QStringLiteral("#fffdf8");

    p.yellow = QStringLiteral("#ffe27a");
    p.redDot = QStringLiteral("#e5383b");
    p.lemonDot = QStringLiteral("#f2c94c");
    p.greenDot = QStringLiteral("#5fb55a");

    if (AppSettings::appearanceDarkMode()) {
        p.danger = QStringLiteral("#e5383b");
        p.dangerSoft = QStringLiteral("rgba(229,56,59,0.16)");
        p.success = QStringLiteral("#6cc067");
        p.successSoft = QStringLiteral("rgba(108,192,103,0.16)");
        p.warning = QStringLiteral("#e0b04a");

        p.appBg = QStringLiteral("#1b1612");
        p.railBg = QStringLiteral("#1b1612");
        p.listBg = QStringLiteral("#241e17");
        p.surface = QStringLiteral("#2a221a");
        p.surfaceAlt = QStringLiteral("#332a20");
        p.surfaceHover = QStringLiteral("#3a2f23");
        p.border = QStringLiteral("#f1e4cf");
        p.borderStrong = QStringLiteral("#f1e4cf");
        p.hairline = QStringLiteral("#4a3d2e");
        p.text = QStringLiteral("#f2e8d8");
        p.textSecondary = QStringLiteral("#c3b5a1");
        p.textMuted = QStringLiteral("#9b8c78");
        p.bubbleMine = QStringLiteral("#ffe27a");
        p.bubbleMineText = QStringLiteral("#2b2118");
        p.bubbleOther = QStringLiteral("#2a221a");
        p.bubbleOtherText = QStringLiteral("#f2e8d8");
        p.inputBg = QStringLiteral("#241e17");
        p.gridBg = QStringLiteral("#1f2b23");
        p.gridLine = QStringLiteral("#2b3b30");
        p.winBar = QStringLiteral("#332a20");
    } else {
        p.danger = QStringLiteral("#e5383b");
        p.dangerSoft = QStringLiteral("rgba(229,56,59,0.10)");
        p.success = QStringLiteral("#3f8f4a");
        p.successSoft = QStringLiteral("rgba(95,181,90,0.18)");
        p.warning = QStringLiteral("#c9971c");

        p.appBg = QStringLiteral("#f8f5ee");
        p.railBg = QStringLiteral("#f8f5ee");
        p.listBg = QStringLiteral("#fffdf8");
        p.surface = QStringLiteral("#fffdf8");
        p.surfaceAlt = QStringLiteral("#f1ead9");
        p.surfaceHover = QStringLiteral("#f6efe1");
        p.border = QStringLiteral("#2b2118");
        p.borderStrong = QStringLiteral("#2b2118");
        p.hairline = QStringLiteral("#d7cbb7");
        p.text = QStringLiteral("#2b2118");
        p.textSecondary = QStringLiteral("#6b6257");
        p.textMuted = QStringLiteral("#8a8175");
        p.bubbleMine = QStringLiteral("#ffe27a");
        p.bubbleMineText = QStringLiteral("#2b2118");
        p.bubbleOther = QStringLiteral("#fffdf8");
        p.bubbleOtherText = QStringLiteral("#2b2118");
        p.inputBg = QStringLiteral("#fffdf8");
        p.gridBg = QStringLiteral("#eef4e6");
        p.gridLine = QStringLiteral("#d9e5cf");
        p.winBar = QStringLiteral("#f1ead9");
    }
    return p;
}

inline QString avatarGradient(const QString& rawSeed) {
    // 手绘贴纸头像底色（圆形 + 墨线描边）
    static const char* avatarColors[] = {
        "#eb6834",
        "#5fb55a",
        "#4b8fa8",
        "#e5383b",
        "#8a6bb0",
        "#d98a5a",
        "#3f8f7a",
        "#6b86b5"
    };
    const QString seed = rawSeed.trimmed().toLower();
    uint h = qHash(seed);
    return QString::fromLatin1(avatarColors[h % 8]);
}

inline QString avatarStyle(const QString& seed, int size, int fontSize) {
    const Theme::Palette p = palette();
    return QStringLiteral("QLabel { background:%1; color:#fffdf8; border:2px solid %2; border-radius:%3px; font-size:%4px; font-weight:700; }")
        .arg(avatarGradient(seed))
        .arg(p.text)
        .arg(size / 2)
        .arg(fontSize);
}

// 纸感卡片以前依赖 QGraphicsDropShadowEffect 做硬偏移阴影。
// 但 Qt 的 QGraphicsEffect 会把整个控件子树先渲染到离屏 pixmap，列表/滚动/翻页时开销很大，
// 在 150% 缩放的窗口上会明显掉帧。现在改为仅用 QSS 的墨线描边表现纸片层次，保持流畅。
inline void applyPaperShadow(QWidget* w, int dx = 4, int dy = 4, int alpha = 54) {
    Q_UNUSED(w)
    Q_UNUSED(dx)
    Q_UNUSED(dy)
    Q_UNUSED(alpha)
}

// 页面 / 消息淡入
inline void fadeInWidget(QWidget* w, int duration = 160, qreal from = 0.0) {
    // 整页 QGraphicsOpacityEffect 同样会强制离屏合成，导致切页卡顿；切换直接即时完成。
    Q_UNUSED(w)
    Q_UNUSED(duration)
    Q_UNUSED(from)
}

// 未读角标 / 小贴纸的出现弹性
inline void popWidget(QWidget* w) {
    if (!w) {
        return;
    }
    auto* effect = new QGraphicsOpacityEffect(w);
    effect->setOpacity(0.2);
    w->setGraphicsEffect(effect);
    auto* anim = new QPropertyAnimation(effect, "opacity", w);
    anim->setDuration(320);
    anim->setStartValue(0.2);
    anim->setKeyValueAt(0.55, 1.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutBack);
    QObject::connect(anim, &QPropertyAnimation::finished, w, [w, effect]() {
        if (w && w->graphicsEffect() == effect) {
            w->setGraphicsEffect(nullptr);
        }
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// 表单校验失败的轻微抖动
inline void shakeWidget(QWidget* w, int amplitude = 6, int duration = 280) {
    if (!w) {
        return;
    }
    const QPoint origin = w->pos();
    auto* anim = new QPropertyAnimation(w, "pos", w);
    anim->setDuration(duration);
    anim->setKeyValueAt(0.0, origin);
    anim->setKeyValueAt(0.15, origin + QPoint(amplitude, 0));
    anim->setKeyValueAt(0.35, origin - QPoint(amplitude, 0));
    anim->setKeyValueAt(0.55, origin + QPoint(qMax(1, amplitude - 2), 0));
    anim->setKeyValueAt(0.75, origin - QPoint(qMax(1, amplitude - 3), 0));
    anim->setKeyValueAt(1.0, origin);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// 轻量反馈：底部居中的黄色小贴纸提示（自动消失）
inline void showToast(QWidget* context, const QString& text, int duration = 1800) {
    if (!context) {
        return;
    }
    QWidget* host = context->window();
    if (!host) {
        host = context;
    }
    const QList<QLabel*> olds = host->findChildren<QLabel*>(QStringLiteral("paperToast"));
    for (QLabel* label : olds) {
        label->deleteLater();
    }
    auto* toast = new QLabel(text, host);
    toast->setObjectName(QStringLiteral("paperToast"));
    toast->setAlignment(Qt::AlignCenter);
    toast->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    toast->setStyleSheet(QStringLiteral(
        "QLabel#paperToast { background:#ffe27a; color:#2b2118; border:2px solid #2b2118; border-right:4px solid #2b2118; border-bottom:4px solid #2b2118; border-radius:18px; padding:7px 18px; font-size:13px; font-weight:700; }"));
    toast->adjustSize();
    const int x = (host->width() - toast->width()) / 2;
    const int finalY = host->height() - toast->height() - 32;
    toast->move(x, finalY + 10);
    toast->show();
    toast->raise();

    auto* effect = new QGraphicsOpacityEffect(toast);
    effect->setOpacity(0.0);
    toast->setGraphicsEffect(effect);
    auto* fadeIn = new QPropertyAnimation(effect, "opacity", toast);
    fadeIn->setDuration(160);
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);
    fadeIn->setEasingCurve(QEasingCurve::OutCubic);
    auto* slideIn = new QPropertyAnimation(toast, "pos", toast);
    slideIn->setDuration(180);
    slideIn->setStartValue(QPoint(x, finalY + 10));
    slideIn->setEndValue(QPoint(x, finalY));
    slideIn->setEasingCurve(QEasingCurve::OutCubic);
    fadeIn->start(QAbstractAnimation::DeleteWhenStopped);
    slideIn->start(QAbstractAnimation::DeleteWhenStopped);

    QTimer::singleShot(duration, toast, [toast, effect, x, finalY]() {
        auto* fadeOut = new QPropertyAnimation(effect, "opacity", toast);
        fadeOut->setDuration(220);
        fadeOut->setStartValue(effect->opacity());
        fadeOut->setEndValue(0.0);
        fadeOut->setEasingCurve(QEasingCurve::InCubic);
        auto* slideOut = new QPropertyAnimation(toast, "pos", toast);
        slideOut->setDuration(220);
        slideOut->setStartValue(toast->pos());
        slideOut->setEndValue(QPoint(x, finalY + 8));
        QObject::connect(fadeOut, &QPropertyAnimation::finished, toast, &QObject::deleteLater);
        fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
        slideOut->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

// 米白点阵纸背景（缓存）
inline QPixmap paperBackground(const QSize& size, bool dark) {
    if (size.width() <= 0 || size.height() <= 0) {
        return QPixmap();
    }
    const QString key = QStringLiteral("%1x%2-%3").arg(size.width()).arg(size.height()).arg(dark ? 1 : 0);
    static QHash<QString, QPixmap> cache;
    auto it = cache.find(key);
    if (it != cache.end()) {
        return it.value();
    }
    if (cache.size() > 4) {
        cache.clear();
    }
    const Theme::Palette p = Theme::palette();
    const int step = 6;
    QPixmap tile(step, step);
    tile.fill(Qt::transparent);
    {
        QPainter dotPainter(&tile);
        dotPainter.setRenderHint(QPainter::Antialiasing, true);
        dotPainter.setPen(Qt::NoPen);
        dotPainter.setBrush(dark ? QColor(241, 228, 207, 12) : QColor(43, 33, 24, 14));
        dotPainter.drawEllipse(QPointF(3, 3), 0.7, 0.7);
    }
    QPixmap pm(size);
    pm.fill(QColor(p.appBg));
    QPainter g(&pm);
    g.drawTiledPixmap(pm.rect(), tile);
    cache.insert(key, pm);
    return pm;
}

// 窗口标题栏的三色圆点（番茄 / 柠檬 / 草绿）
class PaperDots : public QWidget {
public:
    explicit PaperDots(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(44, 14);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        const Theme::Palette p = Theme::palette();
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        const QColor colors[3] = {QColor(p.redDot), QColor(p.lemonDot), QColor(p.greenDot)};
        g.setPen(QPen(QColor(p.text), 1.6));
        for (int i = 0; i < 3; ++i) {
            g.setBrush(colors[i]);
            g.drawEllipse(QPointF(7 + i * 14, 7), 4.6, 4.6);
        }
    }
};

// 方格纸面板（模仿网页 .ac-grid）
class GridPaper : public QFrame {
public:
    explicit GridPaper(QWidget* parent = nullptr, int cornerRadius = 0) : QFrame(parent), m_radius(cornerRadius) {
        setAttribute(Qt::WA_StyledBackground, false);
    }

    void setCornerRadius(int r) {
        m_radius = r;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        const Theme::Palette p = Theme::palette();
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing, true);
        if (m_radius > 0) {
            QPainterPath clip;
            clip.addRoundedRect(QRectF(rect()), m_radius, m_radius);
            g.setClipPath(clip);
        }
        g.fillRect(rect(), QColor(p.gridBg));
        g.setPen(QPen(QColor(p.gridLine), 1));
        for (int x = 22; x < width(); x += 22) {
            g.drawLine(x, 0, x, height());
        }
        for (int y = 22; y < height(); y += 22) {
            g.drawLine(0, y, width(), y);
        }
    }

private:
    int m_radius = 0;
};

inline QString displayName(const QString& nickname, const QString& username) {
    return nickname.trimmed().isEmpty() ? username : nickname;
}

enum class Icon {
    Chat,
    Contacts,
    Discover,
    Person,
    Sun,
    Moon,
    Search,
    More,
    Close,
    Send,
    Plus,
    Emoji,
    Attach,
    Image,
    Video,
    File,
    Trash,
    Back,
    Check,
    Sliders,
    Theme,
    Moments,
    Gamepad,
    Switch,
    Logout,
    Info,
    Play,
    Refresh
};

inline QPixmap iconPixmap(Icon icon, const QColor& color, int px = 20) {
    const int scale = 2;
    QPixmap pm(px * scale, px * scale);
    pm.setDevicePixelRatio(scale);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(px / 24.0, px / 24.0);

    QPen pen(color, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    auto fillCircle = [&p, &color](qreal cx, qreal cy, qreal r) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(cx, cy), r, r);
        p.restore();
    };

    switch (icon) {
    case Icon::Chat: {
        QPainterPath bubble;
        bubble.addRoundedRect(QRectF(3.0, 4.0, 18.0, 13.5), 4.2, 4.2);
        p.drawPath(bubble);
        p.drawLine(QPointF(7.2, 17.4), QPointF(7.2, 21.0));
        p.drawLine(QPointF(7.2, 21.0), QPointF(11.2, 17.4));
        fillCircle(8.6, 10.8, 1.05);
        fillCircle(12.0, 10.8, 1.05);
        fillCircle(15.4, 10.8, 1.05);
        break;
    }
    case Icon::Contacts: {
        p.drawEllipse(QPointF(9.0, 8.4), 3.1, 3.1);
        QPainterPath body;
        body.moveTo(3.2, 19.4);
        body.cubicTo(3.2, 14.2, 14.8, 14.2, 14.8, 19.4);
        p.drawPath(body);
        p.drawEllipse(QPointF(16.6, 9.2), 2.3, 2.3);
        QPainterPath body2;
        body2.moveTo(16.2, 14.4);
        body2.cubicTo(19.2, 14.6, 20.8, 16.4, 20.8, 18.8);
        p.drawPath(body2);
        break;
    }
    case Icon::Discover: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.6, 8.6);
        QPainterPath needle;
        needle.moveTo(15.6, 8.4);
        needle.lineTo(13.4, 13.4);
        needle.lineTo(8.4, 15.6);
        needle.lineTo(10.6, 10.6);
        needle.closeSubpath();
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(needle);
        p.restore();
        break;
    }
    case Icon::Person: {
        p.drawEllipse(QPointF(12.0, 8.0), 3.7, 3.7);
        QPainterPath body;
        body.moveTo(4.4, 20.0);
        body.cubicTo(4.6, 13.4, 19.4, 13.4, 19.6, 20.0);
        p.drawPath(body);
        break;
    }
    case Icon::Sun: {
        p.drawEllipse(QPointF(12.0, 12.0), 4.0, 4.0);
        for (int i = 0; i < 8; ++i) {
            const qreal angle = i * 3.14159265358979 / 4.0;
            const QPointF a(12.0 + qCos(angle) * 6.6, 12.0 + qSin(angle) * 6.6);
            const QPointF b(12.0 + qCos(angle) * 9.4, 12.0 + qSin(angle) * 9.4);
            p.drawLine(a, b);
        }
        break;
    }
    case Icon::Moon: {
        QPainterPath outer;
        outer.addEllipse(QPointF(12.0, 12.0), 8.4, 8.4);
        QPainterPath inner;
        inner.addEllipse(QPointF(16.2, 8.0), 7.2, 7.2);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(outer.subtracted(inner));
        p.restore();
        break;
    }
    case Icon::Theme: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.4, 8.4);
        QPainterPath half;
        half.moveTo(12.0, 3.6);
        half.arcTo(QRectF(3.6, 3.6, 16.8, 16.8), 90.0, -180.0);
        half.closeSubpath();
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(half);
        p.restore();
        break;
    }
    case Icon::Search: {
        p.drawEllipse(QPointF(10.6, 10.6), 6.2, 6.2);
        p.drawLine(QPointF(15.3, 15.3), QPointF(20.2, 20.2));
        break;
    }
    case Icon::More: {
        fillCircle(6.0, 12.0, 1.6);
        fillCircle(12.0, 12.0, 1.6);
        fillCircle(18.0, 12.0, 1.6);
        break;
    }
    case Icon::Close: {
        p.drawLine(QPointF(6.2, 6.2), QPointF(17.8, 17.8));
        p.drawLine(QPointF(17.8, 6.2), QPointF(6.2, 17.8));
        break;
    }
    case Icon::Send: {
        QPainterPath plane;
        plane.moveTo(3.0, 11.2);
        plane.lineTo(21.0, 3.4);
        plane.lineTo(14.0, 21.0);
        plane.lineTo(11.0, 13.6);
        plane.closeSubpath();
        p.drawPath(plane);
        p.drawLine(QPointF(11.0, 13.6), QPointF(21.0, 3.4));
        break;
    }
    case Icon::Plus: {
        p.drawLine(QPointF(12.0, 5.2), QPointF(12.0, 18.8));
        p.drawLine(QPointF(5.2, 12.0), QPointF(18.8, 12.0));
        break;
    }
    case Icon::Emoji: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.6, 8.6);
        fillCircle(9.0, 10.0, 1.2);
        fillCircle(15.0, 10.0, 1.2);
        QPainterPath smile;
        smile.moveTo(8.4, 14.0);
        smile.quadTo(12.0, 17.6, 15.6, 14.0);
        p.drawPath(smile);
        break;
    }
    case Icon::Attach: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.6, 8.6);
        p.drawLine(QPointF(12.0, 8.0), QPointF(12.0, 16.0));
        p.drawLine(QPointF(8.0, 12.0), QPointF(16.0, 12.0));
        break;
    }
    case Icon::Image: {
        p.drawRoundedRect(QRectF(3.0, 5.0, 18.0, 14.0), 2.6, 2.6);
        fillCircle(8.2, 9.6, 1.4);
        QPainterPath mountain;
        mountain.moveTo(4.8, 17.2);
        mountain.lineTo(9.8, 12.2);
        mountain.lineTo(13.0, 15.2);
        mountain.lineTo(16.0, 12.6);
        mountain.lineTo(19.2, 16.4);
        p.drawPath(mountain);
        break;
    }
    case Icon::Video: {
        p.drawRoundedRect(QRectF(3.0, 6.0, 12.8, 12.0), 2.6, 2.6);
        QPainterPath play;
        play.moveTo(15.8, 10.2);
        play.lineTo(21.0, 7.0);
        play.lineTo(21.0, 17.0);
        play.lineTo(15.8, 13.8);
        play.closeSubpath();
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(play);
        p.restore();
        break;
    }
    case Icon::File: {
        QPainterPath doc;
        doc.moveTo(6.0, 3.0);
        doc.lineTo(14.0, 3.0);
        doc.lineTo(19.0, 8.0);
        doc.lineTo(19.0, 21.0);
        doc.lineTo(6.0, 21.0);
        doc.closeSubpath();
        p.drawPath(doc);
        p.drawLine(QPointF(14.0, 3.0), QPointF(14.0, 8.0));
        p.drawLine(QPointF(14.0, 8.0), QPointF(19.0, 8.0));
        p.drawLine(QPointF(9.0, 13.0), QPointF(16.0, 13.0));
        p.drawLine(QPointF(9.0, 17.0), QPointF(14.0, 17.0));
        break;
    }
    case Icon::Trash: {
        p.drawLine(QPointF(4.0, 7.0), QPointF(20.0, 7.0));
        p.drawLine(QPointF(9.0, 7.0), QPointF(9.4, 4.0));
        p.drawLine(QPointF(9.4, 4.0), QPointF(14.6, 4.0));
        p.drawLine(QPointF(14.6, 4.0), QPointF(15.0, 7.0));
        p.drawRoundedRect(QRectF(6.0, 7.0, 12.0, 13.0), 1.8, 1.8);
        p.drawLine(QPointF(10.0, 11.0), QPointF(10.0, 16.4));
        p.drawLine(QPointF(14.0, 11.0), QPointF(14.0, 16.4));
        break;
    }
    case Icon::Back: {
        p.drawLine(QPointF(15.0, 5.0), QPointF(8.0, 12.0));
        p.drawLine(QPointF(8.0, 12.0), QPointF(15.0, 19.0));
        break;
    }
    case Icon::Check: {
        p.drawLine(QPointF(5.0, 12.4), QPointF(10.0, 17.4));
        p.drawLine(QPointF(10.0, 17.4), QPointF(19.0, 7.0));
        break;
    }
    case Icon::Sliders: {
        p.drawLine(QPointF(4.0, 7.0), QPointF(20.0, 7.0));
        fillCircle(9.0, 7.0, 2.1);
        p.drawLine(QPointF(4.0, 12.0), QPointF(20.0, 12.0));
        fillCircle(15.0, 12.0, 2.1);
        p.drawLine(QPointF(4.0, 17.0), QPointF(20.0, 17.0));
        fillCircle(11.0, 17.0, 2.1);
        break;
    }
    case Icon::Moments: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.6, 8.6);
        p.drawEllipse(QPointF(12.0, 12.0), 5.2, 5.2);
        fillCircle(12.0, 12.0, 1.9);
        for (int i = 0; i < 3; ++i) {
            const qreal angle = i * 2.0943951 - 1.5707963;
            const QPointF a(12.0 + qCos(angle) * 5.2, 12.0 + qSin(angle) * 5.2);
            const QPointF b(12.0 + qCos(angle) * 8.6, 12.0 + qSin(angle) * 8.6);
            p.drawLine(a, b);
        }
        break;
    }
    case Icon::Gamepad: {
        QPainterPath pad;
        pad.addRoundedRect(QRectF(2.6, 7.0, 18.8, 10.6), 5.2, 5.2);
        p.drawPath(pad);
        p.drawLine(QPointF(7.4, 10.4), QPointF(7.4, 14.2));
        p.drawLine(QPointF(5.5, 12.3), QPointF(9.3, 12.3));
        fillCircle(15.4, 11.2, 1.1);
        fillCircle(17.6, 13.4, 1.1);
        break;
    }
    case Icon::Switch: {
        p.drawLine(QPointF(4.0, 9.0), QPointF(19.6, 9.0));
        p.drawLine(QPointF(16.2, 5.4), QPointF(19.8, 9.0));
        p.drawLine(QPointF(19.8, 9.0), QPointF(16.2, 12.6));
        p.drawLine(QPointF(20.0, 15.0), QPointF(4.4, 15.0));
        p.drawLine(QPointF(7.8, 11.4), QPointF(4.2, 15.0));
        p.drawLine(QPointF(4.2, 15.0), QPointF(7.8, 18.6));
        break;
    }
    case Icon::Logout: {
        QPainterPath door;
        door.moveTo(10.5, 4.0);
        door.lineTo(5.0, 4.0);
        door.lineTo(5.0, 20.0);
        door.lineTo(10.5, 20.0);
        p.drawPath(door);
        p.drawLine(QPointF(10.0, 12.0), QPointF(20.0, 12.0));
        p.drawLine(QPointF(16.6, 8.6), QPointF(20.0, 12.0));
        p.drawLine(QPointF(20.0, 12.0), QPointF(16.6, 15.4));
        break;
    }
    case Icon::Info: {
        p.drawEllipse(QPointF(12.0, 12.0), 8.6, 8.6);
        fillCircle(12.0, 8.0, 1.2);
        p.drawLine(QPointF(12.0, 11.0), QPointF(12.0, 16.8));
        break;
    }
    case Icon::Play: {
        QPainterPath tri;
        tri.moveTo(8.0, 5.2);
        tri.lineTo(19.0, 12.0);
        tri.lineTo(8.0, 18.8);
        tri.closeSubpath();
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(tri);
        p.restore();
        break;
    }
    case Icon::Refresh: {
        p.drawArc(QRectF(4.2, 4.2, 15.6, 15.6), 55 * 16, 285 * 16);
        p.drawLine(QPointF(12.0, 5.6), QPointF(16.5, 5.6));
        p.drawLine(QPointF(16.5, 5.6), QPointF(16.5, 10.0));
        break;
    }
    }
    return pm;
}

inline QIcon icon(Icon glyph, const QColor& color, int px = 20) {
    return QIcon(iconPixmap(glyph, color, px));
}

// 小圆点贴纸（用于强调色选项）
inline QPixmap dotPixmap(const QColor& color, int px = 14) {
    const int scale = 2;
    QPixmap pm(px * scale, px * scale);
    pm.setDevicePixelRatio(scale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(QStringLiteral("#2b2118")), 1.6));
    p.setBrush(color);
    p.drawEllipse(QRectF(1.6, 1.6, px - 3.2, px - 3.2));
    return pm;
}

} // namespace Theme
