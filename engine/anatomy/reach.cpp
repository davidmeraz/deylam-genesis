#include "anatomy/reach.h"
#include "anatomy/anatomy.h"
#include "animation/motion.h"
#include <QPainter>
#include <cmath>
namespace deylam {
namespace {
// Shoulder, elbow and wrist, or hips, knees and ankles.
QList<int> jointsOf(const Reach &r) {
    if (r.legs)
        return {ThighL, KneeL, FootL, ThighR, KneeR, FootR};
    const int arm = r.left ? ArmL : ArmR;
    return {arm, arm + 1, arm + 2};
}
float lengthOf(const Rig &rig, const Reach &r) {
    const auto j = jointsOf(r);
    return (rig[j[0]] - rig[j[1]]).length() + (rig[j[1]] - rig[j[2]]).length();
}
Pose drawnPose(const Scene &s, const Rig &rig) {
    const int test = drawnArms(s);
    return test ? armTestPose(rig, test) : Pose{};
}
int median(QList<int> &values) {
    auto middle = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}
// A drawing from above or below has no floor to stand on. Match the centre line
// of its arm with the one of the body, between the shoulder and the wrist.
void settleDepth(Reference &r, const Scene &study, const Rig &rig, const Pose &pose, const Reach &reach,
                 bool below, bool detail) {
    const auto joints = jointsOf(reach);
    const float a = pose.skin[joints[0]].map(rig[joints[0]]).x();
    const float b = pose.skin[joints[2]].map(rig[joints[2]]).x();
    const float low = std::min(a, b) + .2f * std::abs(b - a), high = std::max(a, b);
    constexpr int bins = 32;
    std::array<float, bins> front, back;
    front.fill(-1e9f);
    back.fill(1e9f);
    const auto &mesh = study.meshes.first();
    const auto mat = mesh.transform.matrix();
    const auto skin = bindSkin(rig, mesh);
    const float armpit = pose.skin[joints[0]].map(rig[joints[0]]).y() - .3f * lengthOf(rig, reach);
    for (int i = 0; i < mesh.points.size(); ++i) {
        const V p = SkinPoint{mat.map(mesh.points[i]), skin[i]}.position(pose);
        if (p.x() <= low || p.x() >= high || p.y() < armpit)
            continue;
        const int k = std::min(bins - 1, int(bins * (p.x() - low) / (high - low)));
        front[k] = std::max(front[k], p.z());
        back[k] = std::min(back[k], p.z());
    }
    QList<int> model, drawn;
    for (int k = 0; k < bins; ++k)
        if (front[k] >= back[k])
            model << qRound(5e4f * (front[k] + back[k]));
    QImage mask;
    figureMask(r.image, mask, detail);
    const float unit = r.height * r.scale / mask.height();
    const float left = r.anchor.x() + (r.x - .5f * mask.width() / mask.height()) * r.height * r.scale;
    const float top = (below ? r.anchor.z() : -r.anchor.z()) + (.5f - r.y) * r.height * r.scale;
    for (int x = std::max(0, qCeil((low - left) / unit)); x < std::min<int>(mask.width(), (high - left) / unit);
         ++x) {
        int first = 0, last = mask.height() - 1;
        while (first <= last && !mask.constScanLine(first)[x])
            ++first;
        while (last >= first && !mask.constScanLine(last)[x])
            --last;
        if (first <= last)
            drawn << qRound(1e5f * (top - .5f * (first + last + 1) * unit));
    }
    if (model.empty() || drawn.empty())
        return;
    const float shift = 1e-5f * ((below ? 1 : -1) * median(model) - median(drawn));
    r.anchor += V(0, 0, below ? shift : -shift);
}
Reference mirrored(Reference r) {
    r.image = r.image.flipped(Qt::Horizontal);
    r.anchor.setX(-r.anchor.x());
    r.x = -r.x;
    return r;
}
// Rectangle of a drawing in the plane of a view, in scene units with the vertical upwards.
QRectF spread(const Reference &r, const ReachFrame &f) {
    const V at = f.orientation.conjugated().rotatedVector(r.anchor - f.center);
    const double h = r.height * r.scale, w = h * r.image.width() / r.image.height();
    return {at.x() + r.x * h - w / 2, at.y() - r.y * h - h / 2, w, h};
}
struct Sampled {
    QImage mask;
    QRectF area;
    // The point is in scene units on the plane of the view.
    bool at(QPointF p, double scale = 1, QPointF shift = {}) const {
        p = (p - shift) / scale;
        const int x = std::floor((p.x() - area.x()) / area.width() * mask.width());
        const int y = std::floor((area.y() + area.height() - p.y()) / area.height() * mask.height());
        return x >= 0 && y >= 0 && x < mask.width() && y < mask.height() && mask.constScanLine(y)[x];
    }
};
} // namespace

std::array<ReachFrame, 5> reachFrames(const Rig &rig, const Reach &reach, const Pose &pose) {
    const float pad = (reach.legs ? .16f : .25f) * lengthOf(rig, reach);
    const float turn = reach.legs || reach.left ? 1 : -1;
    const std::array<QQuaternion, 5> looks{
        QQuaternion(), QQuaternion::fromEulerAngles(0, 180, 0),
        reach.legs ? QQuaternion::fromEulerAngles(0, 90, 0) : QQuaternion::fromEulerAngles(-90, 0, 0),
        reach.legs ? QQuaternion::fromEulerAngles(0, -90, 0) : QQuaternion::fromEulerAngles(90, 0, 0),
        reach.legs ? QQuaternion::fromEulerAngles(0, 45, 0) : QQuaternion::fromEulerAngles(-25, -35 * turn, 0)};
    std::array<ReachFrame, 5> frames;
    for (int i = 0; i < int(frames.size()); ++i) {
        V low(1e9f, 1e9f, 1e9f), high = -low;
        for (int j : jointsOf(reach)) {
            const V p = looks[i].conjugated().rotatedVector(pose.skin[j].map(rig[j]));
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], p[k] - pad);
                high[k] = std::max(high[k], p[k] + pad);
            }
        }
        if (reach.legs) // The waist, above the hip joints
            high.setY(high.y() + .13f * lengthOf(rig, reach));
        const V size = high - low;
        auto &f = frames[i];
        f.center = looks[i].rotatedVector(.5f * (low + high));
        f.orientation = looks[i];
        // The viewport is wider than tall, so the width can go past its square.
        f.span = std::max(size.y(), .88f * size.x());
        // The proportions of the pictures that image models return, 3:2 and 2:3.
        const float ratio = reach.legs ? 2.f / 3 : 1.5f;
        const float height = std::max(size.y(), size.x() / ratio);
        f.size = QSizeF(height * ratio, height);
    }
    return frames;
}

