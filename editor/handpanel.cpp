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
    HandSection baseline;
    QString baselineName;
    QImage difference;
    QString notice;
    HandPlate(View &v) : view(v) { setMinimumSize(200, 160); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c25"));
        if (view.hand.volume) {
            plot(p);
            return;
        }
        if (!notice.isEmpty()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        auto image = difference.isNull() ? view.hand.reference(view.hand.angle).image : difference;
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

  private:
    void plot(QPainter &p) {
        const auto &slice = view.hand.slice;
        if (slice.lines.empty()) {
            p.drawText(rect().adjusted(15, 0, -15, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       "El corte no toca la mano en esta pose. Acércalo a la muñeca.");
            return;
        }
        auto bounds = slice.bounds;
        if (!baseline.lines.empty())
            bounds = bounds.united(baseline.bounds);
        const QRectF chart = QRectF(rect()).adjusted(14, 31, -14, -82);
        const double scale = std::min(chart.width() / std::max(1., bounds.width()),
                                      chart.height() / std::max(1., bounds.height()));
        p.setPen(QColor("#c7c6d8"));
        p.drawText(rect().adjusted(0, 8, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
                   "Dorso   ·   cuadrícula de 10 mm");
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setClipRect(chart);
        p.translate(chart.center());
        p.scale(scale, scale);
        p.translate(-bounds.center());
        p.setPen(QPen(QColor("#353543"), 0));
        auto area = p.transform().inverted().mapRect(chart);
        for (int x = qCeil(area.left() / 10); x <= area.right() / 10; ++x)
            p.drawLine(QLineF(x * 10, area.top(), x * 10, area.bottom()));
        for (int y = qCeil(area.top() / 10); y <= area.bottom() / 10; ++y)
            p.drawLine(QLineF(area.left(), y * 10, area.right(), y * 10));
        const QColor active("#32e1cc"), other("#be9bff");
        auto trace = [&](const HandSection &section, QColor color, float width) {
            QPen pen(color, width, Qt::SolidLine, Qt::RoundCap);
            pen.setCosmetic(true);
            p.setPen(pen);
            p.drawLines(section.lines);
        };
        trace(baseline, other, 4);
        trace(slice, active, 1.9);
        p.restore();
        p.drawText(13, height() - 63, "Pulgar");
        p.drawText(0, height() - 81, width(), 24, Qt::AlignCenter, "Palma");
        p.drawText(0, height() - 81, width() - 13, 24, Qt::AlignRight | Qt::AlignVCenter, "Meñique");
        auto dimensions = [&](const HandSection &section, QString name, QColor color, int y) {
            p.setPen(color);
            p.drawText(13, y, name);
            auto b = section.bounds;
            QString size = section.lines.empty() ? "Sin intersección"
                                                 : QString("%1 × %2 mm")
                                                       .arg(b.width(), 0, 'f', 1)
                                                       .arg(b.height(), 0, 'f', 1)
                                                       .replace('.', ',');
            p.drawText(0, y - 17, width() - 13, 23, Qt::AlignVCenter | Qt::AlignRight, size);
        };
        dimensions(slice, view.hand.left ? "Izquierda" : "Derecha", active, height() - 35);
        if (!baselineName.isEmpty())
            dimensions(baseline, baselineName, other, height() - 12);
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
    pose->addItems({"Reposo", "Dedos abiertos", "Agarre", "Flexión de muñeca", "Extensión de muñeca",
                    "Oposición del pulgar", "Pinza pulgar–índice"});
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
    original = new QPushButton("Referencia");
    compareButton = new QPushButton("Comparar");
    compareButton->setObjectName("compareHand");
    volumeButton = new QPushButton("Volumen");
    volumeButton->setObjectName("volumeHand");
    for (auto *button : {original, compareButton, volumeButton}) {
        button->setCheckable(true);
        group->addButton(button);
        tabs->addWidget(button);
    }
    original->setChecked(true);
    connect(group, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
        bool volume = button == volumeButton;
        if (volume != view.hand.volume)
            view.setHandVolume(volume, volume ? 3 : 1);
        updatePlate();
    });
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
    volumeTools = new QWidget;
    auto *tools = new QVBoxLayout(volumeTools);
    tools->setContentsMargins(0, 4, 0, 4);
    position = new QLabel;
    position->setAlignment(Qt::AlignCenter);
    tools->addWidget(position);
    slicePosition = new QSlider(Qt::Horizontal);
    slicePosition->setObjectName("handSlice");
    slicePosition->setRange(5, 98);
    slicePosition->setToolTip("Distancia desde la muñeca en porcentaje de la longitud hasta la punta "
                              "del dedo medio en reposo.");
    tools->addWidget(slicePosition);
    connect(slicePosition, &QSlider::valueChanged, this, [this](int value) {
        auto &hand = view.hand;
        hand.percent = value;
        hand.slice = hand.geometry.active.section(hand.distance());
        updateSection();
        view.refresh(false);
    });
    auto *presets = new QHBoxLayout;
    tools->addLayout(presets);
    for (auto [label, value] : {std::pair{"Base", 14}, std::pair{"Palma", 33}, std::pair{"Nudillos", 52},
                                std::pair{"Dedos", 72}}) {
        auto *button = new QPushButton(label);
        presets->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, value] { slicePosition->setValue(value); });
    }
    baseline = new QComboBox;
    baseline->setObjectName("handBaseline");
    baseline->addItems({"Comparar con la otra mano reflejada", "Comparar con la misma mano en reposo",
                        "Solo mano activa"});
    tools->addWidget(baseline);
    connect(baseline, &QComboBox::currentIndexChanged, this, [this] { updateSection(); });
    auto *show = new QCheckBox("Marcar corte en el modelo");
    show->setChecked(true);
    tools->addWidget(show);
    connect(show, &QCheckBox::toggled, this, [this](bool on) {
        view.hand.showSlice = on;
        view.refresh(false);
    });
    auto *units = new QLabel("Ancho × profundidad del corte completo");
    units->setAlignment(Qt::AlignCenter);
    units->setObjectName("sub");
    tools->addWidget(units);
    guide->addWidget(volumeTools);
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
        view.hand.superimpose() = on;
        if (on && view.hand.camera.side == "orbit")
            view.focusHand(view.hand.angle);
        view.refresh(false);
    });
    open = new QPushButton("Abrir lámina…");
    options->addWidget(open);
    connect(open, &QPushButton::clicked, this, [this] {
        auto &hand = view.hand;
        auto path = QFileDialog::getOpenFileName(
            this, hand.volume ? "Imagen de este ángulo y esta mano" : "Dorso, palma y perfiles", {},
            "Imágenes (*.png *.jpg *.jpeg)");
        if (path.isEmpty())
            return;
        if (!hand.volume) {
            loadSheet(path);
            return;
        }
        QImage image(path);
        if (image.isNull()) {
            view.info("No se pudo abrir la imagen");
            return;
        }
        hand.reference(hand.angle) = Reference{image};
        hand.volumeOverlay = true;
        view.focusHand(hand.angle);
        updatePlate();
    });
    alignment = new QWidget;
    auto *grid = new QGridLayout(alignment);
    grid->setContentsMargins(0, 0, 0, 0);
    guide->addWidget(alignment);
    for (QString label : {"Opacidad", "Escala", "Pos. X", "Pos. Y"}) {
        int i = adjustments.size();
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(i == 0 ? 0 : i == 1 ? 50 : -35, i == 0 ? 100 : i == 1 ? 160 : 35);
        adjustments << slider;
        grid->addWidget(new QLabel(label), i, 0);
        grid->addWidget(slider, i, 1);
        connect(slider, &QSlider::valueChanged, this, [this, i](int n) {
            auto &ref = view.hand.reference(view.hand.angle);
            *std::array{&ref.opacity, &ref.scale, &ref.x, &ref.y}[i] = n * .01f;
            view.refresh(false);
            if (i != 0)
                schedule();
        });
    }
    auto *reset = new QPushButton("Restablecer alineación");
    grid->addWidget(reset, 4, 0, 1, 2);
    connect(reset, &QPushButton::clicked, this, [this] {
        auto &r = view.hand.reference(view.hand.angle);
        r = Reference{r.image};
        if (!view.hand.volume)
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
    view.hand.photos = {};
    view.hand.volume = view.hand.volumeOverlay = false;
    view.hand.percent = 33;
    original->setChecked(true);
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
    if (hand.volume)
        volumeButton->setChecked(true);
    else if (volumeButton->isChecked())
        original->setChecked(true);
    volumeTools->setVisible(hand.volume);
    source->setVisible(!hand.volume);
    open->setText(hand.volume ? "Abrir imagen del ángulo…" : "Abrir lámina…");
    auto &r = hand.reference(hand.angle);
    alignment->setVisible(!hand.volume || !r.image.isNull());
    if (hand.volume)
        updateSection();
    for (int i = 0; i < 4; ++i) {
        QSignalBlocker block(adjustments[i]);
        adjustments[i]->setValue(qRound(std::array{r.opacity, r.scale, r.x, r.y}[i] * 100));
        adjustments[i]->setEnabled(!r.image.isNull());
    }
    overlay->setChecked(hand.superimpose() && !r.image.isNull());
    overlay->setEnabled(!r.image.isNull());
    compareButton->setEnabled(!plates.empty());
    displayComparison();
}
void HandPanel::updateSection() {
    auto &hand = view.hand;
    QSignalBlocker block(slicePosition);
    slicePosition->setValue(hand.percent);
    position->setText(QString("Corte  %1 %   ·   %2 mm desde la muñeca")
                          .arg(hand.percent)
                          .arg(hand.distance(), 0, 'f', 1)
                          .replace('.', ','));
    int i = baseline->currentIndex();
    picture->baselineName = QStringList{"Otra mano", "Reposo", ""}[i];
    picture->baseline =
        i == 2 ? HandSection{}
               : (i == 0 ? hand.geometry.opposite : hand.geometry.rest).section(hand.distance());
    picture->update();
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
        QString text = view.hand.volume ? volumeLabels[i] : captions[i];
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
        if (view.hand.volume)
            view.setHandVolume(false, 1);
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
    if (data.contains("padGapMm"))
        text += QString(" Separación estimada entre yemas ≈ %1 mm.")
                    .arg(data["padGapMm"].toDouble(), 0, 'f', 1);
    if (data["applied"].toBool())
        text += " Corrección aplicada. Ctrl+Z para deshacer.";
    else if (attempted && n)
        text += " No hubo una mejora segura. Ajusta con el pincel.";
    result->setText(text);
    view.refresh(false);
}
} // namespace deylam
