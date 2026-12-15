#include "identity.h"
#include "celestialpanel.h"
#include "celestial.h"
#include <QtWidgets>
namespace deylam {
static J change(QString key, QJsonValue value, bool local = false) {
    return {{"command", local ? "celestial.material" : "celestial.set"}, {"values", J{{key, value}}}};
}
CelestialPanel::CelestialPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("celestial");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    auto check = [&](QString key, QString label, bool local = false) {
        auto *box = new QCheckBox(label);
        box->setObjectName(key);
        connect(box, &QCheckBox::clicked, this,
                [=, this](bool on) { dispatch(change(key, on, local)); });
        updates.append([=](const J &p, const J &m) { box->setChecked((local ? m : p)[key].toBool()); });
        return box;
    };
    layout->addWidget(check("enabled", "Sombreado anime"));
    auto *presets = new QHBoxLayout;
    layout->addLayout(presets);
    for (QString key : {"studio", "sunset", "moon"}) {
        auto *btn = new QPushButton(key == "studio" ? "Estudio" : key == "sunset" ? "Ocaso" : "Luna");
        btn->setObjectName(key);
        presets->addWidget(btn);
        connect(btn, &QPushButton::clicked, this,
                [this, key] { dispatch({{"command", "celestial.apply"}, {"preset", key}}); });
    }
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    auto tab = [&](QString name) {
        auto *page = new QWidget;
        page->setObjectName("lightTab");
        tabs->addTab(page, name);
        auto *g = new QGridLayout(page);
        g->setContentsMargins(4, 8, 4, 6);
        g->setColumnStretch(1, 1);
        g->setAlignment(Qt::AlignTop);
        return g;
    };
    auto *light = tab("Luz"), *style = tab("Estilo"), *mat = tab("Material");
    auto slider = [&](QGridLayout *grid, QString key, QString label, int min = 0, int max = 100) {
        bool local = grid == mat;
        auto *s = new QSlider(Qt::Horizontal);
        s->setObjectName(key);
        s->setRange(min, max);
        auto *spin = new QSpinBox;
        spin->setRange(min, max);
        spin->setButtonSymbols(QSpinBox::NoButtons);
        spin->setFixedWidth(43);
        spin->setAlignment(Qt::AlignCenter);
        int r = grid->rowCount();
        grid->addWidget(new QLabel(label), r, 0);
        grid->addWidget(s, r, 1);
        grid->addWidget(spin, r, 2);
        connect(spin, &QSpinBox::editingFinished, this, [=] { s->setValue(spin->value()); });
        connect(s, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(s, &QSlider::valueChanged, this, [=, this](int value) {
            spin->setValue(value);
            auto cmd = change(key, value, local);
            if (!s->isSliderDown()) {
                if (!dispatch(cmd))
                    sync();
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh(local);
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(s, &QSlider::sliderReleased, this, [this, label] {
            if (before.materials != view.scene.materials || before.celestial != view.scene.celestial)
                view.commit(before, "Celestial · " + label);
            else
                sync();
            before = {};
        });
        updates.append([=](const J &p, const J &m) {
            QSignalBlocker block(s);
            s->setValue((local ? m : p)[key].toInt());
            spin->setValue(s->value());
        });
    };
    auto color = [&](QGridLayout *grid, QString key, QString label) {
        auto *btn = new QPushButton;
        bool local = grid == mat;
        int r = grid->rowCount();
        grid->addWidget(new QLabel(label), r, 0);
        grid->addWidget(btn, r, 1, 1, 2);
        connect(btn, &QPushButton::clicked, this, [=, this] {
            auto chosen = QColorDialog::getColor(QColor(btn->text()), this, label);
            if (chosen.isValid())
                dispatch(change(key, chosen.name(), local));
        });
        updates.append([=](const J &p, const J &m) {
            QColor c((local ? m : p)[key].toString("#ffffff"));
            btn->setText(c.name());
            btn->setStyleSheet(QString("background:%1;color:%2;")
                                   .arg(c.name(), qGray(c.rgb()) < 135 ? "white" : "#171320"));
        });
    };
    slider(light, "azimuth", "Giro (°)", -180, 180);
    slider(light, "elevation", "Altura (°)", -90, 90);
    slider(light, "threshold", "Umbral", -100, 100);
    slider(light, "softness", "Suavidad");
    slider(light, "shadow", "Sombra");
    color(light, "light", "Luz");
    color(light, "shade", "Sombra");
    slider(style, "rim", "Contraluz");
    slider(style, "gloss", "Reflejos");
    slider(style, "width", "Trazo ×0,1 px", 0, 40);
    color(style, "ink", "Tinta");
    color(style, "background", "Fondo");
    style->addWidget(check("clean", "Ocultar guías y referencias"), style->rowCount(), 0, 1, 3);
    auto *name = new QLabel;
    name->setWordWrap(true);
    mat->addWidget(name, 0, 0, 1, 3);
    auto *role = new QComboBox;
    role->setObjectName("role");
    role->addItems({"Tela", "Piel", "Cabello", "Metal", "Gema", "Cuero", "Ojo", "Dibujo"});
    mat->addWidget(role, 1, 0, 1, 3);
    connect(role, &QComboBox::activated, this,
            [this](int i) { dispatch(change("role", finishes.at(i), true)); });
    color(mat, "color", "Base");
    slider(mat, "shine", "Brillo");
    slider(mat, "emission", "Emisión");
    mat->addWidget(check("outline", "Dibujar contorno", true), mat->rowCount(), 0, 1, 3);
    auto *reset = new QPushButton("Restaurar material");
    mat->addWidget(reset, mat->rowCount(), 0, 1, 3);
    connect(reset, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "celestial.clearMaterial"}}); });
    updates.append([=, this](const J &p, const J &m) {
        tabs->setEnabled(p["enabled"].toBool());
        auto object = m.isEmpty() ? QString() : view.scene.active().name;
        name->setText(m.isEmpty() ? "Selecciona una pieza"
                                  : fontMetrics().elidedText(object, Qt::ElideMiddle, 190));
        name->setToolTip(object);
        mat->parentWidget()->setEnabled(!m.isEmpty());
        reset->setEnabled(view.scene.materials.contains(object));
        role->setCurrentIndex(finishes.indexOf(m["role"].toString()));
    });
    auto *frames = new QHBoxLayout;
    layout->addLayout(frames);
    for (QString region : {"portrait", "full"}) {
        auto *btn = new QPushButton(region == "portrait" ? "Retrato" : "Cuerpo entero");
        frames->addWidget(btn);
        connect(btn, &QPushButton::clicked, this,
                [this, region] { dispatch({{"command", "celestial.frame"}, {"region", region}}); });
        updates.append([=, this](const J &, const J &) {
            btn->setEnabled(region == "portrait" ? nativeBody(view.scene) && currentMaster(view.scene)
                                                 : !view.scene.meshes.empty());
        });
    }
    layout->addStretch();
    sync();
}
void CelestialPanel::sync() {
    auto p = lighting(view.scene);
    J m;
    if (view.scene.selection.object >= 0)
        m = surface(view.scene, view.scene.active()).settings();
    for (auto &update : std::as_const(updates))
        update(p, m);
}
} // namespace deylam
