#include "anatomypanel.h"
#include "anatomy.h"
#include "polish.h"
#include "intelligence.h"
#include "motion.h"
#include "celestial.h"
#include <QtWidgets>
namespace deylam {
void AnatomyPanel::captureBase() {
    QDialog dialog(this);
    dialog.setWindowTitle("Vincular cuerpo maestro");
    QFormLayout layout(&dialog);
    auto *help =
        new QLabel("Incluye todas las piezas de esta escena. Usa un cuerpo en metros, de pie y en pose "
                   "A o T. La forma actual será la referencia de los próximos ajustes.");
    help->setWordWrap(true);
    help->setMinimumWidth(320);
    layout.addRow(help);
    auto *heads = new QDoubleSpinBox;
    heads->setRange(6, 9);
    heads->setSingleStep(.1);
    heads->setValue(8);
    auto *legs = new QDoubleSpinBox;
    legs->setRange(44, 56);
    legs->setSingleStep(.5);
    legs->setSuffix(" %");
    legs->setValue(50);
    layout.addRow("Altura en cabezas", heads);
    layout.addRow("Del suelo a la entrepierna", legs);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout.addRow(buttons);
    if (dialog.exec() == QDialog::Accepted)
        dispatch({{"command", "anatomy.bind"}, {"heads", heads->value()}, {"legs", legs->value()}});
}
AnatomyPanel::AnatomyPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(9);
    auto *header = new QLabel("Nuevo cuerpo maestro");
    header->setStyleSheet("font-weight:600;color:#c7afff;");
    layout->addWidget(header);
    auto *choices = new QHBoxLayout;
    for (QString profile : QStringList{"male", "female"}) {
        auto *b = new QPushButton(profile == "male" ? "Masculino" : "Femenino");
        choices->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, profile] {
            if (!view.scene.meshes.empty() || !view.scene.refs.empty()) {
                if (QMessageBox::question(
                        this, "Nuevo cuerpo", "¿Abrir un proyecto nuevo para esta base?",
                        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                    return;
                if (!dispatch({{"command", "project.new"}}) || !view.scene.meshes.empty() ||
                    !view.scene.refs.empty())
                    return;
            }
            dispatch({{"command", "anatomy.create"}, {"profile", profile}});
        });
    }
    layout->addLayout(choices);
    bind = new QPushButton("Vincular escena como base");
    layout->addWidget(bind);
    connect(bind, &QPushButton::clicked, this, [this] { captureBase(); });
    status = new QLabel;
    status->setWordWrap(true);
    status->setObjectName("sub");
    layout->addWidget(status);
    workspace = new QWidget;
    auto *actions = new QGridLayout(workspace);
    actions->setContentsMargins(0, 0, 0, 0);
    auto *brush = new QPushButton("Esculpir  ·  B");
    brush->setToolTip("Esculpe la base en reposo. B regresa a Proporciones.");
    auto *compare = new QPushButton("Comparar");
    auto *refs = new QPushButton("Referencias del cuerpo…");
    actions->addWidget(brush, 0, 0);
    actions->addWidget(compare, 0, 1);
    actions->addWidget(refs, 1, 0, 1, 2);
    pose = new QCheckBox("Ver pose del clip");
    overlay = new QCheckBox("Superponer referencia");
    actions->addWidget(pose, 2, 0, 1, 2);
    actions->addWidget(overlay, 3, 0, 1, 2);
    connect(brush, &QPushButton::clicked, this, [this] {
        view.setSculpt(true);
        view.requestActivate();
    });
    connect(refs, &QPushButton::clicked, this, [this] { dispatch({{"command", "intelligence.mode"}}); });
    connect(compare, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "intelligence.compare"}, {"body", true}}); });
    connect(pose, &QCheckBox::clicked, this, [this](bool on) {
        view.bodyPose = on;
        view.refresh();
    });
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        view.bodyOverlay = on;
        view.refresh(false);
    });
    auto *focus = new QPushButton("Encuadrar hombros");
    actions->addWidget(focus, 4, 0, 1, 2);
    connect(focus, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "celestial.frame"}, {"region", "shoulders"}}); });
    armTest = new QComboBox;
    armTest->setObjectName("armTest");
    armTest->addItems({"Sin prueba de brazos", "Brazos bajos", "Pose A", "Pose T", "Brazos elevados",
                       "Separar dedos", "Agarre suave", "Flexionar muñecas", "Extender muñecas",
                       "Oposición del pulgar", "Pinza pulgar–índice"});
    armTest->setToolTip("Solo cambia el visor. La comparación usa el clip o el reposo. Al esculpir se "
                        "cancela la prueba.");
    actions->addWidget(armTest, 5, 0, 1, 2);
    connect(armTest, &QComboBox::currentIndexChanged, this, [this](int index) {
        view.legTest = 0;
        view.armTest = index;
        view.refresh();
        sync();
    });
    for (QString key : {"pelvis", "legs"}) {
        auto *button = new QPushButton(key == "legs" ? "Piernas" : "Pelvis");
        button->setToolTip(key == "legs" ? "Encuadrar ambas piernas"
                                         : "Encuadrar la pelvis y los glúteos");
        actions->addWidget(button, 6, key == "legs");
        connect(button, &QPushButton::clicked, this,
                [this, key] { dispatch({{"command", "celestial.frame"}, {"region", key}}); });
    }
    legTest = new QComboBox;
    legTest->setObjectName("legTest");
    legTest->addItems({"Sin prueba de piernas", "Paso izquierdo", "Paso derecho",
                       "Elevar rodilla izquierda", "Elevar rodilla derecha", "Sentadilla",
                       "Elevar puntas", "Estirar pies"});
    legTest->addItems(footGestureLabels.mid(1));
    legTest->setToolTip("Vista temporal. Sustituye la prueba de brazos y conserva el clip original.");
    actions->addWidget(legTest, 7, 0, 1, 2);
    connect(legTest, &QComboBox::currentIndexChanged, this, [this](int index) {
        view.armTest = 0;
        view.legTest = index;
        view.refresh();
        sync();
    });
    const QStringList labels{"Mano izq.", "Mano der.", "Pie izq.", "Pie der."};
    for (int i = 0; i < limbFrames.size(); ++i) {
        auto key = limbFrames[i];
        auto *button = new QPushButton(labels[i]);
        button->setObjectName(key);
        button->setToolTip("Encuadrar y seguir la extremidad del personaje");
        actions->addWidget(button, 8 + i / 2, i % 2);
        connect(button, &QPushButton::clicked, this,
                [this, key] { dispatch({{"command", "celestial.frame"}, {"region", key}}); });
    }
    auto *toggle = new QPushButton("Pulido anatómico");
    toggle->setCheckable(true);
    toggle->setObjectName("polishTools");
    actions->addWidget(toggle, 10, 0, 1, 2);
    auto *tools = new QWidget;
    tools->hide();
    connect(toggle, &QPushButton::toggled, tools, &QWidget::setVisible);
    actions->addWidget(tools, 11, 0, 1, 2);
    auto *panel = new QGridLayout(tools);
    panel->setContentsMargins(0, 0, 0, 0);
    level = new QComboBox;
    level->setObjectName("detailLevel");
    level->addItems({"Base vinculada", "Detalle 1 · ×4", "Detalle 2 · ×16"});
    level->setToolTip("Los niveles 1 y 2 se guardan con el cuerpo y se exportan con la base estática. "
                      "El rig usa el nivel Base.");
    clearLayer = new QPushButton("Borrar nivel");
    panel->addWidget(level, 0, 0);
    panel->addWidget(clearLayer, 0, 1);
    connect(level, &QComboBox::activated, this, [this](int n) {
        if (!dispatch({{"command", "anatomy.detail"}, {"level", n}}))
            sync();
    });
    connect(clearLayer, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "anatomy.detail"}, {"level", level->currentIndex()}, {"clear", true}});
    });
    region = new QComboBox;
    region->setObjectName("bodyRegion");
    region->addItems({"Todo el cuerpo",
                      "Cuello",
                      "Hombros y clavículas",
                      "Pecho",
                      "Espalda",
                      "Abdomen",
                      "Pelvis",
                      "Brazos",
                      "Piernas",
                      "Manos",
                      "Pies",
                      "Cabeza",
                      "Deltoides",
                      "Axilas",
                      "Clavículas",
                      "Trapecios",
                      "Base del cuello",
                      "Glúteos",
                      "Muslos",
                      "Rodillas",
                      "Pantorrillas",
                      "Muñecas",
                      "Dedos de la mano",
                      "Pulgares",
                      "Tobillos",
                      "Antepiés", "Torso superior", "Cabeza y cuello", "Cráneo", "Mandíbula",
                      "Mentón", "Nuca"});
    region->setToolTip("Esta zona también limita los pinceles al pulsar B.");
    panel->addWidget(region, 1, 0, 1, 2);
    heat = new QCheckBox("Relieve · naranja + / azul −");
    heat->setToolTip(
        "Salientes en naranja, hundimientos en azul. La curvatura natural también produce color.");
    panel->addWidget(heat, 2, 0, 1, 2);
    connect(heat, &QCheckBox::clicked, this, [this](bool b) {
        view.reliefMap = b;
        view.refresh();
    });
    for (int d : {-1, 1}) {
        auto *rotate = new QPushButton(d > 0 ? "45°  →" : "←  45°");
        panel->addWidget(rotate, 3, d > 0);
        connect(rotate, &QPushButton::clicked, this,
                [this, d] { view.turn(qRound(view.scene.cam.yaw / 45) + d); });
    }
    auto field = [&](int row, QString name, int minimum, int maximum, int initial) {
        auto *box = new QSpinBox;
        box->setRange(minimum, maximum);
        box->setValue(initial);
        if (maximum == 100)
            box->setSuffix(" %");
        panel->addWidget(new QLabel(name), row, 0);
        panel->addWidget(box, row, 1);
        return box;
    };
    auto *strength = field(4, "Suavizar", 0, 100, 55);
    auto *definition = field(5, "Definición", -100, 100, 0);
    definition->setToolTip("En Base del cuello, los valores positivos rellenan la unión con el pecho. "
                           "En las demás zonas ajusta el relieve muscular.");
    auto *iterations = field(6, "Pasadas", 1, 8, 3);
    auto *protect = new QCheckBox("Proteger forma y siluetas");
    protect->setChecked(true);
    panel->addWidget(protect, 7, 0, 1, 2);
    review = new QLabel;
    review->setWordWrap(true);
    review->setObjectName("sub");
    panel->addWidget(review, 10, 0, 1, 2);
    auto *neck = new QPushButton("Encuadrar base del cuello");
    neck->setObjectName("frameNeckBase");
    neck->hide();
    panel->addWidget(neck, 11, 0, 1, 2);
    connect(neck, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "celestial.frame"}, {"region", "neckBase"}}); });
    connect(region, &QComboBox::currentIndexChanged, this, [this, definition, neck](int index) {
        view.sculptRegion = bodyRegions.at(index);
        neck->setVisible(view.sculptRegion == "neckBase");
        definition->setEnabled(supportsDefinition(view.sculptRegion));
        review->clear();
        if (view.reliefMap)
            view.refresh();
    });
    auto *check = new QPushButton("Diagnosticar superficie");
    panel->addWidget(check, 8, 0, 1, 2);
    connect(check, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "anatomy.diagnose"}, {"region", view.sculptRegion}}); });
    for (bool preview : {true, false}) {
        auto *button = new QPushButton(preview ? "Simular" : "Aplicar");
        button->setObjectName(preview ? "previewPolish" : "applyPolish");
        panel->addWidget(button, 9, !preview);
        connect(button, &QPushButton::clicked, this, [=, this] {
            dispatch({{"command", "anatomy.polish"},
                      {"region", view.sculptRegion},
                      {"preview", preview},
                      {"protect", protect->isChecked()},
                      {"strength", strength->value()},
                      {"definition", definition->isEnabled() ? definition->value() : 0},
                      {"iterations", iterations->value()}});
        });
    }
    layout->addWidget(workspace);
    form = new QWidget;
    auto *g = new QGridLayout(form);
    g->setContentsMargins(0, 0, 0, 0);
    g->setVerticalSpacing(7);
    g->setColumnStretch(1, 1);
    for (auto c : controls) {
        int i = rows.size();
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(qRound(c.min / c.step), qRound(c.max / c.step));
        slider->setMinimumWidth(64);
        slider->setObjectName(c.key);
        auto *field = new QDoubleSpinBox;
        field->setDecimals(c.step < 1 ? 1 : 0);
        field->setRange(c.min, c.max);
        field->setSuffix(c.unit);
        field->setSingleStep(c.step);
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setFixedWidth(72);
        field->setAlignment(Qt::AlignCenter);
        g->addWidget(new QLabel(c.label), i, 0);
        g->addWidget(slider, i, 1);
        g->addWidget(field, i, 2);
        rows.append({slider, field});
        connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, field, c, slider](int n) {
            double value = n * c.step;
            field->setValue(value);
            J cmd = {{"command", "anatomy.set"}, {"values", J{{c.key, value}}}};
            if (!slider->isSliderDown()) {
                dispatch(cmd);
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(slider, &QSlider::sliderReleased, this, [this, c] {
            if (before.anatomy.params != view.scene.anatomy.params)
                view.commit(before, QString("Anatomía · %1").arg(c.label));
            before = {};
        });
        connect(field, &QDoubleSpinBox::editingFinished, this,
                [field, slider, c] { slider->setValue(qRound(field->value() / c.step)); });
    }
    auto *guides = new QCheckBox("Mostrar proporciones");
    guides->setChecked(view.measurements);
    connect(guides, &QCheckBox::clicked, this, [this](bool enabled) {
        view.measurements = enabled;
        view.refresh(false);
    });
    g->addWidget(guides, rows.size(), 0, 1, 3);
    reset = new QPushButton("Restablecer proporciones");
    g->addWidget(reset, rows.size() + 1, 0, 1, 3);
    connect(reset, &QPushButton::clicked, this, [this] { dispatch({{"command", "anatomy.reset"}}); });
    refine = new QPushButton("Restaurar base anatómica");
    refine->setObjectName("refine");
    refine->setToolTip("Reemplaza la forma personalizada por la base de fábrica. Para conservarla, usa "
                       "Comparar → Afinar silueta.");
    g->addWidget(refine, rows.size() + 2, 0, 1, 3);
    connect(refine, &QPushButton::clicked, this, [this] { dispatch({{"command", "anatomy.refine"}}); });
    layout->addWidget(form);
    layout->addStretch();
}
void AnatomyPanel::report(const J &result) {
    auto before = result["before"].toObject(), after = result["after"].toObject();
    QString text = QString("Irregularidad %1 mm").arg(before["rmsMm"].toDouble(), 0, 'f', 3);
    if (after.empty())
        text += QString("\n%1 salientes · %2 hundimientos")
                    .arg(before["bumps"].toInt())
                    .arg(before["dents"].toInt());
    else {
        text += QString(" → %1 mm\nVolumen %2 → %3 L\n")
                    .arg(after["rmsMm"].toDouble(), 0, 'f', 3)
                    .arg(before["volumeL"].toDouble(), 0, 'f', 3)
                    .arg(after["volumeL"].toDouble(), 0, 'f', 3);
        text += result["applied"].toBool()    ? "Aplicado"
                : result["accepted"].toBool() ? "Simulación aceptada"
                                              : result["reason"].toString();
        if (result["referencesBefore"].toObject().empty())
            text += "\nSin vistas para comparar";
    }
    review->setText(text);
}
void AnatomyPanel::sync() {
    auto &s = view.scene;
    auto &a = s.anatomy;
    level->setCurrentIndex(a.detailLevel);
    clearLayer->setEnabled(a.detailLevel > 0 && !a.detail[a.detailLevel - 1].empty());
    region->setCurrentIndex(bodyRegions.indexOf(view.sculptRegion));
    heat->setChecked(view.reliefMap);
    bind->setVisible(!view.bodyMode);
    bind->setEnabled(!s.meshes.empty());
    workspace->setVisible(view.bodyMode && !s.meshes.empty());
    QSignalBlocker blockTest(armTest);
    armTest->setCurrentIndex(view.armTest);
    QSignalBlocker blockLegs(legTest);
    legTest->setCurrentIndex(view.legTest);
    pose->setEnabled(duration(s.motion) > 0 && !view.armTest && !view.legTest);
    pose->setChecked(view.bodyPose && pose->isEnabled());
    overlay->setChecked(view.bodyOverlay);
    bool ready = currentMaster(s);
    refine->setVisible(a.profile != "custom");
    form->setVisible(ready);
    if (!ready) {
        status->setText(a.profile.isEmpty() ? "Crea una base o vincula un personaje de la escena."
                                            : "La geometría cambió. Deshaz la edición o vincula la "
                                              "forma actual antes de ajustar las proporciones.");
        return;
    }
    QString profile = a.profile == "male"     ? "Masculino"
                      : a.profile == "female" ? "Femenino"
                                              : "Personalizado";
    status->setText(QString("%1   ·   %2 %3")
                        .arg(profile)
                        .arg(s.meshes.size())
                        .arg(s.meshes.size() == 1 ? "pieza" : "piezas"));
    if (view.bodyMode) {
        auto prefix = bodyReferencePrefix(s);
        auto source = prefix == "body_"          ? "vistas del cuerpo"
                      : prefix == "head_"        ? "lámina sin pelo"
                      : s.refs.contains("front") ? "vistas generales"
                                                 : "sin referencias";
        status->setText(QString("%1  ·  %2").arg(profile, source));
    }
    int i = 0;
    for (auto c : controls) {
        auto r = rows[i++];
        QSignalBlocker block(r.slider);
        double value = a.params[c.key].toDouble();
        r.slider->setValue(qRound(value / c.step));
        r.field->setValue(value);
    }
}
} // namespace deylam
