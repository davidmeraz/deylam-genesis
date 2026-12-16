#include "motionpanel.h"
#include "motion.h"
#include <QtWidgets>
namespace deylam {
MotionPanel::MotionPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("motion");
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(6, 6, 6, 6);
    status = new QLabel;
    status->setWordWrap(true);
    box->addWidget(status);
    clips = new QComboBox;
    clips->addItem("Respiración", "idle");
    clips->addItem("Saludo", "wave");
    clips->addItem("Caminata", "walk");
    clips->addItem("Pose base", "rest");
    create = new QPushButton("Crear clip");
    create->setObjectName("createClip");
    auto *row = new QHBoxLayout;
    box->addLayout(row);
    row->addWidget(clips, 1);
    row->addWidget(create);
    connect(create, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "motion.create"}, {"clip", clips->currentData().toString()}});
    });
    controls = new QWidget;
    box->addWidget(controls);
    auto *layout = new QVBoxLayout(controls);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *transport = new QHBoxLayout;
    layout->addLayout(transport);
    playback = new QPushButton("Reproducir");
    playback->setObjectName("play");
    frame = new QSpinBox;
    frame->setObjectName("frame");
    transport->addWidget(playback, 1);
    transport->addWidget(frame);
    track = new QSlider(Qt::Horizontal);
    track->setObjectName("timeline");
    layout->addWidget(track);
    view.togglePlay = [this] { play(!timer.isActive()); };
    connect(playback, &QPushButton::clicked, this, [this] { view.togglePlay(); });
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this] {
        auto &m = view.scene.motion;
        if (!view.motionMode || !duration(m)) {
            play(false);
            return;
        }
        int index = (start + elapsed.elapsed() * motionFps / 1000) % duration(m);
        if (index == m.frame)
            return;
        m.frame = index;
        timeline();
        view.updatePose();
    });
    auto seek = [this](int value) {
        play(false);
        dispatch({{"command", "motion.seek"}, {"frame", value}});
    };
    connect(track, &QSlider::valueChanged, this, seek);
    connect(frame, &QSpinBox::valueChanged, this, seek);
    bones = new QCheckBox("Mostrar esqueleto");
    bones->setObjectName("bones");
    bones->setToolTip("Haz clic sobre una articulación para editarla");
    layout->addWidget(bones);
    connect(bones, &QCheckBox::clicked, this, [this](bool show) {
        view.showBones = show;
        view.changed();
    });
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    auto *pose = new QWidget;
    pose->setObjectName("motionTab");
    tabs->addTab(pose, "Claves");
    auto *keybox = new QVBoxLayout(pose);
    keybox->setContentsMargins(4, 6, 4, 6);
    bone = new QComboBox;
    bone->addItems(boneNames);
    for (int first : {0, 5})
        for (int i = 0; i < 3; ++i)
            bone->setItemData(fingerJoint(first, i),
                              QStringList{"CMC · Base del pulgar", "MCP · Nudillo del pulgar",
                                          "IP · Última falange"}[i],
                              Qt::ToolTipRole);
    for (int d = 0; d < 10; d++) {
        for (int k = 0; k < toeSegments(d); k++)
            bone->setItemData(toeJoint(d, k),
                              QString("Pie %1 · dedo %2 · falange %3")
                                  .arg(d < 5 ? "izquierdo" : "derecho")
                                  .arg(d % 5 + 1)
                                  .arg(k + 1),
                              Qt::ToolTipRole);
    }
    bone->setItemData(HeelL, "Talón izquierdo · calcáneo", Qt::ToolTipRole);
    bone->setItemData(HeelR, "Talón derecho · calcáneo", Qt::ToolTipRole);
    bone->setObjectName("joint");
    bone->setCurrentIndex(view.selectedBone);
    keybox->addWidget(bone);
    connect(bone, &QComboBox::activated, this, [this](int index) {
        play(false);
        view.selectedBone = index;
        timeline();
        view.refresh(false);
    });
    auto *angles = new QHBoxLayout;
    keybox->addLayout(angles);
    for (int i = 0; i < 3; i++) {
        angle[i] = new QSpinBox;
        angle[i]->setRange(-120, 120);
        angle[i]->setPrefix(QString("XYZ").mid(i, 1) + " ");
        angle[i]->setButtonSymbols(QSpinBox::NoButtons);
        angles->addWidget(angle[i]);
    }
    auto *actions = new QHBoxLayout;
    keybox->addLayout(actions);
    auto *add = new QPushButton("Guardar clave");
    remove = new QPushButton("Quitar");
    actions->addWidget(add);
    actions->addWidget(remove);
    keys = new QLabel;
    keys->setWordWrap(true);
    keybox->addWidget(keys);
    connect(add, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "motion.key"},
                  {"bone", bone->currentText()},
                  {"frame", frame->value()},
                  {"rotation", A{angle[0]->value(), angle[1]->value(), angle[2]->value()}}});
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        dispatch(
            {{"command", "motion.remove"}, {"bone", bone->currentText()}, {"frame", frame->value()}});
    });
    auto gestureTab = [&](bool feet) {
        auto *tab = new QWidget;
        tab->setObjectName("motionTab");
        tabs->addTab(tab, feet ? "Pies" : "Manos");
        auto *form = new QFormLayout(tab);
        form->setContentsMargins(4, 6, 4, 6);
        auto *side = new QComboBox;
        side->setObjectName(feet ? "footGestureSide" : "gestureSide");
        side->addItem(feet ? "Derecho" : "Derecha", "right");
        side->addItem(feet ? "Izquierdo" : "Izquierda", "left");
        side->addItem(feet ? "Ambos" : "Ambas", "both");
        form->addRow(feet ? "Pie" : "Mano", side);
        auto *gesture = new QComboBox;
        gesture->setObjectName(feet ? "footGesture" : "gesture");
        if (feet) {
            for (int i = 1; i < footGestures.size(); i++)
                gesture->addItem(footGestureLabels.at(i), footGestures.at(i));
        } else {
            gesture->addItem("Pinza", "pinch");
            gesture->addItem("Oposición", "opposition");
            gesture->addItem("Agarre", "grip");
            gesture->addItem("Abrir dedos", "spread");
        }
        gesture->addItem("Reposo", "normal");
        form->addRow("Gesto", gesture);
        auto *amount = new QSpinBox;
        amount->setRange(0, 100);
        amount->setSuffix(" %");
        amount->setValue(100);
        form->addRow("Intensidad", amount);
        auto *save = new QPushButton("Guardar gesto en este fotograma");
        save->setObjectName(feet ? "keyFootGesture" : "keyGesture");
        form->addRow(save);
        auto *help = new QLabel(
            feet ? "El talón y los dedos se animan por separado. Reposo restablece ambos y conserva el "
                   "tobillo."
                 : "Reemplaza las claves de los cinco dedos en este fotograma. Conserva la muñeca.");
        help->setWordWrap(true);
        form->addRow(help);
        connect(save, &QPushButton::clicked, this, [this, feet, side, gesture, amount] {
            play(false);
            dispatch({{"command", feet ? "motion.footPose" : "motion.handPose"},
                      {"side", side->currentData().toString()},
                      {"pose", gesture->currentData().toString()},
                      {"strength", amount->value()},
                      {"frame", frame->value()}});
        });
        return save;
    };
    savePose = gestureTab(false);
    saveFoot = gestureTab(true);
    auto *spring = new QWidget;
    spring->setObjectName("motionTab");
    tabs->addTab(spring, "Física");
    auto *form = new QFormLayout(spring);
    physics = new QCheckBox("Cabello y faldón");
    form->addRow(physics);
    connect(physics, &QCheckBox::clicked, this,
            [this](bool on) { dispatch({{"command", "motion.set"}, {"values", J{{"physics", on}}}}); });
    auto number = [&](QString label, QString key) {
        auto *n = new QSpinBox;
        n->setRange(0, 100);
        n->setKeyboardTracking(false);
        form->addRow(label, n);
        connect(n, &QSpinBox::valueChanged, this, [this, key](int value) {
            dispatch({{"command", "motion.set"}, {"values", J{{key, value}}}});
        });
        return n;
    };
    wind = number("Viento", "wind");
    damping = number("Amortiguación", "damping");
    auto *fit = new QPushButton("Encuadrar cuerpo");
    layout->addWidget(fit);
    connect(fit, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "celestial.frame"}, {"region", "full"}}); });
    auto *save = new QPushButton("Exportar GLB animado…");
    layout->addWidget(save);
    connect(save, &QPushButton::clicked, this, [this] {
        play(false);
        auto path = QFileDialog::getSaveFileName(this, "Exportar animación",
                                                 view.scene.motion.clip + ".glb", "GLB (*.glb)");
        if (path.isEmpty())
            return;
        if (!path.endsWith(".glb", Qt::CaseInsensitive))
            path += ".glb";
        dispatch({{"command", "motion.export"}, {"path", path}});
    });
    box->addStretch();
    sync();
}
void MotionPanel::play(bool on) {
    timer.stop();
    if (on && view.motionMode && duration(view.scene.motion) && motionReady(view.scene)) {
        start = view.scene.motion.frame;
        elapsed.restart();
        timer.start(1000 / motionFps);
    }
    playback->setText(timer.isActive() ? "Pausa" : "Reproducir");
    bone->parentWidget()->setEnabled(!timer.isActive());
    savePose->setEnabled(!timer.isActive());
    saveFoot->setEnabled(!timer.isActive());
}
void MotionPanel::timeline() {
    const auto &m = view.scene.motion;
    QSignalBlocker a(track), b(frame);
    int end = std::max(0, duration(m) - 1);
    track->setRange(0, end);
    track->setValue(m.frame);
    frame->setRange(0, end);
    frame->setSuffix(QString(" / %1").arg(end));
    frame->setValue(m.frame);
    auto values = m.keys.value(view.selectedBone);
    auto r = keyAngles(m, view.selectedBone);
    for (int i = 0; i < 3; i++)
        angle[i]->setValue(qRound(r[i]));
    remove->setEnabled(values.contains(m.frame));
    QStringList labels;
    for (int f : values.keys())
        labels << QString::number(f);
    keys->setText(labels.empty() ? "Sin claves en este hueso" : "Claves · " + labels.join(", "));
}
void MotionPanel::sync() {
    play(false);
    if (!view.motionMode)
        return;
    const auto &m = view.scene.motion;
    bool ready = motionReady(view.scene), active = ready && duration(m);
    create->setEnabled(ready);
    create->setText(active ? "Reemplazar" : "Crear clip");
    if (active)
        clips->setCurrentIndex(clips->findData(m.clip));
    status->setText(
        !ready ? "Crea un cuerpo nativo en Anatomía o Vestuario."
        : active
            ? QString("%1 · %2 huesos · %3 fps").arg(clips->currentText()).arg(JointCount).arg(motionFps)
            : "Elige una animación para el cuerpo.");
    controls->setVisible(active);
    bone->setCurrentIndex(view.selectedBone);
    bones->setChecked(view.showBones);
    physics->setChecked(m.physics);
    QSignalBlocker a(wind), b(damping);
    wind->setValue(m.wind);
    damping->setValue(m.damping);
    wind->setEnabled(m.physics);
    damping->setEnabled(m.physics);
    timeline();
}
} // namespace deylam
