#include "modeling/potion.h"
#include "appearance/celestial.h"
#include <QRegularExpression>
#include <algorithm>
#include "modeling/workshop.h"

namespace deylam {
using namespace workshop;
namespace {
float bulb(float y, float inset = 0) {
    float t = (y - 69) / (66 - inset);
    return (63 - inset) * std::sqrt(std::max(0.f, 1 - t * t));
}
V wall(float angle, float y, float relief = 0) { return polar(angle, bulb(y) + relief, y); }

// The long-necked collection uses one common meridian for the wall, the
// meniscus and the liquid. Measurements are radii in millimetres.
struct Vial {
    Shape glass, liquid, surface;
    Shape base, collar, belt, clasp, stopper, drop;

    static float radius(float h) {
        return h < 96 ? 10.85f + (h - 27) * (14.f / 69.f) : 24.85f - (h - 96) * .55f;
    }

    void vessel(int fill) {
        // One hollow, closed shell with a curved neck, lip and recessed floor.
        glass.turn({{0, 23},
                    {8.2f, 23},
                    {9.9f, 24.1f},
                    {radius(27), 27},
                    {radius(60), 60},
                    {radius(94), 94},
                    {24.8f, 95.6f},
                    {24.7f, 96.3f},
                    {radius(98), 98},
                    {radius(115), 115},
                    {12.3f, 119},
                    {10.6f, 121},
                    {9.2f, 126},
                    {8.25f, 131},
                    {7.65f, 137},
                    {7.4f, 143},
                    {7.6f, 150},
                    {8.2f, 156},
                    {9, 160},
                    {9.4f, 162},
                    {9.4f, 164},
                    {8.9f, 165},
                    {6.9f, 165},
                    {6.4f, 164},
                    {6.4f, 160},
                    {5.8f, 155},
                    {5.3f, 148},
                    {5.25f, 142},
                    {5.45f, 137},
                    {6.1f, 131},
                    {7.2f, 125},
                    {8.9f, 120},
                    {radius(115) - 1.55f, 115},
                    {radius(98) - 1.55f, 98},
                    {23.2f, 95.8f},
                    {radius(94) - 1.55f, 94},
                    {radius(60) - 1.55f, 60},
                    {radius(28) - 1.55f, 28},
                    {8.65f, 26.5f},
                    {0, 26.5f}},
                   64);

        const float level = 27 + .92f * fill;
        const float r = radius(level) - 2;
        Section dose{{0, 27}, {7.9f, 27}, {radius(28) - 2, 28}};
        for (float h : {40.f, 62.f, 80.f, 94.f, 96.f, 98.f})
            if (h < level - .1f)
                dose.append({radius(h) - 2, h});
        dose += Section{
            {r, level}, {r - .28f, level + .36f}, {r - .95f, level + .07f}, {r - 2, level}, {0, level}};
        liquid.turn(dose, 64);
        surface.ring(r - .36f, level + .32f, .23f, 64);
    }

