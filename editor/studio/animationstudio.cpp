#include "studio/animationstudio.h"
#include "animation/sequence.h"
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
class Lanes final : public QWidget {
    static constexpr int left = 158, row = 30;
    const Sequence &seq;
    float unit() const { return float(width() - left - 20) / std::max(seq.frames - 1, 1); }
    int x(int f) const { return left + qRound(unit() * f); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#141518"));
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor("#9ca6b5"));
        p.drawText(12, 20, "TRACKS");
        int step = 1;
        while (step * unit() < 55)
            step *= 2;
        for (int i = 0; i < seq.frames; i += step) {
            p.setPen(QColor("#32353a"));
            p.drawLine(x(i), row, x(i), height());
            p.setPen(QColor("#aab2bf"));
            p.drawText(x(i) - 5, 20, QString::number(i));
        }
        for (int i = 0; i < seq.tracks.size(); ++i) {
            const auto &t = seq.tracks.at(i);
            int y = (i + 1) * row;
            p.fillRect(0, y, left - 9, row - 1, i == selected ? QColor("#204772") : QColor("#232529"));
            p.setPen(t.visible ? Qt::white : Qt::gray);
            p.drawText(11, y + 20, fontMetrics().elidedText(t.name, Qt::ElideRight, left - 30));
            if (t.start < seq.frames) {
                QRect lane(x(t.start), y + 3, x(seq.frames - 1) - x(t.start) + 2, row - 6);
                p.fillRect(lane, !t.visible ? QColor("#33363b") : i == selected ? QColor("#25588b") : QColor("#293e56"));
                p.drawText(lane.adjusted(14, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, t.clip);
            }
            p.setBrush(QColor("#ffd181"));
            p.setPen(Qt::NoPen);
            for (auto key : t.keys.keys())
                if (key < seq.frames) {
                    const int a = x(key), b = y + row / 2;
                    p.drawPolygon(QPolygon{{a, b - 5}, {a + 5, b}, {a, b + 5}, {a - 5, b}});
                }
        }
        p.setPen(QPen(QColor("#59acff"), 2));
        p.drawLine(x(frame), 24, x(frame), height());
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton)
            return;
        int i = int(e->position().y()) / row - 1;
        seek(i >= 0 && i < seq.tracks.size() ? i : selected,
             e->position().x() < left ? frame : qRound((e->position().x() - left) / unit()));
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (e->buttons() & Qt::LeftButton)
            seek(selected, qRound((e->position().x() - left) / unit()));
    }

  public:
    int selected = -1, frame = 0;
    std::function<void(int, int)> seek;
    explicit Lanes(const Sequence &s) : seq(s) { setMinimumWidth(410); }
    void fit() {
        setMinimumHeight((seq.tracks.size() + 1) * row);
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
    QGroupBox *panel = new QGroupBox("Track properties");
    QComboBox *clip = new QComboBox;
    QSpinBox *start = new QSpinBox, *frame = new QSpinBox, *length = new QSpinBox;
    QCheckBox *loop = new QCheckBox("Loop clip"), *visible = new QCheckBox("Visible");
    QCheckBox *advance = new QCheckBox("Move forward"), *follow = new QCheckBox("Follow character");
    QDoubleSpinBox *values[3][3];
    QPushButton *play = nullptr, *removeKey = nullptr;
    QLabel *time = new QLabel, *hint = new QLabel;
    QChronoTimer timer;
    QElapsedTimer clock;
    int first = 0, shown = -1;
    V followed; // Part of the camera target that comes from the followed character.
    StageTrack &track() { return seq.tracks[lanes->selected]; }
    void pause() {
        if (!timer.isActive())
            return;
        timer.stop();
        play->setText("Play");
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
        // The timeline and the fields only show whole frames.
        if (timer.isActive() && shown == lanes->frame)
            return;
        shown = lanes->frame;
        lanes->update();
        QScopedValueRollback guard(syncing, true);
        frame->setValue(lanes->frame);
        time->setText(QString("%1 s   /   %2 s").arg(lanes->frame / 30., 0, 'f', 2).arg(seq.frames / 30., 0, 'f', 2));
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
        lanes->fit();
        panel->setEnabled(index >= 0);
        clip->clear();
        panel->setTitle("Track properties");
        if (index >= 0) {
            auto &t = track();
            panel->setTitle(fontMetrics().elidedText(t.name, Qt::ElideRight, 240));
            clip->addItems(t.clips());
            clip->setCurrentText(t.clip);
            start->setValue(t.start);
            visible->setChecked(t.visible);
            loop->setChecked(t.loop);
            advance->setChecked(t.advance);
            advance->setEnabled(t.travels());
            scroll->ensureVisible(0, (index + 1) * 30 + 15, 0, 16);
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
        auto *brand = new QLabel("Deylam Genesis");
        brand->setObjectName("hubBrand");
        tools->addWidget(brand);
        tools->addSpacing(18);
        button(tools, "New", [this] {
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
        })->setShortcut(QKeySequence::New);
        button(tools, "Open…", [this] { open(); })->setShortcut(QKeySequence::Open);
        button(tools, "Save", [this] { saveAs(false); })->setShortcut(QKeySequence::Save);
        button(tools, "Save as…", [this] { saveAs(true); });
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
        button(tools, "Frame all", [this] { redraw(true); })->setShortcut(QKeySequence("F"));
        button(tools, "+  Add assets…", [this] { add(); })->setProperty("primary", true);
        auto *center = new QHBoxLayout;
        main->addLayout(center, 1);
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
        canvas->setMinimumSize(340, 240);
        center->addWidget(canvas, 1);
        auto *inspector = new QScrollArea;
        inspector->setFrameShape(QFrame::NoFrame);
        inspector->setWidgetResizable(true);
        inspector->setFixedWidth(318);
        inspector->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        inspector->setWidget(panel);
        center->addWidget(inspector);
        panel->setMinimumHeight(420);
        clip->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        auto *props = new QVBoxLayout(panel);
        auto *form = new QFormLayout;
        props->addLayout(form);
        form->addRow("Motion", clip);
        start->setRange(0, Sequence::limit - 1);
        form->addRow("Start frame", start);
        auto *flags = new QHBoxLayout;
        flags->addWidget(visible);
        flags->addWidget(loop);
        props->addLayout(flags);
        advance->setObjectName("stageAdvance");
        advance->setToolTip("Walks and runs cover ground. Turn it off to stay in place.");
        props->addWidget(advance);
        auto *grid = new QGridLayout;
        props->addLayout(grid);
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
        props->addWidget(hint);
        auto *keys = new QHBoxLayout;
        props->addLayout(keys);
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
                track().select(clip->currentText());
                advance->setEnabled(track().travels());
                changed();
                redraw();
            } catch (const std::exception &e) {
                clip->setCurrentText(track().clip);
                error(e);
            }
        });
        auto update = [this] {
            if (syncing)
                return;
            pause();
            auto &t = track();
            t.start = start->value();
            t.loop = loop->isChecked();
            t.visible = visible->isChecked();
            t.advance = advance->isChecked();
            changed();
            redraw();
        };
        connect(start, &QSpinBox::valueChanged, this, update);
        connect(loop, &QCheckBox::clicked, this, update);
        connect(visible, &QCheckBox::clicked, this, update);
        connect(advance, &QCheckBox::clicked, this, update);
        auto *row = new QHBoxLayout;
        main->addLayout(row);
        button(row, "First", [this] { seek(0); });
        play = button(row, "Play", [this] {
            if (timer.isActive())
                return pause();
            first = lanes->frame;
            clock.start();
            timer.start();
            play->setText("Pause");
        });
        play->setObjectName("stagePlay");
        play->setProperty("primary", true);
        play->setShortcut(Qt::Key_Space);
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(std::chrono::nanoseconds(std::chrono::seconds(1)) / playbackFps);
        connect(&timer, &QChronoTimer::timeout, this, [this] {
            const double moment = std::fmod(first + clock.nsecsElapsed() * 1e-9 * motionFps, seq.frames);
            lanes->frame = int(moment);
            drawAt(float(moment));
        });
        frame->setObjectName("stageFrame");
        frame->setRange(0, seq.frames - 1);
        row->addWidget(new QLabel("Frame"));
        row->addWidget(frame);
        row->addWidget(time);
        row->addStretch();
        row->addWidget(new QLabel(QString("%1 fps playback    ·    %2 fps keys    ·    Length").arg(playbackFps).arg(motionFps)));
        length->setRange(1, Sequence::limit);
        length->setValue(seq.frames);
        row->addWidget(length);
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
        scroll->setFixedHeight(158);
        main->addWidget(scroll);
        lanes->seek = [this](int i, int f) {
            if (i == lanes->selected)
                seek(f);
            else
                select(i, f);
        };
        auto *guide = new QLabel("Add a Genesis project or 3D model to create a track.    ·    Middle "
                                 "drag to orbit    ·    Wheel to zoom    ·    Space to play");
        guide->setObjectName("sub");
        guide->setWordWrap(true);
        main->addWidget(guide);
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
