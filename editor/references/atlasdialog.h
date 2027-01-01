#pragma once
#include "scene.h"
#include <functional>
class QWidget;
namespace deylam {
J runAtlasJob(QWidget *, Scene &, J);
void openAtlas(QWidget *, const Scene &, QString project, std::function<J(J)> run);
} // namespace deylam