    void fittings() {
        base.turn({{0, 0},          {16.4f, 0},     {18.35f, .65f},  {19.25f, 2},    {19.4f, 3.2f},
                   {19.1f, 4.5f},   {18.45f, 6},    {16.1f, 9.4f},   {13.8f, 13.4f}, {12.45f, 16.1f},
                   {12.55f, 17.2f}, {13.8f, 18.6f}, {14.75f, 20.6f}, {14.9f, 22.6f}, {14.55f, 24.3f},
                   {13.55f, 26},    {11.8f, 27.5f}, {10.5f, 27.7f},  {9.5f, 26.4f},  {9.2f, 23},
                   {0, 22}});
        base.ring(18.7f, 2, .71f);
        base.ring(12.83f, 17.6f, .6f);
        collar.turn({{11.15f, 117},
                     {13.55f, 116.1f},
                     {15.5f, 117},
                     {16.65f, 118.6f},
                     {16.95f, 120.3f},
                     {16.65f, 121.5f},
                     {15.7f, 122.55f},
                     {13.95f, 123.6f},
                     {11.2f, 124.35f},
                     {9.45f, 125.6f},
                     {8.7f, 125.55f},
                     {8.7f, 121}});
        collar.ring(16.3f, 119, .55f);
        // A gently scalloped belt meets an oval clasp at the front.
        Path wave;
        for (int k = 0; k < 128; ++k) {
            const float a = tau * k / 128;
            wave << polar(a, 24.65f, 94.85f + .83f * std::cos(6 * a));
        }
        belt.wire(wave, 1.72f, true, 0, 14);
        clasp.turn({{0, -2.1f},
                    {5, -1.7f},
                    {6.05f, -.6f},
                    {6.22f, .5f},
                    {5.8f, 1.25f},
                    {5.15f, 1.52f},
                    {4.95f, 1.36f},
                    {3.9f, 2.05f},
                    {2, 2.5f},
                    {0, 2.6f}},
                   40, {0, 0, 25.6f}, {0, 0, 1});
        for (V &p : clasp.points)
            p.setY(95.15f + p.y() * .68f);

        stopper.turn({{0, 160.1f},
                      {8.8f, 160.1f},
                      {9.65f, 160.7f},
                      {10.25f, 163},
                      {11.4f, 165.7f},
                      {12.3f, 167.2f},
                      {12.75f, 169.2f},
                      {12.38f, 171.2f},
                      {11.5f, 172.8f},
                      {10.1f, 174},
                      {8.7f, 174.1f},
                      {7.2f, 172},
                      {0, 171.5f}});
        stopper.ring(11.48f, 166, .44f);
        stopper.ring(9.1f, 173.4f, .83f);
        drop.turn({{0, 171.7f},
                   {6.9f, 171.7f},
                   {8.55f, 172.5f},
                   {10, 174.1f},
                   {11.32f, 176.5f},
                   {11.81f, 179.1f},
                   {11.78f, 181.4f},
                   {11.18f, 184.1f},
                   {9.93f, 186.9f},
                   {8.32f, 189.6f},
                   {6.07f, 192.8f},
                   {3.44f, 196.05f},
                   {.6f, 199.65f},
                   {0, 200}},
                  48);
    }
};

struct Flask {
    Shape glass, liquid, surface, stars, bubbles;
    Shape foot, inlay, rim, stems, tracery, pearls, stones;
    Shape band, cord, setting, cork, flecks, crown, finial;
    Shape moon, sigil, jewel, chain, pendant, drop;

    void vessel(float level) {
        Section shell{{0, 8}, {30, 8}};
        for (float y = 12; y <= 128; y += 2)
            shell.append({bulb(y), y});
        shell += Section{{23, 131},   {19.5, 134}, {17.5, 138}, {17, 142},   {17, 156},   {18, 157},
                         {23, 157.5}, {24.5, 159}, {25, 161},   {25, 166},   {24.5, 168}, {23, 169.5},
                         {21, 170},   {15.5, 170}, {14, 169},   {13.5, 167}, {13.5, 142}, {14, 137},
                         {16, 133},   {20, 129},   {26, 126}};
        for (float y = 124; y >= 14; y -= 2)
            shell.append({bulb(y, 3), y});
        shell += Section{{23, 13}, {0, 13}};
        glass.turn(shell, 96);

        Section dose{{0, 14}, {26, 14}};
        for (float y = 15; y < level - 1; y += 1.5f)
            dose.append({bulb(y, 4), y});
        const float r = bulb(level, 4);
        dose += Section{
            {r, level}, {r - .35f, level + .65f}, {r - 1.1f, level + .2f}, {r - 3, level}, {0, level}};
        liquid.turn(dose, 96);
        surface.ring(r - .55f, level + .55f, .55f, 96);
        // Individual lights hang in the liquid and just above the meniscus.
        for (int i = 0; i < 57; ++i) {
            const float y = 21 + std::fmod(13.71f * i, level - 23);
            float a = 2.39996f * i, size = .65f + .21f * (i * 5 % 7);
            V p = polar(a, bulb(y, 8) - (i % 3) * 1.6f, y);
            if (i % 3 == 0)
                stars.star(p, size * .83f, size * 1.28f);
            else {
                bubbles.bead(p, size);
                stars.bead(p + polar(a, .72f * size, .59f * size), .27f * size, 6);
            }
        }
        for (int i = 0; i < 11; ++i) {
            float y = level + 3 + (122 - level) * ((i * 7) % 11) / 11;
            V p = polar(2.4f * i + .6f, bulb(y, 12) * .83f, y);
            if (i % 3 == 1)
                stars.star(p, 1.45f, 2.6f);
            else
                bubbles.bead(p, .65f + .32f * (i % 4), 12);
        }
    }

