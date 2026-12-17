#include "atlas.h"
#include <QDir>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QPainter>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Atlas line %1").arg(__LINE__))
int main(int argc, char **argv) {
    try {
        QTemporaryDir temp;
        CHECK(temp.isValid());
        QDir root(argc > 1 ? QString::fromLocal8Bit(argv[1]) : temp.path());
        Scene s;
        J import{{"command", "atlas.import"}, {"path", root.path()}};
        if (argc == 1) {
            QImage img(300, 300, QImage::Format_RGB32);
            img.fill(Qt::black);
            for (auto folder : atlasFolders) {
                CHECK(root.mkdir(folder));
                CHECK(img.save(root.filePath(folder + "/Lamina.png")));
            }
            try {
                execute(s, import);
                CHECK(false);
            } catch (const std::runtime_error &e) {
                CHECK(QString(e.what()).contains("Vista-01"));
            }
            CHECK(s.refs.empty());
            for (int n = 1; n <= 4; n++) {
                CHECK(img.save(root.filePath(atlasFolders.first() + QString("/Vista-0%1.png").arg(n))));
            }
        }
        CHECK(execute(s, import)["zones"] == 31);
        CHECK(s.refs.size() == 35);
        for (int n = 1; n <= 31; n++)
            CHECK(!s.refs.value(atlasKey(n)).image.isNull());
        auto path = temp.filePath("atlas.dgen");
        save(s, path, {});
        auto restored = load(path);
        CHECK(restored.refs.size() == s.refs.size());
        std::cout << "OK atlas\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
