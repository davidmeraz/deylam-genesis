#include "anatomy/master.h"
#include "modeling/topology.h"
#include <numbers>
namespace deylam {
namespace {
using Loop = QList<int>;
constexpr float tau = 2 * std::numbers::pi_v<float>;
// Dimensions of the neutral control cage in millimetres. Y points up, +Z faces front.
struct Section {
    float y, width, depth, forward = 0;
};
class Cage {
    Mesh m;
    bool female, blank;
    QList<BodyPatch> *patches;
    BodyPatch patch;
    int point(V v) {
        m.points << v;
        return m.points.size() - 1;
    }
    template <class Fn> Loop ring(int count, Fn make) {
        Loop result;
        for (int i = 0; i < count; ++i)
            result << point(make(i));
        return result;
    }
    void quad(int a, int b, int c, int d, bool reverse = false) {
        if (patches)
            patches->append(patch);
        if (reverse)
            m.faces.append({a, d, c, b});
        else
            m.faces.append({a, b, c, d});
    }
    void join(const Loop &a, const Loop &b, bool reverse = false) {
        Q_ASSERT(a.size() == b.size());
        for (int i = 0; i < a.size(); i++) {
            int j = (i + 1) % a.size();
            quad(a[i], a[j], b[j], b[i], reverse);
        }
    }
    void close(const Loop &loop, bool reverse = false) {
        V center;
        for (int i : loop)
            center += m.points[i];
        int id = point(center / loop.size());
        for (int i = 0; i < loop.size(); i += 2)
            quad(loop[i], loop[i + 1], loop[(i + 2) % loop.size()], id, reverse);
    }
    // The two inner thigh edges share one perineal bridge.
    void leg(const Loop &base, const Loop &bridge, int side) {
        patch = {Zone::Leg};
        Loop loop;
        for (int i = 0; i <= 16; i++)
            loop << base[(32 + side * i) % 32];
        loop += bridge;
        struct Slice {
            float y, x, w, d, z;
        };
        for (auto s : std::initializer_list<Slice>{
                 {878, 83, 81, 95, -3},   {832, 87, 82, 90, -3},   {765, 92, 79, 87, -2},
                 {690, 98, 72, 78, 4},    {607, 103, 63, 69, 7},   {532, 107, 51, 58, 10},
                 {492, 108, 49, 54, 14},  {462, 108, 46, 51, 13},  {431, 109, 44, 48, 9},
                 {394, 110, 48, 52, 0},   {346, 112, 52, 58, -10}, {305, 114, 50, 54, -14},
                 {243, 116, 41, 44, -14}, {172, 119, 31, 34, -10}, {122, 120, 29, 32, -7},
                 {92, 120, 33, 38, 0},    {70, 120, 35, 58, 16},   {50, 120, 42, 100, 51},
                 {30, 120, 46, 119, 66},  {7, 120, 47, 120, 66},   {0, 120, 44, 116, 66}}) {
            auto next = ring(24, [&](int i) {
                float a = (i - 2) * tau / 24;
                float size = female ? ((.90f + .12f * std::clamp((s.y - 520) / 140, 0.f, 1.f))) : 1.f;
                float x = s.x + (female && s.y > 500 ? 8 * std::clamp((s.y - 500) / 300, 0.f, 1.f) : 0);
                float front = std::cos(a);
                float toe = s.y < 90 ? std::clamp((90 - s.y) / 60, 0.f, 1.f) : 0;
                return V(side *
                             (x + s.w * size * std::sin(a) * (1 + toe * front * .17f) - toe * front * 8),
                         s.y, s.z + front * s.d * size);
            });
            patch.row++;
            join(loop, next, side > 0);
            loop = next;
        }
        close(loop, side > 0);
    }
    void arm(Loop opening, int side) {
        patch = {Zone::Arm};
        bool reverse = side < 0;
        V down(side * .755f, -.656f, 0), up(side * .656f, .755f, 0), front(0, 0, 1);
        float breadth = female ? .84f : 1.f;
        V origin(side * (female ? 160 : 190), 1450, 0);
        auto center = [&](float t) {
            return origin + down * t + front * (std::max(0.f, t - 302) * .145f);
        };
        struct Slice {
            float t, w, d;
        };
        const int armStart = m.points.size();
        Loop loop = opening, thumbBase;
        // The wrist flattens into a palm. Leave an opening for the thumb.
        for (auto s : std::initializer_list<Slice>{{27, 66, 67},
                                                   {56, 67, 64},
                                                   {100, 58, 54},
                                                   {147, 51, 50},
                                                   {202, 48, 48},
                                                   {251, 41, 42},
                                                   {288, 37, 39},
                                                   {307, 37, 37},
                                                   {328, 39, 39},
                                                   {365, 44, 44},
                                                   {398, 42, 41},
                                                   {450, 33, 33},
                                                   {509, 25, 28},
                                                   {541, 21, 27},
                                                   {558, 19, 30},
                                                   {578, 19, 40},
                                                   {598, 18, 45},
                                                   {620, 16, 45},
                                                   {638, 14, 42}}) {
            auto next = ring(24, [&](int i) {
                float a = (i - 3) * tau / 24;
                float across = std::sin(a), palm = std::cos(a);
                // Arch the metacarpals and set the little finger lower than the index.
                float hand = std::clamp((s.t - 540) / 98, 0.f, 1.f);
                float knuckle = hand * hand * (2 - 7 * across * across - 3 * across);
                float hollow = hand * (5 * across * across - 2);
                float thenar = palm > 0 && across < 0 ? 4 * hand * -across : 0;
                return center(s.t + knuckle) -
                       (up * ((s.w + thenar) * palm + hollow) + front * (s.d * across)) * breadth;
            });
            patch.row++;
            if (s.t == 598 || s.t == 620) {
                for (int i = 0; i < 24; i++)
                    if (i < 19 || i >= 23) {
                        int j = (i + 1) % 24;
                        quad(loop[i], loop[j], next[j], next[i], reverse);
                    }
                if (s.t == 598) {
                    for (int i = 19; i <= 23; i++)
                        thumbBase << loop[i];
                    thumbBase << next[23] << next[19];
                } else {
                    int mid = thumbBase.takeLast();
                    for (int i = 23; i >= 19; i--)
                        thumbBase << next[i];
                    thumbBase << mid;
                }
            } else
                join(loop, next, reverse);
            loop = next;
        }
        patch.digit = side > 0 ? 0 : 5;
        V thumbOrigin = center(598) + front * (40 * breadth);
        for (float t : {12.f, 31.f, 49.f, 62.f, 68.f}) {
            auto next = ring(12, [&](int i) {
                float angle = (i - 2) * tau / 12;
                float size = (t < 30 ? 14 : t < 45 ? 11.4f : t < 55 ? 12 : t < 66 ? 10 : 6) * breadth;
                return thumbOrigin + (down * .73f + front * .63f) * t - up * (t * .21f + .006f * t * t) +
                       (down * (-.7f * std::cos(angle)) + front * (.7f * std::cos(angle)) -
                        up * std::sin(angle)) *
                           size;
            });
            join(thumbBase, next, reverse);
            ++patch.segment;
            thumbBase = next;
        }
        close(thumbBase, reverse);
        // Each adjacent pair of fingers shares the two edges at its root.
        auto palm = [&](int k) { return loop[(21 + k + 24) % 24]; };
        Loop web{-1};
        for (int j : {3, 6, 9})
            web << point((m.points[palm(j)] + m.points[palm(-j)]) * .5f + down * 5);
        for (int finger = 0; finger < 4; finger++) {
            ++patch.digit;
            patch.segment = 0;
            int k = finger * 3;
            Loop base;
            for (int i = k; i <= k + 3; i++)
                base << palm(i);
            if (finger != 3)
                base << web[finger + 1];
            for (int i = k + 3; i >= k; i--)
                if (i != 0 && i != 12)
                    base << palm(-i);
            if (finger != 0)
                base << web[finger];
            float length = std::array<float, 4>{82, 90, 83, 66}[finger];
            float width = std::array<float, 4>{1.f, 1.04f, .96f, .84f}[finger] * breadth;
            float curl = std::array<float, 4>{10, 13, 18, 22}[finger] * breadth;
            float startAngle = finger == 0 ? 0 : -.1f;
            // Six rings shared by both profiles. Bend each phalanx around its joint.
            for (auto [f, r] : {std::pair{.10f, 9.5f},
                                {.34f, 8.1f},
                                {.45f, 9.4f},
                                {.69f, 7.4f},
                                {.79f, 8.f},
                                {.97f, 5.f}}) {
                float bend = .18f * f + .92f * std::max(0.f, f - .39f) + .9f * std::max(0.f, f - .73f);
                float setback = std::array<float, 4>{-1, 2, 0, -6}[finger];
                auto next = ring(base.size(), [&](int i) {
                    float angle = tau * (float(i) / base.size() + startAngle);
                    float radius = r * width;
                    return center(638 + setback + length * f - 3 * bend) +
                           front * ((1.5f - finger) * (20.3f + 2.8f * f) * breadth +
                                    radius * std::cos(angle)) -
                           up * (radius * std::sin(angle) * .91f + curl * bend);
                });
                join(base, next, reverse);
                ++patch.segment;
                base = next;
            }
            close(base, reverse);
        }
        // Gradually rotate the forearm into a relaxed A-pose with the palm visible.
        for (int i = armStart; i < m.points.size(); ++i) {
            V q = m.points[i] - origin;
            float t = V::dotProduct(q, down);
            float angle = std::clamp((t - 320) / 245, 0.f, 1.f) * 1.02f;
            V delta = m.points[i] - center(t);
            float u = V::dotProduct(delta, up), z = delta.z();
            m.points[i] = center(t) + up * (u * std::cos(angle) - z * std::sin(angle)) +
                          front * (u * std::sin(angle) + z * std::cos(angle));
        }
    }

