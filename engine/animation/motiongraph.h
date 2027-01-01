#pragma once
#include "animation/sequence.h"
#include <QPointF>
#include <QSet>

namespace deylam {
// The animations of a character as a tree: families, groups that share the start of their name,
// and one leaf per animation. Links are the transitions that its timeline uses.
struct MotionNode {
    QString label, family;
    QString id;  // Animation of a leaf. Empty in families and groups.
    QString key; // Stable name of a family or group, used to fold it.
    int parent = -1, depth = 0;
    int leaves = 1; // Animations below this node, also when it is folded.
    bool folded = false;
    QPointF place; // The character is at the origin. Negative x is its left side.
};
struct MotionLink {
    QString from, to;
    QList<int> clips; // Clips of the track that come in through this transition.
};
struct MotionGraph {
    QList<MotionNode> nodes; // Parents come before their children.
    QList<MotionLink> links;
    QHash<QString, int> where; // Node that stands for each animation: its leaf or a folded parent.
};
QString motionFamily(const QString &id);
MotionGraph motionGraph(const QStringList &motions, const QList<StageClip> &clips, const QSet<QString> &folded = {});
} // namespace deylam
