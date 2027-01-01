#include "panels/reachpanel.h"
#include "animation/motion.h"
#include "anatomy/polish.h"
#include "references/referenceplate.h"
#include "ui/section.h"
#include <QtWidgets>

namespace deylam {
ReachPanel::ReachPanel(View &v, std::function<bool(J)> fn, bool legs)
    : view(v), study(legs ? v.legs : v.arms), dispatch(std::move(fn)), name(legs ? "legs" : "arms") {
    setObjectName("handTools");
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(10);
    layout->addWidget(poses = new Section(name + "_poses", legs ? "Pose de prueba" : "Brazo y pose"));
    layout->addWidget(sculpting = new Section(name + "_sculpting", "Escultura local"));
    layout->addWidget(polishing = new Section(name + "_polish", "Pulido de la zona"));
    layout->addStretch();
    addPoses();
    addSculpting();
    addPolish();

    reference = new QWidget;
    reference->setObjectName("handGuide");
    auto *guide = new QVBoxLayout(reference);
    guide->addWidget(drawing = new Section(name + "_drawing", "Dibujo de la zona"), 1);
    guide->addWidget(details = new Section(name + "_details", "Lámina de detalle"));
    addDrawing();
    addDetails();
    delay.setSingleShot(true);
    delay.setInterval(180);
    connect(&delay, &QTimer::timeout, this, [this] {
        if (!study.active || !compareButton->isChecked())
            return;
        if (view.stroke) {
            delay.start();
            return;
        }
        try {
            compare(true);
        } catch (const std::exception &e) {
            summary->setText(e.what());
        }
    });
}

void ReachPanel::addPoses() {
    if (!study.feet) {
        auto *row = new QHBoxLayout;
        poses->content->addLayout(row);
        auto *group = new QButtonGroup(this);
        for (bool left : {true, false}) {
            auto *button = new QPushButton(left ? "Izquierdo" : "Derecho");
            button->setObjectName(left ? "reachLeft" : "reachRight");
            button->setCheckable(true);
            group->addButton(button);
            sides << button;
            row->addWidget(button);
            connect(button, &QPushButton::clicked, this, [this, left] {
                study.left = left;
                view.focusLimb(study.angle);
                view.changed();
            });
        }
    }
    pose = new QComboBox;
    pose->setObjectName("reachPose");
    const QList<std::pair<QString, QString>> tests =
        study.feet ? QList<std::pair<QString, QString>>{{"normal", "De pie · dibujos"},
                                                        {"kneeFold", "Rodillas flexionadas"},
                                                        {"liftLeft", "Elevar rodilla izquierda"},
                                                        {"liftRight", "Elevar rodilla derecha"},
                                                        {"squat", "Sentadilla"},
                                                        {"strideLeft", "Paso izquierdo"},
                                                        {"strideRight", "Paso derecho"}}
                   : QList<std::pair<QString, QString>>{{"horizontal", "En T · dibujos"},
                                                        {"normal", "Reposo · escultura"},
                                                        {"elbowBend", "Codos a 90°"},
                                                        {"elbowFold", "Codos cerrados"},
                                                        {"down", "Brazos abajo"},
                                                        {"raised", "Brazos elevados"},
                                                        {"wristFlex", "Flexión de muñeca"},
                                                        {"wristExtend", "Extensión de muñeca"}};
    for (const auto &[test, label] : tests)
        pose->addItem(label, (study.feet ? legTests : armTests).indexOf(test));
    pose->setToolTip("Prueba temporal. El cuerpo y su animación no cambian.");
    poses->content->addWidget(pose);
    connect(pose, &QComboBox::currentIndexChanged, this, [this] {
        (study.feet ? view.legTest : view.armTest) = pose->currentData().toInt();
        view.refresh();
        view.changed();
    });
}

void ReachPanel::addSculpting() {
    level = new QComboBox;
    level->addItems({"Base · animación", "Detalle 1 · ×4", "Detalle 2 · ×16"});
    sculpting->content->addWidget(level);
    connect(level, &QComboBox::activated, this, [this](int i) {
        if (!dispatch({{"command", "anatomy.detail"}, {"level", i}}))
            sync();
    });
    region = new QComboBox;
    region->setObjectName("reachZone");
    region->addItems(study.feet ? QStringList{"Piernas completas", "Pelvis", "Glúteos", "Muslos", "Rodillas",
                                              "Pantorrillas", "Tobillos"}
                                : QStringList{"Brazo completo", "Hombro", "Axila", "Brazo superior", "Codo",
                                              "Antebrazo", "Muñeca"});
    region->setToolTip("Limita el pincel y el pulido. Los dos lados cambian juntos con la simetría.");
    sculpting->content->addWidget(region);
    connect(region, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.sculptRegion = (study.feet ? legZones : armZones).at(i);
        definition->setEnabled(supportsDefinition(view.sculptRegion));
        review->clear();
        if (view.reliefMap || view.curvatureMap)
            view.refresh();
    });
    heat = new QCheckBox("Mapa de relieve");
    curvature = new QCheckBox("Mapa de curvatura");
    curvature->setToolTip("Naranja para salientes y azul para depresiones");
    for (auto *map : {heat, curvature}) {
        sculpting->content->addWidget(map);
        connect(map, &QCheckBox::clicked, this, [this, map](bool on) {
            (map == heat ? curvature : heat)->setChecked(false);
            view.reliefMap = on && map == heat;
            view.curvatureMap = on && map == curvature;
            view.refresh();
        });
    }
    auto *sculpt = new QPushButton("Esculpir en reposo   ·   B");
    sculpt->setProperty("primary", true);
    sculpting->content->addWidget(sculpt);
    connect(sculpt, &QPushButton::clicked, this, [this] {
        view.setSculpt(true);
        view.requestActivate();
    });
}

