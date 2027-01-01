#include "studio/animationstudio.h"
#include "animation/sequence.h"
#include "studio/motionmap.h"
#include "ui/iconstyle.h"
#include "viewport/view.h"
#include <QChronoTimer>
#include <QtWidgets>

namespace deylam {
namespace {
// Only the camera is editable here. Mesh editing belongs in the source
// document.
class StageView final : public View {
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::MiddleButton)
            View::mousePressEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent *) override {}
    void mouseMoveEvent(QMouseEvent *e) override {
        if (e->buttons() & Qt::MiddleButton)
            View::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::MiddleButton)
            View::mouseReleaseEvent(e);
    }
    void keyPressEvent(QKeyEvent *e) override { e->ignore(); }
};
// The selected track is a line of light that rises with the pace of each clip. Its slopes are
// the blends. The other tracks stay as a thin strip, so several characters fit.
class Lanes final : public QWidget {
    static constexpr int ruler = 30, compact = 30, tall = 130, tag = 20;
    enum class Grip { None, Time, Clip, Blend };
    const Sequence &seq;
    Grip grip = Grip::None;
    int pressed = 0, origin = 0;
    bool moved = false;
    float moment = 0;
    mutable int rows = 1; // Rows of names above the line.
    QPixmap still; // Everything except the playhead, which is all that changes during playback.
    float unit() const { return float(width() - left - 20) / std::max(seq.frames - 1, 1); }
    float x(float f) const { return left + unit() * f; }
    int frameAt(float pixel) const { return qRound((pixel - left) / unit()); }
    static QColor color(const QString &id) { return motionColor(id); }
    static QColor mix(QColor a, QColor b, float t) { return mixColor(a, b, t); }
    int laneHeight(int lane) const {
        return lane == selected ? std::max(tall, height() - ruler - int(seq.tracks.size() - 1) * compact) : compact;
    }
    int laneAt(float y) const {
        for (int i = 0; i < seq.tracks.size(); ++i)
            if (y >= laneTop(i) && y < laneTop(i) + laneHeight(i))
                return i;
        return -1;
    }
    static float level(const StageTrack &t, int clip) { return std::min(std::sqrt(t.pace(clip) / 5), 1.f); }
    float curve(int lane, float frame) const {
        const auto &t = seq.tracks.at(lane);
        if (lane != selected)
            return laneTop(lane) + compact / 2.f;
        const int i = t.clipAt(frame);
        const float w = t.weightAt(frame), high = w < 1 ? std::lerp(level(t, i - 1), level(t, i), w) : level(t, i);
        const float low = laneTop(lane) + laneHeight(lane) - 34, top = laneTop(lane) + rows * (tag + 4) + 18;
        return std::lerp(low, top, high);
    }
    QColor tint(const StageTrack &t, float frame) const {
        const int i = t.clipAt(frame);
        const float w = t.weightAt(frame);
        return w < 1 ? mix(color(t.clips.at(i - 1).id), color(t.clips.at(i).id), w) : color(t.clips.at(i).id);
    }
    QString caption(const StageClip &c) const { return c.speed == 1 ? c.id : QString("%1  ×%2").arg(c.id).arg(c.speed); }
    // Names sit above the points where clips start, on the first row that has room.
    QList<QRectF> tags() const {
        QList<QRectF> result;
        if (selected < 0)
            return result;
        for (const auto &c : seq.tracks.at(selected).clips) {
            const float wide = fontMetrics().horizontalAdvance(caption(c)) + 32;
            const float from = std::clamp(x(c.start) - wide / 2, left + 2.f, std::max(left + 2.f, width() - wide - 4));
            QRectF box;
            for (int row = 0; row < 3; ++row) {
                box = {from, laneTop(selected) + 6. + row * (tag + 4), wide, tag};
                if (std::ranges::none_of(result, [&](const QRectF &r) { return r.adjusted(-4, 0, 4, 0).intersects(box); }))
                    break;
            }
            result << box;
        }
        rows = 1;
        for (const auto &r : std::as_const(result))
            rows = std::max(rows, 1 + int((r.top() - laneTop(selected)) / (tag + 4)));
        return result;
    }
    Grip find(QPointF at, int &lane, int &index) const {
        lane = laneAt(at.y());
        index = 0;
        if (lane < 0)
            return Grip::Time;
        const auto &t = seq.tracks.at(lane);
        index = t.clipAt(std::max(frameAt(at.x()), 0));
        if (at.x() < left)
            return Grip::None;
        if (lane != selected)
            return Grip::Time;
        const auto boxes = tags();
        for (int i = boxes.size() - 1; i >= 0; --i)
            if (boxes.at(i).contains(at) && t.clips.at(i).start < seq.frames) {
                index = i;
                return Grip::Clip;
            }
        for (int i = t.clips.size() - 1; i > 0; --i) {
            const int end = t.clips.at(i).start + t.clips.at(i).blend;
            if (QLineF(at, {x(end), curve(lane, end)}).length() < 8) {
                index = i;
                return Grip::Blend;
            }
        }
        const float f = (at.x() - left) / unit();
        return f >= t.clips.first().start && std::abs(at.y() - curve(lane, f)) < 10 ? Grip::Clip : Grip::Time;
    }
    void paintTrack(QPainter &p, int lane) const {
        const auto &t = seq.tracks.at(lane);
        const bool open = lane == selected;
        const int y = laneTop(lane), high = laneHeight(lane);
        const int start = t.clips.first().start, last = seq.frames - 1;
        if (start <= last) {
            QPainterPath path(QPointF(x(start), curve(lane, start)));
            for (float at = x(start) + 2; at < x(last); at += 2)
                path.lineTo(at, curve(lane, (at - left) / unit()));
            path.lineTo(x(last), curve(lane, last));
            QLinearGradient light(x(0), 0, x(last) + 1, 0);
            const auto stop = [&](float f) {
                if (f <= last)
                    light.setColorAt(std::clamp(f / std::max(last, 1), 0.f, 1.f), t.visible ? tint(t, f) : QColor("#4a4e55"));
            };
            for (const auto &c : t.clips)
                for (float u : {0.f, .25f, .5f, .75f, 1.f})
                    stop(c.start + u * c.blend);
            p.setBrush(Qt::NoBrush);
            const auto stroke = [&](float wide, float opacity) {
                p.setOpacity(opacity);
                p.setPen(QPen(QBrush(light), wide, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(path);
            };
            if (open && t.visible)
                for (auto [wide, opacity] : {std::pair{26.f, .05f}, {17.f, .08f}, {10.f, .16f}, {6.f, .3f}})
                    stroke(wide, opacity);
            stroke(open ? 3 : 4, open ? 1 : .75f);
            p.setOpacity(1);
        }
        if (open)
            paintPoints(p, t, lane);
        p.setBrush(QColor("#ffd181"));
        p.setPen(Qt::NoPen);
        for (auto key : t.keys.keys())
            if (key < seq.frames) {
                const float a = x(key), b = y + high - (open ? 10 : 6), r = open ? 4 : 3;
                p.drawPolygon(QPolygonF{{a, b - r}, {a + r, b}, {a, b + r}, {a - r, b}});
            }
    }
    // The column names the animations. In the open track each one sits at the height of its line,
    // and the one that plays now stands out. Objects without animation show their own name.
    void paintNames(QPainter &p, int lane) const {
        const auto &t = seq.tracks.at(lane);
        const bool open = lane == selected;
        const int y = laneTop(lane), high = laneHeight(lane), playing = t.clipAt(moment);
        p.fillRect(0, y, left - 9, high - 1, open ? QColor("#212328") : QColor("#18191c"));
        if (open)
            p.fillRect(0, y, 2, high - 1, QColor("#c9ced6"));
        const auto write = [&](float middle, const QString &text, QColor tone, bool strong) {
            p.setPen(Qt::NoPen);
            p.setBrush(tone);
            p.drawEllipse(QPointF(16, middle), strong ? 4 : 3, strong ? 4 : 3);
            p.setPen(!t.visible ? QColor("#777d87") : strong ? QColor("#ffffff") : QColor("#98a1ae"));
            p.drawText(QRectF(27, middle - 10, left - 42, 20), Qt::AlignVCenter,
                       fontMetrics().elidedText(text, Qt::ElideRight, left - 42));
        };
        const auto &now = t.clips.at(playing).id;
        if (t.motions().size() == 1)
            return write(open ? curve(lane, moment) : y + compact / 2.f, t.name, color(now), true);
        if (!open)
            return write(y + compact / 2.f, now, color(now), true);
        QMap<float, int> order; // One line per animation, from the slowest up.
        QStringList used;
        for (int i = 0; i < t.clips.size(); ++i)
            if (!used.contains(t.clips.at(i).id)) {
                used << t.clips.at(i).id;
                float height = level(t, i);
                while (order.contains(height))
                    height += .0001f;
                order[height] = i;
            }
        float below = y + high;
        for (auto it = order.cbegin(); it != order.cend(); ++it) {
            const auto &c = t.clips.at(*it);
            const float middle = std::min(curve(lane, c.start + c.blend), below - 19);
            if (middle < y + 10)
                break;
            write(middle, c.id, color(c.id), c.id == now);
            below = middle;
        }
    }
    void paintPoints(QPainter &p, const StageTrack &t, int lane) const {
        const auto boxes = tags();
        for (int i = 0; i < t.clips.size(); ++i) {
            const auto &c = t.clips.at(i);
            if (c.start >= seq.frames)
                break;
            const auto tone = t.visible ? color(c.id) : QColor("#777d87");
            const QPointF point(x(c.start), curve(lane, c.start));
            p.setPen(QPen(mix(tone, QColor("#141518"), .45f), 1));
            p.drawLine(QPointF(point.x(), boxes.at(i).bottom()), point);
            p.setPen(Qt::NoPen);
            p.setBrush(mix(tone, Qt::white, .6f));
            p.drawEllipse(point, 4, 4);
            const float end = c.start + c.blend;
            if (i && end < seq.frames) {
                // Drag this ring to change how long the blend takes.
                p.setPen(QPen(mix(tone, Qt::white, .35f), 2));
                p.setBrush(QColor("#141518"));
                p.drawEllipse(QPointF(x(end), curve(lane, end)), 4.5, 4.5);
            }
        }
        for (int i = 0; i < t.clips.size(); ++i) {
            const auto &c = t.clips.at(i);
            if (c.start >= seq.frames)
                break;
            const auto tone = t.visible ? color(c.id) : QColor("#777d87");
            const auto &box = boxes.at(i);
            const bool current = i == selectedClip;
            p.setPen(QPen(tone, 1));
            p.setBrush(current ? mix(tone, Qt::white, .8f) : mix(tone, QColor("#141518"), .78f));
            p.drawRoundedRect(box, tag / 2., tag / 2.);
            const QPointF mark(box.left() + 13, box.center().y());
            p.setPen(Qt::NoPen);
            p.setBrush(current ? mix(tone, Qt::black, .35f) : tone);
            p.drawPolygon(QPolygonF{mark + QPointF(0, -4), mark + QPointF(4, 0), mark + QPointF(0, 4), mark + QPointF(-4, 0)});
            p.setPen(current ? QColor("#15171b") : QColor("#eef1f5"));
            p.drawText(box.adjusted(22, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, caption(c));
        }
    }
    void paintStill() {
        still = QPixmap(size() * devicePixelRatioF());
        still.setDevicePixelRatio(devicePixelRatioF());
        QPainter p(&still);
        p.setFont(font());
        p.fillRect(rect(), QColor("#111214"));
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor("#9ca6b5"));
        p.drawText(13, 20, "TRACKS");
        int step = 1;
        while (step * unit() < 70)
            step *= 2;
        for (int i = 0; i < seq.frames; i += step) {
            p.setPen(QColor("#1f2125"));
            p.drawLine(QPointF(x(i), ruler), QPointF(x(i), height()));
            p.setPen(QColor("#8b93a0"));
            p.drawText(QRectF(x(i) - 30, 0, 60, ruler), Qt::AlignCenter, QString::number(i));
        }
        for (int i = 0; i < seq.tracks.size(); ++i)
            paintTrack(p, i);
    }
    void paintEvent(QPaintEvent *) override {
        if (!live || still.size() != size() * devicePixelRatioF())
            paintStill();
        QPainter p(this);
        p.drawPixmap(0, 0, still);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < seq.tracks.size(); ++i)
            paintNames(p, i);
        const float at = x(moment);
        p.setPen(QPen(QColor(255, 255, 255, 70), 1));
        p.drawLine(QPointF(at, 24), QPointF(at, height()));
        for (int i = 0; i < seq.tracks.size(); ++i) {
            if (moment < seq.tracks.at(i).clips.first().start)
                continue;
            const QPointF point(at, curve(i, moment));
            if (i == selected) {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(255, 255, 255, 60), 1));
                p.drawEllipse(point, 17, 17);
                p.setPen(QPen(QColor(255, 255, 255, 150), 1.5));
                p.drawEllipse(point, 11, 11);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            p.drawEllipse(point, i == selected ? 6 : 3.5, i == selected ? 6 : 3.5);
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton)
            return;
        int lane, index;
        grip = find(e->position(), lane, index);
        pressed = frameAt(e->position().x());
        moved = false;
        if (lane < 0)
            return seek(pressed);
        pick(lane, index);
        const auto &c = seq.tracks.at(lane).clips.at(selectedClip);
        origin = grip == Grip::Blend ? c.blend : c.start;
        if (grip == Grip::Time)
            seek(pressed);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        const int now = frameAt(e->position().x());
        if (!(e->buttons() & Qt::LeftButton)) {
            int lane, index;
            const auto over = find(e->position(), lane, index);
            setCursor(over == Grip::Blend ? Qt::SizeHorCursor : over == Grip::Clip ? Qt::OpenHandCursor : Qt::ArrowCursor);
            return;
        }
        if (grip == Grip::Time)
            return seek(now);
        if (grip == Grip::None || (!moved && now == pressed))
            return;
        moved = true;
        const auto &c = seq.tracks.at(selected).clips.at(selectedClip);
        if (grip == Grip::Clip)
            place(origin + now - pressed, c.blend);
        else
            place(c.start, origin + now - pressed);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        // A click without dragging moves the playhead, also over a clip.
        if (e->button() == Qt::LeftButton && !moved && grip == Grip::Clip)
            seek(pressed);
        grip = Grip::None;
    }

