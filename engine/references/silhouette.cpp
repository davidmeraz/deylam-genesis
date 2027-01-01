#include "references/intelligence.h"
#include <QImageReader>
#include <numeric>
namespace deylam {
QImage readPlate(QString path) {
    QImageReader reader(path);
    auto size = reader.size();
    require(size.isValid() && size.width() <= 8192 && size.height() <= 8192 &&
                qint64(size.width()) * size.height() <= 24000000,
            "Vista ilegible o demasiado grande (máximo 24 MP y 8192 px por eje)");
    auto image = reader.read();
    require(!image.isNull(), "No se pudo leer la referencia");
    return image;
}
namespace {
int median(QList<int> v) {
    require(!v.empty(), "Silueta incompleta");
    auto mid = v.begin() + v.size() / 2;
    std::nth_element(v.begin(), mid, v.end());
    return *mid;
}
QRgb background(const QImage &image) {
    QList<int> r, g, b, a;
    for (int y = 0; y < image.height(); y += std::max(1, image.height() / 80)) {
        for (int x : {image.width() / 18, image.width() - 1 - image.width() / 18}) {
            QRgb c = image.pixel(x, y);
            r << qRed(c);
            g << qGreen(c);
            b << qBlue(c);
            a << qAlpha(c);
        }
    }
    return qRgba(median(r), median(g), median(b), median(a));
}
} // namespace
double Silhouette::width(double f) const {
    int y = bounds.top() + qRound(f * (bounds.height() - 1));
    int radius = std::max(1, bounds.height() / 150);
    QList<int> widths;
    for (int k = y - radius; k <= y + radius; k++) {
        if (k < 0 || k >= spans.size())
            continue;
        auto [a, b] = spans[k];
        if (b >= a)
            widths << b - a + 1;
    }
    return double(median(widths)) / bounds.height();
}
enum class Subject { Body, Overhead, Region, Any, Limb };
static Silhouette extract(const QImage &source, QImage *mask, Subject subject, QImage *plate = nullptr) {
    require(source.height() >= 96 && source.width() >= 24, "Vista demasiado pequeña");
    auto image = (std::max(source.width(), source.height()) > 1024
                      ? source.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                      : source)
                     .convertToFormat(QImage::Format_ARGB32);
    const int w = image.width(), h = image.height();
    const auto bg = background(image);
    QList<int> labels(w * h, 0);
    for (int y = 0; y < h; y++) {
        auto line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < w; x++) {
            auto c = line[x];
            int contrast = std::max({std::abs(qRed(c) - qRed(bg)), std::abs(qBlue(c) - qBlue(bg)),
                                     std::abs(qGreen(c) - qGreen(bg))});
            if (qAlpha(c) > 96 && (qAlpha(bg) < 96 || contrast > 30))
                labels[y * w + x] = -1;
        }
    }
    // Turnaround crops may have a full-height separator touching a hand.
    // Remove such columns only at the outside margins.
    // A picture of one limb has none, and there the edge can cut the trunk.
    for (int x = 0; x < w && subject != Subject::Limb; x++) {
        if (x > w * .1 && x < w * .9)
            continue;
        int filled = 0;
        for (int y = 0; y < h; y++)
            filled += labels.at(y * w + x) == -1;
        if (filled >= h * .90)
            for (int y = 0; y < h; y++)
                labels[y * w + x] = 0;
    }
    // Keep one connected figure. Stray lines, margins and adjacent plates are ignored.
    int component = 0, best = 0, largest = 0;
    QList<int> queue;
    for (int seed = 0; seed < w * h; seed++) {
        if (labels[seed] != -1)
            continue;
        queue.clear();
        queue << seed;
        labels[seed] = ++component;
        for (int i = 0; i < queue.size(); i++) {
            int p = queue.at(i);
            auto visit = [&](int n) {
                if (labels[n] == -1) {
                    labels[n] = component;
                    queue << n;
                }
            };
            if (p >= w)
                visit(p - w);
            if (p < w * (h - 1))
                visit(p + w);
            if (p % w)
                visit(p - 1);
            if (p % w != w - 1)
                visit(p + 1);
        }
        if (queue.size() > largest) {
            largest = queue.size();
            best = component;
        }
    }
    require(largest > w * h / 100 && largest < w * h * .78, "No se distingue la figura del fondo");
    if (mask) {
        *mask = QImage(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; y++) {
            auto row = mask->scanLine(y);
            for (int x = 0; x < w; x++)
                row[x] = labels.at(y * w + x) == best ? 255 : 0;
        }
    }
    Silhouette out;
    int left = w, right = -1, top = h, bottom = -1;
    QList<int> centers;
    for (int y = 0; y < h; y++) {
        int a = w, b = -1;
        for (int x = 0; x < w; x++)
            if (labels.at(y * w + x) == best) {
                a = std::min(a, x);
                b = x;
            }
        out.spans.append({a, b});
        if (b < a)
            continue;
        top = std::min(top, y);
        bottom = y;
        left = std::min(left, a);
        right = std::max(right, b);
        centers << (a + b) / 2;
    }
    out.bounds = QRect(QPoint(left, top), QPoint(right, bottom));
    if (subject == Subject::Any || subject == Subject::Limb)
        return out;
    if (subject == Subject::Region) {
        require(out.bounds.height() >= h * .55 && out.bounds.width() > w * .06,
                "Falta una silueta vertical aislada en la lámina");
        return out;
    }
    if (subject == Subject::Overhead) {
        require(out.bounds.width() > w * .55 && out.bounds.width() > out.bounds.height() * 1.7,
                "La vista superior requiere los dos brazos extendidos y un fondo uniforme");
        if (plate)
            *plate = image.copy(out.bounds);
        return out;
    }
    int height = out.bounds.height();
    require(height >= 96 && height >= h * .55 && out.bounds.width() > height * .06 &&
                out.bounds.width() < height * 1.18,
            "Se requiere un cuerpo completo, vertical y aislado");
    int center = median(centers);
    out.center = double(center + .5) / w;
    auto pixel = [&](int x, int y) { return x >= 0 && x < w && labels.at(y * w + x) == best; };
    // Estimate the sagittal axis without counting the detached arms in torso widths.
    for (int y = top + height * 17 / 100; y <= top + height * 47 / 100; y++) {
        if (!pixel(center, y))
            continue;
        int a = center, b = center;
        while (pixel(a - 1, y))
            --a;
        while (pixel(b + 1, y))
            ++b;
        if (b - a > height * .06)
            out.spans[y] = {a, b};
    }
    double narrow = 2;
    for (int i = 102; i <= 190; i += 2) {
        double width = out.width(i * .001);
        if (width < narrow) {
            narrow = width;
            out.neck = i * .001;
        }
    }
    // A sustained central gap between two legs is optional (e.g. long garments).
    int run = 0;
    for (int y = top + height * 40 / 100; y <= top + height * 60 / 100; y++) {
        auto [a, b] = out.spans.at(y);
        bool gap = false;
        if (a < center - height * .04 && b > center + height * .04) {
            for (int x = center - height / 100; x <= center + height / 100; x++)
                if (!pixel(x, y) && !pixel(x + 1, y)) {
                    gap = true;
                    break;
                }
        }
        run = gap ? run + 1 : 0;
        if (run >= std::max(2, height / 60)) {
            out.gap = double(y - run + 1 - top) / height;
            break;
        }
    }
    require(narrow > .019 && narrow < .31, "Cuello no identificable en la vista");
    auto scale = double(source.height()) / h;
    if (scale != 1) {
        out.bounds = QRectF(left * scale, top * scale, out.bounds.width() * scale, height * scale)
                         .toAlignedRect();
        // Resample normalized rows into source coordinates for alignment and measurement.
        auto rows = out.spans;
        out.spans.resize(source.height());
        for (int y = 0; y < source.height(); y++) {
            auto [a, b] = rows.at(std::min(h - 1, int(y / scale)));
            out.spans[y] = {qRound(a * scale), qRound((b + 1) * scale) - 1};
        }
    }
    return out;
}
Silhouette silhouette(const QImage &source, QImage *mask) { return extract(source, mask, Subject::Body); }
QRect regionMask(const QImage &source, QImage &mask) {
    return extract(source, &mask, Subject::Region).bounds;
}
QRect figureMask(const QImage &source, QImage &mask, bool limb) {
    return extract(source, &mask, limb ? Subject::Limb : Subject::Any).bounds;
}
QImage overheadMask(const QImage &source, QImage *plate, QRectF *normalizedBounds) {
    QImage mask;
    auto bounds = extract(source, &mask, Subject::Overhead, plate).bounds;
    if (normalizedBounds)
        *normalizedBounds = QRectF(double(bounds.left()) / mask.width(), double(bounds.top()) / mask.height(),
                                   double(bounds.width()) / mask.width(), double(bounds.height()) / mask.height());
    return mask.copy(bounds);
}
} // namespace deylam
