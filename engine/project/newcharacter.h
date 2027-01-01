#pragma once
#include "scene.h"
namespace deylam {
// What a new character is made of. A part is empty to keep the one of the base, "none" to leave it
// out, "style:<name>" for a built-in one or the path of a piece.
struct CharacterPlan {
    QString base = "male"; // male, female or the path of a Genesis document
    QString face, hair, outfit, colors; // "style:base" is the initial face
    QStringList clips;
    J palette; // Same keys as the data of a colors piece
};
// Body of the base with its clips. Its drawings stay in the original project, and its face too unless it is asked for:
// each character makes its own.
Scene characterBase(const QString &base, bool withFace = false);
Scene buildCharacter(const CharacterPlan &, const Scene &base);
J characterCommand(Scene &, const J &);
} // namespace deylam
