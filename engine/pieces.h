#pragma once
#include "scene.h"
namespace deylam {
struct PieceKind {
    const char *key, *label;
};
inline constexpr PieceKind pieceKinds[] = {{"face", "Rostro"},
                                           {"hair", "Cabello"},
                                           {"outfit", "Ropa"},
                                           {"colors", "Colores"},
                                           {"clip", "Animación"}};
// A part of a character as its controls, not as meshes: the body that receives it builds its own.
struct Piece {
    QString kind, name;
    J data;
    QByteArray preview; // PNG
};
bool hasPiece(const Scene &, const QString &kind);
Piece takePiece(const Scene &, const QString &kind, const QString &name);
// Leaves the scene as it was when the piece does not fit.
J applyPiece(Scene &, const Piece &);
void writePiece(const Piece &, const QString &path);
Piece readPiece(const QString &path);
J pieceCommand(Scene &, const J &);
} // namespace deylam