void ReachPanel::addPolish() {
    auto *form = new QFormLayout;
    polishing->content->addLayout(form);
    auto field = [&](const QString &label, int low, int high, int initial) {
        auto *box = new QSpinBox;
        box->setRange(low, high);
        box->setValue(initial);
        if (high == 100)
            box->setSuffix(" %");
        form->addRow(label, box);
        return box;
    };
    auto *strength = field("Suavizar", 0, 100, 35);
    definition = field("Definición", -100, 100, 0);
    auto *iterations = field("Pasadas", 1, 8, 2);
    auto *diagnose = new QPushButton("Diagnosticar superficie");
    polishing->content->addWidget(diagnose);
    connect(diagnose, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "anatomy.diagnose"}, {"region", view.sculptRegion}}); });
    auto *row = new QHBoxLayout;
    polishing->content->addLayout(row);
    for (bool preview : {true, false}) {
        auto *button = new QPushButton(preview ? "Simular" : "Aplicar");
        row->addWidget(button);
        connect(button, &QPushButton::clicked, this, [=, this] {
            dispatch({{"command", "anatomy.polish"},
                      {"region", view.sculptRegion},
                      {"preview", preview},
                      {"protect", true},
                      {"strength", strength->value()},
                      {"definition", definition->isEnabled() ? definition->value() : 0},
                      {"iterations", iterations->value()}});
        });
    }
    review = new QLabel;
    review->setWordWrap(true);
    review->setObjectName("sub");
    polishing->content->addWidget(review);
}

void ReachPanel::addDrawing() {
    auto *tabs = new QHBoxLayout;
    drawing->content->addLayout(tabs);
    original = new QPushButton("Dibujo");
    compareButton = new QPushButton("Comparar");
    compareButton->setObjectName("compareReach");
    auto *modes = new QButtonGroup(this);
    for (auto *b : {original, compareButton}) {
        b->setCheckable(true);
        modes->addButton(b);
        tabs->addWidget(b);
    }
    original->setChecked(true);
    connect(modes, &QButtonGroup::buttonToggled, this, [this](QAbstractButton *, bool on) {
        if (on)
            schedule();
    });
    auto *grid = new QGridLayout;
    drawing->content->addLayout(grid);
    auto *group = new QButtonGroup(this);
    const auto &labels = study.zone().labels();
    for (int i = 0; i < labels.size(); ++i) {
        auto *b = new QPushButton(labels[i]);
        b->setCheckable(true);
        angles << b;
        group->addButton(b);
        grid->addWidget(b, i / 2, i % 2, 1, i == 4 ? 2 : 1);
        connect(b, &QPushButton::clicked, this, [this, i] {
            view.focusLimb(i);
            displayPlate();
        });
    }
    summary = new QLabel;
    summary->setAlignment(Qt::AlignCenter);
    summary->setWordWrap(true);
    drawing->content->addWidget(summary);
    plate = new ReferencePlate;
    plate->setMinimumSize(200, 155);
    drawing->content->addWidget(plate, 1);
    legend = new QLabel("<span style='color:#2cd5c1'>■ Solo modelo</span> &nbsp; "
                        "<span style='color:#ff7768'>■ Solo dibujo</span>");
    legend->setObjectName("comparisonLegend");
    legend->setAlignment(Qt::AlignCenter);
    drawing->content->addWidget(legend);
    auto *row = new QHBoxLayout;
    drawing->content->addLayout(row);
    overlay = new QCheckBox("Superponer");
    overlay->setObjectName("plateOverlay");
    overlay->setToolTip("Muestra el dibujo sobre el modelo, en la pose del dibujo.");
    row->addWidget(overlay);
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        study.overlay = on;
        if (on && (study.camera.side == "orbit" || study.angle == 4))
            view.focusLimb(study.angle % 4);
        if (on && !view.drawnPose())
            view.showDrawnPose();
        else
            view.refresh(false);
        view.changed();
    });
    opacity = new QSlider(Qt::Horizontal);
    opacity->setRange(0, 100);
    opacity->setToolTip("Opacidad del dibujo");
    row->addWidget(opacity, 1);
    connect(opacity, &QSlider::valueChanged, this, [this](int value) {
        for (auto &r : study.refs)
            r.opacity = value * .01f;
        view.refresh(false);
    });
}