  public:
    explicit Cage(bool f, QList<BodyPatch> *p = nullptr, bool plain = false)
        : female(f), blank(plain), patches(p) {}
    Mesh generate() {
        m.name = "Body";
        m.parent = "Genesis";
        m.color = QColor("#aaa4c1");
        QList<Loop> rows;
        // Keep the same indices and face layout for both masters.
        for (auto s : std::initializer_list<Section>{
                 {920, 167, 101, -4},  {949, 170, 112, -10}, {985, 174, 116, -12}, {1020, 168, 111, -8},
                 {1060, 155, 101, -2}, {1110, 140, 93, 0},   {1165, 135, 90, 1},   {1210, 141, 95, 2},
                 {1260, 153, 103, 2},  {1310, 168, 109, 2},  {1365, 182, 112, 1},  {1394, 192, 114, 0},
                 {1421, 197, 111, 0},  {1448, 200, 104, 0},  {1473, 200, 96, 0},   {1496, 196, 84, 0},
                 {1515, 185, 73, 0},   {1526, 148, 67, -3},  {1535, 106, 61, -6},  {1548, 63, 55, -8},
                 {1568, 51, 51, -7},   {1596, 50, 52, -4},   {1608, 50, 61, 4},    {1619, 54, 79, 12},
                 {1634, 65, 90, 10},   {1654, 75, 97, 5},    {1674, 79, 100, 1},   {1693, 82, 100, 0},
                 {1712, 83, 101, -2},  {1737, 83, 99, -4},   {1760, 76, 91, -6},   {1780, 61, 75, -7},
                 {1794, 41, 52, -7},   {1800, 19, 25, -7}}) {
            int row = rows.size();
            auto loop = ring(32, [&](int i) {
                float a = i * tau / 32, x = std::sin(a), z = std::cos(a), w = s.width, d = s.depth;
                if (female) {
                    static constexpr float widths[] = {1.05, 1.06, 1.06, 1.05, 1.01, .91, .83, .83, .86,
                                                       .89,  .9,   .88,  .86,  .85,  .84, .84, .85, .85,
                                                       .84,  .83,  .8,   .8,   .9,   .95, .97, .98};
                    if (row < 26)
                        w *= widths[row];
                    if (row < 23)
                        d *= row < 4 ? 1.f : .9f;
                }
                float forward = d * z + s.forward;
                if (z > 0 && row >= 8 && row <= 14) {
                    float relief = std::array<float, 7>{0, 4, 13, 15, 11, 6, 0}[row - 8];
                    forward +=
                        relief * (female ? 2.15f : .7f) * z * std::sin(std::asin(std::abs(x)) * 2.2f);
                }
                // Recess the throat under the jaw, then fan the two sternomastoid ridges
                // out towards the ears. The collar and shoulder boundaries stay in place.
                if (row >= 18 && row <= 22) {
                    int k = row - 18;
                    w *= std::array<float, 5>{1, .94f, .88f, .86f, .91f}[k];
                    float cord = std::abs(x) - (.19f + .145f * k);
                    forward -= std::max(z, 0.f) * std::array<float, 5>{0, 4, 7, 10, 8}[k];
                    if (z > 0)
                        forward += std::exp(-cord * cord * 48) * std::array<float, 5>{2, 4, 5, 4, 2}[k];
                }
                if (!blank && row >= 24 && row <= 28 && z > 0) {
                    forward += std::array<float, 5>{1, 6, 16, 8, 2}[row - 24] * std::exp(-x * x * 55);
                    if (row == 27)
                        forward -= 6 * std::exp(-std::pow((std::abs(x) - .41f) * 5, 2));
                }
                float y = s.y;
                if (row >= 20) {
                    y = std::array<float, 14>{1557, 1569, 1574, 1577, 1596, 1615, 1638,
                                              1665, 1692, 1725, 1756, 1777, 1794, 1800}[row - 20];
                    if (row >= 22 && row <= 25)
                        y += (1 - z) * std::array<float, 4>{6, 14, 12, 6}[row - 22];
                    if (row >= 23) {
                        w *= 1.075f;
                        forward *= 1.06f;
                    }
                    // Continuous jaw plane with a narrow chin and a distinct underside.
                    if (row >= 22 && row <= 26) {
                        int k = row - 22;
                        w *= std::array<float, 5>{.91f, .86f, .91f, .965f, 1}[k];
                        if (z > 0) {
                            float angle = std::abs(x);
                            y += z * (angle * std::array<float, 5>{4, 24, 14, 6, 0}[k] -
                                      std::array<float, 5>{0, 5, 2, 0, 0}[k]);
                            forward += z * z * std::array<float, 5>{-3, 4, -2, -2, 0}[k];
                        }
                    }
                }
                return V(w * x, y, forward);
            });
            if (row) {
                for (int i = 0; i < 32; i++) {
                    if (row >= 11 && row <= 16 && ((i >= 5 && i < 11) || (i >= 21 && i < 27)))
                        continue;
                    int j = (i + 1) % 32;
                    patch = {Zone::Torso, int(row), i};
                    quad(rows.last()[i], rows.last()[j], loop[j], loop[i]);
                }
            }
            rows << loop;
        }
        close(rows.last());
        Loop bridge;
        for (int i = 1; i < 8; i++)
            bridge << point(V(0, 919 - 24 * std::sin(i * tau / 16), -105 + i * 25));
        for (int side : {1, -1}) {
            leg(rows[0], bridge, side);
            auto id = [&](int r, int i) { return rows[r][(32 + side * i) % 32]; };
            Loop hole;
            for (int i = 5; i < 11; i++)
                hole << id(10, i);
            for (int r = 10; r < 16; r++)
                hole << id(r, 11);
            for (int i = 11; i > 5; i--)
                hole << id(16, i);
            for (int r = 16; r > 10; r--)
                hole << id(r, 5);
            arm(hole, side);
        }
        // Eliminate unused control points inside the shoulder openings.
        QList<int> remap(m.points.size(), -1);
        QList<V> compact;
        for (auto &f : m.faces)
            for (int &i : f) {
                if (remap[i] < 0) {
                    remap[i] = compact.size();
                    compact << m.points[i];
                }
                i = remap[i];
            }
        m.points = std::move(compact);
        return m;
    }
};
} // namespace
const QList<BodyPatch> &bodyPatches() {
    static const auto patches = [] {
        QList<BodyPatch> result;
        Cage(false, &result).generate();
        return result;
    }();
    return patches;
}
namespace {
// Propagate ring coordinates through the same four child quads as
// Catmull-Clark. A shared web belongs to the palm, never to either finger.
QList<Finger> mapDigits(int stride) {
    // Build once from the canonical cage, never from a caller's edited faces.
    auto mesh = Cage(false).generate();
    for (int i = 1; i < stride; i *= 4)
        subdivideSurface(mesh);
    QList<Finger> map(mesh.points.size());
    auto fill = [&](auto &&self, int digit, int index, int count, std::array<float, 4> t) -> void {
        if (count == 1) {
            const auto &face = mesh.faces[index];
            for (int i = 0; i < 4; ++i)
                if (t[i] > 0)
                    map[face[i]] = {digit, t[i]};
            return;
        }
        float mid = (t[0] + t[1] + t[2] + t[3]) * .25f;
        for (int i = 0; i < 4; ++i)
            self(self, digit, index + i * count / 4, count / 4,
                 {t[i], (t[i] + t[(i + 1) % 4]) * .5f, mid, (t[i] + t[(i + 3) % 4]) * .5f});
    };
    const auto &patches = bodyPatches();
    for (int i = 0; i < patches.size(); ++i) {
        auto p = patches[i];
        if (p.digit < 0)
            continue;
        float a = p.segment, b = a + 1;
        bool cap = p.segment == (p.digit % 5 == 0 ? 5 : 6);
        std::array<float, 4> t{a, a, b, b};
        if (cap)
            t = {a, a, a, b};
        if (p.digit >= 5)
            std::swap(t[1], t[3]);
        fill(fill, p.digit, i * stride, stride, t);
    }
    return map;
}
} // namespace
const QList<Finger> &fingerMap(const Mesh &m) {
    static const QList<Finger> none;
    if (m.name != "Body" || m.points.size() != m.faces.size() + 2)
        return none;
    auto n = bodyPatches().size();
    if (m.faces.size() == 4 * n) {
        static const auto base = mapDigits(4);
        return base;
    }
    if (m.faces.size() == 16 * n) {
        static const auto fine = mapDigits(16);
        return fine;
    }
    if (m.faces.size() == 64 * n) {
        static const auto high = mapDigits(64);
        return high;
    }
    return none;
}
Mesh bodyMaster(bool female, bool blank) {
    Scene tmp;
    tmp.append(Cage(female, nullptr, blank).generate());
    execute(tmp, {{"command", "topology.subdivide"}, {"levels", 1}});
    Mesh m = tmp.active();
    float hi = -1e6f, lo = 1e6f;
    for (auto p : m.points) {
        hi = std::max(hi, p.y());
        lo = std::min(lo, p.y());
    }
    for (auto &p : m.points)
        p = (p - V(0, lo, 0)) / (hi - lo) * 1.8f;
    m.update();
    return m;
}
} // namespace deylam
