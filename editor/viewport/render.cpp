#include <QPainterPath>
#include <QtConcurrentMap>
#include <optional>
#include "anatomy/volume.h"
#include "references/cutout.h"
#include "animation/motion.h"
#include "wardrobe/wardrobe.h"
#include "wardrobe/drapery.h"
#include "anatomy/osteology.h"
#include "ui/strainlabels.h"
#include "rig/footprobe.h"
#include "rig/footrig.h"
#include "animation/locomotion.h"
#include <numbers>
#include "references/intelligence.h"
#include "appearance/celestial.h"
#include "appearance/identity.h"
#include "appearance/strands.h"
#include "ui/haircontact.h"
#include "viewport/view.h"
#include "anatomy/anatomy.h"
#include "anatomy/polish.h"
#include "ui/theme.h"
#include "modeling/topology.h"
#include <QPainter>
#include <QGuiApplication>
#include <QFile>
namespace deylam {
// The ruler is anchored to the master, not to the viewport or reference image.
static void bodyGuides(QPainter &p, const Pane &pane, const Anatomy &a, int inset) {
    if (pane.side == "top" || pane.side == "orbit" || pane.vp(3, 3) != 1)
        return;
    auto rect = pane.rect;
    auto height = a.params["height"].toDouble();
    auto heads = a.params["heads"].toDouble();
    auto legs = a.params["legs"].toDouble();
    auto projected = pane.vp.map(a.origin);
    double floor = rect.top() + (1 - projected.y()) * rect.height() * .5;
    double span = height * .01 / pane.pixel;
    int left = rect.left() + 28 + inset, right = rect.right() - 26;
    if (span < 1 || span > 1e6)
        return;
    p.save();
    for (int i = 0; i < heads - .001; i++) {
        double y = floor - span + i * span / heads;
        if (y < rect.top() + 40 || y > rect.bottom() - 8)
            continue;
        p.setPen(QPen(QColor(222, 196, 140, 80), 1, Qt::DashLine));
        p.drawLine(QPointF(left, y), QPointF(right, y));
        p.setPen(QColor("#cbbd94"));
        p.drawText(QPointF(left - 17, y + 4), QString::number(i));
    }
    double y = floor - span * legs * .01;
    p.setPen(QPen(QColor(114, 231, 198, 155), 1));
    p.drawLine(QPointF(left, y), QPointF(right, y));
    p.drawLine(QPointF(left, floor), QPointF(right, floor));
    p.drawLine(QPointF(right, floor), QPointF(right, floor - span));
    p.setPen(QColor("#8ce8d1"));
    p.drawText(QPointF(right - 66, y - 7), QString::number(height * legs * .01, 'f', 1) + " cm");
    p.drawText(QPointF(right - 66, std::max(double(rect.top() + 25), floor - span - 7)),
               QString::number(height, 'f', 1) + " cm");
    p.restore();
}
struct Vertex {
    V p, n, c;
    float fiber = 0;
    QVector4D finish;
    Skin skin;
    QVector4D anatomy; // normalized rest position and signed curvature
};
struct Push {
    float vp[16];
    int width, mode;
    float dx, dy;
    float sun[4], style[4];
    uint32_t shade, ink, background, light;
};
static_assert(sizeof(Push) == 128);
static Push lightState(const Scene &s) {
    auto p = lighting(s);
    auto number = [&](QString key) { return float(p[key].toInt()); };
    auto color = [&](QString key) {
        QColor c(p[key].toString());
        return uint32_t(c.red() | (c.green() << 8) | (c.blue() << 16));
    };
    float a = qDegreesToRadians(number("azimuth")), b = qDegreesToRadians(number("elevation"));
    Push push{};
    push.sun[0] = std::sin(a) * std::cos(b);
    push.sun[1] = std::sin(b);
    push.sun[2] = std::cos(a) * std::cos(b);
    push.sun[3] = number("threshold") * .01f;
    push.style[0] = number("softness") * .01f;
    push.style[1] = number("shadow") * .01f;
    push.style[2] = number("rim") * .01f;
    push.style[3] = number("gloss") * .01f;
    push.shade = color("shade");
    push.ink = color("ink") | (uint32_t(number("width")) << 24);
    push.background = color("background");
    push.light = color("light") | (uint32_t(number("hairInk")) << 24);
    return push;
}
static void check(VkResult r) {
    if (r)
        qFatal("Vulkan error %d", r);
}
struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void *ptr{};
    size_t capacity{};
    void free(VkDevice d) {
        if (handle) {
            if (ptr)
                vkUnmapMemory(d, memory);
            vkDestroyBuffer(d, handle, nullptr);
            vkFreeMemory(d, memory, nullptr);
            *this = {};
        }
    }
    void allocate(View *w, size_t size, bool local) {
        auto d = w->device();
        if (capacity < size) {
            free(d);
            capacity = size;
            VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
            b.size = size;
            b.usage = local ? VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                                  VK_BUFFER_USAGE_INDEX_BUFFER_BIT
                            : VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            check(vkCreateBuffer(d, &b, nullptr, &handle));
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(d, handle, &req);
            VkPhysicalDeviceMemoryProperties mem;
            vkGetPhysicalDeviceMemoryProperties(w->physicalDevice(), &mem);
            VkMemoryPropertyFlags flags =
                local ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
                      : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            unsigned i = 0;
            for (; i < mem.memoryTypeCount; i++)
                if ((req.memoryTypeBits & (1u << i)) &&
                    (mem.memoryTypes[i].propertyFlags & flags) == flags)
                    break;
            if (i == mem.memoryTypeCount)
                qFatal("Vulkan buffer memory type unavailable");
            VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            a.allocationSize = req.size;
            a.memoryTypeIndex = i;
            check(vkAllocateMemory(d, &a, nullptr, &memory));
            check(vkBindBufferMemory(d, handle, memory, 0));
            if (!local)
                check(vkMapMemory(d, memory, 0, size, 0, &ptr));
        }
    }
    void upload(View *w, const void *data, size_t size) {
        allocate(w, size, false);
        memcpy(ptr, data, size);
    }
};
struct Frame {
    Buffer geometry, staging, hud, palette, ink;
    VkDescriptorSet set{};
    int geom = 0, revision = 0;
};
struct Renderer : QVulkanWindowRenderer {
    View *w;
    VkDevice d;
    VkPipelineLayout layout;
    VkDescriptorSetLayout desc;
    VkDescriptorPool pool;
    static constexpr int backFaces = 4, depthOnly = 5, surfaceBlend = 6, additive = 7, translucent = 8;
    VkPipeline pipes[9]{};
    int elixirCount = 0, glassCount = 0, essenceCount = 0, auraCount = 0;
    int hairStart = 0;
    struct StagePart {
        QString name;
        int base, count;
    };
    QList<StagePart> stageParts;
    int floorStart = -1, posed = 0, content = 0;
    Frame frames[3];
    QList<Vertex> vertices;
    QList<uint32_t> indices;
    int boneStart = 0, boneCount = 0;
    int lineStart = 0;
    int profileCounts[2]{}, capCount = 0;
    int helpers = 0, gridCount = 0, counts[3]{}, built = 0, painted = 0;
    QImage overlay;
    Rig rig;
    QList<Pose> clip;
    Pose displayedPose;
    StrainProbe strain;
    FootProbe footProbe;
    Footprints footprints;
    bool measuring() const {
        return w->motionMode && w->showStrain && !clip.empty() &&
               !(w->inspectRig() && (w->weightMap || !w->skinOpacity));
    }
    QString lineMode() const {
        if (w->headNeck.active && w->jawMap)
            return "solid";
        if (w->topologyMode || w->scene.edit || w->scene.style == "wire" ||
            (w->bodyMode && (w->reliefMap || w->curvatureMap)))
            return "auto";
        return w->scene.celestial.value("lineMode").toString("auto");
    }
    void uploadInk(Frame &f) {
        // One small, host-coherent block per frame. The camera, pose and brush
        // can change without rebuilding the mesh or growing the push constants.
        struct Lines {
            float tint[4], controls[4], regions[8], proportions[4], jawStyle[4], cloth[4], braid[4],
                points[maxInkPoints][4];
        } data{};
        if (celestial() && !w->scene.anatomy.outfit.empty()) {
            const auto style = lighting(w->scene);
            const QColor shade(style["clothShade"].toString());
            const float depth = style["shadow"].toInt() * .01f;
            const float rgb[]{float(shade.redF()), float(shade.greenF()), float(shade.blueF())};
            for (int k = 0; k < 3; ++k)
                data.cloth[k] = 1 - depth * (1 - rgb[k]);
            data.cloth[3] = style["clothFolds"].toInt() * .01f;
            const auto gold = std::ranges::find(w->scene.meshes, "Wear.Braid", &Mesh::name);
            if (gold != w->scene.meshes.end()) {
                const auto color = surface(w->scene, *gold).color;
                data.braid[0] = color.redF();
                data.braid[1] = color.greenF();
                data.braid[2] = color.blueF();
                data.braid[3] = 1;
            }
        }
        auto mode = lineMode();
        if (mode == "anatomy" || mode == "anime") {
            const auto &s = w->scene;
            const auto &p = s.celestial;
            auto percent = [&](QString key) { return p[key].toInt() * .01f; };
            QColor c(p["lineColor"].toString());
            data.tint[0] = c.redF();
            data.tint[1] = c.greenF();
            data.tint[2] = c.blueF();
            data.tint[3] = percent("lineOpacity");
            data.controls[0] = p["lineWidth"].toInt() * .1f * w->devicePixelRatio();
            data.controls[1] = percent("lineSensitivity");
            data.controls[2] = percent("lineFade");
            data.controls[3] = percent("lineAngle");
            for (int i = 0; i < lineRegions.size(); ++i)
                data.regions[i] = percent(lineRegions.at(i));
            data.proportions[0] = s.anatomy.params["heads"].toDouble(8) / 8.;
            data.proportions[1] = s.anatomy.params["legs"].toDouble(50) * 18;
            int n = 0;
            for (auto path : p["lineStrokes"].toArray()) {
                bool first = true;
                for (auto pt : path.toArray()) {
                    if (n >= maxInkPoints)
                        break;
                    auto xyz = pt.toArray();
                    for (int k = 0; k < 3; ++k)
                        data.points[n][k] = xyz[k].toDouble();
                    data.points[n++][3] = first ? 0 : 1;
                    first = false;
                }
            }
            data.proportions[2] = n;
            data.proportions[3] = percent("lineSoftness");
            data.jawStyle[0] =
                w->jawShadowPreview >= 0 ? w->jawShadowPreview * .01f : percent("jawShadow");
        }
        bool init = !f.ink.handle;
        f.ink.upload(w, &data, sizeof(data));
        if (init) {
            VkDescriptorBufferInfo info{f.ink.handle, 0, sizeof(data)};
            VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            wr.dstSet = f.set;
            wr.dstBinding = 2;
            wr.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            wr.descriptorCount = 1;
            wr.pBufferInfo = &info;
            vkUpdateDescriptorSets(d, 1, &wr, 0, nullptr);
        }
    }
    void uploadPose(Frame &f) {
        // std430: vec4 options, three corrective vec4s, then mat4 and two xyzw quaternions per joint.
        constexpr int header = 4 + 3 * 4;
        std::array<float, header + 24 * maxPalette> data{};
        if (!clip.empty()) {
            if (w->motionMode && w->posePreview)
                displayedPose = *w->posePreview;
            else if (w->atelierMode && clip.size() > 1) {
                const float time = std::fmod(w->fittingFrame, float(clip.size()));
                displayedPose = playbackPose(rig, clip, int(time), time - int(time));
            } else
                displayedPose = playbackPose(rig, clip, clip.size() == 1 ? 0 : w->scene.motion.frame,
                                             w->motionMode ? w->motionFraction : 0);
            data[0] = displayedPose.dualMix;
            static_assert(shapeCount <= header - 4);
            std::copy_n(displayedPose.shapeWeights.begin(), shapeCount, data.data() + 4);
            for (int i = 0; i < maxPalette; i++) {
                float *joint = data.data() + header + 24 * i;
                memcpy(joint, displayedPose.skin[i].constData(), 64);
                if (displayedPose.dualMix) {
                    auto store = [](float *out, QQuaternion q) {
                        out[0] = q.x();
                        out[1] = q.y();
                        out[2] = q.z();
                        out[3] = q.scalar();
                    };
                    store(joint + 16, displayedPose.dual[i].real);
                    store(joint + 20, displayedPose.dual[i].dual);
                }
            }
        }
        bool init = !f.palette.handle;
        f.palette.upload(w, data.data(), sizeof(data));
        if (init) {
            VkDescriptorBufferInfo info{f.palette.handle, 0, sizeof(data)};
            VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            wr.dstSet = f.set;
            wr.dstBinding = 1;
            wr.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            wr.descriptorCount = 1;
            wr.pBufferInfo = &info;
            vkUpdateDescriptorSets(d, 1, &wr, 0, nullptr);
        }
    }
    void paintSection(QPainter &p, const Pane &pane, const std::array<FootReading, 2> &readings) {
        if (pane.rect.width() < 355 || pane.rect.height() < 310)
            return;
        int side = w->footSectionSide, index = w->footSectionIndex;
        const auto &reading = readings[side];
        const auto &pivot = reading.joints[index];
        int outside = readings[0].outside() + readings[1].outside();
        bool fitted = rig.toeFit && rig.toeFit->fitted[side];
        const QColor white("#f2effc"), muted("#b9c1d6"), good("#69e5ca"), bad("#ff8380"),
            gold("#ffd47d");
        p.save();
        p.translate(pane.rect.right() - 338, pane.rect.top() + 16);
        p.setBrush(QColor(20, 26, 43, 241));
        p.setPen(QColor("#46527a"));
        p.drawRoundedRect(QRectF(0, 0, 320, 274), 9, 9);
        auto label = [&](int x, int y, int width, QString text, QColor color,
                         int align = Qt::AlignLeft) {
            p.setPen(color);
            p.drawText(QRect(x, y, width, 21), align | Qt::AlignVCenter, text);
        };
        label(14, 9, 170, side ? "Pie derecho" : "Pie izquierdo", white);
        label(140, 9, 166,
              fitted       ? "Ajustado"
              : rig.toeFit ? "Sin separar"
                           : "Base",
              fitted ? good : muted, Qt::AlignRight);
        label(14, 33, 132, boneNames[footJoint(side, index)], white);
        QString status = pivot.inside ? "Dentro" : "Fuera";
        if (pivot.lateralMm)
            status += QString(" · %1 mm").arg(QLocale().toString(*pivot.lateralMm, 'f', 2));
        label(124, 33, 182, status, pivot.inside ? good : bad, Qt::AlignRight);
        p.save();
        const QRectF box(14, 61, 292, 115);
        p.fillRect(box, QColor("#111420"));
        p.setClipRect(box, Qt::IntersectClip);
        p.translate(box.center());
        const float scale = index == 0 ? 1.36f : index < 3 ? 1.7f : 3.25f;
        p.scale(scale, scale);
        QPen line(QColor("#35384d"), 1);
        line.setCosmetic(true);
        p.setPen(line);
        p.drawLine(QLineF(-130, 0, 130, 0));
        p.drawLine(QLineF(0, -60, 0, 60));
        line.setColor(good);
        line.setWidthF(1.6);
        p.setPen(line);
        p.drawLines(reading.section);
        p.setBrush(pivot.inside ? gold : bad);
        line.setColor(QColor("#111420"));
        p.setPen(line);
        p.drawEllipse(QPointF(0, 0), 4.7 / scale, 4.7 / scale);
        p.restore();
        const QStringList names{"Talón", "Antepié", "Dedos"};
        for (int i = 0; i < 3; ++i) {
            auto height = reading.heightMm[i];
            bool contact = height && w->scene.motion.rig.ground && *height <= 1000 * contactBand;
            label(13 + 98 * i, 182, 98, names[i], muted, Qt::AlignHCenter);
            auto text =
                height ? QLocale().toString(std::abs(*height) < .05f ? 0.f : *height, 'f', 1) + " mm"
                       : "—";
            label(13 + 98 * i, 203, 98, text,
                  height && *height < -.5f ? bad
                  : contact                ? good
                                           : white,
                  Qt::AlignHCenter);
        }
        label(14, 239, 292, QString("Pivotes fuera en ambos pies · %1 / 34").arg(outside),
              outside ? bad : good);
        p.restore();
    }
    void joints(QPainter &p, const Pane &pane) {
        if (clip.empty() || !w->showBones || w->bodyMode)
            return;
        const auto &pose = displayedPose;
        auto screen = [&](V point) {
            auto a = pane.vp.map(point);
            return QPointF(pane.rect.center().x() + a.x() * pane.rect.width() / 2,
                           pane.rect.center().y() - a.y() * pane.rect.height() / 2);
        };
        auto project = [&](int i) { return screen(pose.skin[i].map(rig[i])); };
        if (w->inspectRig()) {
            const int j = w->selectedBone;
            p.save();
            p.setRenderHint(QPainter::Antialiasing);
            if (w->scene.motion.rig.ground || w->scene.motion.rig.balance) {
                auto center = centerOfMass(rig,pose);
                auto foot = V(center.x(),0,center.z());
                p.setPen(QPen(QColor("#f5bf5d"),1.5,Qt::DashLine));
                p.drawLine(screen(center), screen(foot));
                p.setBrush(QColor("#f5bf5d"));
                p.drawEllipse(screen(center),5,5);
                p.setBrush(Qt::NoBrush);
                for (auto point : soleContacts(rig,pose)) {
                    p.setPen(QPen(QColor(point.y() < -.002f ? "#ff645b" :
                                         point.y() < .002f ? "#59e8b2" : "#93afff"),2));
                    p.drawEllipse(screen(point),6,6);
                }
            }
            if (w->scene.motion.rig.limits) {
                const auto range = jointRange(j);
                V spoke = V::crossProduct(range.axis, V(0, 0, 1)).normalized();
                if (spoke.isNull())
                    spoke = V(1, 0, 0);
                const auto parent = parentJoint[j] < 0 ? QMatrix4x4() : pose.skin[parentJoint[j]];
                QPolygonF arc;
                for (int i = 0; i <= 48; ++i) {
                    float angle = std::lerp(range.minimum, range.maximum, i / 48.f);
                    V dir = QQuaternion::fromAxisAndAngle(range.axis, angle).rotatedVector(spoke);
                    arc << screen(pose.skin[j].map(rig[j]) +
                                  parent.mapVector(dir) * (.063f * rig[Head].y()));
                }
                p.setPen(QPen(QColor("#f7bb58"), 2));
                p.drawPolyline(arc);
                p.drawLine(project(j), arc.first());
                p.drawLine(project(j), arc.last());
            }
            if (w->rigAxes) {
                const QColor colors[] = {"#ff686e", "#6defab", "#68b9ff"};
                for (int k = 0; k < 3; ++k) {
                    V delta;
                    delta[k] = .043f * rig[Head].y();
                    p.setPen(QPen(colors[k], 2.5));
                    p.drawLine(project(j), screen(pose.skin[j].map(rig[j] + delta)));
                }
            }
            for (int k = 0; k < JointCount; ++k) {
                p.setPen(QPen(QColor("#1c2440"), 1));
                p.setBrush(k == j ? QColor("#ffb646") : QColor("#87e6d3"));
                const float size = k == j ? 5 : k < FirstFinger ? 3 : 1.6f;
                p.drawEllipse(project(k), size, size);
            }
            p.restore();
            w->paintRig(p, pane, rig, pose);
            if (w->footSections) {
                std::array<FootReading, 2> readings;
                for (int side : {0, 1}) {
                    bool active = side == w->footSectionSide;
                    readings[side] = footProbe.read(rig, pose, side, active ? w->footSectionIndex : -1);
                    for (int i = 0; i < footPivots; ++i) {
                        const bool selected = active && i == w->footSectionIndex;
                        if (readings[side].joints[i].inside && !selected)
                            continue;
                        const auto pos = project(footJoint(side, i));
                        p.setPen(QPen(QColor("#141a2c"), 1.5));
                        p.setBrush(QColor(readings[side].joints[i].inside ? "#ffd47d" : "#ff504f"));
                        p.drawEllipse(pos, 5, 5);
                    }
                }
                paintSection(p, pane, readings);
            }
            return;
        }
        for (int d = 0; d < int(rig.tips.size()); ++d) {
            int distal = tipParent(d);
            auto tip = screen(pose.skin[distal].map(rig.tips[d]));
            QColor color = distal == w->selectedBone ? QColor("#ffcb59") : QColor("#66f4df");
            p.setPen(QPen(QColor("#16203c"), 4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(project(distal), tip);
            p.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(project(distal), tip);
            p.setBrush(color);
            p.drawEllipse(tip, 1.6, 1.6);
        }
        for (int pass = 0; pass < 2; pass++) {
            auto link = [&](int from, int to, bool active) {
                QColor color = active ? QColor("#ffcb59") : QColor("#66f4df");
                p.setPen(
                    QPen(pass ? color : QColor("#16203c"), pass ? 2 : 5, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(project(from), project(to));
            };
            for (int i = 1; i < JointCount; i++)
                link(parentJoint[i], i, i == w->selectedBone);
            // Close each plantar triangle without giving the forefoot a second parent.
            for (auto [heel, fore] : {std::pair{HeelL, ForefootL}, std::pair{HeelR, ForefootR}})
                link(heel, fore, w->selectedBone == heel || w->selectedBone == fore);
        }
        p.setPen(QPen(QColor("#16203c"), 1.5));
        for (int i = 0; i < JointCount; i++) {
            p.setBrush(i == w->selectedBone ? QColor("#ffcb59") : QColor("#e0ffff"));
            p.drawEllipse(project(i), 4, 4);
        }
        w->paintRig(p,pane,rig,pose);
    }
    QElapsedTimer orbTimer;
    float charge = 0;
    qint64 previousMs = 0;
    Renderer(View *v) : w(v) { orbTimer.start(); }
    // Thin braids and ink lines need several samples per pixel, or they break into dots.
    void preInitResources() override {
        const auto supported = w->supportedSampleCounts();
        for (int samples : {4, 2})
            if (supported.contains(samples)) {
                w->setSampleCount(samples);
                break;
            }
    }
    void initResources() override {
        d = w->device();
        VkDescriptorSetLayoutBinding binding[] = {
            {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT},
            {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT},
            {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT}};
        VkDescriptorSetLayoutCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        di.bindingCount = 3;
        di.pBindings = binding;
        check(vkCreateDescriptorSetLayout(d, &di, nullptr, &desc));
        VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 9};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pi.maxSets = 3;
        pi.poolSizeCount = 1;
        pi.pPoolSizes = &size;
        check(vkCreateDescriptorPool(d, &pi, nullptr, &pool));
        for (auto &f : frames) {
            VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            ai.descriptorPool = pool;
            ai.descriptorSetCount = 1;
            ai.pSetLayouts = &desc;
            check(vkAllocateDescriptorSets(d, &ai, &f.set));
        }
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                                  sizeof(Push)};
        VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        li.pPushConstantRanges = &range;
        li.pushConstantRangeCount = 1;
        li.setLayoutCount = 1;
        li.pSetLayouts = &desc;
        check(vkCreatePipelineLayout(d, &li, nullptr, &layout));
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (int i = 0; i < 2; i++) {
            QFile file(i ? ":/scene.frag.spv" : ":/scene.vert.spv");
            if (!file.open(QFile::ReadOnly))
                qFatal("Shader missing");
            auto bytes = file.readAll();
            VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
            mi.codeSize = bytes.size();
            mi.pCode = reinterpret_cast<const uint32_t *>(bytes.constData());
            auto &st = stages[i];
            st.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            st.stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
            st.pName = "main";
            check(vkCreateShaderModule(d, &mi, nullptr, &st.module));
        }
        VkVertexInputBindingDescription bb{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attrs[10];
        for (unsigned i = 0; i < 3; i++)
            attrs[i] = {i, 0, VK_FORMAT_R32G32B32_SFLOAT, i * 12};
        attrs[3] = {3, 0, VK_FORMAT_R32_SFLOAT, offsetof(Vertex, fiber)};
        VkPipelineVertexInputStateCreateInfo vi{
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vi.vertexBindingDescriptionCount = 1;
        vi.pVertexBindingDescriptions = &bb;
        attrs[4] = {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, finish)};
        attrs[5] = {5, 0, VK_FORMAT_R8G8B8A8_UINT, offsetof(Vertex, skin) + offsetof(Skin, joints)};
        attrs[6] = {6, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vertex, skin) + offsetof(Skin, weights)};
        attrs[7]={7,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,anatomy)};
        attrs[8] = {8, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, skin) + offsetof(Skin, shape)};
        attrs[9] = {9, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, skin) + offsetof(Skin, normalDelta)};
        vi.vertexAttributeDescriptionCount = std::size(attrs);
        vi.pVertexAttributeDescriptions = attrs;
        VkPipelineInputAssemblyStateCreateInfo ia{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo ms{
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = w->sampleCountFlagBits();
        VkPipelineDepthStencilStateCreateInfo ds{
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState attachment{};
        attachment.colorWriteMask = 15;
        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        // Keep the opaque scene alpha under the transparent HUD for PNG capture and resampling.
        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        VkPipelineColorBlendStateCreateInfo blend{
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = 1;
        blend.pAttachments = &attachment;
        VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
                                VK_DYNAMIC_STATE_BLEND_CONSTANTS};
        VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dy.dynamicStateCount = 2;
        dy.pDynamicStates = dyn;
        VkGraphicsPipelineCreateInfo g{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        g.layout = layout;
        g.stageCount = 2;
        g.pStages = stages;
        g.pVertexInputState = &vi;
        g.pInputAssemblyState = &ia;
        g.pViewportState = &vp;
        g.pRasterizationState = &rs;
        g.pMultisampleState = &ms;
        g.pDepthStencilState = &ds;
        g.pColorBlendState = &blend;
        g.pDynamicState = &dy;
        g.renderPass = w->defaultRenderPass();
        for (int i = 0; i < int(std::size(pipes)); i++) {
            rs.cullMode = i == backFaces ? VK_CULL_MODE_FRONT_BIT
                          : i == additive ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
            rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            ia.topology = i == 1   ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST
                          : i == 2 ? VK_PRIMITIVE_TOPOLOGY_POINT_LIST
                                   : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            ds.depthTestEnable = i != 3;
            const bool blendSurface = i == translucent || i == surfaceBlend;
            ds.depthWriteEnable = i != 3 && !blendSurface && i != additive;
            ds.depthCompareOp = blendSurface ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_LESS_OR_EQUAL;
            attachment.colorWriteMask = i == depthOnly ? 0 : 15;
            attachment.blendEnable = i == 3 || blendSurface || i == additive;
            if (i == additive)
                attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            if (i == translucent) {
                dy.dynamicStateCount = 3;
                attachment.srcColorBlendFactor = VK_BLEND_FACTOR_CONSTANT_ALPHA;
                attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
            }
            check(vkCreateGraphicsPipelines(d, {}, 1, &g, nullptr, &pipes[i]));
        }
        for (auto &st : stages)
            vkDestroyShaderModule(d, st.module, nullptr);
    }
    void initSwapChainResources() override { w->revision++; }
    void releaseResources() override {
        for (auto &f : frames) {
            f.geometry.free(d);
            f.staging.free(d);
            f.hud.free(d);
            f.palette.free(d);
            f.ink.free(d);
            f.geom = f.revision = 0;
        }
        for (auto p : pipes)
            vkDestroyPipeline(d, p, nullptr);
        vkDestroyPipelineLayout(d, layout, nullptr);
        vkDestroyDescriptorPool(d, pool, nullptr);
        vkDestroyDescriptorSetLayout(d, desc, nullptr);
    }
    // Sweep a shaft with flared ends or an ellipsoid along each rest-space axis.
    // A single rigid influence reuses the skin palette during playback.
    void addBone(const BoneShape &b) {
        constexpr int sides = 12;
        static_assert(shaftProfile.size() == 9);
        const V axis = b.end - b.start;
        const V n = axis.normalized();
        const V u = V::crossProduct(n, std::abs(n.x()) < .8f ? V(1,0,0) : V(0,1,0)).normalized();
        const V v = V::crossProduct(n, u);
        auto radius = [&](int k) {
            return b.radius * (b.rounded ? std::sqrt(std::max(0.f, 1.f - (k-4)*(k-4)/16.f)) : shaftProfile[k]);
        };
        for (int k = 0; k <= 8; ++k) {
            const uint32_t base = vertices.size();
            const V center = b.ringCenter(k);
            const int lo = std::max(0, k - 1), hi = std::min(8, k + 1);
            const V chord = b.ringCenter(hi) - b.ringCenter(lo);
            const float run = std::max(1.e-6f, V::dotProduct(chord, n));
            const float slope = (radius(hi) - radius(lo)) / run;
            for (int i = 0; i < sides; ++i) {
                float a = 2 * std::numbers::pi_v<float> * i / sides;
                V radial = u * std::cos(a) + v * std::sin(a);
                const float bend = V::dotProduct(chord, radial) / run;
                Vertex point{center + radius(k) * radial,
                             k == 0 ? -n : k == 8 ? n : (radial - (slope + bend) * n).normalized(),
                             V(.95f,.9f,.79f)};
                point.skin = Skin{{quint8(b.driver)}, {255}};
                vertices << point;
                if (k) {
                    uint32_t x = base+i, y = base+(i+1)%sides;
                    if (k > 1)
                        indices << x-sides << y-sides << x;
                    if (k < 8)
                        indices << x << y-sides << y;
                }
            }
        }
    }
    void paintStageRig(QPainter &p, const Pane &pane, const QList<V> &joints) const {
        p.save();
        QList<QPointF> screen;
        QPainterPath bones;
        for (int j = 0; j < joints.size(); ++j) {
            const auto q = pane.vp * QVector4D(joints[j], 1);
            const auto ndc = q.toVector3DAffine();
            screen << QPointF(pane.rect.center().x() + ndc.x() * pane.rect.width() * .5,
                              pane.rect.center().y() - ndc.y() * pane.rect.height() * .5);
            const int parent = parentJoint[j];
            if (parent >= 0 && q.w() > 0 && qAbs(ndc.z()) <= 1 && parent < j &&
                (pane.vp * QVector4D(joints[parent], 1)).w() > 0) {
                bones.moveTo(screen[parent]);
                bones.lineTo(screen[j]);
            }
        }
        p.setPen(QPen(QColor(9, 19, 35, 205), 4, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(bones);
        p.setPen(QPen(QColor("#63e5fc"), 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(bones);
        p.setPen(QPen(QColor("#12324b"), 1.3));
        p.setBrush(QColor("#e1fbff"));
        for (int j = 0; j < HairTip; ++j) {
            const auto q = pane.vp * QVector4D(joints[j], 1);
            if (q.w() > qAbs(q.z()))
                p.drawEllipse(screen[j], 3, 3);
        }
        p.restore();
    }

    // The receiver belongs only to the viewport. Project posed vertices onto
    // a small density map, soften it, then shade a matte floor at world Y=0.
    static constexpr int floorSide = 193;
    void studioFloor() {
        constexpr int n = floorSide;
        floorStart = vertices.size();
        vertices.resize(floorStart + n * n);
        shadeFloor();
        for (int z = 1; z < n; ++z)
            for (int x = 1; x < n; ++x) {
                const uint32_t k = floorStart + z * n + x;
                indices << k - n - 1 << k - 1 << k << k - n - 1 << k << k - n;
            }
    }
    void shadeFloor() {
        constexpr int n = floorSide, mid = n / 2;
        const auto *posed = vertices.constData();
        // Assets left behind must not stretch a floor that follows a character.
        const V center = w->stageCenter.value_or(V{});
        float radius = w->stageCenter ? 7.f : 4.f;
        if (!w->stageCenter)
            for (int i = 0; i < floorStart; ++i)
                radius = std::max(radius, 1.6f * std::max(qAbs(posed[i].p.x()), qAbs(posed[i].p.z())));
        const float step = radius / mid;
        QVector<float> density(n * n), temp(n * n);
        auto *cells = density.data();
        for (int i = 0; i < floorStart; ++i) {
            const V p = posed[i].p - center;
            const float h = std::max(0.f, p.y());
            const int x = mid + qRound((p.x() + .36f * h) / step);
            const int z = mid + qRound((p.z() - .23f * h) / step);
            if (x >= 0 && x < n && z >= 0 && z < n) {
                auto &d = cells[z * n + x];
                d = std::max(d, .32f / (1 + h) + .68f / (1 + 12 * h));
            }
        }
        for (int stride : {1, n, 1, n}) {
            const float *from = density.constData();
            float *to = temp.data();
            for (int z = 2; z < n - 2; ++z)
                for (int x = 2; x < n - 2; ++x) {
                    const int i = z * n + x;
                    to[i] = (from[i - 2 * stride] + from[i + 2 * stride] +
                             4 * (from[i - stride] + from[i + stride]) + 6 * from[i]) / 16;
                }
            density.swap(temp);
        }
        auto *floor = vertices.data() + floorStart;
        const float *shade = density.constData();
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                const int i = z * n + x;
                const V pos((x - mid) * step, -.003f, (z - mid) * step);
                const float pool = std::max(0.f, 1.f - pos.lengthSquared() / (radius * radius));
                V color = V(.145f, .17f, .22f) + pool * pool * V(.29f, .31f, .34f);
                color *= 1.f - std::min(.62f, 1.26f * shade[i]);
                const V place(center.x() + pos.x(), pos.y(), center.z() + pos.z());
                floor[i] = Vertex{place, {0, 1, 0}, color, -1.f - pool};
                floor[i].anatomy = QVector4D(place.x(), place.z(), 0, w->stageMarks);
            }
    }
    // Move the vertices of an unchanged set of meshes without rebuilding colors or faces.
    bool repose() {
        const Scene &s = w->display();
        if (!w->studioLighting || celestial() || stageParts.size() != s.meshes.size())
            return false;
        for (int i = 0; i < stageParts.size(); ++i)
            if (stageParts[i].name != s.meshes[i].name || stageParts[i].count != s.meshes[i].points.size())
                return false;
        auto *target = vertices.data();
        QtConcurrent::blockingMap(std::as_const(stageParts), [&](const StagePart &part) {
            const Mesh &m = s.meshes.at(&part - stageParts.constData());
            const auto mat = m.transform.matrix();
            const auto nm = mat.inverted().transposed();
            for (int j = 0; j < part.count; ++j) {
                auto &v = target[part.base + j];
                v.p = mat.map(m.points[j]);
                v.n = nm.mapVector(m.normals[j]).normalized();
            }
        });
        if (floorStart >= 0)
            shadeFloor();
        posed = w->posed;
        ++content;
        return true;
    }
    void build() {
        const Scene &s = w->display();
        QList<Vertex> lines, points;
        QList<uint32_t> glass, elixir, essence, aura;
        vertices.clear();
        indices.clear();
        hairStart = -1;
        clip.clear();
        strain = {};
        footProbe = {};
        footprints = {};
        stageParts.clear();
        floorStart = -1;
        const bool fitting = w->atelierMode && !s.anatomy.outfit.empty() && motionReady(s);
        if (fitting && (w->fittingArm || w->fittingLeg || duration(w->fittingMotion))) {
            Scene trial = s;
            trial.motion = w->fittingMotion;
            rig = skeleton(trial);
            if (w->fittingArm)
                clip.append(armTestPose(rig, w->fittingArm));
            else if (w->fittingLeg)
                clip.append(legTestPose(rig, w->fittingLeg));
            else
                clip = sampleClip(rig, trial.motion);
        } else if ((w->armTest || w->legTest) && motionReady(s)) {
            rig = skeleton(s);
            clip.append(w->legTest ? legTestPose(rig, w->legTest) : armTestPose(rig, w->armTest));
        } else if (w->motionMode && w->showBones && !duration(s.motion) && motionReady(s)) {
            // A body can have joint settings before it has its first animation.
            rig = skeleton(s);
            Motion rest;
            rest.clip = "rest";
            rest.frames = 1;
            rest.rig = s.motion.rig;
            clip = sampleClip(rig, rest);
        } else if ((w->motionMode || w->posedBody()) && duration(s.motion) && motionReady(s)) {
            rig = skeleton(s);
            clip = sampleClip(rig, s.motion);
            if (w->motionMode && w->showContacts && s.motion.rig.ground && isGait(s.motion))
                footprints = measureContacts(rig, clip);
        }
        auto line = [&](V a, V b, V c) {
            lines.append({a, {}, c});
            lines.append({b, {}, c});
        };
        if (s.grid)
            for (int i = -40; i <= 40; i++) {
                float t = i * .25;
                V c = lightTheme ? (i % 4 ? V(.76, .76, .8) : V(.68, .68, .75))
                                 : (i % 4 ? V(.16, .17, .19) : V(.22, .23, .26));
                line({t, 0, -10}, {t, 0, 10}, c);
                line({-10, 0, t}, {10, 0, t}, c);
            }
        gridCount = lines.size();
        if (s.axes) {
            line({-10, 0, 0}, {10, 0, 0}, {.65, .28, .36});
            line({0, 0, -10}, {0, 0, 10}, {.32, .45, .74});
            line({0, 0, 0}, {0, 1, 0}, {.26, .66, .49});
        }
        helpers = lines.size();
        bool isolated = w->topologyMode && s.selection.object >= 0 &&
                        !s.meshes[s.selection.object].source.isEmpty() &&
                        s.meshes[s.selection.object].visible;
        int overlay = w->drawing ? retopoIndex(s) : -1;
        const auto *ears = w->headEars();
        const bool contact = s.celestial.value("hairShadow").toInt() || s.celestial.value("rootShadow").toInt();
        const HairContact occlusion(s, contact && celestial() && !isolated && !w->bodyMode &&
                                           !w->isolatingHair() && (!w->hideHair || w->strandsMode));
        std::optional<WardrobeBinding> clothes;
        if (!s.anatomy.outfit.isEmpty() && !s.meshes.empty() && !w->bodyMode && !s.edit &&
            !w->topologyMode && !w->sculptMode && !isolated)
            clothes.emplace(w->scene, s.meshes.first(), clip.empty() ? nullptr : &rig);
        for (int i = 0; i < s.meshes.size() + (ears ? 1 : 0); i++) {
            if (i == overlay || (isolated && i != s.selection.object))
                continue;
            const bool earStudy = i == s.meshes.size();
            const Mesh &m = earStudy ? *ears : s.meshes[i];
            if (fitting && w->garmentsOnly && !m.name.startsWith("Wear."))
                continue;
            if (!m.visible || (w->hideHair && !w->strandsMode && m.name.startsWith("Hair.")))
                continue;
            // Native hair is a contiguous suffix, starting at the optional cap.
            if (w->strandsMode && hairStart < 0 && i >= firstLock(s) - 1 && m.name.startsWith("Hair."))
                hairStart = indices.size();
            bool active = i == s.selection.object;
            auto mat = m.transform.matrix();
            auto nm = mat.inverted().transposed();
            auto finish = surface(s, m);
            const bool object = celestial() && s.anatomy.profile.isEmpty();
            const bool transparent = object && (finish.role == glassRole || finish.role == elixirRole ||
                                                finish.role == essenceRole);
            auto &triangles = object && (finish.role == auraRole || finish.role == haloRole) ? aura
                              : !transparent                    ? indices
                              : finish.role == glassRole         ? glass
                              : finish.role == essenceRole       ? essence : elixir;
            float low = 1e10f, high = -1e10f;
            if (transparent)
                for (V p : m.points) {
                    low = std::min(low, p.y());
                    high = std::max(high, p.y());
                }
            auto color = earStudy ? s.meshes.first().color : celestial() ? finish.color : m.color;
            V c(color.redF(), color.greenF(), color.blueF());
            if (!celestial() && (active || earStudy) && !nativeBody(s) && s.anatomy.outfit.isEmpty() &&
                s.anatomy.identity.isEmpty() && s.anatomy.hair.locks.empty())
                c = .81f * c + .19f * V(.72, .56, 1);
            const bool hair =
                !s.anatomy.hair.locks.empty() && i >= firstLock(s) && m.name.startsWith("Hair.");
            const Guide *guide =
                hair && !earStudy ? &s.anatomy.hair.locks.at(i - firstLock(s)) : nullptr;
            const float ribbon = guide ? std::clamp((100 - guide->thickness) / 48.f, 0.f, 1.f) : 0.f;
            // Under the fringe, retain fine edge ink but suppress the extra
            // inverted hull and specular stripe on each overlapping filler.
            const float accent = !guide || guide->layer < innerLayer ? 1.f
                                 : guide->layer == innerLayer        ? .22f
                                                                     : .44f;
            const float portrait =
                m.name == "Body" ? s.anatomy.identity.value("anime").toInt() * .01f : 0;
            const float unit = (hair || portrait) ? headUnit(s.anatomy) : 1;
            const float top = (hair || portrait) ? s.anatomy.params["height"].toDouble() * .01f : 0;
            QList<float> relief;
            if (w->bodyMode && (w->reliefMap || w->curvatureMap) && !earStudy) {
                relief = w->curvatureMap ? curvature(m) : surfaceRelief(m);
                auto mask = w->sculptMask(m, false);
                for (int j = 0; j < relief.size(); ++j)
                    relief[j] *= mask[j] * (w->curvatureMap ? .032f : 1000.f);
            }
            const auto fields = w->headNeck.active && w->jawMap && i == 0 && m.name == "Body"
                                    ? jawLayerMap(m, s.anatomy)
                                    : QList<JawLayers>{};
            const bool inkBody = i == 0 && m.name == "Body" && nativeBody(w->scene) &&
                                 (lineMode() == "anatomy" || lineMode() == "anime");
            const auto bends = inkBody ? curvature(m) : QList<float>{};
            const auto drape = celestial() && !earStudy ? drapery(s, m) : Drapery{};
            const int braid = celestial() && !earStudy ? paintedBraid(s, m) : -1;
            const uint32_t base = vertices.size();
            const auto gradient = celestial() ? eyeColors(s.anatomy, m, c) : QList<V>{};
            const bool skinContact = contact && finish.role == 1 &&
                                     (m.name == "Body" || m.name == "Face.Ears");
            auto weights = clip.empty() ? QList<Skin>{}
                           : clothes ? clothes->skin(rig, m) : bindSkin(rig, m);
            if (i == 0 && w->motionMode && !weights.empty())
                strain.bind(rig, m, weights);
            if (i == 0 && w->motionMode && w->footSections && !weights.empty())
                footProbe.bind(rig, m, weights);
            for (int j = 0; j < m.points.size(); j++) {
                Vertex v{mat.map(m.points[j]), nm.mapVector(m.normals[j]).normalized(),
                         gradient.isEmpty() ? c : gradient[j]};
                if (skinContact) {
                    const float shade = occlusion.at(v.p);
                    v.c *= V(1 - .20f * shade, 1 - .36f * shade, 1 - .39f * shade);
                }
                if (inkBody)
                    v.anatomy = QVector4D(linePosition(w->scene.anatomy, m.points[j]), bends[j] * .001f);
                if (drape.kind != Drape::None) {
                    // W names the garment. Skin, hair and crystals never go below -2.
                    const float down = drape.down.empty() ? 0 : .9f * drape.down.at(j);
                    v.anatomy = QVector4D(linePosition(s.anatomy, m.points[j]), -10 - int(drape.kind) - down);
                    v.fiber = drape.field.at(j);
                }
                if (!relief.empty())
                    v.fiber = relief[j];
                if (!weights.empty())
                    v.skin = weights.at(j);
                v.finish = QVector4D(finish.role, finish.shine * .01f * accent, finish.emission * .01f,
                                     finish.outline ? accent : 0.f);
                if (!fields.empty()) {
                    V rgb;
                    float peak = 0, sum = 0;
                    for (int k = 0; k < int(fields[j].size()); ++k) {
                        if (w->jawMap != 1 && w->jawMap != k + 2)
                            continue;
                        float value = fields[j][k];
                        rgb += View::jawColors[k] * (value * value);
                        sum += value * value;
                        peak = std::max(peak, value);
                    }
                    // In body inspection the interpolated anatomy attribute is free of ink.
                    v.anatomy = QVector4D(rgb / std::max(sum, 1.e-8f), .94f * peak);
                }
                if (portrait) {
                    // Negative values are reserved for the facial shading mask.
                    // Fade out towards the temples, under the jaw and at the scalp.
                    auto smooth = [](float t) {
                        t = std::clamp(t, 0.f, 1.f);
                        return t * t * (3 - 2 * t);
                    };
                    float h = (v.p.y() - top) / unit + 225;
                    v.fiber = -portrait * smooth((v.p.z() / unit - 42) / 50) * smooth((h - 3) / 29) *
                              smooth((185 - h) / 55);
                }
                if (hair) {
                    float h = (v.p.y() - top) / unit;
                    v.fiber = 1000 + h + 7 * std::sin(i * 9.f) + 4 * std::sin(v.p.x() / unit * .24f);
                    // Native locks end in two poles. Keep Y zero (no skin ink)
                    // and use negative W to distinguish ribbons from relief.
                    if (m.points.size() > 2) {
                        int count = m.points.size() - 2;
                        float across = j < count ? std::cos(6.2831853f * (j % lockSides) / lockSides) : 0.f;
                        float along = j < count ? float(j - j % lockSides) / count : float(j - count);
                        v.anatomy = QVector4D(across, 0, along, -ribbon);
                    }
                }
                if (transparent)
                    v.anatomy = QVector4D(m.points[j], (m.points[j].y() - low) / std::max(1e-6f, high - low));
                if (finish.role == 4 && s.anatomy.profile.isEmpty())
                    v.anatomy.setW(-2.f); // Flat crystal facets for static gemstone objects.
                vertices.append(v);
                if (active && s.edit)
                    points.append({v.p, {}, V(.89, .76, 1)});
            }
            if (w->studioLighting)
                stageParts << StagePart{m.name, int(base), int(m.points.size())};
            const Vertex *temp = vertices.constData() + base;
            // Short corner marks leave glass and other material previews unobscured.
            if (w->objectMode && (active || w->selectedPieces.contains(m.name)) && !s.edit && !w->sculptMode && !w->topologyMode && !m.points.empty()) {
                V lo = m.points.first(), hi = lo;
                for (const auto &point : m.points)
                    for (int axis = 0; axis < 3; ++axis) {
                        lo[axis] = std::min(lo[axis], point[axis]);
                        hi[axis] = std::max(hi[axis], point[axis]);
                    }
                const float pad = (hi - lo).length() * .018f;
                lo -= V(pad, pad, pad);
                hi += V(pad, pad, pad);
                for (int bits = 0; bits < 8; ++bits) {
                    const V corner(bits & 1 ? hi.x() : lo.x(), bits & 2 ? hi.y() : lo.y(),
                                   bits & 4 ? hi.z() : lo.z());
                    for (int axis = 0; axis < 3; ++axis) {
                        V end = corner;
                        end[axis] += (bits & (1 << axis) ? -.18f : .18f) * (hi[axis] - lo[axis]);
                        line(mat.map(corner), mat.map(end), V(1.f, .65f, .12f));
                    }
                }
            }
            const bool solid = s.style != "wire";
            const bool edges =
                s.style != "solid" || (active && (s.edit || (w->topologyMode && !w->drawing)));
            // Keep the trunk first in the buffers. The two side panes draw only
            // that range, even in the four-view layout or during a brush stroke.
            for (int pass = 0; pass < (w->torso.active ? 2 : 1); ++pass) {
                if (pass == 1) {
                    profileCounts[0] = indices.size();
                    profileCounts[1] = lines.size();
                }
                for (int face = 0; face < m.faces.size(); ++face) {
                    if (!i && clothes && !(fitting && w->showUnderClothes) && clothes->hides(face))
                        continue;
                    const auto &f = m.faces.at(face);
                    if (drawnByShader(m, f, braid))
                        continue;
                    if (w->torso.active) {
                        const auto &subset = w->torso.geometry.indices;
                        bool arm =
                            std::any_of(f.begin(), f.end(), [&](int j) { return subset.at(j) < 0; });
                        if (arm != bool(pass))
                            continue;
                    }
                    // Exclude geometry that would occlude a local camera.
                    if ((w->foot.active || w->legs.active || (w->hand.active && w->hand.volume && !w->sculptMode)) &&
                        std::any_of(f.begin(), f.end(),
                                    [&](int j) { return w->limb().geometry.indices.at(j) < 0; }))
                        continue;
                    if (solid)
                        for (int j = 2; j < f.size(); j++)
                            triangles << base + f[0] << base + f[j - 1] << base + f[j];
                    if (edges)
                        for (int j = 0; j < f.size(); j++) {
                            line(temp[f[j]].p, temp[f[(j + 1) % f.size()]].p,
                                 active && w->topologyMode ? V(.07, .34, .31)
                                 : active                  ? V(.47, .34, .75)
                                                           : V(.27, .27, .35));
                            if (!weights.empty()) {
                                lines[lines.size() - 2].skin = temp[f[j]].skin;
                                lines.last().skin = temp[f[(j + 1) % f.size()]].skin;
                            }
                        }
                }
            }
        }
        if (w->studioLighting && !s.grid)
            studioFloor();
        auraCount = aura.size();
        essenceCount = essence.size();
        elixirCount = elixir.size();
        glassCount = glass.size();
        indices += aura;
        indices += essence;
        indices += elixir;
        indices += glass;
        counts[0] = indices.size();
        capCount = 0;
        if (w->torso.active && s.style != "wire") {
            // A display-only closure prevents seeing through both shoulder cuts.
            const auto rims = torsoRims(s.meshes.first(), w->torso.geometry.indices);
            auto point = [&](int i) {
                const auto &v = vertices.at(i);
                if (clip.empty())
                    return v.p;
                return SkinPoint{v.p, v.skin}.position(clip.first());
            };
            for (int side = 0; side < 2; ++side) {
                const auto &edges = rims[side];
                if (edges.empty())
                    continue;
                V center;
                for (auto [a, b] : edges)
                    center += point(a) + point(b);
                center /= 2 * edges.size();
                const V axis(side ? -1 : 1, 0, 0);
                const auto hub = vertices.size();
                vertices.append(Vertex{center, axis, {}});
                // The exposed section has its own shading. Normals inherited
                // from the underside of the arm would suggest a deep crease.
                auto rimVertex = [&](int i) {
                    V p = point(i);
                    V radial(0, p.y() - center.y(), p.z() - center.z());
                    V n = (axis + .75f * radial.normalized()).normalized();
                    indices << vertices.size();
                    vertices.append(Vertex{p, n, {}});
                };
                for (auto [a, b] : edges) {
                    indices << hub;
                    rimVertex(a);
                    rimVertex(b);
                }
            }
            capCount = indices.size() - counts[0];
        }
        boneStart = indices.size();
        if (w->motionMode && !clip.empty())
            for (const auto &bone : anatomyBones(rig))
                addBone(bone);
        boneCount = indices.size() - boneStart;
        lineStart = vertices.size();
        counts[1] = lines.size();
        counts[2] = points.size();
        vertices += lines;
        vertices += points;
        vertices.resize(std::max<qsizetype>(3, vertices.size()));
        built = w->geom;
        posed = w->posed;
        ++content;
    }
    bool celestial() const {
        auto mode = lineMode();
        if (mode != "auto")
            return mode == "anime";
        return w->scene.celestial.value("enabled").toBool() && !w->sculptMode && !w->anatomyMode &&
               !w->topologyMode && !w->scene.edit && w->scene.style != "wire";
    }
    bool clean() const {
        return !w->bodyMode && !w->comparePlates && !((w->faceReferences() || w->expressionReferences()) && w->faceOverlay) && celestial() && w->scene.celestial.value("clean").toBool() &&
               !w->strandsMode && w->tool.isEmpty();
    }
    void paintContacts(QPainter &p, const Pane &pane) const {
        const auto &frames = footprints.frames;
        const int index = w->scene.motion.frame, n = frames.size();
        const float dz = footprints.step;
        const float travel = frames.at(index).distance + w->motionFraction * frames.at(index).travel;
        auto screen = [&](V point) {
            auto v = pane.vp.map(point);
            return QPointF(pane.rect.center().x() + v.x() * pane.rect.width() / 2,
                           pane.rect.center().y() - v.y() * pane.rect.height() / 2);
        };
        p.save();
        // Choose an integer number of grid cells per period so the ground
        // remains continuous while the editor follows the root across the loop.
        const float cell = dz > 0 ? dz * n / std::max(1, qRound(dz * n / .25f)) : .25f;
        p.setPen(QPen(QColor(140,180,212,72), 1));
        for (int i=-5; i<=5; ++i) {
            float z = i*cell - std::fmod(travel,cell);
            p.drawLine(screen({-.4f,0,z}),screen({.4f,0,z}));
        }
        for (float x : {-.4f,0.f,.4f})
            p.drawLine(screen({x,0,-1.25f}),screen({x,0,1.25f}));
        const auto &f = frames.at(index);
        QString status;
        for (int side : {0,1}) {
            QColor color(side ? "#e7b46d" : "#59dfcf");
            p.setPen(QPen(color,1.5));
            for (int k=-n/2;k<=n/2;++k) {
                const int i=(index+k+n)%n;
                if (!frames[i].count[side] || frames[(i+n-1)%n].count[side])
                    continue;
                const float lap = (index + k - i) * dz;
                auto mark = frames[i].sole[side] + V(0,0,frames[i].distance + lap - travel);
                if (std::abs(mark.z())<1.25f) {
                    p.drawEllipse(screen(mark),3,3);
                    p.drawLine(screen(mark),screen(mark+V(0,0,.13f)));
                }
            }
            if (f.sole[side].y()<.001f) {
                const auto point=screen(f.sole[side]-V(0,0,f.travel*w->motionFraction));
                p.drawEllipse(point,6,6);
                status += side ? "   D" : "   I";
                if (f.count[side])
                    status += QString("  %1 mm").arg(f.delta[side].length()*1000,0,'f',1);
            }
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(24,25,35,210));
        QRect label(pane.rect.left()+14,pane.rect.bottom()-48,295,32);
        p.drawRoundedRect(label,5,5);
        p.setPen(QColor("#f5f2ff"));
        p.drawText(label.adjusted(10,0,0,0),Qt::AlignVCenter,
                   QString("%1 m/s  ·  %2 m%3").arg(dz*motionFps,0,'f',2).arg(n*dz,0,'f',2)
                       .arg(status.isEmpty()?"   Vuelo":status));
        p.restore();
    }
    void paintStrain(QPainter &p) const {
        // One readout per viewport, including quad view and clean cel shading.
        if (w->width() < 340 || w->height() < 210)
            return;
        const auto report = strain.evaluate(displayedPose);
        const auto &labels = strainLabels;
        p.save();
        p.setClipping(false);
        p.translate(w->width() - 264, 12);
        p.setPen(QColor("#444960"));
        p.setBrush(QColor(22, 24, 36, 235));
        p.drawRoundedRect(QRectF(0, 0, 250, 54 + labels.size() * 22), 7, 7);
        p.setPen(QColor("#e5e3ec"));
        p.drawText(12, 21, QString("Área ±30 %   ·   Cuadro %1").arg(w->scene.motion.frame));
        auto column = [&](int x, QColor color, QString title, int StrainCount::*field) {
            p.setPen(color);
            p.drawText(QRect(x - 78, 29, 78, 20), Qt::AlignRight, title);
            for (int i = 0; i < int(report.size()); ++i) {
                const auto &zone = report[i];
                auto value = zone.samples ? QString::number(zone.percent(zone.*field), 'f', 1) + " %"
                                          : QString("—");
                p.drawText(QRect(x - 78, 51 + i * 22, 78, 20), Qt::AlignRight, value);
            }
        };
        for (int i = 0; i < int(labels.size()); ++i)
            p.drawText(QRect(12, 51 + i * 22, 90, 20), Qt::AlignLeft, labels[i]);
        column(155, QColor("#59caff"), "Compresión", &StrainCount::compressed);
        column(238, QColor("#ffab75"), "Estiramiento", &StrainCount::stretched);
        p.restore();
    }
    void paint() {
        auto sz = w->swapChainImageSize();
        overlay = QImage(sz, QImage::Format_RGBA8888);
        overlay.fill(Qt::transparent);
        QPainter p(&overlay);
        p.setFont(QGuiApplication::font());
        p.scale(w->devicePixelRatio(), w->devicePixelRatio());
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const auto &s = w->scene;
        for (auto pane : w->panes()) {
            auto rect = pane.rect;
            p.setClipRect(rect);
            if (w->motionMode && w->showContacts && !footprints.frames.empty() && !w->posePreview)
                paintContacts(p, pane);
            joints(p, pane);
            if (clean())
                continue;
            auto r = s.refs.value(pane.side);
            if ((w->strandsMode || w->identityMode) && !w->comparePlates)
                r = {};
            if (w->faceReferences() && (w->faceOverlay || !w->comparePlates)) {
                r = w->faceOverlay && (s.cam.ortho || s.quad) ? s.refs.value("face_" + pane.side)
                                                             : Reference{};
                r.opacity = w->faceOpacity * .01f;
            } else if (w->expressionReferences() && (w->faceOverlay || !w->comparePlates)) {
                r = w->faceOverlay && (s.cam.ortho || s.quad) && pane.side == "front" ? s.refs.value(View::expressionKey(w->expressionShown))
                                                                                     : Reference{};
                r.opacity = w->faceOpacity * .01f;
            } else if (w->garmentReferences() && (w->garmentOverlay || !w->comparePlates)) {
                r = w->garmentOverlay && (s.cam.ortho || s.quad) ? s.refs.value(View::garmentKey(w->garmentShown, pane.side))
                                                                 : Reference{};
                r.opacity = w->garmentOpacity * .01f;
            } else if (w->hairReferences() && (w->hairOverlay || !w->comparePlates)) {
                r = w->hairOverlay && (s.cam.ortho || s.quad) ? s.refs.value("hair_" + pane.side)
                                                             : Reference{};
                r.opacity = w->hairOpacity * .01f;
            } else if (w->limb().active) {
                int n = w->limb().names().indexOf(pane.side);
                if (w->headNeck.active && w->jawReference)
                    r = n >= 0 && w->jawOverlay ? w->jawRefs.at(n) : Reference{};
                else
                    r = (n >= 0 && n < int(w->limb().refs.size()) && w->limb().superimpose() && w->drawnPose())
                            ? w->limb().reference(n)
                            : Reference{};
                if (n >= 0 && !w->limb().reach) {
                    r.anchor = w->limb().frame(n).center;
                    r.height = w->limb().frame(n).span;
                }
            } else if (w->bodyMode) {
                r = w->bodyOverlay ? s.refs.value(bodyReferencePrefix(s) + pane.side) : Reference{};
                if (!r.image.isNull() && r.anchor.isNull() && currentMaster(s)) {
                    r.height = s.anatomy.params["height"].toDouble() * .0108f;
                    r.anchor = {0, r.height / 2.16f, 0};
                }
            }
            float h = rect.height() * .82f, cy = rect.center().y();
            if (!r.image.isNull()) {
                auto origin = pane.vp.map(r.anchor);
                h = r.height * r.scale / pane.pixel;
                float b = h * r.image.width() / r.image.height();
                float cx = rect.center().x() + origin.x() * rect.width() / 2 + r.x * h;
                cy = rect.center().y() - origin.y() * rect.height() / 2 + r.y * h;
                p.setOpacity(r.opacity);
                p.drawImage(QRectF(cx - b / 2, cy - h / 2, b, h), withoutPaper(r.image));
                p.setOpacity(1);
            }
            if (w->limb().active) {
                auto &hand = w->limb();
                if (hand.volume && hand.showSlice && !w->stroke) {
                    auto project = [&](QPointF position) {
                        auto a = pane.vp.map(hand.geometry.world(position, hand.distance()));
                        return QPointF(rect.center().x() + a.x() * rect.width() / 2,
                                       rect.center().y() - a.y() * rect.height() / 2);
                    };
                    p.setPen(QPen(QColor("#32e1cc"), 1.8, Qt::SolidLine, Qt::RoundCap));
                    for (auto line : hand.slice.lines)
                        p.drawLine(project(line.p1()), project(line.p2()));
                    p.drawText(rect.adjusted(16, 0, -16, -14), Qt::AlignBottom | Qt::AlignLeft,
                               QString("Corte  %1 %   ·   %2 mm")
                                   .arg(hand.percent)
                                   .arg(hand.distance(), 0, 'f', 1));
                }
                p.setPen(QPen(QColor("#ff725b"), 2));
                p.setBrush(QColor(255, 85, 61, 42));
                for (auto point : w->limb().markers) {
                    auto a = pane.vp.map(point);
                    p.drawEllipse(QPointF(rect.center().x() + a.x() * rect.width() / 2,
                                          rect.center().y() - a.y() * rect.height() / 2),
                                  7, 7);
                }
            } else if (w->anatomyMode && w->measurements && currentMaster(s))
                bodyGuides(p, pane, s.anatomy, w->columnWidth(pane));
            else if (s.guides)
                for (int i = 0; i <= s.divisions; i++) {
                    int y = cy + h * (float(i) / s.divisions - .5f);
                    p.setPen(QColor(237, 201, 120, 110));
                    p.drawLine(rect.left() + 30 + w->columnWidth(pane), y, rect.right() - 15, y);
                    p.drawText(rect.left() + 10 + w->columnWidth(pane), y + 4, QString::number(i));
                }
            if (s.edit && s.selection.object >= 0 && s.meshes[s.selection.object].visible) {
                auto &m = s.meshes[s.selection.object];
                for (int j : s.selection.vertices) {
                    auto a = pane.vp * m.transform.matrix() * QVector4D(m.points[j], 1);
                    if (a.w() <= 0)
                        continue;
                    p.setPen(QColor("#141a2c"));
                    p.setBrush(w->missing.contains(j) ? QColor("#ff5252") : QColor("#ffbc63"));
                    p.drawEllipse(QPointF(rect.center().x() + a.x() / a.w() * rect.width() / 2,
                                          rect.center().y() - a.y() / a.w() * rect.height() / 2),
                                  4, 4);
                }
            }
            p.setPen(QColor("#111117"));
            p.setBrush(Qt::NoBrush);
            p.drawRect(rect.adjusted(0, 0, -1, -1));
            p.setPen(QColor(lightTheme && !celestial() ? "#36324a" : "#dfe3f0"));
            p.drawText(rect.left() + 17, rect.top() + 26,
                       w->property("cameraCaption").isValid() ? w->property("cameraCaption").toString() :
                       pane.label + (w->armTest   ? "   ·   Prueba de brazos"
                                     : w->legTest ? "   ·   Prueba de piernas"
                                                  : ""));
            for (const auto &joints : std::as_const(w->stageRigs))
                paintStageRig(p, pane, joints);
            w->paintTopology(p, pane);
            if (w->strandsMode)
                w->paintGuide(p, pane);
            if (w->sculptMode && w->cursorVisible && rect.contains(w->last.toPoint())) {
                QColor ink = w->stroke ? QColor("#fff2b0") : QColor(themeSilver);
                int r = w->radius;
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(10, 14, 28, 140), 3));
                p.drawEllipse(w->last, r, r);
                p.setPen(QPen(ink, 1.4));
                p.drawEllipse(w->last, r, r);
                ink.setAlpha(120);
                p.setPen(QPen(ink, 1, Qt::DashLine));
                p.drawEllipse(w->last, r / 2, r / 2);
                p.setBrush(ink);
                p.drawEllipse(w->last, 2, 2);
            }
            if ((w->rigDrag || w->stroke || w->tool=="Tinta") && rect.contains(w->start.toPoint()))
                p.drawText(rect.left() + 17, rect.bottom() - 20,
                           "Suelta para aplicar    ·    Esc para cancelar");
            if (!w->tool.isEmpty() && !w->stroke && !w->rigDrag && w->tool!="Tinta")
                p.drawText(rect.left() + 17, rect.bottom() - 20,
                           w->tool + "  " + QStringList{"Libre", "X", "Y", "Z"}[w->axis + 1] +
                               "    ·    Clic para confirmar    Esc para cancelar");
        }
        if (measuring())
            paintStrain(p);
        if (!w->selectionBox.isEmpty()) {
            p.setClipping(false);
            p.setPen(QPen(QColor("#ffce71"), 1, Qt::DashLine));
            p.setBrush(QColor(240, 178, 65, 34));
            p.drawRect(w->selectionBox);
        }
        w->paintCompass(p);
        painted = w->revision;
    }
    void startNextFrame() override {
        const auto ms = orbTimer.elapsed();
        const float target = w->objectMode && w->property("orbCharge").toBool() ? 1.f : 0.f;
        charge += (target-charge)*(1-std::exp(-.004f*(ms-previousMs)));
        previousMs = ms;
        // Serialize presentation on Qt 6.12 when the swapchain has more images than frame slots.
        check(vkQueueWaitIdle(w->graphicsQueue()));
        auto sz = w->swapChainImageSize();
        auto &f = frames[w->currentFrame()];
        if (built != w->geom || (posed != w->posed && !repose()))
            build();
        uploadPose(f);
        uploadInk(f);
        auto cb = w->currentCommandBuffer();
        const VkDeviceSize indexOffset = vertices.size() * sizeof(Vertex);
        if (f.geom != content) {
            // Keep repeated vertex fetches on the GPU, including the outline pass.
            const auto indexBytes = indices.size() * sizeof(uint32_t);
            const auto bytes = indexOffset + indexBytes;
            f.staging.allocate(w, bytes, false);
            f.geometry.allocate(w, bytes, true);
            constexpr VkDeviceSize block = 1 << 20;
            QList<VkDeviceSize> blocks;
            for (VkDeviceSize at = 0; at < indexOffset; at += block)
                blocks << at;
            QtConcurrent::blockingMap(blocks, [&, source = reinterpret_cast<const char *>(vertices.constData())](VkDeviceSize at) {
                memcpy(static_cast<char *>(f.staging.ptr) + at, source + at, std::min(block, indexOffset - at));
            });
            if (indexBytes)
                memcpy(static_cast<char *>(f.staging.ptr) + indexOffset, indices.constData(),
                       indexBytes);
            VkBufferCopy copy{0, 0, bytes};
            vkCmdCopyBuffer(cb, f.staging.handle, f.geometry.handle, 1, &copy);
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
            vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
                                 0, 1, &barrier, 0, nullptr, 0, nullptr);
            f.geom = content;
        }
        const bool hud = w->compass || !w->selectionBox.isEmpty() || !clean() || (!clip.empty() && w->showBones) || measuring();
        if (hud && painted != w->revision)
            paint();
        if (!f.hud.handle || (hud && f.revision != painted)) {
            // The descriptor must remain bound even when the overlay pass is omitted.
            const uint32_t empty = 0;
            if (hud) {
                f.hud.upload(w, overlay.constBits(), overlay.sizeInBytes());
                f.revision = painted;
            } else {
                f.hud.upload(w, &empty, sizeof(empty));
            }
            VkDescriptorBufferInfo info{f.hud.handle, 0, VK_WHOLE_SIZE};
            VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            wr.dstSet = f.set;
            wr.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            wr.descriptorCount = 1;
            wr.pBufferInfo = &info;
            vkUpdateDescriptorSets(d, 1, &wr, 0, nullptr);
        }
        VkClearValue cv[3]{};
        cv[0].color = cv[2].color = {{.078, .098, .161, 1}};
        cv[1].depthStencil = {1, 0};
        VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        begin.renderPass = w->defaultRenderPass();
        begin.framebuffer = w->currentFramebuffer();
        begin.renderArea.extent = {unsigned(sz.width()), unsigned(sz.height())};
        begin.clearValueCount = w->sampleCountFlagBits() > VK_SAMPLE_COUNT_1_BIT ? 3 : 2;
        begin.pClearValues = cv;
        vkCmdBeginRenderPass(cb, &begin, VK_SUBPASS_CONTENTS_INLINE);
        VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cb, 0, 1, &f.geometry.handle, &offset);
        if (!indices.empty())
            vkCmdBindIndexBuffer(cb, f.geometry.handle, indexOffset, VK_INDEX_TYPE_UINT32);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &f.set, 0, nullptr);
        Push push = lightState(w->scene);
        auto draw = [&](QRect r, QMatrix4x4 mat, int mode, int first, int count, int pipe = -1) {
            if (!count)
                return;
            VkViewport v{float(r.x()), float(r.y()), float(r.width()), float(r.height()), 0, 1};
            VkRect2D sc{{r.x(), r.y()}, {unsigned(r.width()), unsigned(r.height())}};
            vkCmdSetViewport(cb, 0, 1, &v);
            vkCmdSetScissor(cb, 0, 1, &sc);
            push.dx = 2.f / v.width;
            push.dy = 2.f / v.height;
            // Cel shading does not use the ink pass pixel size.
            if (mode == 5 && w->objectMode && !w->scene.edit && w->scene.style == "solid") {
                push.dx = ms * .001f;
                push.dy = charge;
            }
            memcpy(push.vp, mat.constData(), 64);
            push.width = mode == 11 || mode == 12 ? w->selectedBone : sz.width();
            push.mode = mode == 0 && lineMode() == "anatomy"                          ? 9
                        : mode == 0 && w->bodyMode                                    ? 8
                        : mode == 0 && ((w->sculptMode && w->clay) || w->anatomyMode) ? 4
                                                                                      : mode;
            vkCmdPushConstants(cb, layout, 17, 0, sizeof(push), &push);
            if (pipe < 0)
                pipe = mode == 6 ? backFaces : mode >= 5 ? 0 : mode;
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes[pipe]);
            if (pipe == translucent) {
                const float opacity[] = {0, 0, 0, (w->inspectRig() ? w->skinOpacity : w->xrayOpacity) * .01f};
                vkCmdSetBlendConstants(cb, opacity);
            }
            if (mode == 0 || mode == 5 || mode == 6 || mode >= 10)
                vkCmdDrawIndexed(cb, count, 1, first, 0, 0);
            else
                vkCmdDraw(cb, count, 1, first, 0);
        };
        for (auto pane : w->panes()) {
            auto r = pane.rect;
            auto ratio = w->devicePixelRatio();
            QRect dst(r.topLeft() * ratio, r.size() * ratio);
            dst = dst.intersected(QRect({}, sz));
            if (dst.isEmpty())
                continue;
            // The high byte is zero for the scene's own cel background.
            const auto background = push.background;
            if (!celestial())
                push.background = (lightTheme ? 2u : 1u) << 24;
            if (w->studioLighting)
                push.background = 3u << 24;
            draw(dst, {}, 7, 0, 3);
            push.background = w->studioLighting ? 3u << 24 : background;
            int first = 0;
            for (int i = 0; i < 3; i++) {
                // A ground grid seen edge-on collapses to a line through the mesh.
                bool edgeOn = pane.vp(3, 3) == 1.f &&
                              qAbs(QVector3D::crossProduct(pane.right, pane.up).y()) < 1e-5;
                int skip = i == 1 && edgeOn ? gridCount : 0;
                if (i == 1 && (clean() || w->limb().active))
                    skip = helpers;
                auto mat = w->clipCorrectionMatrix() * pane.vp;
                const bool profile = w->torso.active && !pane.subset.isEmpty();
                if (i == 0 && w->inspectRig() && boneCount) {
                    draw(dst, mat, 12, boneStart, boneCount);
                    const int mode = w->weightMap ? 11 : w->showStrain ? 10 : celestial() ? 5 : 0;
                    if (w->skinOpacity) {
                        draw(dst, mat, mode, 0, counts[0], depthOnly);
                        draw(dst, mat, mode, 0, counts[0], translucent);
                    }
                } else if (i == 0 && w->inspectingHair() && hairStart > 0 && hairStart < counts[0]) {
                    const bool fadeSkin = w->hairXray == "character";
                    const int opaqueFirst = fadeSkin ? hairStart : 0;
                    const int opaqueCount = fadeSkin ? counts[0] - hairStart : hairStart;
                    const int fadeFirst = fadeSkin ? 0 : hairStart;
                    const int fadeCount = counts[0] - opaqueCount;
                    const int mode = celestial() ? 5 : 0;
                    draw(dst, mat, mode, opaqueFirst, opaqueCount);
                    if (mode == 5 && (push.ink >> 24))
                        draw(dst, mat, 6, opaqueFirst, opaqueCount);
                    // Only blend the nearest surface. Overlapping locks and the back
                    // of the head must not accumulate opacity over the inspected area.
                    draw(dst, mat, mode, fadeFirst, fadeCount, depthOnly);
                    draw(dst, mat, mode, fadeFirst, fadeCount, translucent);
                } else if (i == 0 && w->motionMode && w->showStrain && !clip.empty()) {
                    draw(dst, mat, 10, first, counts[0]);
                } else if (i == 0 && celestial()) {
                    int count = profile ? profileCounts[0] : counts[0] - auraCount - essenceCount - elixirCount - glassCount;
                    draw(dst, mat, 5, first, count);
                    if (profile)
                        draw(dst, mat, 0, counts[0], capCount);
                    if (push.ink >> 24)
                        draw(dst, mat, 6, first, count);
                    // The far side of the dye absorbs background light. Filaments
                    // between the walls add light, still occluded by solid pieces.
                    draw(dst, mat, 5, count + auraCount, essenceCount, backFaces);
                    draw(dst, mat, 5, count, auraCount, additive);
                    count += auraCount;
                    // Resolve the nearest wall of each nested shell only once.
                    // This keeps the inner glass from darkening the contents.
                    for (int layer : {essenceCount + elixirCount, glassCount}) {
                        if (!layer)
                            continue;
                        draw(dst, mat, 5, count, layer, depthOnly);
                        draw(dst, mat, 5, count, layer, surfaceBlend);
                        count += layer;
                    }
                } else {
                    int count = profile && i < 2 ? profileCounts[i] : counts[i];
                    draw(dst, mat, i, first + skip, count - skip);
                    if (profile && i == 0)
                        draw(dst, mat, i, counts[0], capCount);
                }
                first = i == 0 ? lineStart : first + counts[i];
            }
        }
        if (hud)
            draw(QRect({}, sz), {}, 3, 0, 3);
        vkCmdEndRenderPass(cb);
        w->frames++;
        w->frameReady();
    }
};
QVulkanWindowRenderer *View::createRenderer() { return new Renderer(this); }
} // namespace deylam
