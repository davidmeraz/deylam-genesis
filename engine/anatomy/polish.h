#pragma once
#include "scene.h"
namespace deylam {
inline const QStringList bodyRegions{
    "all",       "neck",      "shoulders", "chest",  "back",    "abdomen",  "pelvis",
    "arms",      "legs",      "hands",     "feet",   "head",    "deltoids", "axillae",
    "clavicles", "trapezius", "neckBase",  "glutes", "thighs",  "knees",    "calves",
    "wrists",    "fingers",   "thumbs",    "ankles", "forefeet", "torso",
    "headNeck",  "cranium",   "jaw",       "chin",   "nape",    "upperArms",
    "elbows",    "forearms"};
inline bool supportsDefinition(const QString &region) {
    return bodyRegions.contains(region) && region != "head" && region != "headNeck" &&
           region != "cranium" && region != "jaw" && region != "chin" && region != "nape";
}
QList<float> bodyMask(const Mesh &, int level, QString region);
QList<float> surfaceRelief(const Mesh &);
J polishBody(Scene &, const J &, Scene *candidate = nullptr);
} // namespace deylam