    void cradle() {
        foot.turn({{0, 0},
                   {35, 0},
                   {38, .6f},
                   {39, 1.7f},
                   {39, 3},
                   {38, 4.3f},
                   {36, 5},
                   {36, 9},
                   {39, 11},
                   {40, 12.5f},
                   {40, 14},
                   {38, 15},
                   {35, 15},
                   {30, 11},
                   {0, 11}});
        inlay.turn({{35, 4}, {36.7f, 4.5f}, {37.4f, 6}, {37.3f, 9}, {36, 10}, {35, 10}});
        rim.ring(38, 3.6f, .85f);
        rim.ring(37.3f, 10, 1.1f);
        rim.ring(40, 13.2f, .95f);
        for (int j = 0; j < 48; ++j)
            pearls.bead(polar(tau * j / 48, 37.3f, 7), j % 4 ? .68f : 1.38f);
        // Two overlapping rows of pierced lotus petals hug the bowl.
        for (int i = 0; i < 12; ++i) {
            float a = tau * i / 12;
            float high = i % 2 ? 37 : 28;
            for (float sign : {-1.f, 1.f}) {
                Path p, q;
                for (int k = 0; k <= 24; ++k) {
                    float t = k / 24.f;
                    p << wall(a + sign * (.235f * (1 - t) + .08f * std::sin(tau * t)),
                              14 + (high - 14) * t, 1.05f);
                    q << wall(a + sign * .23f * t, 14 + 6 * std::sin(pi * t), 2.2f);
                }
                stems.wire(p, 1.35f, false, .51f);
                tracery.wire(q, .63f);
            }
            pearls.bead(wall(a, high, 1.1f), 1.5f);
            if (i % 2)
                stones.turn({{0, -1.8f}, {3.2f, 0}, {3.1f, 1}, {1.6f, 2.8f}, {0, 3.2f}}, 8,
                            wall(a, 25, 1), polar(a, .86f, -.51f).normalized());
        }
    }

    void collar() {
        setting.turn({{18, 133},
                      {22.8f, 130},
                      {25.9f, 129},
                      {26.6f, 130.2f},
                      {25.4f, 131.3f},
                      {21, 134},
                      {20.4f, 136},
                      {18, 136}});
        inlay.turn({{20, 133}, {22.8f, 132}, {24.6f, 132}, {21.6f, 134.6f}, {20, 134.6f}});
        rim.ring(25.4f, 131, .74f);
        band.turn({{16, 135},
                   {19.8f, 135},
                   {20.5f, 136.5f},
                   {19.8f, 140},
                   {19, 143},
                   {19, 151},
                   {19.8f, 153},
                   {19.6f, 155},
                   {16, 155}});
        for (auto ring : {V(20, 136, 1.35f), V(19.7f, 141, .74f), V(19, 151, .85f), V(19.5f, 154, 1.4f),
                          V(24.7f, 161, .82f), V(24.7f, 166, .82f)})
            setting.ring(ring.x(), ring.y(), ring.z());
        for (int j = 0; j < 2; ++j) {
            Path p;
            for (int k = 0; k < 240; ++k) {
                float a = tau * k / 240;
                p << polar(a, 19.7f + .68f * std::cos(18 * a + j * pi),
                           146 + 2.4f * std::sin(18 * a + j * pi));
            }
            cord.wire(p, .94f, true);
        }
        for (int i = 0; i < 8; ++i) {
            float a = tau * i / 8;
            pearls.bead(polar(a, 25.1f, 131.5f), 1.32f);
            pearls.bead(polar(a + pi / 8, 25.1f, 131.5f), 1.32f);
            for (float sign : {-1.f, 1.f}) {
                Path p, q;
                for (int k = 0; k <= 32; ++k) {
                    float t = k / 32.f;
                    p << wall(a + sign * (pi / 8 * (1 - t) + .09f * std::sin(tau * t)), 130 - 21 * t,
                              1.1f);
                    q << wall(a + sign * (pi / 8 * t), 130 - 14 * std::sin(pi * t), 1.8f);
                }
                stems.wire(p, 1.48f, false, .38f);
                tracery.wire(q, .81f);
            }
            const V normal = polar(a, .798f, .602f).normalized(), center = wall(a, 111, 1.4f);
            setting.turn({{0, -2}, {4.2f, -1}, {5, 0}, {4.9f, 1}, {4.1f, 2}, {0, 2}}, 20, center,
                         normal);
            stones.turn({{0, 1}, {3.5f, 1.8f}, {3.45f, 2.4f}, {2, 3.8f}, {0, 4.4f}}, 8, center, normal);
            pearls.bead(wall(a, 104, 1), 1.45f);
        }
    }

