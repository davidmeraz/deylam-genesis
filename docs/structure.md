# Estructura de Deylam Genesis

[Inicio](../README.md) · [Guías](../README.md#guías) · [Comandos](commands.md)

## Dónde hacer un cambio

| Área | Código | Prueba relacionada |
|---|---|---|
| Escena, importación y guardado | `engine/scene.h`, `engine/scene.cpp`, `engine/project/` | `project`, `pieces` |
| Cuerpo, manos y pies | `engine/anatomy/` | `anatomy`, `hands`, `feet` |
| Escultura, topología y objetos | `engine/modeling/` | `sculpt`, `topology` |
| Rostro, pelo e iluminación | `engine/appearance/` | `identity`, `strands`, `celestial` |
| Prendas y simulación de tela | `engine/wardrobe/` | `atelier` |
| Esqueleto y deformación | `engine/rig/` | `rig`, `footrig`, `quality` |
| Clips y curvas | `engine/animation/`, `editor/animation/` | `motion`, `takes`, `viewport` |
| Atlas y comparación de imágenes | `engine/references/`, `editor/references/` | `atlas`, `fitting`, `references` |
| Inicio, tarjetas y gestión de proyectos | `editor/projects/` | `references`, `editor` |
| Ventana principal, menús y recuperación | `editor/studio/` | `editor`, `project` |
| Paneles y controles comunes | `editor/panels/`, `editor/ui/`, `assets/` | `editor`, `viewport` |
| Visor Vulkan y sombreadores | `editor/viewport/`, `assets/shaders/` | `viewport` |
| Servidor MCP y conexión con el editor | `mcp/` | `mcp` |

El programa arranca en `editor/main.cpp`. Las operaciones de geometría pertenecen al motor, que se comparte entre el editor y la consola y se mantiene independiente de Qt Widgets. Al cambiar la lectura o escritura de escenas, conserva la compatibilidad con los proyectos anteriores.

## Compilación

[CMakeLists.txt](../Compiler/CMakeLists.txt) establece la versión, las dependencias y las opciones comunes. Registra cada archivo fuente nuevo en el módulo que lo compila.

- [Engine.cmake](../Compiler/CMake/Engine.cmake) define la biblioteca `genesis`.
- [Mcp.cmake](../Compiler/CMake/Mcp.cmake) define la sesión, la conexión y el ejecutable MCP.
- [Editor.cmake](../Compiler/CMake/Editor.cmake) reúne referencias, visor, ventana principal y recursos. Las pruebas gráficas enlazan las mismas bibliotecas que la aplicación.
- [Tests.cmake](../Compiler/CMake/Tests.cmake) registra las pruebas de `tests/`. Las pruebas `editor` y `viewport` se habilitan al configurar con una sesión gráfica.

Los encabezados se incluyen desde la raíz de cada componente, por ejemplo `#include "animation/motion.h"` para el motor y `#include "animation/motionpanel.h"` para el editor. Los [lanzadores](../scripts/) siguen usando los directorios definidos en [CMakePresets.json](../Compiler/CMakePresets.json).

## Archivos locales

| Ruta | Contenido |
|---|---|
| `~/Documents/Genesis Projects/` | Proyectos que Genesis abre desde Inicio por defecto |
| `Compiler/build/` | Compilaciones de los presets, cachés y resultados de pruebas |
| `build/` | SDK local, compatibilidad de NVIDIA y resultados anteriores |
| `odd/tasks/` | Notas históricas de desarrollo con las rutas de su época |

## Pruebas por área

Cada carpeta de pruebas tiene una etiqueta de CTest con el mismo nombre. [Cómo ejecutar un grupo](commands.md#pruebas-por-área).

| Carpeta | Cobertura | Pruebas |
|---|---|---|
| [core](../tests/core/) | Motor, piezas y proyectos | `engine`, `pieces`, `project` |
| [anatomy](../tests/anatomy/) | Cuerpo, extremidades y proporciones | `anatomy`, `body`, `feet`, `hands`, `polish`, `reach`, `volume` |
| [animation](../tests/animation/) | Clips, esqueleto, deformación y rendimiento | `footrig`, `motion`, `performance`, `quality`, `rig`, `takes` |
| [appearance](../tests/appearance/) | Vestimenta, iluminación, rostro y cabello | `atelier`, `celestial`, `identity`, `strands` |
| [modeling](../tests/modeling/) | Edición de mallas | `sculpt`, `topology` |
| [references](../tests/references/) | Atlas, ajuste y referencias | `atlas`, `fitting`, `headfit`, `intelligence`, `references` |
| [graphics](../tests/graphics/) | Ventana y visor Vulkan | `editor`, `viewport` |
| [integration](../tests/integration/) | Servidor MCP y llavero del escritorio | `mcp`, `keyring` |

[Soporte compartido](../tests/support/) contiene el personaje, las láminas, la configuración de pantalla y la secuencia de expresiones. Estos archivos se usan desde varias pruebas y no tienen una etiqueta propia.

Las pruebas gráficas necesitan una sesión con Vulkan. CMake registra `keyring` cuando encuentra libsecret, GNOME Keyring, dbus-run-session y gdbus.
