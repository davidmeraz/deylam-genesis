#include "modeling/staff.h"
#include "modeling/workshop.h"
#include "appearance/celestial.h"
#include <algorithm>
namespace deylam {
using namespace workshop;
// Horizontal sections of a folded blade. The front and back ridges give
// the two wings thickness even when viewed edge-on.
namespace {
struct Fold {
    float y, left, right, depth, z = 0;
};
Shape blade(const QList<Fold> &rows) {
    Shape m;
    int last = -1;
    for (const auto &[y, l, r, d, z] : rows) {
        const int k = m.points.size();
        const float x = (l + r) / 2;
        m.points << V(x, y, z + d) << V(r, y, z) << V(x, y, z - d) << V(l, y, z);
        if (last < 0)
            m.faces.append({0, 1, 2, 3});
        else
            m.join(last, k, 4);
        last = k;
    }
    m.faces.append({last + 3, last + 2, last + 1, last});
    return m;
}

} // namespace
J createStaff(Scene &s, const J &options) {
    require(s.anatomy.profile.isEmpty(), "Crea el báculo en Objetos");
    const auto id = options.value("element").toString("light");
    const auto element = std::ranges::find(staffElements, id, &StaffElement::id);
    require(element != staffElements.end() &&
                (!options.contains("element") || options["element"].isString()),
            "Elemento del báculo desconocido");
    float x = 0;
    for (const auto &part : std::as_const(s.meshes)) {
        const auto matrix = part.transform.matrix();
        for (auto p : part.points)
            x = std::max(x, matrix.map(p).x());
    }
    const bool first = s.meshes.empty();
    Workshop add{s, first ? 0.f : x + .20f};
    QString group = "Báculo del Alba";
    for (int n = 2; std::ranges::find(std::as_const(s.meshes), group, &Mesh::parent) != s.meshes.cend();
         ++n)
        group = "Báculo del Alba " + QString::number(n);
    const QString white = "#eeeaf8", silver = "#aaa5be", navy = "#202053", gold = "#ffbf49";
    auto pearl = [&](Shape m, QString label, QString color) {
        add(m, label, group, color, "metal", 48);
    };
    auto gilt = [&](Shape m, QString label) { add(m, label, group, gold, "polished", 93); };
    Shape shaft;
    shaft.turn(
        {{0, 107}, {14, 107}, {14.5f, 150}, {17, 837}, {17, 1050}, {19, 1408}, {22, 1445}, {0, 1445}},
        16);
    pearl(shaft, "Vara de nácar", white);
    Shape tip;
    tip.turn({{0, 0}, {30, 53}, {20, 87}, {16, 115}, {0, 115}}, 8);
    pearl(tip, "Regatón", silver);
    Shape rings, trims;
    for (float y : {123.f, 840.f, 1058.f, 1454.f}) {
        rings.turn({{16, y - 12}, {20, y - 10}, {24, y}, {20, y + 10}, {16, y + 12}}, 12);
        trims.ring(20.6f, y - 8, 1.35f, 32);
        trims.ring(20.6f, y + 8, 1.35f, 32);
    }
    pearl(rings, "Anillos biselados", white);
    gilt(trims, "Filetes de los anillos");
    Shape grip, seams;
    grip.turn({{16, 849}, {18.8f, 849}, {19, 1049}, {16, 1049}}, 32);
    for (int side : {-1, 1}) {
        Path seam;
        for (int i = 0; i <= 360; ++i)
            seam << polar(tau * i / 120.f, 19.1f, 850 + 198.f * i / 360);
        if (side < 0)
            for (auto &p : seam)
                p.setY(1899 - p.y());
        seams.wire(seam, .72f);
    }
    add(grip, "Empuñadura", group, navy, "leather", 32);
    add(seams, "Costuras cruzadas", group, "#100d2d", "leather", 12);
    // Swept enamel and raised rails follow the taper of the shaft.
    Shape enamel, rails;
    for (float y : {449.f, 1122.f}) {
        const auto helix = [y](float a, float offset, float extra) {
            const float h = y + (a + pi) * 78 / pi + offset;
            const float r = h < 837 ? 14.5f + 2.5f * (h - 150) / 687 : 17 + 2 * (h - 1050) / 358;
            return polar(a, r + extra, h);
        };
        Path lower, upper;
        for (int i = 0; i <= 128; ++i) {
            const float a = tau * i / 128 - pi;
            lower << helix(a, 0, 1);
            upper << helix(a, 78, 1);
            int k = enamel.points.size();
            enamel.points << helix(a, 78, -.8f) << helix(a, 78, 1) << helix(a, 0, 1)
                          << helix(a, 0, -.8f);
            if (i)
                enamel.join(k - 4, k, 4);
            else
                enamel.faces.append({k, k + 1, k + 2, k + 3});
            if (i == 128)
                enamel.faces.append({k + 3, k + 2, k + 1, k});
        }
        rails.wire(lower, 1.65f);
        rails.wire(upper, 1.65f);
    }
    add(enamel, "Espirales de esmalte", group, navy, "leather", 31);
    gilt(rails, "Bordes de las espirales");
    pearl(blade({{1440, -9, 9, 14}, {1496, -54, 51, 31}, {1511, -49, 44, 29}, {1537, -13, 12, 12}}),
          "Cruz del alba", silver);
    auto jewel = [&](float y, float w, float h, float z, QString label) {
        auto diamond = [&](float scale, float offset, float depth) {
            return blade({{y - h * scale, -1, 1, 1, z + offset},
                          {y, -w * scale, w * scale, depth, z + offset},
                          {y + h * scale, -1, 1, 1, z + offset}});
        };
        pearl(diamond(1.65f, 0, 18), label + " · Marco", white);
        gilt(diamond(1.16f, 8, 13), label + " · Oro");
        auto gem = diamond(.96f, 14, 16);
        add(gem, label, group, element->color, "gem", 98, 36);
    };
    jewel(1495, 17, 35, 25, "Rombo solar");
    jewel(53, 12, 25, 19, "Rombo del pie");
    // Unequal crescent wings, with independent blue insets and folded outer plates.
    auto wing = blade({{1502, -42, -6, 13},
                       {1556, -91, -23, 23},
                       {1617, -125, -73, 21},
                       {1668, -147, -99, 17},
                       {1693, -152, -101, 15},
                       {1722, -138, -99, 14},
                       {1752, -119, -92, 12},
                       {1782, -96, -79, 9},
                       {1808, -72, -63, 6},
                       {1830, -49, -47, 1}});
    add(wing, "Ala de sombra", group, navy, "leather", 30);
    pearl(blade({{1648, -130, -127, 2, 12},
                 {1692, -153, -123, 10, 12},
                 {1723, -139, -115, 10, 12},
                 {1752, -120, -104, 8, 12},
                 {1783, -96, -86, 6, 10},
                 {1809, -72, -67, 4, 6},
                 {1830, -49, -47, 1}}),
          "Filo creciente", white);
    Shape fillet;
    fillet.wire({{-127, 1648, 18},
                 {-123, 1692, 17},
                 {-115, 1723, 16},
                 {-104, 1752, 14},
                 {-86, 1783, 12},
                 {-67, 1809, 7},
                 {-48, 1830, 1}},
                2, false, .84f);
    gilt(fillet, "Arco de oro");
    pearl(blade({{1526, -20, -16, 2, 23},
                 {1554, -48, -23, 8, 23},
                 {1585, -117, -53, 18, 23},
                 {1622, -136, -97, 14, 23},
                 {1671, -154, -152, 1, 21}}),
          "Pliegue izquierdo", white);
    pearl(blade({{1511, 7, 41, 13},
                 {1565, 28, 66, 20},
                 {1595, 45, 88, 17},
                 {1622, 67, 101, 12},
                 {1650, 96, 108, 6},
                 {1676, 107, 109, 1}}),
          "Ala de plata", white);
    auto inset = blade({{1532, 13, 16, 1, 12}, {1606, 47, 79, 10, 16}, {1613, 84, 87, 1, 12}});
    add(inset, "Ónice del ala", group, navy, "leather", 22);
    Shape line;
    line.wire({{14, 1532, 14}, {48, 1606, 18}, {86, 1613, 14}}, 2.6f, false, .66f);
    gilt(line, "Galón del ala");
    Shape orb, halo;
    orb.bead({0, 1692, 0}, 65, 80);
    halo.bead({0, 1692, 0}, 98, 48);
    add(halo, "Resplandor", group, element->color, "halo", 65, 75);
    add(orb, "Orbe", group, element->color, "orb", 96, 70);
    if (first) {
        s.cam = Camera{0, 0};
        s.cam.ortho = true;
        s.cam.side = "front";
        s.grid = s.axes = s.quad = false;
        s.style = "solid";
        s.celestial = lighting(s);
        s.celestial["background"] = "#110c21";
        s.celestial["light"] = "#fffbf5";
        s.celestial["shade"] = "#574875";
        s.celestial["gloss"] = 60;
        s.celestial["rim"] = 42;
    }
    s.celestial["enabled"] = true;
    s.edit = false;
    s.frame();
    if (first)
        s.cam.span = 2.10f;
    s.selection = {};
    return s.stats();
}

} // namespace deylam
