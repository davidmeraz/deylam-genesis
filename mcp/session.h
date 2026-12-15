#pragma once
#include "scene.h"
#include <functional>

namespace deylam {
using PreviewStep = std::function<void(const Scene &, QString)>;
using McpHandler = std::function<QByteArray(const QByteArray &)>;
McpHandler mcpSession(QString root, PreviewStep publish = {});
void applyEdits(Scene &, const A &, const PreviewStep &);
} // namespace deylam
