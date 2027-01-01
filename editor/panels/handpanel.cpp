#include "panels/handpanel.h"
#include "references/cutout.h"
#include "ui/theme.h"
#include <QtWidgets>

namespace deylam {
namespace {
const QStringList zones{"hands", "wrists", "fingers", "thumbs", "index", "middle", "ring", "little"};
} // namespace
class HandPlate : public QWidget {
    View::LimbStudy &study;

  public:
    HandSection baseline;
    QString baselineName;
    QImage difference;
    QString notice;
    HandPlate(View::LimbStudy &v) : study(v) { setMinimumSize(200, 160); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(tone("#0b0c0e", "#f1f2f3")));
        if (study.volume) {
            plot(p);
            return;
        }
        if (!notice.isEmpty()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        auto image = difference.isNull() ? study.reference(study.angle).image : difference;
        if (image.isNull()) {
            p.drawText(
                rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap,
                study.feet
                    ? "Abre una lámina con cuatro vistas en fila o cinco en dos filas. En dos filas, "
                      "coloca el frente y los perfiles arriba, el empeine y la planta abajo."
                    : "Abre una lámina horizontal con dorso, palma y los dos perfiles.");
            return;
        }
        auto size = image.size().scaled(width() - 12, height() - 12, Qt::KeepAspectRatio);
        QRect target({}, size);
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, withoutPaper(image));
    }