    void stopper() {
        cork.turn({{0, 151},
                   {12, 151},
                   {13, 152},
                   {14.7f, 171},
                   {16.3f, 175},
                   {16.7f, 184},
                   {16, 185.5f},
                   {0, 185.5f}},
                  48);
        for (int i = 0; i < 132; ++i) {
            float y = 171 + std::fmod(i * 3.79f, 11.f);
            float a = i * 2.39996f;
            float r = y < 175 ? 14.7f + (y - 171) * .4f : 16.3f + (y - 175) * .044f;
            flecks.bead(polar(a, r - .17f, y), .29f + .1f * (i % 4), 6);
        }
        crown.turn({{13, 182},
                    {17.4f, 182},
                    {18, 183.2f},
                    {18, 185.8f},
                    {17.7f, 187},
                    {15, 188.5f},
                    {14, 190},
                    {12, 191},
                    {11, 190},
                    {11, 185},
                    {13, 184}});
        crown.ring(17.8f, 183.5f, .8f);
        crown.ring(14.8f, 189, 1.2f);
        finial.turn({{0, 185}, {11, 186.5f}, {14.5f, 191}, {14.6f, 193}, {11, 199}, {0, 211}}, 8);
        for (int i = 0; i < 8; ++i) {
            const float a = tau * (i + .5f) / 8;
            crown.wire(
                {polar(a, 16, 187), polar(a, 14.5f, 191), polar(a, 13.9f, 194), polar(a, 10, 199)},
                1.15f, false, .65f);
            pearls.bead(polar(a, 17.8f, 185), 1.18f);
        }
    }

    void emblem() {
        auto front = [](float x, float y, float h) {
            float r = bulb(y);
            return V(x, y, std::sqrt(r * r - x * x) + h);
        };
        // The moon is hammered onto the front rather than floating on a card.
        Path p, edge;
        for (int i = 0; i <= 84; ++i) {
            float t = i / 84.f, a = .38f * pi + 1.43f * pi * t;
            float x = 20 * std::cos(a), y = 66 + 20 * std::sin(a);
            p << front(x, y, 1.65f);
            edge << front(x, y, 1.7f + 4 * std::sin(pi * t));
        }
        moon.wire(p, 4.35f, false, .96f, 14);
        tracery.wire(edge, .5f, false, .73f);
        const V center(6, 69, 64.5f);
        sigil.star(center, 12, 16, 8);
        setting.turn({{0, -2}, {5.1f, 1}, {5.3f, 4}, {4.6f, 4.5f}, {0, 4}}, 16, center, {0, 0, 1});
        jewel.turn({{0, 2}, {4.4f, 4}, {4.5f, 5}, {2.7f, 7}, {0, 7.8f}}, 8, center, {0, 0, 1});
        for (auto point : {V(-29, 79, 2.9f), V(26, 88, 2.2f), V(33, 64, 3.15f), V(-5, 37, 2.7f),
                           V(-37, 61, 1.5f), V(22, 47, 1.9f), V(-10, 95, 1.5f)}) {
            auto c = front(point.x(), point.y(), .6f);
            sigil.star(c, point.z(), point.z() * 1.6f);
        }
    }

