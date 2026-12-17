#include "osteology.h"
namespace deylam {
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
        bone("Scapula" + suffix, c, r[a], blade, 20, true);
        bone("Scapula" + suffix, c, r[a] + local(-88, 0, -44), blade, 18, true);
        link(a + 1, 14);
        for (int sign : {-1, 1}) {
            V delta = local(7, 8, 0) * sign;
            bone((sign > 0 ? "Ulna" : "Radius") + suffix, a + 1, r[a + 1] + delta,
                 r[a + 2] + delta * .72f, 7);
        }
        bone("Pelvis" + suffix, Hips, r[Hips], r[l], 24);
        bone("Ilium" + suffix, Hips, r[l], r[l] + local(22, 103, -15), 39, true);
        link(l + 1, 20);
        link(l + 2, 15);
        bone("Patella" + suffix, l + 1, r[l + 1] + local(0, 20, 37), r[l + 1] + local(0, -17, 37), 17,
             true);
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
        bone(boneNames[j] + ".Tip", j, r[j], r.tips[d], 3);
    }
    return out;
}
J skeletonData(const Rig &r) {
    A joints, shapes;
    for (int i = 0; i < JointCount; ++i)
        joints.append(J{{"name", boneNames[i]}, {"parent", parentJoint[i]}, {"pivot", arr(r[i])}});
    for (const auto &b : anatomyBones(r))
        shapes.append(J{{"name", b.name},
                        {"driver", b.driver},
                        {"start", arr(b.start)},
                        {"end", arr(b.end)},
                        {"radius", b.radius},
                        {"rounded", b.rounded}});
    return {{"joints", joints}, {"shapes", shapes}};
}
} // namespace deylam
