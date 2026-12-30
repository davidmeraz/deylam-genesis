#include "characterdialog.h"
#include "apikeyfield.h"
#include "atelier.h"
#include "pieces.h"
#include "referenceplate.h"
#include "sunburst.h"
#include <QtWidgets>
#include <ranges>
namespace deylam {
namespace {
struct Dye {
    const char *key, *label;
};
constexpr Dye dyeList[] = {{"skinColor", "Piel"}, {"hair", "Cabello"}, {"irisColor", "Iris"},
                           {"fabric", "Tela"},    {"lining", "Forro"}, {"leather", "Cuero"},
                           {"metal", "Metal"},    {"stone", "Gema"}};
constexpr int shownDesigns = 24;
bool worn(const QString &key) {
    return std::ranges::any_of(deylam::dyes, [&](auto dye) { return key == dye; });
}
QString safeName(QString name) {
    static const QRegularExpression unsafe(R"([/\\:*?"<>|\x00-\x1f])");
    name = name.trimmed().replace(unsafe, "-");
    while (name.startsWith('.'))
        name.remove(0, 1);
    return name.trimmed();
}
QString designPrompt(bool model, bool retouch, const QString &notes) {
    QString prompt = "Hoja de diseño de un personaje de videojuego, anime semirrealista. Un solo personaje adulto, "
                     "vestido, cuerpo completo de frente, de pie, de la cabeza a los pies, con las manos "
                     "y el calzado visibles. Fondo blanco uniforme, luz suave y pareja, colores planos y bien "
                     "separados, sin texto, marcos ni elementos de interfaz. ";
    if (model)
        prompt += "La primera guía es el modelo 3D base. Conserva sus proporciones, su pose y su encuadre, y "
                  "diseña sobre él el rostro, el cabello, la ropa y los colores. ";
    if (retouch)
        prompt += QString("La %1 guía es el diseño actual. Conserva al personaje y cambia solo lo que se pide. ")
                      .arg(model ? "segunda" : "primera");
    return prompt + notes.trimmed();
}
QComboBox *combo(const char *id) {
    auto *box = new QComboBox;
    box->setObjectName(id);
    box->setIconSize({20, 20});
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return box;
}
} // namespace
QString characterIdea(quint32 seed) {
    static const QStringList roles{"Exploradora del bosque", "Mago errante", "Guardiana de un templo", "Espadachín de la corte",
                                   "Alquimista viajera", "Cazador de reliquias", "Capitana de una nave", "Monje de la montaña"};
    static const QStringList themes{"inspiración lunar", "inspiración solar", "motivos de hojas y ramas", "motivos de cristal",
                                    "detalles de tormenta", "bordados de fuego", "aire marino", "ornamentos antiguos"};
    static const QStringList shapes{"silueta esbelta con capa larga", "silueta ancha en los hombros", "falda en paneles",
                                    "abrigo asimétrico", "túnica corta con fajín", "chaqueta entallada con capucha"};
    static const QStringList hairs{"cabello largo y suelto", "melena corta y revuelta", "cabello recogido en coleta alta",
                                   "flequillo recto y melena media", "cabello liso hasta los hombros"};
    static const QStringList palettes{"azul noche, plata y blanco", "verde musgo, cuero y bronce", "burdeos, crema y oro",
                                      "negro, violeta y turquesa", "arena, coral y marfil", "gris, celeste y cobre"};
    QRandomGenerator random(seed);
    const auto one = [&](const QStringList &list) { return list.at(random.bounded(int(list.size()))); };
    const auto role = one(roles), theme = one(themes), shape = one(shapes), hair = one(hairs), colors = one(palettes);
    return QString("%1 con %2. %3, %4. Paleta: %5.").arg(role, theme, shape.left(1).toUpper() + shape.mid(1), hair, colors);
}
CharacterDialog::CharacterDialog(QWidget *parent, QString where, Render draw, Create make,
                                 QNetworkAccessManager &manager)
    : QDialog(parent), projects(std::move(where)), render(std::move(draw)), create(std::move(make)),
      network(manager) {
    setObjectName("characterDialog");
    setWindowTitle("Nuevo personaje");
    resize(1120, 760);
    auto *outer = new QVBoxLayout(this);
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    // Parts
    auto *left = new QVBoxLayout;
    columns->addLayout(left, 5);
    auto *form = new QGridLayout;
    left->addLayout(form);
    name = new QLineEdit;
    name->setObjectName("characterName");
    name->setMaxLength(60);
    name->setPlaceholderText("Nombre del personaje");
    body = combo("base");
    face = combo("face");
    hair = combo("hair");
    outfit = combo("outfit");
    colors = combo("colors");
    clip = combo("clip");
    form->addWidget(name, 0, 0, 1, 2);
    int cell = 2;
    for (auto [label, box] : {std::pair{"Cuerpo", body}, {"Rostro", face}, {"Cabello", hair}, {"Ropa", outfit},
                              {"Colores", colors}, {"Animación", clip}}) {
        auto *field = new QVBoxLayout;
        field->setSpacing(2);
        auto *title = new QLabel(label);
        title->setObjectName("sub");
        field->addWidget(title);
        field->addWidget(box);
        form->addLayout(field, cell / 2, cell % 2);
        ++cell;
    }
    model = new ReferencePlate;
    model->setMinimumSize(390, 240);
    left->addWidget(model, 1);
    // Design
    auto *right = new QVBoxLayout;
    columns->addLayout(right, 6);
    controls = new QWidget;
    right->addWidget(controls);
    auto *form2 = new QVBoxLayout(controls);
    form2->setContentsMargins(0, 0, 0, 0);
    description = new QPlainTextEdit;
    description->setObjectName("description");
    description->setPlaceholderText("Describe al personaje: quién es, silueta, cabello, ropa y colores.");
    description->setMaximumHeight(84);
    form2->addWidget(description);
    auto *guides = new QHBoxLayout;
    form2->addLayout(guides);
    auto *idea = new QPushButton("Idea al azar");
    idea->setObjectName("idea");
    idea->setToolTip("Combina oficio, tema, silueta, cabello y paleta. No usa la API.");
    useModel = new QCheckBox("Partir del modelo armado");
    useModel->setObjectName("useModel");
    useModel->setChecked(true);
    useModel->setToolTip("Envía la vista previa como guía para que el diseño respete sus proporciones");
    retouch = new QCheckBox("Retocar el diseño elegido");
    retouch->setObjectName("retouch");
    quality = combo("quality");
    quality->addItem("Borrador", "low");
    quality->addItem("Media", "medium");
    quality->addItem("Alta", "high");
    quality->setCurrentIndex(1);
    guides->addWidget(idea);
    guides->addWidget(useModel);
    guides->addWidget(retouch);
    guides->addWidget(quality, 1);
    key = new ApiKeyField([this](QString text) { message->setText(text); }, [this](bool on) { setBusy(on); });
    form2->addWidget(key);
    auto *send = new QHBoxLayout;
    right->addLayout(send);
    generate = new QPushButton("Generar diseño · 1 imagen");
    generate->setObjectName("generateDesign");
    generate->setToolTip("Envía a OpenAI el texto y las guías marcadas. Consume saldo de la API.");
    cancel = new QPushButton("Cancelar solicitud");
    auto *open = new QPushButton("Abrir imagen…");
    send->addWidget(generate);
    send->addWidget(cancel);
    send->addStretch();
    send->addWidget(open);
    design = new ReferencePlate;
    design->setMinimumSize(320, 240);
    design->notice = "Genera un diseño o abre una imagen tuya. Después elige un color de abajo y haz clic en la "
                     "imagen para tomarlo.";
    design->picked = [this](QColor color) { pick(color); };
    right->addWidget(design, 1);
    auto *swatches = new QHBoxLayout;
    swatches->setSpacing(4);
    right->addLayout(swatches);
    for (const auto &d : dyeList) {
        auto *button = new QToolButton;
        button->setObjectName(QString("dye_") + d.key);
        button->setText(d.label);
        button->setCheckable(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        dyes[d.key] = button;
        swatches->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, id = QString(d.key)](bool on) {
            dye = on ? id : QString();
            showPalette();
            if (on)
                message->setText("Haz clic en la imagen para tomar el color.");
        });
    }
    swatches->addStretch();
    auto *reset = new QPushButton("Quitar colores");
    reset->setObjectName("clearPalette");
    swatches->addWidget(reset);
    designs = new QListWidget;
    designs->setObjectName("designs");
    designs->setViewMode(QListView::IconMode);
    designs->setFlow(QListView::LeftToRight);
    designs->setWrapping(false);
    designs->setMovement(QListView::Static);
    designs->setIconSize({64, 64});
    designs->setFixedHeight(94);
    right->addWidget(designs);
    // Actions
    message = new QLabel;
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    outer->addWidget(message);
    auto *actions = new QHBoxLayout;
    outer->addLayout(actions);
    actions->addStretch();
    auto *close = new QPushButton("Cerrar");
    accept = new QPushButton("Crear personaje");
    accept->setObjectName("createCharacter");
    actions->addWidget(close);
    actions->addWidget(accept);
    for (auto *button : findChildren<QPushButton *>())
        button->setAutoDefault(false);
    fillParts();
    QDir folder(projects + "/Diseños");
    auto images = folder.entryInfoList({"*.png"}, QDir::Files, QDir::Time).mid(0, shownDesigns);
    for (const auto &file : std::as_const(images) | std::views::reverse)
        addDesign(file.filePath(), false);
    delay.setSingleShot(true);
    delay.setInterval(120);
    connect(&delay, &QTimer::timeout, this, [this] { rebuild(); });
    for (auto *box : {body, face, hair, outfit, colors, clip})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { delay.start(); });
    connect(body, &QComboBox::activated, this, [this] {
        if (body->currentData() != "open")
            return;
        const auto path = QFileDialog::getOpenFileName(this, "Elegir cuerpo base", projects, "Genesis (*.dgen)");
        const QSignalBlocker block(body);
        if (path.isEmpty())
            body->setCurrentIndex(0);
        else {
            body->insertItem(body->count() - 1, QFileInfo(path).completeBaseName(), path);
            body->setCurrentIndex(body->count() - 2);
        }
        delay.start();
    });
    connect(name, &QLineEdit::textChanged, this, [this] { updateButtons(); });
    connect(idea, &QPushButton::clicked, this,
            [this] { description->setPlainText(characterIdea(QRandomGenerator::global()->generate())); });
    connect(designs, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        design->image = item ? QImage(item->data(Qt::UserRole).toString()) : QImage();
        design->update();
        updateButtons();
    });
    connect(open, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Abrir diseño", projects, "Imágenes (*.png *.jpg *.jpeg *.webp)");
        if (!path.isEmpty())
            addDesign(path, true);
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        palette = {};
        dye.clear();
        showPalette();
        rebuild();
    });
    connect(generate, &QPushButton::clicked, this, [this] { requestDesign(); });
    connect(cancel, &QPushButton::clicked, this, [this] {
        if (pending)
            pending->abort();
    });
    connect(close, &QPushButton::clicked, this, [this] { reject(); });
    connect(accept, &QPushButton::clicked, this, [this] { createCharacter(); });
    showPalette();
    setBusy(false);
    rebuild();
}
void CharacterDialog::fillParts() {
    // A project folder offers the scene that has its name.
    for (const auto &folder : QDir(projects).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const auto path = folder.filePath() + "/" + folder.fileName() + ".dgen";
        if (QFile::exists(path))
            body->addItem(folder.fileName(), path);
    }
    // Starting from the shared base is the short way.
    body->setCurrentIndex(std::max(0, body->findText("Elfo Base")));
    body->addItem("Cuerpo nuevo · masculino", "male");
    body->addItem("Cuerpo nuevo · femenino", "female");
    body->addItem("Elegir proyecto…", "open");
    for (auto *box : {face, hair, outfit, colors})
        box->addItem("Igual que la base", QString());
    clip->addItem("Solo las de la base", QString());
    hair->addItem("Sin cabello", "none");
    outfit->addItem("Sin ropa", "none");
    for (auto [id, label] : {std::pair{"vivo", "Melena viva"}, {"short", "Corto"}, {"bob", "Bob"}, {"long", "Largo"}})
        hair->addItem(label, QString("style:") + id);
    for (auto [id, label] : {std::pair{"aurora", "Manto de Aurora"}, {"hooded", "Manto encapuchado"}, {"astral", "Astral"},
                             {"ranger", "Explorador"}, {"academy", "Academia"}})
        outfit->addItem(label, QString("style:") + id);
    const QMap<QString, QComboBox *> boxes{{"face", face}, {"hair", hair}, {"outfit", outfit}, {"colors", colors}, {"clip", clip}};
    for (const auto &file : QDir(projects + "/Biblioteca").entryInfoList({"*.dgpiece"}, QDir::Files, QDir::Name)) {
        try {
            const auto piece = readPiece(file.filePath());
            QPixmap picture;
            picture.loadFromData(piece.preview, "PNG");
            boxes[piece.kind]->addItem(QIcon(picture), "Biblioteca · " + piece.name, file.filePath());
        } catch (const std::exception &) {
            // The library panel counts the damaged ones.
        }
    }
}
CharacterPlan CharacterDialog::plan() const {
    CharacterPlan p;
    p.base = body->currentData().toString();
    p.face = face->currentData().toString();
    p.hair = hair->currentData().toString();
    p.outfit = outfit->currentData().toString();
    p.colors = colors->currentData().toString();
    if (const auto path = clip->currentData().toString(); !path.isEmpty())
        p.clips << path;
    p.palette = palette;
    return p;
}
void CharacterDialog::rebuild() {
    delay.stop();
    const auto p = plan();
    if (p.base == "open")
        return;
    ready = false;
    model->image = {};
    try {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([] { QGuiApplication::restoreOverrideCursor(); });
        if (loadedBase != p.base) {
            loadedBase.clear();
            base = characterBase(p.base);
            loadedBase = p.base;
        }
        built = buildCharacter(p, base);
        ready = true;
        model->notice = "Vista previa no disponible";
        if (render)
            model->image = render(built);
        message->clear();
    } catch (const std::exception &e) {
        // A character without its picture can still be created.
        if (!ready)
            model->notice = "No se pudo armar el personaje";
        message->setText(QString::fromUtf8(e.what()));
    }
    model->update();
    updateButtons();
}
void CharacterDialog::pick(QColor color) {
    if (dye.isEmpty()) {
        message->setText("Elige primero qué color quieres tomar.");
        return;
    }
    if (worn(dye)) {
        auto clothes = palette["outfit"].toObject();
        clothes[dye] = color.name();
        palette["outfit"] = clothes;
    } else
        palette[dye] = color.name();
    showPalette();
    rebuild();
}
void CharacterDialog::showPalette() {
    for (auto it = dyes.begin(); it != dyes.end(); ++it) {
        const auto value = worn(it.key()) ? palette.value("outfit").toObject().value(it.key()) : palette.value(it.key());
        QPixmap swatch(14, 14);
        swatch.fill(value.isString() ? QColor(value.toString()) : Qt::transparent);
        it.value()->setIcon(QIcon(swatch));
        it.value()->setChecked(it.key() == dye);
    }
}
void CharacterDialog::addDesign(const QString &path, bool select) {
    const QImage image(path);
    if (image.isNull()) {
        if (select)
            message->setText("Imagen ilegible");
        return;
    }
    auto *item = new QListWidgetItem(QIcon(QPixmap::fromImage(image.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation))), {});
    item->setData(Qt::UserRole, path);
    item->setToolTip(QFileInfo(path).fileName());
    designs->insertItem(0, item);
    if (select)
        designs->setCurrentItem(item);
}
void CharacterDialog::requestDesign() {
    if (pending || waiting)
        return;
    try {
        const bool guided = useModel->isChecked() && !model->image.isNull();
        const bool again = retouch->isChecked() && retouch->isEnabled();
        const auto notes = description->toPlainText();
        require(!notes.trimmed().isEmpty(), "Describe al personaje o usa una idea al azar");
        ImageRequest request;
        if (guided)
            request.guides << model->image;
        if (again)
            request.guides << design->image;
        request.prompt = designPrompt(guided, again, notes);
        request.quality = quality->currentData().toString();
        request.size = "1024x1536";
        key->use([this, request](QString token) {
            try {
                pending = requestImage(network, token, request);
                setBusy(true);
                message->setText("Generando el diseño…");
                connect(pending, &QNetworkReply::finished, this, [this] {
                    auto *reply = std::exchange(pending, nullptr);
                    reply->deleteLater();
                    setBusy(false);
                    try {
                        const auto image = readImageReply(*reply);
                        const auto path = saveProposal(projects + "/Diseños", "general", "front", image);
                        addDesign(path, true);
                        message->setText("Diseño guardado en " + path);
                    } catch (const std::exception &e) {
                        message->setText(QString::fromUtf8(e.what()));
                    }
                });
            } catch (const std::exception &e) {
                setBusy(false);
                message->setText(QString::fromUtf8(e.what()));
            }
        });
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void CharacterDialog::setBusy(bool on) {
    waiting = on;
    controls->setEnabled(!on);
    generate->setEnabled(!on);
    cancel->setVisible(on && pending);
    updateButtons();
}
void CharacterDialog::updateButtons() {
    accept->setEnabled(ready && !waiting && !safeName(name->text()).isEmpty());
    retouch->setEnabled(!design->image.isNull());
}
void CharacterDialog::createCharacter() {
    if (delay.isActive())
        rebuild();
    if (!accept->isEnabled())
        return;
    const auto label = safeName(name->text());
    const auto folder = projects + "/" + label;
    if (QFileInfo::exists(folder)) {
        message->setText("Ya existe un proyecto con ese nombre. Elige otro.");
        return;
    }
    try {
        if (create(built, folder + "/" + label + ".dgen", design->image))
            QDialog::accept();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void CharacterDialog::reject() {
    if (pending)
        pending->abort();
    QDialog::reject();
}
} // namespace deylam