  public:
    static constexpr int left = 112;
    int selected = -1, selectedClip = 0, frame = 0;
    bool live = false; // Playing: only the playhead moves.
    std::function<void(int)> seek;
    std::function<void(int, int)> pick, place;
    explicit Lanes(const Sequence &s) : seq(s) {
        setObjectName("stageLanes");
        setMinimumWidth(410);
        setMouseTracking(true);
    }
    int laneTop(int lane) const {
        return ruler + lane * compact + (selected >= 0 && lane > selected ? laneHeight(selected) - compact : 0);
    }
    void moveTo(float at) {
        const auto strip = [this](float f) { return QRect(int(x(f)) - 20, 0, 41, height()); };
        update(strip(moment));
        for (const auto &t : seq.tracks)
            if (t.clipAt(at) != t.clipAt(moment))
                update(0, 0, left, height());
        moment = at;
        update(strip(moment));
    }
    bool event(QEvent *e) override {
        // The column no longer says whose track it is, so the tooltip does.
        if (e->type() == QEvent::ToolTip) {
            const auto *help = static_cast<QHelpEvent *>(e);
            const int lane = help->pos().x() < left ? laneAt(help->pos().y()) : -1;
            QToolTip::showText(help->globalPos(), lane < 0 ? QString() : seq.tracks.at(lane).name, this);
            return true;
        }
        return QWidget::event(e);
    }
    void fit() {
        setMinimumHeight(ruler + std::max<int>(seq.tracks.size() - 1, 0) * compact + (seq.tracks.empty() ? 0 : tall));
        update();
    }
};
// Clips and keys stay on the motionFps timeline. Playback samples the moments between frames.
constexpr int playbackFps = 120;
class AnimationStudio final : public QWidget {
    QEventLoop session;
    Sequence seq;
    QString folder, path;
    bool dirty = false, syncing = false;
    StageView *view = new StageView;
    Lanes *lanes = new Lanes(seq);
    QScrollArea *scroll = new QScrollArea;
    MotionMap *graph = new MotionMap(seq);
    QStackedWidget *pages = new QStackedWidget;
    QPushButton *timelinePage = nullptr, *graphPage = nullptr;
    QWidget *panel = new QWidget;
    QLabel *name = new QLabel;
    QComboBox *clip = new QComboBox;
    QDoubleSpinBox *speed = new QDoubleSpinBox;
    QSpinBox *start = new QSpinBox, *blend = new QSpinBox, *frame = new QSpinBox, *length = new QSpinBox;
    QCheckBox *loop = new QCheckBox("Loop clip"), *visible = new QCheckBox("Visible");
    QCheckBox *advance = new QCheckBox("Move forward"), *follow = new QCheckBox("Follow character");
    QDoubleSpinBox *values[3][3];
    QPushButton *play = nullptr, *removeKey = nullptr, *removeClip = nullptr;
    QPushButton *insertClip = nullptr, *repeat = nullptr;
    QLabel *time = new QLabel, *hint = new QLabel;
    QChronoTimer timer;
    QElapsedTimer clock;
    int first = 0, shown = -1;
    QSplitter *split = new QSplitter(Qt::Vertical), *center = new QSplitter(Qt::Horizontal);
    QLabel *brand = new QLabel("Deylam Genesis");
    QToolButton *options = new QToolButton;
    QList<QCheckBox *> toggles; // They move into the View menu when the window is narrow.
    bool ownHeight = false, ownWidth = false; // The user dragged that edge, so it stays put.
    V followed; // Part of the camera target that comes from the followed character.
    StageTrack &track() { return seq.tracks[lanes->selected]; }
    StageClip &part() { return track().clips[lanes->selectedClip]; }
    void showClip() {
        QScopedValueRollback guard(syncing, true);
        const auto &c = part();
        clip->setCurrentText(c.id);
        start->setValue(c.start);
        blend->setValue(c.blend);
        blend->setEnabled(lanes->selectedClip > 0);
        speed->setValue(c.speed);
        loop->setChecked(c.loop);
        advance->setEnabled(track().travels());
        removeClip->setEnabled(track().clips.size() > 1);
        lanes->update();
        graph->sync(lanes->selected);
    }
    void placeClip(int from, int frames) {
        if (lanes->selected < 0)
            return;
        pause();
        track().place(lanes->selectedClip, from, frames);
        changed();
        showClip();
        redraw();
    }
    void addClip(const QString &id = {}) {
        pause();
        auto &t = track();
        const auto options = t.motions();
        const int index = t.clipAt(lanes->frame);
        // Offer the next motion in the list, so a walk is followed by a run.
        const int next = std::min<int>(options.indexOf(t.clips.at(index).id) + 1, options.size() - 1);
        try {
            lanes->selectedClip = t.insert(id.isEmpty() ? options.at(next) : id, lanes->frame, 12);
            changed();
            showClip();
            redraw();
        } catch (const std::exception &e) {
            error(e);
        }
    }
    static QIcon quietIcon(const QString &path) { return toolIcon(path, "#ccd0d8", "#444952"); }
    void showPlaying(bool playing) {
        play->setIcon(toolIcon(playing ? "M7 5H10V19H7ZM14 5H17V19H14Z" : "M8 5L19 12L8 19Z", "#0b0b0b", "#0b0b0b"));
        play->setToolTip(QString("%1 (Space)\n%2 fps playback, %3 fps keys").arg(playing ? "Pause" : "Play").arg(playbackFps).arg(motionFps));
        play->setAccessibleName(playing ? "Pause" : "Play");
    }
    void pause() {
        if (!timer.isActive())
            return;
        timer.stop();
        lanes->live = graph->live = false;
        showPlaying(false);
        redraw(); // Settle on the whole frame that edits and keys refer to.
    }
    void changed() {
        dirty = true;
        setWindowModified(true);
    }
    // The selected character if it travels, otherwise the first one that does.
    const StageTrack *traveller() const {
        const auto moves = [](const StageTrack &t) { return t.visible && t.advance && t.travels(); };
        if (lanes->selected >= 0 && moves(seq.tracks.at(lanes->selected)))
            return &seq.tracks.at(lanes->selected);
        const auto found = std::ranges::find_if(seq.tracks, moves);
        return found == seq.tracks.end() ? nullptr : &*found;
    }
    void redraw(bool fit = false) { drawAt(lanes->frame, fit); }
    void drawAt(float moment, bool fit = false) {
        seq.draw(view->scene, moment);
        const auto *subject = traveller();
        const V offset = subject && follow->isChecked() ? subject->advanceAt(moment) : V{};
        view->scene.cam.target += offset - followed;
        followed = offset;
        view->stageMarks = subject;
        view->stageCenter.reset();
        if (subject && follow->isChecked())
            view->stageCenter = subject->at(moment).position + offset;
        view->stageRigs.clear();
        if (view->showBones)
            for (const auto &actor : std::as_const(seq.tracks)) {
                auto joints = actor.jointsAt(moment);
                if (!joints.empty())
                    view->stageRigs << std::move(joints);
            }
        if (fit)
            view->scene.frame();
        if (timer.isActive() && !fit)
            view->refreshPose();
        else
            view->refresh();
        lanes->moveTo(moment);
        graph->moveTo(moment);
        // The fields only show whole frames.
        if (timer.isActive() && shown == lanes->frame)
            return;
        shown = lanes->frame;
        if (!timer.isActive())
            lanes->update();
        QScopedValueRollback guard(syncing, true);
        frame->setValue(lanes->frame);
        time->setText(QString("%1  /  %2 s").arg(lanes->frame / 30., 0, 'f', 2).arg(seq.frames / 30., 0, 'f', 2));
        if (lanes->selected < 0)
            return;
        auto &t = track();
        auto tr = t.at(lanes->frame);
        const V channels[]{tr.position, tr.rotation, tr.scale};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                values[i][j]->setValue(channels[i][j]);
        removeKey->setEnabled(t.keys.contains(lanes->frame) && t.keys.size() > 1);
        hint->setText(t.keys.contains(lanes->frame) ? "Keyframe here" : "Interpolated · edit to add a key");
    }
    void select(int index, int f, bool fit = false) {
        pause();
        QScopedValueRollback guard(syncing, true);
        lanes->frame = std::clamp(f, 0, seq.frames - 1);
        lanes->selected = index;
        lanes->selectedClip = index < 0 ? 0 : seq.tracks.at(index).clipAt(lanes->frame);
        lanes->fit();
        graph->sync(index);
        panel->setEnabled(index >= 0);
        insertClip->setEnabled(index >= 0);
        clip->clear();
        name->setText("No track selected");
        if (index >= 0) {
            auto &t = track();
            name->setText(fontMetrics().elidedText(t.name, Qt::ElideRight, 260));
            clip->addItems(t.motions());
            visible->setChecked(t.visible);
            advance->setChecked(t.advance);
            showClip();
            scroll->ensureVisible(0, lanes->laneTop(index) + 80, 0, 80);
        }
        redraw(fit);
    }
    void seek(int f) {
        pause();
        lanes->frame = std::clamp(f, 0, seq.frames - 1);
        redraw();
    }
    void error(const std::exception &e) { QMessageBox::warning(this, "Studio Animations", QString::fromUtf8(e.what())); }
    void title() {
        dirty = false;
        setWindowModified(false);
        setWindowTitle("Studio Animations  ·  " + (path.isEmpty() ? QString("Untitled") : QFileInfo(path).fileName()) + "[*]");
    }
    bool saveAs(bool choose) {
        pause();
        QString target = path;
        if (choose || target.isEmpty()) {
            target = QFileDialog::getSaveFileName(this, "Save sequence", target.isEmpty() ? folder : target,
                                                  "Genesis sequence (*.dgseq)");
            if (target.isEmpty())
                return false;
            if (!target.endsWith(".dgseq", Qt::CaseInsensitive))
                target += ".dgseq";
        }
        try {
            seq.write(target);
            path = target;
            title();
            return true;
        } catch (const std::exception &e) {
            error(e);
            return false;
        }
    }
    bool discard() {
        pause();
        if (!dirty)
            return true;
        auto choice = QMessageBox::question(this, "Studio Animations", "Save changes to this sequence?",
                                            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        return choice == QMessageBox::Discard || (choice == QMessageBox::Save && saveAs(false));
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        arrange();
    }
    void showPage(bool tree) {
        pages->setCurrentIndex(tree);
        graphPage->setChecked(tree);
        timelinePage->setChecked(!tree);
        arrange();
    }
    void arrange() {
        const bool narrow = width() < 1100;
        brand->setVisible(width() >= 900);
        options->setVisible(narrow);
        for (auto *toggle : std::as_const(toggles))
            toggle->setVisible(!narrow);
        if (!ownHeight) {
            // The graph is as tall as it is wide, so it gets more of the window.
            const int timeline = pages->currentIndex() ? std::clamp(height() * 48 / 100, 260, 620) : std::clamp(height() * 32 / 100, 260, 420);
            split->setSizes({height() - timeline, timeline});
        }
        if (!ownWidth) {
            const int side = std::clamp(width() * 22 / 100, 250, 360);
            center->setSizes({width() - side, side});
        }
    }
    void closeEvent(QCloseEvent *event) override {
        if (!discard()) {
            event->ignore();
            return;
        }
        event->accept();
        session.quit();
    }
    void open() {
        pause();
        auto file = QFileDialog::getOpenFileName(this, "Open sequence", folder, "Genesis sequence (*.dgseq)");
        if (file.isEmpty() || !discard())
            return;
        loadFile(file);
    }
    void loadFile(const QString &file) {
        try {
            seq = Sequence::read(file);
            path = file;
            QSignalBlocker block(length);
            length->setValue(seq.frames);
            frame->setMaximum(seq.frames - 1);
            select(seq.tracks.empty() ? -1 : 0, 0, true);
            title();
        } catch (const std::exception &e) {
            error(e);
        }
    }
    void add() {
        pause();
        auto files = QFileDialog::getOpenFileNames(this, "Add characters or objects", folder,
                                                   "Assets (*.dgp *.dgc *.dgs *.dgx *.dgo "
                                                   "*.dgen *.glb *.gltf *.obj *.fbx)");
        for (const auto &file : files)
            try {
                auto t = StageTrack::fromFile(file);
                t.keys[0].position.setX(seq.tracks.size() * 1.4f);
                seq.tracks << std::move(t);
                changed();
                select(seq.tracks.size() - 1, lanes->frame, true);
            } catch (const std::exception &e) {
                error(e);
            }
    }

  public:
    void run() {
        show();
        session.exec();
    }
    AnimationStudio(QVulkanInstance *instance, QString dir, const QString &file)
        : folder(std::move(dir)) {
        setObjectName("animationStudio");
        setAttribute(Qt::WA_StyledBackground);
        setAttribute(Qt::WA_QuitOnClose, false);
        title();
        setMinimumSize(760, 520); // The layout adapts down to this size.
        resize(1420, 860);
        auto *main = new QVBoxLayout(this);
        auto *tools = new QHBoxLayout;
        main->addLayout(tools);
        auto button = [this](QBoxLayout *row, QString text, auto fn) {
            auto *b = new QPushButton(text);
            b->setAutoDefault(false);
            connect(b, &QPushButton::clicked, this, fn);
            row->addWidget(b);
            return b;
        };
        auto *logo = new QLabel;
        logo->setObjectName("stageLogo");
        logo->setPixmap(QIcon(":/assets/genesis.svg").pixmap(QSize(30, 30), devicePixelRatioF()));
        tools->addWidget(logo);
        brand->setObjectName("hubBrand");
        tools->addWidget(brand);
        tools->addSpacing(18);
        // Quiet buttons have no frame until the cursor is over them. Only the main actions are blue.
        const auto quiet = [](QPushButton *b, const QString &path, const QString &tip, const QKeySequence &keys = {}) {
            b->setProperty("quiet", true);
            b->setIcon(quietIcon(path));
            b->setIconSize({18, 18});
            if (!keys.isEmpty())
                b->setShortcut(keys);
            b->setToolTip(keys.isEmpty() ? tip : QString("%1 (%2)").arg(tip, keys.toString(QKeySequence::NativeText)));
            b->setAccessibleName(tip);
            return b;
        };
        quiet(button(tools, "New", [this] {
            if (!discard())
                return;
            seq = {};
            path.clear();
            QSignalBlocker block(length);
            length->setValue(seq.frames);
            frame->setMaximum(seq.frames - 1);
            view->scene.cam = {};
            followed = {};
            select(-1, 0);
            title();
        }), "M5 3H14L19 8V21H5ZM14 3V8H19M12 11V17M9 14H15", "New sequence", QKeySequence::New);
        quiet(button(tools, "Open", [this] { open(); }), folderPath, "Open a sequence", QKeySequence::Open);
        quiet(button(tools, "Save", [this] { saveAs(false); }), savePath, "Save", QKeySequence::Save)->setObjectName("stageSave");
        quiet(button(tools, "Save as", [this] { saveAs(true); }), "M5 3H14L19 8V11M5 3V21H11M14 3V8H19M14 21L15 17L20 12L22 14L17 19Z",
              "Save with another name");
        tools->addStretch();
        view->studioLighting = true;
        view->scene.grid = view->scene.axes = false;
        auto *rig = new QCheckBox("Show rig");
        rig->setObjectName("stageRig");
        tools->addWidget(rig);
        connect(rig, &QCheckBox::toggled, this, [this](bool enabled) {
            view->showBones = enabled;
            redraw();
        });
        follow->setObjectName("stageFollow");
        follow->setChecked(true);
        follow->setToolTip("Move the camera with the character that walks or runs");
        tools->addWidget(follow);
        connect(follow, &QCheckBox::toggled, this, [this] { redraw(); });
        auto *floor = new QCheckBox("Studio floor");
        floor->setChecked(true);
        floor->setObjectName("stageFloor");
        tools->addWidget(floor);
        connect(floor, &QCheckBox::toggled, this, [this](bool enabled) {
            view->scene.grid = !enabled;
            view->refresh();
        });
        toggles = {rig, follow, floor};
        auto *menu = new QMenu(options);
        for (auto *toggle : std::as_const(toggles)) {
            auto *action = menu->addAction(toggle->text());
            action->setCheckable(true);
            action->setChecked(toggle->isChecked());
            connect(action, &QAction::toggled, toggle, &QCheckBox::setChecked);
            connect(toggle, &QCheckBox::toggled, action, &QAction::setChecked);
        }
        options->setObjectName("stageOptions");
        options->setText("View");
        options->setMenu(menu);
        options->setPopupMode(QToolButton::InstantPopup);
        tools->addWidget(options);
        quiet(button(tools, "Frame all", [this] { redraw(true); }), "M4 9V4H9M15 4H20V9M20 15V20H15M9 20H4V15", "Frame all", QKeySequence("F"));
        auto *assets = button(tools, "Add assets", [this] { add(); });
        assets->setProperty("primary", true);
        assets->setIcon(toolIcon("M12 5V19M5 12H19", "#0b0b0b", "#0b0b0b"));
        assets->setToolTip("Add characters or objects");
        auto *lower = new QWidget;
        split->setObjectName("stageSplit");
        split->setChildrenCollapsible(false);
        split->addWidget(center);
        split->addWidget(lower);
        connect(split, &QSplitter::splitterMoved, this, [this] { ownHeight = true; });
        connect(center, &QSplitter::splitterMoved, this, [this] { ownWidth = true; });
        main->addWidget(split, 1);
        view->setProperty("cameraCaption", "Orbit   ·   Perspective");
        view->setVulkanInstance(instance);
        const auto devices = view->availablePhysicalDevices();
        for (int i = 0; i < devices.size(); ++i)
            if (devices[i].deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                view->setPhysicalDeviceIndex(i);
                break;
            }
        view->setPreferredColorFormats({VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM});
        view->info = [](QString) {};
        view->changed = [] {};
        view->commit = [](Scene, QString) {};
        auto *canvas = QWidget::createWindowContainer(view);
        canvas->setMinimumSize(280, 180);
        center->addWidget(canvas);
        center->setCollapsible(0, false);
        auto *inspector = new QScrollArea;
        inspector->setFrameShape(QFrame::NoFrame);
        inspector->setWidgetResizable(true);
        inspector->setMinimumWidth(250);
        inspector->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        inspector->setWidget(panel);
        center->addWidget(inspector);
        clip->setObjectName("stageMotion");
        clip->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        auto *props = new QVBoxLayout(panel);
        props->setContentsMargins(4, 0, 8, 0);
        name->setObjectName("stageName");
        auto bold = name->font();
        bold.setBold(true);
        name->setFont(bold);
        props->addWidget(name);
        const auto section = [props](const QString &title) {
            auto *box = new QGroupBox(title);
            props->addWidget(box);
            return new QVBoxLayout(box);
        };
        auto *clipBox = section("Clip"), *movement = section("Movement"), *transform = section("Transform");
        auto *form = new QFormLayout;
        clipBox->addLayout(form);
        form->addRow("Motion", clip);
        start->setRange(0, Sequence::limit - 1);
        form->addRow("Start frame", start);
        for (QAbstractSpinBox *field : std::initializer_list<QAbstractSpinBox *>{start, blend, speed, frame, length})
            field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        blend->setObjectName("stageBlend");
        blend->setRange(0, Sequence::limit);
        blend->setSuffix(" frames");
        blend->setToolTip("How long this clip takes to replace the previous one");
        form->addRow("Blend in", blend);
        speed->setObjectName("stageSpeed");
        speed->setRange(.1, 4);
        speed->setSingleStep(.1);
        speed->setPrefix("×");
        speed->setKeyboardTracking(false);
        form->addRow("Speed", speed);
        auto *edit = new QHBoxLayout;
        clipBox->addWidget(loop);
        clipBox->addLayout(edit);
        removeClip = button(edit, "Remove clip", [this] {
            pause();
            track().remove(lanes->selectedClip);
            lanes->selectedClip = std::max(lanes->selectedClip - 1, 0);
            changed();
            showClip();
            redraw();
        });
        removeClip->setObjectName("stageRemoveClip");
        advance->setObjectName("stageAdvance");
        advance->setToolTip("Walks and runs cover ground. Turn it off to stay in place.");
        auto *flags = new QHBoxLayout;
        movement->addLayout(flags);
        flags->addWidget(advance);
        flags->addWidget(visible);
        auto *grid = new QGridLayout;
        transform->addLayout(grid);
        const QStringList labels{"Move", "Rotate", "Scale"};
        for (int j = 0; j < 3; ++j)
            grid->addWidget(new QLabel(QString("XYZ").mid(j, 1)), 0, j + 1);
        for (int i = 0; i < 3; ++i) {
            grid->addWidget(new QLabel(labels[i]), i + 1, 0);
            for (int j = 0; j < 3; ++j) {
                auto *v = values[i][j] = new QDoubleSpinBox;
                v->setRange(i == 2 ? .01 : -9999, 9999);
                v->setSingleStep(i == 1 ? 5 : .1);
                v->setKeyboardTracking(false);
                v->setButtonSymbols(QAbstractSpinBox::NoButtons);
                v->setMinimumSize(45, 32);
                v->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
                grid->addWidget(v, i + 1, j + 1);
                connect(v, &QDoubleSpinBox::valueChanged, this, [this, i, j](double x) {
                    if (syncing)
                        return;
                    pause();
                    auto tr = track().at(lanes->frame);
                    (i == 0 ? tr.position : i == 1 ? tr.rotation : tr.scale)[j] = x;
                    track().keys[lanes->frame] = tr;
                    changed();
                    redraw();
                });
            }
        }
        transform->addWidget(hint);
        auto *keys = new QHBoxLayout;
        transform->addLayout(keys);
        button(keys, "Add key", [this] {
            pause();
            track().keys[lanes->frame] = track().at(lanes->frame);
            changed();
            redraw();
        });
        removeKey = button(keys, "Delete key", [this] {
            pause();
            track().keys.remove(lanes->frame);
            changed();
            redraw();
        });
        props->addStretch();
        button(props, "Remove track", [this] {
            pause();
            if (QMessageBox::question(this, "Remove track", "Remove this track and all of its keys?",
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            int i = lanes->selected;
            seq.tracks.removeAt(i);
            changed();
            select(std::min<int>(i, seq.tracks.size() - 1), lanes->frame);
        });
        connect(clip, &QComboBox::activated, this, [this] {
            pause();
            try {
                track().select(lanes->selectedClip, clip->currentText());
                changed();
                showClip();
                redraw();
            } catch (const std::exception &e) {
                clip->setCurrentText(part().id);
                error(e);
            }
        });
        auto update = [this] {
            if (syncing)
                return;
            pause();
            auto &t = track();
            part().speed = float(speed->value());
            part().loop = loop->isChecked();
            t.visible = visible->isChecked();
            t.advance = advance->isChecked();
            changed();
            lanes->update();
            redraw();
        };
        const auto move = [this] {
            if (!syncing)
                placeClip(start->value(), blend->value());
        };
        start->setKeyboardTracking(false);
        blend->setKeyboardTracking(false);
        connect(start, &QSpinBox::valueChanged, this, move);
        connect(blend, &QSpinBox::valueChanged, this, move);
        connect(speed, &QDoubleSpinBox::valueChanged, this, update);
        connect(loop, &QCheckBox::clicked, this, update);
        connect(visible, &QCheckBox::clicked, this, update);
        connect(advance, &QCheckBox::clicked, this, update);
        // Where I am on the left, playback in the middle, and editing on the right.
        auto *bar = new QWidget;
        bar->setObjectName("stageBar");
        auto *bottom = new QVBoxLayout(lower);
        bottom->setContentsMargins(0, 0, 0, 0);
        bottom->setSpacing(0);
        bottom->addWidget(bar);
        auto *thirds = new QGridLayout(bar);
        thirds->setContentsMargins(6, 7, 6, 7);
        thirds->setColumnStretch(0, 1);
        thirds->setColumnStretch(2, 1);
        auto *where = new QHBoxLayout, *row = new QHBoxLayout, *editing = new QHBoxLayout;
        thirds->addLayout(where, 0, 0);
        thirds->addLayout(row, 0, 1);
        thirds->addLayout(editing, 0, 2);
        row->setSpacing(4);
        quiet(button(row, "", [this] { seek(0); }), "M6 5V19M19 5L9 12L19 19Z", "Go to the start", Qt::Key_Home)->setObjectName("stageFirst");
        quiet(button(row, "", [this] { seek(lanes->frame - 1); }), "M15 5L8 12L15 19", "Previous frame", Qt::Key_Left)->setObjectName("stageBack");
        play = button(row, "", [this] {
            if (timer.isActive())
                return pause();
            first = !repeat->isChecked() && lanes->frame == seq.frames - 1 ? 0 : lanes->frame;
            clock.start();
            lanes->live = graph->live = true;
            timer.start();
            showPlaying(true);
        });
        quiet(button(row, "", [this] { seek(lanes->frame + 1); }), "M9 5L16 12L9 19", "Next frame", Qt::Key_Right)->setObjectName("stageNext");
        quiet(button(row, "", [this] { seek(seq.frames - 1); }), "M18 5V19M5 5L15 12L5 19Z", "Go to the end", Qt::Key_End)->setObjectName("stageLast");
        repeat = quiet(button(row, "", [] {}), "M17 2L21 6L17 10M21 6H7Q3 6 3 10V12M7 22L3 18L7 14M3 18H17Q21 18 21 14V12", "Repeat");
        repeat->setObjectName("stageRepeat");
        repeat->setCheckable(true);
        repeat->setChecked(true);
        showPlaying(false);
        play->setIconSize({20, 20});
        play->setFixedSize(40, 40);
        play->setObjectName("stagePlay");
        play->setProperty("primary", true);
        play->setShortcut(Qt::Key_Space);
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(std::chrono::nanoseconds(std::chrono::seconds(1)) / playbackFps);
        connect(&timer, &QChronoTimer::timeout, this, [this] {
            const double played = first + clock.nsecsElapsed() * 1e-9 * motionFps;
            if (!repeat->isChecked() && played >= seq.frames - 1)
                return seek(seq.frames - 1);
            const double moment = std::fmod(played, seq.frames);
            lanes->frame = int(moment);
            drawAt(float(moment));
        });
        frame->setObjectName("stageFrame");
        frame->setRange(0, seq.frames - 1);
        frame->setToolTip("Current frame. Click to type another one.");
        frame->setMinimumWidth(64);
        where->addWidget(frame);
        time->setObjectName("stageTime");
        where->addWidget(time);
        where->addSpacing(8);
        timelinePage = quiet(button(where, "", [this] { showPage(false); }), "M3 17H8Q11 17 12 12Q13 7 16 7H21M8 17V17.1M16 7V7.1", "Timeline");
        timelinePage->setObjectName("stageTimelinePage");
        graphPage = quiet(button(where, "", [this] { showPage(true); }),
                          "M9 12A3 3 0 1 1 3 12A3 3 0 1 1 9 12M21 5A2 2 0 1 1 17 5A2 2 0 1 1 21 5M21 19A2 2 0 1 1 17 19A2 2 0 1 1 21 19M9 11L17 6M9 13L17 18",
                          "Animation graph");
        graphPage->setObjectName("stageGraphPage");
        for (auto *page : {timelinePage, graphPage})
            page->setCheckable(true);
        timelinePage->setChecked(true);
        where->addStretch();
        editing->addStretch();
        insertClip = quiet(button(editing, "Clip", [this] { addClip(); }), "M12 5V19M5 12H19", "Add a clip at the current frame");
        insertClip->setObjectName("stageAddClip");
        editing->addSpacing(10);
        auto *caption = new QLabel("Length");
        caption->setObjectName("stageTime");
        editing->addWidget(caption);
        length->setObjectName("stageLength");
        length->setSuffix(" f");
        length->setToolTip("Length of the scene in frames, at 30 per second");
        length->setRange(1, Sequence::limit);
        length->setValue(seq.frames);
        editing->addWidget(length);
        connect(length, &QSpinBox::valueChanged, this, [this](int n) {
            seq.frames = n;
            frame->setMaximum(n - 1);
            changed();
            seek(lanes->frame);
        });
        connect(frame, &QSpinBox::valueChanged, this, [this](int n) {
            if (!syncing)
                seek(n);
        });
        scroll->setWidgetResizable(true);
        scroll->setWidget(lanes);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setMinimumHeight(120);
        pages->setObjectName("stagePages");
        pages->addWidget(scroll);
        pages->addWidget(graph);
        bottom->addWidget(pages, 1);
        graph->go = [this](int index, int f) {
            pause();
            lanes->selectedClip = index;
            showClip();
            seek(f);
        };
        graph->add = [this](const QString &id) { addClip(id); };
        lanes->seek = [this](int f) { seek(f); };
        lanes->pick = [this](int track, int index) {
            if (track != lanes->selected)
                select(track, lanes->frame);
            pause();
            lanes->selectedClip = index;
            showClip();
        };
        lanes->place = [this](int from, int frames) { placeClip(from, frames); };
        select(-1, 0);
        if (!file.isEmpty())
            loadFile(file);
    }
};
} // namespace
void showAnimationStudio(QWidget *parent, QVulkanInstance *instance, const QString &folder, const QString &file) {
    // A transient parent would make compositors treat the studio as a floating dialog.
    AnimationStudio window(instance, folder, file);
    QPointer<QWidget> launcher = parent && parent->isVisible() ? parent : nullptr;
    if (launcher)
        launcher->hide();
    window.run();
    if (launcher)
        launcher->show();
}
} // namespace deylam
