#include "animation/sequence.h"
#include "animation/motion.h"
#include "project/cover.h"
#include "projects/basedialog.h"
#include "references/atlasdialog.h"
#include "projects/characterdialog.h"
#include "projects/hub.h"
#include "appearance/identity.h"
#include "references/referenceboard.h"
#include "references/referencestudio.h"
#include "references/referenceplate.h"
#include "references/referencedialog.h"
#include "references/references.h"
#include "references/sunburst.h"
#include <QtWidgets>
#include <QTest>
#include <iostream>

using namespace deylam;
#define CHECK(x) require((x), QString("References line %1").arg(__LINE__))

namespace {
struct Reply : QNetworkReply {
    QByteArray body;
    explicit Reply(const QNetworkRequest &request, QObject *parent) : QNetworkReply(parent) {
        setRequest(request);
        setUrl(request.url());
        open(ReadOnly);
    }
    void abort() override {
        setError(OperationCanceledError, "cancelled");
        complete(0, {});
    }
    void complete(int status, QByteArray response, const QByteArray &wait = {}) {
        if (!wait.isEmpty())
            setRawHeader("Retry-After", wait);
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        body = response;
        setFinished(true);
        emit finished();
    }
    qint64 readData(char *data, qint64 length) override {
        if (body.isEmpty())
            return -1;
        const auto n = qMin<qint64>(length, body.size());
        memcpy(data, body.constData(), n);
        body.remove(0, n);
        return n;
    }
    qint64 bytesAvailable() const override { return body.size() + QNetworkReply::bytesAvailable(); }
};

struct Network : QNetworkAccessManager {
    Reply *last = nullptr;
    QList<Reply *> all;
    QByteArray sent;
    int calls = 0;
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request,
                                 QIODevice *outgoing) override {
        CHECK(op == PostOperation && outgoing);
        CHECK(request.rawHeader("Authorization") == "Bearer test-secret");
        CHECK(request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt() ==
              QNetworkRequest::ManualRedirectPolicy);
        ++calls;
        sent = outgoing->readAll();
        last = new Reply(request, this);
        all << last;
        return last;
    }
};