int drawnArms(const Scene &s) {
    const int level = armTests.indexOf("horizontal");
    const auto front = s.refs.value(bodyReferencePrefix(s) + "front").image;
    if (front.isNull())
        return level;
    try {
        const auto box = silhouette(front).bounds;
        // The rule of compareViews for drawings in T.
        return box.width() > .87 * box.height() ? level : 0;
    } catch (const std::exception &) {
        return level;
    }
}

std::array<Reference, 4> reachDrawings(const Scene &study, const Reach &reach, bool details) {
    std::array<Reference, 4> out;
    const auto prefix = bodyReferencePrefix(study);
    Rig rig;
    Pose pose;
    for (int i = 0; i < 4; ++i) {
        const auto &view = reach.views()[i];
        const auto key = reach.name() + '_' + view;
        const bool detail = details && study.refs.contains(key);
        auto &r = out[i];
        r = study.refs.value(detail ? key : prefix + view);
        if (r.image.isNull())
            continue;
        if (r.anchor.isNull()) {
            // Projects before the turnaround keep these drawings centred on the body.
            r.height = study.anatomy.params["height"].toDouble() * .0108f;
            r.anchor = {0, r.height / 2.16f, 0};
        }
        if (detail && !reach.legs && !reach.left)
            r = mirrored(r);
        if (!reach.legs && i >= 2) {
            if (!pose.skin.size() || rig[ArmL].isNull()) {
                rig = skeleton(study);
                pose = drawnPose(study, rig);
            }
            settleDepth(r, study, rig, pose, reach, i == 3, detail);
        }
    }
    return out;
}

