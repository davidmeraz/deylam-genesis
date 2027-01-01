#include "animation/motiongraph.h"

namespace deylam {
QString motionFamily(const QString &id) {
    static const QList<std::pair<QString, QStringList>> families{
        {"Face", {"face", "eye", "mouth", "blink", "rostro"}},
        {"Climb", {"climb", "ladder", "trepar", "escalar"}},
        {"Swim", {"swim", "dive", "nadar"}},
        {"Combat", {"attack", "sword", "bow", "shield", "guard", "cast", "punch", "kick", "golpe", "ataque"}},
        {"Air", {"jump", "fall", "land", "glide", "salto", "caer"}},
        {"Gesture", {"wave", "talk", "greet", "point", "manos", "saludo"}},
        {"Still", {"idle", "static", "wait", "stand", "sit", "breath", "reposo"}},
        {"Movement", {"walk", "run", "dash", "move", "turn", "brake", "step", "crouch", "caminar", "correr"}},
    };
    for (const auto &[family, words] : families)
        for (const auto &word : words)
            if (id.contains(word, Qt::CaseInsensitive))
                return family;
    return "Other";
}
namespace {
struct Entry {
    QString id;
    QStringList parts;
};
struct Builder {
    MotionGraph &graph;
    const QSet<QString> &folded;
    void leaf(int parent, const Entry &entry, int from) {
        const auto &above = graph.nodes.at(parent);
        MotionNode n;
        n.label = entry.parts.mid(std::min<int>(from, entry.parts.size() - 1)).join(' ');
        n.family = above.family;
        n.id = entry.id;
        n.parent = parent;
        n.depth = above.depth + 1;
        graph.where[entry.id] = graph.nodes.size();
        graph.nodes << n;
    }
    // Entries below a node already share the name parts before `from`.
    void grow(int parent, const QList<Entry> &entries, int from) {
        graph.nodes[parent].leaves = entries.size();
        if (folded.contains(graph.nodes.at(parent).key)) {
            graph.nodes[parent].folded = true;
            for (const auto &e : entries)
                graph.where[e.id] = parent;
            return;
        }
        QStringList order;
        QHash<QString, QList<Entry>> groups;
        for (const auto &e : entries) {
            const auto part = e.parts.value(from);
            if (!groups.contains(part))
                order << part;
            groups[part] << e;
        }
        for (const auto &part : std::as_const(order)) {
            const auto &group = groups[part];
            if (group.size() == 1 || part.isEmpty()) {
                for (const auto &e : group)
                    leaf(parent, e, from);
                continue;
            }
            int until = from + 1;
            while (std::ranges::all_of(group, [&](const Entry &e) {
                return e.parts.size() > until && e.parts.at(until) == group.first().parts.at(until);
            }))
                ++until;
            // A group that holds everything adds nothing to its parent.
            if (group.size() == entries.size()) {
                grow(parent, group, until);
                return;
            }
            MotionNode n;
            n.label = group.first().parts.mid(from, until - from).join(' ');
            n.family = graph.nodes.at(parent).family;
            n.key = graph.nodes.at(parent).key + "/" + group.first().parts.mid(0, until).join('_');
            n.parent = parent;
            n.depth = graph.nodes.at(parent).depth + 1;
            graph.nodes << n;
            grow(graph.nodes.size() - 1, group, until);
        }
    }
};
} // namespace
MotionGraph motionGraph(const QStringList &motions, const QList<StageClip> &clips, const QSet<QString> &folded) {
    MotionGraph graph;
    QMap<QString, QList<Entry>> families;
    for (const auto &id : motions)
        families[motionFamily(id)] << Entry{id, id.split('_', Qt::SkipEmptyParts)};
    Builder builder{graph, folded};
    for (auto it = families.cbegin(); it != families.cend(); ++it) {
        MotionNode n;
        n.label = n.family = n.key = it.key();
        graph.nodes << n;
        builder.grow(graph.nodes.size() - 1, *it, 0);
    }
    // Every visible end takes one row. The tallest families go first, each to the emptier side.
    const int count = graph.nodes.size();
    QList<int> rows(count, 0), root(count, 0), roots;
    QList<bool> end(count, true);
    for (int i = 0; i < count; ++i) {
        const int parent = graph.nodes.at(i).parent;
        root[i] = parent < 0 ? i : root.at(parent);
        if (parent < 0)
            roots << i;
        else
            end[parent] = false;
    }
    for (int i = 0; i < count; ++i)
        if (end.at(i))
            ++rows[root.at(i)];
    std::ranges::stable_sort(roots, [&](int a, int b) { return rows.at(a) > rows.at(b); });
    constexpr float line = 46, gap = 30, first = 170, column = 170;
    float height[2]{};
    QList<int> side(count, 0);
    QList<float> top(count, 0);
    for (int r : std::as_const(roots)) {
        const int s = height[1] < height[0];
        side[r] = s;
        top[r] = height[s] + (height[s] > 0 ? gap : 0);
        height[s] = top.at(r) + rows.at(r) * line;
    }
    for (int i = 0; i < count; ++i) {
        auto &n = graph.nodes[i];
        const int r = root.at(i), s = side.at(r);
        n.place.setX((first + n.depth * column) * (s ? -1 : 1));
        if (end.at(i)) {
            n.place.setY(top.at(r) + line / 2 - height[s] / 2);
            top[r] += line;
        }
    }
    // A parent sits in the middle of its children.
    QList<std::pair<float, float>> span(count, {1e9f, -1e9f});
    for (int i = count - 1; i >= 0; --i) {
        auto &n = graph.nodes[i];
        if (!end.at(i))
            n.place.setY((span.at(i).first + span.at(i).second) / 2);
        if (n.parent >= 0) {
            auto &[low, high] = span[n.parent];
            low = std::min(low, float(n.place.y()));
            high = std::max(high, float(n.place.y()));
        }
    }
    for (int i = 1; i < clips.size(); ++i) {
        const auto &from = clips.at(i - 1).id, &to = clips.at(i).id;
        const auto known = std::ranges::find_if(graph.links, [&](const MotionLink &l) { return l.from == from && l.to == to; });
        if (known == graph.links.end())
            graph.links << MotionLink{from, to, {i}};
        else
            known->clips << i;
    }
    return graph;
}
} // namespace deylam
