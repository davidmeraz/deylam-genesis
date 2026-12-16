#include "torsopanel.h"
#include <QtWidgets>

namespace deylam {
class TorsoPlate : public QWidget {
  public:
    QImage image;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c25"));
        if (image.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       "Abre una lámina con el frente a la izquierda y la espalda a la derecha.");
            return;
        }
        QRect target({}, image.size().scaled(size() - QSize(12, 12), Qt::KeepAspectRatio));
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, image);
    }
};

TorsoPanel::TorsoPanel(View &v, std::function<bool(J)> fn)
    : view(v), study(v.torso), dispatch(std::move(fn)) {
    setObjectName("handTools");
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    auto title = [&](QString name) {
        auto *label = new QLabel(name);
        label->setObjectName("handTitle");
        layout->addWidget(label);
    };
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
    auto *frame = new QHBoxLayout;
    for (bool neck : {false, true}) {
        auto *button = new QPushButton(neck ? "Acercar cuello" : "Ver torso");
        frame->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, neck] {
            view.focusLimb(study.angle);
            if (neck) {
                study.camera.target = V(0, .095f * study.frames[0].span, 0);
                study.camera.span = .38f;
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
    zone->setObjectName("torsoZone");
    zone->addItems({"Torso superior", "Cuello", "Base del cuello", "Clavículas", "Hombros", "Deltoides",
                    "Axilas", "Pectorales", "Trapecios", "Espalda"});
    layout->addWidget(zone);
    connect(zone, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.sculptRegion = torsoZones.at(i);
        review->clear();
        if (view.reliefMap)
            view.refresh();
    });
    heat = new QCheckBox("Mapa de relieve");
    layout->addWidget(heat);
    connect(heat, &QCheckBox::clicked, this, [this](bool on) {
        view.reliefMap = on;
        view.refresh();
    });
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
    auto *definition = field("Definición", -100, 100, 0);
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
                      {"definition", definition->value()},
                      {"iterations", iterations->value()}});
        });
    }
    review = new QLabel;
    review->setWordWrap(true);
    layout->addWidget(review);
    auto *help = new QLabel("El pincel y el pulido actúan en reposo sobre la zona elegida. Usa B para "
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
    auto *original = new QPushButton("Referencia");
    compareButton = new QPushButton("Comparar");
    compareButton->setObjectName("compareTorso");
    auto *modes = new QButtonGroup(this);
    for (auto *b : {original, compareButton}) {
        b->setCheckable(true);
        modes->addButton(b);
        grid->addWidget(b, 0, b == compareButton);
    }
    original->setChecked(true);
    connect(compareButton, &QPushButton::toggled, this, [this] { schedule(); });
    auto *group = new QButtonGroup(this);
    for (int i = 0; i < 4; ++i) {
        auto *b = new QPushButton(torsoLabels[i]);
        b->setCheckable(true);
        angles << b;
        group->addButton(b);
        grid->addWidget(b, 1 + i / 2, i % 2);
        connect(b, &QPushButton::clicked, this, [this, i] {
            view.focusLimb(i);
            displayPlate();
        });
    }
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
    options->addWidget(overlay);
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        study.overlay = on;
        if (on && study.camera.side == "orbit")
            view.focusLimb(study.angle);
        view.refresh(false);
    });
    auto *open = new QPushButton("Abrir lámina…");
    options->addWidget(open);
    connect(open, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(this, "Referencia del torso", {},
                                                 "Imagen (*.png *.jpg *.jpeg)");
        if (!path.isEmpty())
            loadSheet(path);
    });
    auto *adjust = new QFormLayout;
    guide->addLayout(adjust);
    for (auto name : {"Opacidad", "Escala", "Pos. X", "Pos. Y"}) {
        int i = sliders.size();
        auto *s = new QSlider(Qt::Horizontal);
        sliders << s;
        s->setRange(i == 0 ? 0 : i == 1 ? 500 : -400, i == 0 ? 100 : i == 1 ? 1600 : 400);
        adjust->addRow(name, s);
        connect(s, &QSlider::valueChanged, this, [this, i](int value) {
            auto &r = study.refs[study.angle];
            if (i == 0)
                r.opacity = value * .01f;
            else {
                (i == 1 ? r.scale : i == 2 ? r.x : r.y) = value * .001f;
                schedule();
            }
            view.refresh(false);
        });
    }
    auto *reset = new QPushButton("Restablecer alineación");
    guide->addWidget(reset);
    connect(reset, &QPushButton::clicked, this, [this] {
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
    auto path = QFileInfo(file).dir().filePath("referencia/Anatomia del torso.png");
    if (!file.isEmpty() && QFileInfo::exists(path))
        loadSheet(path);
}

void TorsoPanel::loadSheet(QString path) {
    try {
        study.refs = defaults = torsoPlates(readPlate(path));
        source->setText(QFileInfo(path).fileName().left(35));
        source->setToolTip(path);
        schedule();
        view.refresh(false);
    } catch (const std::exception &e) {
        view.info(e.what());
    }
}

void TorsoPanel::sync() {
    QSignalBlocker a(pose), b(zone);
    pose->setCurrentIndex(view.armTest);
    level->setCurrentIndex(view.scene.anatomy.detailLevel);
    zone->setCurrentIndex(torsoZones.indexOf(view.sculptRegion));
    heat->setChecked(view.reliefMap);
    schedule();
}

void TorsoPanel::schedule() {
    comparison = {};
    displayPlate();
    if (study.active && compareButton->isChecked() && !study.refs[0].image.isNull())
        delay.start();
}

void TorsoPanel::displayPlate() {
    const int i = study.angle;
    const int plateId = i < 2 ? i : 0;
    const auto &r = study.refs[plateId];
    bool ready = !r.image.isNull();
    bool comparing = !comparison.images.empty() && compareButton->isChecked();
    compareButton->setEnabled(ready);
    angles[i]->setChecked(true);
    for (int k = 0; k < 2; ++k) {
        auto label = torsoLabels[k];
        if (comparing)
            label += QString("   %1 %").arg(
                comparison.report["views"].toObject()[torsoViews[k]].toObject()["iou"].toDouble(), 0,
                'f', 1);
        angles[k]->setText(label);
    }
    plate->image = comparing ? comparison.images.value(torsoViews[plateId]) : r.image;
    plate->update();
    legend->setVisible(comparing);
    summary->setText(i >= 2      ? "Guía frontal · sin superposición en este ángulo"
                     : comparing ? "Silueta del cuello al abdomen superior · IoU"
                                 : "Frente y espalda · brazos en T");
    overlay->setEnabled(ready && i < 2);
    overlay->setChecked(ready && i < 2 && study.overlay);
    const float values[] = {r.opacity * 100, r.scale * 1000, r.x * 1000, r.y * 1000};
    for (int j = 0; j < 4; ++j) {
        QSignalBlocker block(sliders[j]);
        sliders[j]->setEnabled(ready && i < 2);
        sliders[j]->setValue(qRound(values[j]));
    }
}

Comparison TorsoPanel::compare(bool show) {
    require(study.active, "Abre Torso antes de comparar");
    auto result = compareTorso(view.body, view.armTest, study.refs);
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
