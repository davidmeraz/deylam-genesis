#pragma once
#include "animation/motion.h"
#include <QDir>

namespace deylam {
struct StageTrack {
    QString file, name, clip;
    int start = 0;
    bool loop = true, visible = true;
    QMap<int, Transform> keys{{0, {}}};
    Transform at(int frame) const;
    QStringList clips() const;
    void select(const QString &id);
    static StageTrack fromFile(const QString &path);
    QList<V> jointsAt(int frame) const;
    void draw(Scene &output, int frame, int index) const;

  private:
    const Pose *poseAt(int frame) const;
    QList<V> rest;
    Scene source;
    QList<Mesh> geometry;
    QList<QList<Skin>> skins;
    QList<Pose> poses;
};
struct Sequence {
    static constexpr int limit = 18000;
    int frames = 180;
    QList<StageTrack> tracks;
    void draw(Scene &, int frame) const;
    void write(const QString &path) const;
    static Sequence read(const QString &path);
};
} // namespace deylam
