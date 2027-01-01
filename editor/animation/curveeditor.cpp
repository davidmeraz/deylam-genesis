#include "ui/theme.h"
#include "animation/curveeditor.h"
#include <QtWidgets>
namespace deylam {
CurveEditor::CurveEditor(const Motion &motion, std::function<bool(J)> dispatch,
                         std::function<void()> stop)
    : clip(motion), commit(std::move(dispatch)), pause(std::move(stop)) {
    setObjectName("curveEditor");
    setFocusPolicy(Qt::StrongFocus);
    setMinimumHeight(135);
    setToolTip("Arrastra arriba o abajo para girar. Mayús mueve la clave en el tiempo. "
               "Doble clic inserta una clave. Rueda amplía el tiempo. Esc cancela.");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    bar = new QWidget;
    layout->addWidget(bar);
    layout->addStretch();
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(0, 0, 0, 0);
    bone = new QLabel;
    row->addWidget(bone);
    channel = new QComboBox;
    channel->setObjectName("curveAxis");
    channel->addItems({"X", "Y", "Z"});
    row->addWidget(channel);
    mode = new QComboBox;
    mode->setObjectName("tangentMode");
    mode->addItem("Automática", "auto");
    mode->addItem("Horizontal", "flat");
    mode->addItem("Lineal", "linear");
    mode->addItem("Manual", "manual");
    row->addWidget(mode);
    auto field = [&](QString name, QString label) {
        row->addWidget(new QLabel(label));
        auto *spin = new QDoubleSpinBox;
        spin->setObjectName(name);
        spin->setRange(-120, 120);
        spin->setSuffix("°/f");
        spin->setSingleStep(.25);
        spin->setKeyboardTracking(false);
        row->addWidget(spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this,
                [this] { applyTangent({"manual", float(in->value()), float(out->value())}); });
        return spin;
    };
    in = field("tangentIn", "Entrada");
    out = field("tangentOut", "Salida");
    auto *reset = new QPushButton("Encuadrar");
    row->addWidget(reset);
    row->addStretch();
    connect(reset, &QPushButton::clicked, this, [this] {
        fit();
        update();
    });
    connect(channel, &QComboBox::currentIndexChanged, this, [this](int i) {
        axis = i;
        fit();
        sync(joint);
    });
    connect(mode, &QComboBox::activated, this, [this] {
        applyTangent({mode->currentData().toString(), float(in->value()), float(out->value())});
    });
}
void CurveEditor::applyTangent(const Tangent &t) {
    pause();
    commit({{"command", "motion.tangent"},
            {"bone", boneNames[joint]},
            {"frame", clip.frame},
            {"axis", channel->currentText()},
            {"mode", t.mode},
            {"in", t.in},
            {"out", t.out}});
    sync(joint);
}
void CurveEditor::fit() {
    first = 0;
    span = std::max(1, duration(clip));
    float lo = 120, hi = -120;
    for (int i = 0; i < span * 4; ++i) {
        float v = curveAngles(clip, joint, i * .25f)[axis];
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    center = .5f * (lo + hi);
    radius = std::max(5.f, .63f * (hi - lo));
}
void CurveEditor::sync(int selected, bool refresh) {
    if (selected < 0 || selected >= JointCount || !duration(clip))
        return;
    if (selected != joint || refresh) {
        drag = None;
        const float oldSpan = span, oldFirst = first;
        const bool keepZoom = selected == joint && oldSpan >= 4 && oldSpan < duration(clip);
        joint = selected;
        fit();
        if (keepZoom) {
            span = oldSpan;
            first = std::min(oldFirst, duration(clip) - span);
        }
    }
    bone->setText(boneNames[joint]);
    bool keyed = clip.keys.value(joint).contains(clip.frame);
    const auto t = clip.tangents.value(joint).value(clip.frame)[axis];
    mode->setEnabled(keyed);
    mode->setCurrentIndex(mode->findData(t.mode));
    QSignalBlocker a(in), b(out);
    in->setEnabled(keyed && t.mode == "manual");
    out->setEnabled(in->isEnabled());
    in->setValue(t.in);
    out->setValue(t.out);
    update();
}
QRectF CurveEditor::graph() const { return QRectF(rect()).adjusted(52, bar->height() + 13, -14, -21); }
QPointF CurveEditor::point(float f, float v) const {
    auto g = graph();
    return {g.left() + g.width() * (f - first) / span,
            g.center().y() - g.height() * .5 * (v - center) / radius};
}
float CurveEditor::timeAt(double x) const {
    auto g = graph();
    return first + span * (x - g.left()) / g.width();
}
float CurveEditor::angleAt(double y) const {
    auto g = graph();
    return center + 2 * radius * (g.center().y() - y) / g.height();
}
QPointF CurveEditor::handle(const Motion &m, int sign) const {
    auto t = m.tangents.value(joint).value(m.frame)[axis];
    float slope = sign < 0 ? t.in : t.out;
    float y = m.keys.value(joint).value(m.frame)[axis];
    float dx = std::min(55., graph().width() * .08) * span / graph().width();
    if (slope != 0)
        dx = std::min(dx, .7f * radius / std::abs(slope));
    return point(m.frame + sign * dx, y + sign * dx * slope);
}
int CurveEditor::hit(QPointF pos) const {
    const auto keys = clip.keys.value(joint);
    double best = 8;
    int frame = -1;
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        const auto d = QLineF(point(it.key(), (*it)[axis]), pos).length();
        if (d < best) {
            frame = it.key();
            best = d;
        }
    }
    return frame;
}
void CurveEditor::paintEvent(QPaintEvent *) {
    if (joint < 0 || !duration(clip) || span <= 0)
        return;
    QPainter p(this);
    auto g = graph();
    const Motion &m = drag == None || drag == Scrub ? clip : draft;
    p.fillRect(g, QColor(tone("#0b0c0e", "#f1f2f3")));
    const int step = std::max(1, int(std::ceil(span * 58 / std::max(1., g.width()))));
    for (int i = std::ceil(first / step) * step; i <= first + span; i += step) {
        double x = point(i, center).x();
        p.setPen(QColor(tone("#26282d", "#d9dcdf")));
        p.drawLine(QPointF(x, g.top()), QPointF(x, g.bottom()));
        p.setPen(QColor(tone("#a7b0c8", "#575771")));
        p.drawText(QRectF(x - 18, g.bottom() + 3, 36, 17), Qt::AlignCenter, QString::number(i));
    }
    for (float v : {center - radius, center, center + radius}) {
        auto y = point(0, v).y();
        p.setPen(QColor(tone("#373940", "#bcc1c7")));
        p.drawLine(QPointF(g.left(), y), QPointF(g.right(), y));
        p.setPen(QColor(tone("#d5daea", "#34314b")));
        p.drawText(QRectF(0, y - 8, 48, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(v, 'f', 1) + "°");
    }
    p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(g.adjusted(-6, -7, 6, 7));
    QColor colors[3] = {QColor(tone("#ff858b", "#af3950")), QColor(tone("#6ee2ab", "#197458")), QColor(tone("#80bafa", "#295dab"))};
    QPainterPath lines[3];
    const int n = std::max(int(std::ceil(span * 4)), int(g.width() / 3));
    for (int i = 0; i <= n; ++i) {
        const float f = first + span * i / n;
        auto r = curveAngles(m, joint, f);
        for (int k = 0; k < 3; ++k) {
            auto v = point(f, r[k]);
            if (i == 0)
                lines[k].moveTo(v);
            else
                lines[k].lineTo(v);
        }
    }
    for (int offset : {1, 2, 0}) {
        int k = (axis + offset) % 3;
        p.setOpacity(offset ? .36 : 1);
        p.setPen(QPen(colors[k], offset ? 1.25 : 2));
        p.drawPath(lines[k]);
    }
    double cursor = point(m.frame, 0).x();
    p.setPen(QPen(QColor(tone("#ffe7ae", "#75502b")), 1, Qt::DashLine));
    p.drawLine(QPointF(cursor, g.top()), QPointF(cursor, g.bottom()));
    const auto keys = m.keys.value(joint);
    if (keys.empty()) {
        p.setPen(QColor(tone("#bcc4da", "#515572")));
        p.drawText(g.adjusted(0, 9, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
                   "Doble clic para crear una clave FK");
    }
    if (m.tangents.value(joint).value(m.frame)[axis].mode == "manual") {
        const auto key = point(m.frame, keys.value(m.frame)[axis]);
        p.setPen(QPen(QColor(tone("#f8d078", "#966223")), 1.5));
        p.setBrush(QColor(tone("#101113", "#e7e8ea")));
        for (int sign : {-1, 1}) {
            auto h = handle(m, sign);
            p.drawLine(key, h);
            p.drawEllipse(h, 4, 4);
        }
    }
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        QPointF pt = point(it.key(), (*it)[axis]);
        double r = it.key() == m.frame ? 6 : 4;
        p.setPen(QPen(QColor("#12131d"), 1));
        p.setBrush(it.key() == m.frame ? QColor(tone("#ffdd89", "#ae7221")) : colors[axis]);
        p.drawPolygon(
            QPolygonF{pt - QPointF(0, r), pt + QPointF(r, 0), pt + QPointF(0, r), pt - QPointF(r, 0)});
    }
}
void CurveEditor::seek(int f) {
    if (f != clip.frame)
        commit({{"command", "motion.seek"}, {"frame", f}});
}
void CurveEditor::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton ||
        !graph().adjusted(-6, -6, 6, 6).contains(event->position()) || !duration(clip))
        return;
    pause();
    setFocus();
    press = event->position();
    moved = false;
    int f = hit(press);
    drag = Scrub;
    if (clip.tangents.value(joint).value(clip.frame)[axis].mode == "manual") {
        for (int sign : {-1, 1})
            if (QLineF(handle(clip, sign), press).length() < 6)
                drag = sign < 0 ? Incoming : Outgoing;
    }
    if (drag == Scrub) {
        if (f >= 0)
            drag = event->modifiers().testFlag(Qt::ShiftModifier) ? Time : Value;
        else
            f = std::clamp(qRound(timeAt(press.x())), 0, duration(clip) - 1);
        seek(f);
    }
    startFrame = targetFrame = clip.frame;
    draft = clip;
    update();
}
void CurveEditor::mouseMoveEvent(QMouseEvent *event) {
    if (drag == None || ((event->position() - press).manhattanLength() < 2 && !moved))
        return;
    moved = true;
    auto pos = event->position();
    int f = std::clamp(qRound(timeAt(pos.x())), 0, duration(clip) - 1);
    if (drag == Scrub) {
        seek(f);
        return;
    }
    if (drag == Time) {
        draft = clip;
        targetFrame = startFrame;
        if (!clip.keys.value(joint).contains(f)) {
            auto &track = draft.keys[joint];
            V value = track.take(startFrame);
            track[f] = value;
            if (auto it = draft.tangents.find(joint);
                it != draft.tangents.end() && it->contains(startFrame)) {
                auto handles = it->take(startFrame);
                it->insert(f, handles);
            }
            targetFrame = draft.frame = f;
        }
    } else if (drag == Value) {
        draft.keys[joint][startFrame][axis] = std::clamp(angleAt(pos.y()), -120.f, 120.f);
    } else {
        auto &t = draft.tangents[joint][startFrame][axis];
        float dx = timeAt(pos.x()) - startFrame;
        if (drag == Incoming ? dx < -.001f : dx > .001f) {
            float slope = (angleAt(pos.y()) - draft.keys.value(joint).value(startFrame)[axis]) / dx;
            (drag == Incoming ? t.in : t.out) = std::clamp(slope, -120.f, 120.f);
        }
    }
    update();
}
void CurveEditor::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || drag == None)
        return;
    const auto action = drag;
    drag = None;
    if (moved && action != Scrub && clip.frame == startFrame) {
        J op{{"bone", boneNames[joint]}, {"frame", startFrame}};
        if (action == Time && targetFrame != startFrame)
            commit({{"command", "motion.transfer"},
                    {"bone", boneNames[joint]},
                    {"layer", "fk"},
                    {"from", startFrame},
                    {"to", targetFrame},
                    {"copy", false}});
        else if (action == Value) {
            op["command"] = "motion.key";
            op["rotation"] = arr(draft.keys.value(joint).value(startFrame));
            commit(op);
        } else if (action == Incoming || action == Outgoing)
            applyTangent(draft.tangents.value(joint).value(startFrame)[axis]);
    }
    draft = {};
    update();
}
void CurveEditor::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || !duration(clip) || !graph().contains(event->position()))
        return;
    drag = None;
    pause();
    int f = std::clamp(qRound(timeAt(event->position().x())), 0, duration(clip) - 1);
    seek(f);
    if (clip.keys.value(joint).contains(f))
        return;
    auto r = curveAngles(clip, joint, f);
    r[axis] = angleAt(event->position().y());
    for (int i = 0; i < 3; ++i)
        r[i] = std::clamp(r[i], -120.f, 120.f);
    commit({{"command", "motion.key"}, {"bone", boneNames[joint]}, {"frame", f}, {"rotation", arr(r)}});
}
void CurveEditor::wheelEvent(QWheelEvent *e) {
    if (duration(clip) < 4 || !graph().contains(e->position()) || drag != None)
        return;
    const float anchor = timeAt(e->position().x());
    const float next =
        std::clamp(span * (e->angleDelta().y() > 0 ? .8f : 1.25f), 4.f, float(duration(clip)));
    first = std::clamp(anchor - (anchor - first) * next / span, 0.f, duration(clip) - next);
    span = next;
    update();
}
void CurveEditor::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape && drag != None) {
        drag = None;
        draft = {};
        update();
    } else
        QWidget::keyPressEvent(event);
}
} // namespace deylam