template <class F> void fails(F fn) {
    try {
        fn();
    } catch (const std::exception &e) {
        CHECK(!QString::fromUtf8(e.what()).contains("test-secret"));
        return;
    }
    CHECK(false);
}
QImage sheet() {
    QImage img(101, 103, QImage::Format_ARGB32);
    QPainter p(&img);
    p.fillRect(0, 0, 50, 52, Qt::red);
    p.fillRect(50, 0, 51, 52, Qt::green);
    p.fillRect(0, 52, 50, 51, Qt::blue);
    p.fillRect(50, 52, 51, 51, Qt::yellow);
    return img;
}
QByteArray response(const QImage &img) {
    QBuffer png;
    png.open(QIODevice::WriteOnly);
    CHECK(img.save(&png, "PNG"));
    return "{\"data\":[{\"b64_json\":\"" + png.data().toBase64() + "\"}]}";
}
void testProtocol() {
    Network network;
    ImageRequest request;
    request.prompt = "Perfil del elfo";
    fails([&] { requestImage(network, "", request); });
    fails([&] { requestImage(network, "oops\nheader", request); });
    CHECK(network.calls == 0);
    requestImage(network, "test-secret", request);
    CHECK(network.last->url().toString() == "https://api.openai.com/v1/images/generations");
    auto fields = QJsonDocument::fromJson(network.sent).object();
    CHECK(fields["model"] == "gpt-image-2.6-sunburst" && fields["prompt"] == request.prompt);
    CHECK(fields["quality"] == "high" && fields["output_format"] == "png");
    CHECK(!network.sent.contains("test-secret"));
    network.last->complete(200, response(sheet()));
    CHECK(readImageReply(*network.last) == sheet());
    auto guide = sheet();
    guide.setText("Comment", "private-metadata");
    request.guides = {guide, guide};
    requestImage(network, "test-secret", request);
    CHECK(network.last->url().toString() == "https://api.openai.com/v1/images/edits");
    CHECK(network.last->request()
              .header(QNetworkRequest::ContentTypeHeader)
              .toString()
              .startsWith("multipart/form-data"));
    CHECK(network.sent.count("name=\"image[]\"") == 2 && network.sent.count("image/png") == 2);
    CHECK(network.sent.contains("gpt-image-2.6-sunburst") && !network.sent.contains("private-metadata"));
    CHECK(!network.sent.contains("test-secret"));
    for (const int code : {0, 302, 400, 401, 403, 404, 429, 500}) {
        Reply error({}, nullptr);
        error.complete(code, "test-secret");
        fails([&] { readImageReply(error); });
    }
    for (auto body :
         {"{}", "{\"data\":[{\"b64_json\":\"**\"}]}", "{\"data\":[{\"b64_json\":\"YWJj\"}]}"}) {
        Reply error({}, nullptr);
        error.complete(200, body);
        fails([&] { readImageReply(error); });
    }
}
void testScene(const QString &path) {
    Scene s;
    execute(s, {{"command", "identity.create"}, {"profile", "male"}});
    s.refs["mask_hair_front"].image = sheet();
    s.refs["mask_hair_side"].image = sheet();
    applyReference(s, "hair", "side", sheet());
    CHECK(!s.refs.contains("mask_hair_side") && s.refs.contains("mask_hair_front"));
    applyReference(s, "face", "sideRight", sheet());
    CHECK(s.refs["face_sideRight"].height > 0);
    applyReference(s, "hair", "sheet", sheet());
    CHECK(!s.refs.contains("mask_hair_front") && s.refs.size() == 5);
    CHECK(s.refs["hair_front"].image.size() == QSize(50, 52));
    CHECK(s.refs["hair_side"].image.pixelColor(0, 0) == Qt::green);
    CHECK(s.refs["hair_back"].image.pixelColor(0, 0) == Qt::blue);
    CHECK(s.refs["hair_top"].image.size() == QSize(51, 51));
    CHECK(s.refs["hair_top"].image.pixelColor(0, 0) == Qt::yellow);
    fails([&] { applyReference(s, "face", "sheet", sheet()); });
    fails([&] { applyReference(s, "body", "sheet", sheet().copy(0, 0, 1, 1)); });
    CHECK(s.refs.size() == 5);
    const Scene before = s;
    applyReference(s, "body", "sheet", sheet());
    History history;
    history.record(before, s, "vistas");
    history.step(s, -1);
    CHECK(s.refs.size() == 5);
    history.step(s, 1);
    CHECK(s.refs.size() == 9);
    save(s, path, {});
    auto loaded = load(path);
    CHECK(loaded.refs.size() == 9 && loaded.refs["body_front"].image.pixelColor(0, 0) == Qt::red);
}
void testDialog(const QDir &root) {
    Network network;
    Scene scene;
    scene.refs["front"].image = sheet();
    CHECK(root.mkpath("referencia/Carpeta"));
    CHECK(sheet().save(root.filePath("referencia/Carpeta/Imagen.png")));
    ReferenceDialog dialog(
        nullptr, scene, root.filePath("Test.dgen"), "body", [] { return sheet(); }, network);
    auto box = [&](QString name) { return dialog.findChild<QComboBox *>(name); };
    auto *primary = box("primary"), *view = box("view");
    auto *generate = dialog.findChild<QPushButton *>("generate");
    auto *apply = dialog.findChild<QPushButton *>("apply");
    auto *key = dialog.findChild<QLineEdit *>();
    CHECK(!apply->isEnabled() && key->echoMode() == QLineEdit::Password);
    auto *local = dialog.findChild<QPushButton *>("useLocal");
    primary->setCurrentIndex(primary->findData("ref:front"));
    local->click();
    CHECK(network.calls == 0 && dialog.proposal().image == sheet());
    CHECK(!root.exists("referencia/Generadas"));
    key->setText("test-secret");
    primary->setCurrentIndex(primary->findText("Carpeta/Imagen.png"));
    CHECK(primary->currentIndex() > 0);
    box("secondary")->setCurrentIndex(box("secondary")->findData("capture"));
    view->setCurrentIndex(view->findData("sheet"));
    CHECK(!box("size")->isEnabled() && !network.calls);
    generate->click();
    CHECK(network.calls == 1 && !generate->isEnabled() && !apply->isEnabled());
    CHECK(network.sent.count("name=\"image[]\"") == 2 && network.sent.contains("cuatro celdas"));
    CHECK(!network.sent.contains("Imagen.png"));
    network.last->complete(200, response(sheet()));
    CHECK(apply->isEnabled() && generate->isEnabled() && scene.refs.size() == 1);
    box("review")->setCurrentIndex(box("review")->findData("top"));
    dialog.findChild<QSpinBox *>("splitX")->setValue(60);
    CHECK(dialog.proposal().splitX == 60 && dialog.proposal().splitY == 50);
    CHECK(referenceCell(sheet().size(), "top", 50, 60) == QRect(60, 52, 41, 51));
    view->setCurrentIndex(view->findData("back"));
    CHECK(dialog.proposal().view == "sheet" && dialog.proposal().image == sheet());
    generate->click();
    network.last->abort();
    CHECK(apply->isEnabled() && dialog.proposal().view == "sheet");
    generate->click();
    network.last->complete(401, "test-secret");
    CHECK(apply->isEnabled() && dialog.proposal().view == "sheet");
    QDir out(root.filePath("referencia/Generadas"));
    CHECK(out.entryList(QDir::Files).size() == 1);
    saveProposal(out.path(), "body", "sheet", sheet());
    CHECK(out.entryList(QDir::Files).size() == 2);
    apply->click();
    CHECK(dialog.result() == QDialog::Accepted && scene.refs.size() == 1);
}
// Plain background with a figure from 10 % to 90 % of the height.
QImage figure(QColor color = QColor(60, 40, 30)) {
    QImage image(200, 200, QImage::Format_RGB32);
    image.fill(QColor(205, 205, 205));
    QPainter p(&image);
    p.fillRect(QRect(80, 20, 40, 160), color);
    return image;
}
void testCharacter(const QDir &root) {
    CHECK(characterIdea(7) == characterIdea(7) && characterIdea(7) != characterIdea(8) && !characterIdea(7).face.isEmpty());
    Scene scene;
    execute(scene, {{"command", "anatomy.create"}, {"profile", "female"}});
    scene.refs["front"].image = figure();
    CharacterDialog dialog(nullptr, scene, root.filePath("Biblioteca"), {{"Frente", sheet()}, {"Espalda", figure()}},
                           [](const Scene &) { return sheet(); });
    auto box = [&](const char *id) { return dialog.findChild<QComboBox *>(id); };
    CHECK(dialog.plan().palette.isEmpty() && dialog.findChild<QListWidget *>("drawings")->count() == 2);
    // A color taken from the drawing reaches the skin and the clothes.
    dialog.show();
    QApplication::processEvents();
    ReferencePlate *plate = nullptr;
    for (auto *w : dialog.findChildren<QWidget *>())
        if (auto *p = dynamic_cast<ReferencePlate *>(w); p && p->picked)
            plate = p;
    CHECK(plate && !plate->image.isNull());
    const auto corner = plate->target().topLeft() + QPoint(plate->target().width() / 4, plate->target().height() / 4);
    QTest::mouseClick(plate, Qt::LeftButton, {}, corner);
    CHECK(dialog.plan().palette.isEmpty());
    box("outfit")->setCurrentIndex(box("outfit")->findData("style:ranger"));
    for (auto dye : {"dye_skinColor", "dye_fabric"}) {
        dialog.findChild<QToolButton *>(dye)->click();
        QTest::mouseClick(plate, Qt::LeftButton, {}, corner);
    }
    // The last change counts even when its preview was still waiting.
    box("hair")->setCurrentIndex(box("hair")->findData("style:bob"));
    dialog.findChild<QPushButton *>("applyCharacter")->click();
    const auto &given = dialog.character();
    CHECK(dialog.result() == QDialog::Accepted && given.anatomy.hair.style == "bob");
    CHECK(given.anatomy.identity.isEmpty() && given.meshes.first().color.name() == "#ff0000" && given.anatomy.outfit["fabric"] == "#ff0000" &&
          given.anatomy.profile == "female");
    // The drawings of the project stay, and the open scene is not touched.
    CHECK(given.refs["front"].image == figure() && scene.anatomy.outfit.isEmpty());
}
void testHub(const QDir &root) {
    CHECK(root.mkpath("Elfo/Versiones") && root.mkpath("Varios") && root.mkpath("Biblioteca"));
    Scene body;
    execute(body, {{"command", "identity.create"}, {"profile", "female"}});
    save(body, root.filePath("Elfo/Elfo.dgen"), figure());
    save(body, root.filePath("Elfo/Versiones/Elfo 2.dgen"), {});
    Scene chair;
    execute(chair, {{"command", "mesh.create"}, {"type", "cube"}});
    save(chair, root.filePath("Varios/Silla.dgen"), {});
    const auto date = [&](const char *file, int day) {
        QFile f(root.filePath(file));
        CHECK(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime({2026, 1, day}, {12, 0}), QFileDevice::FileModificationTime));
    };
    date("Elfo/Elfo.dgen", 1);
    date("Elfo/Versiones/Elfo 2.dgen", 3);
    date("Varios/Silla.dgen", 2);
    CHECK(hasCharacter(root.filePath("Elfo/Elfo.dgen")) && !hasCharacter(root.filePath("Varios/Silla.dgen")));
    CHECK(!hasCharacter(root.filePath("falta.dgen")));
    auto list = listProjects(root.path());
    CHECK(list.size() == 2 && list[0].name == "Elfo" && list[0].scene.endsWith("/Elfo.dgen") && list[0].scenes.size() == 2);
    CHECK(list[0].step == ModelingStep && list[1].scene.endsWith("/Silla.dgen"));
    setJourneyStep(root.filePath("Elfo"), AssemblyStep);
    CHECK(journeyStep(root.filePath("Elfo")) == AssemblyStep && journeyStep(root.filePath("Varios")) == ModelingStep);
    QFile broken(root.filePath("Varios/personaje.json"));
    CHECK(broken.open(QIODevice::WriteOnly) && broken.write("{\"step\":7") > 0);
    broken.close();
    CHECK(journeyStep(root.filePath("Varios")) == ModelingStep);
    CHECK(listProjects(root.path())[0].kind == ProjectKind::Character && listProjects(root.path())[1].kind == ProjectKind::Object);
    // Both marks live in the same file.
    setProjectKind(root.filePath("Elfo"), ProjectKind::Character);
    CHECK(journeyStep(root.filePath("Elfo")) == AssemblyStep);
    // A finished character shows itself dressed. An unfinished one keeps its working scene.
    {
        const QDir folder(root.filePath("Elfo/Versiones"));
        const auto best = [&] {
            for (const auto &p : listProjects(root.path()))
                if (p.name == "Elfo")
                    return QFileInfo(p.best).completeBaseName();
            return QString();
        };
        auto haired = body, dressed = body;
        execute(haired, {{"command", "strands.create"}, {"style", "short"}});
        execute(dressed, {{"command", "atelier.create"}, {"style", "ranger"}});
        save(dressed, folder.filePath("Traje.dgen"), {});
        CHECK(dressOf(folder.filePath("Traje.dgen")).outfit && !dressOf(root.filePath("Elfo/Elfo.dgen")).outfit);
        CHECK(best() == "Elfo");
        setJourneyStep(root.filePath("Elfo"), ModelingStep);
        CHECK(best() == "Traje");
        save(haired, folder.filePath("Pelo.dgen"), {}); // Newer, but without clothes
        CHECK(best() == "Traje");
        QFile::remove(folder.filePath("Traje.dgen"));
        CHECK(best() == "Pelo" && dressOf(folder.filePath("Pelo.dgen")).hair);
        QFile::remove(folder.filePath("Pelo.dgen"));
        CHECK(best() == "Elfo");
        setJourneyStep(root.filePath("Elfo"), AssemblyStep);
        // Without clothes, its drawn front stands for it.
        const auto drawing = [&] {
            for (const auto &p : listProjects(root.path()))
                if (p.name == "Elfo")
                    return p.drawing;
            return QString();
        };
        CHECK(drawing().isEmpty() && root.mkpath("Elfo/referencia/Mesa Elfo"));
        const QDir table(root.filePath("Elfo/referencia/Mesa Elfo"));
        CHECK(figure().save(table.filePath("dos.png")));
        QFile memory(table.filePath("mesa.json"));
        CHECK(memory.open(QIODevice::WriteOnly) &&
              memory.write(R"({"views":{"body_front":{"current":1,"versions":[{"file":"uno.png"},{"file":"dos.png"}]}}})") > 0);
        memory.close();
        CHECK(drawing() == table.filePath("dos.png") && ProjectCard(listProjects(root.path())[0]).pictured());
        save(dressed, root.filePath("Elfo/Elfo.dgen"), {});
        CHECK(drawing().isEmpty());
        save(body, root.filePath("Elfo/Elfo.dgen"), figure());
        QDir(root.filePath("Elfo/referencia")).removeRecursively();
        date("Elfo/Elfo.dgen", 1);
    }
    {
        QTemporaryDir mixed;
        QDir root(mixed.path());
        CHECK(root.mkdir("Hero"));
        save(body, root.filePath("Hero/Hero.dgp"), {});
        save(body, root.filePath("Hero/Hero.dgen"), {});
        save(body, root.filePath("Hero/Character.dgc"), {});
        save(chair, root.filePath("Hero/Chair.dgo"), {});
        save(chair, root.filePath("Hero/Room.dgs"), {});
        const auto docs = listProjects(root.path());
        CHECK(docs.size() == 1 && docs[0].scenes.size() == 5 && docs[0].scene.endsWith("Hero.dgp"));
        renameProject(docs[0], "Renamed");
        CHECK(root.exists("Renamed/Renamed.dgp") && root.exists("Renamed/Renamed.dgen"));
        duplicateProject(listProjects(root.path()).first(), "Copy");
        CHECK(root.exists("Copy/Copy.dgp"));
    }
    {
        QTemporaryDir grouped;
        QDir root(grouped.path());
        CHECK(root.mkpath("Characters/Elf/Outfits") && root.mkpath("Characters/Mage"));
        const auto elf = root.filePath("Characters/Elf/Elf.dgp");
        const auto piece = root.filePath("Characters/Elf/Outfits/Cape.dgo");
        save(body, elf, {});
        save(chair, piece, {});
        save(body, root.filePath("Characters/Mage/Mage.dgp"), {});
        const auto docs = listProjects(root.path());
        CHECK(docs.size() == 2);
        const auto it = std::ranges::find(docs, elf, &ProjectEntry::scene);
        CHECK(it != docs.end() && it->name == "Elf" && it->kind == ProjectKind::Character);
        CHECK(it->folder == projectFolder(root.path(), piece) && it->scenes.size() == 2);
        save(body, root.filePath("Characters/Characters.dgp"), {});
        CHECK(listProjects(root.path()).size() == 1 && projectFolder(root.path(), elf) == root.filePath("Characters"));
    }
    // Pictures frame the whole figure, whatever the camera of the project.
    const auto cover = coverImage(body, {160, 120});
    CHECK(cover.size() == QSize(160, 120) && cover.pixel(80, 40) != cover.pixel(3, 40) && coverImage(Scene{}, {40, 40}).size() == QSize(40, 40));
    // Objects in folders of their own
    CHECK(root.mkpath("Varios/Casa"));
    save(chair, root.filePath("Varios/Casa/Mesa.dgen"), {});
    save(chair, root.filePath("Varios/Casa/Cama.dgen"), {});
    QString opened, base, used;
    int step = -1, created = 0, bodies = 0, imported = 0;
    QString animation;
    Hub hub(root.path(), {[&](const QString &file, int at) { opened = file, step = at; }, [&](const QString &from) { ++created, base = from; },
                          [&] { ++bodies; }, [] {}, [&] { ++imported; }, [] {}, [] {}, [&](const QString &folder) { return folder == used; },
                          [&](const QString &file) { animation = file; }});
    hub.reload();
    hub.show();
    CHECK(!hub.isModal() && hub.tab() == ProjectKind::Character && !hub.findChild<QPushButton *>("hubAllTab"));
    CHECK(hub.findChild<QLabel *>("hubCount")->text() == "1");
    auto *animations = hub.findChild<QPushButton *>("hubAnimationsTab");
    auto *createAnimation = hub.findChild<QPushButton *>("hubNewAnimation");
    CHECK(animations && createAnimation && !createAnimation->isVisible() && !hub.findChild<QPushButton *>("hubStudioAnimations"));
    animations->click();
    CHECK(hub.tab() == ProjectKind::Animation && createAnimation->isVisible() && hub.cards(ProjectKind::Animation).empty());
    auto nameSequence = [&] {
        QTimer::singleShot(0, &hub, [] {
            auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            CHECK(dialog);
            dialog->setTextValue("First Scene");
            dialog->accept();
        });
        createAnimation->click();
    };
    nameSequence();
    const auto file = root.filePath("Studio Animations/First Scene.dgseq");
    CHECK(animation == file && Sequence::read(file).tracks.isEmpty());
    CHECK(hub.tab() == ProjectKind::Animation && hub.cards(ProjectKind::Animation).size() == 1);
    Sequence saved;
    saved.frames = 96;
    saved.write(file);
    animation.clear();
    nameSequence();
    CHECK(animation.isEmpty() && Sequence::read(file).frames == 96);
    auto *sequenceCard = hub.cards(ProjectKind::Animation).first();
    CHECK(sequenceCard->isVisible() && sequenceCard->scene() == file);
    sequenceCard->go->click();
    CHECK(animation == file && hub.tab() == ProjectKind::Animation);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    hub.findChild<QPushButton *>("hubCharactersTab")->click();
    CHECK(hub.tab() == ProjectKind::Character);
    const auto cards = [&](ProjectKind kind) { return hub.cards(kind); };
    const auto action = [](ProjectCard *card, const char *id) {
        emit card->menu->aboutToShow();
        const auto list = card->menu->actions();
        const auto it = std::ranges::find(list, id, &QAction::objectName);
        return it == list.end() ? nullptr : *it;
    };
    CHECK(cards(ProjectKind::Character).size() == 1 && cards(ProjectKind::Base).isEmpty() && cards(ProjectKind::Object).size() == 2);
    // Each tab shows its own actions and only its own cards.
    auto *make = hub.findChild<QPushButton *>("hubNewCharacter"), *import = hub.findChild<QPushButton *>("hubImport");
    CHECK(make->isVisible() && !import->isVisible());
    auto *elf = cards(ProjectKind::Character).first();
    CHECK(elf->go->text() == "Continue" && elf->isVisible() && !cards(ProjectKind::Object).first()->isVisible());
    CHECK(QTest::qWaitFor([&] { return elf->pictured(); }, 20000) && !cards(ProjectKind::Object).first()->pictured());
    elf->go->click();
    CHECK(opened.endsWith("/Elfo/Elfo.dgen") && step == AssemblyStep);
    CHECK(elf->scenes->isHidden() && elf->scenes->count() == 1);
    hub.findChild<QPushButton *>("hubObjectsTab")->click();
    CHECK(hub.tab() == ProjectKind::Object && !make->isVisible() && import->isVisible());
    auto *house = cards(ProjectKind::Object).first();
    CHECK(house->project.name == "Casa" && house->scenes->count() == 2 && QTest::qWaitFor([&] { return house->pictured(); }, 20000));
    house->scenes->setCurrentIndex(1);
    hub.showTab(ProjectKind::Character);
    CHECK(!house->isVisible() && elf->isVisible());
    hub.showTab(ProjectKind::Object);
    CHECK(!elf->isVisible() && house->scenes->currentIndex() == 1);
    house->go->click();
    CHECK(opened == house->project.scenes[1] && !action(house, "hubDuplicate") && action(house, "hubRename"));
    // Its folder holds another collection.
    CHECK(cards(ProjectKind::Object).last()->project.name == "Varios" && !action(cards(ProjectKind::Object).last(), "hubRename"));
    make->click();
    hub.findChild<QPushButton *>("hubNewBase")->click();
    import->click();
    hub.showTab(ProjectKind::Base);
    auto *createBase = hub.findChild<QScrollArea *>("hubBases")->findChild<QPushButton *>("hubEmpty");
    CHECK(createBase->isVisible());
    createBase->click();
    hub.showTab(ProjectKind::Object);
    CHECK(created == 1 && base.isEmpty() && bodies == 2 && imported == 1);
    // A dialog as a page: closing the window goes back to the projects.
    for (bool agree : {true, false}) {
        QDialog page;
        QTimer::singleShot(0, &hub, [&] {
            CHECK(hub.page() == &page && page.isVisible() && !page.isWindow() && !make->isVisible());
            if (agree)
                page.accept();
            else
                hub.close();
        });
        CHECK(hub.run(page) == (agree ? QDialog::Accepted : QDialog::Rejected) && !hub.page() && hub.isVisible() && !page.isVisible());
    }
    auto dressed = body;
    execute(dressed, {{"command", "strands.create"}, {"style", "short"}});
    CHECK(coverImage(dressed, {160, 120}) != cover);
    // Copy, rename and change of kind
    CHECK(root.mkpath("Elfo/referencia/Mesa Elfo"));
    QFile table(root.filePath("Elfo/referencia/Mesa Elfo/mesa.json"));
    CHECK(table.open(QIODevice::WriteOnly) && table.write("{}") == 2);
    table.close();
    const auto entry = [&](const char *name) {
        for (const auto &p : listProjects(root.path()))
            if (p.name == name)
                return p;
        return ProjectEntry{};
    };
    hub.duplicate(entry("Elfo"), "Varios"); // Taken
    CHECK(listProjects(root.path()).size() == 2 && hub.findChild<QLabel *>("hubMessage")->isVisible());
    hub.duplicate(entry("Elfo"), "Maga");
    CHECK(hub.tab() == ProjectKind::Character && cards(ProjectKind::Character).size() == 2);
    auto *search = hub.findChild<QLineEdit *>("hubSearch");
    auto *order = hub.findChild<QComboBox *>("hubSort");
    auto *total = hub.findChild<QLabel *>("hubCount");
    CHECK(search && order && total && total->text() == "2");
    search->setText("  eLf  ");
    CHECK(total->text() == "1 of 2");
    for (auto *card : cards(ProjectKind::Character))
        CHECK(card->isVisible() == (card->project.name == "Elfo"));
    search->setText("sin coincidencias");
    CHECK(total->text() == "0 of 2");
    CHECK(hub.findChild<QScrollArea *>("hubCharacters")->findChild<QPushButton *>("hubEmpty")->isVisible());
    hub.showTab(ProjectKind::Base);
    CHECK(total->text() == "0 of 0");
    hub.findChild<QScrollArea *>("hubBases")->findChild<QPushButton *>("hubEmpty")->click();
    CHECK(search->text().isEmpty() && bodies == 2);
    hub.showTab(ProjectKind::Character);
    order->setCurrentIndex(1);
    auto *scroll = hub.findChild<QScrollArea *>("hubCharacters");
    auto *grid = qobject_cast<QGridLayout *>(scroll->widget()->layout()->itemAt(0)->layout());
    CHECK(grid && grid->itemAtPosition(0, 0)->widget()->findChild<QLabel *>("hubName")->text() == "Elfo");
    CHECK(hub.size() == hub.minimumSize() && hub.size() == hub.maximumSize());
    CHECK(hub.width() <= 1080 && hub.height() <= 712);
    CHECK(!scroll->findChild<QPushButton *>("hubEmpty")->isVisible());
    // Exercise the grid on both small and large screens.
    for (int width : {780, 1080}) {
        hub.setFixedSize(width, 610);
        QApplication::processEvents();
        auto *first = grid->itemAtPosition(0, 0)->widget();
        auto *second = grid->itemAtPosition(0, 1);
        CHECK(second && first->width() >= 280 && first->width() < 400);
        CHECK(first->height() == ProjectCard::cardHeight && second->widget()->geometry().right() < width);
    }
    order->setCurrentIndex(0);
    CHECK(grid->itemAtPosition(0, 0)->widget() == cards(ProjectKind::Character).first());
    CHECK(entry("Maga").step == AssemblyStep && entry("Maga").scenes.size() == 1);
    CHECK(QFile::exists(root.filePath("Maga/referencia/Mesa Maga/mesa.json")) && QFile::exists(root.filePath("Elfo/Elfo.dgen")));
    used = root.filePath("Maga");
    hub.rename(entry("Maga"), "Bruja");
    CHECK(QFile::exists(root.filePath("Maga/Maga.dgen")));
    used.clear();
    hub.rename(entry("Maga"), "Elfo");
    CHECK(QFile::exists(root.filePath("Maga/Maga.dgen")));
    hub.rename(entry("Maga"), "Bruja");
    CHECK(entry("Bruja").scene.endsWith("/Bruja/Bruja.dgen") && !QFileInfo::exists(root.filePath("Maga")));
    CHECK(QFile::exists(root.filePath("Bruja/referencia/Mesa Bruja/mesa.json")) && load(entry("Bruja").scene).anatomy.profile == "female");
    for (auto *card : cards(ProjectKind::Character))
        if (card->project.name == "Bruja") {
            action(card, "hubMove")->trigger();
            break;
        }
    CHECK(hub.tab() == ProjectKind::Base && cards(ProjectKind::Base).size() == 1 && cards(ProjectKind::Character).size() == 1);
    cards(ProjectKind::Base).first()->go->click();
    CHECK(created == 2 && base.endsWith("/Bruja.dgen"));
    // Base of a new character
    Scene given;
    QString path;
    bool agree = false;
    BaseDialog dialog(nullptr, root.path(), root.filePath("Elfo/Elfo.dgen"),
                    [&](const Scene &s, const QString &file) {
                        given = s, path = file;
                        return agree;
                    });
    dialog.show();
    auto *bases = dialog.findChild<QListWidget *>("bases");
    auto *name = dialog.findChild<QLineEdit *>("characterName");
    auto *create = dialog.findChild<QPushButton *>("createBase");
    // The own bases come first, and objects are not offered.
    CHECK(bases->count() == 4 && bases->item(0)->text() == "Bruja" && bases->currentItem()->text() == "Elfo" && !create->isEnabled());
    name->setText("..");
    CHECK(!create->isEnabled());
    // An existing folder is never written over.
    name->setText("Elfo");
    create->click();
    CHECK(path.isEmpty() && dialog.isVisible());
    bases->setCurrentRow(1);
    name->setText("  Mago: gris ");
    create->click();
    CHECK(path == root.filePath("Mago- gris/Mago- gris.dgp") && given.anatomy.profile == "male" && dialog.isVisible());
    agree = true;
    create->click();
    CHECK(dialog.result() == QDialog::Accepted);
    // A new base: measures over a body, and the original stays as it was.
    Scene made;
    BodyDialog shape(nullptr, root.path(), [&](const Scene &s, const QString &file) {
        made = s, path = file;
        return true;
    });
    shape.show();
    const auto measure = [&](const char *key) { return shape.character().anatomy.params[key].toDouble(); };
    auto *height = shape.findChild<QSlider *>("measure_height");
    const double waist = measure("waist");
    height->setValue(30);
    CHECK(QTest::qWaitFor([&] { return measure("height") == 160; }, 5000));
    shape.findChild<QToolButton *>("type_sturdy")->click();
    CHECK(measure("waist") == waist + 16 && measure("height") == 160);
    shape.findChild<QToolButton *>("type_original")->click();
    CHECK(measure("waist") == waist && measure("height") == 160);
    auto *source = shape.findChild<QComboBox *>("bodySource");
    source->setCurrentIndex(source->findData(root.filePath("Bruja/Bruja.dgen")));
    CHECK(shape.character().anatomy.profile == "female" && !shape.findChild<QPushButton *>("saveBase")->isEnabled());
    height->setValue(20);
    shape.findChild<QLineEdit *>("characterName")->setText("Joven");
    shape.findChild<QPushButton *>("saveBase")->click(); // Before the preview catches up
    CHECK(shape.result() == QDialog::Accepted && path == root.filePath("Joven/Joven.dgp"));
    CHECK(made.anatomy.params["height"].toDouble() == 150 && motionReady(made) && load(root.filePath("Bruja/Bruja.dgen")).anatomy.params["height"].toDouble() != 150);
    // A base with more scenes shows and opens only the working one.
    CHECK(QFile::copy(entry("Bruja").scene, root.filePath("Bruja/Vieja.dgen")));
    setProjectKind(root.filePath("Bruja"), ProjectKind::Base);
    hub.reload();
    auto *witch = cards(ProjectKind::Base).first();
    CHECK(witch->project.scenes.size() == 2 && witch->scenes->count() == 1 && witch->scenes->isHidden());
    CHECK(witch->scene().endsWith("/Bruja/Bruja.dgen") && !action(witch, "hubRemove"));
    // Only an agreed removal takes the character away, and it can come back from the trash.
    const auto answer = [&](const char *name, const char *id) {
        QTimer::singleShot(0, &hub, [id] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            CHECK(box && box->defaultButton() == box->button(QMessageBox::Cancel));
            (id ? box->findChild<QPushButton *>(id) : box->button(QMessageBox::Cancel))->click();
        });
        hub.remove(entry(name));
    };
    used = root.filePath("Elfo");
    hub.remove(entry("Elfo")); // Open in the editor: it does not even ask
    CHECK(QFile::exists(root.filePath("Elfo/Elfo.dgen")));
    used.clear();
    answer("Elfo", nullptr);
    CHECK(QFile::exists(root.filePath("Elfo/Elfo.dgen")));
    hub.duplicate(entry("Elfo"), "Descartado");
    const auto place = removeProject(entry("Descartado"));
    CHECK(!QFileInfo::exists(root.filePath("Descartado")) && QFile::exists(place + "/Descartado.dgen"));
    hub.duplicate(entry("Elfo"), "Descartado 2");
    answer("Descartado 2", "confirmRemove");
    CHECK(!QFileInfo::exists(root.filePath("Descartado 2")) && cards(ProjectKind::Character).size() == 1);
    const auto trash = QFileInfo(place).dir();
    CHECK(QFile::exists(trash.filePath("Descartado 2/Descartado 2.dgen")));
    for (const auto &gone : {QFileInfo(place).fileName(), QString("Descartado 2")}) {
        QDir(trash.filePath(gone)).removeRecursively();
        QFile::remove(trash.filePath("../info/" + gone + ".trashinfo"));
    }
}
void testTurnaround() {
    Scene s;
    fails([&] { turnaroundFrame(s, "body"); });
    execute(s, {{"command", "strands.create"}, {"profile", "male"}, {"style", "vivo"}});
    fails([&] { turnaroundFrame(s, "feet"); });
    const auto area = figureArea(figure());
    CHECK(area && std::abs(area->top() - .1) < .02 && std::abs(area->bottom() - .9) < .02);
    CHECK(!figureArea(sheet()));
    // The crown and the soles of the drawing land on the ones of the model.
    const auto frame = turnaroundFrame(s, "body"), place = drawingFrame(s, "body", figure());
    const float model = frame.height / 1.16f;
    CHECK(std::abs(place.height * .8f - model) < .03f * model);
    CHECK(std::abs(place.anchor.y() - frame.anchor.y()) < .02f * model);
    // A plain sheet of color has no figure to align, so it fills the window.
    QImage flat(100, 100, QImage::Format_RGB32);
    flat.fill(Qt::gray);
    CHECK(drawingFrame(s, "body", flat).height == frame.height);
    for (const auto &row : turnaroundRows) {
        const auto window = turnaroundFrame(s, row);
        const auto lines = turnaroundLines(s, row);
        for (int i = 0; i < lines.size(); ++i)
            CHECK(std::abs(lines[i].y - window.anchor.y()) <= window.height / 2 && (!i || lines[i].y < lines[i - 1].y));
    }
    s.refs["body_front"].image = sheet();
    s.refs["mask_hair_front"].image = sheet();
    for (const auto &row : turnaroundRows)
        for (const auto &view : turnaroundViews(row))
            placeDrawing(s, row, view, figure());
    CHECK(s.refs["body_front"].image == sheet() && !s.refs.contains("mask_hair_front"));
    for (const QString key : {"front", "side", "sideRight", "back", "face_front", "face_side", "face_sideRight", "hair_front",
                              "hair_side", "hair_sideRight", "hair_back", "face_top", "hair_top", "expression_happy", "expression_closed",
                              "wear_clothes_back", "wear_cape_side", "wear_belt_front", "wear_boots_back"})
        CHECK(s.refs[key].image == figure() && s.refs[key].height > 0);
    CHECK(s.refs.size() == 29);
    fails([&] { drawingKeys("face", "back"); });
    fails([&] { drawingKeys("belt", "side"); });
    // The close-ups of a garment look at its part of the body.
    const auto whole = turnaroundFrame(s, "body"), belt = turnaroundFrame(s, "belt"), boots = turnaroundFrame(s, "boots");
    CHECK(turnaroundFrame(s, "cape").height == whole.height && belt.height < whole.height / 2 && boots.height < whole.height / 2);
    CHECK(boots.anchor.y() < belt.anchor.y() && boots.anchor.y() - boots.height / 2 < whole.anchor.y() - whole.height * .4f);
    // The face alone wins over the one with hair, which stays for the hair.
    placeDrawing(s, "head", "top", figure(Qt::darkBlue));
    placeDrawing(s, "face", "top", figure());
    CHECK(s.refs["face_top"].image == figure() && s.refs["hair_top"].image == figure(Qt::darkBlue));
    // The rows without hair leave it out, and from above only the head is seen.
    const auto haired = turnaroundImage(s, "head", "top", 128), bald = turnaroundImage(s, "face", "top", 128);
    CHECK(haired != bald && figureArea(bald) && figureArea(bald)->width() < .6);
    CHECK(turnaroundImage(s, "face", "front", 128) != turnaroundImage(s, "head", "front", 128));
    CHECK(turnaroundImage(s, "expression", "happy", 128) != turnaroundImage(s, "expression", "closed", 128));
    // A base has no face yet, and its table still opens.
    execute(s, {{"command", "identity.clear"}});
    CHECK(s.anatomy.identity.isEmpty() && !s.anatomy.hair.locks.empty());
    CHECK(!turnaroundImage(s, "expression", "happy", 64).isNull() && figureArea(turnaroundImage(s, "face", "front", 64)));
    execute(s, {{"command", "identity.create"}});
    const auto colors = mainColors(figure(QColor("#c02040")), 4);
    CHECK(!colors.isEmpty() && std::abs(colors.first().red() - 0xc0) < 12 && std::abs(colors.first().green() - 0x20) < 12);
}
void testCutout() {
    // A ring on uneven paper, with a pale eye inside and a gap between locks next to the outline.
    QImage image(400, 400, QImage::Format_RGB32);
    for (int y = 0; y < 400; ++y)
        for (int x = 0; x < 400; ++x)
            image.setPixelColor(x, y, QColor(200 + x / 50, 200 + x / 50, 200 + x / 50));
    {
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#402030"));
        p.drawEllipse(60, 60, 280, 280);
        p.setBrush(QColor(204, 204, 204));
        p.drawEllipse(195, 195, 8, 8); // Eye
        p.drawEllipse(64, 196, 8, 8);  // Gap
        p.drawRect(160, 250, 80, 40);  // Wide gap
    }
    const auto cut = cutout(image);
    CHECK(cut.hasAlphaChannel() && cut.size() == image.size());
    CHECK(!qAlpha(cut.pixel(2, 2)) && !qAlpha(cut.pixel(397, 397)) && !qAlpha(cut.pixel(68, 200)) && !qAlpha(cut.pixel(200, 270)));
    CHECK(qAlpha(cut.pixel(199, 199)) == 255 && cut.pixelColor(150, 150) == QColor("#402030"));
    // The edge keeps the color of the figure instead of a light rim.
    for (int x = 50; x < 70; ++x)
        if (const auto c = cut.pixelColor(x, 170); c.alpha() > 60)
            CHECK(c.green() < 80);
    CHECK(withoutPaper(image) == cut && withoutPaper(image).cacheKey() == withoutPaper(image).cacheKey());
    CHECK(std::abs(figureOnly(image).width() - 280) < 5 && std::abs(figureOnly(image).height() - 280) < 5);
    CHECK(cutout(cut) == cut && withoutPaper({}).isNull());
    CHECK(!onPaper(cut).hasAlphaChannel() && onPaper(cut).pixelColor(2, 2) == QColor(204, 204, 204));
    // Without plain paper there is nothing to take away.
    QImage photo(200, 200, QImage::Format_RGB32);
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
            photo.setPixelColor(x, y, QColor(x, y, (x * 7 + y * 13) % 256));
    CHECK(cutout(photo) == photo);
}
// A short idea becomes a description, and the words of the person stay.
void testWriter(const QDir &root) {
    Network network;
    Scene scene;
    execute(scene, {{"command", "identity.create"}, {"profile", "male"}});
    const auto folder = root.filePath("Descripción");
    const auto answer = [](const QString &tone, const QString &status = "completed") {
        const J parts{{"rostro", "Rostro " + tone}, {"cabello", "Cabello " + tone}, {"vestimenta", "Ropa " + tone}, {"conservar", "Marca " + tone}};
        const J text{{"type", "output_text"}, {"text", QString(QJsonDocument(parts).toJson())}};
        return QJsonDocument(J{{"status", status}, {"output", A{J{{"type", "reasoning"}}, J{{"type", "message"}, {"content", A{text}}}}}}).toJson();
    };
    {
        ReferenceStudio table(nullptr, scene, folder, network);
        table.show();
        auto words = [&](const char *id) { return table.findChild<QPlainTextEdit *>(id); };
        auto *write = table.findChild<QPushButton *>("writeIdea"), *stop = table.findChild<QPushButton *>("stop");
        auto *message = table.findChild<QLabel *>("referenceMessage");
        CHECK(!write->isEnabled());
        words("idea")->setPlainText("Un mago elfo \"viejo\"");
        write->click(); // Without a key nothing goes out
        CHECK(network.calls == 0 && write->isEnabled());
        table.findChild<QLineEdit *>("apiKey")->setText("test-secret");
        words("ideaHair")->setPlainText("Trenza blanca");
        write->click();
        CHECK(network.calls == 1 && network.last->url().path() == "/v1/responses" && !write->isEnabled() && stop->isVisible());
        const auto sent = QJsonDocument::fromJson(network.sent).object();
        CHECK(sent["store"] == QJsonValue(false) && sent["model"] == "gpt-6-luna" && sent["text"].toObject()["format"].toObject()["strict"].toBool());
        const auto asked = sent["input"].toArray().last().toObject()["content"].toString();
        CHECK(asked.contains("elfo \"viejo\"") && asked.contains("Ya escrito, cabello: Trenza blanca") && !asked.contains("Ya escrito, rostro"));
        network.last->complete(200, answer("uno"));
        CHECK(words("ideaFace")->toPlainText() == "Rostro uno" && words("keep")->toPlainText() == "Marca uno");
        CHECK(words("ideaHair")->toPlainText() == "Trenza blanca" && words("idea")->toPlainText().startsWith("Un mago"));
        CHECK(write->text().contains("New AI suggestion") && table.findChild<QPushButton *>("drawOrigin")->isEnabled());
        // Another one replaces only what nobody touched, and it can be undone.
        words("ideaClothes")->setPlainText("Capa verde");
        write->click();
        CHECK(!network.sent.contains("Rostro uno") && network.sent.contains("Capa verde"));
        network.last->complete(200, answer("dos"));
        CHECK(words("ideaFace")->toPlainText() == "Rostro dos" && words("ideaClothes")->toPlainText() == "Capa verde");
        words("ideaFace")->undo();
        CHECK(words("ideaFace")->toPlainText() == "Rostro uno");
        words("ideaFace")->redo();
        // Whatever goes wrong leaves the words alone.
        const auto fails = [&](int status, const QByteArray &body) {
            write->click();
            network.last->complete(status, body);
            CHECK(write->isEnabled() && !stop->isVisible() && words("ideaFace")->toPlainText() == "Rostro dos");
            CHECK(!message->text().contains("test-secret") && !message->text().isEmpty());
        };
        fails(429, "test-secret");
        fails(200, answer("tres", "incomplete"));
        fails(200, "{}");
        fails(200, R"({"status":"completed","output":[{"type":"message","content":[{"type":"refusal","refusal":"test-secret"}]}]})");
        write->click();
        stop->click();
        CHECK(write->isEnabled() && words("ideaFace")->toPlainText() == "Rostro dos");
        table.close();
    }
    // Another day, the table still knows whose words they are.
    ReferenceStudio table(nullptr, scene, folder, network);
    auto *write = table.findChild<QPushButton *>("writeIdea");
    CHECK(write->isEnabled() && write->text().contains("New AI suggestion"));
    for (const char *id : {"ideaFace", "keep"})
        table.findChild<QPlainTextEdit *>(id)->setPlainText("Mío");
    CHECK(!write->isEnabled());
}
// A description, an example that can be changed, and the views that follow the approved one.
void testExample(const QDir &root) {
    Network network;
    Scene scene;
    execute(scene, {{"command", "identity.create"}, {"profile", "male"}});
    const auto folder = root.filePath("Ejemplo");
    {
        ReferenceStudio table(nullptr, scene, folder, network);
        table.guide("Paso");
        table.show();
        auto button = [&](const char *id) { return table.findChild<QPushButton *>(id); };
        auto words = [&](const char *id) { return table.findChild<QPlainTextEdit *>(id); };
        auto *draw = button("drawOrigin"), *advance = button("advance"), *fix = button("fixOrigin");
        CHECK(!draw->isEnabled() && !advance->isEnabled() && !button("originFromModel")->isVisible());
        words("ideaFace")->setPlainText("Ojos dorados.");
        words("ideaHair")->setPlainText("Trenza larga");
        words("ideaClothes")->setPlainText("Capa verde");
        table.findChild<QLineEdit *>("apiKey")->setText("test-secret");
        draw->click();
        // The base travels as a guide, and the words are told apart.
        CHECK(network.calls == 1 && network.sent.count("name=\"image[]\"") == 1);
        CHECK(network.sent.contains("Rostro: Ojos dorados. Cabello: Trenza larga. Vestimenta: Capa verde."));
        auto *bar = table.findChild<QProgressBar *>("drawingProgress");
        CHECK(bar->isVisible() && bar->maximum() == 0); // Nothing to compare the first one with
        network.last->complete(200, response(figure()));
        CHECK(!bar->isVisible());
        CHECK(network.calls == 1 && advance->isEnabled() && draw->text().contains("New example") && !fix->isEnabled());
        words("exampleFixes")->setPlainText("sin capa");
        fix->click();
        CHECK(network.calls == 2 && network.sent.contains("sin capa"));
        CHECK(bar->isVisible() && bar->maximum() == 1000 && bar->value() <= 950);
        network.last->complete(200, response(figure(Qt::darkBlue)));
        // The first example comes back.
        auto *gallery = table.findChild<QListWidget *>("examples");
        CHECK(gallery->count() == 2 && gallery->currentRow() == 1 && gallery->isVisible());
        gallery->setCurrentRow(0);
        CHECK(tableOrigin(folder) == figure());
        // Liking it draws the fronts and stops there.
        advance->click();
        CHECK(network.calls == 4 && bar->isVisible());
        network.all[2]->complete(200, response(figure()));
        CHECK(bar->value() >= 500 && bar->value() < 1000); // One of two
        network.all[3]->complete(200, response(figure()));
        CHECK(network.calls == 4 && advance->text().contains("8 images") && table.isVisible());
        // Three rounds, because the face without hair follows its front, and the expressions follow the face.
        int from = 4;
        for (int count : {8, 3, 5, 4, 6}) {
            advance->click();
            CHECK(network.calls == from + count && network.sent.contains(count == 4 || count == 6 ? "Estudio de una sola prenda" : "sin nada de cabello"));
            for (int i = from + count - 1; i >= from; --i) // In any order
                network.all[i]->complete(200, response(figure()));
            from += count;
        }
        // The last one is a side of the boots: example, their front, the dressed body from there and the model.
        CHECK(network.sent.contains("el calzado de cerca") && network.sent.count("name=\"image[]\"") == 4);
        CHECK(!bar->isVisible() && advance->text() == "Create character");
        // Another example asks for its own views, and going back keeps the ones that were drawn.
        gallery->setCurrentRow(1);
        auto *board = dynamic_cast<ReferenceBoard *>(table.findChild<QWidget *>("referenceBoard"));
        CHECK(advance->text().contains("2 images") && board->cells[0].note == "new example");
        gallery->setCurrentRow(0);
        CHECK(advance->text() == "Create character");
        table.close();
    }
    ReferenceStudio table(nullptr, scene, folder, network);
    CHECK(table.findChild<QListWidget *>("examples")->count() == 2 && table.drawings().size() == 28);
    CHECK(table.findChild<QPlainTextEdit *>("ideaHair")->toPlainText() == "Trenza larga");
}
void testStudio(const QDir &root) {
    Network network;
    Scene scene;
    execute(scene, {{"command", "identity.create"}, {"profile", "female"}});
    const auto folder = root.filePath("Mesa");
    CHECK(figure().save(root.filePath("origen.png")));
    {
        ReferenceStudio table(nullptr, scene, folder, network);
        table.show();
        auto button = [&](const char *id) { return table.findChild<QPushButton *>(id); };
        auto *advance = button("advance"), *redo = button("redoView"), *fix = button("fixView");
        auto *board = dynamic_cast<ReferenceBoard *>(table.findChild<QWidget *>("referenceBoard"));
        auto *fixes = table.findChild<QPlainTextEdit *>("fixes");
        CHECK(board && !advance->isEnabled() && !QDir(folder).exists());
        table.showStep(1); // no origin yet
        CHECK(!board->isVisible());
        table.openOrigin(root.filePath("falta.png"));
        CHECK(!advance->isEnabled());
        table.openOrigin(root.filePath("origen.png"));
        CHECK(advance->isEnabled() && network.calls == 0);
        CHECK(advance->text().contains("Approve") && advance->text().contains("2 images"));
        advance->click(); // without a key nothing goes out
        QApplication::processEvents();
        CHECK(board->isVisible() && advance->text().contains("2 images") && network.calls == 0);
        CHECK(!board->cells[0].model.isNull() && board->cells[5].model != board->cells[6].model);
        // The other views wait for their front.
        QTest::mouseClick(board, Qt::LeftButton, {}, board->cellRect(1).center());
        CHECK(board->selected == 1 && !redo->isEnabled());
        advance->click(); // without a key nothing goes out
        CHECK(network.calls == 0 && advance->isEnabled());
        table.findChild<QLineEdit *>("apiKey")->setText("test-secret");
        advance->click();
        CHECK(network.calls == 2 && !advance->isEnabled() && board->cells[0].busy && board->cells[5].busy);
        CHECK(network.sent.count("name=\"image[]\"") == 2); // origin and model
        CHECK(!board->grab().isNull());
        network.all[1]->complete(200, response(figure()));
        CHECK(board->cells[0].busy && !board->cells[5].busy && !advance->isEnabled());
        network.all[0]->complete(200, response(figure()));
        CHECK(network.calls == 2 && advance->text().contains("8 images") && redo->isEnabled());
        advance->click();
        CHECK(network.calls == 10 && network.sent.count("name=\"image[]\"") == 3); // and the front
        // Too many at once: that one is asked again. Any other error only leaves its view missing.
        network.all[7]->complete(429, R"({"error":{"code":"rate_limit_exceeded"}})", "1");
        CHECK(board->cells[7].busy && board->cells[7].seconds < 0);
        for (int i : {3, 4, 5})
            network.all[i]->complete(429, "test-secret");
        network.all[6]->complete(200, response(figure()));
        for (int i : {2, 8, 9})
            network.all[i]->complete(200, response(figure()));
        CHECK(!advance->isEnabled() && QTest::qWaitFor([&] { return network.calls == 11; }));
        network.last->complete(200, response(figure()));
        CHECK(advance->text().contains("3 images") && !board->cells[1].drawing.isNull() && !board->cells[7].drawing.isNull());
        // Stopping also forgets the ones that were waiting.
        advance->click();
        CHECK(network.calls == 14);
        network.last->complete(429, R"({"error":{"code":"rate_limit_exceeded"}})", "1");
        button("stop")->click();
        CHECK(advance->isEnabled() && !button("stop")->isVisible() && !board->cells[2].busy);
        QTest::qWait(1200);
        CHECK(network.calls == 14);
        for (int i : {2, 3, 4})
            table.openDrawing(i, root.filePath("origen.png"));
        CHECK(advance->text().contains("Complete face") && advance->text().contains("3 images") && board->page == 0);
        for (int i : {10, 11, 12})
            table.openDrawing(i, root.filePath("origen.png"));
        // The expressions are in the other page, which opens by itself.
        auto *pages = table.findChild<QTabBar *>("boardPages");
        CHECK(pages->tabText(0) == "Hair and body" && pages->tabText(1).contains("5 missing"));
        advance->click();
        CHECK(network.calls == 19 && board->page == 1 && pages->currentIndex() == 1 && board->cells[board->selected].view == "happy");
        for (int i = 14; i < 19; ++i)
            network.all[i]->complete(200, response(figure()));
        QTest::keyClick(board, Qt::Key_Up);
        CHECK(board->selected == board->cellOf("face"));
        pages->setCurrentIndex(0);
        CHECK(board->selected == 0 && board->page == 0);
        // The page at sight goes first, and a garment that the character does not wear is not asked.
        CHECK(advance->text().contains("Draw garments") && advance->text().contains("4 images"));
        pages->setCurrentIndex(2);
        CHECK(board->cells[board->selected].row == "clothes" && pages->tabText(2).contains("10 missing"));
        auto *cape = table.findChild<QCheckBox *>("wears_cape");
        CHECK(cape && cape->isVisible());
        cape->click();
        CHECK(advance->text().contains("3 images") && pages->tabText(2).contains("7 missing") && board->cells[board->cellOf("cape")].note == "not worn");
        for (int i = 0; i < board->cells.size(); ++i)
            if (isGarment(board->cells[i].row) && board->cells[i].row != "cape")
                table.openDrawing(i, root.filePath("origen.png"));
        CHECK(pages->tabText(2) == "Garments");
        pages->setCurrentIndex(0);
        CHECK(!cape->isVisible() && board->selected == 0);
        CHECK(advance->text() == "Apply to model");
        // Marks on the drawing travel as a second image.
        QTest::mouseClick(board, Qt::LeftButton, {}, board->cellRect(0).center());
        CHECK(!fix->isEnabled());
        button("closeUpButton")->click();
        QApplication::processEvents();
        auto *plate = dynamic_cast<MarkPlate *>(table.findChild<QWidget *>("closeUp"));
        CHECK(plate && plate->isVisible());
        const auto area = plate->target();
        const auto a = (area.topLeft() + QPointF(area.width() * .2, area.height() * .2)).toPoint(),
                   b = (area.topLeft() + QPointF(area.width() * .5, area.height() * .5)).toPoint();
        QTest::mousePress(plate, Qt::LeftButton, {}, a);
        QTest::mouseMove(plate, b);
        QTest::mouseRelease(plate, Qt::LeftButton, {}, b);
        CHECK(plate->marks.size() == 1 && plate->annotated() != plate->image);
        fixes->setPlainText("1: sin guante");
        fix->click();
        CHECK(network.calls == 20 && network.sent.count("name=\"image[]\"") == 2 && network.sent.contains("sin guante"));
        network.last->complete(200, response(figure(Qt::darkBlue)));
        auto *versions = table.findChild<QListWidget *>("versions");
        CHECK(versions->count() == 2 && versions->currentRow() == 1 && plate->marks.isEmpty());
        // The views of the first front are told apart, and the first version comes back.
        CHECK(!board->cells[1].note.isEmpty() && !board->cells[9].note.isEmpty() && board->cells[6].note.isEmpty());
        // Fixing one of them does not bring it to the new front.
        QTest::mouseClick(plate, Qt::RightButton, {}, a);
        button("closeUpButton")->click();
        QApplication::processEvents();
        QTest::mouseClick(board, Qt::LeftButton, {}, board->cellRect(1).center());
        fixes->setPlainText("más larga");
        fix->click();
        network.last->complete(200, response(figure()));
        CHECK(network.calls == 21 && versions->count() == 2 && !board->cells[1].note.isEmpty());
        QTest::mouseClick(board, Qt::LeftButton, {}, board->cellRect(0).center());
        versions->setCurrentRow(0);
        CHECK(board->cells[1].note.isEmpty() && board->cells[0].drawing == figure());
        versions->setCurrentRow(1);
        table.close();
        CHECK(table.result() == QDialog::Rejected);
    }
    {
        ReferenceStudio guided(nullptr, scene, folder, network);
        auto *skip = guided.findChild<QPushButton *>("skipDrawings");
        guided.show();
        CHECK(!skip->isVisible());
        guided.guide("Paso");
        CHECK(skip->isVisible() && skip->text().contains("these drawings"));
        CHECK(guided.findChild<QPushButton *>("advance")->text() == "Create character");
        skip->click();
        CHECK(guided.result() == QDialog::Accepted && guided.drawings().size() == 25);
        CHECK(tableOrigin(folder) == figure() && tableOrigin(root.filePath("falta")).isNull());
    }
    // The table comes back as it was, and gives only what is ticked.
    ReferenceStudio table(nullptr, scene, folder, network);
    auto *board = dynamic_cast<ReferenceBoard *>(table.findChild<QWidget *>("referenceBoard"));
    CHECK(table.drawings().size() == 25 && board->cells[0].drawing == figure(Qt::darkBlue));
    table.showStep(2);
    table.findChild<QCheckBox *>("use_head_back")->setChecked(false);
    CHECK(table.drawings().size() == 24 && !table.findChild<QCheckBox *>("wears_cape")->isChecked());
    table.findChild<QPlainTextEdit *>("keep")->setPlainText("broche hexagonal");
    table.findChild<QPushButton *>("advance")->click();
    CHECK(table.result() == QDialog::Accepted && scene.refs.isEmpty() && network.calls == 21);
    QFile memory(QDir(folder).filePath("mesa.json"));
    CHECK(memory.open(QIODevice::ReadOnly));
    const auto text = memory.readAll();
    CHECK(text.contains("broche hexagonal") && !text.contains("test-secret"));
}
void testKeyring(const QString &step) {
    // Only run against the disposable Secret Service started by keyring.sh.
    CHECK(!qgetenv("GENESIS_TEST_BUS").isEmpty() &&
          qgetenv("GENESIS_TEST_BUS") == qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    Network network;
    Scene scene;
    ReferenceDialog dialog(nullptr, scene, {}, "body", {}, network);
    auto *key = dialog.findChild<QLineEdit *>("apiKey");
    auto *save = dialog.findChild<QPushButton *>("saveKey");
    auto *forget = dialog.findChild<QPushButton *>("forgetKey");
    auto *generate = dialog.findChild<QPushButton *>("generate");
    CHECK(key->text().isEmpty() && !save->isEnabled());
    if (step == "save") {
        CHECK(forget->isHidden());
        key->setText("invalid token");
        CHECK(!save->isEnabled());
        key->setText("test-secret");
        save->click();
        CHECK(QTest::qWaitFor([&] { return !forget->isHidden(); }));
        CHECK(key->text().isEmpty() && network.calls == 0);
    } else if (step == "reuse") {
        CHECK(!forget->isHidden());
        dialog.findChild<QPlainTextEdit *>()->setPlainText("Test");
        generate->click();
        CHECK(QTest::qWaitFor([&] { return network.calls == 1; }));
        CHECK(key->text().isEmpty());
        network.last->abort();
        QTimer::singleShot(0, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Yes)->click();
        });
        forget->click();
        CHECK(QTest::qWaitFor([&] { return forget->isHidden(); }));
    } else {
        CHECK(step == "removed" && forget->isHidden());
        dialog.findChild<QPlainTextEdit *>()->setPlainText("Test");
        generate->click();
        CHECK(generate->isEnabled() && network.calls == 0);
    }
}
void testAtlas() {
    QWidget parent;
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    const auto keys = s.motion.keys;
    auto r = runAtlasJob(&parent, s, {{"command", "atlas.weights"}});
    CHECK(r["vertices"].toInt() > 0 && s.motion.preserveVolume && s.motion.keys == keys);
    bool rejected = false;
    try {
        runAtlasJob(&parent, s, {{"command", "atlas.build"}});
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected && s.motion.preserveVolume);
    bool found = false, simulated = false;
    QTimer::singleShot(0, [&] {
        if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            for (auto *combo : dialog->findChildren<QComboBox *>()) {
                if (combo->count() == 31) {
                    combo->setCurrentIndex(30);
                    found = combo->currentText().contains("Dedos de los pies");
                }
            }
            auto box = dialog->findChild<QGroupBox *>("atlasFit");
            auto sim = dialog->findChild<QPushButton *>("simulateRegion");
            auto apply = dialog->findChild<QPushButton *>("applyRegion");
            if (box && sim && apply && !sim->isEnabled() && !apply->isEnabled()) {
                auto zones = box->findChild<QComboBox *>();
                zones->setCurrentIndex(zones->findData(25));
                sim->click();
                simulated = simulated && apply->isEnabled();
                box->findChild<QSpinBox *>()->setValue(1);
                simulated = simulated && !apply->isEnabled();
            }
            dialog->accept();
        }
    });
    openAtlas(&parent, s, {}, [&](J j) {
        simulated = j["command"] == "atlas.fitRegion" && j["zone"] == 25 && j["preview"].toBool();
        A rows{A{80, 82, 81}, A{70, 76, 72}};
        return J{{"views", A{1, 2}}, {"profilesMm", A{rows, rows}}, {"improved", true}, {"safe", true}};
    });
    CHECK(simulated);
    CHECK(found);
}
} // namespace
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir temp;
    try {
        CHECK(temp.isValid());
        app.setOrganizationName("GenesisTests");
        app.setApplicationName("ReferenceTests");
        if (argc == 2) {
            testKeyring(QString::fromLocal8Bit(argv[1]));
            return 0;
        }
        testAtlas();
        testProtocol();
        testDialog(QDir(temp.path()));
        testScene(temp.filePath("RoundTrip.dgen"));
        CHECK(QDir(temp.path()).mkpath("Personajes"));
        testCharacter(QDir(temp.filePath("Personajes")));
        testHub(QDir(QDir(temp.path()).canonicalPath() + "/Inicio"));
        testTurnaround();
        testCutout();
        testStudio(QDir(temp.path()));
        testExample(QDir(temp.path()));
        testWriter(QDir(temp.path()));
        std::cout << "OK references (offline)\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
