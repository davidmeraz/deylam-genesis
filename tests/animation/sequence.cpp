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
    CHECK(a.clip == "Idle" && b.clip == "Static");
    CHECK(a.clips() == QStringList({"Idle", "Run"}) && b.clips() == QStringList{"Static"});
    b.start = 5;
    b.keys[10].position = V(2, 0, 0);
    CHECK(b.at(5).position.x() == 1 && b.at(30).position.x() == 2);
    // Playback runs faster than the 30 fps timeline, so moments between frames must move too.
    CHECK(qAbs(b.at(5.5f).position.x() - 1.1f) < .0001f && b.at(10.5f).position.x() == 2);
    seq.draw(stage, 0);
    const auto original = stage.meshes.first().points;
    int count = stage.meshes.size();
    seq.draw(stage, 15);
    CHECK(stage.meshes.size() == count + 1 && stage.meshes.first().points != original);
    CHECK(stage.meshes.last().transform.position.x() == 2);
    a.select("Run");
    a.loop = false;
    seq.write(file);
    auto copy = Sequence::read(file);
    CHECK(copy.tracks.size() == 2 && copy.tracks.first().clip == "Run" && !copy.tracks.first().loop);
    copy.draw(stage, 100);
    const auto held = stage.meshes.first().points;
    copy.draw(stage, 140);
    CHECK(held == stage.meshes.first().points);
    copy.tracks.first().visible = false;
    copy.draw(stage, 5);
    CHECK(stage.meshes.size() == 1 && stage.meshes.first().transform.position.x() == 1);
    copy.tracks.first().visible = true;
    copy.tracks << StageTrack::fromFile(actor);
    copy.tracks.last().select("Idle");
    copy.tracks.last().keys[0].position.setX(3);
    copy.draw(stage, 15);
    CHECK(stage.meshes.size() == count * 2 + 1);
    CHECK(stage.meshes.at(count + 1).transform.position.x() == 3);
    CHECK(stage.meshes.at(count + 1).points != stage.meshes.first().points);
    CHECK(b.jointsAt(5).isEmpty());
    Scene styled;
    execute(styled, {{"command", "strands.create"}, {"profile", "male"}, {"style", "vivo"}});
    execute(styled, {{"command", "motion.create"}, {"clip", "idle"}});
    styled.clips["Correr"] = styled.motion;
    styled.clips["Correr"].secondaryDynamics = false;
    styled.clips["Cast_Palm"] = styled.motion;
    const auto fileWithHair = dir.filePath("Hair.dgp");
    save(styled, fileWithHair, {});
    auto runner = StageTrack::fromFile(fileWithHair);
    runner.start = 4;
    runner.keys[0].position = V(2, 0, -1);
    CHECK(runner.jointsAt(3).empty());
    CHECK(runner.clips() == QStringList({"Idle", "Run"}));
    runner.select("Run"); // The saved run wins over the built-in one.
    CHECK(!runner.travels());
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
    // Scenes saved with the previous names still open. Removed motions fall back to Idle.
    Sequence old;
    old.tracks << runner;
    for (auto [saved, expected] : {std::pair{"Clip · Correr", "Run"}, {"Current", "Idle"}, {"Wave", "Idle"}, {"Clip · Cast_Palm", "Idle"}}) {
        old.tracks.first().clip = saved;
        old.write(dir.filePath("Old.dgseq"));
        CHECK(Sequence::read(dir.filePath("Old.dgseq")).tracks.first().clip == expected);
    }
    styled.clips.clear();
    save(styled, fileWithHair, {});
    const auto keys = runner.keys;
    runner = StageTrack::fromFile(fileWithHair);
    runner.start = 4;
    runner.keys = keys;
    runner.select("Run");
    execute(styled, {{"command", "motion.create"}, {"clip", "run"}});
    styled.motion.rootMotion = styled.motion.rig.ground = true;
    const auto rig = skeleton(styled);
    const auto samples = sampleClip(rig, styled.motion);
    for (int f : {0, 5, 12}) {
        const auto joints = runner.jointsAt(f + runner.start);
        CHECK(joints.size() == JointCount);
        for (int j : {Head, HandL, FootR})
            CHECK((joints[j] - runner.advanceAt(f + runner.start) -
                   runner.keys[0].matrix().map(samples[f].skin[j].map(rig[j]))).length() < .0001f);
    }
    // A run covers ground at a steady pace across cycles and can stay in place.
    const int lap = samples.size();
    const float stride = runner.advanceAt(runner.start + lap).z();
    std::cout << "Run " << stride / lap * motionFps << " m/s\n";
    CHECK(runner.travels() && stride / lap * motionFps > 1.5f && stride / lap * motionFps < 12);
    CHECK(runner.advanceAt(runner.start).isNull());
    CHECK(qAbs(runner.advanceAt(runner.start + 2 * lap).z() - 2 * stride) < .001f);
    CHECK((runner.advanceAt(runner.start + lap + .01f) - runner.advanceAt(runner.start + lap - .01f)).length() < .01f);
    Scene ahead;
    runner.draw(ahead, runner.start + lap, 0);
    CHECK(qAbs(ahead.meshes.first().transform.position.z() - (stride - 1)) < .001f);
    // Turning bends the path from there on without moving what was already covered.
    auto turning = runner;
    turning.keys[runner.start + lap] = turning.keys[0];
    turning.keys[runner.start + lap + 1] = turning.keys[0];
    turning.keys[runner.start + lap + 1].rotation = V(0, 90, 0);
    CHECK((turning.advanceAt(runner.start + lap) - runner.advanceAt(runner.start + lap)).length() < .001f);
    const V bend = turning.advanceAt(runner.start + 2 * lap + 1) - turning.advanceAt(runner.start + lap + 1);
    CHECK(qAbs(bend.z()) < .01f && qAbs(qAbs(bend.x()) - stride) < .01f);
    Sequence path;
    path.tracks << runner;
    path.tracks.first().advance = false;
    path.write(dir.filePath("Path.dgseq"));
    CHECK(!Sequence::read(dir.filePath("Path.dgseq")).tracks.first().advance);
    runner.advance = false;
    CHECK(runner.advanceAt(40).isNull());
    const auto wrist = [&](float f) { return runner.jointsAt(f).at(HandL); };
    for (float f : {4.f, 9.f, 4.f + samples.size() - 1}) {
        const float whole = (wrist(f + 1) - wrist(f)).length();
        const V middle = wrist(f + .5f);
        CHECK(whole > .001f && (middle - wrist(f)).length() < whole && (middle - wrist(f + 1)).length() < whole);
        CHECK((middle - wrist(f)).length() > .0001f && (middle - wrist(f + 1)).length() > .0001f);
    }
    Scene between, whole;
    runner.draw(between, 9.5f, 0);
    runner.draw(whole, 9, 0);
    CHECK(between.meshes.first().points != whole.meshes.first().points);
    runner.loop = false;
    CHECK(runner.jointsAt(4.5f + samples.size() - 1) == runner.jointsAt(4.f + samples.size() - 1));
    runner.loop = true;
    styled.motion = {};
    save(styled, fileWithHair, {});
    runner = StageTrack::fromFile(fileWithHair);
    runner.start = 4;
    CHECK(runner.clip == "Static" && runner.clips() == QStringList({"Static", "Run"}));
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
