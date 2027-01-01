#pragma once
#include "scene.h"
namespace deylam {
inline constexpr int lockSides = 12;
inline constexpr int maxLocks = 192, innerLayer = 4, transitionLayer = 5;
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
J scalpCoverage(Scene &, const J &);
J fitRoots(Scene &, const J &);
void refitRoots(Scene &);
QImage hairMask(const Scene &, QString side);
J compareHair(const Scene &, QMap<QString, QImage> *images = nullptr);
J strandsCommand(Scene &, const J &);
} // namespace deylam
