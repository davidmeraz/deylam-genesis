#include "hands.h"
#include "feet.h"
#include "anatomy.h"
#include "polish.h"
#include "master.h"

namespace deylam {
HandFrame handFrame(const Rig &rig, bool left, int view) {
    require(view >= 0 && view < handViews.size(), "Vista de mano desconocida");
    const V wrist = rig[left ? HandL : HandR];
    auto base = [&](int d) { return rig[fingerJoint((left ? 0 : 5) + d)]; };
    V reach = (base(1) + base(2) + base(3) + base(4)) * .25f - wrist;
    V up = reach.normalized();
    V dorsal = V::crossProduct(up, base(4) - base(1)).normalized() * (left ? 1.f : -1.f);
    V thumb = V::crossProduct(up, dorsal) * (left ? 1.f : -1.f);
    V dir = std::array{dorsal, -dorsal, thumb, -thumb}[view];
    float length = std::max(.05f, reach.length());
    return {wrist + reach * .72f + thumb * (length * .09f), QQuaternion::fromDirection(dir, up),
            length * 2.48f};
}

QImage limbForeground(const QImage &sheet) {
    require(sheet.width() >= 16 && sheet.height() >= 8, "Se necesita una lámina de referencia");
    auto img = sheet.convertToFormat(QImage::Format_ARGB32);
    const auto bg = img.pixelColor(0, 0);
    for (int y = 0; y < img.height(); ++y) {
        auto *row = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            QRgb c = row[x];
            int difference = std::abs(qRed(c) - bg.red()) + std::abs(qGreen(c) - bg.green()) +
                             std::abs(qBlue(c) - bg.blue());
            if (qAlpha(c) <= 32 || (bg.alpha() > 32 && difference <= 80))
                row[x] = 0;
        }
    }
    return img;
}

// Locate the gutters, including on sheets with narrower profile drawings.
QList<QImage> limbColumns(const QImage &img, int count) {
    require(count >= 2 && count <= img.width(), "Número de columnas inválido");
    QList<int> ink(img.width());
    for (int y = 0; y < img.height(); ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            ink[x] += qAlpha(row[x]) > 32;
    }
    QList<int> cuts{0};
    for (int i = 1; i < count; i++) {
        int mid = img.width() * i / count, margin = img.width() / (2 * count + 1);
        int best = mid;
        for (int x = mid - margin; x <= mid + margin; x++) {
            if (ink[x] < ink[best] || (ink[x] == ink[best] && std::abs(mid - x) < std::abs(mid - best)))
                best = x;
        }
        cuts << best;
    }
    cuts << img.width();
    QList<QImage> plates;
    for (int i = 0; i < count; i++) {
        int a = cuts[i], b = cuts[i + 1];
        while (a < b && !ink[a])
            ++a;
        while (b > a && !ink[b - 1])
            --b;
        if (a == b) {
            a = cuts[i];
            b = cuts[i + 1];
        }
        plates << img.copy(a, 0, b - a, img.height());
    }
    return plates;
}

QList<QImage> handPlates(const QImage &sheet) { return limbColumns(limbForeground(sheet)); }

// Offset in image heights. Keep the reference fixed while sculpting or testing poses.
QPointF alignHand(const Mesh &m, bool left, const HandFrame &frame, const QImage &plate) {
    if (plate.isNull())
        return {};
    const auto &digits = fingerMap(m);
    V tip;
    auto mat = m.transform.matrix();
    for (int i = 0; i < digits.size(); ++i) {
        if (digits[i].digit != (left ? 2 : 7))
            continue;
        V local = frame.orientation.conjugated().rotatedVector(mat.map(m.points[i]) - frame.center);
        if (local.y() > tip.y())
            tip = local;
    }
    if (tip.y() <= 0)
        return {};
    for (int y = 0; y < plate.height() / 3; y++) {
        int count = 0;
        double sum = 0;
        for (int x = 0; x < plate.width(); x++) {
            if (qAlpha(plate.pixel(x, y)) > 100) {
                ++count;
                sum += x + .5;
            }
        }
        if (count >= std::max(2, plate.width() / 60)) {
            float x = (sum / count - plate.width() * .5) / plate.height();
            return {tip.x() / frame.span - x, .5 - tip.y() / frame.span - double(y) / plate.height()};
        }
    }
    return {};
}
QList<float> handMask(const Mesh &m, int level, QString zone, bool left, bool mirror) {
    static const QStringList fingers{"index", "middle", "ring", "little"};
    int digit = fingers.indexOf(zone) + 1;
    require(digit || QStringList{"hands", "wrists", "thumbs", "fingers"}.contains(zone),
            "Zona de mano desconocida");
    auto mask = bodyMask(m, level, digit ? QString("fingers") : zone);
    const auto &digits = fingerMap(m);
    for (int i = 0; i < mask.size(); i++)
        if ((!mirror && (m.points[i].x() > 0) != left) || (digit && digits[i].digit % 5 != digit))
            mask[i] = 0;
    return mask;
}

