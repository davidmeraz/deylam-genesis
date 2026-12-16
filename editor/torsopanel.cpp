#include "torsopanel.h"
#include "polish.h"
#include <QtWidgets>

namespace deylam {
class TorsoPlate : public QWidget {
  public:
    QImage image;
    QString notice;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c25"));
        if (image.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        QRect target({}, image.size().scaled(size() - QSize(12, 12), Qt::KeepAspectRatio));
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, image);
    }
};

TorsoPanel::TorsoPanel(View &v, std::function<bool(J)> fn, bool head)
    : view(v), study(head ? v.headNeck : v.torso), dispatch(std::move(fn)), headMode(head),
      zones(head ? headNeckZones : torsoZones) {
    setObjectName("handTools");
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    auto title = [&](QString name) {
        auto *label = new QLabel(name);
        label->setObjectName("handTitle");
        layout->addWidget(label);
    };
    if (headMode) {
        title("Cabeza y cuello · reposo");
    } else {
        title("Movilidad de hombros");
        pose = new QComboBox;
        pose->setObjectName("torsoPose");
        pose->addItems({"Reposo · escultura", "Brazos abajo", "Postura de descanso", "En T · referencia",
                        "Brazos elevados"});
        layout->addWidget(pose);
        connect(pose, &QComboBox::currentIndexChanged, this, [this](int i) {
            view.armTest = i;
            view.refresh();
            schedule();
        });
    }
    auto *frame = new QHBoxLayout;
    for (bool neck : {false, true}) {
        auto *button = new QPushButton(neck ? "Acercar cuello" : headMode ? "Encuadrar" : "Ver torso");
        frame->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, neck] {
            view.focusLimb(study.angle);
            if (neck) {
                study.camera.target = V(0, (headMode ? -.29f : .095f) * study.frames[0].span, 0);
                study.camera.span = headMode ? .56f : .38f;
            }
            view.refresh(false);
        });
    }
    layout->addLayout(frame);
    title("Escultura local");
    level = new QComboBox;
    level->addItems({"Base · animación", "Detalle 1 · ×4", "Detalle 2 · ×16"});
    layout->addWidget(level);
    connect(level, &QComboBox::activated, this, [this](int i) {
        if (!dispatch({{"command", "anatomy.detail"}, {"level", i}}))
            sync();
    });
    zone = new QComboBox;
    zone->setObjectName(headMode ? "headNeckZone" : "torsoZone");
    if (headMode)
        zone->addItems({"Cabeza y cuello", "Cabeza", "Cráneo", "Mandíbula", "Mentón", "Nuca", "Cuello",
                        "Base del cuello"});
    else
        zone->addItems({"Torso superior", "Cuello", "Base del cuello", "Clavículas", "Hombros",
                        "Deltoides", "Axilas", "Pectorales", "Trapecios", "Espalda"});
    layout->addWidget(zone);
    connect(zone, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.sculptRegion = zones.at(i);
        definition->setEnabled(supportsDefinition(view.sculptRegion));
        review->clear();
        if (headMode)
            displayPlate();
        if (view.reliefMap || view.curvatureMap)
            view.refresh();
    });
    heat = new QCheckBox("Mapa de relieve");
    layout->addWidget(heat);
    connect(heat, &QCheckBox::clicked, this, [this](bool on) {
        if (on && jawLayers)
            jawLayers->setCurrentIndex(0);
        view.curvatureMap = false;
        curvature->setChecked(false);
        view.reliefMap = on;
        view.refresh();
    });
    curvature = new QCheckBox("Mapa de curvatura");
    curvature->setObjectName("curvatureMap");
    curvature->setToolTip("Naranja para salientes y azul para depresiones");
    layout->addWidget(curvature);
    connect(curvature, &QCheckBox::clicked, this, [this](bool on) {
        if (on && jawLayers)
            jawLayers->setCurrentIndex(0);
        view.reliefMap = false;
        heat->setChecked(false);
        view.curvatureMap = on;
        view.refresh();
    });
    if (headMode) {
        jawLayers = new QComboBox;
        jawLayers->setObjectName("jawLayers");
        jawLayers->addItems({"Sin mapa mandibular", "Todas las capas"});
        const QStringList names{"Masetero", "Borde mandibular", "Ángulo mandibular", "Plano inferior",
                                "Unión con el cuello"};
        for (int k = 0; k < names.size(); ++k) {
            auto c = View::jawColors[k];
            QPixmap swatch(14, 14);
            swatch.fill(QColor::fromRgbF(c.x(), c.y(), c.z()));
            jawLayers->addItem(QIcon(swatch), names[k]);
        }
        layout->addWidget(jawLayers);
        connect(jawLayers, &QComboBox::currentIndexChanged, this, [this](int index) {
            view.jawMap = index;
            if (index) {
                view.reliefMap = view.curvatureMap = false;
                heat->setChecked(false);
                curvature->setChecked(false);
            }
            view.refresh();
        });
    }
    auto *volume = new QPushButton(headMode ? "Estructura mandibular…" : "Anatomía volumétrica…");
    volume->setObjectName("volumeInspector");
    layout->addWidget(volume);
    connect(volume, &QPushButton::clicked, this,
            [this] { volumeInspector(headMode ? Guide::Structure : Guide::Automatic); });
    if (headMode) {
        auto *planes = new QPushButton("Mandíbula y pómulos…");
        planes->setObjectName("facialPlanes");
        layout->addWidget(planes);
        connect(planes, &QPushButton::clicked, this, [this] {
            zone->setCurrentIndex(zones.indexOf("headNeck"));
            volumeInspector(Guide::Planes);
        });
        auto *jaw = new QPushButton("Definir mandíbula…");
        jaw->setObjectName("defineJaw");
        layout->addWidget(jaw);
        connect(jaw, &QPushButton::clicked, this, [this] {
            zone->setCurrentIndex(zones.indexOf("jaw"));
            volumeInspector();
        });
        auto *chin = new QPushButton("Refinar mentón…");
        chin->setObjectName("refineChin");
        layout->addWidget(chin);
        connect(chin, &QPushButton::clicked, this, [this] {
            zone->setCurrentIndex(zones.indexOf("chin"));
            volumeInspector();
        });
        auto *separate = new QPushButton("Separar mandíbula y cuello…");
        separate->setObjectName("separateJaw");
        layout->addWidget(separate);
        connect(separate, &QPushButton::clicked, this, [this] {
            zone->setCurrentIndex(zones.indexOf("jaw"));
            volumeInspector(Guide::Separate);
        });
    }
    auto *sculpt = new QPushButton("Esculpir en reposo   ·   B");
    layout->addWidget(sculpt);
    connect(sculpt, &QPushButton::clicked, this, [this] {
        view.setSculpt(true);
        view.requestActivate();
    });
    title("Pulido de la zona");
    auto *form = new QFormLayout;
    auto field = [&](QString name, int low, int high, int initial) {
        auto *box = new QSpinBox;
        box->setRange(low, high);
        box->setValue(initial);
        if (high == 100)
            box->setSuffix(" %");
        form->addRow(name, box);
        return box;
    };
    auto *strength = field("Suavizar", 0, 100, 35);
    definition = field("Definición", -100, 100, 0);
    definition->setEnabled(!headMode);
    auto *iterations = field("Pasadas", 1, 8, 2);
    layout->addLayout(form);
    auto *diagnose = new QPushButton("Diagnosticar superficie");
    layout->addWidget(diagnose);
    connect(diagnose, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "anatomy.diagnose"}, {"region", view.sculptRegion}}); });
    auto *buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    for (bool preview : {true, false}) {
        auto *button = new QPushButton(preview ? "Simular" : "Aplicar");
        buttons->addWidget(button);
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
    layout->addWidget(review);
    auto *help =
        new QLabel(headMode ? "B activa el pincel en la zona elegida. Shift suaviza. "
                              "Vuelve con B. Usa Rostro para los ojos y las expresiones."
                            : "El pincel y el pulido actúan en reposo sobre la zona elegida. Usa B para "
                              "volver y prueba los brazos en T.");
    help->setWordWrap(true);
    help->setObjectName("sub");
    layout->addWidget(help);
    layout->addStretch();

    reference = new QWidget;
    reference->setObjectName("handGuide");
    auto *guide = new QVBoxLayout(reference);
    auto *grid = new QGridLayout;
    guide->addLayout(grid);
    auto *tabs = new QHBoxLayout;
    grid->addLayout(tabs, 0, 0, 1, 2);
    original = new QPushButton("Referencia");
    compareButton = new QPushButton("Comparar");
    compareButton->setObjectName(headMode ? "compareHeadNeck" : "compareTorso");
    auto *modes = new QButtonGroup(this);
    for (auto *b : {original, compareButton}) {
        b->setCheckable(true);
        modes->addButton(b);
        tabs->addWidget(b);
    }
    original->setChecked(true);
    if (headMode) {
        jawButton = new QPushButton("Mandíbula");
        jawButton->setObjectName("jawReference");
        jawButton->setCheckable(true);
        jawButton->setToolTip("Lámina de mandíbula · frente, perfil y contrapicado");
        modes->addButton(jawButton);
        tabs->addWidget(jawButton);
        auto *row = new QHBoxLayout;
        grid->addLayout(row, 1, 0, 1, 2);
        auto *views = new QButtonGroup(this);
        const QStringList labels{"Frente", "Perfil", "Contrapicado"};
        for (int k = 0; k < labels.size(); ++k) {
            auto *b = new QPushButton(labels[k]);
            b->setCheckable(true);
            b->setObjectName("jawView" + QString::number(k));
            views->addButton(b);
            row->addWidget(b);
            jawViews << b;
            connect(b, &QPushButton::clicked, this, [this, k] {
                view.focusLimb(jawAngles[k]);
                displayPlate();
            });
        }
        auto *ears = new QCheckBox("Incluir orejas del rostro");
        ears->setObjectName("headNeckEars");
        ears->setChecked(view.includeHeadEars);
        ears->setToolTip("Muestra y compara las orejas visibles. Al esculpir se ocultan temporalmente.");
        guide->addWidget(ears);
        connect(ears, &QCheckBox::toggled, this, [this](bool on) {
            view.includeHeadEars = on;
            view.refresh();
            schedule();
        });
    }
    auto *group = new QButtonGroup(this);
    for (int i = 0; i < torsoLabels.size(); ++i) {
        auto *b = new QPushButton(torsoLabels[i]);
        b->setCheckable(true);
        angles << b;
        group->addButton(b);
        grid->addWidget(b, 2 + i / 2, i % 2, 1, i == 4 ? 2 : 1);
        connect(b, &QPushButton::clicked, this, [this, i] {
            view.focusLimb(i);
            displayPlate();
        });
    }
    connect(modes, &QButtonGroup::buttonToggled, this, [this](QAbstractButton *button, bool checked) {
        if (!checked)
            return;
        if (headMode && view.jawReference != (button == jawButton)) {
            view.jawReference = button == jawButton;
            if (study.active) {
                const int angle =
                    showingJaw() && (study.angle == 1 || study.angle == 3) ? 2 : study.angle;
                study.frames = headNeckFrames(view.body.anatomy, showingJaw());
                view.focusLimb(angle);
            }
        }
        schedule();
    });
    summary = new QLabel;
    summary->setAlignment(Qt::AlignCenter);
    summary->setWordWrap(true);
    guide->addWidget(summary);
    plate = new TorsoPlate;
    plate->setMinimumSize(200, 155);
    guide->addWidget(plate, 1);
    legend = new QLabel("<span style='color:#2cd5c1'>■ Solo modelo</span> &nbsp; "
                        "<span style='color:#ff7768'>■ Solo referencia</span>");
    legend->setAlignment(Qt::AlignCenter);
    guide->addWidget(legend);
    source = new QLabel("Sin lámina");
    source->setObjectName("sub");
    guide->addWidget(source);
    auto *options = new QHBoxLayout;
    guide->addLayout(options);
    overlay = new QCheckBox("Superponer");
    overlay->setObjectName("plateOverlay");
    options->addWidget(overlay);
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        (showingJaw() ? view.jawOverlay : study.overlay) = on;
        if (on && study.camera.side == "orbit")
            view.focusLimb(study.angle);
        view.refresh(false);
    });
    for (bool profile : {false, true}) {
        auto *open = new QPushButton(profile ? "Perfiles…" : "Frente y espalda…");
        openTorso << open;
        options->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this, profile] {
            auto path = QFileDialog::getOpenFileName(
                this, profile ? "Dos perfiles del torso" : "Frente y espalda", {},
                "Imagen (*.png *.jpg *.jpeg)");
            if (!path.isEmpty())
                loadSheet(path, profile);
        });
    }
    if (headMode) {
        openJaw = new QPushButton("Abrir lámina…");
        options->addWidget(openJaw);
        connect(openJaw, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getOpenFileName(this, "Mandíbula · frente, perfil y contrapicado",
                                                     jawPath, "Imagen (*.png *.jpg *.jpeg)");
            if (!path.isEmpty())
                loadJaw(path);
        });
    }
    auto *adjust = new QFormLayout;
    guide->addLayout(adjust);
    for (auto name : {"Opacidad", "Escala", "Pos. X", "Pos. Y"}) {
        int i = sliders.size();
        auto *s = new QSlider(Qt::Horizontal);
        sliders << s;
        s->setRange(i == 0 ? 0 : i == 1 ? 500 : -400, i == 0 ? 100 : i == 1 ? 1600 : 400);
        adjust->addRow(name, s);
        connect(s, &QSlider::valueChanged, this, [this, i](int value) {
            if (!showingJaw() && study.angle >= 4)
                return;
            auto &r = showingJaw() ? view.jawRefs[study.angle] : study.refs[study.angle];
            if (i == 0)
                r.opacity = value * .01f;
            else {
                (i == 1 ? r.scale : i == 2 ? r.x : r.y) = value * .001f;
                schedule();
            }
            view.refresh(false);
        });
    }
    reset = new QPushButton("Restablecer alineación");
    guide->addWidget(reset);
    connect(reset, &QPushButton::clicked, this, [this] {
        if (showingJaw())
            view.jawRefs[study.angle] = jawAlignment[study.angle];
        else if (study.angle < 4)
            study.refs[study.angle] = defaults[study.angle];
        schedule();
        view.refresh(false);
    });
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

