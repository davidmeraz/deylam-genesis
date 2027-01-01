#include "animation/motiongraph.h"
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
    CHECK(a.clips[0].id == "Idle" && b.clips[0].id == "Static");
    CHECK(a.motions() == QStringList({"Idle", "Walk", "Run"}) && b.motions() == QStringList{"Static"});
    b.clips[0].start = 5;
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
    a.select(0, "Run");
    a.clips[0].loop = false;
    seq.write(file);
    auto copy = Sequence::read(file);
    CHECK(copy.tracks.size() == 2 && copy.tracks.first().clips[0].id == "Run" && !copy.tracks.first().clips[0].loop);
    copy.draw(stage, 100);
    const auto held = stage.meshes.first().points;
    copy.draw(stage, 140);
    CHECK(held == stage.meshes.first().points);
    copy.tracks.first().visible = false;
    copy.draw(stage, 5);
    CHECK(stage.meshes.size() == 1 && stage.meshes.first().transform.position.x() == 1);
    copy.tracks.first().visible = true;
    copy.tracks << StageTrack::fromFile(actor);
    copy.tracks.last().select(0, "Idle");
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
    runner.clips[0].start = 4;
    runner.keys[0].position = V(2, 0, -1);
    CHECK(runner.jointsAt(3).empty());
    CHECK(runner.motions() == QStringList({"Idle", "Walk", "Run"}));
    runner.select(0, "Run"); // The saved run wins over the built-in one.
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
        old.tracks.first().clips[0].id = saved;
        old.write(dir.filePath("Old.dgseq"));
        CHECK(Sequence::read(dir.filePath("Old.dgseq")).tracks.first().clips[0].id == expected);
    }
    styled.clips.clear();
    save(styled, fileWithHair, {});
    const auto keys = runner.keys;
    runner = StageTrack::fromFile(fileWithHair);
    runner.clips[0].start = 4;
    runner.keys = keys;
    runner.select(0, "Run");
    execute(styled, {{"command", "motion.create"}, {"clip", "run"}});
    styled.motion.rootMotion = styled.motion.rig.ground = true;
    const auto rig = skeleton(styled);
    const auto samples = sampleClip(rig, styled.motion);
    for (int f : {0, 5, 12}) {
        const auto joints = runner.jointsAt(f + runner.clips[0].start);
        CHECK(joints.size() == JointCount);
        for (int j : {Head, HandL, FootR})
            CHECK((joints[j] - runner.advanceAt(f + runner.clips[0].start) -
                   runner.keys[0].matrix().map(samples[f].skin[j].map(rig[j]))).length() < .0001f);
    }
    // A run covers ground at a steady pace across cycles and can stay in place.
    const int lap = samples.size();
    const float stride = runner.advanceAt(runner.clips[0].start + lap).z();
    std::cout << "Run " << stride / lap * motionFps << " m/s\n";
    CHECK(runner.travels() && stride / lap * motionFps > 1.5f && stride / lap * motionFps < 12);
    CHECK(runner.advanceAt(runner.clips[0].start).isNull());
    CHECK(qAbs(runner.advanceAt(runner.clips[0].start + 2 * lap).z() - 2 * stride) < .001f);
    CHECK((runner.advanceAt(runner.clips[0].start + lap + .01f) - runner.advanceAt(runner.clips[0].start + lap - .01f)).length() < .01f);
    Scene ahead;
    runner.draw(ahead, runner.clips[0].start + lap, 0);
    CHECK(qAbs(ahead.meshes.first().transform.position.z() - (stride - 1)) < .001f);
    // Turning bends the path from there on without moving what was already covered.
    auto turning = runner;
    turning.keys[runner.clips[0].start + lap] = turning.keys[0];
    turning.keys[runner.clips[0].start + lap + 1] = turning.keys[0];
    turning.keys[runner.clips[0].start + lap + 1].rotation = V(0, 90, 0);
    CHECK((turning.advanceAt(runner.clips[0].start + lap) - runner.advanceAt(runner.clips[0].start + lap)).length() < .001f);
    const V bend = turning.advanceAt(runner.clips[0].start + 2 * lap + 1) - turning.advanceAt(runner.clips[0].start + lap + 1);
    CHECK(qAbs(bend.z()) < .01f && qAbs(qAbs(bend.x()) - stride) < .01f);
    // Walking blends into a run: same foot, rising speed and no jumps.
    auto mixed = StageTrack::fromFile(fileWithHair);
    mixed.select(0, "Walk");
    const int run = mixed.insert("Run", 40, 12);
    CHECK(run == 1 && mixed.clips.size() == 2 && mixed.clipAt(39) == 0 && mixed.clipAt(40) == 1);
    CHECK(mixed.weightAt(20) == 1 && mixed.weightAt(40) == 0 && qAbs(mixed.weightAt(46) - .5f) < .0001f && mixed.weightAt(52) == 1);
    auto walk = mixed, sprint = mixed;
    walk.remove(1);
    sprint.remove(0);
    CHECK(mixed.jointsAt(30) == walk.jointsAt(30));
    const auto pace = [](const StageTrack &t, float f) { return (t.advanceAt(f + 1) - t.advanceAt(f)).z(); };
    const float slow = walk.advanceAt(300).z() / 300, fast = sprint.advanceAt(340).z() / 300;
    CHECK(fast > slow * 1.2f);
    const float cruise = (mixed.advanceAt(352) - mixed.advanceAt(52)).z() / 300;
    CHECK(qAbs(cruise - fast) < fast * .05f);
    float previous = 0;
    for (float f = 36; f < 56; f += .25f) {
        const auto now = mixed.jointsAt(f), next = mixed.jointsAt(f + .25f);
        for (int j : {Head, HandL, FootL, FootR})
            CHECK((next[j] - now[j]).length() < .12f);
        CHECK(mixed.advanceAt(f).z() >= previous);
        previous = mixed.advanceAt(f).z();
        // Turning the joints keeps the bones rigid while the clips mix.
        CHECK(qAbs((now[KneeL] - now[FootL]).length() - (walk.jointsAt(0)[KneeL] - walk.jointsAt(0)[FootL]).length()) < .002f);
    }
    const auto lead = [](const StageTrack &t, float f) {
        const auto joints = t.jointsAt(f);
        return joints[FootL].z() - joints[FootR].z();
    };
    int agree = 0;
    for (int f = 40; f < 52; ++f)
        agree += lead(mixed, f) * lead(walk, f) >= 0;
    CHECK(agree >= 9);
    auto quick = walk;
    quick.clips[0].speed = 2;
    CHECK((quick.advanceAt(30) - walk.advanceAt(60)).length() < .001f && quick.jointsAt(0) == walk.jointsAt(0));
    CHECK(pace(quick, 10) > pace(walk, 10));
    CHECK(qAbs(quick.pace(0) - 2 * walk.pace(0)) < .0001f && qAbs(walk.pace(0) - slow * motionFps) < walk.pace(0) * .05f);
    // Standing still into a run starts moving gradually.
    auto launch = StageTrack::fromFile(fileWithHair);
    launch.insert("Run", 20, 10);
    CHECK(launch.pace(0) == 0 && launch.pace(1) > 0);
    CHECK(launch.advanceAt(20).isNull() && pace(launch, 21) < pace(launch, 40) * .6f);
    Scene halfway;
    launch.draw(halfway, 25, 0);
    for (const auto &m : std::as_const(halfway.meshes))
        for (const auto &point : m.points)
            CHECK(std::isfinite(point.x()) && point.length() < 3);
    // Clips keep their order and never mix more than two at a time.
    mixed.insert("Idle", 80, 10);
    mixed.place(1, 200, 100);
    CHECK(mixed.clips[1].start == 79 && mixed.clips[1].blend == 1);
    mixed.place(1, 40, 12);
    mixed.place(0, 10, 5);
    CHECK(mixed.clips[0].start == 10 && mixed.clips[0].blend == 0);
    mixed.clips[1].speed = 1.5f;
    Sequence several;
    several.tracks << mixed;
    several.write(dir.filePath("Several.dgseq"));
    const auto reread = Sequence::read(dir.filePath("Several.dgseq")).tracks.first();
    CHECK(reread.clips.size() == 3 && reread.clips[1].id == "Run" && reread.clips[1].start == 40);
    CHECK(reread.clips[1].blend == 12 && reread.clips[1].speed == 1.5f && reread.jointsAt(47) == mixed.jointsAt(47));
    // A scene written before tracks had several clips.
    QFile before(dir.filePath("Before.dgseq"));
    CHECK(before.open(QIODevice::WriteOnly));
    before.write(R"({"genesisSequence":1,"frames":90,"tracks":[{"source":"Hair.dgp","clip":"Run","start":7,"visible":true,
        "loop":false,"keys":[{"frame":0,"position":[0,0,0],"rotation":[0,0,0],"scale":[1,1,1]}]}]})");
    before.close();
    const auto older = Sequence::read(before.fileName()).tracks.first();
    CHECK(older.clips.size() == 1 && older.clips[0].id == "Run" && older.clips[0].start == 7 && !older.clips[0].loop);
    // The graph places each animation in a family and turns the joins of the timeline into links.
    const auto chain = [](const QStringList &ids) {
        QList<StageClip> list;
        for (const auto &id : ids)
            list << StageClip{id};
        return list;
    };
    auto tree = motionGraph({"Idle", "Walk", "Run"}, chain({"Idle", "Walk", "Run", "Walk", "Run", "Idle"}));
    CHECK(tree.nodes.size() == 5 && tree.links.size() == 4 && tree.where.size() == 3);
    CHECK(tree.links[1].from == "Walk" && tree.links[1].to == "Run" && tree.links[1].clips == QList<int>({2, 4}));
    const auto &walkNode = tree.nodes.at(tree.where["Walk"]);
    CHECK(walkNode.family == "Movement" && tree.nodes.at(walkNode.parent).leaves == 2);
    CHECK(walkNode.place.x() * tree.nodes.at(tree.where["Idle"]).place.x() < 0);
    tree = motionGraph({"Idle", "Walk", "Run"}, chain({"Walk", "Run"}), {"Movement"});
    CHECK(tree.where["Walk"] == tree.where["Run"] && tree.nodes.at(tree.where["Run"]).folded);
    // Hundreds of names group by their common start and never share a place.
    QStringList many;
    for (const auto *kind : {"Walk", "Run", "Jump", "Swim", "Attack_Sword", "Attack_Bow"})
        for (const auto *way : {"Start", "Loop", "Stop"})
            for (int k = 0; k < 20; ++k)
                many << QString("%1_%2_%3").arg(kind, way).arg(k);
    many << "Walk" << "Walk_Start";
    tree = motionGraph(many, {});
    CHECK(tree.where.size() == many.size());
    QSet<std::pair<int, int>> places;
    int ends = 0;
    for (int i = 0; i < tree.nodes.size(); ++i) {
        const auto &n = tree.nodes.at(i);
        CHECK(n.parent < i);
        ends += !n.id.isEmpty();
        if (!n.id.isEmpty()) {
            CHECK(tree.where.value(n.id) == i && !n.label.isEmpty());
            places << std::pair{qRound(n.place.x()), qRound(n.place.y())};
        }
    }
    CHECK(ends == many.size() && places.size() == ends);
    CHECK(motionGraph({}, {}).nodes.empty());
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
    runner.clips[0].loop = false;
    CHECK(runner.jointsAt(4.5f + samples.size() - 1) == runner.jointsAt(4.f + samples.size() - 1));
    runner.clips[0].loop = true;
    styled.motion = {};
    save(styled, fileWithHair, {});
    runner = StageTrack::fromFile(fileWithHair);
    runner.clips[0].start = 4;
    CHECK(runner.clips[0].id == "Static" && runner.motions() == QStringList({"Static", "Walk", "Run"}));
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
