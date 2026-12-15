#pragma once
#include "scene.h"
namespace deylam {
Hair hairstyle(QString);
J hairData(const Hair &);
Hair readHair(const J &);
int firstLock(const Scene &);
int selectedLock(const Scene &);
float headUnit(const Anatomy &);
QList<V> guidePoints(const Anatomy &, int index);
Mesh lockMesh(const Anatomy &, int index);
Mesh hairCap(const Anatomy &);
void rebuildHair(Scene &, int previousCount);
J strandsCommand(Scene &, const J &);
} // namespace deylam
