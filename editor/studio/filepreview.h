#pragma once
#include <QString>
class QVulkanInstance;
namespace deylam {
// Returns true only when the user chooses to continue in the editor.
bool previewFile(QVulkanInstance &, const QString &file, const QString &character);
} // namespace deylam
