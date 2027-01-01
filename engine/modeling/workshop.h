#pragma once
#include "scene.h"
#include <cmath>
#include <numbers>
namespace deylam::workshop {
// The workshop dimensions below are in mm. Each piece gets its own pivot and
// is converted to the scene's metres once, when the assembly is inserted.
constexpr float pi = std::numbers::pi_v<float>, tau = 2 * pi;
inline V polar(float a, float radius, float y) {
    return {radius * std::sin(a), y, radius * std::cos(a)};
}
using Path = QList<V>;
using Section = QList<std::pair<float, float>>; // radius, height
struct Shape : Mesh {
    // Bridge two sections with shared vertices. Collapsed rings are a single pole.
    void join(int a, int b, int sides, bool start = false, bool end = false) {
        for (int i = 0; i < sides; ++i) {
            const int j = (i + 1) % sides;
            if (start)
                faces.append({a, b + j, b + i});
            else if (end)
                faces.append({a + i, a + j, b});
            else
                faces.append({a + i, a + j, b + j, b + i});
        }
    }
    void turn(const Section &profile, int sides = 64, V center = {}, V axis = {0, 1, 0}) {
        auto u = V::crossProduct(axis, std::abs(axis.z()) < .9f ? V(0, 0, 1) : V(0, -1, 0)).normalized();
        auto v = V::crossProduct(u, axis);
        const int base = points.size();
        int last = -1;
        bool pole = false;
        for (auto [r, y] : profile) {
            const int k = points.size();
            for (int j = 0; j < (r == 0 ? 1 : sides); ++j) {
                float a = tau * j / sides;
                points << center + y * axis + r * (std::sin(a) * u + std::cos(a) * v);
            }
            if (last >= 0)
                join(last, k, sides, pole, r == 0);
            last = k;
            pole = r == 0;
        }
        if (profile.first().first && !pole)
            join(last, base, sides);
    }
    void ring(float r, float y, float size, int sides = 72) {
        Section p;
        for (int j = 0; j < 10; ++j) {
            float a = tau * j / 10;
            p.append({r + size * std::cos(a), y + size * std::sin(a)});
        }
        turn(p, sides);
    }
    void bead(V center, float r, int n = 10) {
        Section p{{0, -r}};
        for (int i = 1; i < n / 2; ++i)
            p.append({r * std::sin(tau * i / n), -r * std::cos(tau * i / n)});
        p.append({0, r});
        turn(p, n, center);
    }
    // A parallel-transport frame avoids flips along the curved filigree.
    void wire(const Path &path, float r, bool loop = false, float taper = 0, int sides = 8) {
        const int base = points.size(), n = path.size();
        V u;
        for (int i = 0; i < n; ++i) {
            const auto before = i ? path[i - 1] : loop ? path.last() : path.first();
            const auto after = i + 1 < n ? path[i + 1] : loop ? path.first() : path.last();
            const V t = (after - before).normalized();
            if (!i)
                u = std::abs(t.z()) < .85f ? V(0, 0, 1) : V(1, 0, 0);
            u = (u - V::dotProduct(u, t) * t).normalized();
            const V v = V::crossProduct(t, u);
            float radius = r * (1 - taper + taper * std::sin(pi * i / (n - 1)));
            int k = points.size();
            for (int j = 0; j < sides; ++j) {
                float a = tau * j / sides;
                points << path[i] + radius * (u * std::cos(a) + v * std::sin(a));
            }
            if (i)
                join(k - sides, k, sides);
        }
        int last = points.size() - sides;
        if (loop) {
            // Align the seam to the nearest vertex after a full turn.
            int offset = 0;
            for (int j = 1; j < sides; ++j)
                if (points[last].distanceToPoint(points[base + j]) <
                    points[last].distanceToPoint(points[base + offset]))
                    offset = j;
            for (int j = 0; j < sides; ++j)
                faces.append({last + j, last + (j + 1) % sides, base + (j + offset + 1) % sides,
                              base + (j + offset) % sides});
        } else {
            int k = points.size();
            points << path.first() << path.last();
            join(k, base, sides, true);
            join(last, k + 1, sides, false, true);
        }
    }
    void link(V c, V u, V v, float r) {
        Path p;
        for (int i = 0; i < 24; ++i) {
            float t = tau * i / 24;
            p << c + u * std::cos(t) + v * std::sin(t);
        }
        wire(p, r, true);
    }
    void star(V center, float r, float h, int rays = 4) {
        int k = points.size();
        points << center - V(0, 0, r * .18f) << center + V(0, 0, r * .43f);
        for (int j = 0; j < 2 * rays; ++j) {
            float t = pi * j / rays, size = j % 2 ? .28f : j % 4 ? .65f : 1.f;
            points << center + size * V(-r * std::sin(t), h * std::cos(t), 0);
        }
        join(k, k + 2, 2 * rays, true);
        join(k + 2, k + 1, 2 * rays, false, true);
    }
};

struct Workshop {
    Scene &scene;
    float x;
    void operator()(Shape &part, QString name, QString group, QString tint, QString role, int shine,
                    int emission = 0) const {
        part.name = name;
        part.parent = group;
        part.color = QColor(tint);
        V low = part.points.first(), high = low;
        for (const auto &p : std::as_const(part.points))
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], p[k]);
                high[k] = std::max(high[k], p[k]);
            }
        const V pivot = (low + high) * .5f;
        for (auto &p : part.points)
            p = (p - pivot) * .001f;
        part.transform.position = pivot * .001f + V(x, 0, 0);
        scene.append(std::move(part));
        scene.materials[scene.active().name] =
            J{{"role", role}, {"shine", shine}, {"emission", emission}, {"outline", false}};
    }
};

} // namespace deylam::workshop
