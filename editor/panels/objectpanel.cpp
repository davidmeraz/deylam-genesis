#include "panels/objectpanel.h"
#include "appearance/celestial.h"
#include "panels/celestialpanel.h"
#include "modeling/potion.h"
#include "ui/section.h"
#include "ui/symbol.h"
#include <QtWidgets>

namespace deylam {
namespace {
// Small, scalable previews. The same lighting on each solid makes its faces easy to read.
QIcon thumbnail(const QString &shape) {
    static const QHash<QString, QString> solids{
        {"cube", R"svg(<path fill="#b5ece4" d="M7 16L32 5 57 16 32 28Z"/>
            <path fill="url(#light)" d="M7 16L32 28V58L7 46Z"/>
            <path fill="url(#shade)" d="M32 28L57 16V46L32 58Z"/>
            <path stroke="#d8fff4" fill="none" d="M7 16L32 28 57 16M32 28V58"/>)svg"},
        {"sphere", R"svg(<circle cx="32" cy="31" r="26" fill="url(#orb)"/>)svg"},
        {"cylinder", R"svg(<path fill="url(#tube)" d="M10 15H54V48C54 61 10 61 10 48Z"/>
            <ellipse cx="32" cy="15" rx="22" ry="9" fill="#a6e8d7" stroke="#d9fff5"/>)svg"},
        {"plane", R"svg(<path d="M2 30L30 15 62 29 35 47Z" fill="url(#light)" stroke="#c8f5ea"/>
            <path d="M12 25L44 41M21 20L53 35M13 36L41 20M24 41L51 24" stroke="#356975" fill="none"/>)svg"}};
    const auto svg = QString(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
      <defs>
        <linearGradient id="light" x2="0.5" y2="1"><stop stop-color="#9be6d5"/><stop offset="1" stop-color="#459a9c"/></linearGradient>
        <linearGradient id="shade" x2="0.5" y2="1"><stop stop-color="#468a92"/><stop offset="1" stop-color="#234651"/></linearGradient>
        <radialGradient id="orb" cx="0.3" cy="0.22" r="0.8"><stop stop-color="#e1fff5"/><stop offset="0.48" stop-color="#75cabe"/><stop offset="0.92" stop-color="#265465"/><stop offset="1" stop-color="#36757e"/></radialGradient>
        <linearGradient id="tube"><stop stop-color="#63b5ab"/><stop offset="0.24" stop-color="#97e1ce"/><stop offset="0.83" stop-color="#285164"/><stop offset="1" stop-color="#377981"/></linearGradient>
      </defs>%1</svg>)svg")
                         .arg(solids.value(shape));
    QPixmap pix(120, 120);
    pix.fill(Qt::transparent);
    QPainter paint(&pix);
    QSvgRenderer(svg.toUtf8()).render(&paint);
    return pix;
}

QIcon vialIcon(const PotionPreset &preset) {
    const auto svg = QString(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 84">
      <defs>
        <linearGradient id="gold">
          <stop stop-color="#a6661c"/><stop offset=".3" stop-color="#ffe6a0"/>
          <stop offset=".5" stop-color="#e69435"/><stop offset=".76" stop-color="#fff1a4"/>
          <stop offset="1" stop-color="#b96a1f"/>
        </linearGradient>
        <linearGradient id="dye">
          <stop stop-color="%1"/><stop offset=".35" stop-color="%2"/>
          <stop offset=".8" stop-color="%1"/><stop offset="1" stop-color="%3"/>
        </linearGradient>
      </defs>
      <path fill="url(#dye)" d="M16 1Q5 13 16 14Q27 13 16 1Z"/>
      <path fill="#c6d4eb" fill-opacity=".42" stroke="#dddbe4" d="M12 18Q14 30 5 44L12 75H20L27 44Q18 30 20 18Z"/>
      <path fill="url(#dye)" d="M8 40H24L26 45 20 74H12L6 45Z"/>
      <path stroke="white" stroke-width="1.2" fill="none" d="M18 6L19 9M18 21L18 29M23 48L20 61"/>
      <path fill="url(#gold)" d="M10 14Q16 12 22 14L20 19H12ZM9 31H23V35H9ZM5 43Q16 46 27 43V46Q16 49 5 46ZM10 73H22L24 82H8Z"/>
    </svg>)svg")
                         .arg(preset.color, QColor(preset.color).darker(190).name(), preset.light);
    QPixmap pix(96, 252);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    QSvgRenderer(svg.toUtf8()).render(&painter);
    return pix;
}

QIcon finishIcon(QColor tint, bool flat = false) {
    QPixmap pix(72, 72);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QRadialGradient gradient(24, 16, 55);
    gradient.setColorAt(0, "#ffffff");
    gradient.setColorAt(.14, tint.lighter(130));
    gradient.setColorAt(.48, tint);
    gradient.setColorAt(.87, tint.darker(225));
    gradient.setColorAt(1, tint.lighter(120));
    p.setBrush(flat ? QBrush(tint) : QBrush(gradient));
    p.setPen(QPen(QColor(170, 180, 190, 150), 2));
    p.drawEllipse(3, 3, 66, 66);
    return pix;
}

QToolButton *tile(const QString &title, const QIcon &icon, int pixels) {
    auto *button = new QToolButton;
    button->setText(title);
    button->setIcon(icon);
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setIconSize({pixels, pixels});
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    button->setProperty("tile", true);
    return button;
}
} // namespace

ObjectLibrary::ObjectLibrary(QTreeWidget &list, QMenu &mesh, std::function<bool(J)> dispatch,
                             std::function<void()> sculpt)
    : tree(list) {
    setObjectName("objectLibrary");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(9, 8, 9, 5);
    layout->setSpacing(8);
    auto *forms = new Section("objectForms", "Formas básicas");
    layout->addWidget(forms);
    auto *tiles = new QGridLayout;
    tiles->setSpacing(5);
    forms->content->addLayout(tiles);
    const QStringList ids{"cube", "sphere", "cylinder", "plane"};
    const QStringList labels{"Cubo", "Esfera", "Cilindro", "Plano"};
    for (int i = 0; i < ids.size(); ++i) {
        const auto id = ids.at(i), label = labels.at(i);
        auto *button = tile(label, thumbnail(id), 39);
        button->setObjectName("make_" + id);
        button->setToolTip("Añadir " + label.toLower());
        tiles->addWidget(button, i / 2, i % 2);
        thumbnails << button;
        auto *action = mesh.addAction(button->icon(), label, this,
                                      [this, dispatch, id, label] { dispatch(shape(id, label)); });
        connect(button, &QToolButton::clicked, action, &QAction::trigger);
    }
    auto *dense =
        new QPushButton(toolIcon("M4 18Q4 11 10 14Q14 20 4 21ZM10 14L17 4Q19 1 21 4Q23 6 20 8L12 16"),
                        "Esfera de escultura");
    dense->setObjectName("make_sculpt_sphere");
    dense->setToolTip("Crear una esfera de alta densidad y activar el pincel");
    forms->content->addWidget(dense);
    auto *makeDense = mesh.addAction(dense->icon(), dense->text(), this, [this, dispatch, sculpt] {
        if (dispatch(shape("sculpt_sphere", "Escultura")))
            sculpt();
    });
    connect(dense, &QPushButton::clicked, makeDense, &QAction::trigger);
    auto *sizing = new QHBoxLayout;
    forms->content->addLayout(sizing);
    auto *caption = new QLabel("Tamaño");
    caption->setObjectName("sub");
    sizing->addWidget(caption);
    size = new QDoubleSpinBox;
    size->setObjectName("shapeSize");
    size->setRange(1, 10000);
    size->setDecimals(1);
    size->setSuffix(" cm");
    size->setValue(10);
    size->setToolTip("Lado o diámetro de la próxima forma");
    sizing->addWidget(size, 1);
    placement = new QComboBox;
    placement->setObjectName("shapePlacement");
    placement->addItems({"Al lado de las piezas", "En el origen"});
    placement->setToolTip("Posición de la próxima forma básica");
    forms->content->addWidget(placement);

    auto *potion = new Section("objectPotions", "Pociones");
    potion->header->setToolTip("Elige un frasco y personaliza la próxima poción");
    layout->addWidget(potion);
    auto *recipes = new QButtonGroup(this);
    auto *vials = new QHBoxLayout;
    vials->setSpacing(4);
    potion->content->addLayout(vials);
    for (int i = 0; i < potionPresets.size(); ++i) {
        const auto &preset = potionPresets.at(i);
        QAbstractButton *choice;
        if (preset.id == "lunar") {
            choice = new QPushButton(toolIcon("M18 18A10 10 0 0 1 6 5A9 9 0 1 0 18 18ZM16 3V11M12 7H20"),
                                     preset.name);
            potion->content->addWidget(choice);
        } else {
            auto *vial = new QToolButton;
            vial->setIcon(vialIcon(preset));
            vial->setIconSize({20, 52});
            vial->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            vial->setProperty("vial", true);
            vials->addWidget(vial);
            choice = vial;
        }
        choice->setObjectName("potion_" + preset.id);
        choice->setAccessibleName(preset.name);
        choice->setToolTip(preset.name);
        choice->setCheckable(true);
        recipes->addButton(choice, i);
    }
    auto *liquid = new QPushButton;
    liquid->setObjectName("potionTint");
    liquid->setToolTip("Color de la próxima poción");
    auto setTint = [liquid](QColor c) {
        liquid->setIcon(finishIcon(c, true));
        liquid->setText(c.name());
    };
    connect(liquid, &QPushButton::clicked, this, [this, liquid, setTint] {
        const auto c = QColorDialog::getColor(QColor(liquid->text()), this, "Color del nuevo elixir");
        if (c.isValid())
            setTint(c);
    });
    auto *fill = new QSpinBox;
    fill->setObjectName("potionFill");
    fill->setRange(25, 90);
    fill->setSuffix(" %");
    fill->setToolTip("Nivel de líquido del próximo frasco");
    auto *settings = new QHBoxLayout;
    settings->addWidget(liquid, 1);
    settings->addWidget(new QLabel("Nivel"));
    settings->addWidget(fill);
    potion->content->addLayout(settings);
    auto *brew = new QPushButton(toolIcon("M9 3H15V6H9ZM10 6V10C2 14 5 21 10 21H14C19 21 22 14 14 10V6"
                                          "M6 14Q9 12 12 14T18 14M19 3V7M17 5H21"),
                                 "Crear poción");
    brew->setObjectName("brewPotion");
    layout->addWidget(brew);
    auto *makePotion = mesh.addAction(brew->icon(), "Poción mágica", this, [dispatch, recipes, liquid, fill] {
        const auto &recipe = potionPresets.at(recipes->checkedId());
        dispatch({{"command", "potion.create"}, {"preset", recipe.id},
                  {"fill", fill->value()}, {"color", liquid->text()}});
    });
    makePotion->setObjectName("createPotion");
    auto selectRecipe = [potion, fill, setTint, brew, makePotion](int index) {
        const auto &recipe = potionPresets.at(index);
        potion->setNote(recipe.name);
        setTint(QColor(recipe.color));
        fill->setValue(recipe.fill);
        const auto hint = recipe.name + (recipe.id == "lunar" ? " · 21,1 cm · 25 piezas" : " · 20 cm · 9 piezas");
        brew->setToolTip(hint);
        makePotion->setToolTip(hint);
        makePotion->setText("Poción · " + recipe.name);
    };
    recipes->button(0)->setChecked(true);
    selectRecipe(0);
    connect(recipes, &QButtonGroup::idClicked, this, selectRecipe);
    connect(brew, &QPushButton::clicked, makePotion, &QAction::trigger);
    auto *heading = new QHBoxLayout;
    auto *title = new QLabel("Piezas");
    title->setObjectName("piecesHeading");
    heading->addWidget(title);
    count = new QLabel;
    count->setObjectName("pieceCount");
    heading->addWidget(count, 0, Qt::AlignRight);
    layout->addLayout(heading);
    search = new QLineEdit;
    search->setObjectName("findPiece");
    search->setPlaceholderText("Buscar pieza o grupo");
    search->addAction(
        toolIcon("M16 10A6.5 6.5 0 1 1 3 10A6.5 6.5 0 1 1 16 10ZM14 15L21 22", "#a1b4ba", "#53656e"),
        QLineEdit::LeadingPosition);
    search->setClearButtonEnabled(true);
    connect(search, &QLineEdit::textChanged, this, [this] { filter(); });
    layout->addWidget(search);
}

J ObjectLibrary::shape(const QString &type, const QString &label) const {
    return {{"command", "mesh.create"},
            {"type", type},
            {"name", label},
            {"size", size->value() / 100.},
            {"beside", placement->currentIndex() == 0}};
}

void ObjectLibrary::resetSearch() { search->clear(); }

// Keep room for the piece tree even with a short floating dock or the console open.
bool ObjectLibrary::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::Resize) {
        const bool compact = static_cast<QResizeEvent *>(event)->size().height() < 700;
        for (auto *button : std::as_const(thumbnails)) {
            button->setIconSize(compact ? QSize(22, 22) : QSize(39, 39));
            button->setToolButtonStyle(compact ? Qt::ToolButtonTextBesideIcon
                                               : Qt::ToolButtonTextUnderIcon);
        }
        layout()->setSpacing(compact ? 4 : 8);
    }
    return QWidget::eventFilter(watched, event);
}

void ObjectLibrary::filter() {
    auto key = [](QString value) {
        static const QRegularExpression accents("\\p{Mn}");
        return value.normalized(QString::NormalizationForm_D).remove(accents).toCaseFolded();
    };
    const auto text = key(search->text().trimmed());
    int found = 0, total = 0;
    for (int i = 0; i < tree.topLevelItemCount(); ++i) {
        auto *group = tree.topLevelItem(i);
        const bool all = text.isEmpty() || key(group->text(0)).contains(text);
        int matches = 0;
        for (int j = 0; j < group->childCount(); ++j) {
            auto *item = group->child(j);
            item->setHidden(!all && !key(item->text(0)).contains(text));
            matches += !item->isHidden();
        }
        group->setHidden(!matches);
        if (matches && !text.isEmpty())
            group->setExpanded(true);
        total += group->childCount();
        found += matches;
    }
    count->setText(text.isEmpty() ? QString::number(total) : QString("%1 / %2").arg(found).arg(total));
}

void ObjectLibrary::sync(const Scene &scene) {
    search->setEnabled(!scene.meshes.empty());
    for (int i = 0; i < tree.topLevelItemCount(); ++i) {
        auto *group = tree.topLevelItem(i);
        for (int j = 0; j < group->childCount(); ++j) {
            auto *item = group->child(j);
            const auto &piece = scene.meshes.at(item->data(0, Qt::UserRole).toInt());
            item->setIcon(0, finishIcon(surface(scene, piece).color, true));
            item->setToolTip(0,
                             piece.name + (piece.visible ? " · Doble clic para enfocar" : " · Oculta"));
        }
    }
    filter();
}

ObjectInspector::ObjectInspector(QComboBox &picker, std::function<bool(J)> dispatch,
                                 std::function<void()> materials)
    : parts(&picker) {
    setObjectName("objectInspector");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 3);
    layout->setSpacing(7);
    auto *title = new QLabel("Pieza activa");
    title->setObjectName("pieceHeading");
    layout->addWidget(title);
    parts->setObjectName("objectParts");
    parts->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    parts->setMaxVisibleItems(15);
    layout->addWidget(parts);
    connect(parts, &QComboBox::activated, this, [this, dispatch](int index) {
        if (index >= 0)
            dispatch({{"command", "scene.select"}, {"object", parts->itemText(index)}});
    });
    note = new QLabel;
    note->setObjectName("selectionHint");
    note->setWordWrap(true);
    layout->addWidget(note);
    navigation = new QWidget;
    layout->addWidget(navigation);
    auto *shortcuts = new QGridLayout(navigation);
    shortcuts->setContentsMargins(3, 10, 3, 0);
    shortcuts->setVerticalSpacing(9);
    auto *heading = new QLabel("Controles del visor");
    heading->setObjectName("pieceHeading");
    shortcuts->addWidget(heading, 0, 0, 1, 2);
    const QList<QPair<QString, QString>> hints{{"Orbitar", "Botón central"},
                                               {"Desplazar", "Mayús + central"},
                                               {"Acercar", "Rueda"},
                                               {"Encuadrar todo", "F"},
                                               {"Menú circular", "Tab"}};
    int rowIndex = 1;
    for (const auto &[label, keys] : hints) {
        auto *key = new QLabel(keys);
        key->setObjectName("keyHint");
        shortcuts->addWidget(new QLabel(label), rowIndex, 0);
        shortcuts->addWidget(key, rowIndex++, 1, Qt::AlignRight);
    }

    details = new QWidget;
    layout->addWidget(details);
    auto *body = new QVBoxLayout(details);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(8);
    summary = new QLabel;
    summary->setWordWrap(true);
    summary->setObjectName("sub");
    body->addWidget(summary);
    auto *actions = new QGridLayout;
    actions->setSpacing(5);
    body->addLayout(actions);
    focus = new QPushButton(
        toolIcon("M4 9V4H9M15 4H20V9M20 15V20H15M9 20H4V15M16 12A4 4 0 1 1 8 12A4 4 0 1 1 16 12"),
        "Enfocar");
    focus->setObjectName("focusPiece");
    focus->setToolTip("Acercar la cámara a la pieza. F vuelve a encuadrar la escena.");
    actions->addWidget(focus, 0, 0);
    connect(focus, &QPushButton::clicked, this,
            [dispatch] { dispatch({{"command", "camera.frame"}, {"activeOnly", true}}); });
    visibility = new QPushButton(
        toolIcon("M2 12Q12 -2 22 12Q12 26 2 12ZM15 12A3 3 0 1 1 9 12A3 3 0 1 1 15 12"), "Ocultar");
    visibility->setObjectName("togglePiece");
    visibility->setCheckable(true);
    actions->addWidget(visibility, 0, 1);
    connect(visibility, &QPushButton::clicked, this,
            [dispatch](bool hidden) { dispatch({{"command", "object.set"}, {"visible", !hidden}}); });
    auto *duplicate = new QPushButton(toolIcon("M8 8H20V20H8ZM4 15V4H15M11 14H17M14 11V17"), "Duplicar");
    duplicate->setObjectName("duplicatePiece");
    duplicate->setToolTip("Copiar la pieza con su material a la derecha de la escena");
    actions->addWidget(duplicate, 1, 0);
    connect(duplicate, &QPushButton::clicked, this,
            [dispatch] { dispatch({{"command", "object.duplicate"}}); });
    auto *remove = new QPushButton(style()->standardIcon(QStyle::SP_DialogDiscardButton), "Eliminar");
    remove->setObjectName("removePiece");
    remove->setToolTip("Eliminar solo esta pieza. Ctrl+Z para recuperarla.");
    actions->addWidget(remove, 1, 1);
    connect(remove, &QPushButton::clicked, this,
            [dispatch] { dispatch({{"command", "object.delete"}}); });

    finish = new Section("pieceFinish", "Material");
    body->addWidget(finish);
    color = new QPushButton;
    color->setObjectName("pieceColor");
    color->setToolTip("Cambiar el color de esta pieza sin sustituir su material");
    color->setIconSize({18, 18});
    connect(color, &QPushButton::clicked, this, [this, dispatch] {
        QColor selected = QColorDialog::getColor(QColor(color->text()), this, "Color de la pieza");
        if (selected.isValid())
            dispatch({{"command", "celestial.material"},
                      {"enable", true},
                      {"values", J{{"color", selected.name()}}}});
    });
    auto *row = new QHBoxLayout;
    auto *adjust = new QPushButton(toolIcon("M3 6H7M11 6H21M3 12H13M17 12H21M3 18H7M11 18H21"
                                            "M7 4H11V8H7ZM13 10H17V14H13ZM7 16H11V20H7Z"),
                                   "Ajustar");
    adjust->setToolTip("Editar tipo de material, brillo, emisión y luces");
    connect(adjust, &QPushButton::clicked, this, materials);
    row->addWidget(color, 1);
    row->addWidget(adjust);
    finish->content->addLayout(row);
    const struct Finish {
        QString label, role, tint;
        int shine, emission;
    } presets[] = {{"Oro", "metal", "#efb747", 96, 0},   {"Plata", "metal", "#becfe6", 92, 0},
                   {"Cobre", "metal", "#c67449", 78, 0}, {"Cristal", "glass", "#85c6f5", 100, 0},
                   {"Gema", "gem", "#8964f4", 96, 24},   {"Elixir", "elixir", "#19dfdc", 86, 38}};
    auto *palette = new QGridLayout;
    palette->setSpacing(4);
    finish->content->addLayout(palette);
    int index = 0;
    for (const auto &preset : presets) {
        auto *btn = tile(preset.label, finishIcon(QColor(preset.tint)), 25);
        btn->setObjectName("finish" + preset.label);
        btn->setToolTip("Aplicar " + preset.label.toLower() + " a la pieza activa");
        palette->addWidget(btn, index / 3, index % 3);
        const J values{{"color", preset.tint},
                       {"role", preset.role},
                       {"shine", preset.shine},
                       {"emission", preset.emission},
                       {"outline", false}};
        connect(btn, &QToolButton::clicked, this, [dispatch, values] {
            dispatch({{"command", "celestial.material"}, {"enable", true}, {"values", values}});
        });
        ++index;
    }
}

void ObjectInspector::sync(const Scene &scene) {
    const auto &meshes = scene.meshes;
    const auto id = scene.selection.object;
    const bool has = id >= 0;
    parts->setPlaceholderText(meshes.empty() ? "Escena vacía" : "Seleccionar una pieza");
    parts->setEnabled(!meshes.empty());
    // Preserve the popup and keyboard focus when only a material or a coordinate changes.
    if (parts->count() != meshes.size()) {
        parts->clear();
        for (const auto &m : meshes)
            parts->addItem(m.name);
    } else {
        for (int i = 0; i < meshes.size(); ++i)
            if (parts->itemText(i) != meshes[i].name)
                parts->setItemText(i, meshes[i].name);
    }
    parts->setCurrentIndex(id);
    note->setVisible(!has);
    navigation->setVisible(!has);
    details->setVisible(has && !scene.edit);
    if (!has) {
        note->setText(meshes.empty()
                          ? "Elige una forma en Biblioteca, crea una poción o importa un modelo."
                          : "Elige una pieza en la lista o haz clic sobre el modelo para editarla.");
        return;
    }
    const auto &piece = meshes.at(id);
    const auto mat = surface(scene, piece);
    finish->setNote(lighting(scene)["enabled"].toBool() ? finishLabels.value(mat.role) : "Sólido");
    color->setText(mat.color.name());
    color->setIcon(finishIcon(mat.color, true));
    focus->setEnabled(piece.visible);
    visibility->setChecked(!piece.visible);
    visibility->setText(piece.visible ? "Ocultar" : "Mostrar");
    summary->setText(
        QString("%1 vértices   ·   %2 caras").arg(piece.points.size()).arg(piece.faces.size()));
}
} // namespace deylam
