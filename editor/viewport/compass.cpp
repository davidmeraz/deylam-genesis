#include "viewport/view.h"
#include "ui/theme.h"
#include <QAction>
#include <QPainter>
#include <algorithm>
#include <numeric>
#include <utility>
// Orientation control in the corner of the viewport. A ball looks along its axis,
// dragging turns the camera and the round buttons below act on the view.
namespace deylam {
namespace {
constexpr float reach = 40, ball = 11, disc = 58, button = 17, gap = 40;
constexpr QPointF column{32, 64}; // first round button, on the left
constexpr int buttons = 100; // first number of the round buttons
struct Direction {
    V axis;
    const char *letter, *label, *side, *night, *dawn;
};
// A side without a name is only reachable with the free camera.
constexpr const char *coral = "#ffb890", *jade = "#a5eddb", *ice = "#a1def8";
const QList<Direction> &directions() {
    static const QList<Direction> list{
        {{0, 0, 1}, "Z", "Frente", "front", ice, "#255777"},
        {{0, 0, -1}, "", "Espalda", "back", ice, "#255777"},
        {{1, 0, 0}, "X", "Perfil izquierdo", "side", coral, "#913923"},
        {{-1, 0, 0}, "", "Perfil derecho", "sideRight", coral, "#913923"},
        {{0, 1, 0}, "Y", "Arriba", "top", jade, "#16584c"},
        {{0, -1, 0}, "", "Abajo", "", jade, "#16584c"}};
    return list;
}
} // namespace
QPointF View::compassCenter() const { return {width() - disc - 10., disc + 10.}; }
QList<View::CompassBall> View::compassBalls() const {
    const auto pane = panes().last();
    const V toward = V::crossProduct(pane.right, pane.up);
    QList<CompassBall> balls;
    auto add = [&](V axis, QString letter, QString label, QColor color, bool active) {
        const QPointF at(V::dotProduct(axis, pane.right), -V::dotProduct(axis, pane.up));
        balls << CompassBall{axis, compassCenter() + at * reach, V::dotProduct(axis, toward), letter, label, color, active};
    };
    if (limb().active) {
        // A hand or a foot has its own cameras. Each ball is one of them.
        const auto labels = viewLabels();
        for (int i = 0; i < labels.size(); ++i)
            add(limb().frame(i).orientation * V(0, 0, 1), labels[i].isEmpty() ? QString() : QString::number(i + 1),
                labels[i], tone("#edc978", "#714b1f"), viewIndex() == i);
        return balls;
    }
    for (const auto &d : directions())
        add(d.axis, d.letter, d.label, tone(d.night, d.dawn),
            !scene.quad && *d.side && scene.cam.side == QLatin1String(d.side));
    return balls;
}
QList<QAction *> View::cornerActions() const {
    QList<QAction *> shown;
    for (auto *action : corner)
        if (action->isVisible())
            shown << action;
    return shown;
}
QPointF View::cornerPoint(int i) const { return column + QPointF(0, i * gap); }
int View::compassHit(QPointF pos) const {
    if (!compass)
        return -1;
    const auto balls = compassBalls();
    int best = -1;
    for (int i = 0; i < balls.size(); ++i)
        if (!balls[i].label.isEmpty() && QLineF(pos, balls[i].at).length() <= ball + 2 &&
            (best < 0 || balls[i].depth > balls[best].depth))
            best = i;
    if (best >= 0)
        return best;
    for (int i = 0; i < cornerActions().size(); ++i)
        if (QLineF(pos, cornerPoint(i)).length() <= button + 1)
            return buttons + i;
    return -1;
}
bool View::overDisc(QPointF pos) const { return QLineF(pos, compassCenter()).length() <= disc; }
bool View::overCompass(QPointF pos) const {
    return compass && (overDisc(pos) || compassHit(pos) >= 0);
}
int View::compassTarget(int ball) const {
    const auto balls = compassBalls();
    if (!balls.at(ball).active)
        return ball;
    int target = ball;
    float least = -.7f;
    for (int i = 0; i < balls.size(); ++i)
        if (const float along = V::dotProduct(balls[i].axis, balls[ball].axis);
            !balls[i].label.isEmpty() && along < least) {
            least = along;
            target = i;
        }
    return target;
}
void View::lookAlong(int i) {
    i = compassTarget(i);
    if (limb().active)
        return lookFrom(i);
    const QString side = directions().at(i).side;
    finish(false);
    scene.quad = false;
    if (side.isEmpty()) {
        scene.cam.side = "orbit";
        scene.cam.ortho = true;
        scene.cam.yaw = 0;
        scene.cam.pitch = -89;
    } else
        execute(scene, {{"command", "camera.set"}, {"view", side}});
    changed();
    refresh(false);
}
void View::orbit(QPointF delta) {
    auto &c = limb().active ? limb().camera : scene.cam;
    c.side = "orbit";
    c.yaw -= delta.x() * .35;
    c.pitch = qBound(-89.f, float(c.pitch + delta.y() * .35), 89.f);
}
void View::hoverCompass(QPointF pos) {
    const bool inside = overCompass(pos);
    const int hot = inside ? compassHit(pos) : -1;
    if (hot == compassHot && inside == compassInside)
        return;
    compassHot = hot;
    compassInside = inside;
    if (hot >= 0)
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
    refresh(false);
}
bool View::pressCompass(QPointF pos) {
    if (!overCompass(pos))
        return false;
    compassStart = pos;
    compassHeld = true;
    compassTurned = false;
    return true;
}
bool View::dragCompass(QPointF pos, QPointF delta) {
    if (!compassHeld)
        return false;
    // A button does not turn the camera.
    if (compassHit(compassStart) >= buttons && !compassTurned)
        return true;
    if (!compassTurned && (pos - compassStart).manhattanLength() < 5)
        return true;
    if (!compassTurned)
        delta = pos - compassStart;
    compassTurned = true;
    if (limb().active && limb().quad) {
        focusLimb(limb().angle);
        changed();
    }
    orbit(delta);
    refresh(false);
    return true;
}
bool View::releaseCompass(QPointF pos) {
    if (!std::exchange(compassHeld, false))
        return false;
    const int hit = compassHit(pos);
    if (!compassTurned && hit >= 0 && hit == compassHit(compassStart)) {
        if (hit < buttons)
            lookAlong(hit);
        else if (auto *action = cornerActions().at(hit - buttons); action->isEnabled())
            action->trigger();
    }
    hoverCompass(pos);
    return true;
}
void View::paintCompass(QPainter &p) const {
    if (!compass)
        return;
    p.save();
    p.setClipping(false);
    const auto center = compassCenter();
    if (overDisc(compassHeld ? compassStart : last) && (compassInside || compassHeld)) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(lightTheme ? "#30292b30" : "#26ffffff"));
        p.drawEllipse(center, disc, disc);
    }
    auto balls = compassBalls();
    QList<int> order(balls.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return balls[a].depth < balls[b].depth; });
    auto font = p.font();
    font.setPixelSize(11);
    font.setItalic(false);
    font.setWeight(QFont::Bold);
    const QColor paper(tone("#1b1c20", "#edeeef")), bright(tone("#ffebba", "#5c3b14"));
    for (int i : order) {
        const auto &b = balls[i];
        if (b.label.isEmpty())
            continue;
        const bool hot = compassHot == i;
        QColor ink = b.color;
        ink.setAlphaF(b.depth < -.05 ? .6 : 1);
        if (!b.letter.isEmpty()) {
            p.setPen(QPen(ink, 2.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(center, b.at);
        }
        p.setPen(QPen(hot || b.active ? bright : ink, hot || b.active ? 2 : 1.4));
        p.setBrush(b.letter.isEmpty() ? paper : ink);
        p.drawEllipse(b.at, ball - (b.letter.isEmpty() ? 2 : 0), ball - (b.letter.isEmpty() ? 2 : 0));
        p.setFont(font);
        p.setPen(paper);
        p.drawText(QRectF(b.at.x() - ball, b.at.y() - ball, 2 * ball, 2 * ball), Qt::AlignCenter, b.letter);
    }
    const auto actions = cornerActions();
    for (int i = 0; i < actions.size(); ++i) {
        const auto at = cornerPoint(i);
        const bool hot = compassHot == buttons + i, on = actions[i]->isChecked();
        QColor fill(on ? tone("#403624", "#efdfbf") : hot ? tone("#35383f", "#c8cdd3") : tone("#1b1c20", "#dedfe2"));
        fill.setAlpha(on || hot ? 255 : 215);
        p.setPen(QPen(QColor(on ? tone("#c6a464", "#a27737") : tone("#3b3e45", "#b8bdc4")), 1));
        p.setBrush(fill);
        p.drawEllipse(at, button, button);
        actions[i]->icon().paint(&p, QRect(at.toPoint() - QPoint(9, 9), QSize(18, 18)), Qt::AlignCenter,
                                 actions[i]->isEnabled() ? QIcon::Normal : QIcon::Disabled);
    }
    // Name of what is under the pointer, towards the middle of the view.
    const int hot = compassHeld ? -1 : compassHot;
    const QString name = hot < 0                                ? QString()
                         : hot >= buttons                       ? (hot - buttons < actions.size() ? actions[hot - buttons]->toolTip() : QString())
                         : hot < balls.size() ? balls[compassTarget(hot)].label
                                              : QString();
    if (!name.isEmpty()) {
        font.setWeight(QFont::DemiBold);
        font.setPixelSize(12);
        p.setFont(font);
        const int wide = QFontMetrics(font).horizontalAdvance(name) + 20;
        const double y = hot >= buttons ? cornerPoint(hot - buttons).y() : center.y();
        const double left = hot >= buttons ? column.x() + button + 8 : center.x() - disc - 6 - wide;
        const QRectF tag(left, y - 13, wide, 26);
        p.setPen(QPen(QColor(tone("#c6a464", "#a27737")), 1));
        p.setBrush(QColor(tone("#191a1e", "#edeeef")));
        p.drawRoundedRect(tag, 5, 5);
        p.setPen(QColor(tone("#e0e1e4", "#292b30")));
        p.drawText(tag, Qt::AlignCenter, name);
    }
    p.restore();
}
} // namespace deylam
