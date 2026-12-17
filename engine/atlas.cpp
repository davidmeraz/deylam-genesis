#include "atlas.h"
#include "intelligence.h"
#include <QDir>
namespace deylam {
const QStringList atlasFolders{"01_Cuerpo_completo",
                               "02_Cabeza",
                               "03_Rostro",
                               "04_Orejas",
                               "05_Cuello",
                               "06_Claviculas",
                               "07_Hombros",
                               "08_Axilas",
                               "09_Pecho",
                               "10_Espalda",
                               "11_Abdomen",
                               "12_Cintura",
                               "13_Brazos",
                               "14_Codos",
                               "15_Antebrazos",
                               "16_Munecas",
                               "17_Manos",
                               "18_Dedos_de_las_manos",
                               "19_Pelvis",
                               "20_Caderas",
                               "21_Gluteos",
                               "22_Ingle",
                               "23_Piernas_completas",
                               "24_Muslos",
                               "25_Rodillas",
                               "26_Pantorrillas",
                               "27_Espinillas",
                               "28_Tobillos",
                               "29_Talones",
                               "30_Pies",
                               "31_Dedos_de_los_pies"};
const QStringList atlasLabels{"Cuerpo completo",
                              "Cabeza",
                              "Rostro",
                              "Orejas",
                              "Cuello",
                              "Clavículas",
                              "Hombros",
                              "Axilas",
                              "Pecho",
                              "Espalda",
                              "Abdomen",
                              "Cintura",
                              "Brazos",
                              "Codos",
                              "Antebrazos",
                              "Muñecas",
                              "Manos",
                              "Dedos de las manos",
                              "Pelvis",
                              "Caderas",
                              "Glúteos",
                              "Pliegue inguinal",
                              "Piernas completas",
                              "Muslos",
                              "Rodillas",
                              "Pantorrillas",
                              "Espinillas",
                              "Tobillos",
                              "Talones",
                              "Pies",
                              "Dedos de los pies"};
QString atlasKey(int zone) {
    require(zone >= 1 && zone <= atlasFolders.size(), "Zona de anatomía desconocida");
    return QString("atlas_%1").arg(zone, 2, 10, QChar('0'));
}
namespace {
J importAtlas(Scene &s, const J &j) {
    const QDir dir(j["path"].toString());
    require(!j["path"].toString().isEmpty() && dir.exists(), "Selecciona la carpeta referencia");
    auto refs = s.refs;
    auto loadImage = [&](QString name) {
        try {
            return readPlate(dir.filePath(name));
        } catch (const std::exception &e) {
            throw std::runtime_error((name + " · " + e.what()).toStdString());
        }
    };
    for (int i = 0; i < atlasFolders.size(); ++i) {
        auto sheet = loadImage(atlasFolders[i] + "/Lamina.png");
        if (std::max(sheet.width(), sheet.height()) > 1600)
            sheet = sheet.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        refs[atlasKey(i + 1)].image = sheet;
    }
    auto views = plateNames;
    views << "top";
    for (int i = 0; i < views.size(); i++) {
        Reference r;
        r.image = loadImage(atlasFolders.first() + QString("/Vista-0%1.png").arg(i + 1));
        refs["body_" + views[i]] = r;
    }
    s.refs = refs;
    s.atlas = {};
    return {{"zones", atlasFolders.size()}, {"views", views.size()}};
}
} // namespace
J atlasCommand(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    if (cmd == "atlas.import")
        return importAtlas(s, j);
    throw std::runtime_error("Comando de atlas desconocido");
}
} // namespace deylam