void TorsoPanel::project(QString file) {
    delay.stop();
    study.refs = defaults = {};
    study.overlay = study.quad = false;
    study.angle = 0;
    comparison = {};
    review->clear();
    source->setText("Sin lámina");
    paths = {};
    if (headMode) {
        jawPath.clear();
        view.jawOverlay = false;
        view.jawRefs = jawAlignment = {};
        original->setChecked(true);
    }
    if (file.isEmpty())
        return;
    auto dir = QFileInfo(file).dir();
    for (bool profile : {false, true}) {
        auto path = dir.filePath(profile ? "referencia/Anatomia del torso de perfil.png"
                                         : "referencia/Anatomia del torso.png");
        if (QFileInfo::exists(path))
            loadSheet(path, profile);
    }
    if (paths[0].isEmpty() && !paths[1].isEmpty())
        study.angle = 2;
    auto jaw = dir.filePath("referencia/mandibula.png");
    if (headMode && QFileInfo::exists(jaw))
        loadJaw(jaw);
}

void TorsoPanel::loadJaw(QString path) {
    try {
        auto plates = jawPlates(readPlate(path));
        view.jawRefs = jawAlignment = plates;
        jawPath = path;
        study.angle = 2;
        jawButton->setChecked(true);
        if (study.active)
            view.focusLimb(study.angle);
        schedule();
    } catch (const std::exception &e) {
        view.info(e.what());
    }
}

