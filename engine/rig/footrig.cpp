#include "rig/footrig.h"
#include "anatomy/osteology.h"
#include <algorithm>
#include <numeric>

namespace deylam {
namespace {
struct Node {
    V p;
    int index;
    QList<int> edges;
};
struct Surface {
    QList<Node> nodes;
    QList<std::array<int, 3>> triangles;
};

// Keep both feet disjoint even if their projections overlap. Adjacency uses
// the actual edges of each quad, not a shortcut across its diagonal.
Surface extract(const Mesh &body, float side, float h) {
    Surface s;
    auto m = body.transform.matrix();
    QList<int> local(body.points.size(), -1);
    for (int i = 0; i < body.points.size(); ++i) {
        auto p = m.map(body.points[i]);
        if (side * p.x() <= 0 || p.y() > h || p.z() < h * .36f)
            continue;
        local[i] = s.nodes.size();
        s.nodes.append({p, i, {}});
    }
    for (const auto &face : body.faces) {
        if (face.size() < 3 || local[face[0]] < 0)
            continue;
        for (int i = 0; i < face.size(); ++i) {
            int a = local[face[i]], b = local[face[(i + 1) % face.size()]];
            if (a >= 0 && b >= 0) {
                s.nodes[a].edges << b;
                s.nodes[b].edges << a;
            }
            if (i > 0 && i + 1 < face.size() && a >= 0 && b >= 0)
                s.triangles.append({local[face[0]], a, b});
        }
    }
    return s;
}

// Sweep from tips towards the heel. A new component is a possible tip.
// When two components join, the shorter peak's prominence is its free
// length. Small bumps on the sculpt should not become extra toes.
QList<int> peaks(const Surface &s, float h, float side) {
    const int n = s.nodes.size();
    QList<int> order(n), parent(n, -1), result;
    std::iota(order.begin(), order.end(), 0);
    auto higher = [&](int i, int j) {
        float a = s.nodes[i].p.z(), b = s.nodes[j].p.z();
        return a == b ? i < j : a > b;
    };
    std::sort(order.begin(), order.end(), higher);
    auto root = [&](int i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    };
    for (int i : order) {
        parent[i] = i;
        for (int j : s.nodes[i].edges) {
            if (parent[j] < 0)
                continue;
            int a = root(i), b = root(j);
            if (a == b)
                continue;
            if (higher(b, a))
                std::swap(a, b);
            if (s.nodes[b].p.z() - s.nodes[i].p.z() > .072f * h)
                result << b;
            parent[b] = a;
        }
    }
    if (n)
        result << order.first();
    if (result.size() != 5)
        return {};
    std::sort(result.begin(), result.end(),
              [&](int a, int b) { return side * s.nodes[a].p.x() < side * s.nodes[b].p.x(); });
    for (int i = 0; i < 5; ++i) {
        const auto p = s.nodes[result[i]].p;
        if (p.z() < h || (i && side * (p.x() - s.nodes[result[i - 1]].p.x()) < .06f * h))
            return {};
    }
    return result;
}

// Label only the free part of a ray. Stop at the first shared web, not
// at a fixed fraction of foot length. Also keep the longest toe separate.
float trace(const Surface &s, const QList<int> &tips, int k, int digit, ToeFit &fit) {
    QList<int> queue{tips[k]};
    QList<bool> seen(s.nodes.size(), false);
    seen[tips[k]] = true;
    auto add = [&](int i) {
        for (int j : s.nodes[i].edges)
            if (!seen[j]) {
                seen[j] = true;
                queue.append(j);
            }
    };
    auto lower = [&](int a, int b) { return s.nodes[a].p.z() < s.nodes[b].p.z(); };
    float cut = s.nodes[tips[k]].p.z();
    while (!queue.empty()) {
        std::pop_heap(queue.begin(), queue.end(), lower);
        int i = queue.takeLast();
        cut = std::min(cut, s.nodes[i].p.z());
        if (i != tips[k] && tips.contains(i))
            break;
        const int old = queue.size();
        add(i);
        for (int n = old + 1; n <= queue.size(); ++n)
            std::push_heap(queue.begin(), queue.begin() + n, lower);
    }
    queue.clear();
    queue << tips[k];
    seen.fill(false);
    seen[tips[k]] = true;
    while (!queue.empty()) {
        int i = queue.takeLast();
        if (s.nodes[i].p.z() <= cut)
            continue;
        fit.owner[s.nodes[i].index] = digit;
        add(i);
    }
    return cut;
}

// For a slanted digit the straight line between root and tip may run
// through air or a neighbouring toe. Seed each free section from the
// intersections of its own labelled surface edges with this plane.
bool seedSection(const Surface &s, const ToeFit &fit, int digit, V &point) {
    float lo = 1e6f, hi = -1e6f;
    for (const auto &a : s.nodes) {
        if (a.p.z() <= point.z() || fit.owner[a.index] != digit)
            continue;
        for (int i : a.edges) {
            const auto b = s.nodes[i].p;
            if (b.z() > point.z())
                continue;
            float x = std::lerp(a.p.x(), b.x(), (point.z() - a.p.z()) / (b.z() - a.p.z()));
            lo = std::min(lo, x);
            hi = std::max(hi, x);
        }
    }
    if (lo >= hi)
        return false;
    point[0] = (lo + hi) * .5f;
    return true;
}

// Intersect the transverse section at z with a line along X or Y. Pair
// crossings to keep disconnected toe sections separate at the same depth.
bool centerSection(const Surface &s, V &point, int axis, float maxWidth, float fraction, float &radius) {
    QList<float> hits;
    int other = 1 - axis;
    for (auto face : s.triangles) {
        V ends[2];
        int count = 0;
        for (int k = 0; k < 3; ++k) {
            const V &a = s.nodes[face[k]].p, &b = s.nodes[face[(k + 1) % 3]].p;
            if ((a.z() < point.z()) == (b.z() < point.z()))
                continue;
            ends[count++] = a + (b - a) * ((point.z() - a.z()) / (b.z() - a.z()));
        }
        if (count != 2)
            continue;
        auto &a = ends[0], &b = ends[1];
        if ((a[other] < point[other]) == (b[other] < point[other]))
            continue;
        hits << std::lerp(a[axis], b[axis], (point[other] - a[other]) / (b[other] - a[other]));
    }
    if (hits.size() % 2)
        return false;
    std::sort(hits.begin(), hits.end());
    for (int k = 0; k < hits.size(); k += 2) {
        if (point[axis] < hits[k] || point[axis] > hits[k + 1])
            continue;
        if (hits[k + 1] - hits[k] < maxWidth)
            point[axis] = std::lerp(hits[k], hits[k + 1], fraction);
        radius = std::min({radius, point[axis] - hits[k], hits[k + 1] - point[axis]});
        return true;
    }
    return false;
}
// The last joint can be well centred even when the flared shaft clips
// the toe. Slice perpendicular to the actual segment, including a manual
// pivot offset. Bound each ring by its nearest contour, on either side.
float tipRadius(const Surface &s, V start, V end) {
    const V axis = end - start;
    const float len = axis.length();
    if (len < 1.e-5f)
        return 0;
    const V normal = axis / len;
    float limit = len;
    for (auto face : s.triangles) {
        V a[3];
        float depth[3];
        for (int i = 0; i < 3; ++i) {
            a[i] = s.nodes[face[i]].p - start;
            depth[i] = V::dotProduct(normal, a[i]);
        }
        auto [lo, hi] = std::minmax({depth[0], depth[1], depth[2]});
        for (int k = 1; k < int(shaftProfile.size()) - 1; ++k) {
            const float t = k / float(shaftProfile.size() - 1);
            const float z = t * len;
            if (z <= lo || z > hi)
                continue;
            V ends[2];
            int n = 0;
            for (int i = 0; i < 3; ++i) {
                int j = (i + 1) % 3;
                if ((depth[i] < z) == (depth[j] < z))
                    continue;
                const float u = (z - depth[i]) / (depth[j] - depth[i]);
                ends[n++] = a[i] + (a[j] - a[i]) * u - axis * t;
            }
            const V edge = ends[1] - ends[0];
            const float u = std::clamp(-V::dotProduct(ends[0], edge) /
                                           std::max(edge.lengthSquared(), 1.e-16f),
                                       0.f, 1.f);
            limit = std::min(limit, (ends[0] + edge * u).length() / shaftProfile[k]);
        }
    }
    return .90f * limit;
}
bool fitSide(Rig &r, const Mesh &body, int first, ToeFit &fit, const QMap<int, V> &offsets) {
    float h = r[first ? FootR : FootL].y();
    auto s = extract(body, first ? -1 : 1, h);
    auto tips = peaks(s, h, first ? -1 : 1);
    if (tips.size() != 5)
        return false;
    std::array<V, 14> joints;
    for (int k = 0; k < 5; ++k) {
        int d = first + k;
        auto tip = s.nodes[tips[k]].p;
        float web = trace(s, tips, k, d, fit);
        fit.web[d] = web;
        float free = tip.z() - web;
        if (free < .07f * h || free > h)
            return false;
        auto root = r[toeJoint(d)];
        root[2] = std::clamp(root.z(), web - .70f * free, web - .20f * free);
        root[0] = std::lerp(root.x(), tip.x(), .32f);
        for (int i = 0; i < toeSegments(d); ++i) {
            float t = i == 0 ? 0.f : k == 0 ? .54f : i == 1 ? .43f : .72f;
            V p = root + (tip - root) * t;
            // Place the base closer to the plantar pad to preserve its
            // rolling contact. Centre the free phalanges on both axes.
            if (i && p.z() > web && !seedSection(s, fit, d, p))
                return false;
            float radius = h;
            if (!centerSection(s, p, 1, .68f * h, i ? .5f : .37f, radius))
                return false;
            if (i && p.z() > web) {
                if (!centerSection(s, p, 0, (k == 0 ? .48f : .30f) * h, .5f, radius) ||
                    !centerSection(s, p, 1, .68f * h, .5f, radius))
                    return false;
            }
            if (radius < .005f * h)
                return false;
            fit.radius[toeJoint(d, i) - FirstToe] = radius;
            joints[toeJoint(d, i) - toeJoint(first)] = p;
        }
    }
    for (int i = 0; i < 14; ++i)
        r[toeJoint(first) + i] = joints[i];
    for (int i = 0; i < 5; ++i) {
        int d = first + i, joint = tipParent(10 + d);
        r.tips[10 + d] = s.nodes[tips[i]].p;
        fit.tipRadius[d] = tipRadius(s, r[joint] + .001f * offsets.value(joint), r.tips[10 + d]);
    }
    return true;
}
} // namespace

void fitToes(Rig &r, const Mesh &body, const QMap<int, V> &offsets) {
    auto fit = std::make_shared<ToeFit>();
    fit->owner.fill(-1, body.points.size());
    for (int side = 0; side < 2; ++side)
        fit->fitted[side] = fitSide(r, body, side * 5, *fit, offsets);
    r.toeFit = std::move(fit);
}
} // namespace deylam