namespace {
struct Triangle {
    std::array<int, 3> ids;
    std::array<V, 3> p;
    V lo, hi;
    // Segment/triangle crossing in millimetres. Ignore tangencies and shared seams.
    bool crosses(V a, V b) const {
        V e = p[1] - p[0], f = p[2] - p[0], ray = b - a, from = a - p[0];
        V h = V::crossProduct(ray, f), q = V::crossProduct(from, e);
        float det = V::dotProduct(e, h);
        if (std::abs(det) < 1e-7f)
            return false;
        float u = V::dotProduct(from, h) / det, v = V::dotProduct(ray, q) / det,
              t = V::dotProduct(f, q) / det;
        return u >= 0 && v >= 0 && u + v <= 1 && t > 1e-5f && t < 1 - 1e-5f;
    }
    bool intersects(const Triangle &other) const {
        for (int i = 0; i < 3; i++)
            if (lo[i] > other.hi[i] || hi[i] < other.lo[i])
                return false;
        for (int a : ids)
            for (int b : other.ids)
                if (a == b)
                    return false;
        for (int i = 0; i < 3; i++)
            if (crosses(other.p[i], other.p[(i + 1) % 3]) || other.crosses(p[i], p[(i + 1) % 3]))
                return true;
        return false;
    }
};
struct Findings {
    int pairs = 0;
    float gapMm = -1;
    QSet<int> vertices;
    A markers;
};
Findings inspect(const Scene &study, const QList<float> &mask, int test, bool foot) {
    const auto &m = study.meshes.first();
    auto rig = skeleton(study);
    auto skin = test ? bindSkin(rig, m) : QList<Skin>{};
    auto pose = test ? (foot ? legTestPose(rig, test) : armTestPose(rig, test)) : Pose{};
    auto mat = m.transform.matrix();
    auto point = [&](int i) {
        auto v = mat.map(m.points[i]);
        if (!test)
            return v;
        V posed;
        for (int j = 0; j < 4; j++)
            posed += pose.skin[skin[i].joints[j]].map(v) * (skin[i].weights[j] / 255.f);
        return posed;
    };
    std::vector<Triangle> tris;
    for (const auto &face : m.faces) {
        if (!mask[face.first()])
            continue;
        for (int j = 2; j < face.size(); j++) {
            Triangle t{};
            t.ids = {face[0], face[j - 1], face[j]};
            for (int i = 0; i < 3; i++) {
                t.p[i] = point(t.ids[i]) * 1000;
                for (int k = 0; k < 3; k++) {
                    if (!i || t.p[i][k] < t.lo[k])
                        t.lo[k] = t.p[i][k];
                    if (!i || t.p[i][k] > t.hi[k])
                        t.hi[k] = t.p[i][k];
                }
            }
            tris.push_back(t);
        }
    }
    std::sort(tris.begin(), tris.end(), [](auto &a, auto &b) { return a.lo.y() < b.lo.y(); });
    Findings out;
    if (!foot && armTests.at(test) == "pinch") {
        // Sample the two distal pads only. The shared web would otherwise
        // give a misleading zero distance, even with the fingers apart.
        const auto &map = fingerMap(m);
        QList<V> thumb, index;
        for (int i = 0; i < map.size(); ++i) {
            if (!mask[i])
                continue;
            auto [digit, row] = map[i];
            if (digit % 5 == 0 && row >= 3)
                thumb.append(point(i));
            if (digit % 5 == 1 && row >= 5)
                index.append(point(i));
        }
        if (!thumb.empty() && !index.empty()) {
            float nearest = std::numeric_limits<float>::max();
            for (V a : std::as_const(thumb))
                for (V b : std::as_const(index))
                    nearest = std::min(nearest, (a - b).lengthSquared());
            out.gapMm = 1000 * std::sqrt(nearest);
        }
    }
    for (auto a = tris.begin(); a != tris.end(); ++a)
        for (auto b = a + 1; b != tris.end() && b->lo.y() <= a->hi.y(); ++b) {
            if (!a->intersects(*b))
                continue;
            ++out.pairs;
            V center;
            for (auto t : {a, b})
                for (int k = 0; k < 3; k++) {
                    out.vertices.insert(t->ids[k]);
                    center += t->p[k];
                }
            if (out.markers.size() < 256)
                out.markers.append(arr(center / 6000));
        }
    return out;
}
} // namespace

