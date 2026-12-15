#pragma once
#include "anatomy.h"
namespace deylam {
struct Trait {
    const char *key, *label;
    int min, max, initial;
};
inline constexpr Trait traits[] = {
    {"jaw", "Mandíbula", 80, 115, 96},      {"nose", "Nariz", 40, 155, 85},
    {"ears", "Punta élfica", 0, 100, 0},    {"mouth", "Boca", 70, 130, 100},
    {"width", "Ancho", 80, 115, 100},       {"opening", "Altura", 70, 125, 100},
    {"spacing", "Distancia", 88, 110, 100}, {"tilt", "Inclinación", -100, 100, 20},
    {"iris", "Iris", 75, 120, 100},         {"gazeX", "Horizontal", -100, 100, 0},
    {"gazeY", "Vertical", -100, 100, 0},    {"blink", "Parpadeo", 0, 100, 0},
    {"brow", "Cejas", -100, 100, 0},        {"smile", "Sonrisa", -100, 100, 0},
    {"open", "Apertura", 0, 100, 0}};
bool nativeBody(const Scene &);
void checkIdentity(const J &);
void buildFace(Scene &);
void evaluateBody(Scene &, J);
J identityCommand(Scene &, const J &);
} // namespace deylam
