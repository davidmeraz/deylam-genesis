#pragma once
#include <QString>
class QWidget;
class QVulkanInstance;
namespace deylam {
void showAnimationStudio(QWidget *, QVulkanInstance *, const QString &folder, const QString &file = {});
}
