#include "animation/sequence.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Sequence line %1: ").arg(__LINE__) + #x)
int main() try {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    Scene body, box, stage;
    execute(body, {{"command", "anatomy.create"}, {"profile", "male"}});
    execute(body, {{"command", "motion.create"}, {"clip", "wave"}});
    box.append(primitive("cube"));
    const auto actor = dir.filePath("Actor.dgp"), prop = dir.filePath("Box.dgp"), file = dir.filePath("Scene.dgseq");
    save(body, actor, {});
    save(box, prop, {});
    Sequence seq;
    seq.tracks << StageTrack::fromFile(actor) << StageTrack::fromFile(prop);
    auto &a = seq.tracks[0], &b = seq.tracks[1];
    CHECK(a.clip == "Current" && b.clip == "Static");
    b.start = 5;
    b.keys[10].position = V(2, 0, 0);
    CHECK(b.at(5).position.x() == 1 && b.at(30).position.x() == 2);
    seq.draw(stage, 0);
    const auto original = stage.meshes.first().points;
    int count = stage.meshes.size();
    seq.draw(stage, 15);
    CHECK(stage.meshes.size() == count + 1 && stage.meshes.first().points != original);
    CHECK(stage.meshes.last().transform.position.x() == 2);
    a.select("Walk");
    a.loop = false;
    seq.write(file);
    auto copy = Sequence::read(file);
    CHECK(copy.tracks.size() == 2 && copy.tracks.first().clip == "Walk" && !copy.tracks.first().loop);
    copy.draw(stage, 100);
    const auto held = stage.meshes.first().points;
    copy.draw(stage, 140);
    CHECK(held == stage.meshes.first().points);
    copy.tracks.first().visible = false;
    copy.draw(stage, 5);
    CHECK(stage.meshes.size() == 1 && stage.meshes.first().transform.position.x() == 1);
    copy.tracks.first().visible = true;
    copy.tracks << StageTrack::fromFile(actor);
    copy.tracks.last().select("Wave");
    copy.tracks.last().keys[0].position.setX(3);
    copy.draw(stage, 15);
    CHECK(stage.meshes.size() == count * 2 + 1);
    CHECK(stage.meshes.at(count + 1).transform.position.x() == 3);
    CHECK(stage.meshes.at(count + 1).points != stage.meshes.first().points);
    CHECK(b.jointsAt(5).isEmpty());
    Scene styled;
    execute(styled, {{"command", "strands.create"}, {"profile", "male"}, {"style", "vivo"}});
    execute(styled, {{"command", "motion.create"}, {"clip", "idle"}});
    styled.clips["Plain"] = styled.motion;
    styled.clips["Plain"].secondaryDynamics = false;
    const auto fileWithHair = dir.filePath("Hair.dgp");
    save(styled, fileWithHair, {});
    auto runner = StageTrack::fromFile(fileWithHair);
    runner.start = 4;
    runner.keys[0].position = V(2, 0, -1);
    CHECK(runner.jointsAt(3).empty());
    runner.select("Clip · Plain");
    Scene plain;
    runner.draw(plain, 14, 0);
    const auto head = runner.jointsAt(14).at(Head);
    int locks = 0;
    for (const auto &m : std::as_const(plain.meshes))
        if (m.name.contains("/Hair.")) {
            ++locks;
            for (auto point : m.points)
                CHECK((m.transform.matrix().map(point) - head).length() < .6f);
        }
    CHECK(locks > 1);
    runner.select("Run");
    execute(styled, {{"command", "motion.create"}, {"clip", "run"}});
    const auto rig = skeleton(styled);
    const auto samples = sampleClip(rig, styled.motion);
    for (int f : {0, 5, 12}) {
        const auto joints = runner.jointsAt(f + runner.start);
        CHECK(joints.size() == JointCount);
        for (int j : {Head, HandL, FootR})
            CHECK((joints[j] - runner.keys[0].matrix().map(samples[f].skin[j].map(rig[j]))).length() < .0001f);
    }
    runner.select("Static");
    CHECK(runner.jointsAt(4) == runner.jointsAt(50));
    runner.visible = false;
    CHECK(runner.jointsAt(4).empty());
    CHECK(QFile::remove(prop));
    bool failed = false;
    try {
        Sequence::read(file);
    } catch (const std::exception &) {
        failed = true;
    }
    CHECK(failed);
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
