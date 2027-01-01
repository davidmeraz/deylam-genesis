#include "panels/comparisonpanel.h"
#include "references/cutout.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include <QtWidgets>
#include <cmath>
namespace deylam {
namespace {
// Views in the order of the strip.
const QList<QPair<QString, QString>> viewLabels{{"front", "Frente"},
                                                {"back", "Espalda"},
                                                {"side", "Perfil izq."},
                                                {"sideRight", "Perfil der."},
                                                {"quarterFront", "¾ frente"},
                                                {"quarterBack", "¾ espalda"},
                                                {"top", "Arriba"},
                                                {"bottom", "Abajo"}};
const QStringList zoneLabels{"Cabeza", "Brazos", "Torso", "Muslos", "Pantorrillas", "Pies"};
// A smaller error does not deserve a warning color.
constexpr double visibleError = 5;
QString viewLabel(const QString &key) {
    for (const auto &[name, label] : viewLabels)
        if (name == key)
            return label;
    return key;
}
J viewReport(const J &report, const QString &key) { return report["views"].toObject()[key].toObject(); }
// Percentage and error in millimetres of a view, or of one of its zones.
struct Score {
    double percent = 0, error = 0;
};
Score scoreOf(const J &report, int zone) {
    if (zone < 0)
        return {report["iou"].toDouble(), report["meanErrorMm"].toDouble()};
    return {report["regions"].toObject()[bandNames[zone]].toDouble(),
            report["zoneErrorsMm"].toObject()[bandNames[zone]].toDouble()};
}
QString decimal(double n) { return QString::number(n, 'f', 1); }
// Part of the picture that a zone measures, in fractions of its size.
QRectF zoneFrame(const Closeup &detail, int zone) {
    const int w = detail.model.width(), h = detail.model.height();
    const double top = double(bandEdges[zone]) / bandEdges.back();
    const double bottom = double(bandEdges[zone + 1]) / bandEdges.back();
    int left = w, right = -1;
    for (int y = qFloor(top * h); y < std::min(h, qCeil(bottom * h)); ++y) {
        const auto *model = reinterpret_cast<const QRgb *>(detail.model.constScanLine(y));
        const auto *drawing = reinterpret_cast<const QRgb *>(detail.drawing.constScanLine(y));
        for (int x = 0; x < w; ++x)
            if (qAlpha(model[x]) || qAlpha(drawing[x])) {
                left = std::min(left, x);
                right = std::max(right, x);
            }
    }
    if (right < left)
        return {0, top, 1, bottom - top};
    return {QPointF(double(left) / w, top), QPointF(double(right + 1) / w, bottom)};
}
} // namespace
// Picture with zoom at the cursor and drag. The position is kept in fractions
// of the picture, so a new comparison of the same view does not move it.
class ComparisonCanvas : public QWidget {
    QImage source, reduced;
    QRectF frame{0, 0, 1, 1};
    QPointF center{.5, .5}, grabbed;
    double zoom = 1;
    bool dragging = false, band = false;
    QString hint;
    double fit(const QRectF &part) const {
        return .97 * std::min(width() / (part.width() * source.width()),
                              height() / (part.height() * source.height()));
    }
    double scale() const { return fit(frame) * zoom; }
    QPointF fraction(QPointF p) const {
        return center + QPointF((p.x() - width() * .5) / (source.width() * scale()),
                                (p.y() - height() * .5) / (source.height() * scale()));
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), palette().base());
        if (source.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, hint);
            return;
        }
        const QSizeF size = QSizeF(source.size()) * scale();
        const QRectF target(QPointF(width() * .5 - center.x() * size.width(),
                                    height() * .5 - center.y() * size.height()),
                            size);
        const QSize pixels = (size * devicePixelRatioF()).toSize().expandedTo({1, 1});
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (pixels.width() < source.width()) {
            // Average the picture once per zoom. A thin outline would break otherwise.
            if (reduced.size() != pixels)
                reduced = withoutPaper(source).scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            p.drawImage(target, reduced);
        } else
            p.drawImage(target, withoutPaper(source));
        if (!band)
            return;
        // Shade what the zone does not measure.
        const double top = target.top() + frame.top() * size.height();
        const double bottom = target.top() + frame.bottom() * size.height();
        const QColor shade(20, 21, 30, 170);
        p.fillRect(QRectF(0, 0, width(), std::max(0., top)), shade);
        p.fillRect(QRectF(0, bottom, width(), std::max(0., height() - bottom)), shade);
    }
    void wheelEvent(QWheelEvent *e) override {
        if (source.isNull() || !e->angleDelta().y())
            return;
        const QPointF anchor = fraction(e->position());
        const double least = fit({0, 0, 1, 1}) / fit(frame), most = std::max(1., 8 / fit(frame));
        zoom = std::clamp(zoom * std::pow(1.0015, e->angleDelta().y()), least, most);
        center += anchor - fraction(e->position());
        e->accept();
        update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (source.isNull() || e->button() != Qt::LeftButton)
            return;
        dragging = true;
        grabbed = fraction(e->position());
        setCursor(Qt::ClosedHandCursor);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!dragging)
            return;
        center += grabbed - fraction(e->position());
        center = {std::clamp(center.x(), 0., 1.), std::clamp(center.y(), 0., 1.)};
        update();
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        dragging = false;
        setCursor(source.isNull() ? Qt::ArrowCursor : Qt::OpenHandCursor);
    }
    void mouseDoubleClickEvent(QMouseEvent *) override { reset(); }
    void reset() {
        zoom = 1;
        center = frame.center();
        update();
    }

  public:
    ComparisonCanvas() {
        setObjectName("comparisonCanvas");
        setMinimumSize(170, 200);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setToolTip("Rueda para acercar, arrastra para mover y doble clic para encuadrar");
    }
    // Low on purpose. The picture takes the free height, and a short window
    // shrinks it before it needs to scroll.
    QSize sizeHint() const override { return {410, 200}; }
    void display(const QImage &image, const QRectF &part, bool banded, bool keep) {
        source = image;
        reduced = {};
        frame = part;
        band = banded;
        if (!dragging)
            setCursor(Qt::OpenHandCursor);
        keep ? update() : reset();
    }
    void clear(const QString &text) {
        source = reduced = {};
        hint = text;
        setCursor(Qt::ArrowCursor);
        update();
    }
};
ComparisonPanel::ComparisonPanel(View &v, std::function<J(J)> fn) : view(v), commit(std::move(fn)) {
    setObjectName("comparison");
    // A short window scrolls instead of forcing the height of the editor.
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidgetResizable(true);
    outer->addWidget(scroll);
    auto *content = new QWidget;
    auto *box = new QVBoxLayout(content);
    box->setContentsMargins(7, 6, 7, 6);
    box->setSpacing(6);
    auto *options = new QHBoxLayout;
    box->addLayout(options);
    stance = new QComboBox;
    stance->setObjectName("comparisonPose");
    stance->addItem("Modelo en T", "tpose");
    stance->addItem("Modelo en reposo", "rest");
    stance->addItem("Fotograma actual", "frame");
    stance->setToolTip("Pose del modelo al comparar. Se elige la T cuando el dibujo tiene los brazos en T.");
    stance->setMinimumContentsLength(12);
    stance->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    options->addWidget(stance, 1);
    outfit = new QCheckBox("Vestuario");
    options->addWidget(outfit);
    folder = new QPushButton("Cargar carpeta…");
    folder->setObjectName("comparisonFolder");
    folder->setToolTip("Carpeta con 01_Frente, 02_Espalda y 03_Perfil_izquierdo. Las otras cinco vistas del "
                       "giro son opcionales.");
    folder->setEnabled(bool(commit));
    options->addWidget(folder);
    auto *update = new QPushButton("Actualizar");
    options->addWidget(update);

    auto *modes = new QHBoxLayout;
    box->addLayout(modes);
    auto *mode = new QButtonGroup(this);
    auto addMode = [&](const QString &label, const QString &name, const QString &tip) {
        auto *button = new QToolButton;
        button->setText(label);
        button->setObjectName(name);
        button->setToolTip(tip);
        button->setCheckable(true);
        mode->addButton(button);
        modes->addWidget(button);
        return button;
    };
    difference = addMode("Diferencia", "comparisonDifference", "Colorea lo que sobra y lo que falta");
    blend = addMode("Superponer", "comparisonBlend", "Mezcla el dibujo con el volumen del modelo");
    difference->setChecked(true);
    modes->addSpacing(8);
    modes->addWidget(new QLabel("Dibujo"));
    mix = new QSlider(Qt::Horizontal);
    mix->setObjectName("comparisonMix");
    mix->setRange(0, 100);
    mix->setValue(50);
    mix->setEnabled(false);
    mix->setMinimumWidth(50);
    modes->addWidget(mix, 1);
    modes->addWidget(new QLabel("Modelo"));

    auto *stage = new QHBoxLayout;
    box->addLayout(stage, 1);
    canvas = new ComparisonCanvas;
    stage->addWidget(canvas, 1);
    auto *column = new QVBoxLayout;
    column->setSpacing(4);
    stage->addLayout(column);
    zones = new QButtonGroup(this);
    for (int i = -1; i < zoneLabels.size(); ++i) {
        auto *button = new QPushButton;
        button->setObjectName("zone_" + (i < 0 ? QString("all") : bandNames[i]));
        button->setCheckable(true);
        button->setProperty("zone", true);
        button->setMinimumWidth(116);
        button->setToolTip(i < 0 ? "Figura completa"
                                 : "Franja de altura aproximada para una figura de pie. El borde coral "
                                   "marca la zona con más error.");
        // QButtonGroup reserves -1 for automatic identifiers.
        zones->addButton(button, i + 1);
        column->addWidget(button);
    }
    zones->button(0)->setChecked(true);
    column->addStretch();

    caption = new QLabel;
    caption->setObjectName("comparisonCaption");
    caption->setAlignment(Qt::AlignCenter);
    caption->setWordWrap(true);
    caption->setToolTip("El error medio reparte el área que no coincide a lo largo del contorno del dibujo.");
    box->addWidget(caption);
    legend = new QLabel;
    legend->setObjectName("comparisonLegend");
    legend->setAlignment(Qt::AlignCenter);
    box->addWidget(legend);

    strip = new QGridLayout;
    strip->setSpacing(4);
    box->addLayout(strip);
    thumbs = new QButtonGroup(this);
    for (int i = 0; i < viewLabels.size(); ++i) {
        auto *button = new QToolButton;
        button->setObjectName("view_" + viewLabels[i].first);
        button->setCheckable(true);
        button->setProperty("thumb", true);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize({54, 58});
        // The strip wraps before its texts decide the width of the window.
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        button->setMinimumWidth(32);
        button->hide();
        thumbs->addButton(button, i);
    }
    arrange();

    notice = new QLabel;
    notice->setObjectName("comparisonNotice");
    notice->setTextFormat(Qt::PlainText);
    notice->setWordWrap(true);
    notice->hide();
    box->addWidget(notice);
    summary = new QLabel;
    summary->setTextFormat(Qt::PlainText);
    summary->setWordWrap(true);
    box->addWidget(summary);

    auto *expand = new QToolButton;
    expand->setObjectName("refineToggle");
    expand->setText("Afinar silueta");
    expand->setCheckable(true);
    expand->setArrowType(Qt::RightArrow);
    expand->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    box->addWidget(expand);
    auto *tools = new QWidget;
    tools->hide();
    box->addWidget(tools);
    connect(expand, &QToolButton::toggled, this, [expand, tools](bool open) {
        expand->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
        tools->setVisible(open);
    });
    auto *form = new QGridLayout(tools);
    form->setContentsMargins(0, 0, 0, 0);
    region = new QComboBox;
    region->setObjectName("refineRegion");
    for (auto [label, key] :
         std::initializer_list<std::pair<QString, QString>>{{"Cuerpo", "all"},
                                                            {"Torso", "torso"},
                                                            {"Brazos", "arms"},
                                                            {"Piernas", "legs"},
                                                            {"Cráneo", "head"},
                                                            {"Hombros", "shoulders"}})
        region->addItem(label, key);
    region->setToolTip("Cráneo utiliza la lámina sin cabello. Las demás zonas conservan el rostro.");
    form->addWidget(region, 0, 0);
    overhead = new QCheckBox("Usar arriba");
    overhead->setToolTip(
        "Usa la vista superior al afinar los brazos. La comparación permanece visible.");
    overhead->setChecked(true);
    form->addWidget(overhead, 0, 1);
    passes = new QSpinBox;
    passes->setObjectName("refineIterations");
    passes->setRange(1, 6);
    passes->setValue(3);
    passes->setPrefix("Pasos  ");
    form->addWidget(passes, 1, 0);
    amount = new QSpinBox;
    amount->setRange(1, 100);
    amount->setValue(75);
    amount->setSuffix(" %");
    amount->setToolTip("Intensidad por paso");
    form->addWidget(amount, 1, 1);
    preview = new QPushButton("Simular");
    preview->setObjectName("refinePreview");
    preview->setToolTip("Compara el resultado previsto sin modificar la escena");
    apply = new QPushButton("Aplicar");
    apply->setObjectName("refineApply");
    apply->setToolTip("Afina la base editable en un solo paso de historial");
    form->addWidget(preview, 2, 0);
    form->addWidget(apply, 2, 1);
    outcome = new QLabel;
    outcome->setObjectName("refineOutcome");
    outcome->setWordWrap(true);
    outcome->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    form->addWidget(outcome, 3, 0, 1, 2);
    apply->setEnabled(false);
    preview->setEnabled(false);

    scroll->setWidget(content);

    connect(preview, &QPushButton::clicked, this, [this] { refine(true); });
    connect(apply, &QPushButton::clicked, this, [this] { refine(false); });
    connect(region, &QComboBox::currentIndexChanged, this, [this] {
        if (skull())
            zone = 0;
        refresh();
    });
    auto invalidate = [this] {
        if (!previous.empty())
            refresh();
    };
    connect(overhead, &QCheckBox::toggled, this, invalidate);
    connect(passes, &QSpinBox::valueChanged, this, invalidate);
    connect(amount, &QSpinBox::valueChanged, this, invalidate);
    connect(zones, &QButtonGroup::idClicked, this, [this](int id) {
        zone = id - 1;
        draw();
    });
    connect(thumbs, &QButtonGroup::idClicked, this, [this](int id) {
        current = viewLabels[id].first;
        detail = {};
        draw();
    });
    connect(blend, &QToolButton::toggled, this, [this](bool on) {
        mix->setEnabled(on);
        drawPicture();
    });
    connect(mix, &QSlider::valueChanged, this, [this] { drawPicture(); });
    connect(stance, &QComboBox::currentIndexChanged, this, [this] {
        automatic = false;
        refresh();
    });
    connect(outfit, &QCheckBox::toggled, this, [this] { refresh(); });
    connect(update, &QPushButton::clicked, this, [this] { refresh(); });
    connect(folder, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getExistingDirectory(this, "Carpeta de vistas");
        if (!path.isEmpty())
            loadFolder(path);
    });
    delay.setSingleShot(true);
    connect(&delay, &QTimer::timeout, this, [this] {
        if (isVisible())
            refresh();
    });
    draw();
}
void ComparisonPanel::arrange() {
    const int wanted = width() < 540 ? 4 : 8;
    if (columns == wanted)
        return;
    columns = wanted;
    for (int i = 0; i < viewLabels.size(); ++i)
        strip->addWidget(thumbs->button(i), i / columns, i % columns);
}
bool ComparisonPanel::skull() const { return region->currentData() == "head"; }
// Drawings of the body alone also serve outside its workspace.
bool ComparisonPanel::neutral() const {
    return !skull() && (body || (!view.scene.refs.contains("front") && bodyReferencePrefix(view.scene) == "body_"));
}
J ComparisonPanel::selection() const {
    const auto pose = stance->currentData().toString();
    const bool head = skull(), plain = neutral();
    return {{"body", plain},
            {"head", head},
            {"motion", pose == "frame"},
            {"tpose", pose == "tpose"},
            {"outfit", !head && !plain && outfit->isChecked()}};
}
bool ComparisonPanel::offered(const QString &pose) const {
    return stance->model()->flags(stance->model()->index(stance->findData(pose), 0)) & Qt::ItemIsEnabled;
}
void ComparisonPanel::choose(const QString &pose) {
    const QSignalBlocker quiet(stance);
    stance->setCurrentIndex(stance->findData(pose));
}
void ComparisonPanel::compare() {
    const auto &s = view.scene;
    const bool ready = motionReady(s), clip = ready && duration(s.motion) > 0;
    auto offer = [&](const QString &pose, bool enabled) {
        qobject_cast<QStandardItemModel *>(stance->model())->item(stance->findData(pose))->setEnabled(enabled);
    };
    offer("tpose", ready);
    offer("frame", clip);
    const QString moving = clip ? "frame" : "rest";
    if (!offered(stance->currentData().toString()))
        choose(automatic ? moving : "rest");
    data = compareSelection(s, selection());
    if (!automatic)
        return;
    // Raised arms in the drawing ask for the same pose in the model.
    const QString best = ready && data.report.value("referenceTpose").toBool() ? "tpose" : moving;
    if (stance->currentData() != best) {
        choose(best);
        data = compareSelection(s, selection());
    }
}
void ComparisonPanel::refine(bool simulate) {
    delay.stop();
    auto cmd = selection();
    cmd.remove("head");
    cmd.remove("outfit");
    cmd["command"] = "intelligence.refine";
    cmd["region"] = region->currentData().toString();
    cmd["iterations"] = passes->value();
    cmd["strength"] = amount->value();
    cmd["top"] = overhead->isEnabled() && overhead->isChecked();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        Scene scratch;
        J result;
        if (simulate) {
            scratch = view.scene;
            result = execute(scratch, cmd);
        } else {
            result = commit(cmd);
            delay.stop();
        }
        data = compareSelection(simulate ? scratch : view.scene, selection());
        detail = {};
        previous = result["before"].toObject();
        const auto count = result["steps"].toArray().size();
        outcome->setText(count == 0 ? "Sin mejora segura. Se conserva la base."
                                    : QString("%1 · %2 de %3 pasos")
                                          .arg(simulate ? "Simulación sin aplicar"
                                                        : "Aplicado · Ctrl+Z para deshacer")
                                          .arg(count)
                                          .arg(passes->value()));
        if (count && skull())
            outcome->setText(simulate ? "Simulación del cráneo sin aplicar"
                                      : "Cráneo ajustado · Ctrl+Z para deshacer");
        draw();
    } catch (const std::exception &e) {
        refresh();
        outcome->setText(QString::fromUtf8(e.what()));
    }
    QApplication::restoreOverrideCursor();
}
void ComparisonPanel::configure(bool clothes, const QString &pose, bool head, bool base) {
    body = base;
    automatic = pose.isEmpty();
    const QSignalBlocker a(outfit), b(region);
    if (head || skull()) {
        region->setCurrentIndex(region->findData(head ? "head" : "all"));
        zone = head ? 0 : -1;
    }
    outfit->setChecked(clothes);
    if (!automatic)
        choose(pose);
    schedule();
}
void ComparisonPanel::loadFolder(const QString &path) {
    try {
        commit({{"command", "intelligence.load"}, {"folder", path}, {"body", neutral()}});
        automatic = true;
        refresh();
    } catch (const std::exception &e) {
        notice->setText(QString::fromUtf8(e.what()));
        notice->show();
    }
}
void ComparisonPanel::schedule() {
    if (isVisible())
        delay.start(320);
}
J ComparisonPanel::refresh() {
    delay.stop();
    previous = {};
    outcome->clear();
    detail = {};
    const auto &s = view.scene;
    const bool head = skull(), plain = neutral();
    const auto area = region->currentData().toString();
    outfit->setVisible(!head && !plain);
    scroll->setMinimumWidth(scroll->widget()->minimumSizeHint().width() +
                            scroll->verticalScrollBar()->sizeHint().width());
    folder->setEnabled(commit && !head);
    overhead->setEnabled(s.refs.contains((plain ? bodyReferencePrefix(s) : QString{}) + "top") &&
                         (area == "arms" || area == "all" || area == "shoulders"));
    try {
        compare();
        QStringList lines{(head ? "Sin cabello · " : plain ? "Cuerpo · " : "") +
                          QString("Frente y espalda del dibujo coinciden un %1 %")
                              .arg(decimal(data.report.value("referenceIoU").toDouble()))};
        if (data.report.contains("profileIoU"))
            lines << QString("los perfiles, un %1 %").arg(decimal(data.report.value("profileIoU").toDouble()));
        summary->setText(lines.join(" y "));
    } catch (const std::exception &e) {
        data = {};
        summary->clear();
        const auto prefix = plain ? bodyReferencePrefix(s) : QString{};
        const bool empty = !head && std::none_of(plateNames.begin(), plateNames.end(), [&](const auto &key) {
            return s.refs.contains(prefix + key);
        });
        canvas->clear(empty ? "Pulsa Cargar carpeta… para abrir los dibujos de frente, espalda y perfil."
                            : QString::fromUtf8(e.what()));
    }
    if (data.report.contains("topWarning"))
        overhead->setEnabled(false);
    const bool dressed = !head && !plain && outfit->isChecked();
    const bool detailed = plain && s.anatomy.detailLevel > 0;
    if (dressed)
        outcome->setText("Desmarca Vestuario para afinar el cuerpo.");
    else if (detailed)
        outcome->setText("Afinar trabaja sobre la base. Elige Base vinculada en Cuerpo › Pulido anatómico.");
    const bool ok = !data.report.empty() && nativeBody(s) && currentMaster(s) && !dressed && !detailed &&
                    (!head || !s.anatomy.identity.empty());
    preview->setEnabled(ok);
    apply->setEnabled(ok && bool(commit));
    draw();
    return data.report;
}
void ComparisonPanel::draw() {
    if (!data.images.contains(current)) {
        current = "front";
        detail = {};
    }
    drawThumbs();
    drawZones();
    drawPicture();
    const bool apart = data.report.value("referenceTpose").toBool() && !data.report.value("tpose").toBool();
    notice->setText("El dibujo está en T y el modelo no. La diferencia de los brazos es de pose, no de forma.");
    notice->setVisible(apart && offered("tpose"));
}
void ComparisonPanel::drawThumbs() {
    for (int i = 0; i < viewLabels.size(); ++i) {
        const auto &[key, label] = viewLabels[i];
        auto *button = qobject_cast<QToolButton *>(thumbs->button(i));
        const auto report = viewReport(data.report, key);
        const auto warning =
            key == "top" ? data.report.value("topWarning").toString() : report["warning"].toString();
        const auto map = data.images.value(key);
        button->setVisible(!map.isNull() || !warning.isEmpty());
        button->setEnabled(!map.isNull());
        button->setChecked(key == current);
        button->setToolTip(warning);
        if (map.isNull()) {
            button->setIcon({});
            button->setText(label + "\n—");
            continue;
        }
        const auto size = button->iconSize() * devicePixelRatioF();
        auto icon = QPixmap::fromImage(map.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        icon.setDevicePixelRatio(devicePixelRatioF());
        button->setIcon(icon);
        // A set with one profile does not need to tell its side.
        const auto name = key == "side" && !data.images.contains("sideRight") ? QString("Perfil") : label;
        const auto before = viewReport(previous, key);
        button->setText(name + "\n" + (before.empty() ? QString() : decimal(before["iou"].toDouble()) + " → ") +
                        decimal(report["iou"].toDouble()) + " %");
    }
}
void ComparisonPanel::drawZones() {
    const auto report = viewReport(data.report, current), before = viewReport(previous, current);
    // The views from above and below have no height bands.
    const bool bands = report.contains("regions");
    if (!bands)
        zone = -1;
    int worst = -1;
    double error = visibleError;
    for (int i = 0; bands && i < bandNames.size(); ++i)
        if (const double n = scoreOf(report, i).error; n > error) {
            worst = i;
            error = n;
        }
    for (int i = -1; i < zoneLabels.size(); ++i) {
        auto *button = zones->button(i + 1);
        const bool measured = i < 0 ? !report.empty() : bands;
        auto text = (i < 0 ? QString("Cuerpo entero") : zoneLabels[i]) + "\n";
        if (!measured)
            text += "—";
        else if (before.empty())
            text += QString("%1 % · %2 mm")
                        .arg(decimal(scoreOf(report, i).percent))
                        .arg(qRound(scoreOf(report, i).error));
        else
            text += QString("%1 → %2 %")
                        .arg(decimal(scoreOf(before, i).percent), decimal(scoreOf(report, i).percent));
        button->setText(text);
        button->setEnabled(measured);
        button->setChecked(i == zone);
        if (button->property("worst").toBool() != (i >= 0 && i == worst)) {
            button->setProperty("worst", i >= 0 && i == worst);
            button->style()->unpolish(button);
            button->style()->polish(button);
        }
    }
}
void ComparisonPanel::drawPicture() {
    const bool blended = blend->isChecked();
    legend->setText(QString("<font color='#2cd5c1'>■ %1</font>　<font color='#ff7768'>■ %2</font>")
                        .arg(blended ? "Contorno del modelo" : "Solo modelo",
                             blended ? "Contorno del dibujo" : "Solo dibujo"));
    if (!data.images.contains(current)) {
        caption->clear();
        framed.clear();
        return;
    }
    if (detail.model.isNull())
        detail = closeup(data, current);
    const auto report = viewReport(data.report, current);
    const auto score = scoreOf(report, zone);
    caption->setText(QString("<b>%1 · %2</b> · %3 % · error medio de %4 mm · cada píxel del dibujo son %5 mm")
                         .arg(viewLabel(current), zone < 0 ? "Cuerpo entero" : zoneLabels[zone],
                              decimal(score.percent), decimal(score.error),
                              decimal(report["pixelMm"].toDouble())));
    const auto key = QString("%1/%2").arg(current).arg(zone);
    canvas->display(blended ? blendPicture(detail, mix->value() * .01) : differencePicture(detail),
                    zone < 0 ? QRectF(0, 0, 1, 1) : zoneFrame(detail, zone), zone >= 0, key == framed);
    framed = key;
}
} // namespace deylam
