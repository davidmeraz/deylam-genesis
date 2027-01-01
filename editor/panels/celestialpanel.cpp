#include "appearance/identity.h"
#include "panels/celestialpanel.h"
#include "appearance/celestial.h"
#include <QtWidgets>
namespace deylam {
static J change(QString key, QJsonValue value, bool local = false) {
    return {{"command", local ? "celestial.material" : "celestial.set"}, {"values", J{{key, value}}}};
}
static void editInk(View &v, QWidget *parent) {
    v.finish(false);
    const Scene old = v.scene;
    auto config = lighting(v.scene);
    const auto initialMode = config["lineMode"].toString();
    if (initialMode != "anatomy" && initialMode != "anime")
        config["lineMode"] = v.bodyMode ? "anatomy" : "anime";
    QDialog dlg(parent);
    dlg.setWindowTitle("Líneas anatómicas");
    auto *layout = new QVBoxLayout(&dlg);
    auto *mode = new QComboBox;
    mode->addItems({"Anatomía", "Anime"});
    mode->setCurrentIndex(config["lineMode"] == "anime");
    layout->addWidget(mode);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    auto page = [&](QString name) {
        auto *tab = new QWidget;
        tabs->addTab(tab, name);
        return new QFormLayout(tab);
    };
    auto *pen = page("Trazo"), *regions = page("Zonas");
    auto preview = [&](bool rebuild = false) {
        v.scene.celestial = config;
        v.refresh(rebuild);
    };
    QObject::connect(mode, &QComboBox::currentIndexChanged, &dlg, [&](int i) {
        config["lineMode"] = i ? "anime" : "anatomy";
        preview(true);
    });
    auto slider = [&](QFormLayout *form, QString key, QString label, int max = 100) {
        auto *row = new QHBoxLayout;
        auto *bar = new QSlider(Qt::Horizontal);
        bar->setObjectName(key);
        bar->setMinimumWidth(154);
        bar->setRange(0, max);
        bar->setValue(config[key].toInt());
        auto *number = new QLabel;
        number->setMinimumWidth(52);
        auto display = [=](int n) {
            number->setText(max == 40 ? QString::number(n * .1, 'f', 1) + " px"
                                      : QString::number(n) + " %");
        };
        display(bar->value());
        QObject::connect(bar, &QSlider::valueChanged, &dlg, [&, display, key](int n) {
            display(n);
            config[key] = n;
            preview();
        });
        row->addWidget(bar);
        row->addWidget(number);
        form->addRow(label, row);
    };
    auto *color = new QPushButton;
    auto updateColor = [&] {
        auto hex = config["lineColor"].toString();
        color->setText(hex);
        QPixmap sample(58, 13);
        sample.fill(QColor(hex));
        color->setIcon(sample);
        color->setIconSize(sample.size());
    };
    updateColor();
    QObject::connect(color, &QPushButton::clicked, &dlg, [&] {
        auto selected =
            QColorDialog::getColor(QColor(config["lineColor"].toString()), &dlg, "Color de línea");
        if (!selected.isValid())
            return;
        config["lineColor"] = selected.name();
        updateColor();
        preview();
    });
    pen->addRow("Color interior", color);
    slider(pen, "lineWidth", "Grosor interior", 40);
    slider(pen, "width", "Contorno anime", 40);
    slider(pen, "lineOpacity", "Opacidad");
    slider(pen, "lineSoftness", "Suavizado");
    slider(pen, "lineSensitivity", "Curvatura");
    slider(pen, "lineFade", "Atenuar a distancia");
    slider(pen, "lineAngle", "Atenuar en ángulo");
    const QStringList labels{"Mandíbula", "Cuello",  "Torso", "Brazos",
                             "Manos",     "Piernas", "Pies",  "A mano alzada"};
    for (int i = 0; i < labels.size(); ++i)
        slider(regions, lineRegions.at(i), labels.at(i));
    slider(regions, "jawShadow", "Sombra mandibular");
    auto *help = new QLabel("Ctrl + Mayús + arrastre izquierdo para dibujar sobre la piel en reposo. "
                            "Esc cancela el trazo. Los mapas de relieve y curvatura ocultan la tinta.");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto *buttons = new QDialogButtonBox;
    buttons->addButton("Aplicar", QDialogButtonBox::AcceptRole);
    buttons->addButton("Cancelar", QDialogButtonBox::RejectRole);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    dlg.adjustSize();
    dlg.move(parent->mapToGlobal(QPoint(16, 105)));
    preview(true);
    if (dlg.exec() == QDialog::Accepted) {
        if (v.scene.celestial != old.celestial)
            v.commit(old, "Líneas anatómicas");
    } else {
        v.scene.celestial = old.celestial;
        v.refresh();
    }
}

QToolButton *lineMenu(View &v, QWidget *parent, std::function<bool(J)> dispatch) {
    auto *button = new QToolButton(parent);
    button->setText("Líneas");
    button->setObjectName("lineMenu");
    button->setToolTip("Líneas anatómicas · Ctrl + Mayús + arrastre para dibujar");
    button->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(button);
    button->setMenu(menu);
    const QStringList labels{"Según el espacio", "Sólido sin tinta", "Anatomía", "Anime"};
    for (int i = 0; i < lineModes.size(); ++i) {
        const auto key = lineModes.at(i);
        auto *action = menu->addAction(labels.at(i), [&, key, dispatch] {
            if (lighting(v.scene)["lineMode"] != key)
                dispatch(change("lineMode", key));
        });
        action->setCheckable(true);
        QObject::connect(menu, &QMenu::aboutToShow, button,
                         [&, action, key] { action->setChecked(lighting(v.scene)["lineMode"] == key); });
    }
    menu->addSeparator();
    menu->addAction("Ajustar líneas…", [&v, parent] { editInk(v, parent); });
    auto *remove = menu->addAction("Borrar último trazo libre", [&v, dispatch] {
        auto paths = v.scene.celestial["lineStrokes"].toArray();
        if (paths.empty())
            return;
        paths.removeLast();
        dispatch(change("lineStrokes", paths));
    });
    QObject::connect(menu, &QMenu::aboutToShow, button, [&v, remove] {
        remove->setEnabled(!v.scene.celestial["lineStrokes"].toArray().empty());
    });
    return button;
}

CelestialPanel::CelestialPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("celestial");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);
    auto check = [&](QString key, QString label, bool local = false) {
        auto *box = new QCheckBox(label);
        box->setObjectName(key);
        connect(box, &QCheckBox::clicked, this,
                [=, this](bool on) { dispatch(change(key, on, local)); });
        updates.append([=](const J &p, const J &m) { box->setChecked((local ? m : p)[key].toBool()); });
        return box;
    };
    auto *back = new QPushButton("Volver a propiedades");
    back->setObjectName("backToPiece");
    connect(back, &QPushButton::clicked, this, [this] { view.setCelestial(false); });
    layout->addWidget(back);
    auto *enabled = check("enabled", "Sombreado anime");
    layout->addWidget(enabled);
    updates.append([this, back, enabled](const J &, const J &) {
        back->setVisible(objects);
        enabled->setText(objects ? "Activar luz y materiales" : "Sombreado anime");
    });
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
    tabs->setObjectName("surfaceTabs");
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
        auto *caption = new QLabel(label);
        grid->addWidget(caption, r, 0);
        grid->addWidget(s, r, 1);
        grid->addWidget(spin, r, 2);
        if (key == "hairInk" || key == "hairShadow" || key == "rootShadow")
            updates.append([=, this](const J &, const J &) {
                const bool visible = !view.scene.anatomy.profile.isEmpty();
                caption->setVisible(visible);
                s->setVisible(visible);
                spin->setVisible(visible);
            });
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
                view.refresh(local || key == "hairShadow" || key == "rootShadow");
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(s, &QSlider::sliderReleased, this, [this, label] {
            if (before.materials != view.scene.materials || before.celestial != view.scene.celestial)
                view.commit(before, "Luz y material · " + label);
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
    slider(light, "hairShadow", "Sombra del pelo");
    slider(light, "rootShadow", "Sombra de raíces");
    color(light, "light", "Luz");
    color(light, "shade", "Sombra");
    slider(style, "rim", "Contraluz");
    slider(style, "gloss", "Reflejos");
    slider(style, "hairInk", "Trazo del pelo");
    slider(style, "clothFolds", "Pliegues de tela");
    slider(style, "width", "Trazo ×0,1 px", 0, 40);
    color(style, "ink", "Tinta");
    color(style, "clothShade", "Sombra de tela");
    color(style, "background", "Fondo");
    style->addWidget(check("clean", "Ocultar guías y referencias"), style->rowCount(), 0, 1, 3);
    auto *name = new QLabel;
    name->setWordWrap(true);
    mat->addWidget(name, 0, 0, 1, 3);
    auto *role = new QComboBox;
    role->setObjectName("role");
    role->addItems(finishLabels.first(glassRole));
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
        if (view.scene.anatomy.profile.isEmpty() && role->count() == glassRole)
            role->addItems(finishLabels.mid(glassRole));
        else if (!view.scene.anatomy.profile.isEmpty())
            while (role->count() > glassRole)
                role->removeItem(role->count() - 1);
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
            const bool object = objects || (view.scene.anatomy.profile.isEmpty() && !view.scene.meshes.empty());
            if (region == "portrait")
                btn->setVisible(!object);
            else
                btn->setText(object ? "Encuadrar objeto" : "Cuerpo entero");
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