QImage reachCrop(const Reference &r, const ReachFrame &f, int width) {
    require(!r.image.isNull(), "Falta el dibujo de esta vista");
    const double zoom = width / f.size.width();
    QImage out(width, qRound(f.size.height() * zoom), QImage::Format_RGB32);
    out.fill(r.image.pixelColor(0, 0));
    const auto area = spread(r, f);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF((area.x() + f.size.width() / 2) * zoom,
                       (f.size.height() / 2 - area.y() - area.height()) * zoom, area.width() * zoom,
                       area.height() * zoom),
                r.image);
    return out;
}

ReachFit fitDetail(const Scene &s, const Reach &reach, int view, const QImage &image) {
    const auto study = bodyStudy(s);
    const auto rig = skeleton(study);
    const auto pose = drawnPose(study, rig);
    const auto frame = reachFrames(rig, reach, pose)[view];
    const auto body = reachDrawings(study, reach, false)[view];
    require(!body.image.isNull(), "Carga antes el dibujo de cuerpo completo de esta vista");
    Sampled target, drawn;
    // Read both pictures at the same size, or the soft edge of the small one would count as a difference.
    figureMask(reachCrop(body, frame, reach.legs ? 683 : 1024), target.mask, true);
    target.area = {-frame.size.width() / 2, -frame.size.height() / 2, frame.size.width(), frame.size.height()};
    ReachFit fit;
    fit.plate.image = image;
    fit.plate.opacity = .5f;
    fit.plate.height = frame.size.height();
    fit.plate.anchor = frame.center;
    const auto ink = figureMask(image, drawn.mask, true);
    drawn.area = spread(fit.plate, frame);

    // The hand and the trunk help to place the picture, or its length would be
    // loose. The match only counts the limb.
    const ReachBands bands(rig, pose, reach, frame);
    QList<QPointF> limb, window;
    QRectF box;
    const double step = std::max(frame.size.width(), frame.size.height()) / 260;
    for (double y = -frame.size.height() / 2; y < frame.size.height() / 2; y += step)
        for (double x = -frame.size.width() / 2; x < frame.size.width() / 2; x += step) {
            window << QPointF(x, y);
            if (bands.at({x, y}) >= 0)
                limb << QPointF(x, y);
            if (target.at({x, y}))
                box |= QRectF(x, y, step, step);
        }
    auto agreement = [&](const QList<QPointF> &points, double scale, QPointF shift) {
        int both = 0, any = 0;
        for (const auto &p : points) {
            const bool a = target.at(p), b = drawn.at(p, scale, shift);
            both += a && b;
            any += a || b;
        }
        return any ? double(both) / any : 0;
    };
    // Start from the full rectangle and from the ink alone, in case the margins differ.
    const double pixel = drawn.area.height() / drawn.mask.height();
    const QRectF traced(drawn.area.x() + ink.x() * pixel,
                        drawn.area.y() + drawn.area.height() - (ink.y() + ink.height()) * pixel,
                        ink.width() * pixel, ink.height() * pixel);
    const double wide = reach.legs ? box.height() / traced.height() : box.width() / traced.width();
    const QPointF middle = box.center();
    double best = -1, scale = 1;
    QPointF shift;
    for (const auto &[from, move] : {std::pair{1., QPointF()}, {wide, box.center() - traced.center() * wide}}) {
        double s = from, score = agreement(window, s, move);
        QPointF at = move;
        for (double size = .08; size > .002; size /= 2)
            for (bool better = true; better;) {
                better = false;
                const double travel = size * frame.size.height();
                for (const auto &[ds, dx, dy] :
                     {std::tuple{size, 0., 0.}, {-size, 0., 0.}, {0., 1., 0.}, {0., -1., 0.}, {0., 0., 1.}, {0., 0., -1.}}) {
                    const double next = s * (1 + ds);
                    // Grow around the limb, or every change of size would also move it.
                    const QPointF there = middle - (middle - at) * (next / s) + travel * QPointF(dx, dy);
                    if (next < .3 || next > 3)
                        continue;
                    if (const double value = agreement(window, next, there); value > score + 1e-6) {
                        score = value;
                        s = next;
                        at = there;
                        better = true;
                    }
                }
            }
        if (score > best) {
            best = score;
            scale = s;
            shift = at;
        }
    }
    fit.match = qRound(1000 * agreement(limb, scale, shift)) / 10.;
    fit.scale = scale;
    fit.shift = V(shift.x(), shift.y(), 0);
    fit.plate.height = frame.size.height() * scale;
    fit.plate.anchor = frame.center + frame.orientation.rotatedVector(fit.shift);
    return fit;
}

