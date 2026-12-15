#include "motion.h"
#include "identity.h"

namespace deylam {
bool motionReady(const Scene &s) { return nativeBody(s) && currentMaster(s); }
Rig skeleton(const Scene &s) {
    require(motionReady(s), "Motion requiere un cuerpo nativo activo");
    auto &a = s.anatomy;
    bool female = a.profile == "female";
    Rig rig;
    auto mark = [&](int id, float x, float y, float z = 0) { rig[id] = bodyLandmark(a, V(x, y, z)); };
    mark(Hips, 0, 930);
    mark(Spine, 0, 1080);
    mark(Chest, 0, 1280);
    mark(Neck, 0, 1530);
    mark(Head, 0, 1574);
    mark(HairTip, 0, 1675, -32);
    mark(CoatTip, 0, 1010);
    for (int side : {-1, 1}) {
        int arm = side > 0 ? ArmL : ArmR, leg = side > 0 ? ThighL : ThighR;
        mark(side > 0 ? ClavicleL : ClavicleR, side * 22, 1488, 52);
        for (int i = 0; i < 3; i++) {
            float t = i == 0 ? 0 : i == 1 ? 303 : 542;
            mark(arm + i, side * ((female ? 160 : 190) + .755f * t), 1450 - .656f * t,
                 std::max(0.f, t - 302) * .145f);
        }
        mark(leg, side * (female ? 91 : 83), 893);
        // Put the hinge behind the patella so the back of the knee can fold.
        mark(leg + 1, side * 108, 465, -16);
        mark(leg + 2, side * 120, 92);
    }
    return rig;
}
namespace {
float ramp(float a, float b, float x) {
    float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}
Skin blend(int a, int b, float t) {
    int w = qRound(255 * t);
    return {{quint8(a), quint8(b)}, {quint8(255 - w), quint8(w)}};
}
} // namespace
QList<Skin> bindSkin(const Rig &r, const Mesh &m) {
    const bool face = m.name.startsWith("Face."), hair = m.name.startsWith("Hair.");
    const bool panel =
        m.name == "Wear.Tabard" || m.name == "Wear.Insignia" || m.name == "Wear.Embroidery";
    const bool coat = m.name == "Wear.Coat" || m.name == "Wear.Hem" || m.name == "Wear.Piping";
    const bool arms = m.name == "Body" || m.name == "Wear.Doublet" || m.name == "Wear.Cuffs" ||
                      m.name == "Wear.Brass" || m.name == "Wear.Bracers" ||
                      m.name.startsWith("Wear.Shoulder");
    const float unit = (r[Chest].y() - r[Spine].y()) / 200;
    auto mat = m.transform.matrix();
    auto sample = [&](V p) {
        float y = p.y();
        if (face || m.name == "Hair.Cap")
            return blend(Head, Head, 0);
        if (hair)
            return blend(Head, HairTip, ramp(0, 240 * unit, r[HairTip].y() - y));
        int arm = p.x() > 0 ? ArmL : ArmR, leg = p.x() > 0 ? ThighL : ThighR;
        auto along = [&](int a, int b) {
            auto axis = r[b] - r[a];
            return V::dotProduct(p - r[a], axis) / axis.lengthSquared();
        };
        if (arms && y < r[Neck].y() + 30 * unit && y > r[Hips].y() - 130 * unit) {
            float t = along(arm, arm + 1);
            float lateral = (std::abs(p.x()) - std::abs(r[arm].x())) / unit;
            // Below the armpit the torso and thighs project along the same axis
            // as the sleeve. Reject points too far inside that axis.
            float inner = (r[arm].y() - y) / unit - lateral * .9f;
            float above = (y - r[arm].y()) / unit;
            float root = ramp(-56, 40, lateral) * ramp(-.16f, .24f, t) * (1 - ramp(90, 157, inner));
            // Across the crown, spread rotation along the humerus. On the
            // underside keep the narrower fold between sleeve and rib cage.
            float cap = ramp(-15, 58, .656f * lateral + .755f * above);
            float rounded = ramp(-.34f, .37f, t);
            float shoulder = std::lerp(root, rounded, cap);
            float collar = ramp(48, 162, std::abs(p.x()) / unit) * ramp(-160, -8, above) *
                           (1 - ramp(-12, 21, (y - r[Neck].y()) / unit));
            if (shoulder > 0 || collar > 0) {
                if (t < .6f) {
                    int clavicle = arm == ArmL ? ClavicleL : ClavicleR;
                    int a = qRound(255 * shoulder), c = qRound((255 - a) * collar);
                    int n = qRound((255 - a - c) * ramp(-24, 0, (y - r[Neck].y()) / unit));
                    return Skin{{Chest, quint8(clavicle), quint8(arm), Neck},
                                {quint8(255 - a - c - n), quint8(c), quint8(a), quint8(n)}};
                }
                if (t < 1.4f)
                    return blend(arm, arm + 1, ramp(.78f, 1.22f, t));
                return blend(arm + 1, arm + 2, ramp(.83f, 1.17f, along(arm + 1, arm + 2)));
            }
        }
        if (coat || panel) {
            // Gold edging and embroidery follow the cloth. Fade smoothly across
            // the centre so opposite strides cannot split the back seam.
            float w = ramp(0, 320 * unit, r[CoatTip].y() - y);
            if (panel)
                return blend(Hips, CoatTip, w);
            int total = qRound(255 * w);
            int thigh = qRound(total * .78f);
            int left = qRound(thigh * ramp(-104 * unit, 104 * unit, p.x()));
            return Skin{
                {Hips, CoatTip, ThighL, ThighR},
                {quint8(255 - total), quint8(total - thigh), quint8(left), quint8(thigh - left)}};
        }
        if (y < r[Hips].y() + 60 * unit) {
            float t = (r[leg].y() - y) / (r[leg].y() - r[leg + 1].y());
            if (t < .55f) {
                // Keep the central bridge attached to the pelvis, then release
                // the inner thigh gradually as the two legs separate.
                float inside = ramp(0, std::abs(r[leg].x()), std::abs(p.x()));
                float release = ramp(0, .33f, t);
                float flexion = ramp(-.2f, .44f, t);
                return blend(Hips, leg, flexion * std::lerp(inside, 1.f, release));
            }
            if (t < 1.45f) {
                // A wider transition on the compressed side avoids a hard
                // crease. Keep the front tighter to retain the kneecap.
                float front = ramp(-30, 50, p.z() / unit);
                float width = std::lerp(.42f, .26f, front);
                return blend(leg, leg + 1, ramp(1 - width, 1 + width, t));
            }
            return blend(leg + 1, leg + 2, ramp(.87f, 1.11f, along(leg + 1, leg + 2)));
        }
        if (y < r[Spine].y() + 70 * unit)
            return blend(Hips, Spine, ramp(-80, 70, (y - r[Spine].y()) / unit));
        if (y < r[Chest].y() + 120 * unit)
            return blend(Spine, Chest, ramp(-120, 120, (y - r[Chest].y()) / unit));
        if (y < r[Neck].y())
            return blend(Chest, Neck, ramp(-24, 0, (y - r[Neck].y()) / unit));
        return blend(Neck, Head, ramp(r[Neck].y(), r[Head].y(), y));
    };
    QList<Skin> result;
    result.reserve(m.points.size());
    for (auto p : m.points)
        result.append(sample(mat.map(p)));
    return result;
}
} // namespace deylam