  private:
    void plot(QPainter &p) {
        const auto &slice = study.slice;
        if (slice.lines.empty()) {
            p.drawText(rect().adjusted(15, 0, -15, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       "El corte no toca la malla en esta pose. Ajusta su posición.");
            return;
        }
        auto bounds = slice.bounds;
        if (!baseline.lines.empty())
            bounds = bounds.united(baseline.bounds);
        const QRectF chart = QRectF(rect()).adjusted(14, 31, -14, -82);
        const double scale = std::min(chart.width() / std::max(1., bounds.width()),
                                      chart.height() / std::max(1., bounds.height()));
        p.setPen(QColor(tone("#c5cce0", "#4c4e63")));
        p.drawText(rect().adjusted(0, 8, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
                   study.feet ? "Empeine   ·   cuadrícula de 10 mm" : "Dorso   ·   cuadrícula de 10 mm");
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setClipRect(chart);
        p.translate(chart.center());
        p.scale(scale, scale);
        p.translate(-bounds.center());
        p.setPen(QPen(QColor(tone("#33353b", "#bcc1c7")), 0));
        auto area = p.transform().inverted().mapRect(chart);
        for (int x = qCeil(area.left() / 10); x <= area.right() / 10; ++x)
            p.drawLine(QLineF(x * 10, area.top(), x * 10, area.bottom()));
        for (int y = qCeil(area.top() / 10); y <= area.bottom() / 10; ++y)
            p.drawLine(QLineF(area.left(), y * 10, area.right(), y * 10));
        const QColor active(tone("#32e1cc", "#007269")), other(tone("#edc978", "#85571e"));
        auto trace = [&](const HandSection &section, QColor color, float width) {
            QPen pen(color, width, Qt::SolidLine, Qt::RoundCap);
            pen.setCosmetic(true);
            p.setPen(pen);
            p.drawLines(section.lines);
        };
        trace(baseline, other, 4);
        trace(slice, active, 1.9);
        p.restore();
        p.drawText(13, height() - 63, study.feet ? "Interior" : "Pulgar");
        p.drawText(0, height() - 81, width(), 24, Qt::AlignCenter, study.feet ? "Planta" : "Palma");
        p.drawText(0, height() - 81, width() - 13, 24, Qt::AlignRight | Qt::AlignVCenter,
                   study.feet ? "Exterior" : "Meñique");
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
        dimensions(slice,
                   study.feet ? (study.left ? "Izquierdo" : "Derecho")
                              : (study.left ? "Izquierda" : "Derecha"),
                   active, height() - 35);
        if (!baselineName.isEmpty())
            dimensions(baseline, baselineName, other, height() - 12);
    }
};
LimbPanel::LimbPanel(View &v, std::function<bool(J)> fn, bool feet)
    : view(v), study(feet ? v.foot : v.hand), dispatch(std::move(fn)) {
    setObjectName("handTools");
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(8);
    auto title = [&](QString name) {
        auto *label = new QLabel(name);
        label->setObjectName("handTitle");
        layout->addWidget(label);
    };
    title(feet ? "Pie activo" : "Mano activa");
    auto *row = new QHBoxLayout;
    layout->addLayout(row);
    for (auto text : feet ? QStringList{"Derecho", "Izquierdo"} : QStringList{"Derecha", "Izquierda"}) {
        auto *b = new QPushButton(text);
        b->setCheckable(true);
        row->addWidget(b);
        bool left = !sides.empty();
        sides << b;
        connect(b, &QPushButton::clicked, this, [this, left] {
            study.left = left;
            view.focusLimb(study.angle);
            view.changed();
        });
    }
    pose = new QComboBox;
    pose->setObjectName(feet ? "footPose" : "handPose");
    if (feet) {
        pose->addItems({"Reposo", "Paso izquierdo", "Paso derecho", "Elevar izquierda", "Elevar derecha",
                        "Sentadilla", "Flexión del tobillo", "Extensión del tobillo"});
        pose->addItems(footGestureLabels.mid(1));
        pose->addItem("Rodillas flexionadas");
    } else
        pose->addItems({"Reposo", "Dedos abiertos", "Agarre", "Flexión de muñeca", "Extensión de muñeca",
                        "Oposición del pulgar", "Pinza pulgar–índice"});
    layout->addWidget(pose);
    connect(pose, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (study.feet)
            view.legTest = i;
        else
            view.armTest = armTests.indexOf(handTests.at(i));
        view.changed();
    });
    auto *frame = new QPushButton(feet ? "Centrar pie   ·   F" : "Centrar mano   ·   F");
    layout->addWidget(frame);
    connect(frame, &QPushButton::clicked, this, [this] {
        view.focusLimb(study.angle);
        sync();
    });
    title("Deformaciones");
    auto *check = new QPushButton("Revisar cruces");
    check->setObjectName(feet ? "checkFoot" : "checkHand");
    repair = new QPushButton("Corregir cruces");
    repair->setObjectName(feet ? "repairFoot" : "repairHand");
    for (auto *button : {check, repair}) {
        layout->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, button] {
            dispatch({{"command", study.feet
                                      ? (button == repair ? "anatomy.footRepair" : "anatomy.footCheck")
                                      : (button == repair ? "anatomy.handRepair" : "anatomy.handCheck")},
                      {"side", study.left ? "left" : "right"},
                      {"pose", study.feet ? legTests.at(view.legTest) : armTests.at(view.armTest)}});
        });
    }
    repair->setToolTip(
        "Corrige solo la extremidad activa si disminuyen los cruces sin empeorar las demás "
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
    zone->setObjectName(feet ? "footZone" : "handZone");
    if (feet)
        zone->addItems({"Pie completo", "Tobillo", "Talón", "Arco plantar", "Empeine", "Antepié",
                        "Dedos", "Dedo gordo", "Meñique"});
    else
        zone->addItems({"Mano completa", "Muñeca", "Cuatro dedos", "Pulgar", "Índice", "Medio", "Anular",
                        "Meñique"});
    layout->addWidget(zone);
    connect(zone, &QComboBox::currentIndexChanged, this, [this](int i) {
        view.sculptRegion = (study.feet ? footZones : zones).at(i);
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
                            "pincel aplica el trazo a ambos lados.");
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
    compareButton->setObjectName(feet ? "compareFoot" : "compareHand");
    volumeButton = new QPushButton("Volumen");
    volumeButton->setObjectName(feet ? "volumeFoot" : "volumeHand");
    for (auto *button : {original, compareButton, volumeButton}) {
        button->setCheckable(true);
        group->addButton(button);
        tabs->addWidget(button);
    }
    original->setChecked(true);
    connect(group, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
        bool volume = button == volumeButton;
        if (volume != study.volume)
            view.setLimbVolume(volume, study.feet ? (volume ? 1 : 0) : (volume ? 3 : 1));
        updatePlate();
    });
    guide->addLayout(tabs);
    auto *buttons = new QGridLayout;
    guide->addLayout(buttons);
    for (const auto &name : feet ? footLabels : handLabels) {
        int i = angles.size();
        auto *b = new QPushButton(name);
        b->setCheckable(true);
        angles << b;
        buttons->addWidget(b, i / 2, i % 2);
        connect(b, &QPushButton::clicked, this, [this, i] {
            view.focusLimb(i);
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
    slicePosition->setObjectName(feet ? "footSlice" : "handSlice");
    slicePosition->setRange(5, 98);
    slicePosition->setToolTip(
        feet ? "Distancia desde el talón en porcentaje de la longitud del pie en reposo."
             : "Distancia desde la muñeca en porcentaje de la longitud hasta la punta "
               "del dedo medio en reposo.");
    tools->addWidget(slicePosition);
    connect(slicePosition, &QSlider::valueChanged, this, [this](int value) {
        auto &hand = study;
        hand.percent = value;
        hand.slice = hand.geometry.active.section(hand.distance());
        updateSection();
        view.refresh(false);
    });
    auto *presets = new QHBoxLayout;
    tools->addLayout(presets);
    using Presets = QList<QPair<QString, int>>;
    auto cuts = feet ? Presets{{"Talón", 15}, {"Arco", 42}, {"Antepié", 67}, {"Dedos", 88}}
                     : Presets{{"Base", 14}, {"Palma", 33}, {"Nudillos", 52}, {"Dedos", 72}};
    for (auto [label, value] : cuts) {
        auto *button = new QPushButton(label);
        presets->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, value] { slicePosition->setValue(value); });
    }
    baseline = new QComboBox;
    baseline->setObjectName(feet ? "footBaseline" : "handBaseline");
    if (feet)
        baseline->addItems({"Comparar con el otro pie reflejado", "Comparar con el mismo pie en reposo",
                            "Solo pie activo"});
    else
        baseline->addItems({"Comparar con la otra mano reflejada",
                            "Comparar con la misma mano en reposo", "Solo mano activa"});
    tools->addWidget(baseline);
    connect(baseline, &QComboBox::currentIndexChanged, this, [this] { updateSection(); });
    auto *show = new QCheckBox("Marcar corte en el modelo");
    show->setChecked(true);
    tools->addWidget(show);
    connect(show, &QCheckBox::toggled, this, [this](bool on) {
        study.showSlice = on;
        view.refresh(false);
    });
    auto *units = new QLabel("Ancho × grosor del corte completo");
    units->setAlignment(Qt::AlignCenter);
    units->setObjectName("sub");
    tools->addWidget(units);
    guide->addWidget(volumeTools);
    summary = new QLabel;
    summary->setObjectName("handScore");
    summary->setAlignment(Qt::AlignCenter);
    summary->setToolTip(
        feet ? "Intersección sobre unión de las siluetas del pie hasta el tobillo. La pose y la "
               "alineación influyen en el resultado."
             : "Intersección sobre unión de las siluetas por encima de la muñeca. La pose "
               "también afecta al resultado.");
    guide->addWidget(summary);
    picture = new HandPlate(study);
    guide->addWidget(picture, 1);
    legend = new QLabel("<span style='color:#2cd5c1'>■ Solo modelo</span> &nbsp; "
                        "<span style='color:#ff7768'>■ Solo referencia</span>");
    legend->setObjectName("comparisonLegend");
    legend->setAlignment(Qt::AlignCenter);
    guide->addWidget(legend);
    source = new QLabel;
    source->setObjectName("sub");
    guide->addWidget(source);
    delay.setSingleShot(true);
    delay.setInterval(160);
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
        study.superimpose() = on;
        if (on && study.camera.side == "orbit")
            view.focusLimb(study.angle);
        view.refresh(false);
    });
    open = new QPushButton("Abrir lámina…");
    options->addWidget(open);
    connect(open, &QPushButton::clicked, this, [this] {
        auto &hand = study;
        auto path =
            QFileDialog::getOpenFileName(this,
                                         hand.volume  ? "Imagen del ángulo activo"
                                         : study.feet ? "Pie izquierdo · Empeine, planta y perfiles"
                                                      : "Dorso, palma y perfiles",
                                         {}, "Imágenes (*.png *.jpg *.jpeg)");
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
        view.focusLimb(hand.angle);
        updatePlate();
    });
    alignment = new QWidget;
    auto *grid = new QGridLayout(alignment);
    grid->setContentsMargins(0, 0, 0, 0);
    guide->addWidget(alignment);
    for (QString label : {"Opacidad", "Escala", "Pos. X", "Pos. Y"}) {
        int i = adjustments.size();
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(i == 0 ? 0 : i == 1 ? (feet ? 20 : 50) : -35, i == 0 ? 100 : i == 1 ? 160 : 35);
        adjustments << slider;
        grid->addWidget(new QLabel(label), i, 0);
        grid->addWidget(slider, i, 1);
        connect(slider, &QSlider::valueChanged, this, [this, i](int n) {
            auto &ref = study.reference(study.angle);
            *std::array{&ref.opacity, &ref.scale, &ref.x, &ref.y}[i] = n * .01f;
            view.refresh(false);
            if (i != 0)
                schedule();
        });
    }
    auto *reset = new QPushButton("Restablecer alineación");
    grid->addWidget(reset, 4, 0, 1, 2);
    connect(reset, &QPushButton::clicked, this, [this] {
        auto &r = study.reference(study.angle);
        r = Reference{r.image};
        if (!study.volume)
            align(study.angle);
        else if (study.feet && study.angle == 2 && !r.image.isNull())
            alignFront(study.left);
        updatePlate();
        schedule();
        view.refresh(false);
    });
}
void LimbPanel::project(QString file) {
    delay.stop();
    comparison = {};
    plates.clear();
    aligned = false;
    source->setToolTip({});
    study.refs = {};
    study.photos = {};
    study.volume = study.volumeOverlay = false;
    study.percent = study.feet ? 67 : 33;
    original->setChecked(true);
    study.overlay = false;
    if (study.feet) {
        study.angle = 0;
        study.left = true;
    }
    source->setText("Sin lámina");
    auto path =
        QFileInfo(file).dir().filePath(study.feet ? "referencia/Pies.png" : "referencia/Manos.png");
    if (study.feet && !QFileInfo::exists(path))
        path = QFileInfo(file).dir().filePath("referencia/Pies referencia.png");
    if (!file.isEmpty() && QFileInfo::exists(path))
        loadSheet(path);
}
void LimbPanel::loadSheet(QString path) {
    try {
        const QImage sheet(path);
        if (study.feet) {
            auto foot = footPlates(sheet);
            plates = foot.views;
            study.photos[true][2] = Reference{foot.front};
            study.photos[false][2] = Reference{foot.front.flipped(Qt::Horizontal)};
        } else
            plates = handPlates(sheet);
        aligned = false;
        source->setText(QFileInfo(path).fileName().left(32) +
                        (study.feet && !study.photos[true][2].image.isNull()
                             ? "   ·   4 vistas + frente en Volumen"
                             : "   ·   4 vistas"));
        source->setToolTip(path);
        study.refs = {};
        updatePlate();
        schedule();
        view.refresh(false);
    } catch (const std::exception &e) {
        view.info(e.what());
    }
}
void LimbPanel::align(int i) {
    auto &hand = study;
    auto &r = hand.refs[i];
    if (study.feet) {
        r = alignFoot(view.body.active(), view.scene.anatomy.detailLevel, hand.left, hand.frames[i],
                      r.image, i);
        return;
    }
    auto pos = alignHand(view.body.active(), hand.left, hand.frames[i], r.image);
    r.x = qBound(-.35, pos.x(), .35);
    r.y = qBound(-.35, pos.y(), .35);
}
void LimbPanel::alignFront(bool left) {
    auto &r = study.photos[left][2];
    const auto &body = view.body;
    auto frame = footFrame(skeleton(body), left, 0);
    frame.orientation = QQuaternion();
    frame.span *= footEndScale;
    r = alignFoot(body.meshes.first(), view.scene.anatomy.detailLevel, left, frame, r.image, 2);
}
void LimbPanel::updatePlate() {
    auto &hand = study;
    if (!plates.empty() && (hand.refs[0].image.isNull() || mirrored != hand.left)) {
        mirrored = hand.left;
        for (int i = 0; i < 4; ++i) {
            // The sheet shows the thumb on the left in both broad views.
            bool flip = study.feet ? !hand.left : ((i == 1) != hand.left);
            hand.refs[i].x *= -1;
            hand.refs[i].image = flip ? plates[i].flipped(Qt::Horizontal) : plates[i];
        }
    }
    if (!aligned && !plates.empty() && hand.active && !view.armTest && !view.legTest) {
        for (int i = 0; i < 4; ++i)
            align(i);
        if (study.feet && !study.photos[true][2].image.isNull()) {
            alignFront(true);
            alignFront(false);
        }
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
void LimbPanel::updateSection() {
    auto &hand = study;
    QSignalBlocker block(slicePosition);
    slicePosition->setValue(hand.percent);
    position->setText(QString(study.feet ? "Corte  %1 %   ·   %2 mm desde el talón"
                                         : "Corte  %1 %   ·   %2 mm desde la muñeca")
                          .arg(hand.percent)
                          .arg(hand.distance(), 0, 'f', 1)
                          .replace('.', ','));
    int i = baseline->currentIndex();
    picture->baselineName = QStringList{study.feet ? "Otro pie" : "Otra mano", "Reposo", ""}[i];
    picture->baseline =
        i == 2 ? HandSection{}
               : (i == 0 ? hand.geometry.opposite : hand.geometry.rest).section(hand.distance());
    picture->update();
}
void LimbPanel::schedule() {
    delay.stop();
    comparison = {};
    if (study.active && compareButton->isChecked() && !plates.empty())
        delay.start();
    displayComparison();
}
void LimbPanel::displayComparison() {
    bool comparing = compareButton->isChecked() && !plates.empty();
    summary->setVisible(comparing);
    legend->setVisible(comparing);
    picture->difference = {};
    picture->notice.clear();
    auto views = comparison.report["views"].toObject();
    for (int i = 0; i < 4; ++i) {
        auto key = (study.feet ? footViews : handViews)[i];
        const auto metrics = views.value(key).toObject();
        auto score = metrics.value("iou");
        QString text = study.feet ? (study.volume ? footVolumeLabels : footLabels)[i]
                                  : (study.volume ? volumeLabels[i] : handLabels[i]);
        if (comparing && score.isDouble())
            text += "  " + QString::number(score.toDouble(), 'f', 1).replace('.', ',') + " %";
        angles[i]->setText(text);
        auto raw = metrics.value("fullIou");
        angles[i]->setToolTip(
            comparing && raw.isDouble()
                ? QString("Perfil hasta el corte del tobillo. Con toda la pierna dibujada, %1 %.")
                      .arg(QString::number(raw.toDouble(), 'f', 1).replace('.', ','))
                : QString{});
        if (comparing && study.angle == i) {
            picture->difference = comparison.images.value(key);
            picture->notice = metrics.value("warning").toString();
        }
    }
    QString side =
        study.feet ? (study.left ? "Izquierdo" : "Derecho") : (study.left ? "Izquierda" : "Derecha");
    summary->setText(views.empty() ? "Calculando siluetas…"
                                   : QString("%1  ·  %2  ·  Nivel %3")
                                         .arg(side, pose->currentText())
                                         .arg(view.scene.anatomy.detailLevel));
    picture->update();
}
Comparison LimbPanel::compare(bool show) {
    require(study.active && !view.stroke,
            "Abre el espacio correspondiente y termina el trazo antes de comparar");
    auto data = study.feet ? compareFoot(view.body, study.left, view.legTest, study.refs)
                           : compareHand(view.body, study.left, view.armTest, study.refs);
    if (show) {
        if (study.volume)
            view.setLimbVolume(false, 1);
        compareButton->setChecked(true);
        delay.stop();
        comparison = data;
        displayComparison();
    }
    return data;
}
void LimbPanel::sync() {
    QSignalBlocker test(pose), mask(zone);
    pose->setCurrentIndex(study.feet ? view.legTest : handTests.indexOf(armTests.at(view.armTest)));
    level->setCurrentIndex(view.scene.anatomy.detailLevel);
    zone->setCurrentIndex((study.feet ? footZones : zones).indexOf(view.sculptRegion));
    heat->setChecked(view.reliefMap);
    sides[0]->setChecked(!study.left);
    sides[1]->setChecked(study.left);
    repair->setEnabled(false);
    result->setText("Revisa la pose actual. Los círculos rojos señalan posibles cruces.");
    updatePlate();
    schedule();
}
void LimbPanel::report(const J &data, bool attempted) {
    study.markers.clear();
    for (auto point : data["markers"].toArray())
        study.markers << vec(point);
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
