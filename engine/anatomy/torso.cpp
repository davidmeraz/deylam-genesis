#include "anatomy/torso.h"
#include "anatomy/anatomy.h"

namespace deylam {
std::array<HandFrame, 5> torsoFrames(const Anatomy &a) {
    // Stable registration even when the user sculpts the neck or raises the arms.
    auto center = bodyLandmark(a, V(0, 1450, 0));
    float span = 2.2f * (bodyLandmark(a, V(0, 1800, 0)).y() - center.y());
    std::array<HandFrame, 5> result;
    constexpr float angles[]{0, 180, 90, -90, 45};
    for (int i = 0; i < int(result.size()); ++i)
        result[i] = {center, QQuaternion::fromAxisAndAngle(0, 1, 0, angles[i]), span};
    return result;
}

// Express both the crop and the camera in crown-to-shoulder units. Keep a
// transparent border above the skull and room on either side for long ears.
static constexpr double headCenter = .445, headSpan = 1.12;

Reference headNeckPlate(const Reference &torso) {
    const auto &img = torso.image;
    const double rise = (.5 - torso.y) * img.height();
    require(rise >= 8 && rise <= img.height(), "No se distingue la cabeza en la lámina");
    const double axis = .5 * img.width() - torso.x * img.height();
    const int width = qRound(.96 * rise), height = qRound(.99 * rise);
    const int left = qRound(axis - .5 * width), top = -qRound(.05 * rise);
    Reference r;
    r.image = img.copy(left, top, width, height);
    r.scale = height / (headSpan * rise);
    r.x = (.5 * width + left - axis) / height;
    r.y = .5 - (headCenter * rise - top) / height;
    r.opacity = torso.opacity;
    return r;
}

JawPlates jawPlates(const QImage &sheet) {
    auto images = limbColumns(limbForeground(sheet), 3);
    JawPlates result;
    // Initial registration in image heights. The low angle is an artistic perspective.
    constexpr float scale[]{.79f, .81f, .86f}, x[]{0, -.05f, .063f}, y[]{0, .032f, -.029f};
    for (int k = 0; k < 3; ++k) {
        auto &r = result[jawAngles[k]];
        r.image = images.at(k);
        bool ink = false;
        for (int row = 0; row < r.image.height() && !ink; ++row) {
            const auto *pixels = reinterpret_cast<const QRgb *>(r.image.constScanLine(row));
            ink = std::any_of(pixels, pixels + r.image.width(), [](QRgb c) { return qAlpha(c) > 32; });
        }
        require(ink, "Falta una vista de la mandíbula");
        r.scale = scale[k];
        r.x = x[k];
        r.y = y[k];
    }
    return result;
}

std::array<HandFrame, 5> headNeckFrames(const Anatomy &a, bool jaw) {
    auto frames = torsoFrames(a);
    const auto crown = bodyLandmark(a, V(0, 1800, 0));
    const auto rise = crown.y() - frames[0].center.y();
    for (auto &frame : frames) {
        frame.center.setY(crown.y() - headCenter * rise);
        frame.span = headSpan * rise;
    }
    if (jaw) {
        const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
        const auto chin = crown - V(0, 225 * unit, 0);
        frames[0] = {chin + unit * V(0, 55, 65), {}, 240 * unit};
        frames[2] = {chin + unit * V(0, 50, 31), QQuaternion::fromEulerAngles(0, 90, 0), 250 * unit};
        frames[4] = {chin + unit * V(0, 50, 43), QQuaternion::fromEulerAngles(24, 41, 12), 248 * unit};
    }
    return frames;
}

static std::array<Reference, 2> splitTorsos(const QImage &sheet, bool profiles) {
    auto img = limbForeground(sheet);
    // Find the gutter, then trim the two figures independently of the page margins.
    QList<int> ink(img.width());
    for (int y = 0; y < img.height(); ++y) {
        auto row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            ink[x] += qAlpha(row[x]) > 64;
    }
    int split = img.width() / 2;
    for (int x = img.width() / 3; x < 2 * img.width() / 3; ++x)
        if (ink[x] < ink[split])
            split = x;
    require(ink[split] <= img.height() / 100, "Separa las dos figuras con un margen vacío");
    std::array<Reference, 2> refs;
    for (int i = 0; i < 2; ++i) {
        int left = i ? split : 0, right = i ? img.width() : split;
        while (left < right && ink[left] <= img.height() / 100)
            ++left;
        while (right > left && ink[right - 1] <= img.height() / 100)
            --right;
        int top = img.height(), bottom = -1;
        double axis = 0;
        int samples = 0;
        for (int y = 0; y < img.height(); ++y) {
            auto row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
            int count = 0;
            for (int x = left; x < right; ++x) {
                if (qAlpha(row[x]) <= 64)
                    continue;
                ++count;
                // The arm cut at each side locates the horizontal shoulder axis.
                if (std::min(x - left, right - 1 - x) < (right - left) / 24) {
                    axis += y + .5;
                    ++samples;
                }
            }
            if (count > (right - left) / 40) {
                top = std::min(top, y);
                bottom = y;
            }
        }
        require(right - left >= 24 && bottom - top >= img.height() / 3 && samples,
                "Se necesitan dos vistas completas del torso");
        auto &r = refs[i];
        r.image = img.copy(left, top, right - left, bottom - top + 1);
        double shoulder = (axis / samples - top) / r.image.height();
        // Dark irises and linework can match the sheet background. The
        // hairless head has a continuous silhouette between the two temples.
        const int headRows = qRound(.70 * (profiles ? .45 : shoulder) * r.image.height());
        for (int y = 0; y < headRows; ++y) {
            auto *row = reinterpret_cast<QRgb *>(r.image.scanLine(y));
            int a = 0, b = r.image.width();
            while (a < b && !qAlpha(row[a]))
                ++a;
            while (a < b && !qAlpha(row[b - 1]))
                --b;
            for (int x = a; x < b; ++x)
                if (!qAlpha(row[x]))
                    row[x] = sheet.pixelColor(left + x, top + y).rgba();
        }
        if (profiles) {
            // Profile sheets extend from crown to belt. The neck centre is a stable
            // sagittal landmark even when the chest or shoulder is resculpted.
            require(r.image.width() < r.image.height(), "Usa dos perfiles de cabeza a cintura");
            int h = r.image.height();
            double sum = 0;
            int rows = 0;
            for (int y = qRound(.31 * h); y < qRound(.34 * h); ++y) {
                int a = 0, b = r.image.width();
                while (a < b && qAlpha(r.image.pixel(a, y)) <= 64)
                    ++a;
                while (a < b && qAlpha(r.image.pixel(b - 1, y)) <= 64)
                    --b;
                if (a < b) {
                    sum += .5 * (a + b);
                    ++rows;
                }
            }
            require(rows, "No se distingue el cuello en el perfil");
            r.x = (.5 * r.image.width() - sum / rows) / h;
            shoulder = .45;
            // Leave space for the entire projection outside the drawing.
            int margin = qCeil(.20 * h);
            r.image = r.image.copy(-margin, 0, r.image.width() + 2 * margin, h);
        }
        require(shoulder > .25 && shoulder < .75, "Revisa el eje de los hombros en la lámina");
        r.scale = 1. / (2.2 * shoulder);
        r.y = .5 - shoulder;
        r.opacity = .32;
    }
    return refs;
}
std::array<Reference, 4> torsoPlates(const QImage &sheet) {
    auto pair = splitTorsos(sheet, false);
    return {pair[0], pair[1], Reference{}, Reference{}};
}
std::array<Reference, 2> torsoProfiles(const QImage &sheet) { return splitTorsos(sheet, true); }

QList<int> torsoProfileSubset(const Scene &study) {
    // Cut both arms in rest space, before any shoulder rotations. Keep the same
    // faces for drawing, silhouette measurement and picking.
    const auto &m = study.meshes.first();
    const auto mat = m.transform.matrix();
    const V shoulder =
        bodyLandmark(study.anatomy, V(study.anatomy.profile == "female" ? 160 : 190, 1450, 0));
    float unit = study.anatomy.params["height"].toDouble() / 180000.;
    QList<int> subset;
    subset.reserve(m.points.size());
    for (auto p : m.points) {
        V v = mat.map(p);
        float dx = (std::abs(v.x()) - std::abs(shoulder.x())) / unit;
        float dy = (shoulder.y() - v.y()) / unit;
        subset << ((dx > 15 || (dx > -14 && dy < 150)) && .755f * dx + .656f * dy > 63 ? -1 : 0);
    }
    return subset;
}
TorsoRims torsoRims(const Mesh &m, const QList<int> &subset) {
    // At a partial face only edges between two retained vertices can bound the cut.
    QSet<std::pair<int, int>> rim;
    for (const auto &face : m.faces) {
        if (std::none_of(face.begin(), face.end(), [&](int i) { return subset[i] < 0; }))
            continue;
        int a = face.last();
        for (int b : face) {
            if (subset[a] >= 0 && subset[b] >= 0) {
                auto e = std::make_pair(std::min(a, b), std::max(a, b));
                if (!rim.remove(e))
                    rim.insert(e);
            }
            a = b;
        }
    }
    TorsoRims rims;
    for (auto e : std::as_const(rim))
        rims[m.points[e.first].x() < 0].append(e);
    for (auto &edges : rims)
        std::sort(edges.begin(), edges.end());
    return rims;
}
} // namespace deylam