void ReachPanel::addDetails() {
    source = new QLabel;
    source->setObjectName("sub");
    source->setWordWrap(true);
    details->content->addWidget(source);
    useDetail = new QCheckBox("Usar las láminas de detalle");
    useDetail->setObjectName("useDetail");
    useDetail->setToolTip("Sin marcar, la zona se compara con los dibujos de cuerpo completo.");
    details->content->addWidget(useDetail);
    connect(useDetail, &QCheckBox::clicked, this, [this](bool on) {
        study.details = on;
        view.refresh();
        schedule();
    });
    auto *row = new QHBoxLayout;
    details->content->addLayout(row);
    auto *guide = new QPushButton("Guardar recorte…");
    guide->setToolTip("Guarda esta vista recortada del dibujo de cuerpo completo. Sirve de guía para "
                      "dibujar o generar la lámina" +
                      QString(study.feet ? "." : ". Muestra siempre el brazo izquierdo."));
    auto *open = new QPushButton("Cargar…");
    open->setToolTip("La lámina se ajusta sobre el cuerpo y se rechaza si cambia sus proporciones.");
    remove = new QPushButton("Quitar");
    for (auto *b : {guide, open, remove})
        row->addWidget(b);
    const auto command = [this](const QString &verb) {
        return J{{"command", name + verb}, {"view", study.zone().views()[study.angle]}};
    };
    connect(guide, &QPushButton::clicked, this, [this, command] {
        auto j = command(".guide");
        const auto file = QFileDialog::getSaveFileName(
            this, "Guardar recorte", QDir(folder).filePath(name + '_' + j["view"].toString() + ".png"),
            "Imagen (*.png)");
        if (file.isEmpty())
            return;
        j["path"] = file;
        dispatch(j);
    });
    connect(open, &QPushButton::clicked, this, [this, command] {
        auto j = command(".detail");
        const auto file = QFileDialog::getOpenFileName(this, "Lámina de detalle", folder,
                                                       "Imagen (*.png *.jpg *.jpeg)");
        if (file.isEmpty())
            return;
        j["path"] = file;
        study.details = true;
        dispatch(j);
    });
    connect(remove, &QPushButton::clicked, this, [this, command] {
        auto j = command(".detail");
        j["remove"] = true;
        dispatch(j);
    });
    perView = {guide, open};
}

void ReachPanel::project(const QString &file) {
    delay.stop();
    folder = file.isEmpty() ? QString() : QFileInfo(file).path();
    study.refs = {};
    study.overlay = study.quad = false;
    study.details = true;
    study.angle = 0;
    comparison = {};
    review->clear();
    original->setChecked(true);
}

void ReachPanel::sync() {
    const QSignalBlocker blockPose(pose), blockRegion(region), blockOpacity(opacity);
    const int test = study.feet ? view.legTest : view.armTest;
    pose->setCurrentIndex(pose->findData(test));
    for (int i = 0; i < sides.size(); ++i)
        sides[i]->setChecked(study.left == !i);
    poses->setNote(pose->currentText().section(" · ", 0, 0));
    level->setCurrentIndex(view.scene.anatomy.detailLevel);
    region->setCurrentIndex((study.feet ? legZones : armZones).indexOf(view.sculptRegion));
    definition->setEnabled(supportsDefinition(view.sculptRegion));
    heat->setChecked(view.reliefMap);
    curvature->setChecked(view.curvatureMap);
    opacity->setValue(qRound(study.refs[0].opacity * 100));
    schedule();
}