void TorsoPanel::loadSheet(QString path, bool profiles) {
    try {
        auto img = readPlate(path);
        std::array<Reference, 2> pair;
        if (profiles)
            pair = torsoProfiles(img);
        else {
            auto frontBack = torsoPlates(img);
            pair = {frontBack[0], frontBack[1]};
        }
        if (headMode)
            for (auto &plate : pair)
                plate = headNeckPlate(plate);
        for (int k = 0; k < 2; ++k) {
            const int index = (profiles ? 2 : 0) + k;
            study.refs[index] = defaults[index] = pair[k];
        }
        paths[profiles] = path;
        if (study.active)
            view.focusLimb(profiles ? 2 : 0);
        schedule();
        view.refresh(false);
    } catch (const std::exception &e) {
        view.info(e.what());
    }
}

void TorsoPanel::sync() {
    QSignalBlocker b(zone);
    if (pose) {
        QSignalBlocker a(pose);
        pose->setCurrentIndex(view.armTest);
    }
    level->setCurrentIndex(view.scene.anatomy.detailLevel);
    zone->setCurrentIndex(zones.indexOf(view.sculptRegion));
    definition->setEnabled(supportsDefinition(view.sculptRegion));
    if (jawLayers) {
        QSignalBlocker block(jawLayers);
        jawLayers->setCurrentIndex(view.jawMap);
    }
    heat->setChecked(view.reliefMap);
    curvature->setChecked(view.curvatureMap);
    schedule();
}

