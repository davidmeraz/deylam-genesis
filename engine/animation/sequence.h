#pragma once
#include "animation/motion.h"
#include <QDir>
#include <memory>
#include <optional>

namespace deylam {
// One animation on a track. It lasts until the next one has finished blending in,
// so a track never has gaps and at most two clips are mixed.
struct StageClip {
    QString id;
    int start = 0, blend = 0; // Frames that this clip takes to replace the previous one.
    float speed = 1;
    bool loop = true;
};
struct StageTrack {
    QString file, name;
    QList<StageClip> clips{{}}; // In order of start. Never empty.
    bool visible = true;
    bool advance = true; // Walks and runs cover ground instead of staying in place.
    QMap<int, Transform> keys{{0, {}}};
    // Times are in timeline frames. Playback also asks for the moments between them.
    Transform at(float frame) const;
    bool travels() const;
    V advanceAt(float frame) const; // World displacement since the track started.
    QStringList motions() const;
    void select(int index, const QString &id);
    int insert(const QString &id, int start, int blend); // Returns the index of the new clip.
    void remove(int index);
    void place(int index, int start, int blend); // Keeps the order and the space of its neighbours.
    int clipAt(float frame) const;
    float pace(int index) const; // Metres per second of a clip. Zero when it stays in place.
    float weightAt(float frame) const; // Share of that clip over the previous one.
    static StageTrack fromFile(const QString &path);
    QList<V> jointsAt(float frame) const;
    void draw(Scene &output, float frame, int index) const;

  private:
    // An animation sampled on the skeleton that its own settings ask for.
    struct Take {
        Rig rig;
        QList<V> rest;
        QList<QList<Skin>> skins;
        QList<Pose> poses;
        float stride = 0; // Metres covered by one cycle of a gait.
        float phase = 0; // Where the left foot leads, in cycles. Gaits are aligned by it.
    };
    struct Blend {
        const Take *from = nullptr, *to = nullptr;
        std::optional<Pose> a, b;
        float weight = 1; // Below one only when both takes need their own skin.
    };
    std::shared_ptr<const Take> bake(const QString &id) const;
    const Take &take(int index) const { return *takes[clips.at(index).id]; }
    bool synced(int index) const;
    float cyclesAt(int index, float frame) const;
    float localAt(int index, float frame) const;
    float distanceAt(int index, float local) const;
    std::optional<Pose> poseOf(int index, float frame) const;
    Blend blendAt(float frame) const;
    Transform placeAt(float frame) const;
    Scene source;
    QList<Mesh> geometry;
    QList<J> looks; // Material settings of each mesh.
    QMap<QString, std::shared_ptr<const Take>> takes;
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
