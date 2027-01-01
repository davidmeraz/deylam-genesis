#include "panels/strandpanel.h"
#include "ui/section.h"
#include "appearance/identity.h"
#include "appearance/strands.h"
#include <QtWidgets>
namespace deylam {
namespace {
QLabel *legendLabel(const QString &text) {
    auto *label = new QLabel(text);
    label->setObjectName("comparisonLegend");
    return label;
}

void coverage(QWidget *parent, View &v) {
    const Scene before = v.scene;
    QDialog dialog(parent);
    dialog.setWindowTitle("Cobertura del nacimiento");
    QVBoxLayout layout(&dialog);
    auto *edge = new QSpinBox;
    edge->setObjectName("fillEdge");
    edge->setRange(-8, 10);
    edge->setValue(8);
    edge->setSuffix(" mm");
    auto *controls = new QFormLayout;
    controls->addRow("Bajar borde de estudio", edge);
    layout.addLayout(controls);
    auto *replace = new QCheckBox("Rehacer las capas interior y de transición");
    replace->setToolTip(
        "Se reemplazan sus guías y ediciones. Las guías protegidas bloquean esta acción.");
    const auto &locks = before.anatomy.hair.locks;
    bool existing =
        std::any_of(locks.cbegin(), locks.cend(), [](const Guide &g) { return g.layer >= innerLayer; });
    replace->setVisible(existing);
    layout.addWidget(replace);
    auto *map = new QLabel;
    map->setObjectName("coverageMap");
    map->setAlignment(Qt::AlignCenter);
    layout.addWidget(new QLabel("Sien                         Frente                         Sien"), 0,
                     Qt::AlignCenter);
    layout.addWidget(map);
    layout.addWidget(legendLabel("<font color='#ff8279'>● Expuesto</font>　<font color='#69dcbd'>● "
                                "Rellenado</font>　<font color='#98a3c6'>● Cubierto</font>"),
                     0, Qt::AlignCenter);
    auto *report = new QLabel;
    report->setWordWrap(true);
    report->setMinimumWidth(340);
    layout.addWidget(report);
    auto *row = new QHBoxLayout;
    auto *base = new QPushButton("Ver antes");
    auto *simulate = new QPushButton("Simular");
    auto *apply = new QPushButton("Aplicar");
    auto *cancel = new QPushButton("Cancelar");
    for (auto *b : {base, simulate, apply, cancel})
        row->addWidget(b);
    layout.addLayout(row);
    simulate->setDefault(true);
    auto run = [&](bool preview) {
        apply->setEnabled(false);
        v.scene = before;
        try {
            Scene work = before;
            J cmd{{"command", preview ? "strands.fill" : "strands.coverage"},
                  {"lowerMm", edge->value()}};
            if (preview)
                cmd["replaceFill"] = replace->isChecked();
            const auto r = execute(work, cmd);
            const auto start = r["before"].toArray(), end = r["after"].toArray();
            constexpr int step = 12;
            QPixmap grid(start.first().toString().size() * step, start.size() * step);
            grid.fill(Qt::transparent);
            QPainter p(&grid);
            for (int y = 0; y < start.size(); ++y) {
                auto line = end[y].toString(), old = start[y].toString();
                for (int x = 0; x < line.size(); ++x)
                    p.fillRect(x * step + 1, y * step + 1, step - 2, step - 2,
                               QColor(line[x] == '1'  ? "#ff8279"
                                      : old[x] == '1' ? "#69dcbd"
                                                      : "#7f8bb0"));
            }
            p.end();
            map->setPixmap(grid);
            QString text = QString("Puntos expuestos  %1 de %2")
                               .arg(r["remaining"].toInt())
                               .arg(r["samples"].toInt());
            if (r["layered"].toBool())
                text += "\nActiva Rehacer solo si quieres sustituir el relleno editado.";
            else if (preview)
                text += QString("\nInterior  %1    ·    Transición  %2")
                            .arg(r["inner"].toInt())
                            .arg(r["transition"].toInt());
            report->setText(text);
            v.scene = std::move(work);
            apply->setEnabled(preview && before.anatomy.hair != v.scene.anatomy.hair);
        } catch (const std::exception &e) {
            map->clear();
            report->setText(e.what());
        }
        v.refresh();
    };
    QObject::connect(edge, &QSpinBox::valueChanged, [&] { run(false); });
    QObject::connect(replace, &QCheckBox::clicked, [&] { run(false); });
    QObject::connect(base, &QPushButton::clicked, [&] { run(false); });
    QObject::connect(simulate, &QPushButton::clicked, [&] { run(true); });
    QObject::connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.move(parent->window()->mapToGlobal(QPoint(70, 120)));
    const bool guide = v.showGuide;
    v.showGuide = false;
    run(false);
    const bool accepted = dialog.exec() == QDialog::Accepted;
    v.showGuide = guide;
    if (accepted)
        v.commit(before, "Relleno multicapa");
    else
        v.scene = before;
    v.refresh();
}

void integration(QWidget *parent, View &v) {
    const Scene before = v.scene;
    QDialog dialog(parent);
    dialog.setWindowTitle("Integración capilar");
    QFormLayout form(&dialog);
    QMap<QString, QSpinBox *> fields;
    QMap<QString, int> defaults;
    auto field = [&](QString key, QString label, int low, int high, int initial) {
        auto *spin = new QSpinBox;
        spin->setObjectName(key);
        spin->setRange(low, high);
        spin->setValue(initial);
        fields[key] = spin;
        defaults[key] = initial;
        form.addRow(label, spin);
    };
    field("lowerMm", "Bajar nacimiento (mm)", -25, 25, 0);
    field("width", "Ancho frontal (%)", 75, 125, 100);
    field("peakMm", "Pico central (mm)", 0, 20, 0);
    field("coverage", "Cubrir sienes (%)", 0, 100, 0);
    field("adhesion", "Adhesión (%)", 0, 100, 40);
    field("frontVolume", "Volumen frontal (%)", 75, 125, before.anatomy.hair.frontVolume);
    field("rootShadow", "Sombra de raíces (%)", 0, 100, before.celestial.value("rootShadow").toInt());
    auto *report = new QLabel;
    report->setWordWrap(true);
    form.addRow(legendLabel(
        "<font color='#6de596'>● Contacto</font> · <font color='#ffd16a'>● Separada</font><br>"
        "<font color='#ff697b'>● Profunda o flotante</font> · <font color='#70adff'>● "
        "Protegida</font>"));
    form.addRow(report);
    auto show = [&](J result) {
        v.rootColors.clear();
        for (auto item : result["roots"].toArray()) {
            auto root = item.toObject();
            auto state = root["state"].toString();
            v.rootColors[root["index"].toInt()] = QColor(state == "ok"          ? "#6de596"
                                                         : state == "protected" ? "#70adff"
                                                         : state == "gap"       ? "#ffd16a"
                                                                                : "#ff697b");
        }
        report->setText(QString("%1 raíces visibles · %2 por corregir")
                            .arg(v.rootColors.size())
                            .arg(result["issues"].toInt()));
    };
    auto run = [&](bool simulate) {
        try {
            Scene next = before;
            J cmd{{"command", simulate ? "strands.fit" : "strands.diagnose"}};
            if (simulate) {
                for (QString key : {"lowerMm", "width", "peakMm", "coverage", "adhesion"})
                    cmd[key] = fields[key]->value();
                for (QString key : {"frontVolume", "rootShadow"})
                    if (fields[key]->value() != defaults[key])
                        execute(next,
                                {{"command", key == "frontVolume" ? "strands.set" : "celestial.set"},
                                 {"values", J{{key, fields[key]->value()}}}});
            }
            show(execute(next, cmd));
            v.scene = std::move(next);
            v.refresh();
            return true;
        } catch (std::exception &e) {
            report->setText(e.what());
            return false;
        }
    };
    auto *diagnose = new QPushButton("Diagnosticar base");
    auto *preview = new QPushButton("Simular");
    auto *reset = new QPushButton("Restablecer");
    auto *apply = new QPushButton("Aplicar");
    auto *cancel = new QPushButton("Cancelar");
    form.addRow(diagnose, preview);
    form.addRow(reset, apply);
    form.addRow(cancel);
    QObject::connect(diagnose, &QPushButton::clicked, [&] { run(false); });
    QObject::connect(preview, &QPushButton::clicked, [&] { run(true); });
    QObject::connect(reset, &QPushButton::clicked, [&] {
        for (auto key : fields.keys())
            fields[key]->setValue(defaults[key]);
        v.scene = before;
        v.rootColors.clear();
        report->clear();
        v.refresh();
    });
    QObject::connect(apply, &QPushButton::clicked, [&] {
        if (run(true))
            dialog.accept();
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.move(parent->window()->mapToGlobal(QPoint(70, 120)));
    bool applied = dialog.exec() == QDialog::Accepted;
    v.rootColors.clear();
    if (!applied)
        v.scene = before;
    v.refresh();
    if (applied &&
        (before.anatomy.hair != v.scene.anatomy.hair || before.celestial != v.scene.celestial))
        v.commit(before, "Integración capilar");
}

class MaskCanvas final : public QLabel {
    QPoint last;
    void stroke(QMouseEvent *event, bool first) {
        if (mask.isNull() || !(event->buttons() & (Qt::LeftButton | Qt::RightButton)))
            return;
        auto p = event->position().toPoint();
        if (first)
            last = p;
        bool add = event->buttons() & Qt::LeftButton;
        auto line = [&](QPaintDevice &device, QColor color) {
            QPainter painter(&device);
            painter.setPen(QPen(color, 11, Qt::SolidLine, Qt::RoundCap));
            if (last == p)
                painter.drawPoint(p);
            else
                painter.drawLine(last, p);
        };
        line(mask, add ? Qt::white : Qt::black);
        auto overlay = pixmap();
        line(overlay, add ? QColor("#ffe093") : QColor("#485471"));
        setPixmap(overlay);
        last = p;
        edited();
    }
    void mousePressEvent(QMouseEvent *e) override { stroke(e, true); }
    void mouseMoveEvent(QMouseEvent *e) override { stroke(e, false); }

  public:
    QImage mask;
    std::function<void()> edited;
};
void comparison(QWidget *parent, View &v) {
    Scene study = v.scene;
    QDialog dialog(parent);
    dialog.setWindowTitle("Comparar cabello · IoU");
    QVBoxLayout box(&dialog);
    QComboBox views;
    for (auto [key, label] :
         {std::pair{"front", "Frente"}, {"side", "Perfil"}, {"back", "Espalda"}, {"top", "Arriba"}})
        if (study.refs.contains(QString("hair_") + key))
            views.addItem(label, key);
    if (!views.count()) {
        v.info("Carga primero la lámina de cabello");
        return;
    }
    box.addWidget(&views);
    auto *canvas = new MaskCanvas;
    canvas->setCursor(Qt::CrossCursor);
    auto *scroll = new QScrollArea;
    scroll->setWidget(canvas);
    scroll->setMinimumSize(540, 380);
    box.addWidget(scroll);
    auto *score = new QLabel;
    box.addWidget(score);
    box.addWidget(legendLabel(
        "<font color='#24c3b5'>■ Solo modelo</font> · <font color='#fb695b'>■ Solo referencia</font><br>"
        "Máscara de referencia · Clic izquierdo añade pelo, derecho borra."));
    auto *buttons = new QHBoxLayout;
    box.addLayout(buttons);
    auto *reset = new QPushButton("Automática");
    auto *update = new QPushButton("Recalcular");
    auto *save = new QPushButton("Guardar máscaras");
    auto *cancel = new QPushButton("Cancelar");
    for (auto b : {reset, update, save, cancel})
        buttons->addWidget(b);
    auto side = [&] { return views.currentData().toString(); };
    bool dirty = false;
    auto refresh = [&] {
        try {
            QMap<QString, QImage> maps;
            auto scores = compareHair(study, &maps).value(side()).toObject();
            canvas->mask = hairMask(study, side());
            canvas->setFixedSize(canvas->mask.size());
            canvas->setPixmap(QPixmap::fromImage(maps[side()]));
            auto percent = [&](QString k) {
                return scores[k].isDouble() ? QString::number(scores[k].toDouble(), 'f', 1) + " %"
                                            : QString("—");
            };
            auto text = QString("Cabello %1").arg(percent("iou"));
            if (side() == "front")
                text += " · Flequillo " + percent("fringe") + " · Frente libre " + percent("forehead");
            score->setText(text + (scores["manual"].toBool() ? " · Manual" : " · Auto"));
        } catch (std::exception &e) {
            canvas->mask = {};
            canvas->clear();
            score->setText(e.what());
        }
    };
    canvas->edited = [&] {
        study.refs["mask_hair_" + side()].image = canvas->mask;
        dirty = true;
        score->setText("Máscara editada · Recalcula para ver los porcentajes.");
    };
    QObject::connect(&views, &QComboBox::currentIndexChanged, refresh);
    QObject::connect(update, &QPushButton::clicked, refresh);
    QObject::connect(reset, &QPushButton::clicked, [&] {
        dirty |= study.refs.remove("mask_hair_" + side()) > 0;
        refresh();
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    refresh();
    dialog.resize(570, 720);
    if (dialog.exec() == QDialog::Accepted && dirty) {
        Scene before = v.scene;
        v.scene.refs = study.refs;
        v.commit(before, "Máscaras de cabello");
    }
}
} // namespace
StrandPanel::StrandPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("strandPanel");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(8);
    status = new QLabel;
    status->setWordWrap(true);
    layout->addWidget(status);
    profile = new QComboBox;
    profile->addItem("Masculino", "male");
    profile->addItem("Femenino", "female");
    layout->addWidget(profile);
    create = new QPushButton;
    create->setObjectName("createHair");
    connect(create, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "strands.create"},
                  {"profile", profile->currentData().toString()}, {"style", "vivo"}});
    });
    preview = new QPushButton("Probar movimiento");
    preview->setObjectName("previewHair");
    preview->setToolTip("Reproduce el clip actual con físicas. Si no hay clip, crea una caminata.");
    layout->addWidget(preview);
    connect(preview, &QPushButton::clicked, this, [this] {
        const auto &motion = view.scene.motion;
        if (motion.clip.isEmpty() && !dispatch({{"command", "motion.create"}, {"clip", "walk"}}))
            return;
        if ((!motion.physics || !motion.secondaryDynamics) &&
            !dispatch({{"command", "motion.set"},
                       {"values", J{{"physics", true}, {"secondaryDynamics", true}}}}))
            return;
        if (dispatch({{"command", "workspace.set"}, {"name", "animation"}}) &&
            dispatch({{"command", "celestial.frame"}, {"region", "portrait"}}))
            dispatch({{"command", "motion.play"}});
    });
    auto *load = new QPushButton("Referencia 2 × 2…");
    connect(load, &QPushButton::clicked, this, [this] {
        auto file =
            QFileDialog::getOpenFileName(this, "Frente y perfil arriba, espalda y superior abajo", {},
                                         "Imágenes (*.png *.jpg *.jpeg)");
        if (file.isEmpty())
            return;
        bool ok = false;
        int split = QInputDialog::getInt(this, "Dividir lámina", "Altura de la primera fila (%)", 50, 10,
                                         90, 1, &ok);
        if (ok)
            dispatch({{"command", "strands.references"}, {"path", file}, {"splitY", split}});
    });
    tools = new QWidget;
    layout->addWidget(tools);
    auto *box = new QVBoxLayout(tools);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(4);
    auto *last = new QHBoxLayout;
    layout->addLayout(last);
    last->addWidget(create);
    layout->addWidget(load);
    auto section = [box](const QString &name, const QString &title, bool open = true) {
        auto *block = new Section("hair" + name, title, open);
        box->addWidget(block);
        return block->content;
    };
    auto *form = section("Shape", "Forma"), *areas = section("Zones", "Volumen por zonas", false);
    auto *guides = section("Guides", "Mechones"), *look = section("View", "Vista");
    auto *review = section("Review", "Ajuste y revisión", false);
    auto *integrationRow = new QHBoxLayout;
    review->addLayout(integrationRow);
    auto *fit = new QPushButton("Integración…");
    auto *compare = new QPushButton("Comparar…");
    fit->setObjectName("hairIntegration");
    compare->setObjectName("hairCompare");
    integrationRow->addWidget(fit);
    integrationRow->addWidget(compare);
    connect(fit, &QPushButton::clicked, this, [this] { integration(this, view); });
    connect(compare, &QPushButton::clicked, this, [this] { comparison(this, view); });
    auto *fill = new QPushButton("Cobertura y relleno…");
    fill->setObjectName("hairCoverage");
    review->addWidget(fill);
    connect(fill, &QPushButton::clicked, this, [this] { coverage(this, view); });
    solo = new QCheckBox("Solo cabello");
    solo->setObjectName("hairOnly");
    solo->setToolTip(
        "Muestra solo los mechones visibles. Oculta temporalmente el personaje y el casquete.");
    look->addWidget(solo);
    connect(solo, &QCheckBox::clicked, this, [this](bool on) {
        view.hairOnly = on;
        xray->setEnabled(!on);
        opacity->setEnabled(!on && view.hairXray != "off");
        view.changed();
    });
    xray = new QComboBox;
    xray->setObjectName("hairXray");
    xray->addItem("Vista normal", "off");
    xray->addItem("Personaje translúcido", "character");
    xray->addItem("Cabello translúcido", "hair");
    xray->setToolTip("Inspecciona la unión en modo sólido. Solo afecta al visor de Cabello.");
    look->addWidget(xray);
    auto *alpha = new QHBoxLayout;
    look->addLayout(alpha);
    alpha->addWidget(new QLabel("Opacidad"));
    opacity = new QSlider(Qt::Horizontal);
    opacity->setObjectName("xrayOpacity");
    opacity->setRange(5, 95);
    opacityValue = new QLabel;
    alpha->addWidget(opacity, 1);
    alpha->addWidget(opacityValue);
    connect(xray, &QComboBox::currentIndexChanged, this, [this] {
        view.hairXray = xray->currentData().toString();
        opacity->setEnabled(!view.hairOnly && view.hairXray != "off");
        view.refresh(false);
    });
    connect(opacity, &QSlider::valueChanged, this, [this](int n) {
        view.xrayOpacity = n;
        opacityValue->setText(QString::number(n) + " %");
        view.refresh(false);
    });
    auto *views = new QHBoxLayout;
    look->insertLayout(0, views);
    for (QString side : {"front", "side", "back", "orbit"}) {
        auto *b = new QPushButton(side == "front"  ? "Frente"
                                  : side == "side" ? "Perfil"
                                  : side == "back" ? "Nuca"
                                                   : "¾");
        views->addWidget(b);
        connect(b, &QPushButton::clicked, this,
                [this, side] { dispatch({{"command", "strands.frame"}, {"view", side}}); });
    }
    auto *opts = new QHBoxLayout;
    form->addLayout(opts);
    color = new QPushButton("Color");
    color->setIconSize({26, 16});
    opts->addWidget(color);
    connect(color, &QPushButton::clicked, this, [this] {
        auto c = QColorDialog::getColor(view.scene.anatomy.hair.color, this, "Color del cabello");
        if (c.isValid())
            dispatch({{"command", "strands.set"}, {"values", J{{"color", c.name()}}}});
    });
    show = new QCheckBox("Ver guía");
    look->addWidget(show);
    connect(show, &QCheckBox::clicked, this, [this](bool on) {
        view.showGuide = on;
        view.refresh(false);
    });
    auto add = [this](QGridLayout *grid, QString key, QString label, int min, int max, bool local) {
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setObjectName(key);
        slider->setMinimumWidth(56);
        slider->setRange(min, max);
        auto *value = new QLabel;
        value->setMinimumWidth(32);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        controls[key] = {slider, value};
        int row = grid->rowCount();
        grid->setRowMinimumHeight(row, 24);
        grid->addWidget(rowLabel(label), row, 0);
        grid->addWidget(slider, row, 1);
        grid->addWidget(value, row, 2);
        connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, key, slider, value, local](int n) {
            J cmd{{"command", local ? "strands.edit" : "strands.set"}, {"values", J{{key, n}}}};
            if (local)
                cmd["index"] = selectedLock(view.scene);
            if (!slider->isSliderDown()) {
                if (!dispatch(cmd))
                    sync();
                return;
            }
            try {
                execute(view.scene, cmd);
                value->setNum(n);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(slider, &QSlider::sliderReleased, this, [this, label] {
            if (before.anatomy.hair != view.scene.anatomy.hair)
                view.commit(before, "Cabello · " + label);
            else
                sync();
            before = {};
        });
    };
    auto *global = new QGridLayout;
    form->addLayout(global);
    add(global, "length", "Longitud", 65, 145, false);
    add(global, "volume", "Volumen", 65, 145, false);
    add(global, "wave", "Ondulación", 0, 100, false);
    auto *zones = new QWidget;
    zones->setToolTip("100 conserva la forma original. Las raíces quedan fijas y el ajuste se "
                      "atenúa cerca del casquete.");
    areas->addWidget(zones);
    auto *region = new QGridLayout(zones);
    region->setContentsMargins(0, 0, 0, 0);
    add(region, "frontVolume", "Frente", 75, 125, false);
    add(region, "crownVolume", "Coronilla", 75, 125, false);
    add(region, "backVolume", "Posterior", 75, 125, false);
    add(region, "napeVolume", "Nuca", 75, 125, false);
    add(region, "sideVolume", "Laterales", 75, 125, false);
    auto *reset = new QPushButton("Restablecer zonas");
    reset->setObjectName("resetHairZones");
    region->addWidget(reset, region->rowCount(), 0, 1, 3);
    connect(reset, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "strands.set"},
                  {"values", J{{"frontVolume", 100},
                               {"crownVolume", 100},
                               {"backVolume", 100},
                               {"napeVolume", 100},
                               {"sideVolume", 100}}}});
    });
    auto *layers = new QHBoxLayout;
    // Below the guides of the layer.
    auto *amount = new QSpinBox;
    amount->setRange(1, 32);
    amount->setValue(16);
    amount->setSuffix(" mechones");
    layers->addWidget(amount);
    auto *layer = new QPushButton("Añadir capa");
    layer->setObjectName("addLayer");
    layers->addWidget(layer);
    connect(layer, &QPushButton::clicked, this,
            [this, amount] { dispatch({{"command", "strands.layer"}, {"count", amount->value()}}); });
    auto *row = new QHBoxLayout;
    guides->addLayout(row);
    lock = new QComboBox;
    row->addWidget(lock, 1);
    connect(lock, &QComboBox::activated, this, [this](int i) {
        if (i < 0)
            return;
        view.showGuide = true;
        view.scene.selection = {firstLock(view.scene) + i, {}};
        view.changed();
    });
    auto *fresh = new QPushButton("+ Guía");
    row->addWidget(fresh);
    connect(fresh, &QPushButton::clicked, this, [this] {
        view.showGuide = true;
        dispatch({{"command", "strands.add"},
                  {"points",
                   A{arr({-18, 234, 55}), arr({-4, 209, 105}), arr({20, 162, 127}), arr({8, 111, 128})}},
                  {"width", 18}});
    });
    protect = new QCheckBox("Proteger guía del ajuste y peine");
    protect->setObjectName("protectGuide");
    guides->addWidget(protect);
    connect(protect, &QCheckBox::clicked, this, [this](bool on) {
        if (!dispatch({{"command", "strands.edit"},
                       {"index", selectedLock(view.scene)},
                       {"values", J{{"protected", on}}}}))
            sync();
    });
    part = new QWidget;
    guides->addWidget(part);
    auto *grid = new QGridLayout(part);
    grid->setContentsMargins(0, 0, 0, 0);
    add(grid, "width", "Ancho", 2, 85, true);
    add(grid, "twist", "Giro (°)", -180, 180, true);
    add(grid, "shade", "Tono", 55, 155, true);
    add(grid, "thickness", "Espesor (%)", 20, 140, true);
    add(grid, "taper", "Afinar punta", -50, 80, true);
    add(grid, "follow", "Seguir cráneo", 0, 100, true);
    auto *shape = new QHBoxLayout;
    grid->addLayout(shape, grid->rowCount(), 0, 1, 3);
    auto *anime = new QPushButton("Perfil anime");
    anime->setObjectName("animeProfile");
    anime->setToolTip("Aplana el mechón, afina la punta y orienta la sección sobre el cráneo.");
    shape->addWidget(anime);
    connect(anime, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "strands.edit"},
                  {"index", selectedLock(view.scene)},
                  {"values", J{{"thickness", 52}, {"taper", 22}, {"follow", 80}}}});
    });
    auto *copy = new QPushButton("A la capa");
    copy->setObjectName("copyProfile");
    copy->setToolTip(
        "Copia solo espesor, afinado y orientación a toda la capa, incluso a los mechones ocultos.");
    shape->addWidget(copy);
    connect(copy, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "strands.profile"}, {"index", selectedLock(view.scene)}}); });
    auto *brush = new QHBoxLayout;
    grid->addLayout(brush, grid->rowCount(), 0, 1, 3);
    auto *comb = new QCheckBox("Peine");
    comb->setObjectName("combHair");
    comb->setChecked(view.combHair);
    brush->addWidget(comb);
    auto *radius = new QSpinBox;
    radius->setRange(1, 160);
    radius->setPrefix("Radio  ");
    radius->setValue(view.combRadius);
    radius->setEnabled(view.combHair);
    brush->addWidget(radius, 1);
    connect(comb, &QCheckBox::toggled, this, [this, radius](bool active) {
        view.combHair = active;
        radius->setEnabled(active);
        if (active)
            show->setChecked(true);
    });
    connect(radius, &QSpinBox::valueChanged, this, [this](int n) { view.combRadius = n; });
    auto *actions = new QHBoxLayout;
    grid->addLayout(actions, grid->rowCount(), 0, 1, 3);
    for (QString name : {"duplicate", "mirror", "remove"}) {
        auto *b = new QPushButton(name == "duplicate" ? "Duplicar"
                                  : name == "mirror"  ? "Reflejar"
                                                      : "Quitar");
        b->setObjectName(name);
        actions->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, name] {
            view.showGuide = true;
            dispatch({{"command", "strands." + name}, {"index", selectedLock(view.scene)}});
        });
    }
    auto *help = new QLabel("Arrastra un punto. El peine mueve las guías cercanas de la capa y fija las "
                            "raíces. Esc cancela.");
    help->setWordWrap(true);
    help->setObjectName("sub");
    guides->addWidget(help);
    guides->addLayout(layers);
    auto *clear = new QPushButton("Quitar peinado");
    last->addWidget(clear);
    clear->setObjectName("clearHair");
    connect(clear, &QPushButton::clicked, this, [this] { dispatch({{"command", "strands.clear"}}); });
    layout->addStretch();
    sync();
}
void StrandPanel::sync() {
    const auto &s = view.scene;
    const auto &h = s.anatomy.hair;
    bool empty = s.meshes.empty(), ready = nativeBody(s) && currentMaster(s);
    bool active = ready && !h.locks.empty();
    profile->setVisible(empty);
    preview->setVisible(active);
    create->setVisible(empty || ready);
    status->setVisible(!active);
    status->setText(
        empty ? "Elige una base para la melena hasta los hombros."
        : ready
            ? "Añade cabello al cuerpo actual."
            : "Se necesita una base nativa de Anatomy. Si modificaste la geometría, deshaz la edición.");
    tools->setVisible(active);
    findChild<QPushButton *>("clearHair")->setVisible(active);
    create->setText(active ? "Reemplazar" : "Crear melena viva");
    create->setToolTip(active ? "Cambia todo el peinado por una melena viva nueva" : "");
    if (!active)
        return;
    solo->setChecked(view.hairOnly);
    xray->setEnabled(!view.hairOnly);
    xray->setCurrentIndex(xray->findData(view.hairXray));
    opacity->setEnabled(!view.hairOnly && view.hairXray != "off");
    opacity->setValue(view.xrayOpacity);
    opacityValue->setText(QString::number(view.xrayOpacity) + " %");
    show->setChecked(view.showGuide);
    color->setIcon(QIcon(colorChip(h.color)));
    while (lock->count() > h.locks.size())
        lock->removeItem(lock->count() - 1);
    for (int i = 0; i < h.locks.size(); ++i) {
        auto level = h.locks.at(i).layer;
        QString group = level == innerLayer        ? "Interior"
                        : level == transitionLayer ? "Transición"
                        : level                    ? QString("Capa %1").arg(level)
                                                   : QString("Base");
        auto label = group + QString("  ·  %1 / %2").arg(i + 1).arg(h.locks.size());
        if (i == lock->count())
            lock->addItem(label);
        else if (lock->itemText(i) != label)
            lock->setItemText(i, label);
    }
    int id = selectedLock(s);
    lock->setCurrentIndex(id);
    part->setVisible(id >= 0);
    protect->setVisible(id >= 0);
    protect->setChecked(id >= 0 && h.locks[id].protectedRoot);
    auto set = [this](QString key, int n) {
        auto row = controls[key];
        QSignalBlocker block(row.slider);
        row.slider->setValue(n);
        row.label->setNum(n);
    };
    set("length", h.length);
    set("volume", h.volume);
    set("wave", h.wave);
    set("frontVolume", h.frontVolume);
    set("crownVolume", h.crownVolume);
    set("backVolume", h.backVolume);
    set("napeVolume", h.napeVolume);
    set("sideVolume", h.sideVolume);
    if (id >= 0) {
        auto &g = h.locks[id];
        set("width", g.width);
        set("twist", g.twist);
        set("shade", g.shade);
        set("thickness", g.thickness);
        set("taper", g.taper);
        set("follow", g.follow);
    }
}
} // namespace deylam
