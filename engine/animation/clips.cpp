#include "animation/motion.h"
namespace deylam {
namespace {
constexpr int maxClips = 64;
QString clipLabel(const J &j) {
    const auto name = j["name"].toString().trimmed();
    require(!name.isEmpty() && name.size() <= 60, "El nombre de la animación admite de 1 a 60 caracteres");
    require(std::ranges::none_of(name, [](QChar c) { return c.category() == QChar::Other_Control; }),
            "El nombre de la animación ocupa una sola línea");
    return name;
}
} // namespace
void keepClip(Scene &s) {
    if (!s.clipName.isEmpty())
        s.clips[s.clipName] = s.motion;
}
void leaveClip(Scene &s) {
    keepClip(s);
    s.clipName.clear();
}
void clipCommand(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    const auto name = clipLabel(j);
    if (cmd == "motion.store") {
        require(duration(s.motion) > 0, "Crea un clip antes de guardarlo");
        require(name == s.clipName || !s.clips.contains(name),
                "Ya hay una animación con el nombre " + name);
        require(s.clips.contains(name) || s.clips.size() < maxClips, "Demasiadas animaciones guardadas");
        keepClip(s);
        s.clipName = name;
        keepClip(s);
        return;
    }
    require(s.clips.contains(name), "No hay una animación con el nombre " + name);
    if (cmd == "motion.recall") {
        keepClip(s);
        auto next = s.clips[name];
        // Joints are fitted to the character, so every clip follows the one on screen.
        if (duration(s.motion)) {
            next.rig.pivots = s.motion.rig.pivots;
            next.rig.autoFit = s.motion.rig.autoFit;
            next.rig.adaptiveFeet = s.motion.rig.adaptiveFeet;
        }
        s.motion = next;
        s.clipName = name;
        keepClip(s);
        return;
    }
    require(cmd == "motion.forget", "Comando Motion desconocido");
    s.clips.remove(name);
    if (s.clipName == name)
        s.clipName.clear();
}
// The active clip lives in motion.json, where older versions also look for it.
J clipData(const Scene &s) {
    A list;
    const auto active = duration(s.motion) ? s.clipName : QString();
    for (auto it = s.clips.cbegin(); it != s.clips.cend(); ++it)
        if (it.key() != active)
            list.append(J{{"name", it.key()}, {"motion", motionData(it.value())}});
    return {{"active", active}, {"clips", list}};
}
void readClips(Scene &s, const J &j) {
    const auto list = j["clips"].toArray();
    require(j["clips"].isArray() && list.size() <= maxClips, "Animaciones guardadas inválidas");
    for (const auto &item : list) {
        const auto o = item.toObject();
        const auto name = clipLabel(o);
        require(!s.clips.contains(name), "Animación guardada repetida");
        s.clips[name] = readMotion(o["motion"].toObject());
    }
    if (const auto active = j["active"].toString(); !active.isEmpty()) {
        require(duration(s.motion) > 0, "Falta la animación activa");
        s.clipName = clipLabel({{"name", active}});
        require(!s.clips.contains(s.clipName), "Animación guardada repetida");
        keepClip(s);
    }
}
} // namespace deylam