ReachBands::ReachBands(const Rig &rig, const Pose &pose, const Reach &reach, const ReachFrame &f)
    : legs(reach.legs), length(lengthOf(rig, reach)) {
    for (int j : jointsOf(reach)) {
        const V p = f.orientation.conjugated().rotatedVector(pose.skin[j].map(rig[j]) - f.center);
        joints << QPointF(p.x(), p.y());
    }
}
int ReachBands::at(QPointF p) const {
    if (legs) {
        const double hip = .5 * (joints[0].y() + joints[3].y()), knee = .5 * (joints[1].y() + joints[4].y()),
                     ankle = .5 * (joints[2].y() + joints[5].y());
        const double edges[]{hip + .25 * length, hip - .10 * length, knee + .08 * length,
                             knee - .08 * length, ankle + .10 * length, ankle};
        for (int i = 0; i < 5; ++i)
            if (p.y() <= edges[i] && p.y() > edges[i + 1])
                return i;
        return -1;
    }
    const QPointF a = joints[0], b = joints[1], c = joints[2];
    const bool fore = QPointF::dotProduct(p - b, c - a) > 0;
    const QPointF from = fore ? b : a, along = fore ? c - b : b - a;
    const double size = QPointF::dotProduct(along, along);
    if (size < 1e-9)
        return -1;
    // The two halves meet at the elbow even when they are not in line.
    double t = QPointF::dotProduct(p - from, along) / size;
    const QPointF away = p - from - t * along;
    if (fore ? t > 1 : t < 0)
        return -1;
    t = std::clamp(t, 0., 1.);
    if (std::hypot(away.x(), away.y()) > .18 * length)
        return -1;
    const double at = t + fore;
    return at < .28 ? 0 : at < .80 ? 1 : at < 1.20 ? 2 : at < 1.78 ? 3 : 4;
}

J reachCommand(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    const Reach reach{cmd.startsWith("legs."), true};
    require(cmd.endsWith(".detail") || cmd.endsWith(".guide"), "Comando desconocido");
    const int view = reach.views().indexOf(j["view"].toString());
    require(view >= 0 && view < 4, "Elige una vista con dibujo: " + reach.views().first(4).join(", "));
    if (cmd.endsWith(".guide")) {
        require(motionReady(s), "Se necesita un cuerpo nativo vinculado");
        const int width = j.value("width").toInt(reach.legs ? 1024 : 1536);
        require(width >= 256 && width <= 4096, "Ancho entre 256 y 4096");
        const auto path = j["path"].toString();
        require(path.endsWith(".png", Qt::CaseInsensitive), "Usa .png");
        const auto study = bodyStudy(s);
        const auto rig = skeleton(study);
        const auto frame = reachFrames(rig, reach, drawnPose(study, rig))[view];
        const auto image = reachCrop(reachDrawings(study, reach, false)[view], frame, width);
        require(image.save(path), "No se pudo guardar el recorte");
        return {{"view", reach.views()[view]}, {"width", image.width()}, {"height", image.height()}};
    }
    const auto key = reach.name() + '_' + reach.views()[view];
    if (j["remove"].toBool()) {
        require(s.refs.remove(key), "Esta vista no tiene una lámina de detalle");
        return {{"view", reach.views()[view]}, {"removed", true}};
    }
    require(j["path"].isString(), "Indica la imagen en path");
    require(motionReady(s), "Se necesita un cuerpo nativo vinculado");
    const auto fit = fitDetail(s, reach, view, readPlate(j["path"].toString()));
    require(fit.match >= detailMatch,
            QString("La lámina no conserva las proporciones del cuerpo. Coincide un %1 % y se pide un %2 %")
                .arg(fit.match, 0, 'f', 1)
                .arg(detailMatch, 0, 'f', 0));
    s.refs[key] = fit.plate;
    return {{"view", reach.views()[view]},
            {"match", fit.match},
            {"scale", qRound(1000 * fit.scale) / 1000.},
            {"shiftMm", A{qRound(1000 * fit.shift.x()), qRound(1000 * fit.shift.y())}}};
}
} // namespace deylam
