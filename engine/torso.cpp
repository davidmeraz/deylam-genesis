#include "torso.h"
#include "anatomy.h"

namespace deylam {
std::array<HandFrame, 4> torsoFrames(const Anatomy &a) {
    // Stable registration even when the user sculpts the neck or raises the arms.
    auto center = bodyLandmark(a, V(0, 1450, 0));
    float span = 2.2f * (bodyLandmark(a, V(0, 1800, 0)).y() - center.y());
    std::array<HandFrame, 4> result;
    constexpr float angles[]{0, 180, 90, 45};
    for (int i = 0; i < 4; ++i)
        result[i] = {center, QQuaternion::fromAxisAndAngle(0, 1, 0, angles[i]), span};
    return result;
}

std::array<Reference, 4> torsoPlates(const QImage &sheet) {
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
    require(ink[split] <= img.height() / 100, "Separa el frente y la espalda con un margen vacío");
    std::array<Reference, 4> refs;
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
                "Se necesitan dos torsos con los brazos extendidos");
        auto &r = refs[i];
        r.image = img.copy(left, top, right - left, bottom - top + 1);
        double shoulder = (axis / samples - top) / r.image.height();
        require(shoulder > .25 && shoulder < .75, "Revisa el eje de los hombros en la lámina");
        r.scale = 1. / (2.2 * shoulder);
        r.y = .5 - shoulder;
        r.opacity = .32;
    }
    return refs;
}
} // namespace deylam
