# Deylam Genesis 0.84.0

Editor de geometría 3D para personajes anime. Permite estimar proporciones a partir de tres vistas, crear cuerpos maestros, ajustar sus proporciones y expresiones faciales, peinar mechones mediante curvas, diseñar conjuntos de ropa y accesorios, iluminar retratos con sombreado anime, animar el esqueleto y exportar clips GLB, trazar cuadriláteros sobre una superficie, subdividir, esculpir, comparar una malla con dibujos ortográficos, modificar vértices con simetría y guardar la escena en un proyecto portátil. Funciona en Linux con Qt y Vulkan.

## Inicio rápido

En Arch Linux las dependencias se distribuyen en los paquetes gcc, cmake, ninja, qt6-base, qt6-svg, vulkan-headers, vulkan-icd-loader, shaderc, assimp y libarchive. Se necesita un controlador Vulkan 1.2 y una sesión gráfica. Para guardar la clave instala `pkgconf` y `libsecret` antes de configurar CMake y usa un servicio de llavero compatible con Secret Service, como GNOME Keyring. CMake también busca las cabeceras en `build/sdk/usr/include` cuando se usa un SDK local.

```sh
./scripts/deylam-genesis
./scripts/deylam-genesis "/ruta/a/mi personaje.fbx"
```

El lanzador compila Release si falta el ejecutable. Para recompilar tras realizar cambios y ejecutar las pruebas usa lo siguiente.

```sh
(cd Compiler && cmake --preset release && cmake --build --preset release)
./scripts/run-tests release
```

Ejecuta estos comandos desde la raíz del repositorio. Para una compilación de depuración sustituye `release` por `debug` tanto en CMake como en el lanzador de pruebas. Los ejecutables quedan en `Compiler/build/<preset>/`.

El preset `sanitize` detiene las pruebas ante el primer error de memoria o comportamiento indefinido. Es más lento y sirve para las pruebas sin ventana: `QT_QPA_PLATFORM=offscreen ASAN_OPTIONS=detect_leaks=0 ctest --test-dir Compiler/build/sanitize -j 8 -E "^(viewport|editor|performance|keyring)$"`. El flujo `.github/workflows/tests.yml` ejecuta las pruebas sin ventana en cada envío a GitHub. Las pruebas `viewport` y `editor` se registran al configurar con DISPLAY o WAYLAND_DISPLAY. Ambas muestran el personaje de `~/Documents/Genesis Projects/Elfo Base/Elfo Base.dgen`: toman una copia reducida, que se renueva cuando cambia la escena. Si el archivo no existe, usan el cuerpo de fábrica. Para elegir otra escena, configura con `-DGENESIS_CHARACTER=/ruta/a/escena.dgen`. Cuando una comprobación falla, el mensaje indica su línea. En Hyprland, `run-tests` abre sus ventanas en un espacio oculto que no toma el foco. En Hyprland con XWayland disponible, las pruebas `viewport` y `editor` prefieren el backend `xcb` para que las ventanas superpuestas no interrumpan las capturas Vulkan. Para probar Wayland nativo usa `QT_QPA_PLATFORM=wayland ./scripts/run-tests release -R viewport`. En otros escritorios se ven mientras duran las pruebas. Acepta las opciones de `ctest`, por ejemplo `./scripts/run-tests debug -R viewport`. El comando `./scripts/deylam-genesis modelo.fbx --benchmark` solicita un área de 1920 × 1080 y mide durante cinco segundos los fotogramas generados al orbitar. Imprime el tamaño real del área Vulkan y el promedio.

Con la ventana visible, la barra de estado actualiza cada medio segundo el dispositivo Vulkan, los FPS del visor y el tiempo medio por fotograma. Con la cámara quieta se solicitan repintados cada 16 ms en GPU y cada 200 ms en el modo de respaldo por CPU. La cámara y los pinceles pueden solicitar fotogramas adicionales. La frecuencia del clip de animación se mantiene independiente.

Si aparece **CPU** después de una actualización de NVIDIA, comprueba que la versión del módulo cargado coincida con las bibliotecas del sistema. El lanzador `./scripts/deylam-genesis` admite una copia local compatible en `build/nvidia-compat/<versión del módulo>/` mientras el sistema carezca de la biblioteca de esa versión. Este ajuste solo afecta al proceso que inicia el lanzador.

## Guías

- [Formatos de archivo](docs/commands.md#formatos-de-archivo) y [biblioteca de piezas](docs/commands.md#biblioteca-de-piezas)
- [Primeros pasos y proyectos](docs/guides/editor.md)
- [Referencias y ajuste del personaje](docs/guides/references.md)
- [Anatomía y modelado](docs/guides/modeling.md)
- [Rostro, cabello y vestimenta](docs/guides/appearance.md)
- [Animación y exportación](docs/guides/animation.md)

## Desarrollo

- [Pautas de desarrollo](docs/AGENTS.md)
- [Estructura del repositorio](docs/structure.md)
- [Pruebas por área](docs/commands.md#pruebas-por-área)
- [Comandos y servidor MCP](docs/commands.md)
- [Historial de versiones](docs/CHANGELOG.md)
- [Plan de versiones](docs/ROADMAP.md)
