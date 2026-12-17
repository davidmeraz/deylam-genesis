#include "layerpanel.h"
#include <QtWidgets>
namespace deylam {
LayerPanel::LayerPanel(std::function<bool(J)> command, std::function<void()> pause)
    : dispatch(std::move(command)) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *toggle = new QPushButton("Mezclar animaciones");
    toggle->setCheckable(true);
    toggle->setObjectName("showLayers");
    layout->addWidget(toggle);
    auto *body = new QWidget;
    layout->addWidget(body);
    body->hide();
    connect(toggle, &QPushButton::toggled, body, &QWidget::setVisible);
    auto *stack = new QVBoxLayout(body);
    stack->setContentsMargins(2, 0, 2, 0);
    auto *row = new QHBoxLayout;
    stack->addLayout(row);
    auto *source = new QComboBox;
    source->setObjectName("layerClip");
    source->addItem("Saludo", "wave");
    source->addItem("Respiración", "idle");
    source->addItem("Carrera", "run");
    source->addItem("Caminata", "walk");
    source->addItem("Pose base", "rest");
    auto *use = new QPushButton("Usar");
    use->setObjectName("addLayer");
    row->addWidget(source, 1);
    row->addWidget(use);
    auto *open = new QPushButton("Desde otro proyecto…");
    stack->addWidget(open);
    connect(use, &QPushButton::clicked, this, [this, source, pause] {
        pause();
        dispatch({{"command", "motion.blend"}, {"clip", source->currentData().toString()}});
    });
    connect(open, &QPushButton::clicked, this, [this, pause] {
        pause();
        auto file = QFileDialog::getOpenFileName(this, "Segunda toma", {}, "Genesis (*.dgen)");
        if (!file.isEmpty())
            dispatch({{"command", "motion.blend"}, {"path", file}});
    });
    label = new QLabel;
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    stack->addWidget(label);
    fields = new QWidget;
    stack->addWidget(fields);
    auto *form = new QFormLayout(fields);
    form->setContentsMargins(0, 0, 0, 0);
    auto set = [this, pause](QString name, QJsonValue value) {
        pause();
        dispatch({{"command", "motion.blend"}, {name, value}});
    };
    auto choice = [&](QString name, QString text) {
        auto *box = new QComboBox;
        box->setObjectName("layer_" + name);
        form->addRow(text, box);
        connect(box, &QComboBox::activated, this,
                [box, set, name] { set(name, box->currentData().toString()); });
        return box;
    };
    mode = choice("mode", "Modo");
    mode->addItem("Constante", "mix");
    mode->addItem("Por tramo", "window");
    mode->addItem("Transición", "transition");
    mode->setToolTip(
        "Por tramo regresa a la pose original. La transición mantiene la segunda toma al final.");
    scope = choice("scope", "Zona");
    scope->addItem("Torso y brazos", "upper");
    scope->addItem("Solo brazos", "arms");
    scope->addItem("Pelvis y piernas", "lower");
    scope->addItem("Todo el cuerpo", "full");
    auto field = [&](QString name, QString text, int lo, int hi) {
        auto *box = new QSpinBox;
        box->setObjectName("layer_" + name);
        box->setRange(lo, hi);
        box->setKeyboardTracking(false);
        form->addRow(text, box);
        connect(box, &QSpinBox::valueChanged, this, [name, set](int v) { set(name, v); });
        return box;
    };
    weight = field("amount", "Influencia", 0, 100);
    weight->setSuffix(" %");
    weight->setSingleStep(5);
    first = field("start", "Desde", 0, 599);
    last = field("end", "Hasta", 1, 599);
    offset = field("offset", "Desfase", -600, 600);
    offset->setToolTip("Desplazamiento en cuadros de la segunda toma.");
    syncTime = new QCheckBox("Igualar duración");
    syncTime->setToolTip("Ajusta la segunda toma al tiempo completo del clip base. Desactiva para "
                         "mantener su velocidad original.");
    form->addRow(syncTime);
    connect(syncTime, &QCheckBox::clicked, this, [set](bool on) { set("sync", on); });
    auto *clear = new QPushButton("Quitar mezcla");
    clear->setObjectName("clearLayer");
    form->addRow(clear);
    connect(clear, &QPushButton::clicked, this, [this, pause] {
        pause();
        dispatch({{"command", "motion.unblend"}});
    });
}
void LayerPanel::sync(const Motion &m) {
    const auto &l = m.layer;
    fields->setVisible(bool(l.source));
    if (!l.source) {
        label->setText("Elige una segunda toma. Se conservan las claves del clip activo.");
        return;
    }
    auto &source = *l.source;
    label->setText(QString("Segunda toma · %1 · %2 cuadros")
                       .arg(source.clip == "capture" ? source.capture.name : source.clip)
                       .arg(duration(source)));
    mode->setCurrentIndex(mode->findData(l.mode));
    scope->setCurrentIndex(scope->findData(l.scope));
    QSignalBlocker a(first), b(last), c(weight), d(offset);
    int width = l.mode == "window" ? 2 : 1;
    first->setRange(0, l.end - width);
    last->setRange(l.start + width, duration(m) - 1);
    first->setValue(l.start);
    last->setValue(l.end);
    first->setEnabled(l.mode != "mix");
    last->setEnabled(l.mode != "mix");
    weight->setValue(l.amount);
    offset->setValue(l.offset);
    syncTime->setChecked(l.sync);
}
} // namespace deylam
