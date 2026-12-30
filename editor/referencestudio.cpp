#include "referencestudio.h"
#include "apikeyfield.h"
#include "intelligence.h"
#include "referenceboard.h"
#include "section.h"
#include "sunburst.h"
#include "theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr auto memoryFile = "mesa.json";
// A star of the path at the top. It fills when its step has what it needs.
class StepStar final : public QAbstractButton {
  public:
    bool complete = false, first = false;
    StepStar(const QString &text, bool isFirst) : first(isFirst) {
        setText(text);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
    }
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 92, 44}; }

  private:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor color = isEnabled() ? QColor(isChecked() || complete ? themeGold : themeSilver) : palette().color(QPalette::Disabled, QPalette::Text);
        const QPointF center(54, height() / 2.);
        if (!first) {
            p.setPen(QPen(color, 1, complete || isChecked() ? Qt::SolidLine : Qt::DotLine));
            p.drawLine(QPointF(0, center.y()), QPointF(center.x() - 17, center.y()));
        }
        QPainterPath star;
        const double large = isChecked() ? 14 : 10, small = large * .28;
        for (int i = 0; i < 8; ++i) {
            const double angle = i * M_PI / 4, r = i % 2 ? small : large;
            const QPointF at = center + QPointF(std::sin(angle), -std::cos(angle)) * r;
            i ? star.lineTo(at) : star.moveTo(at);
        }
        star.closeSubpath();
        p.setPen(QPen(color, 1.4));
        p.setBrush(complete || isChecked() ? QBrush(color) : Qt::NoBrush);
        p.drawPath(star);
        auto face = font();
        face.setBold(isChecked());
        p.setFont(face);
        p.setPen(color);
        p.drawText(rect().adjusted(76, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, text());
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(color, 1, Qt::DotLine));
            p.drawRect(rect().adjusted(34, 4, -2, -5));
        }
    }
};
QLabel *text(const QString &words, bool quiet = true) {
    auto *label = new QLabel(words);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    if (quiet)
        label->setObjectName("sub");
    return label;
}
QPushButton *button(const QString &words, const char *id, bool primary = false) {
    auto *b = new QPushButton(words);
    b->setObjectName(id);
    b->setAutoDefault(false);
    if (primary)
        b->setProperty("primary", true);
    return b;
}
QString images(int n) {
    return QString(n == 1 ? "%1 imagen" : "%1 imágenes").arg(n);
}
QString colorNames(const QImage &image) {
    QStringList names;
    for (const auto &color : mainColors(image, 6))
        names << color.name();
    return names.join(", ");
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
QImage tableOrigin(const QString &folder) {
    QFile file(QDir(folder).filePath(memoryFile));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto name = QJsonDocument::fromJson(file.readAll()).object()["origin"].toString();
    return name.isEmpty() || QFileInfo(name).fileName() != name ? QImage() : QImage(QDir(folder).filePath(name));
}
ReferenceStudio::ReferenceStudio(QWidget *parent, const Scene &s, QString where, Capture capture, QNetworkAccessManager &manager)
    : QDialog(parent), scene(s), folder(std::move(where)), network(manager) {
    setObjectName("referenceStudio");
    setWindowTitle("Mesa de referencias");
    resize(1240, 800);
    slots_.resize(turnaroundRows.size() * turnaroundViews.size());
    auto *outer = new QVBoxLayout(this);
    way = text({});
    way->hide();
    outer->addWidget(way);
    buildSteps(outer);
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    stage = new QStackedWidget;
    columns->addWidget(stage, 1);
    source = new MarkPlate;
    source->setObjectName("origin");
    source->marking = false;
    source->notice = "Suelta aquí la imagen de tu personaje, ábrela desde la derecha o descríbelo para dibujarlo.";
    source->dropped = [this](QString path) { openOrigin(path); };
    board = new ReferenceBoard(scene);
    plate = new MarkPlate;
    plate->setObjectName("closeUp");
    stage->addWidget(source);
    stage->addWidget(board);
    stage->addWidget(plate);
    for (auto &cell : board->cells)
        if (capture)
            cell.model = capture(cell.row, cell.view);
    auto *right = new QVBoxLayout;
    columns->addLayout(right);
    side = new QStackedWidget;
    side->setFixedWidth(330);
    side->addWidget(originPage());
    side->addWidget(viewsPage());
    side->addWidget(modelPage());
    right->addWidget(side, 1);
    settings = new Section("referenceSettings", "Clave y calidad", false);
    right->addWidget(settings);
    settings->setFixedWidth(330);
    quality = new QComboBox;
    quality->setObjectName("quality");
    quality->addItem("Borrador", "low");
    quality->addItem("Media", "medium");
    quality->addItem("Alta", "high");
    quality->setCurrentIndex(1);
    settings->content->addWidget(quality);
    key = new ApiKeyField([this](QString words) { message->setText(words); }, [this](bool on) { setBusy(on); });
    settings->content->addWidget(key);
    settings->content->addWidget(text("Cada imagen se cobra en tu cuenta de la API de OpenAI, aparte de ChatGPT."));
    advance = button({}, "advance", true);
    advance->setMinimumHeight(42);
    right->addWidget(advance);
    skip = button("Seguir sin dibujos", "skipDrawings");
    skip->hide();
    right->addWidget(skip);
    connect(skip, &QPushButton::clicked, this, [this] {
        remember();
        skipped = true;
        accept();
    });
    cancel = button("Detener", "stop");
    right->addWidget(cancel);
    message = text({}, false);
    message->setObjectName("referenceMessage");
    outer->addWidget(message);
    connect(advance, &QPushButton::clicked, this, [this] {
        if (step == 0)
            return showStep(1);
        if (step == 2) {
            remember();
            return accept();
        }
        auto cells = missing(true);
        if (cells.isEmpty())
            cells = missing(false);
        if (cells.isEmpty())
            return showStep(2);
        QList<Job> jobs;
        for (int cell : cells)
            jobs << Job{cell, false};
        start(jobs);
    });
    connect(cancel, &QPushButton::clicked, this, [this] {
        queue.clear();
        if (pending)
            pending->abort();
    });
    board->chosen = [this](int cell) { select(cell); };
    board->opened = [this](int) {
        if (look->isEnabled() && !closeUp)
            look->click();
    };
    plate->changed = [this] { refresh(); };
    recall();
    setBusy(false);
    select(0);
    showStep(origin.isNull() ? 0 : 1);
}
void ReferenceStudio::guide(const QString &journey) {
    way->setText(journey);
    way->show();
    skip->show();
}
void ReferenceStudio::buildSteps(QVBoxLayout *outer) {
    auto *row = new QHBoxLayout;
    row->addStretch();
    const QStringList names{"Origen", "Vistas", "Al modelo"};
    for (int i = 0; i < names.size(); ++i) {
        auto *star = new StepStar(names[i], i == 0);
        star->setObjectName(QString("step_%1").arg(i));
        steps << star;
        row->addWidget(star);
        connect(star, &QAbstractButton::clicked, this, [this, i] { showStep(i); });
    }
    row->addStretch();
    outer->addLayout(row);
}
QWidget *ReferenceStudio::originPage() {
    auto *page = new QWidget;
    auto *box = new QVBoxLayout(page);
    box->setContentsMargins(0, 0, 0, 0);
    box->addWidget(text("Una sola imagen manda. De ella salen las ocho vistas."));
    auto *row = new QHBoxLayout;
    box->addLayout(row);
    auto *open = button("Abrir imagen…", "openOrigin");
    auto *model = button("Usar mi modelo", "originFromModel");
    model->setToolTip("Toma como origen el personaje tal como está en el visor");
    row->addWidget(open);
    row->addWidget(model);
    auto *words = new QHBoxLayout;
    box->addLayout(words);
    words->addWidget(text("O descríbelo"), 1);
    auto *random = button("Idea al azar", "randomIdea");
    random->setToolTip("Combina oficio, tema, silueta, cabello y paleta. No usa la API.");
    words->addWidget(random);
    connect(random, &QPushButton::clicked, this,
            [this] { idea->setPlainText(characterIdea(QRandomGenerator::global()->generate())); });
    idea = new QPlainTextEdit;
    idea->setObjectName("idea");
    idea->setPlaceholderText("Quién es, silueta, cabello, ropa, materiales y colores.");
    box->addWidget(idea, 1);
    drawOrigin = button("Dibujar el origen · 1 imagen", "drawOrigin");
    box->addWidget(drawOrigin);
    box->addWidget(text("Lo que no puede cambiar"));
    keep = new QPlainTextEdit;
    keep->setObjectName("keep");
    keep->setPlaceholderText("Por ejemplo: la cicatriz va en la mejilla izquierda; el broche es hexagonal.");
    keep->setMaximumHeight(90);
    box->addWidget(keep);
    box->addWidget(text("Colores que encontró Genesis"));
    swatches = new QLabel;
    swatches->setObjectName("swatches");
    swatches->setFixedHeight(28);
    box->addWidget(swatches);
    connect(open, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Elegir la imagen de origen", {}, "Imágenes (*.png *.jpg *.jpeg *.webp)");
        if (!path.isEmpty())
            openOrigin(path);
    });
    connect(model, &QPushButton::clicked, this, [this] {
        const auto &view = board->cells[turnaroundViews.size()].model;
        if (view.isNull()) {
            message->setText("El visor no está disponible para tomar la imagen.");
            return;
        }
        try {
            openOrigin(saveProposal(folder, "general", "front", view));
        } catch (const std::exception &e) {
            message->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(drawOrigin, &QPushButton::clicked, this, [this] { start({Job{}}); });
    return page;
}
QWidget *ReferenceStudio::viewsPage() {
    auto *page = new QWidget;
    auto *box = new QVBoxLayout(page);
    box->setContentsMargins(0, 0, 0, 0);
    title = text({}, false);
    title->setObjectName("viewTitle");
    auto face = title->font();
    face.setBold(true);
    title->setFont(face);
    box->addWidget(title);
    look = button("Ver de cerca y marcar", "closeUpButton");
    box->addWidget(look);
    box->addWidget(text("Qué corregir"));
    fixes = new QPlainTextEdit;
    fixes->setObjectName("fixes");
    fixes->setMaximumHeight(110);
    box->addWidget(fixes);
    fix = button("Corregir esta vista · 1 imagen", "fixView");
    box->addWidget(fix);
    auto *row = new QHBoxLayout;
    box->addLayout(row);
    redo = button({}, "redoView");
    auto *open = button("Abrir…", "openView");
    open->setToolTip("Usar una imagen tuya en esta vista");
    row->addWidget(redo, 1);
    row->addWidget(open);
    box->addWidget(text("Versiones"));
    versions = new QListWidget;
    versions->setObjectName("versions");
    versions->setViewMode(QListView::IconMode);
    versions->setIconSize({72, 72});
    versions->setGridSize({86, 86});
    versions->setMovement(QListView::Static);
    versions->setResizeMode(QListView::Adjust);
    box->addWidget(versions, 1);
    box->addWidget(text("Tu modelo encima del dibujo"));
    mix = new QSlider(Qt::Horizontal);
    mix->setObjectName("modelMix");
    mix->setRange(0, 100);
    box->addWidget(mix);
    connect(look, &QPushButton::clicked, this, [this] {
        closeUp = !closeUp;
        refresh();
    });
    connect(fixes, &QPlainTextEdit::textChanged, this, [this] { refresh(); });
    connect(fix, &QPushButton::clicked, this, [this] { start({Job{board->selected, true}}); });
    connect(redo, &QPushButton::clicked, this, [this] { start({Job{board->selected, false}}); });
    connect(open, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Elegir la vista", {}, "Imágenes (*.png *.jpg *.jpeg *.webp)");
        if (!path.isEmpty())
            openDrawing(board->selected, path);
    });
    connect(versions, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0 || slots_[board->selected].current == row)
            return;
        slots_[board->selected].current = row;
        showCell(board->selected);
        remember();
        refresh();
    });
    connect(mix, &QSlider::valueChanged, this, [this](int value) {
        board->mix = value * .01f;
        board->update();
    });
    return page;
}
QWidget *ReferenceStudio::modelPage() {
    auto *page = new QWidget;
    auto *box = new QVBoxLayout(page);
    box->setContentsMargins(0, 0, 0, 0);
    box->addWidget(text("Cada dibujo queda detrás del modelo, a su misma escala, para tallar y peinar sobre él."));
    for (int i = 0; i < board->cells.size(); ++i) {
        const auto &cell = board->cells[i];
        if (i % turnaroundViews.size() == 0)
            box->addWidget(text(cell.row == "head" ? "Cabeza · rostro y cabello" : "Cuerpo · vestuario", false));
        auto *use = new QCheckBox;
        use->setObjectName("use_" + cell.row + "_" + cell.view);
        use->setChecked(true);
        uses << use;
        box->addWidget(use);
        connect(use, &QCheckBox::toggled, this, [this] { refresh(); });
    }
    summary = text({});
    box->addWidget(summary);
    box->addStretch();
    return page;
}
void ReferenceStudio::showStep(int wanted) {
    if (wanted > 0 && origin.isNull()) {
        message->setText("Elige primero la imagen de origen.");
        wanted = 0;
    }
    if (wanted != step)
        closeUp = false;
    step = wanted;
    refresh();
}
void ReferenceStudio::select(int cell) {
    board->selected = cell;
    fixes->clear();
    plate->marks.clear();
    const QSignalBlocker block(versions);
    versions->clear();
    for (const auto &version : slots_[cell].versions) {
        const QPixmap picture(QDir(folder).filePath(version.file));
        versions->addItem(new QListWidgetItem(QIcon(picture), {}));
    }
    versions->setCurrentRow(slots_[cell].current);
    plate->image = board->cells[cell].drawing;
    plate->update();
    refresh();
}
void ReferenceStudio::showCell(int cell) {
    const auto &slot = slots_[cell];
    board->setDrawing(cell, slot.current < 0 ? QImage() : QImage(QDir(folder).filePath(slot.versions[slot.current].file)));
    if (cell == board->selected) {
        plate->image = board->cells[cell].drawing;
        plate->marks.clear();
        plate->update();
    }
}
QString ReferenceStudio::frontOf(int cell) const {
    const auto &front = slots_[cell - cell % turnaroundViews.size()];
    return front.current < 0 ? QString() : front.versions[front.current].file;
}
QList<int> ReferenceStudio::missing(bool fronts) const {
    QList<int> cells;
    for (int i = 0; i < slots_.size(); ++i)
        if ((i % turnaroundViews.size() == 0) == fronts && slots_[i].current < 0)
            cells << i;
    return cells;
}
void ReferenceStudio::refresh() {
    const int cell = board->selected;
    const auto &current = board->cells[cell];
    const bool drawn = !current.drawing.isNull(), isFront = cell % turnaroundViews.size() == 0;
    int ready = 0, used = 0, replaced = 0;
    for (int i = 0; i < slots_.size(); ++i) {
        auto &c = board->cells[i];
        const bool has = !c.drawing.isNull();
        const auto &slot = slots_[i];
        const bool outdated = has && i % turnaroundViews.size() && !slot.versions[slot.current].front.isEmpty() &&
                              slot.versions[slot.current].front != frontOf(i);
        c.note = outdated ? "otro frente" : QString();
        ready += has;
        uses[i]->setEnabled(has);
        const auto keys = drawingKeys(c.row, c.view);
        const bool replaces = has && std::ranges::any_of(keys, [&](const auto &k) { return scene.refs.contains(k); });
        uses[i]->setText(viewLabel(c.view) + (!has ? " · falta" : replaces ? " · reemplaza la actual" : ""));
        if (has && uses[i]->isChecked())
            ++used, replaced += replaces;
    }
    summary->setText(QString("Las láminas del cuerpo sin ropa no se tocan.%1 Puedes deshacer el cambio.")
                         .arg(replaced ? QString(" Se reemplazan %1.").arg(replaced) : QString()));
    static_cast<StepStar *>(steps[0])->complete = !origin.isNull();
    static_cast<StepStar *>(steps[1])->complete = ready == slots_.size();
    for (int i = 0; i < steps.size(); ++i) {
        steps[i]->setChecked(i == step);
        steps[i]->setEnabled(!waiting && (i == 0 || !origin.isNull()));
        steps[i]->update();
    }
    side->setCurrentIndex(step);
    side->setEnabled(!waiting);
    settings->setEnabled(!waiting);
    settings->setVisible(step < 2);
    stage->setCurrentIndex(step == 0 ? 0 : step == 1 && closeUp && drawn ? 2 : 1);
    title->setText(QString(current.row == "head" ? "Cabeza · " : "Cuerpo · ") + viewLabel(current.view));
    look->setEnabled(drawn);
    look->setText(closeUp && drawn ? "Volver a las ocho vistas" : "Ver de cerca y marcar");
    fixes->setPlaceholderText(plate->marks.isEmpty() ? "Describe el cambio, o arrastra sobre la imagen para señalar dónde."
                                                     : "1: sin guante\n2: la bota más alta");
    fix->setEnabled(drawn && !fixes->toPlainText().trimmed().isEmpty());
    redo->setText(drawn ? "Otra versión · 1 imagen" : "Dibujar · 1 imagen");
    redo->setEnabled(isFront || !frontOf(cell).isEmpty());
    redo->setToolTip(redo->isEnabled() ? QString() : "Dibuja primero el frente: las demás vistas salen de él");
    const auto fronts = missing(true), rest = missing(false);
    advance->setText(step == 0            ? "Pasar a las vistas"
                     : step == 2          ? QString("Usar %1 en el modelo").arg(used == 1 ? "1 vista" : QString("%1 vistas").arg(used))
                     : !fronts.isEmpty()  ? "Dibujar los frentes · " + images(fronts.size())
                     : !rest.isEmpty()    ? "Completar las vistas · " + images(rest.size())
                                          : QString("Llevar al modelo"));
    advance->setEnabled(!waiting && (step == 0 ? !origin.isNull() : step == 1 || used > 0));
    skip->setEnabled(!waiting);
    cancel->setVisible(waiting && pending);
    board->update();
}
void ReferenceStudio::openOrigin(const QString &path) {
    try {
        const auto image = readPlate(path);
        require(QDir().mkpath(folder), "No se pudo crear la carpeta de la mesa");
        // The table keeps its own copy, because the original can move.
        auto file = path;
        if (QFileInfo(path).absolutePath() != QFileInfo(folder).absoluteFilePath())
            file = saveProposal(folder, "general", "front", image);
        originFile = QFileInfo(file).fileName();
        origin = source->image = image;
        source->update();
        const auto colors = mainColors(image, 6);
        QPixmap strip(300, 24);
        strip.fill(Qt::transparent);
        QPainter p(&strip);
        for (int i = 0; i < colors.size(); ++i)
            p.fillRect(i * 50, 0, 46, 24, colors[i]);
        p.end();
        swatches->setPixmap(strip);
        message->clear();
        remember();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
    refresh();
}
void ReferenceStudio::openDrawing(int cell, const QString &path) {
    try {
        const auto &c = board->cells[cell];
        addVersion(cell, saveProposal(folder, c.row == "head" ? "hair" : "body", c.view, readPlate(path)));
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void ReferenceStudio::addVersion(int cell, const QString &path, bool fixed) {
    auto &slot = slots_[cell];
    // A fix keeps the front of the drawing that it comes from.
    const auto front = fixed && slot.current >= 0       ? slot.versions[slot.current].front
                       : cell % turnaroundViews.size() ? frontOf(cell)
                                                       : QString();
    slot.versions << Version{QFileInfo(path).fileName(), front};
    slot.current = slot.versions.size() - 1;
    showCell(cell);
    remember();
    if (cell == board->selected)
        select(cell);
    else
        refresh();
}
ImageRequest ReferenceStudio::request(const Job &job) const {
    ImageRequest r;
    r.quality = quality->currentData().toString();
    const auto kept = keep->toPlainText().trimmed();
    const QString facts = kept.isEmpty() ? QString() : "No puede cambiar: " + kept + ". ";
    if (job.cell < 0) {
        const auto words = idea->toPlainText().trimmed();
        require(!words.isEmpty(), "Describe al personaje para dibujarlo");
        r.size = "1536x1024";
        r.prompt = "Hoja de diseño de un personaje de videojuego, anime semirrealista. El mismo personaje adulto y vestido, "
                   "repetido en una sola lámina: cuerpo entero de frente, cuerpo entero de espalda y un retrato grande. Al lado, "
                   "detalles de la ropa y el calzado. Fondo liso y claro, luz pareja, sin texto. " + facts + words;
        return r;
    }
    const auto &cell = board->cells[job.cell];
    const bool head = cell.row == "head";
    const auto view = viewLabel(cell.view).toLower();
    if (job.fix) {
        require(!plate->image.isNull(), "Esta vista no tiene dibujo");
        r.guides << plate->image;
        r.prompt = "Corrige este dibujo de referencia. Conserva todo lo que no se menciona: personaje, encuadre, escala, pose, "
                   "fondo y colores. ";
        if (!plate->marks.isEmpty()) {
            r.guides << plate->annotated();
            r.prompt += "La segunda guía es el mismo dibujo con recuadros dorados numerados que señalan dónde cambiar. "
                        "No dibujes los recuadros ni los números. ";
        }
        r.prompt += facts + "Cambios: " + fixes->toPlainText().trimmed();
        return r;
    }
    require(!origin.isNull(), "Elige primero la imagen de origen");
    r.guides << origin;
    r.prompt = "Vista de referencia para modelar en 3D al personaje de la primera guía. Conserva su identidad, su cabello, su ropa, "
               "sus materiales y sus asimetrías. ";
    int n = 1;
    if (const auto front = frontOf(job.cell); job.cell % turnaroundViews.size() && !front.isEmpty()) {
        r.guides << board->cells[job.cell - job.cell % turnaroundViews.size()].drawing;
        r.prompt += QString("La guía %1 es el frente ya aprobado: mismo diseño, mismas alturas y misma escala. ").arg(++n);
    }
    if (!cell.model.isNull()) {
        r.guides << cell.model;
        r.prompt += QString("La guía %1 es el modelo 3D en esta vista: copia exactamente su encuadre, su escala, su pose y sus "
                            "proporciones, pero no su aspecto ni su fondo. ").arg(++n);
    }
    r.prompt += head ? "Solo la cabeza y el cuello, con el peinado completo dentro de la imagen y expresión neutra. "
                     : "Cuerpo entero y vestido, de la cabeza a los pies, con las manos y el calzado completos. ";
    r.prompt += "Proyección ortográfica, " + view +
                (cell.view == "side"        ? ", con la nariz hacia la izquierda de la imagen"
                 : cell.view == "sideRight" ? ", con la nariz hacia la derecha de la imagen"
                 : cell.view == "back"      ? ", sin que se vea el rostro"
                                            : "") +
                ". Una sola figura centrada, fondo gris claro liso, luz pareja, sin sombras en el suelo ni texto. ";
    if (const auto colors = colorNames(origin); !colors.isEmpty())
        r.prompt += "Paleta: " + colors + ". ";
    r.prompt += facts;
    return r;
}
void ReferenceStudio::start(QList<Job> jobs) {
    if (waiting || pending || jobs.isEmpty())
        return;
    try {
        request(jobs.first()); // Says what is missing before asking for the key
        queue = jobs;
        planned = jobs.size();
        key->use([this](QString token) { next(token); });
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void ReferenceStudio::next(const QString &token) {
    for (auto &cell : board->cells)
        cell.busy = false;
    if (queue.isEmpty()) {
        setBusy(false);
        return;
    }
    const auto job = queue.takeFirst();
    try {
        pending = requestImage(network, token, request(job));
    } catch (const std::exception &e) {
        queue.clear();
        setBusy(false);
        if (!validApiKey(token))
            settings->header->setChecked(true);
        message->setText(QString::fromUtf8(e.what()));
        return;
    }
    if (job.cell >= 0)
        board->cells[job.cell].busy = true;
    message->setText(QString("Dibujando la imagen %1 de %2…").arg(planned - queue.size()).arg(planned));
    setBusy(true);
    connect(pending, &QNetworkReply::finished, this, [this, job, token] {
        auto *reply = std::exchange(pending, nullptr);
        reply->deleteLater();
        try {
            const auto image = readImageReply(*reply);
            const auto cell = job.cell < 0 ? ReferenceBoard::Cell{} : board->cells[job.cell];
            const auto file = saveProposal(folder, job.cell < 0 ? "general" : cell.row == "head" ? "hair" : "body",
                                           job.cell < 0 ? "front" : cell.view, image);
            if (job.cell < 0)
                openOrigin(file);
            else
                addVersion(job.cell, file, job.fix);
            message->setText(queue.isEmpty() ? QString("Listo. Las imágenes están en %1").arg(folder) : QString());
        } catch (const std::exception &e) {
            // What is already drawn stays. The rest is not asked, to spend nothing on the same error.
            queue.clear();
            message->setText(QString::fromUtf8(e.what()));
        }
        next(token);
    });
}
void ReferenceStudio::setBusy(bool on) {
    waiting = on;
    refresh();
}
QList<ReferenceStudio::Drawing> ReferenceStudio::drawings() const {
    QList<Drawing> list;
    if (skipped)
        return list;
    for (int i = 0; i < board->cells.size(); ++i)
        if (const auto &c = board->cells[i]; !c.drawing.isNull() && uses[i]->isChecked())
            list << Drawing{c.row, c.view, c.drawing};
    return list;
}
void ReferenceStudio::remember() const {
    J cells;
    for (int i = 0; i < slots_.size(); ++i) {
        A list;
        for (const auto &version : slots_[i].versions)
            list << J{{"file", version.file}, {"front", version.front}};
        if (!list.isEmpty())
            cells[board->cells[i].row + "_" + board->cells[i].view] = J{{"versions", list}, {"current", slots_[i].current}};
    }
    QSaveFile file(QDir(folder).filePath(memoryFile));
    if (QDir().mkpath(folder) && file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(J{{"origin", originFile}, {"idea", idea->toPlainText()}, {"keep", keep->toPlainText()}, {"views", cells}}).toJson());
        file.commit();
    }
}
void ReferenceStudio::recall() {
    QFile file(QDir(folder).filePath(memoryFile));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto j = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    // Only names inside the folder of the table.
    const auto known = [this](const QString &name) {
        return !name.isEmpty() && QFileInfo(name).fileName() == name && QFile::exists(QDir(folder).filePath(name));
    };
    idea->setPlainText(j["idea"].toString());
    keep->setPlainText(j["keep"].toString());
    const auto views = j["views"].toObject();
    for (int i = 0; i < slots_.size(); ++i) {
        const auto cell = views[board->cells[i].row + "_" + board->cells[i].view].toObject();
        auto &slot = slots_[i];
        for (const auto &item : cell["versions"].toArray()) {
            const auto entry = item.toObject();
            if (known(entry["file"].toString()))
                slot.versions << Version{entry["file"].toString(), entry["front"].toString()};
        }
        slot.current = slot.versions.isEmpty() ? -1 : std::clamp(cell["current"].toInt(), 0, int(slot.versions.size()) - 1);
        showCell(i);
    }
    if (const auto name = j["origin"].toString(); known(name))
        openOrigin(QDir(folder).filePath(name));
}
void ReferenceStudio::reject() {
    queue.clear();
    if (pending)
        pending->abort();
    if (!originFile.isEmpty() || !idea->toPlainText().trimmed().isEmpty())
        remember();
    QDialog::reject();
}
} // namespace deylam
