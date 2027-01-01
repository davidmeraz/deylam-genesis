#include "projects/projectcards.h"
#include "ui/theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int BelowRole = Qt::UserRole + 1;
constexpr QSize cell{192, 244};
// Show timing without loading any linked asset or sampling rigs while browsing.
QPixmap animationPreview(const QString &file) {
    QFile input(file);
    J data;
    if (input.open(QIODevice::ReadOnly) && input.size() <= 16 * 1024 * 1024)
        data = QJsonDocument::fromJson(input.readAll()).object();
    const auto tracks = data["tracks"].toArray();
    const int frames = data["frames"].toInt();
    QPixmap preview(640, 340);
    preview.fill(QColor("#181a20"));
    QPainter p(&preview);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#323945"));
    for (int x = 42; x <= 600; x += 56)
        p.drawLine(x, 88, x, 258);
    auto xAt = [frames](int frame) { return 42 + qRound(560. * std::clamp(frame / double(std::max(1, frames)), 0., 1.)); };
    for (int i = 0; i < std::min<int>(tracks.size(), 4); ++i) {
        const auto track = tracks.at(i).toObject();
        const int x = xAt(track["start"].toInt()), y = 98 + 40 * i;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(i % 2 ? "#275477" : "#326eb0"));
        p.drawRoundedRect(QRect(x, y, 604 - x, 30), 6, 6);
        p.setBrush(QColor("#ffcf80"));
        for (const auto &key : track["keys"].toArray()) {
            const int k = xAt(key.toObject()["frame"].toInt());
            p.drawPolygon(QPolygon{{k, y+6}, {k+9, y+15}, {k, y+24}, {k-9, y+15}});
        }
    }
    auto font = p.font();
    font.setPixelSize(25);
    p.setFont(font);
    p.setPen(QColor("#c0d5eb"));
    if (tracks.isEmpty())
        p.drawText(preview.rect(), Qt::AlignCenter, frames > 0 ? "Empty timeline" : "Preview unavailable");
    if (frames > 0)
        p.drawText(40, 309, QString("%1 %2   ·   %3 s").arg(tracks.size()).arg(tracks.size() == 1 ? "track" : "tracks")
                   .arg(frames / 30., 0, 'f', 2));
    return preview;
}
void drawStar(QPainter &p, QPointF center, double size, bool full) {
    QPainterPath star;
    for (int i = 0; i < 8; ++i) {
        const double angle = i * M_PI / 4, r = i % 2 ? size * .3 : size;
        const QPointF at = center + QPointF(std::sin(angle), -std::cos(angle)) * r;
        i ? star.lineTo(at) : star.moveTo(at);
    }
    star.closeSubpath();
    p.setPen(QPen(full ? QColor(themeAccent) : QColor(themeSilver), 1));
    p.setBrush(full ? QBrush(QColor(themeAccent)) : Qt::NoBrush);
    p.drawPath(star);
}
class CardPainter final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return cell; }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        p->save();
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QRectF card = QRectF(option.rect).adjusted(5, 5, -5, -5), top(card.topLeft(), QSizeF(card.width(), card.width()));
        const bool selected = option.state & QStyle::State_Selected, hovered = option.state & QStyle::State_MouseOver;
        QPainterPath shape;
        shape.addRoundedRect(card, 7, 7);
        p->fillPath(shape, option.palette.base());
        p->setClipPath(shape);
        if (const auto picture = index.data(Qt::DecorationRole).value<QPixmap>(); !picture.isNull())
            p->drawPixmap(top, picture, QRectF((picture.width() - picture.height()) / 2., 0, picture.height(), picture.height()));
        else
            drawStar(*p, top.center(), 18, false);
        const QRectF text(card.left() + 10, top.bottom() + 5, card.width() - 20, 22);
        auto face = option.font;
        face.setBold(true);
        p->setFont(face);
        p->setPen(selected ? QColor(themeAccent) : option.palette.color(QPalette::Text));
        p->drawText(text, Qt::AlignVCenter, QFontMetrics(face).elidedText(index.data().toString(), Qt::ElideRight, int(text.width())));
        p->setFont(option.font);
        const auto below = text.translated(0, 21);
        p->setPen(option.palette.color(QPalette::PlaceholderText));
        p->drawText(below, Qt::AlignVCenter, index.data(BelowRole).toString());
        p->setClipping(false);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(selected ? QColor(themeAccent) : hovered ? QColor(themeSilver) : option.palette.color(QPalette::Mid).darker(150),
                       selected ? 2 : 1));
        p->drawPath(shape);
        p->restore();
    }
};
// The wheel moves the page, not the scene under the pointer.
class SceneBox final : public QComboBox {
    void wheelEvent(QWheelEvent *event) override { event->ignore(); }
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        if (count() < 2)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().color(QPalette::Text), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF tip(width() - 16, height() / 2. + 2.5);
        p.drawPolyline(QPolygonF{tip + QPointF(-4.5, -4.5), tip, tip + QPointF(4.5, -4.5)});
    }
};
} // namespace
class CardCover final : public QWidget {
  public:
    QPixmap image;
    QString sequence;
    bool drawn = false; // The drawing of the character stays in place of the model
    int step = ModelingStep;

