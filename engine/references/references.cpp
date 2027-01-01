#include "references/references.h"
#include "anatomy/anatomy.h"
#include "appearance/identity.h"
#include "appearance/strands.h"

namespace deylam {
QStringList referenceViews(const QString &target) {
    if (target == "face")
        return {"front", "side", "sideRight", "top"};
    if (target == "hair" || target == "body" || target == "general")
        return sheetViews + QStringList{"sideRight", "sheet"};
    return {};
}

QRect referenceCell(QSize size, const QString &view, int splitY, int splitX) {
    require(splitY >= 10 && splitY <= 90 && splitX >= 10 && splitX <= 90, "División de lámina inválida");
    require(sheetViews.contains(view), "Vista de lámina desconocida");
    const int w = size.width(), h = size.height();
    const int x = w * splitX / 100, y = qRound(h * splitY / 100.);
    require(x > 0 && x < w && y > 0 && y < h, "La lámina debe contener cuatro vistas");
    const bool left = view == "front" || view == "back";
    const bool top = view == "front" || view == "side";
    return {left ? 0 : x, top ? 0 : y, left ? x : w - x, top ? y : h - y};
}

void applyReference(Scene &s, const QString &target, const QString &view, const QImage &image,
                    int splitY, int splitX) {
    require(referenceViews(target).contains(view), "Destino o vista de referencia incorrectos");
    require(!image.isNull(), "Imagen de referencia vacía");
    const bool portrait = target == "hair" || target == "face";
    if (portrait)
        require(nativeBody(s) && currentMaster(s), "El retrato necesita una base nativa vinculada");

    auto refs = s.refs;
    auto add = [&](const QString &side, const QImage &part) {
        require(!part.isNull(), "No se pudo extraer la vista");
        Reference r;
        r.image = part;
        if (portrait) {
            const float height = s.anatomy.params["height"].toDouble() * .01f;
            if (target == "face") {
                const float head = height / s.anatomy.params["heads"].toDouble();
                r.anchor = {0, height - .69f * head, 0};
                r.height = 1.53f * head;
            } else {
                const float unit = headUnit(s.anatomy);
                r.height = 350 * unit * part.height() / part.width();
                r.anchor = {0, height - 110 * unit, 0};
                refs.remove("mask_hair_" + side);
            }
        } else if (target == "general" || !nativeBody(s)) {
            r.anchor = s.cam.target;
            r.height = s.cam.span / 1.28f;
        }
        refs[(target == "general" ? QString{} : target + "_") + side] = r;
    };
    if (view == "sheet") {
        for (const auto &side : sheetViews)
            add(side, image.copy(referenceCell(image.size(), side, splitY, splitX)));
    } else {
        add(view, image);
    }
    s.refs = std::move(refs);
}
} // namespace deylam
