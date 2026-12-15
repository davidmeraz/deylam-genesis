#include "atelierpanel.h"
#include "atelier.h"
#include "identity.h"
#include <QtWidgets>
namespace deylam {
AtelierPanel::AtelierPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("atelier");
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
    style->addItem("Astral", "astral");
    style->addItem("Explorador", "ranger");
    style->addItem("Academia", "academy");
    preset->addWidget(style, 1);
    create = new QPushButton;
    preset->addWidget(create);
    connect(create, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "atelier.create"},
                  {"profile", profile->currentData().toString()},
                  {"style", style->currentData().toString()}});
    });
    tools = new QWidget;
    layout->addWidget(tools);
    auto *box = new QVBoxLayout(tools);
    box->setContentsMargins(0, 0, 0, 0);
    auto *frames = new QHBoxLayout;
    box->addLayout(frames);
    for (QString key : {"full", "bust", "waist", "boots"}) {
        auto *btn = new QPushButton(key == "full"    ? "Todo"
                                    : key == "bust"  ? "Pecho"
                                    : key == "waist" ? "Cintura"
                                                     : "Botas");
        frames->addWidget(btn);
        connect(btn, &QPushButton::clicked, this,
                [this, key] { dispatch({{"command", "atelier.frame"}, {"region", key}}); });
    }
    auto *tabs = new QTabWidget;
    box->addWidget(tabs);
    auto tab = [&](QString name) {
        auto *page = new QWidget;
        page->setObjectName("clothTab");
        tabs->addTab(page, name);
        auto *grid = new QGridLayout(page);
        grid->setContentsMargins(4, 8, 4, 8);
        grid->setColumnStretch(1, 1);
        grid->setAlignment(Qt::AlignTop);
        return grid;
    };
    auto *cut = tab("Corte"), *piecesTab = tab("Piezas"), *palette = tab("Color");
    int row = 0;
    for (auto c : tailoring) {
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(c.min, c.max);
        slider->setMinimumWidth(48);
        slider->setObjectName(c.key);
        auto *spin = new QSpinBox;
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setFixedWidth(47);
        spin->setAlignment(Qt::AlignCenter);
        spin->setRange(c.min, c.max);
        cut->addWidget(new QLabel(c.label), row, 0);
        cut->addWidget(slider, row, 1);
        cut->addWidget(spin, row++, 2);
        rows[c.key] = {slider, spin};
        connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, c, slider, spin](int n) {
            spin->setValue(n);
            J cmd{{"command", "atelier.set"}, {"values", J{{c.key, n}}}};
            if (!slider->isSliderDown()) {
                if (!dispatch(cmd))
                    sync();
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(slider, &QSlider::sliderReleased, this, [this, c] {
            if (before.anatomy.outfit != view.scene.anatomy.outfit)
                view.commit(before, QString("Vestuario · %1").arg(c.label));
            else
                sync();
            before = {};
        });
        connect(spin, &QSpinBox::editingFinished, this,
                [spin, slider] { slider->setValue(spin->value()); });
    }
    const QStringList labels{"Faldón", "Cuello y hombros", "Cinturón", "Brazales", "Botas", "Broche"};
    row = 0;
    for (QString key : pieces) {
        auto *check = new QCheckBox(labels[row]);
        check->setObjectName(key);
        items[key] = check;
        piecesTab->addWidget(check, row++, 0, 1, 2);
        connect(check, &QCheckBox::clicked, this, [this, key](bool on) {
            if (!dispatch({{"command", "atelier.set"}, {"values", J{{key, on}}}}))
                sync();
        });
    }
    const QStringList names{"Tela", "Forro", "Cuero", "Metal", "Piedra"};
    row = 0;
    for (QString key : dyes) {
        auto *button = new QPushButton;
        palette->addWidget(new QLabel(names[row]), row, 0);
        palette->addWidget(button, row++, 1);
        colors[key] = button;
        connect(button, &QPushButton::clicked, this, [this, key] {
            QColor c = QColorDialog::getColor(QColor(view.scene.anatomy.outfit[key].toString()), this,
                                              "Elegir color");
            if (c.isValid())
                dispatch({{"command", "atelier.set"}, {"values", J{{key, c.name()}}}});
        });
    }
    auto *options = new QHBoxLayout;
    box->addLayout(options);
    for (QString action : {"reset", "clear"}) {
        auto *b = new QPushButton(action == "reset" ? "Restablecer" : "Quitar conjunto");
        options->addWidget(b);
        connect(b, &QPushButton::clicked, this,
                [this, action] { dispatch({{"command", "atelier." + action}}); });
    }
    layout->addStretch();
    sync();
}
void AtelierPanel::sync() {
    const Scene &s = view.scene;
    const J &p = s.anatomy.outfit;
    bool empty = s.meshes.empty(), ready = nativeBody(s) && currentMaster(s),
         active = ready && !p.isEmpty();
    profile->setVisible(empty);
    style->setVisible(ready || empty);
    create->setVisible(ready || empty);
    create->setText(active ? "Reemplazar" : "Vestir");
    tools->setVisible(active);
    status->setVisible(!active);
    status->setText(empty   ? "Elige un cuerpo y un conjunto."
                    : ready ? "Elige un conjunto para este personaje."
                            : "Usa un cuerpo nativo de Anatomy. Si editaste la malla, deshaz el cambio "
                              "para recuperar los controles.");
    if (!active)
        return;
    style->setCurrentIndex(style->findData(p["style"].toString()));
    for (auto c : tailoring) {
        auto row = rows[c.key];
        QSignalBlocker block(row.slider);
        row.field->setValue(p[c.key].toInt());
        row.slider->setValue(row.field->value());
        bool enable = QString(c.key) == "jewel"                                 ? p["brooch"].toBool()
                      : QStringList{"length", "folds", "flare"}.contains(c.key) ? p["coat"].toBool()
                                                                                : true;
        row.slider->setEnabled(enable);
        row.field->setEnabled(enable);
    }
    for (QString key : pieces)
        items[key]->setChecked(p[key].toBool());
    for (QString key : dyes) {
        QColor c(p[key].toString());
        QPixmap swatch(29, 15);
        swatch.fill(c);
        colors[key]->setIcon(QIcon(swatch));
        colors[key]->setIconSize(swatch.size());
        colors[key]->setText(c.name().toUpper());
    }
}
} // namespace deylam
