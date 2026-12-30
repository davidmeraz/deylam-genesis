#include "projectcards.h"
#include "theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int StepRole = Qt::UserRole + 1, BelowRole = Qt::UserRole + 2;
constexpr QSize cell{192, 244};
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
            p->drawPixmap(top, picture, picture.rect());
        else
            drawStar(*p, top.center(), 18, false);
        const QRectF text(card.left() + 10, top.bottom() + 5, card.width() - 20, 22);
        auto face = option.font;
        face.setBold(true);
        p->setFont(face);
        p->setPen(selected ? QColor(themeGold) : option.palette.color(QPalette::Text));
        p->drawText(text, Qt::AlignVCenter, QFontMetrics(face).elidedText(index.data().toString(), Qt::ElideRight, int(text.width())));
        p->setFont(option.font);
        const auto below = text.translated(0, 21);
        if (const int step = index.data(StepRole).toInt(); step < ModelingStep) {
            for (int i = 0; i < journeyLabels.size(); ++i)
                drawStar(*p, {below.left() + 6 + i * 15, below.center().y()}, 5.5, i < step);
            p->setPen(QColor(themeGold));
            p->drawText(below.adjusted(66, 0, 0, 0), Qt::AlignVCenter, journeyLabels[step]);
        } else {
            p->setPen(option.palette.color(QPalette::PlaceholderText));
            p->drawText(below, Qt::AlignVCenter, index.data(BelowRole).toString());
        }
        p->setClipping(false);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(selected ? QColor(themeGold) : hovered ? QColor(themeSilver) : option.palette.color(QPalette::Mid).darker(150),
                       selected ? 2 : 1));
        p->drawPath(shape);
        p->restore();
    }
};
} // namespace
Shelf::Shelf(const char *id, bool grow) : grows(grow) {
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
    if (grows) {
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
}
QListWidgetItem *Shelf::add(const QString &name, const QString &path, const QString &below, int step) {
    auto *item = new QListWidgetItem(name);
    item->setData(Qt::UserRole, path);
    item->setData(BelowRole, below);
    item->setData(StepRole, step);
    item->setToolTip(name);
    addItem(item);
    fit();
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
void Shelf::fit() {
    if (!grows)
        return;
    const int columns = std::max(1, (width() - 4) / cell.width());
    setFixedHeight(std::max(1, (count() + columns - 1) / columns) * cell.height() + 6);
}
void Shelf::resizeEvent(QResizeEvent *event) {
    QListWidget::resizeEvent(event);
    fit();
}
void JourneyPath::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    double x = 10;
    for (int i = 0; i < journeyLabels.size(); ++i) {
        auto face = font();
        face.setBold(i == step);
        p.setFont(face);
        drawStar(p, {x, height() / 2.}, i == step ? 9 : 7, i < step || step == ModelingStep);
        p.setPen(i <= step ? QColor(themeGold) : palette().color(QPalette::PlaceholderText));
        const int wide = QFontMetrics(face).horizontalAdvance(journeyLabels[i]);
        p.drawText(QRectF(x + 14, 0, wide + 4, height()), Qt::AlignVCenter, journeyLabels[i]);
        x += wide + 44;
    }
}
QString dateText(const QDateTime &date) {
    const auto days = date.date().daysTo(QDate::currentDate());
    return days == 0 ? "Hoy, " + date.toString("H:mm") : days == 1 ? QString("Ayer") : QLocale(QLocale::Spanish).toString(date, "d MMM yyyy");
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