void TorsoPanel::schedule() {
    comparison = {};
    displayPlate();
    if (study.active && compareButton->isChecked() && compareButton->isEnabled())
        delay.start();
}

void TorsoPanel::displayPlate() {
    const int i = study.angle;
    const bool jaw = showingJaw();
    const int plateId = i < 4 ? i : paths[0].isEmpty() ? 2 : 0;
    const auto &r = jaw ? view.jawRefs[i] : study.refs[plateId];
    for (auto *b : angles)
        b->setVisible(!jaw);
    for (auto *b : openTorso)
        b->setVisible(!jaw);
    if (headMode) {
        openJaw->setVisible(jaw);
        for (int k = 0; k < jawViews.size(); ++k) {
            jawViews[k]->setVisible(jaw);
            jawViews[k]->setChecked(jawAngles[k] == i);
        }
    }
    bool ready = !r.image.isNull();
    bool comparing = comparison.images.contains(torsoViews[plateId]) && compareButton->isChecked();
    compareButton->setEnabled(!paths[0].isEmpty() || !paths[1].isEmpty());
    angles[i]->setChecked(true);
    for (int k = 0; k < 4; ++k) {
        auto label = torsoLabels[k];
        if (compareButton->isChecked() && comparison.images.contains(torsoViews[k]))
            label += QString("   %1 %").arg(
                comparison.report["views"].toObject()[torsoViews[k]].toObject()["iou"].toDouble(), 0,
                'f', 1);
        angles[k]->setText(label);
    }
    auto path = jaw ? jawPath : paths[plateId / 2];
    source->setToolTip(path);
    source->setText(ready ? QFileInfo(path).fileName().left(35) : "Sin lámina");
    plate->image = comparing ? comparison.images.value(torsoViews[plateId]) : r.image;
    plate->notice = plateId >= 2 ? "Abre Perfiles… con las dos figuras de perfil mirando hacia fuera."
                                 : "Abre Frente y espalda… con las dos figuras en pose T.";
    if (jaw)
        plate->notice = jawPath.isEmpty() ? "Abre una lámina con frente, perfil y contrapicado."
                                          : "Elige Frente, Perfil o Contrapicado.";
    plate->update();
    legend->setVisible(comparing);
    summary->setText(jaw ? (i == 4 ? "Mandíbula · contrapicado aproximado" : "Mandíbula · guía visual")
                     : i == 4 ? "Tres cuartos · sin superposición"
                     : headMode
                         ? (comparing ? (comparison.report["ears"].toBool() ? "Base con orejas · IoU"
                                                                            : "Base sin orejas · IoU")
                                      : "Cabeza y cuello · recorte")
                     : i >= 2    ? "Perfil · corte temporal en los hombros"
                     : comparing ? "Silueta del cuello al abdomen superior · IoU"
                                 : "Frente y espalda · brazos en T");
    if (headMode && comparing && i != 4) {
        const auto scores = comparison.report["views"].toObject()[torsoViews[i]].toObject();
        QStringList local;
        for (QString key : {"jaw", "chin"}) {
            if (!scores.contains(key + "IoU"))
                continue;
            QString label = key == "jaw" ? "Mandíbula" : "Mentón";
            local << QString("%1 %2 %").arg(label).arg(scores[key + "IoU"].toDouble(), 0, 'f', 1);
            if (view.sculptRegion == key) {
                const auto box = scores[key + "Rect"].toArray();
                plate->image =
                    plate->image.copy(box[0].toInt(), box[1].toInt(), box[2].toInt(), box[3].toInt());
                local.last().prepend("Ampliación · ");
            }
        }
        if (!local.empty())
            summary->setText("IoU de silueta\n" + local.join("   ·   "));
    }
    const bool align = ready && (jaw || i < 4);
    overlay->setEnabled(align);
    overlay->setChecked(align && (jaw ? view.jawOverlay : study.overlay));
    reset->setEnabled(align);
    const float values[] = {r.opacity * 100, r.scale * 1000, r.x * 1000, r.y * 1000};
    for (int j = 0; j < 4; ++j) {
        QSignalBlocker block(sliders[j]);
        sliders[j]->setEnabled(align);
        sliders[j]->setValue(qRound(values[j]));
    }
}

Comparison TorsoPanel::compare(bool show) {
    require(study.active,
            headMode ? "Abre Cabeza y cuello antes de comparar" : "Abre Torso antes de comparar");
    auto result = headMode ? compareHeadNeck(view.body, study.refs, view.headEars())
                           : compareTorso(view.body, view.armTest, study.refs);
    if (show) {
        compareButton->setChecked(true);
        delay.stop();
        comparison = result;
        displayPlate();
    }
    return result;
}
void TorsoPanel::report(const J &result) {
    auto before = result["before"].toObject(), after = result["after"].toObject();
    QString text = QString("Irregularidad %1 mm").arg(before["rmsMm"].toDouble(), 0, 'f', 3);
    if (after.empty())
        text += QString("\n%1 salientes · %2 hundimientos")
                    .arg(before["bumps"].toInt())
                    .arg(before["dents"].toInt());
    else {
        text += QString(" → %1 mm\n").arg(after["rmsMm"].toDouble(), 0, 'f', 3);
        text += result["applied"].toBool()    ? "Aplicado"
                : result["accepted"].toBool() ? "Simulación aceptada"
                                              : result["reason"].toString();
    }
    review->setText(text);
}
} // namespace deylam
