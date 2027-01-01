#pragma once
#include <QImage>
#include <QMatrix4x4>
#include <QQuaternion>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QFileInfo>
#include <cmath>
#include <array>
#include <memory>
namespace deylam {
using V = QVector3D;
using J = QJsonObject;
using A = QJsonArray;
using Face = QList<int>;
using Edge = std::pair<int, int>;
inline void require(bool ok, QString message) {
    if (!ok)
        throw std::runtime_error(message.toStdString());
}
// Checks inside loops over a mesh must not build their message while they pass.
inline void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
inline A arr(V v) { return {v.x(), v.y(), v.z()}; }
V vec(QJsonValue);
struct Transform {
    V position, rotation, scale{1, 1, 1};
    QMatrix4x4 matrix() const;
};
struct Mesh {
    QString name, parent, source;
    QList<V> points, normals;
    QList<Face> faces;
    QColor color{"#b2acca"};
    Transform transform;
    bool visible = true;
    J update();
};
struct Reference {
    QImage image;
    V anchor;
    float height = 1;
    float opacity = .38, scale = 1, x = 0, y = 0;
};
struct Camera {
    float yaw = 25, pitch = 13, span = 3;
    V target;
    bool ortho = false;
    QString side = "orbit";
};
struct Selection {
    int object = -1;
    QSet<int> vertices;
};
// Guides live in a 225-unit head frame, with its origin at the chin.
struct Guide {
    QList<V> points;
    V axis{1, 0, 0};
    int width = 32, twist = 0, shade = 100;
    bool mirrored = false;
    int layer = 0;
    int thickness = 100, taper = 0, follow = 0;
    bool protectedRoot = false, anchored = false;
    bool operator==(const Guide &) const = default;
};
struct Hair {
    QString style;
    QColor color{"#665082"};
    int length = 100, volume = 100, wave = 0;
    QList<Guide> locks;
    int crownVolume = 100, backVolume = 100, napeVolume = 100, sideVolume = 100;
    int frontVolume = 100;
    bool operator==(const Hair &) const = default;
};
struct Anatomy {
    // Body-only displacements in units of character height, one field per refinement.
    int detailLevel = 0;
    std::array<QList<V>, 2> detail;
    Hair hair;
    QString profile;
    J params, identity, outfit;
    V origin;
    float height = 0;
    double heads = 8, legs = 50;
    QList<QList<V>> rest, evaluated;
    QList<QMatrix4x4> transforms;
};
struct IKKey {
    V target, pole;
    float weight = 1;
    bool operator==(const IKKey &) const = default;
};
struct RigOptions {
    bool limits = false, twist = false;
    int muscle = 0;
    bool ground = false, autoFit = false, adaptiveFeet = false;
    int balance = 0;
    V pelvis; // Manual root adjustment in mm
    QMap<int,V> pivots; // Absolute rest offsets in millimetres
    bool operator==(const RigOptions &) const = default;
};
struct Tangent {
    QString mode = "auto";
    float in = 0, out = 0; // Degrees per frame
    bool operator==(const Tangent &) const = default;
};
using KeyTangents = std::array<Tangent, 3>;
struct Capture {
    QString name;
    double sourceFps = 0;
    bool inPlace = true;
    QList<V> root;
    QMap<int, QList<QQuaternion>> rotations;
    bool operator==(const Capture &) const = default;
};
struct Motion;
struct MotionLayer {
    std::shared_ptr<const Motion> source;
    QString mode = "mix", scope = "upper";
    int start = 0, end = 0, offset = 0, amount = 100;
    bool sync = true;
    bool operator==(const MotionLayer &) const = default; // The same source, not an equal one
};
inline constexpr std::array correctiveRegions{"shoulderShape", "elbowShape", "kneeShape", "hipShape",
                                               "toeShape"};
using CorrectiveAmounts = std::array<int, correctiveRegions.size()>;
struct Motion {
    MotionLayer layer;
    Capture capture;
    RigOptions rig;
    QString clip;
    int frame = 0, wind = 20, damping = 52;
    bool physics = true, secondaryDynamics = false;
    int hairSwing = 75, clothSwing = 65, stiffness = 50;
    QMap<int, QMap<int, V>> keys;
    QMap<int, QMap<int, KeyTangents>> tangents;
    QString interpolation = "smooth";
    int frames = 0;
    bool preserveVolume = false;
    int dualQuaternion = 0;
    int anime = 0, silhouette = 70, anticipation = 55, overlap = 65;
    int inertia = 0, weightShift = 0, gazeStability = 0;
    CorrectiveAmounts correctives{};
    bool footLock = false, rootMotion = false;
    QMap<int, QMap<int, IKKey>> ik; // End joint -> frame -> scene-space goal
    bool operator==(const Motion &) const = default;
};
struct Scene {
    Anatomy anatomy;
    Motion motion;
    QMap<QString, Motion> clips; // Saved by name. The active one is refreshed when it leaves the screen
    QString clipName;            // Empty while the active clip has no name
    J celestial, materials, atlas;
    QList<Mesh> meshes;
    Selection selection;
    Camera cam;
    QMap<QString, Reference> refs;
    bool grid = true, axes = true, quad = false, guides = false, sym = false, edit = false;
    int divisions = 8;
    QString style = "solid";
    Mesh &active();
    void frame(bool selected = false);
    void append(Mesh);
    J stats() const;
};
struct SurfaceHit {
    int object = -1;
    V point, normal;
};
SurfaceHit trace(const Scene &, V origin, V ray, int skip = -1, const QList<int> &subset = {});
struct History {
    struct Item {
        Scene before, after;
        QString label;
    };
    QList<Item> items;
    int cursor = 0;
    void record(Scene before, Scene after, QString label);
    void step(Scene &, int);
};
J execute(Scene &, J);
Mesh primitive(QString);
QList<Mesh> loadModel(QString, bool &rig);
void exportModel(const Scene &, QString);
void save(const Scene &, QString, QImage);
Scene load(QString);
// Both read the names inside the file, not the scene.
bool hasCharacter(const QString &path);
struct Dress {
    bool outfit = false, hair = false;
};
Dress dressOf(const QString &path);
} // namespace deylam
