# Deylam Genesis 0.1.0 · Foundation

Editor de geometría 3D para personajes anime. La primera versión permite comparar una malla con dibujos ortográficos, modificar vértices con simetría y guardar la escena en un proyecto portátil. Funciona en Linux con Qt y Vulkan.

## Inicio rápido

En Arch Linux las dependencias se distribuyen en los paquetes gcc, cmake, ninja, qt6-base, qt6-svg, vulkan-headers, vulkan-icd-loader, shaderc, assimp y libarchive. Se necesita un controlador Vulkan 1.2 y una sesión gráfica. CMake también busca las cabeceras en `build/sdk/usr/include` cuando se usa un SDK local.

```sh
./scripts/deylam-genesis
./scripts/deylam-genesis --script examples/demo.json
./scripts/deylam-genesis "/ruta/a/mi personaje.fbx"
```

El lanzador compila Release si falta el ejecutable. Para recompilar tras realizar cambios y ejecutar las pruebas usa lo siguiente.

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release --output-on-failure
```

El preset debug utiliza el mismo procedimiento. La prueba del visor se registra al configurar con DISPLAY o WAYLAND_DISPLAY. El comando `./scripts/deylam-genesis modelo.fbx --benchmark` solicita un área de 1920 × 1080 y mide durante cinco segundos los fotogramas generados al orbitar. Imprime el tamaño real del área Vulkan y el promedio. La interfaz en reposo solo repinta cuando hay cambios.

## Primera edición

1. Importa OBJ, FBX, GLB o glTF. Selecciona una pieza en Escena o con clic sobre su superficie. F encuadra el conjunto.
2. En Referencias elige Frontal, Lateral o Trasera y carga una imagen PNG o JPG por vista. Ajusta la opacidad y la escala. Los desplazamientos se expresan en fracciones de la altura de la imagen. Bloquea los ajustes y activa las guías para comparar proporciones.
3. Activa 4 vistas para comparar los tres perfiles con una cámara libre. Usa el botón central para orbitar, Shift y botón central para desplazar y la rueda para acercar. Las cámaras comparten el encuadre.
4. Con el foco en el visor, pulsa Tab para editar y Shift + clic para sumar o quitar vértices. La simetría usa el plano X local con tolerancia de 0,0001 unidades. Los puntos naranjas están seleccionados. Los rojos carecen de pareja tras un desplazamiento simétrico. Si seleccionas ambos lados, prevalece el positivo.
5. Pulsa G, R o S y mueve el ratón. Puedes restringir con X, Y o Z. Confirma con clic izquierdo o Enter y cancela con Esc. Usa el panel Transformación para introducir cifras. Ctrl + Z y Ctrl + Shift + Z recorren hasta 40 operaciones.
6. Guarda con Ctrl + S. Exporta con Ctrl + E y revisa la topología desde Herramientas. Los resultados se muestran en Consola.

En el teclado numérico, 1, 3 y 7 muestran frente, lateral y superior. Ctrl + 1 muestra la espalda. 5 alterna proyección y el punto encuadra la selección.

## Datos y límites

El archivo .dgen es un ZIP de formato 1. Contiene manifest.json, scene.json, polígonos en QDataStream Qt 6.0, colores, imágenes y una miniatura cuando Vulkan admite captura. Se escribe con QSaveFile. El historial vive en memoria. El lector limita el contenido descomprimido a 512 MiB y cada entrada a 256 MiB. Abre únicamente archivos de confianza.

La importación conserva superficies estáticas, nombres, grupos de origen y color difuso. Se aplican las transformaciones de los nodos a la geometría. El árbol agrupa las piezas por ruta de origen. Los huesos, animaciones, UV, texturas y expresiones quedan fuera del formato inicial. Conserva tus originales. OBJ puede generar un archivo MTL junto al modelo. Se exportan todas las piezas, incluidas las ocultas.

La vista triangula en abanico para dibujar y seleccionar. Los polígonos cóncavos complejos pueden requerir triangulación previa. Los recuentos editables de polígonos y vértices pueden diferir de los de una importación triangulada con costuras.

Consulta [los comandos](docs/commands.md) y [el plan de versiones](ROADMAP.md).
