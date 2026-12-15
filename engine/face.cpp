#include "identity.h"
namespace deylam {
namespace {
float sq(float n) { return n * n; }
float arch(float t) { return std::sqrt(std::max(0.f, 1 - sq(t))); }
struct Bounds {
    float low, high;
};
// Head coordinates use 225 units from chin to crown. Index the actual triangulation
// in XY so the ink follows even a reshaped cheek in three-quarter views.
struct Surface {
    struct Triangle {
        V a, b, c;
        float det;
    };
    QList<Triangle> bins[20][20];
    static int cell(float x) { return qBound(0, int(x / 10), 19); }
    void add(V a, V b, V c) {
        float det = V::crossProduct(b - a, c - a).z();
        if (det <= .0001f || std::max({a.y(), b.y(), c.y()}) < 0)
            return;
        for (int i = cell(100 + std::min({a.x(), b.x(), c.x()}));
             i <= cell(100 + std::max({a.x(), b.x(), c.x()})); i++)
            for (int j = cell(std::min({a.y(), b.y(), c.y()}));
                 j <= cell(std::max({a.y(), b.y(), c.y()})); j++)
                bins[i][j].append({a, b - a, c - a, det});
    }
    float depth(float x, float y) const {
        float z = 0;
        for (auto &t : bins[cell(x + 100)][cell(y)]) {
            V v = V(x, y, 0) - t.a;
            float r = V::crossProduct(v, t.c).z() / t.det, u = V::crossProduct(t.b, v).z() / t.det;
            if (r >= -.0001f && u >= -.0001f && r + u <= 1.0001f)
                z = std::max(z, t.a.z() + r * t.b.z() + u * t.c.z());
        }
        return z;
    }
};
struct Portrait {
    J p;
    float scale;
    V chin;
    Surface skin;
    QMap<QString, Mesh> parts;
    QColor ink, iris, tone;
    int side = 1;
    float get(const char *key) const { return p[key].toInt() * .01f; }
    explicit Portrait(const Anatomy &a)
        : p(a.identity), ink(p["inkColor"].toString()), iris(p["irisColor"].toString()),
          tone(p["skinColor"].toString()) {
        float h = a.params["height"].toDouble() * .01;
        scale = h / a.params["heads"].toDouble() / 225;
        chin = V(0, h - 225 * scale, 0);
    }
    void shape(Mesh &m) {
        m.color = tone;
        QList<V> local;
        for (auto &pt : m.points) {
            auto v = (pt - chin) / scale;
            if (v.y() > -10) {
                float x = v.x(), y = v.y(), z = v.z();
                float front = qBound(0.f, (z + 10) / 80, 1.f);
                v.setX(x * (1 + front * (get("jaw") - .12f - 1) * std::exp(-sq((y - 34) / 40))));
                float nose = std::exp(-sq(x / 10) - sq((y - 64) / 10));
                float philtrum = std::exp(-sq(x / 17) - sq((y - 50) / 8));
                float cheek = std::exp(-sq(x / 44) - sq((y - 35) / 41));
                float lip = std::exp(-sq(x / 26) - sq((y - 37) / 11));
                v.setZ(z +
                       front * (nose * (get("nose") - .46f) * 15 - 6 * philtrum - 6 * cheek + lip * 2));
                v.setY(y - front * get("open") * 6 * std::exp(-sq(y / 30)));
                pt = chin + v * scale;
            }
            local << v;
        }
        for (const auto &f : std::as_const(m.faces))
            for (int i = 2; i < f.size(); i++)
                skin.add(local[f[0]], local[f[i - 1]], local[f[i]]);
    }
    Mesh &part(QString key, QColor color) {
        Mesh &m = parts[key];
        m.name = "Face." + key;
        m.parent = "Identidad";
        m.color = color;
        return m;
    }
    // Sample a clipped ribbon in columns. A gap starts a fresh strip.
    void band(Mesh &m, float x0, float x1, float offset, auto bounds, int columns = 36, int rows = 1) {
        int prev = -1;
        bool lone = false;
        for (int i = 0; i <= columns; i++) {
            float x = std::lerp(x0, x1, float(i) / columns);
            auto [lo, hi] = bounds(x);
            if (hi - lo < .025f) {
                if (lone)
                    m.points.resize(prev);
                lone = false;
                prev = -1;
                continue;
            }
            int start = m.points.size();
            if (prev < 0 && i == columns)
                break;
            for (int j = 0; j <= rows; j++) {
                float y = std::lerp(lo, hi, float(j) / rows);
                m.points << chin + V(side * x, y, skin.depth(side * x, y) + offset) * scale;
                if (prev >= 0 && j) {
                    Face f{prev + j - 1, start + j - 1, start + j, prev + j};
                    if (side < 0)
                        std::reverse(f.begin(), f.end());
                    m.faces << f;
                }
            }
            lone = prev < 0;
            prev = start;
        }
    }
    void eye() {
        float center = 36 * get("spacing"), w = 21.5f * get("width"), h = 13 * get("opening");
        float blink = get("blink"), slope = 5 * get("tilt"), mood = get("brow");
        auto base = [&](float u) { return 92 + slope * u + blink * (4 * (1 - sq(u)) - 3); };
        auto lids = [&](float x) {
            float u = (x - center) / w;
            float aperture = (1 - blink) * h * std::pow(std::max(0.f, 1 - sq(u)), .73f);
            return Bounds{base(u) - .72f * aperture, base(u) + aperture * (1 + .12f * u)};
        };
        float a = center - w, b = center + w;
        auto &line = part("Liner", ink);
        band(
            part("Nose", tone.darker(144)), 1, 6.5f, .65f,
            [&](float x) {
                float t = (x - 3.75f) / 2.75f, y = 56 + .9f * t;
                return Bounds{y, y + 1.35f * arch(t)};
            },
            12);
        for (int i = 0; i < 3; ++i) {
            float start = 44 + i * 3.4f;
            band(
                part("Blush", QColor::fromRgbF(tone.redF(), tone.greenF() * .76, tone.blueF() * .8)),
                start, start + 2.5, .6f,
                [&](float x) {
                    float t = (x - start) / 2.5f, y = 70 + i * .5f + 4 * t;
                    return Bounds{y, y + 1.5f * arch(2 * t - 1)};
                },
                10);
        }
        if (blink < .98f) {
            band(part("Sclera", "#fffaff"), a, b, .65f, lids, 48, 9);
            float cx = center - 1.8f + side * get("gazeX") * 7, cy = 93 + get("gazeY") * 6;
            float r = 11.7f * get("iris");
            auto ellipse = [&](QString key, QColor color, float depth, float dx, float dy, float rx,
                               float ry) {
                float x0 = cx + dx * r, y0 = cy + dy * r;
                band(
                    part(key, color), x0 - r * rx, x0 + r * rx, depth,
                    [&](float x) {
                        float rise = r * ry * arch((x - x0) / (rx * r));
                        auto l = lids(x);
                        return Bounds{std::max(l.low, y0 - rise), std::min(l.high, y0 + rise)};
                    },
                    32, 6);
            };
            ellipse("Rim", iris.darker(320), 1.05, 0, 0, .93, 1.1);
            ellipse("Iris", iris, 1.32, 0, -.03, .81, .97);
            ellipse("Halo", iris.lighter(142), 1.57, 0, -.4, .65, .52);
            ellipse("Shade", iris.darker(167), 1.83, 0, .3, .77, .66);
            ellipse("Pupil", iris.darker(395), 2.1, 0, .06, .36, .6);
            ellipse("Light", "#ffffff", 2.36, -side * .39, .36, .2, .19);
            ellipse("Light", "#ffffff", 2.36, side * .48, -.34, .09, .09);
            ellipse("Light", "#ffffff", 2.36, -side * .09, -.61, .07, .055);
            band(
                line, a, b, 2.55f,
                [&](float x) {
                    float u = (x - center) / w, y = lids(x).low;
                    return Bounds{y - .42f - .8f * std::max(u, 0.f), y + .16f};
                },
                48);
        }
        band(
            line, a, b, 2.62f,
            [&](float x) {
                float u = (x - center) / w, y = lids(x).high;
                return Bounds{y - .55f, y + .22f + 2.7f * arch(u) + 1.3f * u};
            },
            48);
        float tip = base(1);
        band(
            line, b - 4, b + 5, 2.68f,
            [&](float x) {
                float t = (x - b + 4) / 9;
                return Bounds{tip + .3f + 6 * t, tip + 6.45f + 1.1f * t};
            },
            18);
        band(part("Crease", tone.darker(136)), a + 3, b - 3, .65f, [&](float x) {
            float u = (x - center) / w, y = lids(x).high + 7;
            return Bounds{y, y + .7f * arch(u)};
        });
        band(part("Brow", ink), center - 19, center + 23, .8f, [&](float x) {
            float u = (x - center - 2) / 21;
            float y = 122 + 5 * (1 - sq(u - .18f)) + slope * u * .35f + mood * (3 - 8 * u);
            return Bounds{y, y + .15f + (3.5f - 1.9f * u) * arch(u)};
        });
    }
    void mouth() {
        float open = get("open"), smile = get("smile"),
              w = 18 * get("mouth") * (1 - .27f * open + .18f * smile);
        auto lips = [&](float x) {
            float t = x / w, y = 36 + smile * (7 * sq(t) - 1) + .65f * std::exp(-sq(t * 5));
            float gap = (1 - sq(t)) * open;
            return Bounds{y - .7f - 13 * gap, y + .7f + 4 * gap};
        };
        band(part("Mouth", "#763943"), -w, w, .72f, lips, 56, 5);
        if (open > .18f) {
            band(
                part("Lip", "#e57c80"), -.77f * w, .77f * w, 1.04f,
                [&](float x) {
                    float y = lips(x).low + .85f;
                    return Bounds{y, y + 5 * open * arch(x / (w * .77f))};
                },
                32, 3);
            band(
                part("Teeth", "#fff5ed"), -.86f * w, .86f * w, 1.1f,
                [&](float x) {
                    float y = lips(x).high - .73f;
                    return Bounds{y - 4 * open * arch(x / (w * .86f)), y};
                },
                36, 2);
        }
        band(
            part("Gleam", "#fff4eb"), -5, 3, .72f,
            [&](float x) {
                float y = lips(x).low - 3;
                return Bounds{y, y + 1 * arch((x + 1) / 4)};
            },
            16);
    }
    void ear() {
        auto &m = part("Ears", tone);
        float tip = get("ears");
        int start = m.points.size();
        // Cross sections from the back of the pinna over the rim into the concha.
        int row = 0;
        for (auto [radius, depth] : {Bounds{0, -10},
                                     {.7, -7},
                                     {1, 0},
                                     {.92, 5},
                                     {.77, 7},
                                     {.64, 4},
                                     {.46, 1},
                                     {.29, 4},
                                     {0, 1}}) {
            for (int i = 0; i < (radius == 0 ? 1 : 40); i++) {
                float t = i * 6.2831853f / 40, u = radius * std::cos(t), v = radius * std::sin(t);
                float point = tip * std::pow(std::max(0.f, .65f * u + .76f * v), 5);
                float x = 88 + 13 * u + 6 * v + 43 * point;
                float y = 80 + 25 * v + 4 * u + 29 * point;
                float z = 3 + depth - (x - 87) * .51f;
                m.points << chin + scale * V(x * side, y, z);
            }
            if (row) {
                for (int i = 0; i < 40; i++) {
                    int a = start + 1 + (row - 2) * 40 + i,
                        b = start + 1 + (row - 2) * 40 + (i + 1) % 40;
                    Face f;
                    if (row == 1)
                        f = {start, b + 40, a + 40};
                    else if (row == 8)
                        f = {a, b, int(m.points.size() - 1)};
                    else
                        f = {a, b, b + 40, a + 40};
                    if (side < 0)
                        std::reverse(f.begin(), f.end());
                    m.faces << f;
                }
            }
            row++;
        }
    }
};
} // namespace
void buildFace(Scene &s) {
    auto &a = s.anatomy;
    QSet<QString> hidden;
    for (const auto &m : std::as_const(s.meshes))
        if (!m.visible)
            hidden.insert(m.name);
    QString selected = s.selection.object > 0 ? s.active().name : QString{};
    s.meshes.resize(1);
    a.rest.resize(1);
    a.transforms.resize(1);
    a.evaluated.resize(1);
    Portrait face(a);
    Mesh &body = s.meshes.first();
    face.shape(body);
    body.update();
    a.evaluated[0] = body.points;
    face.mouth();
    for (int side : {1, -1}) {
        face.side = side;
        face.eye();
        face.ear();
    }
    int active = 0;
    for (auto &m : face.parts) {
        if (m.faces.empty())
            continue;
        m.visible = !hidden.contains(m.name);
        a.rest << m.points;
        a.evaluated << m.points;
        a.transforms << m.transform.matrix();
        if (m.name == selected)
            active = s.meshes.size();
        s.append(std::move(m));
    }
    s.selection = {active, {}};
    s.edit = false;
}
} // namespace deylam
