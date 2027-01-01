#pragma once
#include "scene.h"

namespace deylam {
// Count uncompressed bytes on both sides of the Genesis archive.
class ProjectSize {
    static constexpr qint64 mib = 1024 * 1024;
    qint64 total = 0;

public:
    void add(qint64 bytes) {
        require(bytes >= 0, "Tamaño de entrada inválido");
        require(bytes <= 256 * mib, "Un archivo interno del proyecto supera los 256 MiB sin comprimir");
        require(total + bytes <= 512 * mib, "El proyecto supera los 512 MiB sin comprimir");
        total += bytes;
    }
};
} // namespace deylam
