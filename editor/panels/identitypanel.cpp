#include "panels/identitypanel.h"
#include "references/cutout.h"
#include "references/referenceplate.h"
#include "appearance/identity.h"
#include "ui/section.h"
#include <QtWidgets>
namespace deylam {
PortraitReferences::PortraitReferences(View &v, std::function<bool(J)> dispatch, Kind which, std::function<void()> table)
    : view(v), kind(which), enabled(which == Garment ? v.garmentOverlay : which == Hair ? v.hairOverlay : v.faceOverlay),
      alpha(which == Garment ? v.garmentOpacity : which == Hair ? v.hairOpacity : v.faceOpacity) {
    setObjectName("handGuide");
    const bool hair = kind == Hair;
    selected = kind == Garment ? "full" : kind == Expression ? "neutral" : "front";
    auto *layout = new QVBoxLayout(this);
    auto *views = new QGridLayout;
    layout->addLayout(views);
    const auto keys =
        hair              ? QStringList{"front", "side", "back", "top"}
        : kind == Garment ? QStringList{"full", "clothes", "cape", "belt", "boots"}
        : kind == Expression ? QStringList{"neutral", "happy", "angry", "sad", "surprised", "closed"}
                          : QStringList{"front", "side", "sideRight", "top"};
    const auto names = hair                 ? QStringList{"Frente", "Perfil izq.", "Espalda", "Arriba"}
                       : kind == Garment    ? QStringList{"Conjunto", "Ropa", "Capa", "Cinturón", "Botas"}
                       : kind == Expression ? QStringList{"Neutral", "Alegre", "Enojo", "Triste", "Sorpresa", "Cerrados"}
                                            : QStringList{"Frente", "Perfil izq.", "Perfil der.", "Arriba"};
    const int across = kind == Expression || kind == Garment ? 3 : 2;
    for (int i = 0; i < keys.size(); ++i) {
        const auto key = keys[i];
        auto *button = new QPushButton(names[i]);
        button->setObjectName(kind == Garment ? "wear_" + key : name(key));
        button->setCheckable(true);
        button->setIconSize({32, 36});
        button->setMinimumHeight(48);
        buttons.insert(key, button);
        views->addWidget(button, i / across, i % across);
        connect(button, &QPushButton::clicked, this, [this, dispatch, key, hair] {
            if (kind == Garment) {
                // Another garment, seen from the same side when it has a drawing there.
                const auto side = view.scene.cam.side;
                view.garmentShown = key;
                if (dispatch({{"command", "atelier.frame"}, {"region", key == "belt" ? "waist" : key == "boots" ? "boots" : "full"}}) &&
                    side != "front" && view.scene.refs.contains(View::garmentKey(key, side)))
                    dispatch({{"command", "camera.set"}, {"view", side}});
                return sync();
            }
            if (kind == Expression)
                view.expressionShown = key;
            dispatch({{"command", hair ? "strands.frame" : "identity.frame"}, {"view", kind == Expression ? QString("front") : key}});
            sync();
        });
    }
    plate = new ReferencePlate;
    plate->setMinimumSize(280, 150);
    plate->notice = "Sin dibujo. Puedes hacerlo en la mesa de referencias.";
    layout->addWidget(plate, 1);
    auto *row = new QHBoxLayout;
    overlay = new QCheckBox("Superponer");
    overlay->setObjectName(kind == Garment ? "garmentOverlay" : hair ? "hairOverlay" : "faceOverlay");
    row->addWidget(overlay);
    row->addWidget(new QLabel("Opacidad"));
    opacity = new QSlider(Qt::Horizontal);
    opacity->setRange(0, 100);
    opacity->setValue(alpha);
    row->addWidget(opacity, 1);
    layout->addLayout(row);
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        enabled = on;
        view.refresh(false);
        sync();
    });
    connect(opacity, &QSlider::valueChanged, this, [this](int n) {
        alpha = n;
        view.refresh(false);
    });
    if (table) {
        auto *draw = new QPushButton("Dibujar en la mesa…");
        draw->setObjectName("openTable");
        layout->addWidget(draw);
        connect(draw, &QPushButton::clicked, this, table);
    }
    if (hair) {
        auto *alignment = new QHBoxLayout;
        layout->addLayout(alignment);
        auto field = [&](QString label, int lo, int hi) {
            auto *n = new QSpinBox;
            n->setPrefix(label + " ");
            n->setSuffix("%");
            n->setRange(lo, hi);
            n->setKeyboardTracking(false);
            alignment->addWidget(n);
            return n;
        };
        hairScale = field("Escala", 50, 160);
        hairX = field("X", -50, 50);
        hairY = field("Y", -50, 50);
        hairScale->setObjectName("hairScale");
        for (auto *n : {hairScale, hairX, hairY})
            connect(n, &QSpinBox::valueChanged, this, [this, dispatch] {
                if (!dispatch({{"command", "strands.align"},
                               {"view", selected},
                               {"scale", hairScale->value()},
                               {"x", hairX->value()},
                               {"y", hairY->value()}}))
                    sync();
            });
    }
}

