#include "feet.h"
namespace deylam {
HandFrame footFrame(const Rig &rig, bool left, int view, const Pose &pose) {
    require(view >= 0 && view < footViews.size(), "Vista de pie desconocida");
    // The toes point up in both broad views. Keep the heel and toes at the
    // same scale in the two profiles, even during a temporary ankle test.
    int joint = left ? FootL : FootR;
    float unit = (rig[Chest].y() - rig[Spine].y()) / 200;
    V up(0, 1, 0), forward(0, 0, 1), medial(left ? -1 : 1, 0, 0);
    V dir = std::array{up, -up, medial, -medial}[view];
    const auto &motion = pose.skin[joint];
    return {motion.map(rig[joint] + V(0, -19, 55) * unit),
            QQuaternion::fromDirection(motion.mapVector(dir), motion.mapVector(view < 2 ? forward : up)),
            335 * unit};
}
// Match heel-to-tip length without stretching the silhouette across the foot.
// Reference offsets are fractions of the scaled image height.
Reference alignFoot(const Mesh &m, int level, bool left, const HandFrame &frame, const QImage &plate,
                    int view) {
    Reference ref{plate};
    if (plate.isNull())
        return ref;
    QRect ink;
    for (int y = 0; y < plate.height(); ++y) {
        int a = plate.width(), b = -1;
        for (int x = 0; x < plate.width(); ++x)
            if (qAlpha(plate.pixel(x, y)) >= 128) {
                a = std::min(a, x);
                b = x;
            }
        if (b >= a)
            ink |= QRect(a, y, b - a + 1, 1);
    }
    if (ink.isEmpty())
        return ref;
    auto mask = footMask(m, level, "feet", left, false);
    auto mat = m.transform.matrix();
    QRectF bounds;
    for (int i = 0; i < m.points.size(); i++) {
        if (!mask[i])
            continue;
        auto local = frame.orientation.conjugated().rotatedVector(mat.map(m.points[i]) - frame.center) /
                     frame.span;
        bounds |= QRectF(local.x(), -local.y(), .00001, .00001);
    }
    if (bounds.isEmpty())
        return ref;
    double ratio = view < 2 ? bounds.height() / ink.height() : bounds.width() / ink.width();
    ref.scale = std::clamp(ratio * plate.height(), .20, 1.60);
    QPointF center = QRectF(ink).center() - QPointF(plate.width() * .5, plate.height() * .5);
    auto offset = bounds.center() / ref.scale - center / plate.height();
    ref.x = std::clamp(offset.x(), -.35, .35);
    ref.y = std::clamp(offset.y(), -.35, .35);
    return ref;
}
} // namespace deylam
