#include "references/cutout.h"
#include <QCache>
#include <QMutex>
#include <QPainter>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace deylam {
namespace {
using Rgb = std::array<float, 3>;
Rgb split(QRgb c) { return {float(qRed(c)), float(qGreen(c)), float(qBlue(c))}; }
float difference(const Rgb &a, const Rgb &b) {
    return std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])});
}
// The paper of a drawing is not always even: its color goes smoothly from one corner to another.
struct Paper {
    std::array<Rgb, 4> corners;
    int w, h;
    Rgb at(int x, int y) const {
        const float u = float(x) / (w - 1), v = float(y) / (h - 1);
        Rgb c;
        for (int k = 0; k < 3; ++k)
            c[k] = (corners[0][k] * (1 - u) + corners[1][k] * u) * (1 - v) + (corners[2][k] * (1 - u) + corners[3][k] * u) * v;
        return c;
    }
};
} // namespace
QImage cutout(const QImage &source) {
    const int w = source.width(), h = source.height();
    if (w < 16 || h < 16 || source.hasAlphaChannel())
        return source;
    const auto image = source.convertToFormat(QImage::Format_RGB32);
    const auto pixel = [&](int x, int y) { return split(reinterpret_cast<const QRgb *>(image.constScanLine(y))[x]); };
    Paper paper{{}, w, h};
    const int patch = std::max(2, std::min(w, h) / 64);
    for (int i = 0; i < 4; ++i) {
        std::array<std::vector<float>, 3> found;
        for (int y = 0; y < patch; ++y)
            for (int x = 0; x < patch; ++x) {
                const auto c = pixel(i % 2 ? w - 1 - x : x, i / 2 ? h - 1 - y : y);
                for (int k = 0; k < 3; ++k)
                    found[k].push_back(c[k]);
            }
        for (int k = 0; k < 3; ++k) {
            std::ranges::nth_element(found[k], found[k].begin() + found[k].size() / 2);
            paper.corners[i][k] = found[k][found[k].size() / 2];
        }
    }
    for (int i = 1; i < 4; ++i)
        if (difference(paper.corners[0], paper.corners[i]) > 36)
            return source;
    constexpr float loose = 15, strict = 9;
    std::vector<float> away(size_t(w) * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            away[size_t(y) * w + x] = difference(pixel(x, y), paper.at(x, y));
    std::vector<char> empty(away.size()); // 1 for paper, 2 for paper-like islands that stay
    std::vector<int> area;
    const auto grow = [&](int start, float limit) {
        area.assign(1, start);
        empty[start] = 1;
        for (size_t next = 0; next < area.size(); ++next) {
            const int at = area[next], x = at % w, y = at / w;
            for (auto [nx, ny] : {std::pair{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}})
                if (nx >= 0 && ny >= 0 && nx < w && ny < h)
                    if (const int to = ny * w + nx; !empty[to] && away[to] < limit) {
                        empty[to] = 1;
                        area.push_back(to);
                    }
        }
    };
    size_t border = 0, plain = 0;
    const auto edge = [&](int at) {
        ++border;
        plain += away[at] < loose;
        if (!empty[at] && away[at] < loose)
            grow(at, loose);
    };
    for (int x = 0; x < w; ++x)
        edge(x), edge((h - 1) * w + x);
    for (int y = 0; y < h; ++y)
        edge(y * w), edge(y * w + w - 1);
    // A head can leave through the bottom, but most of the border has to be paper.
    if (plain * 2 < border)
        return source;
    // How far each pixel is from the outer paper, up to a short distance.
    const int near = std::max(4, w / 12);
    std::vector<int> depth(away.size(), near + 1), front;
    for (size_t i = 0; i < away.size(); ++i)
        if (empty[i])
            depth[i] = 0, front.push_back(int(i));
    for (size_t next = 0; next < front.size(); ++next) {
        const int at = front[next], x = at % w, y = at / w;
        if (depth[at] == near)
            continue;
        for (auto [nx, ny] : {std::pair{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}})
            if (nx >= 0 && ny >= 0 && nx < w && ny < h)
                if (const int to = ny * w + nx; depth[to] > near) {
                    depth[to] = depth[at] + 1;
                    front.push_back(to);
                }
    }
    // Paper closed by the figure, such as the gap between an arm and the body. A small spot is a gap between
    // locks when it is next to the outline, and part of the drawing, such as a pale eye, when it is inside.
    const size_t least = away.size() / 1500;
    for (size_t i = 0; i < away.size(); ++i)
        if (!empty[i] && away[i] < strict) {
            grow(int(i), depth[i] <= near ? loose : strict);
            if (area.size() >= least)
                continue;
            // Paper is even. A pale gem or a shine changes from one pixel to the next.
            const bool outline = std::ranges::any_of(area, [&](int at) { return depth[at] <= near; });
            const auto even = std::ranges::count_if(area, [&](int at) { return away[at] < 4; });
            if (!outline || even * 3 < std::ssize(area))
                for (int at : area)
                    empty[at] = 2;
        }
    QImage result(w, h, QImage::Format_ARGB32);
    constexpr int reach = 3;
    for (int y = 0; y < h; ++y) {
        auto *line = reinterpret_cast<QRgb *>(result.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const size_t at = size_t(y) * w + x;
            const auto c = pixel(x, y);
            if (empty[at] == 1) {
                line[x] = 0;
                continue;
            }
            // Next to the paper, a pixel is a mix of both. The strongest one around tells how much of each.
            bool rim = false;
            float strongest = away[at];
            for (int ny = std::max(0, y - reach); ny <= std::min(h - 1, y + reach); ++ny)
                for (int nx = std::max(0, x - reach); nx <= std::min(w - 1, x + reach); ++nx) {
                    const size_t to = size_t(ny) * w + nx;
                    rim |= empty[to] == 1;
                    strongest = std::max(strongest, away[to]);
                }
            if (!rim) {
                line[x] = qRgb(int(c[0]), int(c[1]), int(c[2]));
                continue;
            }
            const float solid = std::clamp(away[at] / std::max(1.f, strongest * .85f), .02f, 1.f);
            const auto under = paper.at(x, y);
            std::array<int, 3> own;
            for (int k = 0; k < 3; ++k)
                own[k] = std::clamp(int(std::lround((c[k] - (1 - solid) * under[k]) / solid)), 0, 255);
            line[x] = qRgba(own[0], own[1], own[2], int(std::lround(solid * 255)));
        }
    }
    return result;
}
namespace {
struct Kept {
    QMutex mutex;
    QCache<qint64, QImage> images{400'000}; // KiB
};
QImage remembered(Kept &store, const QImage &source, QImage (*make)(const QImage &)) {
    auto &[mutex, kept] = store;
    if (source.isNull())
        return source;
    const auto key = source.cacheKey();
    {
        QMutexLocker lock(&mutex);
        if (const auto *known = kept.object(key))
            return *known;
    }
    const auto result = make(source);
    QMutexLocker lock(&mutex);
    kept.insert(key, new QImage(result), std::max<qsizetype>(1, result.sizeInBytes() / 1024));
    return result;
}
QImage trimmed(const QImage &source) {
    const auto image = withoutPaper(source);
    if (!image.hasAlphaChannel())
        return image;
    const auto pixels = image.convertToFormat(QImage::Format_ARGB32);
    QRect area;
    for (int y = 0; y < pixels.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(pixels.constScanLine(y));
        int first = 0, last = pixels.width() - 1;
        while (first <= last && qAlpha(line[first]) < 24)
            ++first;
        while (last > first && qAlpha(line[last]) < 24)
            --last;
        if (first <= last)
            area |= QRect(QPoint(first, y), QPoint(last, y));
    }
    return area.isEmpty() ? image : image.copy(area);
}
} // namespace
QImage withoutPaper(const QImage &source) {
    static Kept store;
    return remembered(store, source, cutout);
}
QImage figureOnly(const QImage &source) {
    static Kept store;
    return remembered(store, source, trimmed);
}
QImage onPaper(const QImage &source) {
    if (source.isNull() || !source.hasAlphaChannel())
        return source;
    QImage image(source.size(), QImage::Format_RGB32);
    image.fill(QColor(204, 204, 204));
    QPainter(&image).drawImage(0, 0, source);
    return image;
}
} // namespace deylam
