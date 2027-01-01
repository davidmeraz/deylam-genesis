#pragma once
#include "anatomy/anatomy.h"
namespace deylam {
struct Trait {
    const char *key, *label;
    int min, max, initial;
};
inline constexpr Trait traits[] = {{"jaw", "Mandíbula", 80, 115, 96},
                                   {"anime", "Estilo anime", 0, 100, 0},
                                   {"angular", "Rasgos angulares", 0, 100, 0},
                                   {"nose", "Nariz", 40, 155, 85},
                                   {"ears", "Punta élfica", 0, 100, 0},
                                   {"mouth", "Boca", 70, 130, 100},
                                   {"width", "Ancho", 80, 115, 100},
                                   {"opening", "Altura", 70, 125, 100},
                                   {"spacing", "Distancia", 88, 110, 100},
                                   {"tilt", "Inclinación", -100, 100, 20},
                                   {"iris", "Iris", 75, 120, 100},
                                   {"eyeVolume", "Volumen", 0, 100, 0},
                                   {"eyeTaper", "Afinado", 0, 100, 0},
                                   {"eyeProfile", "Perfil anime", 0, 100, 0},
                                   {"gazeX", "Horizontal", -100, 100, 0},
                                   {"gazeY", "Vertical", -100, 100, 0},
                                   {"blink", "Parpadeo", 0, 100, 0},
                                   {"brow", "Cejas", -100, 100, 0},
                                   {"smile", "Sonrisa", -100, 100, 0},
                                   {"open", "Apertura", 0, 100, 0},
                                   {"jawAngle", "Ángulo", -100, 100, 0},
                                   {"cheeks", "Pómulos", -100, 100, 0},
                                   {"chinWidth", "Ancho mentón", -100, 100, 0},
                                   {"chinLength", "Largo mentón", -100, 100, 0},
                                   {"chinDepth", "Proyección", -100, 100, 0},
                                   {"upperLid", "Superior", -100, 100, 0},
                                   {"lowerLid", "Inferior", -100, 100, 0},
                                   {"lash", "Grosor", 50, 160, 100},
                                   {"skullWidth", "Ancho craneal", -100, 100, 0},
                                   {"skullDepth", "Profundidad", -100, 100, 0},
                                   {"forehead", "Frente", -100, 100, 0},
                                   {"nosePlane", "Puente nasal", -100, 100, 0},
                                   {"jawRise", "Bajo mandíbula", -100, 100, 0},
                                   {"earBase", "Base orejas", -100, 100, 0},
                                   {"occiput", "Occipital", -100, 100, 0},
                                   {"jawTaper", "Contorno", -100, 100, 0},
                                   {"lowerFace", "Perfil inferior", -100, 100, 0},
                                   {"earHeight", "Altura orejas", -100, 100, 0},
                                   {"earLength", "Longitud", -100, 100, 0},
                                   {"earRim", "Hélix extendido", 0, 100, 0},
                                   {"earSweep", "Retroceso", -100, 100, 0}};
inline bool cranialTrait(QStringView key) {
    return key == u"nosePlane" || key == u"jawRise" || key == u"forehead" || key == u"earBase" ||
           key == u"skullWidth" || key == u"skullDepth" || key == u"occiput" || key == u"jawTaper" ||
           key == u"lowerFace" || key == u"earHeight" || key == u"earLength" || key == u"earSweep";
}
inline bool refinementTrait(QStringView key) {
    return key == u"anime" || key == u"angular" || key == u"jawAngle" || key == u"cheeks" ||
           key.startsWith(u"chin") || key.endsWith(u"Lid") || key == u"lash" || key == u"earRim" ||
           key == u"eyeVolume" || key == u"eyeTaper" || key == u"eyeProfile";
}
bool nativeBody(const Scene &);
void checkIdentity(const J &);
void buildFace(Scene &);
QList<V> eyeColors(const Anatomy &, const Mesh &, V color);
void conformPortrait(const Mesh &cage, Scene &preview);
void evaluateBody(Scene &, J);
J identityCommand(Scene &, const J &);
} // namespace deylam
