#pragma once
#include "scene.h"
namespace deylam {
// What a new character is made of. A part is empty to keep the one of the base, "none" to leave it
// out, "style:<name>" for a built-in one or the path of a .dgpiece.
struct CharacterPlan {
    QString base = "male"; // male, female or the path of a .dgen
    QString face, hair, outfit, colors;
    QStringList clips;
    J palette; // Same keys as the data of a colors piece
};
// Body of the base with its clips. Its drawings stay in the original project.
Scene characterBase(const QString &base);
Scene buildCharacter(const CharacterPlan &, const Scene &base);
J characterCommand(Scene &, const J &);
} // namespace deylam