QString PortraitReferences::name(const QString &key) const {
    if (kind == Garment) {
        // From a side without a drawing, the front stays at hand.
        const auto &s = view.scene;
        const auto seen = View::garmentKey(key, s.cam.side);
        return s.refs.contains(seen) ? seen : View::garmentKey(key, "front");
    }
    return kind == Expression ? View::expressionKey(key) : (kind == Hair ? "hair_" : "face_") + key;
}
void PortraitReferences::sync() {
    const auto &s = view.scene;
    if (kind == Garment)
        selected = view.garmentShown;
    else if (kind == Expression)
        selected = view.expressionShown;
    else if (buttons.contains(s.cam.side))
        selected = s.cam.side;
    for (auto it = buttons.cbegin(); it != buttons.cend(); ++it) {
        auto image = s.refs.value(name(it.key())).image;
        it.value()->setEnabled(!image.isNull());
        it.value()->setChecked(selected == it.key());
        if (icons.value(it.key()) != image.cacheKey()) {
            it.value()->setIcon(QPixmap::fromImage(figureOnly(image)));
            icons[it.key()] = image.cacheKey();
        }
        if (it.key() == selected) {
            plate->image = figureOnly(image);
            plate->update();
        }
    }
    overlay->setChecked(enabled);
    opacity->setEnabled(enabled);
    opacity->setValue(alpha);
    if (hairScale) {
        auto r = s.refs.value(name(selected));
        QSignalBlocker a(hairScale), b(hairX), c(hairY);
        for (auto *n : {hairScale, hairX, hairY})
            n->setEnabled(enabled && s.cam.side == selected && !r.image.isNull());
        hairScale->setValue(qRound(100 * r.scale));
        hairX->setValue(qRound(100 * r.x));
        hairY->setValue(qRound(100 * r.y));
    }
}

