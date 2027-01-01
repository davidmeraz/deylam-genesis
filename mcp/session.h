#pragma once
#include "references/intelligence.h"
#include <functional>

namespace deylam {
using PreviewStep = std::function<void(const Scene &, QString)>;
using McpHandler = std::function<QByteArray(const QByteArray &)>;
struct EditorHooks {
    std::function<Scene(QString)> read;
    std::function<void(const Scene &, QString, J)> commit;
    std::function<QImage()> capture;
    std::function<QList<QImage>(const Scene *)> turntable;
    std::function<J()> status;
    std::function<Comparison(bool)> compareHands, compareFeet, compareTorso, compareHeadNeck,
        compareArms, compareLegs;
};
McpHandler mcpSession(QString root, PreviewStep publish = {}, McpHandler forward = {});
McpHandler editorSession(QString root, EditorHooks hooks);
void applyEdits(Scene &, const A &, const PreviewStep &);
// Folder of the user's projects, created when missing. GENESIS_PROJECTS replaces the default,
// "Genesis Projects" inside the documents folder. The editor and the MCP server must agree on it.
QString projectsDirectory();
} // namespace deylam
