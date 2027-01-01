#include "references/atlas.h"
#include "anatomy/anatomy.h"
#include "references/intelligence.h"
#include "anatomy/master.h"
#include "animation/motion.h"
#include <algorithm>
#include <numeric>

namespace deylam {
namespace {
// A window on the longitudinal axis of the rest mesh, registered to a
// fraction of the visible subject in each upper-row panel (not the margins).
struct Window {
    Zone part;
    float start, end, first, last;
    int front = 1, side = 2;
};
Window window(int zone, const Rig &r) {
    const float hip = r[ThighL].y(), knee = r[KneeL].y(), ankle = r[FootL].y();
    const float thigh = hip - knee, shin = knee - ankle;
    // Project the A-pose into the drawing's vertical arm axis.
    auto arm = r[HandL] - r[ArmL];
    arm.setZ(0);
    float elbow = V::dotProduct(r[ElbowL] - r[ArmL], arm.normalized());
    float wrist = arm.length();
    switch (zone) {
    case 11:
    case 12:
        return {Zone::Torso, -r[Chest].y(), -r[Hips].y(), zone == 11 ? .04f : .13f, .94f};
    case 13:
        return {Zone::Arm, .18f * elbow, wrist, .22f, .74f};
    case 14:
        return {Zone::Arm, .58f * elbow, elbow + .42f * (wrist - elbow), .05f, .94f, 1, 4};
    case 15:
        return {Zone::Arm, elbow, wrist, .12f, .82f};
    case 23:
        return {Zone::Leg, -hip + .16f * thigh, -ankle, .17f, .88f};
    case 24:
        return {Zone::Leg, -hip + .16f * thigh, -knee, .2f, .78f};
    case 25:
        return {Zone::Leg, -knee - .36f * thigh, -knee + .44f * shin, .05f, .95f};
    case 26:
        return {Zone::Leg, -knee, -ankle, .10f, .83f, 4, 2};
    case 27:
        return {Zone::Leg, -knee, -ankle, .08f, .90f};
    case 28:
        return {Zone::Leg, -ankle - .27f * shin, -ankle + .065f * shin, .04f, .56f};
    default:
        throw std::runtime_error("Zona sin ajuste de contorno");
    }
}
constexpr int count = 17;
using Curve = std::array<float, count>;
Curve drawing(const QImage &sheet, int column, const Window &w, bool paired) {
    int x = (column - 1) * sheet.width() / 4;
    auto cell = sheet.copy(x, 0, column * sheet.width() / 4 - x, sheet.height() / 2);
    QImage mask;
    auto bounds = regionMask(cell, mask);
    Curve widths{};
    for (int i = 0; i < count; ++i) {
        float t = std::lerp(w.first, w.last, float(i) / (count - 1));
        int y = std::clamp(bounds.top() + qRound(t * (bounds.height() - 1)), 2, mask.height() - 3);
        std::array<int, 5> samples{};
        for (int k = -2; k <= 2; ++k) {
            const auto line = mask.constScanLine(y + k);
            // Ignore small marks and never count the air between two legs.
            int largest = 0, second = 0;
            for (int p = 0; p < mask.width();) {
                if (!line[p]) {
                    ++p;
                    continue;
                }
                int start = p;
                while (p < mask.width() && line[p])
                    ++p;
                int length = p - start;
                if (length > largest) {
                    second = largest;
                    largest = length;
                } else
                    second = std::max(second, length);
            }
            if (paired && second * 2 >= largest)
                samples[k + 2] = (largest + second) / 2;
            else if (!paired && second * 3 < largest)
                samples[k + 2] = largest;
        }
        std::ranges::sort(samples);
        widths[i] = samples[2];
        require(widths[i] >= 6 && widths[i] < .93f * mask.width(),
                QString("Revisa el encuadre de la vista %1").arg(column));
    }
    return widths;
}
struct Slice {
    float low[2] = {1e6, 1e6}, high[2] = {-1e6, -1e6};
    float width(int d) const { return high[d] - low[d]; }
    float center(int d) const { return (high[d] + low[d]) * .5f; }
};
using Sections = std::array<Slice, count>;
struct Frame {
    Window w;
    V origin, axis, across;
    V local(V p) const {
        if (w.part != Zone::Torso)
            p.setX(std::abs(p.x()));
        p -= origin;
        return {V::dotProduct(p, across), p.z(), (V::dotProduct(p, axis) - w.start) / (w.end - w.start)};
    }
    // Intersect the original edges with the sampling planes. Picking nearby
    // vertices instead would bias narrow sections towards denser rings.
    Sections measure(const Mesh &mesh, QSet<int> *ids = nullptr) const {
        Sections result;
        const auto &patches = bodyPatches();
        for (int f = 0; f < mesh.faces.size(); ++f) {
            const auto &patch = patches[f / 4];
            if (patch.zone != w.part || patch.digit >= 0)
                continue;
            const auto &face = mesh.faces[f];
            auto a = local(mesh.points[face.last()]);
            for (int index : face) {
                auto b = local(mesh.points[index]);
                if (ids && b.z() > 0 && b.z() < 1)
                    ids->insert(index);
                if (a.z() != b.z()) {
                    int first = std::max(0, int(std::ceil(std::min(a.z(), b.z()) * (count - 1))));
                    int last =
                        std::min(count - 1, int(std::floor(std::max(a.z(), b.z()) * (count - 1))));
                    for (int i = first; i <= last; ++i) {
                        float t = (float(i) / (count - 1) - a.z()) / (b.z() - a.z());
                        for (int d : {0, 1}) {
                            float v = std::lerp(a[d], b[d], t);
                            result[i].low[d] = std::min(result[i].low[d], v);
                            result[i].high[d] = std::max(result[i].high[d], v);
                        }
                    }
                }
                a = b;
            }
        }
        for (auto &s : result)
            for (int d : {0, 1})
                require(s.width(d) > .008f && s.width(d) < .65f, "Sección incompleta en la malla");
        return result;
    }
};
using Profile = std::array<Curve, 2>;
float error(const Sections &mesh, const Profile &target) {
    float sum = 0;
    for (int d : {0, 1})
        for (int i = 0; i < count; ++i)
            sum += std::abs(mesh[i].width(d) - target[d][i]);
    return 1000 * sum / (2 * count);
}
bool stable(const J &a, const J &b) {
    auto before = a["frames"].toArray(), after = b["frames"].toArray();
    if (before.size() != after.size())
        return false;
    for (int i = 0; i < after.size(); i++) {
        auto old = before[i].toObject(), now = after[i].toObject();
        if (now["collapsed"].toInt() > old["collapsed"].toInt())
            return false;
        for (auto flag : now["alerts"].toArray()) {
            if (!old["alerts"].toArray().contains(flag) ||
                now[flag.toString()].toDouble() > old[flag.toString()].toDouble())
                return false;
        }
    }
    return true;
}
} // namespace
bool supportsAtlasFit(int zone) { return (zone >= 11 && zone <= 15) || (zone >= 23 && zone <= 28); }
J fitAtlasRegion(Scene &s, const J &j) {
    int zone = j["zone"].toInt(), strength = j.contains("strength") ? j["strength"].toInt() : 25;
    require(supportsAtlasFit(zone), "Selecciona una zona de 11 a 15 o de 23 a 28");
    require(strength >= 1 && strength <= 100 && (!j.contains("preview") || j["preview"].isBool()),
            "Intensidad de 1 a 100 y simulación booleana");
    require(!s.atlas.value("guides").toArray().contains(zone),
            "Esta zona se importó desde vistas sueltas y solo sirve de guía visual. "
            "El ajuste necesita una Lamina.png con el encuadre del atlas.");
    require(motionReady(s) && s.meshes.size() == 1 && !s.anatomy.detailLevel &&
                s.atlas.contains("volumes") && duration(s.motion) > 0,
            "Usa la base del atlas con clip en nivel cero");
    const Mesh &body = s.meshes.first();
    require(body.faces.size() == bodyPatches().size() * 4 &&
                body.faces == bodyMaster(s.anatomy.profile == "female").faces,
            "Se requiere la topología nativa del atlas");
    auto sheet = s.refs.value(atlasKey(zone)).image;
    require(sheet.height() >= 192 && std::abs(sheet.width() - 2 * sheet.height()) <= 4,
            "Se necesita una lámina guardada de cuatro columnas y dos filas");
    auto rig = skeleton(s);
    auto w = window(zone, rig);
    require(w.end - w.start > .04f, "Revisa el orden de las articulaciones");
    Frame frame{w, {}, V(0, -1, 0), V(1, 0, 0)};
    if (w.part == Zone::Arm) {
        frame.origin = rig[ArmL];
        auto axis = rig[HandL] - frame.origin;
        axis.setZ(0);
        frame.axis = axis.normalized();
        frame.across = V(-frame.axis.y(), frame.axis.x(), 0);
    }
    Profile goal{drawing(sheet, w.front, w, zone == 23), drawing(sheet, w.side, w, false)};
    QSet<int> ids;
    auto source = frame.measure(body, &ids);
    Profile scale{};
    for (int d : {0, 1}) {
        // A close-up has no absolute scale. Preserve the segment's mean
        // diameter and use the sheet only for its variation along the limb.
        float sum = 0;
        for (const auto &r : source)
            sum += r.width(d);
        float metresPerPixel = sum / std::accumulate(goal[d].begin(), goal[d].end(), 0.f);
        Curve raw{};
        for (int i = 0; i < count; ++i) {
            goal[d][i] *= metresPerPixel;
            raw[i] = std::clamp(goal[d][i] / source[i].width(d) - 1, -.09f, .09f);
        }
        for (int i = 1; i < count - 1; ++i)
            scale[d][i] = (raw[i - 1] + 2 * raw[i] + raw[i + 1]) * .25f;
    }
    Mesh candidate = body;
    for (int id : ids) {
        auto p = frame.local(body.points[id]);
        float row = p.z() * (count - 1);
        int i = std::min(count - 2, int(row));
        float t = row - i;
        float fade = std::min(1.f, std::min(p.z(), 1 - p.z()) * 4);
        auto offset = [&](int d) {
            float center = std::lerp(source[i].center(d), source[i + 1].center(d), t);
            return (p[d] - center) * std::lerp(scale[d][i], scale[d][i + 1], t);
        };
        V delta = frame.across * offset(0) + V(0, 0, offset(1));
        if (w.part != Zone::Torso && body.points[id].x() < 0)
            delta[0] *= -1;
        if (delta.length() > .004f)
            delta = delta.normalized() * .004f;
        candidate.points[id] += delta * (fade * fade * (3 - 2 * fade) * strength * .01f);
    }
    Scene next = s;
    applyBodyStroke(next, body, candidate);
    const Mesh &out = next.meshes.first();
    auto result = frame.measure(out);
    float before = error(source, goal), after = error(result, goal), maxMove = 0;
    int moved = 0;
    for (int i = 0; i < out.points.size(); i++) {
        float distance = out.points[i].distanceToPoint(body.points[i]);
        if (distance > 1.e-6f)
            ++moved;
        maxMove = std::max(maxMove, distance);
    }
    auto old = motionQuality(s, true), check = motionQuality(next, true);
    bool safe = stable(old, check);
    bool improved = after < before && moved > 0;
    bool apply = improved && safe && !j["preview"].toBool();
    A profiles;
    for (int d : {0, 1}) {
        A rows;
        for (int i = 0; i < count; ++i)
            rows.append(A{1000 * source[i].width(d), 1000 * goal[d][i], 1000 * result[i].width(d)});
        profiles.append(rows);
    }
    if (apply)
        s = std::move(next);
    return {{"zone", zone},
            {"views", A{w.front, w.side}},
            {"strength", strength},
            {"applied", apply},
            {"improved", improved},
            {"safe", safe},
            {"beforeMm", before},
            {"afterMm", after},
            {"profilesMm", profiles},
            {"moved", moved},
            {"maxMoveMm", maxMove * 1000},
            {"alertFrames", check["alertFrames"]},
            {"frames", check["frameCount"]}};
}
} // namespace deylam
