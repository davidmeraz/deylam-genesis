#include "animation/clipshelf.h"
#include "project/cover.h"
#include "ui/theme.h"
#include <QtConcurrent>
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int TimeRole = Qt::UserRole + 1, ActiveRole = Qt::UserRole + 2, StepRole = Qt::UserRole + 3;
constexpr int caption = 25;
// What changes the look of the character in every picture.
size_t bodyKey(const Scene &s) {
    size_t key = qHashMulti(0, s.celestial, s.materials, s.anatomy.outfit);
    for (const auto &mesh : s.meshes)
        key = qHashMulti(key, mesh.name, mesh.visible, mesh.color.rgba(),
                         qHashBits(mesh.points.constData(), size_t(mesh.points.size()) * sizeof(V)));
    return key;
}
class ClipPainter final : public QStyledItemDelegate {
    const ClipPictures &pictures;

  public:
    ClipPainter(const ClipPictures &source, QObject *parent) : QStyledItemDelegate(parent), pictures(source) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return static_cast<const QListView *>(parent())->gridSize();
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        p->save();
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const bool active = index.data(ActiveRole).toBool(), hovered = option.state & QStyle::State_MouseOver,
                   selected = option.state & QStyle::State_Selected && option.state & QStyle::State_HasFocus;
        const QRectF card = QRectF(option.rect).adjusted(3, 3, -3, -3);
        const QRectF picture = card.adjusted(0, 0, 0, -caption);
        QPainterPath shape;
        shape.addRoundedRect(card, 6, 6);
        p->fillPath(shape, QColor(tone("#1d1f25", "#f7f7f8")));
        p->setClipPath(shape);
        p->fillRect(picture, QColor("#22252d"));
        const auto frames = pictures.frames(index.data(Qt::UserRole).toString());
        const int step = hovered ? index.data(StepRole).toInt() : -1;
        if (!frames.empty()) {
            const auto &frame = frames[step < 0 ? frames.size() / 3 : step % frames.size()];
            const double aspect = picture.width() / picture.height(), wide = std::min<double>(frame.width(), frame.height() * aspect),
                         high = wide / aspect;
            p->drawPixmap(picture, frame, QRectF((frame.width() - wide) / 2, (frame.height() - high) / 2, wide, high));
        } else {
            p->setPen(QColor("#9298a6"));
            p->drawText(picture, Qt::AlignCenter, "…");
        }
        auto small = option.font;
        small.setPointSizeF(small.pointSizeF() * .82);
        const auto time = index.data(TimeRole).toString();
        const double width = QFontMetricsF(small).horizontalAdvance(time) + 10;
        const QRectF badge(picture.right() - width - 5, picture.bottom() - 21, width, 16);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(10, 12, 17, 185));
        p->drawRoundedRect(badge, 4, 4);
        p->setFont(small);
        p->setPen(QColor("#e8eaf0"));
        p->drawText(badge, Qt::AlignCenter, time);
        if (step >= 0 && !frames.empty())
            p->fillRect(QRectF(picture.left(), picture.bottom() - 2, picture.width() * (step % frames.size() + 1) / frames.size(), 2),
                        QColor(themeGold));
        const QRectF text(card.left() + 7, picture.bottom(), card.width() - 14, caption);
        auto face = option.font;
        face.setBold(active);
        p->setFont(face);
        p->setPen(active ? QColor(tone("#edc978", "#774f19")) : option.palette.color(QPalette::Text));
        p->drawText(text, Qt::AlignVCenter, QFontMetrics(face).elidedText(index.data().toString(), Qt::ElideRight, int(text.width())));
        p->setClipping(false);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(active                ? QColor(themeGold)
                       : hovered || selected ? QColor(themeSilver)
                                             : QColor(tone("#34373f", "#c6c9d0")),
                       active ? 2 : 1));
        p->drawPath(shape);
        p->restore();
    }
};
} // namespace
ClipPictures::ClipPictures() {
    delay.setSingleShot(true);
    // Several edits in a row draw the clip once.
    delay.setInterval(350);
    connect(&delay, &QTimer::timeout, this, [this] { advance(); });
    connect(&worker, &QFutureWatcher<QList<QImage>>::finished, this, [this] {
        // A clip that cannot be drawn keeps an empty strip and is not tried again until it changes.
        if (worker.future().isResultReadyAt(0))
            for (const auto &image : worker.result())
                job.frames << QPixmap::fromImage(image);
        strips.insert(current, std::exchange(job, {}));
        if (ready)
            ready(current);
        if (!delay.isActive())
            advance();
    });
}
ClipPictures::~ClipPictures() {
    worker.disconnect(this);
    worker.cancel();
    worker.waitForFinished();
}
bool ClipPictures::fresh(const QString &name) const {
    const auto strip = strips.constFind(name);
    return strip != strips.cend() && strip->body == body && strip->clip == wanted.value(name);
}
void ClipPictures::request(const Scene &s) {
    wanted.clear();
    first = s.clipName;
    if (motionReady(s)) {
        for (auto it = s.clips.cbegin(); it != s.clips.cend(); ++it)
            wanted.insert(it.key(), it.value());
        if (duration(s.motion))
            wanted.insert(first, s.motion);
        for (auto &clip : wanted) {
            clip.frame = 0;
            // Every clip follows the joints of the one on screen, as when it is chosen.
            if (duration(s.motion)) {
                clip.rig.pivots = s.motion.rig.pivots;
                clip.rig.autoFit = s.motion.rig.autoFit;
                clip.rig.adaptiveFeet = s.motion.rig.adaptiveFeet;
            }
        }
        body = bodyKey(s);
    }
    strips.removeIf([this](auto it) { return !wanted.contains(it.key()); });
    if (std::ranges::all_of(wanted.keys(), [this](const QString &name) { return fresh(name); })) {
        delay.stop();
        scene = {};
        return;
    }
    scene = s;
    delay.start();
}
void ClipPictures::advance() {
    if (worker.isRunning())
        return;
    auto names = wanted.keys();
    if (names.removeOne(first))
        names.prepend(first);
    for (const auto &name : std::as_const(names)) {
        if (fresh(name))
            continue;
        current = name;
        job = {wanted.value(name), body, {}};
        worker.setFuture(QtConcurrent::run([s = scene, clip = job.clip](QPromise<QList<QImage>> &promise) {
            try {
                promise.addResult(clipImages(s, clip, count, size, [&] { return promise.isCanceled(); }));
            } catch (const std::exception &) {
                promise.addResult(QList<QImage>{});
            }
        }));
        return;
    }
    scene = {};
}
ClipShelf::ClipShelf(const ClipPictures &source) : pictures(source) {
    setObjectName("savedClips");
    setAccessibleName("Animaciones del proyecto");
    setItemDelegate(new ClipPainter(source, this));
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setResizeMode(QListView::Adjust);
    setUniformItemSizes(true);
    setMouseTracking(true);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn); // The columns must not change with the number of cards
    setFrameShape(QFrame::NoFrame);
    setMinimumHeight(120);
    clock.setInterval(90);
    connect(&clock, &QTimer::timeout, this, [this] {
        auto *item = itemAt(viewport()->mapFromGlobal(QCursor::pos()));
        if (!item || !isVisible())
            return clock.stop();
        item->setData(StepRole, ++step);
    });
    connect(this, &QListWidget::itemEntered, this, [this](QListWidgetItem *item) {
        step = 0;
        item->setData(StepRole, 0);
        clock.start();
    });
    const auto open = [this](QListWidgetItem *item) {
        // The choice can rebuild the cards while the view still handles the click.
        QTimer::singleShot(0, this, [this, name = item->data(Qt::UserRole).toString()] {
            if (choose)
                choose(name);
        });
    };
    connect(this, &QListWidget::itemClicked, this, open);
    connect(this, &QListWidget::itemActivated, this, open);
}
void ClipShelf::show(const QList<Card> &list, const QString &active, const QString &empty) {
    notice = empty;
    if (cards != list) {
        cards = list;
        const int position = verticalScrollBar()->value();
        clear();
        for (const auto &card : list) {
            auto *item = new QListWidgetItem(card.title);
            item->setData(Qt::UserRole, card.name);
            item->setData(TimeRole, card.time);
            item->setToolTip(card.hint);
            addItem(item);
        }
        doItemsLayout();
        verticalScrollBar()->setValue(position);
    }
    for (int i = 0; i < count(); ++i) {
        const bool current = item(i)->data(Qt::UserRole).toString() == active;
        if (item(i)->data(ActiveRole).toBool() != current) {
            item(i)->setData(ActiveRole, current);
            if (current)
                scrollToItem(item(i));
        }
    }
    viewport()->update();
}
void ClipShelf::resizeEvent(QResizeEvent *event) {
    const int room = viewport()->width() - 4, columns = std::max(1, room / 112), wide = room / columns;
    setGridSize({wide, std::min(170, wide * 11 / 10) + caption});
    QListWidget::resizeEvent(event);
}
void ClipShelf::paintEvent(QPaintEvent *event) {
    QListWidget::paintEvent(event);
    if (count())
        return;
    QPainter p(viewport());
    p.setPen(palette().color(QPalette::PlaceholderText));
    p.drawText(viewport()->rect().adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap, notice);
}
void ClipShelf::leaveEvent(QEvent *event) {
    clock.stop();
    viewport()->update();
    QListWidget::leaveEvent(event);
}
void ClipShelf::contextMenuEvent(QContextMenuEvent *event) {
    auto *item = itemAt(event->pos());
    const auto name = item ? item->data(Qt::UserRole).toString() : QString();
    if (name.isEmpty())
        return;
    QMenu menu(this);
    auto *open = menu.addAction("Abrir");
    auto *forget = menu.addAction("Quitar de la lista");
    const auto *picked = menu.exec(event->globalPos());
    if (picked == open && choose)
        choose(name);
    else if (picked == forget && remove)
        remove(name);
}
} // namespace deylam
