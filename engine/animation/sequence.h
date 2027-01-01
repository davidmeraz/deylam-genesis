#pragma once
#include "animation/motion.h"
#include <QDir>
#include <optional>

namespace deylam {
struct StageTrack {
    QString file, name, clip;
    int start = 0;
    bool loop = true, visible = true;
    bool advance = true; // Walks and runs cover ground instead of staying in place.
    QMap<int, Transform> keys{{0, {}}};
    // Times are in timeline frames. Playback also asks for the moments between them.
    Transform at(float frame) const;
    bool travels() const { return stride > 0; }
    V advanceAt(float frame) const; // World displacement since the track started.
    QStringList clips() const;
    void select(const QString &id);
    static StageTrack fromFile(const QString &path);
    QList<V> jointsAt(float frame) const;
    void draw(Scene &output, float frame, int index) const;

  private:
    float distanceAt(float local) const;
    Transform placeAt(float frame) const;
    std::optional<Pose> poseAt(float frame) const;
    Rig rig;
    QList<V> rest;
    Scene source;
    QList<Mesh> geometry;
    QList<J> looks; // Material settings of each mesh.
    QList<QList<Skin>> skins;
    QList<Pose> poses;
    float stride = 0; // Metres covered by one cycle of a gait.
};
struct Sequence {
    static constexpr int limit = 18000;
    int frames = 180;
    QList<StageTrack> tracks;
    void draw(Scene &, float frame) const;
    void write(const QString &path) const;
    static Sequence read(const QString &path);
};
} // namespace deylam