  private:
    void paintEvent(QPaintEvent *) override {
        if (!sequence.isEmpty() && image.isNull())
            image = animationPreview(sequence);
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(0, 0, width(), height() + 10), 9, 9);
        p.setClipPath(clip);
        if (image.isNull()) {
            p.fillRect(rect(), palette().base());
            drawStar(p, QPointF(width(), height()) / 2, 22, false);
        } else {
            p.fillRect(rect(), QColor(24, 26, 32));
            const QSize fitted = image.size().scaled(size(), Qt::KeepAspectRatio);
            const QRect target(QPoint((width() - fitted.width()) / 2, (height() - fitted.height()) / 2), fitted);
            p.drawPixmap(target, image);
        }
        if (step < ModelingStep) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(12, 13, 15, 190));
            p.drawRoundedRect(QRectF(width() - 85, height() - 32, 77, 24), 8, 8);
            for (int i = 0; i < journeyLabels.size(); ++i)
                drawStar(p, {width() - 72. + i * 17, height() - 20.}, 6.5, i < step);
        }
    }
};
ProjectCard::ProjectCard(ProjectEntry entry) : project(std::move(entry)) {
    setObjectName("hubCard");
    setFixedHeight(cardHeight);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    cover = new CardCover;
    cover->drawn = !project.drawing.isEmpty() && cover->image.load(project.drawing);
    if (project.kind == ProjectKind::Animation)
        cover->sequence = project.scene;
    layout->addWidget(cover, 1);
    auto *over = new QVBoxLayout(cover);
    over->setContentsMargins(10, 9, 10, 4);
    auto *top = new QHBoxLayout;
    over->addLayout(top);
    auto *tag = plainLabel(project.kind == ProjectKind::Animation ? QString("Animation")
                           : project.kind == ProjectKind::Base     ? QString("Base")
                           : project.kind == ProjectKind::Object ? (project.scenes.size() == 1 ? QString("Object") : QString("Collection · %1").arg(project.scenes.size()))
                           : project.step < ModelingStep         ? QString("%1 · %2 OF 4").arg(journeyLabels[project.step].toUpper()).arg(project.step + 1)
                                                                 : QString("Character"),
                           false);
    tag->setObjectName("hubTag");
    tag->setWordWrap(false);
    top->addWidget(tag);
    top->addStretch();
    auto *more = new QToolButton;
    more->setObjectName("hubMore");
    more->setText("•••");
    more->setAccessibleName("More actions");
    more->setToolTip("More actions");
    more->setPopupMode(QToolButton::InstantPopup);
    more->setCursor(Qt::PointingHandCursor);
    menu = new QMenu(more);
    more->setMenu(menu);
    top->addWidget(more);
    over->addStretch();
    auto *name = plainLabel(project.name, false);
    name->setObjectName("hubName");
    name->setWordWrap(false);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    name->setToolTip(project.folder);

    auto *body = new QVBoxLayout;
    body->setContentsMargins(11, 7, 11, 10);
    body->setSpacing(7);
    layout->addLayout(body);
    auto *caption = plainLabel(dateText(project.modified), false);
    caption->setObjectName("hubCaption");
    auto *details = new QHBoxLayout;
    body->addLayout(details);
    details->addWidget(name, 1);
    details->addWidget(caption);
    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    body->addLayout(row);
    scenes = new SceneBox;
    scenes->setObjectName("hubScenes");
    scenes->setFocusPolicy(Qt::StrongFocus);
    scenes->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    scenes->setMinimumHeight(30);
    auto order = project.scenes;
    order.removeOne(project.scene);
    order.prepend(project.scene);
    if (project.kind != ProjectKind::Object)
        order = {project.best};
    for (const auto &path : std::as_const(order))
        scenes->addItem(QDir(project.folder).relativeFilePath(path).chopped(5), path);
    scenes->view()->setMinimumWidth(300);
    scenes->setEnabled(order.size() > 1);
    row->addWidget(scenes, 5);
    // Characters and bases give one scene. The others stay in their folder.
    scenes->setHidden(order.size() < 2);
    if (project.kind == ProjectKind::Object && order.size() == 1) {
        auto *sceneName = plainLabel(scenes->currentText(), false);
        sceneName->setObjectName("hubCaption");
        sceneName->setWordWrap(false);
        sceneName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        sceneName->setToolTip(scenes->currentText());
        row->addWidget(sceneName, 5);
    }
    go = plainButton({}, "hubEnter");
    go->setMinimumHeight(30);
    go->setCursor(Qt::PointingHandCursor);
    row->addWidget(go, project.kind == ProjectKind::Base ? 5 : 3);
    connect(go, &QPushButton::clicked, this, [this] { enter(); });
    connect(scenes, &QComboBox::currentIndexChanged, this, [this] {
        refresh();
        changed();
    });
    refresh();
}
QString ProjectCard::scene() const {
    return scenes->currentData().toString();
}
int ProjectCard::step() const {
    return project.kind == ProjectKind::Character && scene() == project.best ? project.step : int(ModelingStep);
}
bool ProjectCard::pictured() const {
    return !cover->image.isNull();
}
void ProjectCard::picture(const QString &path, const QImage &image) {
    if (path != scene() || cover->drawn)
        return;
    cover->image = QPixmap::fromImage(image);
    cover->update();
}
void ProjectCard::refresh() {
    cover->step = step();
    cover->update();
    go->setText(project.kind == ProjectKind::Base ? "Create character" : step() < ModelingStep ? "Continue" : "Open");
    scenes->setToolTip(scenes->currentText());
}
void ProjectCard::mouseDoubleClickEvent(QMouseEvent *) {
    go->click();
}
void ProjectCard::contextMenuEvent(QContextMenuEvent *event) {
    menu->popup(event->globalPos());
}
Shelf::Shelf(const char *id) {
    setObjectName(id);
    setProperty("shelf", true);
    setItemDelegate(new CardPainter(this));
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setResizeMode(QListView::Adjust);
    setUniformItemSizes(true);
    setMouseTracking(true);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setFrameShape(QFrame::NoFrame);
}
QListWidgetItem *Shelf::add(const QString &name, const QString &path, const QString &below) {
    auto *item = new QListWidgetItem(name);
    item->setData(Qt::UserRole, path);
    item->setData(BelowRole, below);
    item->setToolTip(name);
    addItem(item);
    return item;
}
void Shelf::picture(const QString &path, const QImage &image) {
    for (int i = 0; i < count() && !image.isNull(); ++i)
        if (scene(i) == path)
            item(i)->setData(Qt::DecorationRole, QPixmap::fromImage(image));
}
QString Shelf::scene(int row) const {
    return row < 0 || row >= count() ? QString() : item(row)->data(Qt::UserRole).toString();
}
QString dateText(const QDateTime &date) {
    const auto days = date.date().daysTo(QDate::currentDate());
    return days == 0 ? "Today, " + date.toString("H:mm") : days == 1 ? QString("Yesterday") : QLocale(QLocale::English).toString(date, "MMM d, yyyy");
}
QLabel *plainLabel(const QString &words, bool quiet) {
    auto *l = new QLabel(words);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    if (quiet)
        l->setObjectName("sub");
    return l;
}
QPushButton *plainButton(const QString &words, const char *id, bool primary) {
    auto *b = new QPushButton(words);
    b->setObjectName(id);
    b->setAutoDefault(false);
    if (primary) {
        b->setProperty("primary", true);
        b->setMinimumHeight(42);
    }
    return b;
}
} // namespace deylam
