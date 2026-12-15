#include "master.h"
#include "topology.h"
#include <iostream>
#include <QJsonDocument>
using namespace deylam;
#define CHECK(x) require((x), QString("Anatomy line %1").arg(__LINE__))
int main() {
    try {
        Mesh male = bodyMaster(false), female = bodyMaster(true);
        CHECK(male.faces == female.faces && male.points != female.points);
        for (auto &m : {male, female}) {
            double balance = 0;
            for (auto p : m.points)
                balance += p.x();
            CHECK(std::abs(balance) < .001);
            auto report = topologyStats(m);
            std::cout << QJsonDocument(report).toJson(QJsonDocument::Compact).toStdString() << "\n";
            CHECK(report["boundary"] == 0 && report["nonManifold"] == 0 && report["orientation"] == 0);
            CHECK(report["quads"].toInt() == m.faces.size());
            Mesh copy = m;
            auto validation = copy.update();
            CHECK(validation["isolated"] == 0 && validation["degenerate"] == 0);
            CHECK(m.points.size() - report["edges"].toInt() + m.faces.size() == 2);
        }
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
