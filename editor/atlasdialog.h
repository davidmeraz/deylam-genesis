#pragma once
#include "scene.h"
#include <functional>
class QWidget;
namespace deylam {
void openAtlas(QWidget *, const Scene &, QString project, std::function<J(J)> run);
}