void ReachPanel::schedule() {
    comparison = {};
    displayPlate();
    if (study.active && compareButton->isChecked())
        delay.start();
}

void ReachPanel::displayPlate() {
    const int i = study.angle;
    const auto &views = study.zone().views();
    const auto &labels = study.zone().labels();
    const bool ready = i < 4 && !study.refs[i].image.isNull();
    const bool comparing = compareButton->isChecked() && comparison.images.contains(views[i]);
    const auto scores = comparison.report["views"].toObject();
    for (int k = 0; k < labels.size(); ++k) {
        auto label = labels[k];
        if (compareButton->isChecked() && scores.contains(views[k]))
            label += QString("   %1 %").arg(scores[views[k]].toObject()["iou"].toDouble(), 0, 'f', 1);
        angles[k]->setText(label);
        angles[k]->setChecked(k == i);
    }
    plate->image = comparing ? comparison.images.value(views[i])
                   : ready   ? reachCrop(study.refs[i], study.plates[i], study.feet ? 640 : 960)
                             : QImage();
    plate->notice = i == 4 ? "Tres cuartos solo muestra el modelo."
                           : "Carga los dibujos de cuerpo completo en Proporciones, Referencias.";
    plate->update();
    legend->setVisible(comparing);
    if (comparing) {
        const QStringList parts = study.feet
                                      ? QStringList{"Pelvis", "Muslo", "Rodilla", "Pantorrilla", "Tobillo"}
                                      : QStringList{"Hombro", "Brazo", "Codo", "Antebrazo", "Muñeca"};
        const auto errors = scores[views[i]].toObject()["zoneErrorsMm"].toObject();
        QStringList text;
        for (int k = 0; k < parts.size(); ++k)
            text << QString("%1 %2").arg(parts[k]).arg(errors[study.zone().parts()[k]].toDouble(), 0, 'f', 0);
        summary->setText("Diferencia en mm\n" + text.join("  ·  "));
    } else
        summary->setText(i == 4 ? "Tres cuartos · sin dibujo" : "Los dibujos del cuerpo dan las medidas");

    int count = 0;
    for (int k = 0; k < 4; ++k)
        count += view.scene.refs.contains(key(k));
    const bool detailed = i < 4 && view.scene.refs.contains(key(i));
    details->setNote(QString("%1 de 4 vistas").arg(count));
    source->setText(i == 4 ? "Elige una vista con dibujo."
                    : detailed ? "Esta vista tiene una lámina propia."
                               : "Esta vista usa el dibujo de cuerpo completo.");
    useDetail->setEnabled(count > 0);
    useDetail->setChecked(study.details && count > 0);
    remove->setEnabled(detailed);
    for (auto *b : perView)
        b->setEnabled(i < 4 && view.scene.refs.contains(bodyReferencePrefix(view.scene) + study.zone().views()[i]));
    overlay->setEnabled(i == 4 || ready);
    overlay->setChecked(study.overlay && view.drawnPose());
}

Comparison ReachPanel::compare(bool show) {
    require(study.active, study.feet ? "Abre Piernas antes de comparar" : "Abre Brazos antes de comparar");
    auto result = compareReach(view.body, study.zone(), study.details);
    if (show) {
        compareButton->setChecked(true);
        delay.stop();
        comparison = result;
        displayPlate();
    }
    return result;
}

void ReachPanel::report(const J &result) {
    const auto before = result["before"].toObject(), after = result["after"].toObject();
    QString text = QString("Irregularidad %1 mm").arg(before["rmsMm"].toDouble(), 0, 'f', 3);
    if (after.empty())
        text += QString("\n%1 salientes · %2 hundimientos")
                    .arg(before["bumps"].toInt())
                    .arg(before["dents"].toInt());
    else
        text += QString(" → %1 mm\n").arg(after["rmsMm"].toDouble(), 0, 'f', 3) +
                (result["applied"].toBool()    ? "Aplicado"
                 : result["accepted"].toBool() ? "Simulación aceptada"
                                               : result["reason"].toString());
    review->setText(text);
}
} // namespace deylam
