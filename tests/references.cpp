#include "atlasdialog.h"
#include "referencedialog.h"
#include "references.h"
#include "sunburst.h"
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
    void complete(int status, QByteArray response) {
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
};

struct Network : QNetworkAccessManager {
    Reply *last = nullptr;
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
        std::cout << "OK references (offline)\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
