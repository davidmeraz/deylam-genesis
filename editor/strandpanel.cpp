#include "strandpanel.h"
#include "identity.h"
#include "strands.h"
#include <QtWidgets>
namespace deylam {
StrandPanel::StrandPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("strandPanel");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);
    status = new QLabel;
    status->setWordWrap(true);
    layout->addWidget(status);
    profile = new QComboBox;
    profile->addItem("Masculino", "male");
    profile->addItem("Femenino", "female");
    layout->addWidget(profile);
    auto *preset = new QHBoxLayout;
    layout->addLayout(preset);
    style = new QComboBox;
    style->addItem("Corto", "short");
    style->addItem("Melena", "bob");
    style->addItem("Largo", "long");
    preset->addWidget(style, 1);
    create = new QPushButton;
    preset->addWidget(create);
    connect(create, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "strands.create"},
                  {"profile", profile->currentData().toString()},
                  {"style", style->currentData().toString()}});
    });
    auto *load = new QPushButton("Referencia 2 × 2…");
    layout->addWidget(load);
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
    solo = new QCheckBox("Solo cabello");
    solo->setObjectName("hairOnly");
    solo->setToolTip(
        "Oculta al personaje solo en Cabello. Conserva el casquete y los mechones visibles.");
    box->addWidget(solo);
    connect(solo, &QCheckBox::clicked, this, [this](bool on) {
        view.hairOnly = on;
        view.changed();
    });
    auto *views = new QHBoxLayout;
    box->addLayout(views);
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
    box->addLayout(opts);
    color = new QPushButton("Color");
    opts->addWidget(color);
    connect(color, &QPushButton::clicked, this, [this] {
        auto c = QColorDialog::getColor(view.scene.anatomy.hair.color, this, "Color del cabello");
        if (c.isValid())
            dispatch({{"command", "strands.set"}, {"values", J{{"color", c.name()}}}});
    });
    show = new QCheckBox("Ver guía");
    opts->addWidget(show);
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
        grid->addWidget(new QLabel(label), row, 0);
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
    box->addLayout(global);
    add(global, "length", "Longitud", 65, 145, false);
    add(global, "volume", "Volumen", 65, 145, false);
    add(global, "wave", "Ondulación", 0, 100, false);
    auto *zones = new QGroupBox("Volumen por zonas · %");
    zones->setToolTip("100 conserva la forma original. Las raíces quedan fijas y el ajuste se "
                      "atenúa cerca del casquete.");
    box->addWidget(zones);
    auto *region = new QGridLayout(zones);
    add(region, "crownVolume", "Coronilla", 75, 125, false);
    add(region, "backVolume", "Posterior", 75, 125, false);
    add(region, "napeVolume", "Nuca", 75, 125, false);
    add(region, "sideVolume", "Laterales", 75, 125, false);
    auto *reset = new QPushButton("Restablecer zonas");
    reset->setObjectName("resetHairZones");
    region->addWidget(reset, region->rowCount(), 0, 1, 3);
    connect(reset, &QPushButton::clicked, this, [this] {
        dispatch(
            {{"command", "strands.set"},
             {"values",
              J{{"crownVolume", 100}, {"backVolume", 100}, {"napeVolume", 100}, {"sideVolume", 100}}}});
    });
    auto *layers = new QHBoxLayout;
    box->addLayout(layers);
    auto *amount = new QSpinBox;
    amount->setRange(1, 32);
    amount->setValue(16);
    amount->setSuffix(" mechones");
    layers->addWidget(amount);
    auto *layer = new QPushButton("+ Capa");
    layer->setObjectName("addLayer");
    layers->addWidget(layer);
    connect(layer, &QPushButton::clicked, this,
            [this, amount] { dispatch({{"command", "strands.layer"}, {"count", amount->value()}}); });
    auto *row = new QHBoxLayout;
    box->addLayout(row);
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
    part = new QWidget;
    box->addWidget(part);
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
    box->addWidget(help);
    auto *clear = new QPushButton("Quitar peinado");
    box->addWidget(clear);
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
    style->setVisible(empty || ready);
    create->setVisible(empty || ready);
    status->setVisible(!active);
    status->setText(
        empty ? "Elige una base y un peinado."
        : ready
            ? "Añade cabello al cuerpo actual."
            : "Se necesita una base nativa de Anatomy. Si modificaste la geometría, deshaz la edición.");
    tools->setVisible(active);
    create->setText(active ? "Reemplazar" : "Crear cabello");
    if (!active)
        return;
    style->setCurrentIndex(style->findData(h.style));
    solo->setChecked(view.hairOnly);
    show->setChecked(view.showGuide);
    QPixmap swatch(18, 14);
    swatch.fill(h.color);
    color->setIcon(QIcon(swatch));
    while (lock->count() > h.locks.size())
        lock->removeItem(lock->count() - 1);
    for (int i = 0; i < h.locks.size(); ++i) {
        auto level = h.locks.at(i).layer;
        auto label = (level ? QString("Capa %1").arg(level) : QString("Base")) +
                     QString("  ·  %1 / %2").arg(i + 1).arg(h.locks.size());
        if (i == lock->count())
            lock->addItem(label);
        else if (lock->itemText(i) != label)
            lock->setItemText(i, label);
    }
    int id = selectedLock(s);
    lock->setCurrentIndex(id);
    part->setVisible(id >= 0);
    auto set = [this](QString key, int n) {
        auto row = controls[key];
        QSignalBlocker block(row.slider);
        row.slider->setValue(n);
        row.label->setNum(n);
    };
    set("length", h.length);
    set("volume", h.volume);
    set("wave", h.wave);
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
