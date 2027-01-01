#include "references/referenceboard.h"
#include "references/cutout.h"
#include "ui/theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int gutter = 74, gap = 6, caption = 24, stripGap = 14;
QColor gold(int alpha = 255) {
    QColor c(themeAccent);
    c.setAlpha(alpha);
    return c;
}
} // namespace
QString viewLabel(const QString &view) {
    static const QMap<QString, QString> labels{
        {"front", "Frente"}, {"side", "Perfil izquierdo"}, {"sideRight", "Perfil derecho"}, {"back", "Espalda"},
        {"top", "Desde arriba"}, {"happy", "Alegre"}, {"angry", "Enojo"}, {"sad", "Triste"}, {"surprised", "Sorpresa"}, {"closed", "Ojos cerrados"}};
    return labels.value(view, view);
}
QString stripLabel(const QString &row) {
    static const QMap<QString, QString> garments{{"clothes", "Ropa"}, {"cape", "Capa"}, {"belt", "Cinturón"}, {"boots", "Botas"}};
    if (garments.contains(row))
        return garments[row];
    return row == "head" ? "Cabello" : row == "body" ? "Cuerpo" : row == "face" ? "Rostro sin cabello" : "Expresión";
}
ReferenceBoard::ReferenceBoard(const Scene &s) : scene(s) {
    spin.start();
    setObjectName("referenceBoard");
    setFocusPolicy(Qt::StrongFocus);
    for (const auto &row : turnaroundRows) {
        frames[row] = turnaroundFrame(s, row);
        lines[row] = turnaroundLines(s, row);
        for (const auto &view : turnaroundViews(row))
            cells << Cell{row, view, {}, {}, {}, {}, false};
    }
}
void ReferenceBoard::setDrawing(int cell, const QImage &image) {
    auto &c = cells[cell];
    c.drawing = image;
    if (!image.isNull())
        c.place = drawingFrame(scene, c.row, image);
    update();
}
int ReferenceBoard::pageOf(const QString &row) {
    return std::min(2, int(turnaroundRows.indexOf(row)) / 2);
}
QList<QStringList> ReferenceBoard::strips(int page) {
    if (page == 2)
        return {{"clothes", "cape"}, {"belt", "boots"}};
    return {{turnaroundRows[page * 2]}, {turnaroundRows[page * 2 + 1]}};
}
int ReferenceBoard::cellOf(const QString &row, const QString &view) const {
    for (int i = 0; i < cells.size(); ++i)
        if (cells[i].row == row && (view.isEmpty() || cells[i].view == view))
            return i;
    return -1;
}
QRect ReferenceBoard::cellRect(int cell) const {
    const auto all = strips(pageOf(cells[cell].row));
    const int rows = all.size();
    int strip = 0, column = 0, columns = 0;
    for (int i = 0; i < rows; ++i) {
        int count = 0;
        for (const auto &row : all[i]) {
            if (row == cells[cell].row)
                strip = i, column = count + cell - cellOf(row);
            count += turnaroundViews(row).size();
        }
        columns = std::max(columns, count);
    }
    const int wide = (width() - gutter - (columns - 1) * gap) / columns;
    const int tall = (height() - rows * caption - (rows - 1) * stripGap) / rows;
    const int side = std::max(40, std::min(wide, tall));
    const int left = gutter + (width() - gutter - columns * side - (columns - 1) * gap) / 2;
    const int top = (height() - rows * (side + caption) - (rows - 1) * stripGap) / 2;
    return {left + column * (side + gap), top + strip * (side + caption + stripGap), side, side};
}
int ReferenceBoard::cellAt(QPoint point) const {
    for (int i = 0; i < cells.size(); ++i)
        if (pageOf(cells[i].row) == page && cellRect(i).adjusted(0, 0, 0, caption).contains(point))
            return i;
    return -1;
}
void ReferenceBoard::updateBusy() {
    for (int i = 0; i < cells.size(); ++i)
        if (cells[i].busy && pageOf(cells[i].row) == page)
            update(cellRect(i));
}
void ReferenceBoard::paintCircle(QPainter &p, const QRectF &rect, const Cell &c) const {
    const double size = std::min(76., rect.width() * .34);
    QRectF ring(0, 0, size, size);
    ring.moveCenter(rect.center());
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(gold(55), 5));
    p.drawEllipse(ring);
    if (c.seconds >= 0) {
        // Angles in sixteenths of a degree, clockwise from the top.
        const bool known = c.progress >= 0;
        const int from = known ? 90 : 90 - int(spin.elapsed() * 360 / 1200 % 360);
        p.setPen(QPen(gold(), 5, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ring, from * 16, known ? -int(c.progress * 360 * 16) : -90 * 16);
    }
    p.setPen(gold());
    p.drawText(ring, Qt::AlignCenter, c.seconds >= 0 ? QString("%1 s").arg(c.seconds) : QString("…"));
    p.drawText(QRectF(rect.left(), ring.bottom() + 8, rect.width(), 20), Qt::AlignCenter, c.seconds >= 0 ? "Dibujando" : "En espera");
}
void ReferenceBoard::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    for (int i = 0; i < cells.size(); ++i) {
        const auto &c = cells[i];
        if (pageOf(c.row) != page)
            continue;
        const QRectF rect = cellRect(i);
        const auto frame = frames.value(c.row);
        p.save();
        p.setClipRect(rect);
        p.fillRect(rect, palette().base());
        const bool drawn = !c.drawing.isNull();
        if (drawn) {
            const float scale = rect.height() / frame.height;
            const float h = c.place.height * scale, w = h * c.drawing.width() / c.drawing.height();
            const float y = rect.center().y() - (c.place.anchor.y() - frame.anchor.y()) * scale;
            p.drawImage(QRectF(rect.center().x() - w / 2, y - h / 2, w, h), withoutPaper(c.drawing));
        }
        // Without a drawing the model shows what will be asked.
        const float strength = drawn ? mix : .34f;
        if (!c.model.isNull() && strength > 0) {
            p.setOpacity(strength);
            p.drawImage(rect, c.model);
            p.setOpacity(1);
        }
        if (c.busy) {
            p.fillRect(rect, QColor(10, 11, 13, 150));
            paintCircle(p, rect, c);
        }
        p.restore();
        const bool active = i == selected;
        QPen border(active ? gold() : drawn ? QColor(themeSilver).darker(170) : palette().color(QPalette::Mid), active ? 2 : 1,
                    drawn || active ? Qt::SolidLine : Qt::DashLine);
        p.setPen(border);
        p.setBrush(Qt::NoBrush);
        p.drawRect(rect);
        const QRectF below(rect.left() + 2, rect.bottom() + 2, rect.width() - 4, caption - 2);
        p.setPen(active ? gold() : palette().color(QPalette::Text));
        p.drawText(below, Qt::AlignLeft | Qt::AlignVCenter,
                   isGarment(c.row) ? stripLabel(c.row) + " · " + (c.view == "side" ? "Perfil" : viewLabel(c.view)) : viewLabel(c.view));
        p.setPen(c.note.isEmpty() ? palette().color(QPalette::PlaceholderText) : gold());
        p.drawText(below, Qt::AlignRight | Qt::AlignVCenter, !c.note.isEmpty() ? c.note : drawn ? QString() : QString("falta"));
    }
    // Heights over the whole strip, so a view that does not match stands out.
    for (const auto &key : strips(page)[0] + strips(page)[1]) {
        const auto views = turnaroundViews(key);
        // From above there are no heights to match.
        const int from = cellOf(key), count = views.size() - views.contains("top");
        const QRectF first = cellRect(from), last = cellRect(from + count - 1);
        const auto frame = frames.value(key);
        for (const auto &line : lines.value(key)) {
            const float y = first.center().y() - (line.y - frame.anchor.y()) * first.height() / frame.height;
            if (y < first.top() || y > first.bottom())
                continue;
            p.setPen(QPen(gold(120), 1, Qt::DotLine));
            p.drawLine(QPointF(first.left() - 6, y), QPointF(last.right(), y));
            if (key == "cape" || key == "boots") // Not the first of its strip
                continue;
            p.setPen(gold(210));
            p.drawText(QRectF(first.left() - gutter, y - 9, gutter - 10, 18), Qt::AlignRight | Qt::AlignVCenter, line.label);
        }
    }
}
void ReferenceBoard::mousePressEvent(QMouseEvent *event) {
    const int cell = cellAt(event->pos());
    if (cell < 0)
        return;
    selected = cell;
    update();
    if (chosen)
        chosen(cell);
}
void ReferenceBoard::mouseDoubleClickEvent(QMouseEvent *event) {
    if (cellAt(event->pos()) == selected && opened)
        opened(selected);
}
void ReferenceBoard::keyPressEvent(QKeyEvent *event) {
    const int across = event->key() == Qt::Key_Left ? -1 : event->key() == Qt::Key_Right ? 1 : 0;
    const int down = event->key() == Qt::Key_Up ? -1 : event->key() == Qt::Key_Down ? 1 : 0;
    if (!across && !down)
        return QWidget::keyPressEvent(event);
    // The closest view that way.
    const auto from = cellRect(selected).center();
    int found = -1, best = 0;
    for (int i = 0; i < cells.size(); ++i) {
        if (i == selected || pageOf(cells[i].row) != page)
            continue;
        const auto way = cellRect(i).center() - from;
        const int ahead = across ? way.x() * across : way.y() * down, aside = std::abs(across ? way.y() : way.x());
        if (ahead <= 0 || (across && aside > 4))
            continue;
        if (const int far = ahead + aside * 2; found < 0 || far < best)
            found = i, best = far;
    }
    if (found < 0)
        return QWidget::keyPressEvent(event);
    selected = found;
    update();
    if (chosen)
        chosen(selected);
}
MarkPlate::MarkPlate() {
    setAcceptDrops(true);
    setMinimumSize(420, 320);
}
QRectF MarkPlate::target() const {
    if (image.isNull())
        return {};
    QRectF area({}, QSizeF(image.size()).scaled(size() - QSize(12, 12), Qt::KeepAspectRatio));
    area.moveCenter(QRectF(rect()).center());
    return area;
}
QPointF MarkPlate::inside(QPointF point) const {
    const auto area = target();
    return {std::clamp((point.x() - area.x()) / area.width(), 0., 1.), std::clamp((point.y() - area.y()) / area.height(), 0., 1.)};
}
void MarkPlate::draw(QPainter &p, const QList<QRectF> &marks, const QRectF &area) {
    const double unit = std::max(1., area.width() / 420);
    auto font = p.font();
    font.setPixelSize(int(15 * unit));
    font.setBold(true);
    p.setFont(font);
    for (int i = 0; i < marks.size(); ++i) {
        const auto &m = marks[i];
        const QRectF r(area.x() + m.x() * area.width(), area.y() + m.y() * area.height(), m.width() * area.width(), m.height() * area.height());
        p.setPen(QPen(gold(), 2 * unit));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
        const QRectF tag(r.topLeft(), QSizeF(20, 20) * unit);
        p.fillRect(tag, gold());
        p.setPen(QColor("#1c1606"));
        p.drawText(tag, Qt::AlignCenter, QString::number(i + 1));
    }
}
QImage MarkPlate::annotated() const {
    auto copy = image.convertToFormat(QImage::Format_ARGB32);
    QPainter p(&copy);
    draw(p, marks, copy.rect());
    return copy;
}
void MarkPlate::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.fillRect(rect(), palette().base());
    if (image.isNull()) {
        p.setPen(QPen(gold(110), 1, Qt::DashLine));
        p.drawRect(rect().adjusted(14, 14, -15, -15));
        p.setPen(palette().color(QPalette::Text));
        p.drawText(rect().adjusted(60, 0, -60, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
        return;
    }
    p.drawImage(target(), withoutPaper(image));
    auto shown = marks;
    if (start)
        shown << QRectF(*start, last).normalized();
    draw(p, shown, target());
}
void MarkPlate::mousePressEvent(QMouseEvent *event) {
    if (!marking || !target().contains(event->position()))
        return;
    const auto at = inside(event->position());
    if (event->button() == Qt::LeftButton && marks.size() < 9)
        start = last = at;
    else if (event->button() == Qt::RightButton)
        for (int i = marks.size() - 1; i >= 0; --i)
            if (marks[i].contains(at)) {
                marks.removeAt(i);
                if (changed)
                    changed();
                break;
            }
    update();
}
void MarkPlate::mouseMoveEvent(QMouseEvent *event) {
    if (start) {
        last = inside(event->position());
        update();
    }
}
void MarkPlate::mouseReleaseEvent(QMouseEvent *event) {
    if (!start || event->button() != Qt::LeftButton)
        return;
    const auto area = QRectF(*start, inside(event->position())).normalized();
    start.reset();
    if (area.width() > .02 && area.height() > .02) {
        marks << area;
        if (changed)
            changed();
    }
    update();
}
void MarkPlate::dragEnterEvent(QDragEnterEvent *event) {
    if (dropped && event->mimeData()->hasUrls() && event->mimeData()->urls().first().isLocalFile())
        event->acceptProposedAction();
}
void MarkPlate::dropEvent(QDropEvent *event) {
    dropped(event->mimeData()->urls().first().toLocalFile());
    event->acceptProposedAction();
}
} // namespace deylam
