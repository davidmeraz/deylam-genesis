#pragma once
#include "scene.h"
namespace deylam {
inline constexpr int lockSides = 12;
Hair hairstyle(QString);
J hairData(const Hair &);
Hair readHair(const J &);
int firstLock(const Scene &);
int selectedLock(const Scene &);
float headUnit(const Anatomy &);
QList<V> guidePoints(const Anatomy &, int index);
QList<V> guideCurve(const Anatomy &, int index);
V guidePosition(const Anatomy &, int index, int knot, V worldPoint);
Mesh lockMesh(const Anatomy &, int index);
Mesh hairCap(const Anatomy &);
void rebuildHair(Scene &, int previousCount);
J strandsCommand(Scene &, const J &);
} // namespace deylam
