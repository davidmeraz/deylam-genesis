#include "rigpanel.h"
#include "osteology.h"
#include <QtWidgets>
namespace deylam {
RigPanel::RigPanel(View &v, std::function<bool(J)> dispatch) : view(v) {
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    toggle = new QCheckBox("Anatomía del rig");
    toggle->setObjectName("anatomicalRig");
    box->addWidget(toggle);
    options = new QWidget;
    box->addWidget(options);
    auto *layout = new QVBoxLayout(options);
    layout->setContentsMargins(0, 0, 0, 0);
    connect(toggle, &QCheckBox::clicked, this, [this](bool on) {
        view.anatomyRig = on;
        if (on)
            view.showBones = true;
        view.changed();
    });
    auto *opacity = new QSlider(Qt::Horizontal);
    opacity->setRange(0, 100);
    opacity->setValue(view.skinOpacity);
    auto *row = new QHBoxLayout;
    auto *label = new QLabel;
    auto update = [this, label](int value) {
        view.skinOpacity = value;
        label->setText(QString("Piel %1 %").arg(value));
        view.requestUpdate();
    };
    update(view.skinOpacity);
    connect(opacity, &QSlider::valueChanged, this, update);
    row->addWidget(label);
    row->addWidget(opacity);
    layout->addLayout(row);
    auto option = [&](QString text, bool &flag) {
        auto *check = new QCheckBox(text);
        check->setChecked(flag);
        layout->addWidget(check);
        connect(check, &QCheckBox::clicked, this, [this, &flag](bool on) {
            flag = on;
            view.refresh(false);
        });
    };
    option("Ejes locales", view.rigAxes);
    option("Pesos del hueso activo", view.weightMap);
    auto setting = [&](QString key, QString text) {
        auto *check = new QCheckBox(text);
        switches[key] = check;
        layout->addWidget(check);
        connect(check, &QCheckBox::clicked, this, [this, key, dispatch](bool on) {
            if (!dispatch({{"command", "motion.rig"}, {"values", J{{key, on}}}}))
                sync();
        });
    };
    setting("autoFit", "Adaptar al cuerpo");
    setting("limits", "Límites articulares");
    setting("twist", "Escápulas y torsión");
    muscle = new QSpinBox;
    muscle->setRange(0, 100);
    muscle->setPrefix("Respuesta muscular ");
    muscle->setSuffix(" %");
    muscle->setKeyboardTracking(false);
    layout->addWidget(muscle);
    connect(muscle, &QSpinBox::valueChanged, this, [this, dispatch](int value) {
        if (!dispatch({{"command", "motion.rig"}, {"values", J{{"muscle", value}}}}))
            sync();
    });
    setting("ground", "Contacto con el suelo");
    balance = new QSpinBox;
    balance->setRange(0, 100);
    balance->setPrefix("Equilibrio lateral ");
    balance->setSuffix(" %");
    balance->setKeyboardTracking(false);
    layout->addWidget(balance);
    connect(balance, &QSpinBox::valueChanged, this, [this, dispatch](int value) {
        if (!dispatch({{"command", "motion.rig"}, {"values", J{{"balance", value}}}}))
            sync();
    });
    auto *root = new QHBoxLayout;
    layout->addLayout(root);
    for (int k = 0; k < 3; ++k) {
        pelvis[k] = new QSpinBox;
        pelvis[k]->setPrefix(QString("XYZ").mid(k, 1) + " ");
        pelvis[k]->setRange(-300, 300);
        root->addWidget(pelvis[k]);
    }
    auto *move = new QPushButton("Desplazar pelvis (mm)");
    layout->addWidget(move);
    connect(move, &QPushButton::clicked, this, [this, dispatch] {
        dispatch(
            {{"command", "motion.rig"},
             {"values", J{{"pelvis", A{pelvis[0]->value(), pelvis[1]->value(), pelvis[2]->value()}}}}});
    });
    selected = new QLabel;
    selected->setWordWrap(true);
    layout->addWidget(selected);
    auto *test = new QHBoxLayout;
    layout->addLayout(test);
    for (bool positive : {false, true}) {
        auto *button = new QPushButton(positive ? "Máximo" : "Mínimo");
        button->setToolTip("Mantén pulsado para probar el límite desde reposo");
        test->addWidget(button);
        connect(button, &QPushButton::pressed, this, [this, positive] {
            if (view.pauseRig)
                view.pauseRig();
            auto clip = view.scene.motion;
            clip.clip = "rest";
            clip.frames = 12;
            clip.physics = false;
            clip.keys.clear();
            clip.tangents.clear();
            clip.ik.clear();
            int j = view.selectedBone;
            auto range = jointRange(j);
            clip.keys[j][0] =
                QQuaternion::fromAxisAndAngle(range.axis, positive ? range.maximum : range.minimum)
                    .toEulerAngles();
            view.posePreview =
                std::make_shared<Pose>(sampleClip(skeleton(view.display()), clip).first());
            view.updatePose();
        });
        connect(button, &QPushButton::released, this, [this] {
            view.posePreview.reset();
            view.updatePose();
        });
    }
    auto *axisRow = new QHBoxLayout;
    layout->addLayout(axisRow);
    for (int i = 0; i < 3; ++i) {
        offset[i] = new QSpinBox;
        offset[i]->setPrefix(QString("XYZ").mid(i, 1) + " ");
        offset[i]->setRange(-40, 40);
        axisRow->addWidget(offset[i]);
    }
    auto *mirror = new QCheckBox("Simetría X");
    mirror->setChecked(true);
    layout->addWidget(mirror);
    auto *apply = new QPushButton("Aplicar pivote (mm)");
    layout->addWidget(apply);
    connect(apply, &QPushButton::clicked, this, [this, dispatch, mirror] {
        dispatch({{"command", "motion.pivot"},
                  {"bone", boneNames[view.selectedBone]},
                  {"offset", A{offset[0]->value(), offset[1]->value(), offset[2]->value()}},
                  {"mirror", mirror->isChecked()}});
    });
}
void RigPanel::sync() {
    toggle->setChecked(view.inspectRig());
    options->setVisible(view.inspectRig());
    const auto &rig = view.scene.motion.rig;
    QSignalBlocker block(muscle);
    muscle->setValue(rig.muscle);
    QSignalBlocker balanceBlock(balance);
    balance->setValue(rig.balance);
    for (int k = 0; k < 3; ++k)
        pelvis[k]->setValue(qRound(rig.pelvis[k]));
    auto values = rigData(rig);
    for (auto [key, check] : switches.asKeyValueRange())
        check->setChecked(values[key].toBool());
    auto range = jointRange(view.selectedBone);
    selected->setText(QString("%1 · %2° a %3°")
                          .arg(boneNames[view.selectedBone])
                          .arg(range.minimum)
                          .arg(range.maximum));
    for (int i = 0; i < 3; ++i)
        offset[i]->setValue(qRound(rig.pivots.value(view.selectedBone)[i]));
}
} // namespace deylam
