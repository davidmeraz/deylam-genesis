#pragma once
#include "scene.h"
class QWidget;
namespace deylam {
// Return an explicit action to the normal editor command/undo path.
J reviewMotion(QWidget *parent, const Scene &);
} // namespace deylam
