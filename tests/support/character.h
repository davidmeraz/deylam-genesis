#pragma once
#include "animation/motion.h"
#include <QFileInfo>
namespace deylam {
// The character under construction, for the tests that show or bend a finished body.
// It follows its scene: a reduced copy, without drawings or clip and at the base level,
// lives in the build folder and is renewed when the scene changes. Scenes stay out of Git, so a clone that has none
// uses the factory body.
inline bool hasCharacter() { return QFileInfo::exists(TEST_CHARACTER); }
inline Scene character() {
    Scene s;
    if (!hasCharacter()) {
        execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
        return s;
    }
    const QFileInfo source(TEST_CHARACTER), copy(TEST_CHARACTER_COPY);
    if (copy.exists() && copy.lastModified() >= source.lastModified())
        return load(copy.filePath());
    s = load(source.filePath());
    s.refs.clear();
    s.atlas = {};
    s.motion = {};
    s.clips.clear();
    s.clipName.clear();
    execute(s, {{"command", "anatomy.detail"}, {"level", 0}});
    save(s, copy.filePath(), {});
    return s;
}
} // namespace deylam
