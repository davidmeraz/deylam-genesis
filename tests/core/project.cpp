#include "studio/recovery.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Project line %1").arg(__LINE__))
namespace {
QMap<QString, QByteArray> entries(const QString &path) {
    QMap<QString, QByteArray> files;
    std::unique_ptr<archive, decltype(&archive_read_free)> in(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(in.get());
    CHECK(archive_read_open_filename(in.get(), path.toUtf8(), 10240) == ARCHIVE_OK);
    for (archive_entry *e; archive_read_next_header(in.get(), &e) == ARCHIVE_OK;) {
        QByteArray data(archive_entry_size(e), Qt::Uninitialized);
        CHECK(archive_read_data(in.get(), data.data(), data.size()) == data.size());
        files[archive_entry_pathname(e)] = data;
    }
    return files;
}
void pack(const QString &path, const QMap<QString, QByteArray> &files) {
    std::unique_ptr<archive, decltype(&archive_write_free)> out(archive_write_new(), archive_write_free);
    archive_write_set_format_zip(out.get());
    CHECK(archive_write_open_filename(out.get(), path.toUtf8()) == ARCHIVE_OK);
    for (auto it = files.begin(); it != files.end(); ++it) {
        auto *e = archive_entry_new();
        archive_entry_set_pathname(e, it.key().toUtf8());
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0644);
        archive_entry_set_size(e, it->size());
        CHECK(archive_write_header(out.get(), e) == ARCHIVE_OK);
        CHECK(archive_write_data(out.get(), it->data(), it->size()) == it->size());
        archive_entry_free(e);
    }
    CHECK(archive_write_close(out.get()) == ARCHIVE_OK);
}
QImage picture(QColor color) {
    QImage image(64, 48, QImage::Format_ARGB32);
    image.fill(color);
    QPainter(&image).drawLine(0, 0, 63, 47);
    return image;
}
// Drawings that did not change keep the bytes of the file. The others are written again.
void drawings() {
    QTemporaryDir dir;
    const auto source = dir.filePath("source.dgen"), copy = dir.filePath("copy.dgen");
    const QString front = "references/front.png", side = "references/side.png";
    Scene s;
    s.append(primitive("cube"));
    s.refs["front"].image = picture(Qt::green);
    s.refs["side"].image = picture(Qt::blue);
    save(s, source, {});
    // The same pixels without compression, as another program would write them.
    auto files = entries(source);
    for (const auto &key : {front, side}) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        CHECK(QImage::fromData(files[key]).save(&buffer, "PNG", 100) && bytes != files[key]);
        files[key] = bytes;
    }
    pack(source, files);

    auto loaded = load(source);
    save(loaded, copy, {});
    auto written = entries(copy);
    CHECK(written[front] == files[front] && written[side] == files[side]);
    // An undo step is a copy of the scene and shares the drawing.
    const auto before = loaded;
    QPainter(&loaded.refs["front"].image).fillRect(0, 0, 20, 20, Qt::red);
    save(loaded, copy, {});
    written = entries(copy);
    CHECK(QImage::fromData(written[front]).pixelColor(5, 10) == Qt::red);
    CHECK(QImage::fromData(written[front]).size() == QSize(64, 48) && written[side] == files[side]);
    save(before, copy, {});
    CHECK(entries(copy)[front] == files[front]);
    // A drawing that moves to another view keeps its own pixels.
    loaded.refs["back"].image = before.refs["side"].image;
    loaded.refs["side"].image = picture(Qt::yellow);
    save(loaded, copy, {});
    const auto moved = load(copy);
    CHECK(moved.refs["back"].image.pixelColor(40, 2) == Qt::blue);
    CHECK(moved.refs["side"].image.pixelColor(40, 2) == Qt::yellow);
}
// Copies outlive a session that did not close, and only then.
void recovery() {
    QTemporaryDir dir;
    const auto root = dir.filePath("recovery"), project = dir.filePath("Elf.dgen");
    Scene s;
    s.append(primitive("cube"));
    save(s, project, {});
    const auto original = entries(project);
    s.append(primitive("sphere"));
    const auto now = QDateTime::currentDateTime();
    Recovery next(root);
    {
        Recovery lost(root);
        lost.write(s, {{}, project, now, false});
        lost.write(s, {{}, {}, now.addSecs(-60), true});
        CHECK(next.abandoned().isEmpty()); // Its editor is still open
    }
    CHECK(entries(project) == original);
    auto copies = next.abandoned();
    CHECK(copies.size() == 2 && copies[0].project == project && !copies[0].objects &&
          copies[0].saved == now && copies[1].project.isEmpty() && copies[1].objects);
    CHECK(load(copies[0].file).stats() == s.stats());
    // Recovered work stays protected by the session that opened it.
    next.adopt(copies[0]);
    CHECK(!QFile::exists(copies[0].file) && next.abandoned().size() == 1);
    Recovery::discard(copies[1]);
    CHECK(next.abandoned().isEmpty());
    CHECK(QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() == 1);
    next.clear(false);
    // A closed session leaves nothing behind, and one without details still recovers.
    { Recovery clean(root); }
    CHECK(QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() == 1);
    QDir(root).mkdir("old");
    save(s, root + "/old/character.dgen", {});
    copies = next.abandoned();
    CHECK(copies.size() == 1 && copies[0].project.isEmpty() && copies[0].saved.isValid());
}
} // namespace
int main() {
    try {
        drawings();
        recovery();
        std::cout << "OK Unchanged drawings keep their bytes, edited and moved drawings are written again\n";
        std::cout << "OK Recovery copies, sessions in use, adoption and cleaning\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