J limbCommand(Scene &scene, const J &j) {
    QString side = j["side"].toString(), pose = j.value("pose").toString("normal");
    const bool foot = j["command"].toString().startsWith("anatomy.foot");
    const auto &tests = foot ? legTests : handTests;
    const auto &poses = foot ? legTests : armTests;
    require((side == "left" || side == "right") && tests.contains(pose), "Elige lado y prueba válidos");
    const int test = poses.indexOf(pose);
    auto study = bodyStudy(scene);
    const auto &base = study.active();
    auto mask = bodyMask(base, scene.anatomy.detailLevel, foot ? "feet" : "hands");
    auto wrist = bodyMask(base, scene.anatomy.detailLevel, foot ? "ankles" : "wrists");
    for (int i = 0; i < mask.size(); i++)
        mask[i] = (base.points[i].x() > 0) == (side == "left") ? std::max(mask[i], wrist[i]) : 0;
    auto before = inspect(study, mask, test, foot);
    J report{{"side", side},
             {"pose", pose},
             {"crossings", before.pairs},
             {"markers", before.markers},
             {"applied", false}};
    if (before.gapMm >= 0)
        report["padGapMm"] = before.gapMm;
    if (j["command"].toString().endsWith("Check") || !before.pairs)
        return report;
    // Relax only vertices touching a crossing, never the whole limb or the opposite side.
    QMap<int, QList<int>> links;
    for (const auto &face : base.faces)
        for (int i = 0; i < face.size(); i++) {
            int a = face[i], b = face[(i + 1) % face.size()];
            if (before.vertices.contains(a) && !links[a].contains(b))
                links[a].append(b);
            if (before.vertices.contains(b) && !links[b].contains(a))
                links[b].append(a);
        }
    Mesh fixed = base;
    for (int pass = 0; pass < 4; pass++) {
        auto previous = fixed.points;
        for (auto it = links.cbegin(); it != links.cend(); ++it) {
            int i = it.key();
            V avg;
            for (int n : it.value())
                avg += previous[n];
            V delta = previous[i] + (avg / it.value().size() - previous[i]) * (.45f * mask[i]) -
                      base.points[i];
            fixed.points[i] =
                base.points[i] + delta * std::min(1.f, .0015f / std::max(delta.length(), 1e-8f));
        }
    }
    Scene candidate;
    for (int attempt = 0; attempt < 6; ++attempt) {
        candidate = scene;
        fixed.update();
        try {
            applyBodyStroke(candidate, base, fixed);
            break;
        } catch (const std::runtime_error &) {
            // Reduce the step when the existing fold guard rejects a narrow triangle.
            if (attempt == 5)
                return report;
            for (int i : before.vertices)
                fixed.points[i] = (base.points[i] + fixed.points[i]) * .5f;
        }
    }
    auto next = bodyStudy(candidate);
    auto after = inspect(next, mask, test, foot);
    report["proposed"] = after.pairs;
    if (after.pairs >= before.pairs)
        return report;
    for (const auto &name : tests) {
        int other = poses.indexOf(name);
        if (other != test &&
            inspect(next, mask, other, foot).pairs > inspect(study, mask, other, foot).pairs) {
            report["blockedBy"] = name;
            return report;
        }
    }
    scene = std::move(candidate);
    report["applied"] = true;
    report["markers"] = after.markers;
    report["crossings"] = after.pairs;
    if (after.gapMm >= 0)
        report["padGapMm"] = after.gapMm;
    return report;
}
} // namespace deylam
