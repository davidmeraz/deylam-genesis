#include <QtMath>
#include "anatomy/osteology.h"
#include "rig/footrig.h"
namespace deylam {
JointRange jointRange(int j) {
    const V x(1, 0, 0);
    switch (j) {
    case KneeL:
    case KneeR:
        return {x, -4, 145, true};
    case ElbowL:
    case ElbowR: {
        const float side = j == ElbowL ? 1.f : -1.f;
        return {V(1, side, 0).normalized(), -148, 4, true};
    }
    case FootL:
    case FootR:
        return {x, -48, 58};
    case HandL:
    case HandR:
        return {x, -85, 85};
    case Spine:
    case Chest:
        return {x, -38, 50};
    case Neck:
        return {x, -42, 50};
    case Head:
        return {x, -60, 70};
    case ClavicleL:
    case ClavicleR:
        return {V(0, 0, 1), -40, 40};
    case ThighL:
    case ThighR:
        return {x, -135, 50};
    case ForefootL:
    case ForefootR:
        return {x, -55, 38};
    case HeelL:
    case HeelR:
        return {x, -32, 32};
    default:
        if (j >= FirstToe)
            return {x, -65, 70};
        if (j >= FirstFinger)
            return {x, -105, 105};
        return {x, -180, 180};
    }
}
QQuaternion limitedRotation(int j, QQuaternion q) {
    auto range = jointRange(j);
    if (range.maximum == 180)
        return q;
    if (q.scalar() < 0)
        q = -q;
    float d = V::dotProduct(q.vector(), range.axis);
    float angle = qRadiansToDegrees(2.f * std::atan2(d, q.scalar()));
    auto axial = QQuaternion::fromAxisAndAngle(range.axis, angle);
    auto residual = axial.conjugated() * q;
    // Keep forearm roll and a small amount of off-axis motion at the hinge.
    float cone =
        range.hinge ? (j == KneeL || j == KneeR ? 12.f : 90.f) : std::max(-range.minimum, range.maximum);
    float spread =
        qRadiansToDegrees(2.f * std::atan2(residual.vector().length(), std::abs(residual.scalar())));
    if (spread > cone)
        residual = QQuaternion::slerp({}, residual, cone / spread);
    return (QQuaternion::fromAxisAndAngle(range.axis, std::clamp(angle, range.minimum, range.maximum)) *
            residual)
        .normalized();
}
J rigData(const RigOptions &o) {
    J pivots;
    for (auto [joint, delta] : o.pivots.asKeyValueRange())
        pivots[boneNames[joint]] = arr(delta);
    return {{"adaptiveFeet", o.adaptiveFeet},
            {"autoFit", o.autoFit},
            {"ground", o.ground},
            {"balance", o.balance},
            {"pelvis", arr(o.pelvis)},
            {"muscle", o.muscle},
            {"twist", o.twist},
            {"limits", o.limits},
            {"pivots", pivots}};
}
RigOptions readRig(J rig) {
    RigOptions result;
    auto offsets = rig.take("pivots");
    require(offsets.isUndefined() || offsets.isObject(), "Pivotes inválidos");
    const auto pivots = offsets.toObject();
    for (auto it = pivots.begin(); it != pivots.end(); ++it)
        editPivot(result, {{"bone", it.key()}, {"offset", it.value()}});
    configureRig(result, rig);
    return result;
}
void configureRig(RigOptions &o, const J &values) {
    for (auto it = values.begin(); it != values.end(); ++it) {
        auto key = it.key();
        auto v = it.value();
        if (key == "limits" && v.isBool())
            o.limits = v.toBool();
        else if (key == "twist" && v.isBool())
            o.twist = v.toBool();
        else if (key == "muscle" && v.toInt(-1) >= 0 && v.toInt() <= 100)
            o.muscle = v.toInt();
        else if (key == "ground" && v.isBool())
            o.ground = v.toBool();
        else if (key == "adaptiveFeet" && v.isBool())
            o.adaptiveFeet = v.toBool();
        else if (key == "autoFit" && v.isBool())
            o.autoFit = v.toBool();
        else if (key == "balance" && v.toInt(-1) >= 0 && v.toInt() <= 100)
            o.balance = v.toInt();
        else if (key == "pelvis") {
            auto offset = vec(v);
            require(offset.length() <= 300, "Pelvis fuera de rango");
            o.pelvis = offset;
        } else
            require(false, "Ajuste de rig inválido: " + key);
    }
}
void editPivot(RigOptions &o, const J &j) {
    QString name = j["bone"].toString();
    int joint = boneNames.indexOf(name);
    V delta = vec(j["offset"]);
    require(joint >= 0 && delta.length() <= (joint >= FirstFinger ? 5.f : 40.f),
            "Pivote fuera de rango");
    require(!j.contains("mirror") || j["mirror"].isBool(), "Simetría inválida");
    auto set = [&](int index, V offset) {
        if (offset.isNull())
            o.pivots.remove(index);
        else
            o.pivots[index] = offset;
    };
    set(joint, delta);
    if (j["mirror"].toBool() && (name.endsWith(".L") || name.endsWith(".R"))) {
        name.back() = name.endsWith(".L") ? 'R' : 'L';
        int other = boneNames.indexOf(name);
        require(other >= 0, "Falta articulación simétrica");
        set(other, V(-delta.x(), delta.y(), delta.z()));
    }
}

QList<BoneShape> anatomyBones(const Rig &r) {
    QList<BoneShape> out;
    const float mm = r[Head].y() / 1574.f;
    auto bone = [&](QString name, int driver, V a, V b, float radius, bool round = false) {
        if ((a - b).lengthSquared() > 1.e-10f)
            out.append({name, driver, a, b, radius * mm, round});
    };
    auto link = [&](int j, float radius) {
        int parent = parentJoint[j];
        bone(boneNames[j], parent, r[parent], r[j], radius);
    };
    link(Spine, 24);
    link(Chest, 23);
    link(Neck, 21);
    V mid = (r[Neck] + r[Head]) * .5f;
    bone("Cervical.1", Neck, r[Neck], mid, 17);
    bone("Cervical.2", Neck, mid, r[Head], 16);
    V head = r[Head];
    bone("Cranium", Head, head + mm * V(0, 33, 0), head + mm * V(0, 211, 0), 73, true);
    for (int side : {-1, 1}) {
        QString suffix = side > 0 ? ".L" : ".R";
        auto local = [&](float x, float y, float z) { return mm * V(side * x, y, z); };
        int a = side > 0 ? ArmL : ArmR, l = side > 0 ? ThighL : ThighR;
        int c = parentJoint[a], heel = side > 0 ? HeelL : HeelR;
        V jaw = head + local(47, 32, 24);
        bone("Jaw" + suffix, Head, jaw, head + local(0, 8, 87), 10);
        bone("Mandible" + suffix, Head, jaw, jaw + local(5, 35, -4), 9);
        for (int i = 0; i < 6; ++i) {
            V origin = r[Chest] + local(0, 168 - i * 27, -34);
            V arc = origin + local((110 - i * 4) * std::abs(r[a].x()) / (190 * mm), -22, 40);
            bone("Rib" + suffix, Chest, origin, arc, 6);
            bone("Rib" + suffix, Chest, arc, origin + local(13, -42, 111), 6);
        }
        bone("Clavicle" + suffix, c, r[c], r[a], 11);
        V blade = r[a] + local(-54, -106, -49);
        bone("Scapula" + suffix, r.twist ? paletteSize + (side < 0) : c, r[a], blade, 20, true);
        bone("Scapula" + suffix, r.twist ? paletteSize + (side < 0) : c, r[a] + local(-88, 0, -44),
             blade, 18, true);
        link(a + 1, 14);
        for (int sign : {-1, 1}) {
            V delta = local(7, 8, 0) * sign;
            bone((sign > 0 ? "Ulna" : "Radius") + suffix, a + 1, r[a + 1] + delta,
                 r[a + 2] + delta * .72f, 7);
        }
        bone("Pelvis" + suffix, Hips, r[Hips], r[l], 24);
        bone("Ilium" + suffix, Hips, r[l], r[l] + local(22, 103, -15), 39, true);
        const int knee = l + 1;
        // Both shafts taper to the same point. Give the joint bearing surfaces
        // on either side of that pivot, also when the artist moves the knee.
        const V center = r[knee];
        const V up = (r[l] - center).normalized() * mm;
        const V down = (r[l + 2] - center).normalized() * mm;
        // The axis of rotation sits behind the shafts. Let each flare
        // approach it from the front, with a proportion-scaled upper bound.
        const V femur = V(0, 0, std::clamp(.4f * (r[l].z() - center.z()), 0.f, 32 * mm));
        const V tibia = V(0, 0, std::clamp(.6f * (r[l + 2].z() - center.z()), 0.f, 25 * mm));
        const BoneShape thigh{boneNames[knee], l, r[l], center, 20 * mm, false, {}, femur};
        const BoneShape shin{boneNames[l + 2], knee, center, r[l + 2], 15 * mm, false, tibia};
        if ((thigh.end - thigh.start).lengthSquared() > 1.e-10f)
            out << thigh;
        if ((shin.end - shin.start).lengthSquared() > 1.e-10f)
            out << shin;
        bone("DistalFemur" + suffix, l, thigh.ringCenter(7), center, 14, true);
        for (int sign : {-1, 1}) {
            const V axis = center + local(10 * sign, 0, 0);
            bone((sign < 0 ? "MedialCondyle" : "LateralCondyle") + suffix, l,
                 axis + 27 * up, axis - 18 * up, 16, true);
        }
        bone("Trochlea" + suffix, l, center + local(-19, 0, 0), center + local(19, 0, 0), 21, true);
        bone("ProximalTibia" + suffix, knee, center, shin.ringCenter(1) + 8 * down, 13, true);
        const V plateau = center + 16 * down;
        bone("TibialPlateau" + suffix, knee, plateau + local(-23, 0, 0),
             plateau + local(23, 0, 0), 12, true);
        // The muscle helper displaces skin. Keep the rigid patella on the
        // trochlea instead, following the half-angle of the knee flexion.
        bone("Patella" + suffix, r.preserveVolume ? supportIndex(knee) : knee,
             center + local(0, 19, 29), center + local(0, -16, 28), 13, true);
        link(heel, 14);
        link(side > 0 ? ForefootL : ForefootR, 12);
        bone("Arch" + suffix, l + 2, r[heel], r[side > 0 ? ForefootL : ForefootR], 10);
    }
    for (int i = FirstFinger; i < ForefootL; ++i)
        link(i, 3.6f);
    for (int i = FirstToe; i < HeelL; ++i)
        link(i, 3.f);
    for (int d = 0; d < int(r.tips.size()); ++d) {
        int j = tipParent(d);
        float radius = 3.f;
        if (d >= 10 && r.toeFit && r.toeFit->fitted[(d - 10) / 5])
            radius = std::min(radius, r.toeFit->tipRadius[d - 10] / mm);
        bone(boneNames[j] + ".Tip", j, r[j], r.tips[d], radius);
    }
    return out;
}
J skeletonData(const Rig &r) {
    A joints, shapes;
    for (int i = 0; i < JointCount; ++i)
        joints.append(J{{"name", boneNames[i]}, {"parent", parentJoint[i]}, {"pivot", arr(r[i])}});
    for (const auto &b : anatomyBones(r)) {
        J shape{{"name", b.name}, {"driver", b.driver}, {"start", arr(b.start)},
                {"end", arr(b.end)}, {"radius", b.radius}, {"rounded", b.rounded}};
        if (!b.startBow.isNull() || !b.endBow.isNull()) {
            A rings;
            for (int i = 1; i < 8; ++i)
                rings.append(arr(b.ringCenter(i)));
            shape["rings"] = rings;
        }
        shapes.append(shape);
    }
    return {{"joints", joints}, {"shapes", shapes}};
}
} // namespace deylam
