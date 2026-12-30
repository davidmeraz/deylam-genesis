#include "hub.h"
#include "newcharacter.h"
#include "referenceplate.h"
#include "theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr auto markFile = "personaje.json";
const QStringList stepKeys{"base", "references", "assembly", "modeling"};
constexpr int StepRole = Qt::UserRole + 1, DateRole = Qt::UserRole + 2;
QString dateText(const QDateTime &date) {
    const auto days = date.date().daysTo(QDate::currentDate());
    return days == 0 ? "Hoy, " + date.toString("H:mm") : days == 1 ? QString("Ayer") : QLocale(QLocale::Spanish).toString(date, "d MMM yyyy");
}
void drawStar(QPainter &p, QPointF center, double size, bool full) {
    QPainterPath star;
    for (int i = 0; i < 8; ++i) {
        const double angle = i * M_PI / 4, r = i % 2 ? size * .3 : size;
        const QPointF at = center + QPointF(std::sin(angle), -std::cos(angle)) * r;
        i ? star.lineTo(at) : star.moveTo(at);
    }
    star.closeSubpath();
    p.setPen(QPen(QColor(full ? themeGold : themeSilver), 1));
    p.setBrush(full ? QBrush(QColor(themeGold)) : Qt::NoBrush);
    p.drawPath(star);
}
// Picture over the whole card, with the name and its way below.
class CardPainter final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {196, 262}; }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        p->save();
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QRectF card = QRectF(option.rect).adjusted(6, 6, -6, -6), top(card.topLeft(), QSizeF(card.width(), card.height() - 56));
        const bool selected = option.state & QStyle::State_Selected;
        QPainterPath shape;
        shape.addRoundedRect(card, 6, 6);
        p->fillPath(shape, option.palette.base());
        p->setClipPath(shape);
        const auto picture = index.data(Qt::DecorationRole).value<QPixmap>();
        if (!picture.isNull()) {
            // The whole height, so nobody loses the head.
            const QSizeF size(top.height() * picture.width() / picture.height(), top.height());
            QRectF area({}, size);
            area.moveCenter(top.center());
            p->setClipRect(top, Qt::IntersectClip);
            p->drawPixmap(area, picture, picture.rect());
            p->setClipPath(shape);
        } else
            drawStar(*p, top.center(), 26, index.data(StepRole).toInt() < 0);
        const QRectF text(card.left() + 10, top.bottom() + 6, card.width() - 20, 22);
        auto face = option.font;
        face.setBold(true);
        p->setFont(face);
        p->setPen(selected ? QColor(themeGold) : option.palette.color(QPalette::Text));
        p->drawText(text, Qt::AlignVCenter, QFontMetrics(face).elidedText(index.data().toString(), Qt::ElideRight, int(text.width())));
        p->setFont(option.font);
        p->setPen(option.palette.color(QPalette::PlaceholderText));
        const auto below = text.translated(0, 22);
        const int step = index.data(StepRole).toInt();
        if (step >= 0 && step < ModelingStep) {
            for (int i = 0; i < journeyLabels.size(); ++i)
                drawStar(*p, {below.left() + 6 + i * 16, below.center().y()}, 6, i < step);
            p->setPen(QColor(themeGold));
            p->drawText(below.adjusted(70, 0, 0, 0), Qt::AlignVCenter, journeyLabels[step]);
        } else
            p->drawText(below, Qt::AlignVCenter, index.data(DateRole).toString());
        p->setClipping(false);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(selected ? QColor(themeGold) : option.palette.color(QPalette::Mid), selected ? 2 : 1));
        p->drawPath(shape);
        p->restore();
    }
};
QListWidget *cardList(const char *id) {
    auto *list = new QListWidget;
    list->setObjectName(id);
    list->setItemDelegate(new CardPainter(list));
    list->setViewMode(QListView::IconMode);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    list->setUniformItemSizes(true);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    return list;
}
QListWidgetItem *card(const QString &label, const QImage &picture, int step, const QString &date) {
    auto *item = new QListWidgetItem(label);
    if (!picture.isNull())
        item->setData(Qt::DecorationRole, QPixmap::fromImage(picture));
    item->setData(StepRole, step);
    item->setData(DateRole, date);
    return item;
}
QLabel *label(const QString &words, bool quiet = true) {
    auto *l = new QLabel(words);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    if (quiet)
        l->setObjectName("sub");
    return l;
}
QPushButton *button(const QString &words, const char *id, bool primary = false) {
    auto *b = new QPushButton(words);
    b->setObjectName(id);
    b->setAutoDefault(false);
    if (primary) {
        b->setProperty("primary", true);
        b->setMinimumHeight(42);
    }
    return b;
}
} // namespace
QString journeyText(int step) {
    return QString("Nuevo personaje · paso %1 de %2 · %3").arg(step + 1).arg(journeyLabels.size()).arg(journeyLabels[step]);
}
int journeyStep(const QString &folder) {
    QFile file(QDir(folder).filePath(markFile));
    if (!file.open(QIODevice::ReadOnly))
        return ModelingStep;
    const int step = stepKeys.indexOf(QJsonDocument::fromJson(file.readAll()).object()["step"].toString());
    return step < 0 ? int(ModelingStep) : step;
}
void setJourneyStep(const QString &folder, int step) {
    QSaveFile file(QDir(folder).filePath(markFile));
    require(file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(J{{"step", stepKeys.at(step)}}).toJson()) > 0 && file.commit(),
            "No se pudo guardar el paso del personaje");
}
QString projectName(QString name) {
    static const QRegularExpression unsafe(R"([/\\:*?"<>|\x00-\x1f])");
    name = name.trimmed().replace(unsafe, "-");
    while (name.startsWith('.'))
        name.remove(0, 1);
    return name.trimmed();
}
QList<ProjectEntry> listProjects(const QString &root) {
    QList<ProjectEntry> list;
    for (const auto &folder : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFileInfoList files;
        QDirIterator walk(folder.filePath(), {"*.dgen"}, QDir::Files, QDirIterator::Subdirectories);
        while (walk.hasNext())
            files << walk.nextFileInfo();
        if (files.isEmpty())
            continue;
        std::ranges::sort(files, [](const auto &a, const auto &b) { return a.lastModified() > b.lastModified(); });
        ProjectEntry entry{folder.fileName(), folder.filePath(), {}, {}, files.first().lastModified(), journeyStep(folder.filePath())};
        for (const auto &file : std::as_const(files))
            entry.scenes << file.filePath();
        // The scene with the name of the folder is the working one.
        const auto own = folder.filePath() + "/" + folder.fileName() + ".dgen";
        entry.scene = entry.scenes.contains(own) ? own : entry.scenes.first();
        list << entry;
    }
    std::ranges::sort(list, [](const auto &a, const auto &b) { return a.modified > b.modified; });
    return list;
}
Hub::Hub(QString where, Actions given) : root(std::move(where)), actions(std::move(given)) {
    setObjectName("hub");
    setWindowTitle("Inicio · Deylam Genesis");
    resize(1120, 720);
    auto *columns = new QHBoxLayout(this);
    auto *left = new QVBoxLayout;
    columns->addLayout(left, 1);
    auto *head = label("Tus personajes", false);
    head->setObjectName("hubTitle");
    left->addWidget(head);
    cards = cardList("hubProjects");
    left->addWidget(cards, 1);
    auto *side = new QWidget;
    side->setFixedWidth(300);
    columns->addWidget(side);
    auto *right = new QVBoxLayout(side);
    title = label({}, false);
    title->setObjectName("hubTitle");
    right->addWidget(title);
    state = label({});
    right->addWidget(state);
    scenes = new QListWidget;
    scenes->setObjectName("hubScenes");
    scenes->setTextElideMode(Qt::ElideMiddle);
    right->addWidget(scenes, 1);
    message = label({}, false);
    message->hide();
    right->addWidget(message);
    enter = button({}, "hubEnter", true);
    right->addWidget(enter);
    auto *other = button("Abrir otro archivo…", "hubBrowse");
    auto *close = button("Ir al editor", "hubClose");
    right->addWidget(other);
    right->addWidget(close);
    // One missing picture at a time, so the window answers between them.
    drawing.setInterval(150);
    connect(&drawing, &QTimer::timeout, this, [this] { drawNext(); });
    connect(cards, &QListWidget::currentRowChanged, this, [this](int row) { select(row); });
    connect(cards, &QListWidget::itemActivated, this, [this] { enterProject(); });
    connect(scenes, &QListWidget::itemActivated, this,
            [this](QListWidgetItem *item) { actions.open(item->data(Qt::UserRole).toString(), ModelingStep); });
    connect(enter, &QPushButton::clicked, this, [this] { enterProject(); });
    connect(other, &QPushButton::clicked, this, [this] { actions.browse(); });
    connect(close, &QPushButton::clicked, this, [this] { actions.leave(); });
}
void Hub::say(const QString &words) {
    message->setText(words);
    message->setVisible(!words.isEmpty());
}
void Hub::reload() {
    say({});
    const int row = cards->currentRow();
    const auto before = row > 0 && row <= projects.size() ? projects[row - 1].folder : QString();
    projects = listProjects(root);
    int chosen = projects.isEmpty() ? 0 : 1;
    {
        const QSignalBlocker block(cards);
        cards->clear();
        cards->addItem(card("Nuevo personaje", {}, -1, "Base, dibujos y piezas"));
        for (int i = 0; i < projects.size(); ++i) {
            const auto &p = projects[i];
            cards->addItem(card(p.name, actions.picture(p.scene, false), p.step, dateText(p.modified)));
            if (p.folder == before)
                chosen = i + 1;
        }
        cards->setCurrentRow(chosen);
    }
    select(chosen);
    pendingCard = 1;
    drawing.start();
}
void Hub::drawNext() {
    while (pendingCard <= projects.size() && cards->item(pendingCard)->data(Qt::DecorationRole).isValid())
        ++pendingCard;
    if (!isVisible() || pendingCard > projects.size()) {
        drawing.stop();
        return;
    }
    if (QApplication::activeModalWidget())
        return;
    try {
        if (const auto image = actions.picture(projects[pendingCard - 1].scene, true); !image.isNull())
            cards->item(pendingCard)->setData(Qt::DecorationRole, QPixmap::fromImage(image));
    } catch (const std::exception &) {
        // A project that cannot be read keeps its star. Opening it says why.
    }
    ++pendingCard;
}
void Hub::select(int row) {
    say({});
    scenes->clear();
    const bool make = row <= 0;
    scenes->setVisible(!make);
    if (make) {
        title->setText("Nuevo personaje");
        state->setText("1. Elige el cuerpo base.\n2. Dibuja sus vistas a partir de una imagen o una descripción.\n"
                       "3. Arma rostro, cabello, ropa y colores con tu biblioteca.\n4. Modela lo que lo hace único sobre los dibujos.\n\n"
                       "Puedes cerrar en cualquier paso y seguir otro día.");
        enter->setText("Elegir la base");
        return;
    }
    const auto &p = projects[row - 1];
    title->setText(p.name);
    state->setText(p.step < ModelingStep ? "Sigue en " + journeyLabels[p.step] + "."
                                         : QString("%1 · %2").arg(dateText(p.modified), p.scenes.size() == 1 ? QString("1 escena") : QString("%1 escenas").arg(p.scenes.size())));
    enter->setText(p.step < ModelingStep ? "Seguir en " + journeyLabels[p.step] : "Abrir " + QFileInfo(p.scene).completeBaseName());
    for (const auto &path : p.scenes) {
        auto *item = new QListWidgetItem(QDir(p.folder).relativeFilePath(path).chopped(5));
        item->setData(Qt::UserRole, path);
        item->setToolTip(dateText(QFileInfo(path).lastModified()) + "\nDoble clic para abrir");
        scenes->addItem(item);
    }
}
void Hub::enterProject() {
    const int row = cards->currentRow();
    if (row <= 0)
        return actions.create();
    const auto p = projects[row - 1]; // Opening can reload the list
    actions.open(p.scene, p.step);
}
BaseDialog::BaseDialog(QWidget *parent, QString where, Render draw, Picture picture, Create make)
    : QDialog(parent), root(std::move(where)), render(std::move(draw)), create(std::move(make)) {
    setObjectName("baseDialog");
    setWindowTitle("Nuevo personaje · Base");
    resize(1120, 720);
    auto *outer = new QVBoxLayout(this);
    outer->addWidget(label(journeyText(BaseStep)));
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    bases = cardList("bases");
    columns->addWidget(bases, 1);
    auto *side = new QWidget;
    side->setFixedWidth(380);
    columns->addWidget(side);
    auto *right = new QVBoxLayout(side);
    right->setContentsMargins(0, 0, 0, 0);
    plate = new ReferencePlate;
    plate->setMinimumHeight(300);
    right->addWidget(plate, 1);
    right->addWidget(label("Se copian su cuerpo, su esqueleto y sus animaciones. El proyecto original no cambia."));
    name = new QLineEdit;
    name->setObjectName("characterName");
    name->setMaxLength(60);
    name->setPlaceholderText("Nombre del personaje");
    right->addWidget(name);
    next = button("Crear y dibujar sus vistas", "createBase", true);
    right->addWidget(next);
    auto *other = button("Partir de otro archivo…", "otherBase");
    right->addWidget(other);
    message = label({}, false);
    outer->addWidget(message);
    // Only the working scene of a project is offered as a base.
    for (const auto &p : listProjects(root))
        if (QFileInfo(p.scene).completeBaseName() == p.name)
            addBase(p.name, p.scene, picture(p.scene));
    for (auto [text, id] : {std::pair{"Cuerpo nuevo · hombre", "male"}, {"Cuerpo nuevo · mujer", "female"}})
        addBase(text, id, QImage(QString(":/assets/bases/%1.png").arg(id)));
    connect(bases, &QListWidget::currentRowChanged, this, [this](int row) { choose(row); });
    connect(name, &QLineEdit::textChanged, this, [this] { next->setEnabled(!loaded.isEmpty() && !projectName(name->text()).isEmpty()); });
    connect(name, &QLineEdit::returnPressed, next, &QPushButton::click);
    connect(next, &QPushButton::clicked, this, [this] { createCharacter(); });
    connect(other, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Elegir cuerpo base", root, "Genesis (*.dgen)");
        if (path.isEmpty())
            return;
        addBase(QFileInfo(path).completeBaseName(), path, projectPreview(path));
        bases->setCurrentRow(bases->count() - 1);
    });
    int first = 0;
    for (int i = 0; i < bases->count(); ++i)
        if (bases->item(i)->text() == "Elfo Base")
            first = i;
    next->setEnabled(false);
    bases->setCurrentRow(first);
    if (loaded.isEmpty())
        choose(first);
    name->setFocus();
}
void BaseDialog::addBase(const QString &text, const QString &base, const QImage &picture) {
    auto *item = card(text, picture, ModelingStep, QFileInfo(base).isAbsolute() ? "Tu proyecto" : "De fábrica");
    item->setData(Qt::UserRole, base);
    bases->addItem(item);
}
void BaseDialog::choose(int row) {
    const auto base = row < 0 ? QString() : bases->item(row)->data(Qt::UserRole).toString();
    if (base == loaded)
        return;
    loaded.clear();
    plate->image = {};
    try {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([] { QGuiApplication::restoreOverrideCursor(); });
        body = buildCharacter({}, characterBase(base));
        loaded = base;
        plate->notice = "Vista previa no disponible";
        if (render)
            plate->image = render(body);
        // Before the editor opens there is nothing to draw with, and the picture of the project is enough.
        if (plate->image.isNull())
            plate->image = bases->item(row)->data(Qt::DecorationRole).value<QPixmap>().toImage();
        if (!plate->image.isNull() && !bases->item(row)->data(Qt::DecorationRole).isValid())
            bases->item(row)->setData(Qt::DecorationRole, QPixmap::fromImage(plate->image.scaledToHeight(480, Qt::SmoothTransformation)));
        message->clear();
    } catch (const std::exception &e) {
        plate->notice = "Este proyecto no puede ser base";
        message->setText(QString::fromUtf8(e.what()));
    }
    plate->update();
    next->setEnabled(!loaded.isEmpty() && !projectName(name->text()).isEmpty());
}
void BaseDialog::createCharacter() {
    const auto label = projectName(name->text());
    if (loaded.isEmpty() || label.isEmpty())
        return;
    const auto folder = root + "/" + label;
    if (QFileInfo::exists(folder)) {
        message->setText("Ya existe un proyecto con ese nombre. Elige otro.");
        return;
    }
    try {
        if (create(body, folder + "/" + label + ".dgen"))
            accept();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
} // namespace deylam
