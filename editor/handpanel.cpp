#include "handpanel.h"
#include <QtWidgets>

namespace deylam {
namespace {
const QStringList zones{"hands", "wrists", "fingers", "thumbs", "index", "middle", "ring", "little"};
const QStringList captions{"Dorso", "Palma", "Perfil del pulgar", "Perfil del meñique"};
} // namespace
class HandPlate : public QWidget {
    View &view;

  public:
    QImage difference;
    QString notice;
    HandPlate(View &v) : view(v) { setMinimumSize(200, 160); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c25"));
        if (!notice.isEmpty()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        auto image = difference.isNull() ? view.hand.refs[view.hand.angle].image : difference;
        if (image.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       "Abre una lámina horizontal con dorso, palma y los dos perfiles.");
            return;
        }
        auto size = image.size().scaled(width() - 12, height() - 12, Qt::KeepAspectRatio);
        QRect target({}, size);
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, image);
    }
};
HandPanel::HandPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("handTools");
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    auto title = [&](QString name) {
        auto *label = new QLabel(name);
        label->setObjectName("handTitle");
        layout->addWidget(label);
    };
    title("Mano activa");
    auto *row = new QHBoxLayout;
    layout->addLayout(row);
    for (auto text : {"Derecha", "Izquierda"}) {
        auto *b = new QPushButton(text);
        b->setCheckable(true);
        row->addWidget(b);
        bool left = !sides.empty();
        sides << b;
        connect(b, &QPushButton::clicked, this, [this, left] {
            view.hand.left = left;
            view.focusHand(view.hand.angle);
            view.changed();
        });
    }
    pose = new QComboBox;
    pose->setObjectName("handPose");
    pose->addItems({"Reposo", "Dedos abiertos", "Agarre", "Flexión de muñeca", "Extensión de muñeca"});
    layout->addWidget(pose);
    connect(pose, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.armTest = armTests.indexOf(handTests.at(i));
        view.changed();
    });
    auto *frame = new QPushButton("Centrar mano   ·   F");
    layout->addWidget(frame);
    connect(frame, &QPushButton::clicked, this, [this] {
        view.focusHand(view.hand.angle);
        sync();
    });
    title("Deformaciones");
    auto *check = new QPushButton("Revisar cruces");
    check->setObjectName("checkHand");
    repair = new QPushButton("Corregir cruces");
    repair->setObjectName("repairHand");
    for (auto *button : {check, repair}) {
        layout->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, button] {
            dispatch({{"command", button == repair ? "anatomy.handRepair" : "anatomy.handCheck"},
                      {"side", view.hand.left ? "left" : "right"},
                      {"pose", armTests.at(view.armTest)}});
        });
    }
    repair->setToolTip("Corrige solo la mano activa si disminuyen los cruces sin empeorar las demás "
                       "pruebas. Ctrl+Z para deshacer.");
    result = new QLabel;
    result->setWordWrap(true);
    result->setObjectName("sub");
    layout->addWidget(result);
    title("Escultura local");
    level = new QComboBox;
    level->addItems({"Base · animación", "Detalle 1 · ×4", "Detalle 2 · ×16"});
    layout->addWidget(level);
    connect(level, &QComboBox::activated, this, [this](int i) {
        if (!dispatch({{"command", "anatomy.detail"}, {"level", i}}))
            sync();
    });
    zone = new QComboBox;
    zone->setObjectName("handZone");
    zone->addItems(
        {"Mano completa", "Muñeca", "Cuatro dedos", "Pulgar", "Índice", "Medio", "Anular", "Meñique"});
    layout->addWidget(zone);
    connect(zone, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.sculptRegion = zones.at(i);
        view.refresh();
        sync();
    });
    heat = new QCheckBox("Mapa de relieve");
    layout->addWidget(heat);
    connect(heat, &QCheckBox::clicked, this, [this](bool on) {
        view.reliefMap = on;
        view.refresh();
        sync();
    });
    auto *brush = new QPushButton("Esculpir en reposo   ·   B");
    brush->setObjectName("follow");
    layout->addWidget(brush);
    connect(brush, &QPushButton::clicked, this, [this] {
        view.setSculpt(true);
        view.requestActivate();
    });
    auto *hint = new QLabel("Shift suaviza el trazo. Usa B para volver a las pruebas. La simetría X del "
                            "pincel aplica el trazo a ambas manos.");
    hint->setWordWrap(true);
    hint->setObjectName("sub");
    layout->addWidget(hint);
    layout->addStretch();

    reference = new QWidget;
    reference->setObjectName("handGuide");
    auto *guide = new QVBoxLayout(reference);
    auto *tabs = new QHBoxLayout;
    auto *group = new QButtonGroup(this);
    auto *original = new QPushButton("Referencia");
    compareButton = new QPushButton("Comparar");
    compareButton->setObjectName("compareHand");
    for (auto *button : {original, compareButton}) {
        button->setCheckable(true);
        group->addButton(button);
        tabs->addWidget(button);
    }
    original->setChecked(true);
    guide->addLayout(tabs);
    auto *buttons = new QGridLayout;
    guide->addLayout(buttons);
    for (const auto &name : captions) {
        int i = angles.size();
        auto *b = new QPushButton(name);
        b->setCheckable(true);
        angles << b;
        buttons->addWidget(b, i / 2, i % 2);
        connect(b, &QPushButton::clicked, this, [this, i] {
            view.focusHand(i);
            updatePlate();
            view.requestActivate();
        });
    }
    summary = new QLabel;
    summary->setObjectName("handScore");
    summary->setAlignment(Qt::AlignCenter);
    summary->setToolTip("Intersección sobre unión de las siluetas por encima de la muñeca. La pose "
                        "también afecta al resultado.");
    guide->addWidget(summary);
    picture = new HandPlate(view);
    guide->addWidget(picture, 1);
    legend = new QLabel("<span style='color:#2cd5c1'>■ Solo modelo</span> &nbsp; "
                        "<span style='color:#ff7768'>■ Solo referencia</span>");
    legend->setAlignment(Qt::AlignCenter);
    guide->addWidget(legend);
    source = new QLabel;
    source->setObjectName("sub");
    guide->addWidget(source);
    delay.setSingleShot(true);
    delay.setInterval(160);
    connect(&delay, &QTimer::timeout, this, [this] {
        if (!view.hand.active || !compareButton->isChecked())
            return;
        if (view.stroke) {
            delay.start();
            return;
        }
        try {
            compare(true);
        } catch (const std::exception &e) {
            picture->notice = QString::fromUtf8(e.what());
            summary->setText("Comparación no disponible");
            picture->update();
        }
    });
    connect(compareButton, &QPushButton::toggled, this, [this] { schedule(); });
    connect(compareButton, &QPushButton::clicked, this, [this] { schedule(); });
    auto *options = new QHBoxLayout;
    guide->addLayout(options);
    overlay = new QCheckBox("Superponer");
    options->addWidget(overlay);
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        view.hand.overlay = on;
        if (on && view.hand.camera.side == "orbit")
            view.focusHand(view.hand.angle);
        view.refresh(false);
    });
    auto *open = new QPushButton("Abrir lámina…");
    options->addWidget(open);
    connect(open, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(this, "Dorso, palma y perfiles", {},
                                                 "Imágenes (*.png *.jpg *.jpeg)");
        if (!path.isEmpty())
            loadSheet(path);
    });
    auto *grid = new QGridLayout;
    guide->addLayout(grid);
    for (QString label : {"Opacidad", "Escala", "Pos. X", "Pos. Y"}) {
        int i = adjustments.size();
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(i == 0 ? 0 : i == 1 ? 50 : -35, i == 0 ? 100 : i == 1 ? 160 : 35);
        adjustments << slider;
        grid->addWidget(new QLabel(label), i, 0);
        grid->addWidget(slider, i, 1);
        connect(slider, &QSlider::valueChanged, this, [this, i](int n) {
            auto &ref = view.hand.refs[view.hand.angle];
            *std::array{&ref.opacity, &ref.scale, &ref.x, &ref.y}[i] = n * .01f;
            view.refresh(false);
            if (i != 0)
                schedule();
        });
    }
    auto *reset = new QPushButton("Restablecer alineación");
    guide->addWidget(reset);
    connect(reset, &QPushButton::clicked, this, [this] {
        auto &r = view.hand.refs[view.hand.angle];
        r = Reference{r.image};
        align(view.hand.angle);
        updatePlate();
        schedule();
        view.refresh(false);
    });
}
void HandPanel::project(QString file) {
    delay.stop();
    comparison = {};
    plates.clear();
    aligned = false;
    source->setToolTip({});
    view.hand.refs = {};
    view.hand.overlay = false;
    source->setText("Sin lámina");
    auto path = QFileInfo(file).dir().filePath("referencia/Manos.png");
    if (!file.isEmpty() && QFileInfo::exists(path))
        loadSheet(path);
}
void HandPanel::loadSheet(QString path) {
    try {
        plates = handPlates(QImage(path));
        aligned = false;
        source->setText(QFileInfo(path).fileName().left(32) + "   ·   4 vistas");
        source->setToolTip(path);
        view.hand.refs = {};
        updatePlate();
        schedule();
        view.refresh(false);
    } catch (const std::exception &e) {
        view.info(e.what());
    }
}
void HandPanel::align(int i) {
    auto &hand = view.hand;
    auto &r = hand.refs[i];
    auto pos = alignHand(view.body.active(), hand.left, hand.frames[i], r.image);
    r.x = qBound(-.35, pos.x(), .35);
    r.y = qBound(-.35, pos.y(), .35);
}
void HandPanel::updatePlate() {
    auto &hand = view.hand;
    if (!plates.empty() && (hand.refs[0].image.isNull() || mirrored != hand.left)) {
        mirrored = hand.left;
        for (int i = 0; i < 4; ++i) {
            // The sheet shows the thumb on the left in both broad views.
            bool flip = (i == 1) != hand.left;
            hand.refs[i].x *= -1;
            hand.refs[i].image = flip ? plates[i].flipped(Qt::Horizontal) : plates[i];
        }
    }
    if (!aligned && !plates.empty() && hand.active && !view.armTest) {
        for (int i = 0; i < 4; ++i)
            align(i);
        aligned = true;
    }
    for (int i = 0; i < 4; ++i)
        angles[i]->setChecked(i == hand.angle);
    auto &r = hand.refs[hand.angle];
    for (int i = 0; i < 4; ++i) {
        QSignalBlocker block(adjustments[i]);
        adjustments[i]->setValue(qRound(std::array{r.opacity, r.scale, r.x, r.y}[i] * 100));
        adjustments[i]->setEnabled(!plates.empty());
    }
    overlay->setChecked(hand.overlay);
    overlay->setEnabled(!plates.empty());
    compareButton->setEnabled(!plates.empty());
    displayComparison();
}
void HandPanel::schedule() {
    delay.stop();
    comparison = {};
    if (view.hand.active && compareButton->isChecked() && !plates.empty())
        delay.start();
    displayComparison();
}
void HandPanel::displayComparison() {
    bool comparing = compareButton->isChecked() && !plates.empty();
    summary->setVisible(comparing);
    legend->setVisible(comparing);
    picture->difference = {};
    picture->notice.clear();
    auto views = comparison.report["views"].toObject();
    for (int i = 0; i < 4; ++i) {
        auto key = handViews[i];
        auto score = views[key].toObject()["iou"];
        QString text = captions[i];
        if (comparing && score.isDouble())
            text += "  " + QString::number(score.toDouble(), 'f', 1).replace('.', ',') + " %";
        angles[i]->setText(text);
        if (comparing && view.hand.angle == i) {
            picture->difference = comparison.images.value(key);
            picture->notice = views[key].toObject()["warning"].toString();
        }
    }
    QString side = view.hand.left ? "Izquierda" : "Derecha";
    summary->setText(views.empty() ? "Calculando siluetas…"
                                   : QString("%1  ·  %2  ·  Nivel %3")
                                         .arg(side, pose->currentText())
                                         .arg(view.scene.anatomy.detailLevel));
    picture->update();
}
Comparison HandPanel::compare(bool show) {
    require(view.hand.active && !view.stroke, "Abre Manos y termina el trazo antes de comparar");
    auto data = compareHand(view.body, view.hand.left, view.armTest, view.hand.refs);
    if (show) {
        compareButton->setChecked(true);
        delay.stop();
        comparison = data;
        displayComparison();
    }
    return data;
}
void HandPanel::sync() {
    QSignalBlocker test(pose), mask(zone);
    pose->setCurrentIndex(handTests.indexOf(armTests.at(view.armTest)));
    level->setCurrentIndex(view.scene.anatomy.detailLevel);
    zone->setCurrentIndex(zones.indexOf(view.sculptRegion));
    heat->setChecked(view.reliefMap);
    sides[0]->setChecked(!view.hand.left);
    sides[1]->setChecked(view.hand.left);
    repair->setEnabled(false);
    result->setText("Revisa la pose actual. Los círculos rojos señalan posibles cruces.");
    updatePlate();
    schedule();
}
void HandPanel::report(const J &data, bool attempted) {
    view.hand.markers.clear();
    for (auto point : data["markers"].toArray())
        view.hand.markers << vec(point);
    int n = data["crossings"].toInt();
    repair->setEnabled(n > 0);
    QString text = n ? QString("%1 pares de triángulos cruzados.").arg(n) : "Sin cruces en esta pose.";
    if (data["applied"].toBool())
        text += " Corrección aplicada. Ctrl+Z para deshacer.";
    else if (attempted && n)
        text += " No hubo una mejora segura. Ajusta con el pincel.";
    result->setText(text);
    view.refresh(false);
}
} // namespace deylam
