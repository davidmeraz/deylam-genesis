#pragma once
#include "scene.h"
namespace deylam {
struct Adjustment {
    const char *key, *label;
    int min, max;
};
inline constexpr Adjustment tailoring[] = {{"ease", "Holgura", 5, 23},    {"sleeve", "Manga", 2, 12},
                                           {"length", "Largo", 22, 84},   {"flare", "Vuelo", 0, 100},
                                           {"folds", "Pliegues", 0, 100}, {"jewel", "Gema", 60, 140},
                                           {"slim", "Entalle", 0, 100}};
inline constexpr Adjustment fabricSettings[] = {{"weight", "Peso", 0, 100},
                                                {"flexibility", "Flexibilidad", 0, 100},
                                                {"dissipation", "Amortiguar", 0, 100}};
// Shape of the panel train.
inline constexpr Adjustment trainSettings[] = {{"points", "Puntas", 0, 100},
                                               {"opening", "Abertura", 0, 100},
                                               {"steps", "Escalones", 0, 100},
                                               {"border", "Ribete", 12, 60}};
// Shape of the cape. It takes the place of the train.
inline constexpr Adjustment capeSettings[] = {{"capeLength", "Largo", 60, 122},
                                              {"capeFlare", "Vuelo", 0, 100}};
inline constexpr const char *capeEnds[] = {"straight", "vee", "split"};
inline constexpr const char *tails[] = {"classic", "vee", "straight", "split"};
void fillFabricDefaults(J &);
inline constexpr const char *pieces[] = {"coat", "cape", "collar", "hood", "belt", "bracers", "boots", "brooch"};
inline constexpr const char *dyes[] = {"fabric", "lining", "leather", "metal", "stone"};
J outfitPreset(QString style);
// The hooded mantle shares its body, its split train and its materials with Aurora.
bool auroraCut(const J &outfit);
// A hood can also be worn down, and then the hair is free.
bool hoodUp(const J &outfit);
void checkOutfit(const J &);
QList<Mesh> tailor(const Scene &);
int wardrobeEnd(const Scene &);
int wardrobeStart(const Scene &);
void truncateParts(Scene &, int);
void attachParts(Scene &, const QList<Mesh> &);
J atelierCommand(Scene &, const J &);
} // namespace deylam