IdentityPanel::IdentityPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    auto *layout = new QVBoxLayout(this);
    setObjectName("identityPanel");
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(8);
    status = new QLabel;
    status->setWordWrap(true);
    layout->addWidget(status);
    start = new QWidget;
    auto *options = new QHBoxLayout(start);
    options->setContentsMargins(0, 0, 0, 0);
    for (QString profile : {"male", "female"}) {
        auto *button = new QPushButton(profile == "male" ? "Masculino" : "Femenino");
        options->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, profile] { dispatch({{"command", "identity.create"}, {"profile", profile}}); });
    }
    layout->addWidget(start);
    create = new QPushButton("Crear rostro");
    create->setProperty("primary", true);
    layout->addWidget(create);
    connect(create, &QPushButton::clicked, this, [this] { dispatch({{"command", "identity.create"}}); });
    tools = new QWidget;
    layout->addWidget(tools);
    auto *box = new QVBoxLayout(tools);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(8);
    auto *camera = new QHBoxLayout;
    box->addLayout(camera);
    for (QString name : {"Retrato", "¾", "Cuerpo"}) {
        auto *button = new QPushButton(name);
        camera->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, name] {
            if (name == "Cuerpo")
                dispatch({{"command", "camera.frame"}});
            else if (dispatch({{"command", "identity.frame"}}) && name == "¾")
                dispatch({{"command", "camera.set"}, {"view", "orbit"}});
        });
    }
    hideHair = new QCheckBox("Ocultar cabello en el visor");
    hideHair->setObjectName("hideHair");
    box->addWidget(hideHair);
    connect(hideHair, &QCheckBox::toggled, this, [this](bool hidden) {
        view.hideHair = hidden;
        view.refresh();
    });
    auto group = [] {
        auto *page = new QWidget;
        auto *column = new QVBoxLayout(page);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(4);
        return page;
    };
    box->addWidget(expression = group());
    box->addWidget(shape = group());
    auto section = [](QWidget *page, const QString &name, const QString &title, bool open = true) {
        auto *block = new Section("face" + name, title, open);
        page->layout()->addWidget(block);
        return block;
    };
    auto rows = [](Section *block) {
        auto *grid = new QGridLayout;
        block->content->addLayout(grid);
        grid->setVerticalSpacing(4);
        grid->setColumnStretch(1, 1);
        return grid;
    };
    auto *poses = rows(section(expression, "Expression", "Expresión"));
    auto *colorSection = section(shape, "Colors", "Colores");
    auto *swatches = new QHBoxLayout;
    colorSection->content->addLayout(swatches);
    for (QString key : {"skinColor", "irisColor", "inkColor"}) {
        auto *b = new QPushButton(key == "skinColor" ? "Piel" : key == "irisColor" ? "Iris" : "Trazo");
        b->setIconSize({26, 16});
        swatches->addWidget(b);
        colors.insert(key, b);
        connect(b, &QPushButton::clicked, this, [this, key, b] {
            auto color = QColorDialog::getColor(QColor(view.scene.anatomy.identity[key].toString()),
                                                this, b->text());
            if (color.isValid())
                dispatch({{"command", "identity.set"}, {"values", J{{key, color.name()}}}});
        });
    }
    auto *features = rows(section(shape, "Features", "Rasgos"));
    auto *eyes = rows(section(shape, "Eyes", "Ojos"));
    auto *lids = rows(section(shape, "Lids", "Párpados", false));
    auto *bone = rows(section(shape, "Profile", "Mandíbula y mentón", false));
    auto *cranium = rows(skull = section(shape, "Skull", "Cráneo", false));
    auto *ears = rows(section(shape, "Ears", "Orejas", false));
    auto *model = section(shape, "Model", "Malla y comparación", false);
    auto *headRow = new QHBoxLayout;
    model->content->addLayout(headRow);
    auto sheet = new QPushButton("Lámina 2×2…");
    sheet->setToolTip("Sin cabello. Arriba, frente y espalda. Abajo, perfil y vista superior.");
    study = new QPushButton("Comparar cráneo");
    study->setObjectName("compareHead");
    headRow->addWidget(sheet);
    headRow->addWidget(study);
    useSculptedHead = new QCheckBox("Usar malla de Cabeza y cuello");
    useSculptedHead->setObjectName("useSculptedHead");
    useSculptedHead->setToolTip("Adapta los rasgos a la escultura. Edita el perfil en Cabeza y cuello.");
    model->content->addWidget(useSculptedHead);
    connect(useSculptedHead, &QCheckBox::clicked, this, [this](bool enabled) {
        if (!dispatch({{"command", "identity.set"}, {"values", J{{"useSculptedHead", enabled}}}}))
            sync();
    });
    connect(study, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "intelligence.compare"}, {"head", true}}); });
    connect(sheet, &QPushButton::clicked, this, [this] {
        auto path =
            QFileDialog::getOpenFileName(this, "Lámina sin cabello · frente, espalda, perfil y arriba",
                                         {}, "Imagen (*.png *.jpg *.jpeg)");
        if (!path.isEmpty() && dispatch({{"command", "intelligence.headSheet"}, {"path", path}}))
            dispatch({{"command", "intelligence.compare"}, {"head", true}});
    });
    auto *choices = new QGridLayout;
    choices->setSpacing(4);
    poses->addLayout(choices, 0, 0, 1, 3);
    int index = 0;
    for (QString name : {"neutral", "happy", "angry", "sad", "surprised", "closed"}) {
        auto *b = new QPushButton(
            QStringList{"Neutral", "Alegre", "Enojo", "Triste", "Sorpresa", "Cerrados"}[index]);
        b->setObjectName(name);
        choices->addWidget(b, index / 3, index % 3);
        index++;
        connect(b, &QPushButton::clicked, this,
                [this, name] {
                    view.expressionShown = name;
                    dispatch({{"command", "identity.expression"}, {"name", name}});
                });
    }
    for (auto t : traits) {
        QString key = t.key;
        auto *g = key.startsWith("ear")                                                      ? ears
                  : key == "anime" || key == "angular"                                       ? features
                  : cranialTrait(key)                                                        ? cranium
                  : key.endsWith("Lid") || key == "lash"                                     ? lids
                  : key.startsWith("eye")                                                    ? eyes
                  : refinementTrait(key)                                                     ? bone
                  : QStringList{"jaw", "nose", "mouth"}.contains(key)                        ? features
                  : QStringList{"width", "spacing", "iris", "opening", "tilt"}.contains(key) ? eyes
                                                                                             : poses;
        auto *slider = new QSlider(Qt::Horizontal);
        sliders[t.key] = slider;
        slider->setObjectName(t.key);
        slider->setMinimumWidth(52);
        slider->setRange(t.min, t.max);
        auto *field = new QSpinBox;
        field->setRange(t.min, t.max);
        field->setFixedWidth(52);
        field->setAlignment(Qt::AlignCenter);
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        int row = g->rowCount();
        g->addWidget(rowLabel(t.label), row, 0);
        g->addWidget(slider, row, 1);
        g->addWidget(field, row, 2);
        connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, t, slider, field](int value) {
            field->setValue(value);
            J cmd{{"command", "identity.set"}, {"values", J{{t.key, value}}}};
            if (!slider->isSliderDown()) {
                dispatch(cmd);
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(slider, &QSlider::sliderReleased, this, [this, t] {
            if (before.anatomy.identity != view.scene.anatomy.identity)
                view.commit(before, QString("Rostro · %1").arg(t.label));
            before = {};
        });
        connect(field, &QSpinBox::editingFinished, this,
                [field, slider] { slider->setValue(field->value()); });
        fields[t.key] = field;
    }
    auto *reset = new QPushButton("Restablecer rostro");
    box->addWidget(reset);
    connect(reset, &QPushButton::clicked, this, [this] { dispatch({{"command", "identity.reset"}}); });
    auto *remove = new QPushButton("Quitar el rostro");
    remove->setObjectName("removeFace");
    remove->setToolTip("Deja la cabeza lisa para empezar otro rostro. Se puede deshacer.");
    box->addWidget(remove);
    connect(remove, &QPushButton::clicked, this, [this] { dispatch({{"command", "identity.clear"}}); });
    layout->addStretch();
    focusTraits(false);
    sync();
}
void IdentityPanel::focusTraits(bool on) {
    expression->setVisible(on);
    shape->setVisible(!on);
}
void IdentityPanel::sync() {
    const auto &s = view.scene;
    const auto &p = s.anatomy.identity;
    bool native = nativeBody(s) && currentMaster(s);
    QSignalBlocker blockHair(hideHair);
    hideHair->setChecked(view.hideHair);
    hideHair->setEnabled(!s.anatomy.hair.locks.empty());
    study->setEnabled(s.refs.contains("head_front"));
    start->setVisible(s.meshes.empty());
    create->setVisible(native && p.isEmpty());
    tools->setVisible(native && !p.isEmpty());
    status->setVisible(!native || p.isEmpty());
    if (s.meshes.empty())
        status->setText("Elige un cuerpo con rostro editable.");
    else if (!native)
        status->setText(
            nativeBody(s)
                ? "La geometría cambió. Deshaz la edición para recuperar los controles."
                : "El rostro necesita un cuerpo nativo. Crea uno en Cuerpo con un proyecto nuevo.");
    else if (p.isEmpty())
        status->setText("Este cuerpo todavía no tiene rostro. Créalo y dale forma sobre tus referencias.");
    if (!native || p.isEmpty())
        return;
    const bool linked = p.value("useSculptedHead").toBool();
    useSculptedHead->setChecked(linked);
    skull->setNote(linked ? "Sigue la malla" : "");
    for (auto t : traits) {
        auto *slider = sliders[t.key];
        const auto key = QString::fromLatin1(t.key);
        const bool shape = (cranialTrait(key) && !key.startsWith("ear")) || key.startsWith("jaw") ||
                           key.startsWith("chin") || key == "cheeks" || key == "nose";
        slider->setEnabled(!linked || !shape);
        fields[t.key]->setEnabled(!linked || !shape);
        QSignalBlocker block(slider);
        slider->setValue(p[t.key].toInt());
        fields[t.key]->setValue(slider->value());
    }
    for (auto it = colors.begin(); it != colors.end(); ++it) {
        it.value()->setIcon(QIcon(colorChip(QColor(p[it.key()].toString()))));
    }
}
} // namespace deylam
