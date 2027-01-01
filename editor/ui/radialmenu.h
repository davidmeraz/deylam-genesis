#pragma once
#include "ui/theme.h"
#include <QtWidgets>
#include <cmath>
#include <numbers>

namespace deylam {
// A native popup stays above the Vulkan window embedded in the editor.
class RadialMenu final : public QWidget {
    static constexpr double turn = 2 * std::numbers::pi;
    static constexpr int radius = 206, hub = 60;
    QList<QAction *> entries;
    bool shading = false;
    QList<QAction *> sectors;
    int current = -1;
    QColor accent;

    QPointF center() const { return {width() / 2., height() / 2.}; }
    QPointF point(int index, double distance) const {
        const double angle = turn * index / sectors.size();
        return center() + QPointF(std::sin(angle), -std::cos(angle)) * distance;
    }
    int sector(QPointF position) const {
        const QPointF d = position - center();
        const double r = std::hypot(d.x(), d.y());
        if (r < hub || r > radius)
            return -1;
        const int count = sectors.size();
        return (qRound(std::atan2(d.x(), -d.y()) * count / turn) + count) % count;
    }
    void select(int index) {
        if (index != current) {
            current = index;
            update();
        }
    }
    void openCategory() {
        if (current < 0)
            return;
        auto *entry = sectors[current];
        const auto anchor = mapToGlobal(point(current, 115).toPoint());
        hide();
        if (auto *menu = entry->menu()) {
            menu->popup(anchor);
            menu->setFocus();
        } else
            entry->trigger();
    }
    void mouseMoveEvent(QMouseEvent *e) override { select(sector(e->position())); }
    void mousePressEvent(QMouseEvent *e) override {
        select(sector(e->position()));
        if (e->button() != Qt::LeftButton || current < 0)
            hide();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && isVisible()) {
            select(sector(e->position()));
            openCategory();
        }
    }
    bool event(QEvent *event) override {
        if (event->type() != QEvent::KeyPress)
            return QWidget::event(event);
        auto *key = static_cast<QKeyEvent *>(event);
        const int count = sectors.size();
        switch (key->key()) {
        case Qt::Key_Z:
            if (shading && !key->isAutoRepeat())
                hide();
            break;
        case Qt::Key_Escape:
        case Qt::Key_Tab:
            if (!key->isAutoRepeat())
                hide();
            break;
        case Qt::Key_Right:
        case Qt::Key_Down: select((current + 1) % count); break;
        case Qt::Key_Left:
        case Qt::Key_Up: select(current < 0 ? count - 1 : (current + count - 1) % count); break;
        case Qt::Key_Enter:
        case Qt::Key_Return:
        case Qt::Key_Space: openCategory(); break;
        default: break;
        }
        return true;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto c = center();
        const auto circle = [c](int r) { return QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r); };
        const double span = 360. / sectors.size();
        p.setBrush(QColor(tone("#111113", "#d1d4d8")));
        p.setPen(QPen(QColor(tone("#45484f", "#93989f")), 1));
        p.drawEllipse(circle(radius + 2));
        for (int i = 0; i < sectors.size(); ++i) {
            const double angle = 90 - i * span;
            QPainterPath wedge;
            wedge.arcMoveTo(circle(radius), angle - span / 2 + .4);
            wedge.arcTo(circle(radius), angle - span / 2 + .4, span - .8);
            wedge.arcTo(circle(hub), angle + span / 2 - .4, .8 - span);
            wedge.closeSubpath();
            const bool hot = current == i;
            p.fillPath(wedge, hot ? (lightTheme ? QColor("#dcecff") : accent.darker(320)) : QColor(tone("#202022", "#edeeef")));
            if (hot || sectors[i]->isChecked())
                p.strokePath(wedge, QPen(accent, 1.5));
            const auto at = point(i, 139);
            sectors[i]->icon().paint(&p, QRect(at.toPoint() - QPoint(12, 23), QSize(24, 24)));
            p.setPen(hot ? accent : QColor(tone("#edf1fb", "#343046")));
            p.drawText(QRectF(at.x() - 62, at.y() + 5, 124, 20), Qt::AlignCenter, sectors[i]->text());
        }
        p.setPen(accent);
        p.drawText(circle(hub).translated(0, -10), Qt::AlignCenter, shading ? "VISTA" : "MENÚ");
        p.setPen(QColor(tone("#bac5db", "#57516b")));
        p.drawText(circle(hub).translated(0, 11), Qt::AlignCenter, shading ? "Z · Cerrar" : "Tab · Cerrar");
    }

  public:
    explicit RadialMenu(QWidget *owner) : QWidget(owner, Qt::Popup | Qt::FramelessWindowHint) {
        setObjectName("radialMenu");
        setAccessibleName("Menú circular");
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedSize(2 * radius + 8, 2 * radius + 8);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
    }
    void addCategory(QMenu *menu, const QIcon &icon) {
        menu->setIcon(icon);
        entries << menu->menuAction();
        // Keep window shortcuts active without a visible menu bar.
        for (auto *action : menu->actions())
            if (!action->shortcut().isEmpty())
                parentWidget()->addAction(action);
    }
    void addStyle(QAction *action) {
        shading = true;
        entries << action;
    }
    void popup(QPoint cursor, bool animation) {
        sectors.clear();
        for (auto *entry : entries)
            if (entry->isVisible())
                sectors << entry;
        if (sectors.isEmpty())
            return;
        current = -1;
        accent = animation ? tone("#86d4fa", "#225776") : tone("#338ced", "#176ac6");
        auto *screen = QGuiApplication::screenAt(cursor);
        const auto area = (screen ? screen : parentWidget()->screen())->availableGeometry();
        const auto origin = cursor - center().toPoint();
        move(qBound(area.left(), origin.x(), area.right() - width() + 1),
             qBound(area.top(), origin.y(), area.bottom() - height() + 1));
        show();
        setFocus();
        update();
    }
};
} // namespace deylam
