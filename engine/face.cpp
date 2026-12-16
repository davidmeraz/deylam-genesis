#include "identity.h"
#include "cranium.h"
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
    Cranium skull;
    float scale;
    V chin;
    Surface skin;
    QMap<QString, Mesh> parts;
    QColor ink, iris, tone;
    int side = 1;
    float anime;
    bool sculpted = p.value("useSculptedHead").toBool();
    float get(const char *key) const { return p[key].toInt() * .01f; }
    explicit Portrait(const Anatomy &a)
        : p(a.identity), skull(p), ink(p["inkColor"].toString()), iris(p["irisColor"].toString()),
          tone(p["skinColor"].toString()), anime(get("anime")) {
        float h = a.params["height"].toDouble() * .01;
        scale = h / a.params["heads"].toDouble() / 225;
        chin = V(0, h - 225 * scale, 0);
    }
    void shape(Mesh &m) {
        m.color = tone;
        QList<V> local;
        for (auto &pt : m.points) {
            auto v = (pt - chin) / scale;
            if (!sculpted && v.y() > -10) {
                float x = v.x(), y = v.y(), z = v.z();
                // Fit paired landmarks in head units, with separate masks for the
                // mandibular angle, the chin pad, the cheek arch and the orbital rim.
                float lateral = std::abs(x);
                float front = std::clamp((z + 8) / 84, 0.f, 1.f);
                float jaw = std::exp(-sq((y - 32) / 35)) * std::clamp((z + 40) / 64, 0.f, 1.f);
                float pad = std::exp(-sq(x / 34) - sq((y - 9) / 22)) * front;
                float angle = jaw * std::exp(-sq((lateral - 53) / 24));
                float cheek = std::exp(-sq((lateral - 53) / 24) - sq((y - 71) / 21)) *
                              std::clamp((z + 12) / 62, 0.f, 1.f);
                float orbit = std::exp(-sq((lateral - 35) / 20) - sq((y - 95) / 14));
                float nose = std::exp(-sq(x / 9) - sq((y - 64) / 10));
                float bridge = std::exp(-sq(x / 12) - sq((y - 81) / 19));
                float groove = std::exp(-sq(x / 15) - sq((y - 49) / 8));
                float lip = std::exp(-sq(x / 22) - sq((y - 37) / 8));
                float lower = std::exp(-sq(x / 42) - sq((y - 35) / 40));
                v.setX(x * (1 + (get("jaw") - 1.04f) * jaw + .10f * angle * get("jawAngle") +
                            .11f * cheek * get("cheeks") + (.24f * get("chinWidth") - .11f) * pad));
                v.setY(y + 8 * angle * get("jawAngle") - 7 * pad * get("chinLength") -
                       front * get("open") * 6 * std::exp(-sq(y / 30)));
                v.setZ(z +
                       front * (nose * (get("nose") - .88f) * 12 + bridge * (get("nose") - .83f) * 5 -
                                4 * groove - 6 * lower + 2.6f * lip - 2 * orbit) +
                       pad * (4 + 7 * get("chinDepth")) + cheek * (1.8f + 5 * get("cheeks")));
                if (anime > 0) {
                    // Soften the ridge running across the cheeks while retaining
                    // the tip of the nose and a short plane above the upper lip.
                    float malar = std::exp(-sq(x / 52) - sq((y - 60) / 20));
                    float mid = std::exp(-sq(x / 32) - sq((y - 60) / 13));
                    float muzzle = std::exp(-sq(x / 27) - sq((y - 35) / 13));
                    float hollow = std::exp(-sq((lateral - 32) / 22) - sq((y - 91) / 17));
                    v.setZ(v.z() + anime * front *
                                       (-4.4f * malar - 3.7f * mid + 2.1f * muzzle + 3.1f * hollow +
                                        1.7f * pad));
                }
                pt = chin + skull.project(v) * scale;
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
                float relief = m.name.endsWith("Lid")
                                   ? (.85f - .47f * anime) * std::sin(3.14159265f * j / rows)
                                   : 0.f;
                V point(side * x, y, skin.depth(side * x, y) + offset * (1 - .42f * anime) + relief);
                // A linked surface is already in the sculpt's final coordinates.
                m.points << chin + (sculpted ? point : skull.project(point)) * scale;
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
            float upper = 1 + (.13f - .10f * anime) * u + get("upperLid") * (.36f - .14f * u);
            float lower = .67f + get("lowerLid") * (.28f + .12f * u);
            float flat = anime * .12f * (1 - sq(u));
            return Bounds{base(u) - lower * aperture * (1 - flat), base(u) + upper * aperture};
        };
        float a = center - w, b = center + w;
        // Both eyelids use the same aperture as the clipped iris. Their rolled
        // margins track the skin and meet at the lash line during a blink.
        for (bool upper : {true, false}) {
            auto &lid = part(upper ? "UpperLid" : "LowerLid",
                             tone.darker(upper ? 112 : 105 - qRound(3 * anime)));
            band(
                lid, a, b, .8f,
                [&](float x) {
                    float u = (x - center) / w, lift = arch(u);
                    auto edge = lids(x);
                    float size =
                        lift * (upper ? 5.f + 2 * get("upperLid") + blink * 4 : 2.6f + get("lowerLid"));
                    return upper ? Bounds{edge.high, edge.high + size}
                                 : Bounds{edge.low - size, edge.low};
                },
                48, 4);
        }
        auto &line = part("Liner", ink);
        band(
            part("Nose", tone.darker(144)), 1, 6.5f, .65f,
            [&](float x) {
                float t = (x - 3.75f) / 2.75f, y = 56 + (.9f + .12f * anime) * t;
                return Bounds{y, y + 1.35f * arch(t)};
            },
            12);
        for (int i = 0; i < 3; ++i) {
            float start = 44 + i * 3.4f;
            band(
                part("Blush", QColor::fromRgbF(tone.redF(), tone.greenF() * (.76 + .09 * anime),
                                               tone.blueF() * (.8 + .13 * anime))),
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
            ellipse("Rim", iris.darker(320 + qRound(40 * anime)), 1.05, 0, 0, .93, 1.1);
            ellipse("Iris", iris, 1.32, 0, -.03, .81, .97);
            ellipse("Halo", iris.lighter(142 - qRound(13 * anime)), 1.57, 0, -.4, .65, .52);
            if (anime > .1f) {
                // Lower crescent and paired accents share the iris clipping
                // function so both upper and lower lids occlude them.
                ellipse("Prism", iris.lighter(163), 1.69, 0, -.52, .43, .17 * anime);
            }
            ellipse("Shade", iris.darker(167 + qRound(44 * anime)), 1.83, 0, .3, .77, .66);
            ellipse("Pupil", iris.darker(395 + qRound(135 * anime)), 2.1, 0, .06, .36 - .04 * anime,
                    .6 - .055 * anime);
            ellipse("Light", "#ffffff", 2.36, -side * .39, .36, .2 + .033 * anime, .19 + .03 * anime);
            ellipse("Light", "#ffffff", 2.36, side * .48, -.34, .09, .09);
            ellipse("Light", "#ffffff", 2.36, -side * .09, -.61, .07, .055);
            band(
                line, a, b, 2.55f,
                [&](float x) {
                    float u = (x - center) / w, y = lids(x).low;
                    return Bounds{y - get("lash") * (.39f + .77f * std::max(u, 0.f)), y + .16f};
                },
                48);
        }
        band(
            line, a, b, 2.62f,
            [&](float x) {
                float u = (x - center) / w, y = lids(x).high;
                float weight = .22f + 2.7f * arch(u) + 1.3f * u;
                float taper = arch(u) * (2.84f + 1.6f * u) + 1.35f * std::max(0.f, u);
                return Bounds{y - .55f, y + get("lash") * std::lerp(weight, taper, anime)};
            },
            48);
        float tip = base(1);
        band(
            line, b - 4, b + 5, 2.68f,
            [&](float x) {
                float t = (x - b + 4) / 9;
                return Bounds{tip + .3f + (6 + 1.5f * anime) * t + 3.2f * anime * sq(1 - t),
                              tip + 6.45f + 1.1f * t + anime * (1.2f * t + .3f * sq(t))};
            },
            18);
        band(part("Crease", tone.darker(136)), a + 3, b - 3, .65f, [&](float x) {
            float u = (x - center) / w, y = lids(x).high + 7 + 1.7f * get("upperLid") + 3 * blink;
            return Bounds{y, y + .7f * arch(u)};
        });
        band(part("Brow", ink), center - 19, center + 23, .8f, [&](float x) {
            float u = (x - center - 2) / 21;
            float y = 117 + 4 * (1 - sq(u - .18f)) + slope * u * .35f + mood * (3 - 8 * u);
            y -= anime * (2.6f + 1.4f * sq(u));
            return Bounds{y, y + .15f + (3.5f - 1.9f * u + .3f * anime) * arch(u)};
        });
    }
    void mouth() {
        float open = get("open"), smile = get("smile"),
              w = 18 * get("mouth") * (1 - .27f * open + .18f * smile);
        auto lips = [&](float x) {
            float t = x / w, y = 36 + smile * (7 * sq(t) - 1) + .65f * std::exp(-sq(t * 5));
            float gap = (1 - sq(t)) * open;
            float thickness = .7f + anime * (.10f - .65f * sq(t)) * (1 - open);
            y += anime * (.4f - 1.1f * std::exp(-sq(t * 6)));
            return Bounds{y - thickness - 13 * gap, y + thickness + 4 * gap};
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
    // A broad, low helix with a rounded lobe. Follow a closed spline around the
    // concha so the outer rim and the inner folds share the same landmarks.
    static V sweptEar(int i, float radius, float depth) {
        static constexpr float contour[][2] = {{99, 85},      {114, 94},    {123, 101},   {119, 103.6f},
                                               {101, 103.6f}, {85, 103.6f}, {75, 103.5f}, {69, 99},
                                               {67, 91},      {65, 81},     {59, 69},     {58, 59.5f},
                                               {67, 59.5f},   {75, 68},     {85, 76},     {92, 81}};
        auto knot = [](int n) {
            const auto &p = contour[(n + 16) % 16];
            return V(p[0], p[1], 0);
        };
        float t = i * (16.f / 40);
        int k = int(t);
        t -= k;
        V a = knot(k - 1), b = knot(k), c = knot(k + 1), d = knot(k + 2);
        V edge = b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
        V center(80, 86, 0);
        V p = center + radius * (edge - center);
        // Keep the attachment smooth where the folds enter the temple.
        float fold = Cranium::smooth((p.x() - 74) / 10);
        float root = (1 - Cranium::smooth((p.x() - 74) / 33)) * (p.y() - 82);
        p.setZ(18 - .84f * (p.x() - 72) - .12f * root + depth * (.24f + 1.04f * fold));
        return p;
    }
    void ear() {
        auto &m = part("Ears", tone);
        float tip = get("ears");
        float rim = get("earRim") * tip;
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
                float x = 88 + 13 * u + 6 * v + 53 * point;
                float y = 80 + 25 * v + 4 * u + 17 * point;
                float z = 3 + depth - (x - 87) * .51f;
                V pointOnEar(x, y, z);
                if (rim > 0)
                    pointOnEar += rim * (sweptEar(i, radius, depth) - pointOnEar);
                pointOnEar.setX(side * pointOnEar.x());
                m.points << chin + scale * skull.project(pointOnEar, true);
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
// Preserve each layer's clearance above the skin when the sculpt changes
// the cage at higher levels. The source document stays in cage coordinates.
void conformPortrait(const Mesh &cage, Scene &preview) {
    auto &a = preview.anatomy;
    if (!a.identity.value("anime").toInt() && !a.identity.value("useSculptedHead").toBool())
        return;
    float h = a.params["height"].toDouble() * .01f;
    float unit = h / a.params["heads"].toDouble() / 225;
    V origin(0, h - 225 * unit, 0);
    auto index = [&](Surface &surface, const Mesh &body) {
        for (const auto &f : body.faces) {
            if (body.points[f[0]].y() < origin.y() - unit * 40)
                continue;
            auto point = [&](int k) { return (body.points[f[k]] - origin) / unit; };
            for (int j = 2; j < f.size(); ++j)
                surface.add(point(0), point(j - 1), point(j));
        }
    };
    Surface coarse, fine;
    index(coarse, cage);
    index(fine, preview.meshes.first());
    for (int i = 1; i < preview.meshes.size(); ++i) {
        auto &m = preview.meshes[i];
        if (!m.name.startsWith("Face.") || m.name == "Face.Ears")
            continue;
        for (auto &p : m.points) {
            auto q = (p - origin) / unit;
            float old = coarse.depth(q.x(), q.y()), now = fine.depth(q.x(), q.y());
            if (old > 0 && now > 0)
                p.setZ(p.z() + (now - old) * unit);
        }
        m.update();
        a.evaluated[i] = m.points;
    }
}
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
