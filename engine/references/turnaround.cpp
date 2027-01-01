#include "references/turnaround.h"
#include "project/cover.h"
#include "anatomy/anatomy.h"
#include "references/cutout.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "appearance/strands.h"
namespace deylam {
namespace {
int distance(QRgb a, QRgb b) {
    return std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) + std::abs(qBlue(a) - qBlue(b));
}
std::pair<float, float> modelHeights(const Scene &s) {
    float low = 1e9f, high = -1e9f;
    for (const auto &mesh : s.meshes) {
        if (!mesh.visible)
            continue;
        const auto matrix = mesh.transform.matrix();
        for (const auto &point : mesh.points) {
            const float y = matrix.map(point).y();
            low = std::min(low, y);
            high = std::max(high, y);
        }
    }
    require(low < high, "El personaje no tiene piezas visibles");
    return {low, high};
}
void check(const Scene &s, const QString &row) {
    require(turnaroundRows.contains(row), "Fila de referencias desconocida");
    require(nativeBody(s) && currentMaster(s), "La mesa necesita un personaje nativo sin cambios manuales en la malla");
}
// Seen from above, the body would cover the image under the head. The refined skin stays as it is.
Scene headOnly(const Scene &source) {
    Scene head = characterPreview(source);
    head.anatomy.detailLevel = 0;
    head.anatomy.outfit = {};
    const float height = source.anatomy.params["height"].toDouble() * .01f;
    const float chin = height - height / float(source.anatomy.params["heads"].toDouble());
    for (auto &mesh : head.meshes) {
        if (mesh.name.startsWith("Hair."))
            continue;
        const auto matrix = mesh.transform.matrix();
        mesh.faces.removeIf([&](const Face &face) {
            return std::ranges::any_of(face, [&](int i) { return matrix.map(mesh.points[i]).y() < chin; });
        });
    }
    return head;
}
} // namespace
QStringList turnaroundViews(const QString &row) {
    if (row == "expression")
        return {"happy", "angry", "sad", "surprised", "closed"};
    if (row == "face")
        return {"front", "side", "sideRight", "top"};
    if (row == "clothes" || row == "belt")
        return {"front", "back"};
    if (row == "cape" || row == "boots")
        return {"front", "side", "back"};
    return row == "head" ? QStringList{"front", "side", "sideRight", "back", "top"}
                         : QStringList{"front", "side", "sideRight", "back"};
}
ViewFrame turnaroundFrame(const Scene &s, const QString &row) {
    check(s, row);
    if (row == "belt" || row == "boots") {
        const auto rig = skeleton(s);
        const float floor = modelHeights(s).first, hip = rig[ThighL].y(), knee = rig[KneeL].y();
        // The belt with what hangs from it, or both feet up to the knees.
        const float low = row == "belt" ? hip - (hip - knee) * .4f : floor, high = row == "belt" ? hip + (hip - knee) * .75f : knee;
        return {{0, (low + high) / 2, 0}, (high - low) * 1.2f};
    }
    if (row != "body" && !isGarment(row)) {
        const float unit = headUnit(s.anatomy), height = s.anatomy.params["height"].toDouble() * .01f;
        return {{0, height - 110 * unit, 0}, 350 * unit};
    }
    const auto [low, high] = modelHeights(s);
    return {{0, (low + high) / 2, 0}, (high - low) * 1.16f};
}
QImage turnaroundImage(const Scene &s, const QString &row, const QString &view, int size) {
    const auto frame = turnaroundFrame(s, row);
    const auto draw = [&](const Scene &shown, const QString &side) {
        return sideImage(side == "top" ? headOnly(shown) : shown, side, size, {frame.anchor, frame.height});
    };
    if (row == "head" || row == "body" || isGarment(row))
        return draw(s, view);
    Scene bare = s;
    if (!bare.anatomy.hair.locks.empty())
        execute(bare, {{"command", "strands.clear"}});
    if (row == "face")
        return draw(bare, view);
    if (!bare.anatomy.identity.isEmpty())
        execute(bare, {{"command", "identity.expression"}, {"name", view}});
    return draw(bare, "front");
}
QList<HeightLine> turnaroundLines(const Scene &s, const QString &row) {
    check(s, row);
    const float height = s.anatomy.params["height"].toDouble() * .01f;
    if (row != "body" && !isGarment(row)) {
        const float head = height / s.anatomy.params["heads"].toDouble();
        return {{"Coronilla", height}, {"Ojos", height - head / 2}, {"Mentón", height - head}};
    }
    const auto rig = skeleton(s);
    QList<HeightLine> lines{{"Coronilla", height},
                            {"Hombros", rig[ArmL].y()},
                            {"Cadera", rig[ThighL].y()},
                            {"Rodillas", rig[KneeL].y()},
                            {"Suelo", modelHeights(s).first}};
    const auto frame = turnaroundFrame(s, row);
    lines.removeIf([&](const HeightLine &line) { return std::abs(line.y - frame.anchor.y()) > frame.height / 2; });
    return lines;
}
std::optional<QRectF> figureArea(const QImage &source) {
    if (source.isNull())
        return {};
    const auto image = onPaper(source).scaled(256, 256, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    const int w = image.width(), h = image.height();
    const QRgb corners[] = {image.pixel(2, 2), image.pixel(w - 3, 2), image.pixel(2, h - 3), image.pixel(w - 3, h - 3)};
    for (auto corner : corners)
        if (distance(corner, corners[0]) > 60)
            return {};
    QRect area;
    for (int y = 0; y < h; ++y) {
        int first = -1, last = -1, count = 0;
        for (int x = 0; x < w; ++x)
            if (distance(image.pixel(x, y), corners[0]) > 66)
                first = first < 0 ? x : first, last = x, ++count;
        if (count > 2)
            area |= QRect(QPoint(first, y), QPoint(last, y));
    }
    if (area.isEmpty())
        return {};
    return QRectF(area.x() / double(w), area.y() / double(h), area.width() / double(w), area.height() / double(h));
}
ViewFrame drawingFrame(const Scene &s, const QString &row, const QImage &image) {
    require(!image.isNull(), "Imagen de referencia vacía");
    auto frame = turnaroundFrame(s, row);
    // The frame is square. A wider or taller image keeps its scale around the center.
    frame.height *= std::max(1.f, float(image.height()) / image.width());
    if (row != "body")
        return frame;
    const auto area = figureArea(image);
    // A figure that touches the border is cropped, and a small one is not a full body.
    if (!area || area->height() < .5 || area->top() < .005 || area->bottom() > .995)
        return frame;
    const auto [low, high] = modelHeights(s);
    frame.height = (high - low) / area->height();
    frame.anchor.setY(high - (.5f - area->top()) * frame.height);
    return frame;
}
QStringList drawingKeys(const QString &row, const QString &view) {
    require(turnaroundRows.contains(row) && turnaroundViews(row).contains(view), "Vista de referencia desconocida");
    if (row == "body")
        return {view};
    if (isGarment(row))
        return {"wear_" + row + "_" + view};
    if (row != "head")
        return {row + "_" + view};
    return view == "back" ? QStringList{"hair_back"} : QStringList{"face_" + view, "hair_" + view};
}
void placeDrawing(Scene &s, const QString &row, const QString &view, const QImage &image) {
    const auto keys = drawingKeys(row, view);
    const auto frame = drawingFrame(s, row, image);
    for (const auto &key : keys) {
        Reference reference;
        reference.image = image;
        reference.anchor = frame.anchor;
        reference.height = frame.height;
        s.refs[key] = reference;
        s.refs.remove("mask_" + key);
    }
}
QList<QColor> mainColors(const QImage &source, int count) {
    if (source.isNull())
        return {};
    const auto image = onPaper(source).scaled(96, 96, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    const auto paper = image.pixel(1, 1);
    struct Bin {
        int r = 0, g = 0, b = 0, n = 0;
    };
    QHash<int, Bin> bins;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const auto c = image.pixel(x, y);
            if (distance(c, paper) < 48)
                continue;
            auto &bin = bins[(qRed(c) >> 5) << 6 | (qGreen(c) >> 5) << 3 | qBlue(c) >> 5];
            bin.r += qRed(c), bin.g += qGreen(c), bin.b += qBlue(c), ++bin.n;
        }
    auto list = bins.values();
    std::ranges::sort(list, [](const Bin &a, const Bin &b) {
        return std::tuple(-a.n, a.r, a.g, a.b) < std::tuple(-b.n, b.r, b.g, b.b);
    });
    QList<QColor> colors;
    for (const auto &bin : std::as_const(list)) {
        const QColor color(bin.r / bin.n, bin.g / bin.n, bin.b / bin.n);
        if (std::ranges::all_of(colors, [&](const QColor &c) { return distance(c.rgb(), color.rgb()) > 70; }))
            colors << color;
        if (colors.size() == count)
            break;
    }
    return colors;
}
} // namespace deylam