    void charm() {
        // Alternating links run from the neck to a freely hanging crystal.
        const V out = polar(1.24f, 1, 0), side = polar(1.24f + pi / 2, 1, 0), up(0, 1, 0);
        const V hook = out * 21 + up * 148;
        setting.link(hook, out * 4, up * 4, 1.35f);
        auto route = [&](float t) {
            return hook + out * (56 * std::sin(1.52f * t)) + up * (10 * std::sin(pi * t) - 48 * t);
        };
        float length = 0;
        Path line;
        for (int i = 0; i <= 200; ++i) {
            auto point = route(i / 200.f);
            if (i)
                length += (point - line.last()).length();
            line << point;
        }
        float gap = length / 19;
        float dist = 0;
        int k = 0;
        for (int j = 1; j <= 19; ++j) {
            while (k + 1 < line.size() && dist < gap * j) {
                dist += line[k].distanceToPoint(line[k + 1]);
                ++k;
            }
            V dir = (line[k] - line[k - 1]).normalized();
            chain.link(line[k], 3.12f * dir, 1.98f * (j % 2 ? side : V::crossProduct(dir, side)), .61f);
        }
        const V end = line.last();
        pendant.turn({{0, -9}, {4.5f, -9}, {6, -8}, {5.8f, -6}, {3.4f, -5}, {2, -2}, {0, -2}}, 18, end);
        drop.turn({{0, -36}, {7.6f, -19}, {7.7f, -16}, {4.1f, -8}, {0, -7}}, 8, end);
        for (float sign : {-1.f, 1.f}) {
            Path border;
            for (int j = 0; j <= 24; ++j) {
                float t = j / 24.f;
                border << end - up * (7 + 30 * t) + out * (sign * (5 * (1 - t) + 7 * std::sin(pi * t)));
            }
            pendant.wire(border, .84f);
        }
        pendant.bead(end - 37 * up, 1.5f);
    }
};
} // namespace
J createPotion(Scene &scene, const J &options) {
    require(scene.anatomy.profile.isEmpty(), "Crea la poción en el espacio Objetos");
    const auto id = options.value("preset").toString(potionPresets.first().id);
    const auto recipe = std::ranges::find(potionPresets, id, &PotionPreset::id);
    require(recipe != potionPresets.end() &&
                (!options.contains("preset") || options["preset"].isString()),
            "Receta de poción desconocida");
    const bool lunar = id == "lunar";
    const int fill = options.value("fill").toInt(recipe->fill);
    require(!options.contains("fill") || (options["fill"].toInt(-1) >= 25 && fill <= 90),
            "Usa un nivel de elixir entre 25 y 90");
    const QString color = options.value("color").toString(recipe->color);
    static const QRegularExpression hex("^#[0-9a-fA-F]{6}$");
    require(!options.contains("color") || hex.match(options["color"].toString()).hasMatch(),
            "Usa un color de elixir #RRGGBB");
    const int first = scene.meshes.size();
    float x = 0;
    if (first) {
        for (const auto &mesh : std::as_const(scene.meshes)) {
            const auto transform = mesh.transform.matrix();
            for (V p : mesh.points)
                x = std::max(x, transform.map(p).x());
        }
        x += lunar ? .085f : .043f;
    }
    Workshop add{scene, x};
    if (lunar) {
        Flask flask;
        flask.vessel(14 + 1.10f * fill);
        flask.cradle();
        flask.collar();
        flask.stopper();
        flask.emblem();
        flask.charm();
        const QString bottle = "Elixir lunar", frame = "Orfebrería", lid = "Tapón",
                      medal = "Sello lunar", charm = "Amuleto";
        add(flask.glass, "Frasco", bottle, "#85c6f5", "glass", 100);
        add(flask.liquid, "Elixir", bottle, color, "elixir", 86, 38);
        add(flask.surface, "Menisco", bottle, "#96fff1", "gem", 89, 45);
        add(flask.bubbles, "Burbujas", bottle, "#59ceef", "gem", 100, 15);
        add(flask.stars, "Polvo estelar", bottle, "#dcffff", "gem", 95, 71);
        add(flask.foot, "Pedestal", frame, "#c4833a", "metal", 93);
        add(flask.inlay, "Esmalte", frame, "#24204e", "gem", 56, 0);
        add(flask.rim, "Molduras", frame, "#ffcf70", "metal", 99);
        add(flask.stems, "Loto", frame, "#e9a544", "metal", 94);
        add(flask.tracery, "Filigrana", frame, "#ffe294", "metal", 100);
        add(flask.pearls, "Granulado", frame, "#ffd68a", "metal", 94);
        add(flask.stones, "Aguamarinas", frame, "#12dbd5", "gem", 97);
        add(flask.band, "Cuello", frame, "#261940", "leather", 41);
        add(flask.cord, "Trenza", frame, "#c08742", "metal", 91);
        add(flask.setting, "Engastes", frame, "#f6bf60", "metal", 94);
        add(flask.cork, "Corcho", lid, "#a85a35", "leather", 24);
        add(flask.flecks, "Poros", lid, "#5e322c", "leather", 8);
        add(flask.crown, "Corona", lid, "#f6b456", "metal", 95);
        add(flask.finial, "Prisma", lid, "#5f43c0", "gem", 96, 19);
        add(flask.moon, "Luna creciente", medal, "#f7b63e", "metal", 100);
        add(flask.sigil, "Constelación", medal, "#ffe59b", "metal", 95, 12);
        add(flask.jewel, "Zafiro", medal, "#5639c5", "gem", 100, 22);
        add(flask.chain, "Cadena", charm, "#f9d17a", "metal", 100);
        add(flask.pendant, "Jaula", charm, "#ffc466", "metal", 100);
        add(flask.drop, "Lágrima", charm, "#7960eb", "gem", 100, 21);
    } else {
        Vial vial;
        vial.vessel(fill);
        vial.fittings();
        auto group = recipe->name;
        for (int n = 2;
             std::ranges::find(std::as_const(scene.meshes), group, &Mesh::parent) != scene.meshes.cend();
             ++n)
            group = recipe->name + " " + QString::number(n);
        const QColor light(QColor(color) == QColor(recipe->color) ? recipe->light : color);
        const auto rim = QColor::fromHsvF(light.hsvHueF(), light.hsvSaturationF() * .33f, 1).name();
        add(vial.glass, "Frasco", group, "#efd2dd", "glass", 100, 15);
        add(vial.liquid, "Elixir", group, color, "essence", 92, 35);
        add(vial.surface, "Menisco", group, rim, "aura", 90, 99);
        add(vial.base, "Pedestal", group, "#ec9929", "polished", 100);
        add(vial.collar, "Collar", group, "#ffad2e", "polished", 100);
        add(vial.belt, "Cinturón", group, "#eb9628", "polished", 100);
        add(vial.clasp, "Broche", group, "#ffae34", "polished", 100);
        add(vial.stopper, "Tapón", group, "#f8a534", "polished", 100);
        add(vial.drop, "Lágrima", group, color, "cabochon", 100, 16);
    }
    if (!first) {
        scene.cam = lunar ? Camera{11, 9} : Camera{0, 7};
        scene.grid = scene.axes = scene.quad = false;
        scene.style = "solid";
        scene.celestial = lighting(scene);
        scene.celestial["background"] = "#0e0a26";
        scene.celestial["light"] = "#fffbeb";
        scene.celestial["shade"] = "#603774";
        scene.celestial["gloss"] = 83;
        scene.celestial["rim"] = 58;
    }
    if (scene.celestial.empty())
        scene.celestial = lighting(scene);
    scene.celestial["enabled"] = true;
    scene.selection = {first + 1, {}};
    scene.edit = false;
    scene.frame();
    if (!first)
        scene.cam.span *= lunar ? .92f : .90f;
    return scene.stats();
}
} // namespace deylam
