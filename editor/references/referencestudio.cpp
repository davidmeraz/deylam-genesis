#include "references/referencestudio.h"
#include "references/cutout.h"
#include "references/apikeyfield.h"
#include "references/intelligence.h"
#include "references/referenceboard.h"
#include "ui/section.h"
#include "references/sunburst.h"
#include "ui/theme.h"
#include <QtConcurrent>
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
        const QColor color = isEnabled() ? QColor(isChecked() || complete ? themeAccent : themeSilver) : palette().color(QPalette::Disabled, QPalette::Text);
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
// Folder names of the files that a view saves.
QString target(const ReferenceBoard::Cell &cell) {
    return cell.row == "head" ? "hair" : cell.row == "body" || isGarment(cell.row) ? "body" : "face";
}
QString colorNames(const QImage &image) {
    QStringList names;
    for (const auto &color : mainColors(image, 6))
        names << color.name();
    return names.join(", ");
}
} // namespace
QImage tableOrigin(const QString &folder) {
    QFile file(QDir(folder).filePath(memoryFile));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto name = QJsonDocument::fromJson(file.readAll()).object()["origin"].toString();
    return name.isEmpty() || QFileInfo(name).fileName() != name ? QImage() : QImage(QDir(folder).filePath(name));
}
ReferenceStudio::ReferenceStudio(QWidget *parent, const Scene &s, QString where, QNetworkAccessManager &manager)
    : QDialog(parent), scene(s), folder(std::move(where)), network(manager) {
    setObjectName("referenceStudio");
    setWindowTitle("Mesa de referencias");
    resize(1240, 880);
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
    source->notice = "Describe a tu personaje y dibuja un ejemplo. Si ya tienes una imagen, suéltala aquí.";
    source->dropped = [this](QString path) { openOrigin(path); };
    board = new ReferenceBoard(scene);
    slots_.resize(board->cells.size());
    plate = new MarkPlate;
    plate->setObjectName("closeUp");
    auto *first = new QWidget;
    auto *sample = new QVBoxLayout(first);
    sample->setContentsMargins(0, 0, 0, 0);
    sample->addWidget(source, 1);
    gallery = new QListWidget;
    gallery->setObjectName("examples");
    gallery->setViewMode(QListView::IconMode);
    gallery->setFlow(QListView::LeftToRight);
    gallery->setWrapping(false);
    gallery->setMovement(QListView::Static);
    gallery->setIconSize({96, 72});
    gallery->setFixedHeight(100);
    gallery->hide();
    sample->addWidget(gallery);
    connect(gallery, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < examples.size() && examples[row] != originFile)
            openOrigin(QDir(folder).filePath(examples[row]));
    });
    stage->addWidget(first);
    auto *views = new QWidget;
    auto *sheets = new QVBoxLayout(views);
    sheets->setContentsMargins(0, 0, 0, 0);
    pages = new QTabBar;
    pages->setObjectName("boardPages");
    pages->setExpanding(false);
    pages->setDrawBase(false);
    for (int i = 0; i < 3; ++i)
        pages->addTab({});
    sheets->addWidget(pages);
    sheets->addWidget(board, 1);
    connect(pages, &QTabBar::currentChanged, this, [this](int page) {
        if (page != board->page)
            select(board->cellOf(page == 2 ? "clothes" : page ? "face" : "head"));
    });
    stage->addWidget(views);
    stage->addWidget(plate);
    QtConcurrent::blockingMap(board->cells, [this](ReferenceBoard::Cell &cell) { cell.model = turnaroundImage(scene, cell.row, cell.view); });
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
        accept();
    });
    cancel = button("Detener", "stop");
    right->addWidget(cancel);
    progress = new QProgressBar;
    progress->setObjectName("drawingProgress");
    progress->setTextVisible(false);
    progress->setFixedHeight(8);
    progress->hide();
    outer->addWidget(progress);
    clock.setInterval(60);
    connect(&clock, &QTimer::timeout, this, [this] { tick(); });
    message = text({}, false);
    message->setObjectName("referenceMessage");
    outer->addWidget(message);
    connect(advance, &QPushButton::clicked, this, [this] {
        if (step == 2) {
            remember();
            return accept();
        }
        const auto cells = missing(step == 0 ? Fronts : next());
        if (step == 0) {
            // Approving the example draws only the fronts, to look at them before the rest.
            showStep(1);
            if (cells.isEmpty())
                return;
        }
        if (!cells.isEmpty() && ReferenceBoard::pageOf(board->cells[cells.first()].row) != board->page)
            select(cells.first());
        if (cells.isEmpty()) {
            if (!guided)
                return showStep(2);
            remember();
            return accept();
        }
        QList<Job> jobs;
        for (int cell : cells)
            jobs << Job{cell, false};
        start(jobs);
    });
    connect(cancel, &QPushButton::clicked, this, [this] { stop(); });
    board->chosen = [this](int cell) { select(cell); };
    board->opened = [this](int) {
        if (look->isEnabled() && !closeUp)
            look->click();
    };
    plate->changed = [this] { refresh(); };
    recall();
    // Ready before the first look, instead of one after another while painting.
    QtConcurrent::blockingMap(board->cells, [](ReferenceBoard::Cell &cell) { withoutPaper(cell.drawing); });
    setBusy(false);
    select(0);
    showStep(origin.isNull() ? 0 : 1);
}
void ReferenceStudio::guide(const QString &journey) {
    way->setText(journey);
    way->show();
    skip->show();
    guided = true;
    fromModel->hide(); // A bare base is no example
    steps[2]->hide();
    refresh();
}
void ReferenceStudio::buildSteps(QVBoxLayout *outer) {
    auto *row = new QHBoxLayout;
    row->addStretch();
    const QStringList names{"Ejemplo", "Vistas", "Al modelo"};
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
    auto *words = new QHBoxLayout;
    box->addLayout(words);
    words->addWidget(text("El cuerpo ya lo da el modelo. Describe lo demás."), 1);
    auto *random = button("Idea al azar", "randomIdea");
    random->setToolTip("Combina oficio, rostro, cabello, ropa y paleta. No usa la API.");
    words->addWidget(random);
    writeIdea = button("Completar con IA", "writeIdea");
    const auto field = [&](const QString &name, const char *id, const QString &hint, int height) {
        box->addWidget(text(name));
        auto *edit = new QPlainTextEdit;
        edit->setObjectName(id);
        edit->setPlaceholderText(hint);
        edit->setTabChangesFocus(true);
        edit->setFixedHeight(height);
        box->addWidget(edit);
        return edit;
    };
    idea = field("Quién es", "idea", "Un guardián del bosque, serio y joven.", 50);
    box->addWidget(writeIdea);
    connect(writeIdea, &QPushButton::clicked, this, [this] { write(); });
    face = field("Rostro", "ideaFace", "Forma, ojos, cejas, marcas.", 50);
    hair = field("Cabello", "ideaHair", "Largo, peinado, color.", 50);
    clothes = field("Vestimenta", "ideaClothes", "Prendas, calzado, materiales y colores.", 76);
    connect(random, &QPushButton::clicked, this, [this] {
        const auto made = characterIdea(QRandomGenerator::global()->generate());
        idea->setPlainText(made.who);
        for (auto *edit : {face, hair, clothes})
            edit->clear();
        propose(made);
    });
    keep = field("Lo que no puede cambiar", "keep", "La cicatriz va en la mejilla izquierda.", 50);
    drawOrigin = button({}, "drawOrigin");
    box->addWidget(drawOrigin);
    exampleFixes = field("Qué cambiar del ejemplo", "exampleFixes", "El pelo más largo y sin capa.", 50);
    fixOrigin = button("Corregir el ejemplo · 1 imagen", "fixOrigin");
    box->addWidget(fixOrigin);
    for (auto *edit : {idea, face, hair, clothes, keep, exampleFixes})
        connect(edit, &QPlainTextEdit::textChanged, this, [this] { refresh(); });
    auto *row = new QHBoxLayout;
    box->addLayout(row);
    auto *open = button("Abrir imagen…", "openOrigin");
    fromModel = button("Usar mi modelo", "originFromModel");
    fromModel->setToolTip("Toma como ejemplo el personaje abierto, tal como está");
    row->addWidget(open);
    row->addWidget(fromModel);
    swatches = new QLabel;
    swatches->setObjectName("swatches");
    swatches->setToolTip("Colores que encontró Genesis en el ejemplo");
    swatches->setFixedHeight(28);
    box->addWidget(swatches);
    box->addStretch();
    connect(open, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Elegir la imagen de ejemplo", {}, "Imágenes (*.png *.jpg *.jpeg *.webp)");
        if (!path.isEmpty())
            openOrigin(path);
    });
    connect(fromModel, &QPushButton::clicked, this, [this] {
        const auto &view = board->cells[board->cellOf("body")].model;
        try {
            openOrigin(saveProposal(folder, "general", "front", view));
        } catch (const std::exception &e) {
            message->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(drawOrigin, &QPushButton::clicked, this, [this] { start({Job{}}); });
    connect(fixOrigin, &QPushButton::clicked, this, [this] { start({Job{-1, true}}); });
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
    wardrobe = new QWidget;
    auto *garments = new QGridLayout(wardrobe);
    garments->setContentsMargins(0, 0, 0, 4);
    garments->addWidget(text("Prendas que lleva. Solo se piden las marcadas."), 0, 0, 1, 2);
    for (const QString row : {"clothes", "cape", "belt", "boots"}) {
        auto *wears = new QCheckBox(stripLabel(row));
        wears->setObjectName("wears_" + row);
        wears->setChecked(true);
        const int n = worn.size();
        garments->addWidget(wears, 1 + n / 2, n % 2);
        worn[row] = wears;
        connect(wears, &QCheckBox::clicked, this, [this] {
            remember();
            refresh();
        });
    }
    box->addWidget(wardrobe);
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
    auto *page = new QScrollArea;
    page->setWidgetResizable(true);
    page->setFrameShape(QFrame::NoFrame);
    page->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *list = new QWidget;
    page->setWidget(list);
    auto *box = new QVBoxLayout(list);
    box->setContentsMargins(0, 0, 0, 0);
    box->addWidget(text("Cada dibujo queda detrás del modelo, a su misma escala, para tallar y peinar sobre él."));
    for (int i = 0; i < board->cells.size(); ++i) {
        const auto &cell = board->cells[i];
        if (i == board->cellOf(cell.row))
            box->addWidget(text(stripLabel(cell.row), false));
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
        message->setText("Dibuja o abre primero un ejemplo.");
        wanted = 0;
    }
    if (wanted != step)
        closeUp = false;
    step = wanted;
    refresh();
}
void ReferenceStudio::select(int cell) {
    board->selected = cell;
    board->page = ReferenceBoard::pageOf(board->cells[cell].row);
    pages->setCurrentIndex(board->page);
    fixes->clear();
    plate->marks.clear();
    const QSignalBlocker block(versions);
    versions->clear();
    for (const auto &version : slots_[cell].versions) {
        const QImage picture(QDir(folder).filePath(version.file));
        versions->addItem(new QListWidgetItem(QIcon(QPixmap::fromImage(cutout(picture).scaled(144, 144, Qt::KeepAspectRatio, Qt::SmoothTransformation))), {}));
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
int ReferenceStudio::guideOf(int cell) const {
    const auto &c = board->cells[cell];
    if (c.row == "expression")
        return board->cellOf("face");
    if (c.view != "front")
        return board->cellOf(c.row);
    if (isGarment(c.row))
        return board->cellOf("body");
    return c.row == "face" ? board->cellOf("head") : -1;
}
ReferenceStudio::Round ReferenceStudio::roundOf(int cell) const {
    const auto &c = board->cells[cell];
    if (c.row == "expression")
        return Expressions;
    if (isGarment(c.row))
        return c.view == "front" ? Garments : GarmentViews;
    if (c.row == "face")
        return c.view == "front" ? Views : Faces;
    return c.view == "front" ? Fronts : Views;
}
QString ReferenceStudio::frontOf(int cell) const {
    const int guide = guideOf(cell);
    if (guide < 0)
        return {};
    const auto &front = slots_[guide];
    return front.current < 0 ? QString() : front.versions[front.current].file;
}
bool ReferenceStudio::stale(int cell) const {
    const auto &slot = slots_[cell];
    return slot.current >= 0 && !slot.versions[slot.current].example.isEmpty() && slot.versions[slot.current].example != originFile;
}
QString ReferenceStudio::description() const {
    QStringList parts;
    for (auto [name, edit] : {std::pair{"Personaje", idea}, {"Rostro", face}, {"Cabello", hair}, {"Vestimenta", clothes}})
        if (const auto words = edit->toPlainText().trimmed(); !words.isEmpty())
            parts << QString("%1: %2.").arg(name, words.endsWith('.') ? words.chopped(1) : words);
    return parts.join(' ');
}
CharacterIdea ReferenceStudio::openParts() const {
    const auto part = [](const QPlainTextEdit *edit, const QString &ours) {
        const auto words = edit->toPlainText().trimmed();
        return words == ours ? QString() : words;
    };
    return {idea->toPlainText().trimmed(), part(face, proposed.face), part(hair, proposed.hair), part(clothes, proposed.clothes),
            part(keep, proposed.keep)};
}
void ReferenceStudio::propose(const CharacterIdea &made) {
    const auto written = openParts();
    for (auto [edit, before, words, ours] : {std::tuple{face, &written.face, &made.face, &proposed.face},
                                             {hair, &written.hair, &made.hair, &proposed.hair},
                                             {clothes, &written.clothes, &made.clothes, &proposed.clothes},
                                             {keep, &written.keep, &made.keep, &proposed.keep}})
        if (before->isEmpty() && !words->isEmpty()) {
            *ours = words->trimmed();
            // As one edit, so Ctrl+Z brings the previous words back.
            QTextCursor all(edit->document());
            all.select(QTextCursor::Document);
            all.insertText(*ours);
        }
}
void ReferenceStudio::write() {
    if (waiting)
        return;
    key->use([this](QString token) {
        try {
            writing = requestIdea(network, token, openParts());
        } catch (const std::exception &e) {
            if (!validApiKey(token))
                settings->header->setChecked(true);
            setBusy(false);
            return message->setText(QString::fromUtf8(e.what()));
        }
        progress->setRange(0, 0);
        progress->show();
        setBusy(true);
        message->setText("Escribiendo la descripción…");
        connect(writing, &QNetworkReply::finished, this, [this] {
            auto *reply = std::exchange(writing, nullptr);
            reply->deleteLater();
            progress->hide();
            try {
                propose(readIdeaReply(*reply));
                message->setText("Revisa la descripción y cambia lo que quieras antes de dibujar.");
                remember();
            } catch (const std::exception &e) {
                message->setText(QString::fromUtf8(e.what()));
            }
            setBusy(false);
        });
    });
}
ReferenceStudio::Round ReferenceStudio::next() const {
    if (missing(Fronts).isEmpty())
        for (int wanted = Views; wanted < Rounds; ++wanted) {
            const auto cells = missing(Round(wanted));
            if (std::ranges::any_of(cells, [this](int i) { return ReferenceBoard::pageOf(board->cells[i].row) == board->page; }))
                return Round(wanted);
        }
    int wanted = Fronts;
    while (wanted < Rounds && missing(Round(wanted)).isEmpty())
        ++wanted;
    return Round(wanted);
}
QList<int> ReferenceStudio::missing(Round wanted) const {
    QList<int> cells;
    for (int i = 0; i < slots_.size(); ++i)
        if (const auto *wears = worn.value(board->cells[i].row); roundOf(i) == wanted && (!wears || wears->isChecked()) &&
                                                                 (slots_[i].current < 0 || stale(i)))
            cells << i;
    return cells;
}
void ReferenceStudio::refresh() {
    const int cell = board->selected;
    const auto &current = board->cells[cell];
    const bool drawn = !current.drawing.isNull(), isFront = guideOf(cell) < 0;
    int ready = 0, wanted = 0, used = 0, replaced = 0, left[3]{};
    for (int i = 0; i < slots_.size(); ++i) {
        auto &c = board->cells[i];
        const bool has = !c.drawing.isNull();
        const auto &slot = slots_[i];
        const bool outdated = has && guideOf(i) >= 0 && !slot.versions[slot.current].front.isEmpty() &&
                              slot.versions[slot.current].front != frontOf(i);
        c.note = stale(i) ? "otro ejemplo" : outdated ? "otro frente" : QString();
        const auto *wears = worn.value(c.row);
        const bool asked = !wears || wears->isChecked();
        if (!asked && !has)
            c.note = "no lleva";
        wanted += asked;
        ready += asked && has && !stale(i);
        left[ReferenceBoard::pageOf(c.row)] += asked && (!has || stale(i));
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
    static_cast<StepStar *>(steps[1])->complete = ready == wanted;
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
    title->setText(stripLabel(current.row) + " · " + viewLabel(current.view));
    wardrobe->setVisible(board->page == 2);
    for (int i = 0; i < 3; ++i) {
        const auto name = QString(i == 2 ? "Prendas" : i ? "Rostro y expresión" : "Cabello y cuerpo");
        pages->setTabText(i, left[i] ? QString(left[i] == 1 ? "%1 · falta %2" : "%1 · faltan %2").arg(name).arg(left[i]) : name);
    }
    look->setEnabled(drawn);
    look->setText(closeUp && drawn ? "Volver a las vistas" : "Ver de cerca y marcar");
    fixes->setPlaceholderText(plate->marks.isEmpty() ? "Describe el cambio, o arrastra sobre la imagen para señalar dónde."
                                                     : "1: sin guante\n2: la bota más alta");
    fix->setEnabled(drawn && !fixes->toPlainText().trimmed().isEmpty());
    redo->setText(drawn ? "Otra versión · 1 imagen" : "Dibujar · 1 imagen");
    redo->setEnabled(isFront || !frontOf(cell).isEmpty());
    redo->setToolTip(redo->isEnabled() ? QString() : current.row == "face" && current.view == "front" ? "Dibuja primero el frente con cabello: el rostro sale de él"
                                           : isGarment(current.row) && current.view == "front" ? "Dibuja primero el frente del cuerpo: las prendas salen de él"
                                                             : "Dibuja primero el frente: las demás vistas salen de él");
    const auto fronts = missing(Fronts);
    const auto following = next();
    static const QStringList asks{"Dibujar los frentes", "Completar las vistas", "Completar el rostro", "Dibujar las expresiones", "Dibujar las prendas", "Completar las prendas"};
    const bool described = !description().isEmpty(), sampled = !origin.isNull();
    drawOrigin->setText(sampled ? "Otro ejemplo · 1 imagen" : "Dibujar un ejemplo · 1 imagen");
    drawOrigin->setEnabled(described);
    const auto parts = openParts();
    const bool room = parts.face.isEmpty() || parts.hair.isEmpty() || parts.clothes.isEmpty() || parts.keep.isEmpty();
    const bool again = !proposed.face.isEmpty() || !proposed.hair.isEmpty() || !proposed.clothes.isEmpty() || !proposed.keep.isEmpty();
    writeIdea->setEnabled(room && !parts.who.isEmpty());
    writeIdea->setText(again ? "Otra propuesta con IA" : "Completar con IA");
    writeIdea->setToolTip(parts.who.isEmpty() ? "Escribe primero quién es"
                          : room             ? "Describe el rostro, el cabello, la vestimenta y lo que no puede cambiar. Lo que escribiste tú no se toca. "
                                               "Usa la API, con un costo mucho menor que el de una imagen."
                                             : "Todo lo escribiste tú. Borra una parte para que la proponga");
    if (drawOrigin->property("primary").toBool() == sampled) { // One golden button at a time
        drawOrigin->setProperty("primary", !sampled);
        drawOrigin->style()->unpolish(drawOrigin);
        drawOrigin->style()->polish(drawOrigin);
    }
    fixOrigin->setEnabled(sampled && !exampleFixes->toPlainText().trimmed().isEmpty());
    skip->setText(ready ? "Seguir con estos dibujos" : "Seguir sin dibujos");
    advance->setText(step == 0            ? fronts.isEmpty() ? QString("Pasar a las vistas") : "Me gusta · dibujar los frentes · " + images(fronts.size())
                     : step == 2          ? QString("Usar %1 en el modelo").arg(used == 1 ? "1 vista" : QString("%1 vistas").arg(used))
                     : following < Rounds ? asks[following] + " · " + images(missing(following).size())
                     : guided             ? QString("Crear el personaje")
                                          : QString("Llevar al modelo"));
    advance->setEnabled(!waiting && (step == 0 ? !origin.isNull() : step == 1 || used > 0));
    skip->setEnabled(!waiting);
    cancel->setVisible(waiting && (!flights.isEmpty() || delayed || writing));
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
        const QSignalBlocker block(gallery);
        if (!examples.contains(originFile)) {
            examples << originFile;
            gallery->addItem(new QListWidgetItem(QIcon(QPixmap::fromImage(withoutPaper(image).scaled(192, 144, Qt::KeepAspectRatio, Qt::SmoothTransformation))), {}));
        }
        gallery->setCurrentRow(examples.indexOf(originFile));
        gallery->setVisible(examples.size() > 1);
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
        addVersion(cell, saveProposal(folder, target(c), c.row == "expression" ? "front" : c.view, readPlate(path)));
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void ReferenceStudio::addVersion(int cell, const QString &path, bool fixed) {
    auto &slot = slots_[cell];
    // A fix keeps the front of the drawing that it comes from.
    const auto front = fixed && slot.current >= 0       ? slot.versions[slot.current].front
                                                : frontOf(cell);
    const auto example = fixed && slot.current >= 0 ? slot.versions[slot.current].example : originFile;
    slot.versions << Version{QFileInfo(path).fileName(), front, example};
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
        if (job.fix) {
            require(!origin.isNull(), "Dibuja o abre primero un ejemplo");
            r.guides << origin;
            r.size = "1536x1024";
            r.prompt = "Corrige esta hoja de diseño. Conserva todo lo que no se menciona: personaje, cuerpo, poses, distribución, "
                       "fondo y colores. " + facts + "Cambios: " + exampleFixes->toPlainText().trimmed();
            return r;
        }
        const auto words = description();
        require(!words.isEmpty(), "Describe al personaje para dibujarlo");
        r.size = "1536x1024";
        r.prompt = "Hoja de diseño de un personaje de videojuego, anime semirrealista. El mismo personaje adulto y vestido, "
                   "repetido en una sola lámina: cuerpo entero de frente, cuerpo entero de espalda y un retrato grande. Al lado, "
                   "detalles de la ropa y el calzado. Fondo liso y claro, luz pareja, sin texto. ";
        if (const auto &body = board->cells[board->cellOf("body")].model; !body.isNull()) {
            r.guides << body;
            r.prompt += "La guía es el cuerpo base en 3D: respeta su estatura, su complexión, sus proporciones y el largo de sus "
                        "brazos y piernas. Diseña solo el rostro, el cabello y la ropa, y no copies su aspecto de maniquí ni su fondo. ";
        }
        r.prompt += facts + words;
        return r;
    }
    const auto &cell = board->cells[job.cell];
    const bool bald = cell.row == "face" || cell.row == "expression";
    const auto view = cell.row == "expression" ? QString("frente") : viewLabel(cell.view).toLower();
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
    require(!origin.isNull(), "Dibuja o abre primero un ejemplo");
    r.guides << origin;
    r.prompt = "Vista de referencia para modelar en 3D al personaje de la primera guía. Conserva su identidad, su cabello, su ropa, "
               "sus materiales y sus asimetrías. ";
    if (bald)
        r.prompt = "Estudio del rostro para modelar en 3D al personaje de la primera guía, sin nada de cabello en la cabeza: cráneo liso y "
                   "despejado, sin gorro, capucha ni accesorios. Conserva su identidad: forma del rostro, ojos, cejas, nariz, boca, orejas, "
                   "color de piel, vello facial y marcas. ";
    static const QMap<QString, QString> pieces{
        {"clothes", "la ropa que va bajo la capa: camisa o túnica, mangas y pantalón, completos y a la vista. Sin capa, cinturón, accesorios ni calzado"},
        {"cape", "la capa o el manto, con su capucha, sus bordes y sus adornos. Sin ninguna otra prenda"},
        {"belt", "el cinturón de cerca, con su hebilla y todo lo que cuelga de él: bolsas, frascos, libros o herramientas. Sin ninguna otra prenda"},
        {"boots", "el calzado de cerca, con su suela, sus costuras y sus cierres. Los dos pies y ninguna otra prenda"}};
    const bool garment = isGarment(cell.row);
    if (garment)
        r.prompt = "Estudio de una sola prenda para modelarla en 3D: " + pieces.value(cell.row) +
                   ". Es la que lleva el personaje de la primera guía: conserva su diseño, sus materiales, sus colores y sus asimetrías. "
                   "Se ve puesta sobre un cuerpo invisible: sin piel, cabeza, manos ni maniquí. Lo que en las guías queda tapado, "
                   "complétalo de forma coherente. ";
    int n = 1;
    if (!frontOf(job.cell).isEmpty()) {
        const auto &guide = board->cells[guideOf(job.cell)];
        r.guides << guide.drawing;
        r.prompt += (bald && guide.row == "head" ? QString("La guía %1 es su frente ya aprobado, con cabello: es el mismo rostro, con los rasgos en el "
                                                           "mismo lugar y a la misma escala. ")
                     : garment && guide.row == "body" ? QString("La guía %1 es el personaje vestido, de frente: la prenda queda en el mismo lugar del cuerpo. ")
                                                 : QString("La guía %1 es el frente ya aprobado: mismo diseño, mismas alturas y misma escala. ")).arg(++n);
    }
    // The dressed body from the same side shows what the front of the garment does not.
    if (garment && cell.view != "front")
        if (const auto &dressed = board->cells[board->cellOf("body", cell.view)].drawing; !dressed.isNull()) {
            r.guides << dressed;
            r.prompt += QString("La guía %1 es el personaje vestido en esta misma vista. ").arg(++n);
        }
    if (!cell.model.isNull()) {
        r.guides << cell.model;
        r.prompt += QString("La guía %1 es el modelo 3D en esta vista: copia exactamente su encuadre, su escala, su pose y sus "
                            "proporciones, pero no su aspecto ni su fondo. ").arg(++n);
    }
    static const QMap<QString, QString> feelings{
        {"happy", "alegre: sonrisa abierta, mejillas elevadas y ojos algo entrecerrados"},
        {"angry", "enojado: cejas bajas y juntas, mirada dura y boca tensa"},
        {"sad", "triste: cejas elevadas por dentro, mirada baja y comisuras caídas"},
        {"surprised", "sorprendido: ojos muy abiertos, cejas altas y boca abierta"},
        {"closed", "sereno, con los ojos cerrados y la boca relajada"}};
    r.prompt += cell.row == "expression" ? QString("Solo la cabeza y el cuello. Cambia únicamente la expresión, sin mover el cráneo, las orejas ni el cuello: gesto %1. ")
                                               .arg(feelings.value(cell.view))
                : garment                ? "La prenda completa, con su volumen y su caída. "
                : bald                   ? "Solo la cabeza y el cuello, con las orejas a la vista y expresión neutra. "
                : cell.row == "head"     ? "Solo la cabeza y el cuello, con el peinado completo dentro de la imagen y expresión neutra. "
                                         : "Cuerpo entero y vestido, de la cabeza a los pies, con las manos y el calzado completos. ";
    r.prompt += "Proyección ortográfica, " + view +
                (garment ? (cell.view == "side" ? ", con el frente hacia la izquierda de la imagen" : "")
                 : cell.view == "side"        ? ", con la nariz hacia la izquierda de la imagen"
                 : cell.view == "sideRight" ? ", con la nariz hacia la derecha de la imagen"
                 : cell.view == "back"      ? ", sin que se vea el rostro"
                 : cell.view == "top"       ? ", con la cámara justo encima de la coronilla y la nariz hacia abajo en la imagen. Solo se ve la parte superior de la cabeza, sin hombros"
                                            : "") +
                ". " + (garment ? "Una sola prenda" : "Una sola figura centrada") + ", fondo gris claro liso, luz pareja, sin sombras en el suelo ni texto. ";
    if (const auto colors = colorNames(origin); !colors.isEmpty())
        r.prompt += "Paleta: " + colors + ". ";
    r.prompt += facts;
    return r;
}
void ReferenceStudio::start(QList<Job> jobs) {
    if (waiting || !flights.isEmpty() || delayed || jobs.isEmpty())
        return;
    try {
        request(jobs.first()); // Says what is missing before asking for the key
        key->use([this, jobs](QString token) {
            ++round;
            planned = jobs.size();
            done = 0;
            failure.clear();
            drawing.start();
            setBusy(true);
            QList<QImage> guides;
            for (const auto &job : jobs)
                guides << request(job).guides;
            prepareGuides(guides);
            for (const auto &job : jobs)
                send(job, token);
            if (!flights.isEmpty()) {
                clock.start();
                progress->show();
                tick();
            }
            settle();
        });
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
void ReferenceStudio::tick() {
    // The service does not tell how far it is. The time of the last image gives an estimate.
    const auto usual = pace.value(quality->currentData().toString());
    double total = done;
    for (const auto &flight : std::as_const(flights)) {
        const auto spent = flight.time.elapsed();
        const double part = usual ? std::min(.95, double(spent) / usual) : 0;
        total += part;
        if (flight.job.cell < 0)
            continue;
        auto &cell = board->cells[flight.job.cell];
        cell.seconds = int(spent / 1000);
        cell.progress = usual ? float(part) : -1;
    }
    progress->setRange(0, usual ? 1000 : 0);
    if (usual)
        progress->setValue(int(total * 1000 / planned));
    message->setText((planned == 1 ? QString("Dibujando la imagen") : QString("%1 de %2 imágenes listas").arg(done).arg(planned)) +
                     QString(" · %1 s").arg(drawing.elapsed() / 1000) + (delayed ? " · OpenAI pidió esperar para algunas" : ""));
    board->updateBusy();
}
void ReferenceStudio::send(Job job, const QString &token) {
    if (job.cell >= 0) {
        auto &cell = board->cells[job.cell];
        cell.busy = true;
        cell.seconds = 0;
        cell.progress = -1;
    }
    try {
        auto *reply = requestImage(network, token, request(job));
        Flight flight{job, {}};
        flight.time.start();
        flights.insert(reply, flight);
        connect(reply, &QNetworkReply::finished, this, [this, reply, token] { receive(reply, token); });
    } catch (const std::exception &e) {
        if (!validApiKey(token))
            settings->header->setChecked(true);
        failure = QString::fromUtf8(e.what());
        if (job.cell >= 0)
            board->cells[job.cell].busy = false;
    }
}
void ReferenceStudio::receive(QNetworkReply *reply, const QString &token) {
    auto [job, time] = flights.take(reply);
    reply->deleteLater();
    // An account draws only some images a minute. The ones left out were not charged, and are asked again.
    if (const int wait = retryDelay(*reply); wait && ++job.tries < 4) {
        ++delayed;
        if (job.cell >= 0)
            board->cells[job.cell].seconds = -1;
        QTimer::singleShot(wait * 1000, this, [this, job, token, started = round] {
            if (started != round)
                return;
            --delayed;
            send(job, token);
            settle();
        });
        return tick();
    }
    ++done;
    if (job.cell >= 0)
        board->cells[job.cell].busy = false;
    try {
        const auto image = readImageReply(*reply);
        pace[quality->currentData().toString()] = std::max<qint64>(1, time.elapsed());
        const auto cell = job.cell < 0 ? ReferenceBoard::Cell{} : board->cells[job.cell];
        const auto file = saveProposal(folder, job.cell < 0 ? "general" : target(cell),
                                       job.cell < 0 || cell.row == "expression" ? "front" : cell.view, image);
        if (job.cell < 0)
            openOrigin(file);
        else
            addVersion(job.cell, file, job.fix);
        if (job.cell < 0)
            message->setText("Si te gusta el ejemplo, sigue. Si no, corrígelo o dibuja otro.");
        else if (next() == Views && roundOf(job.cell) == Fronts)
            message->setText("Compara los frentes con tu modelo antes de completar las vistas.");
        else if (next() == Faces && roundOf(job.cell) == Views)
            message->setText("Mira el rostro sin cabello en Rostro y expresión: las demás vistas del rostro salen de él.");
        else if (roundOf(job.cell) == Garments)
            message->setText("Mira el frente de cada prenda antes de completar las demás vistas. Lo que tapa la capa es una propuesta.");
        else
            message->setText(QString("Listo. Las imágenes están en %1").arg(folder));
    } catch (const std::exception &e) {
        failure = QString::fromUtf8(e.what()); // The others go on: they were already asked
    }
    settle();
}
void ReferenceStudio::settle() {
    if (!flights.isEmpty() || delayed)
        return tick();
    clock.stop();
    progress->hide();
    for (auto &cell : board->cells)
        cell.busy = false;
    setBusy(false);
    if (!failure.isEmpty())
        message->setText(failure);
}
void ReferenceStudio::stop() {
    if (writing)
        return writing->abort();
    if (flights.isEmpty() && !delayed)
        return;
    ++round;
    delayed = 0;
    for (auto *reply : flights.keys())
        reply->abort();
    if (failure.isEmpty())
        failure = "Dibujo detenido.";
    settle();
}
void ReferenceStudio::setBusy(bool on) {
    waiting = on;
    refresh();
}
QList<ReferenceStudio::Drawing> ReferenceStudio::drawings() const {
    QList<Drawing> list;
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
            list << J{{"file", version.file}, {"front", version.front}, {"example", version.example}};
        if (!list.isEmpty())
            cells[board->cells[i].row + "_" + board->cells[i].view] = J{{"versions", list}, {"current", slots_[i].current}};
    }
    QStringList left;
    for (auto it = worn.cbegin(); it != worn.cend(); ++it)
        if (!it.value()->isChecked())
            left << it.key();
    QSaveFile file(QDir(folder).filePath(memoryFile));
    if (QDir().mkpath(folder) && file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(J{{"origin", originFile}, {"examples", A::fromStringList(examples)}, {"idea", idea->toPlainText()},
                                   {"face", face->toPlainText()}, {"hair", hair->toPlainText()}, {"clothes", clothes->toPlainText()},
                                   {"keep", keep->toPlainText()}, {"proposed", J{{"face", proposed.face}, {"hair", proposed.hair}, {"clothes", proposed.clothes}, {"keep", proposed.keep}}},
                                   {"withoutGarments", A::fromStringList(left)}, {"views", cells}}).toJson());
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
    face->setPlainText(j["face"].toString());
    hair->setPlainText(j["hair"].toString());
    clothes->setPlainText(j["clothes"].toString());
    keep->setPlainText(j["keep"].toString());
    const auto ours = j["proposed"].toObject();
    proposed = {{}, ours["face"].toString(), ours["hair"].toString(), ours["clothes"].toString(), ours["keep"].toString()};
    for (const auto &row : j["withoutGarments"].toArray())
        if (auto *wears = worn.value(row.toString()))
            wears->setChecked(false);
    const auto views = j["views"].toObject();
    for (int i = 0; i < slots_.size(); ++i) {
        const auto cell = views[board->cells[i].row + "_" + board->cells[i].view].toObject();
        auto &slot = slots_[i];
        for (const auto &item : cell["versions"].toArray()) {
            const auto entry = item.toObject();
            if (known(entry["file"].toString()))
                slot.versions << Version{entry["file"].toString(), entry["front"].toString(), entry["example"].toString()};
        }
        slot.current = slot.versions.isEmpty() ? -1 : std::clamp(cell["current"].toInt(), 0, int(slot.versions.size()) - 1);
        showCell(i);
    }
    const auto name = j["origin"].toString();
    for (const auto &item : j["examples"].toArray())
        if (const auto file = item.toString(); known(file) && !examples.contains(file)) {
            const QSignalBlocker block(gallery);
            examples << file;
            gallery->addItem(new QListWidgetItem(QIcon(QPixmap::fromImage(cutout(QImage(QDir(folder).filePath(file))).scaled(192, 144, Qt::KeepAspectRatio, Qt::SmoothTransformation))), {}));
        }
    if (known(name))
        openOrigin(QDir(folder).filePath(name));
}
void ReferenceStudio::reject() {
    stop();
    if (!originFile.isEmpty() || !description().isEmpty())
        remember();
    QDialog::reject();
}
} // namespace deylam
