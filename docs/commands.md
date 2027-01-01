# Comandos de Genesis 0.84.0

La consola acepta un objeto JSON por línea. El parámetro `--script` acepta un archivo con un array de esos objetos. Las rutas relativas se resuelven desde el directorio de ejecución. Con `--quit` se escribe un resultado JSON por operación, con ok y datos o error, y se cierra al terminar. Un fallo de comando detiene el lote con código 1. Se necesita sesión gráfica incluso en modo de lote. Las operaciones de archivo pueden sobrescribir el destino. Revisa los scripts antes de ejecutarlos.

```sh
./scripts/deylam-genesis --script tests/support/expressions.json --quit
```

## Studio Animations

En el Hub, selecciona **Studio Animations** junto a **Objects**. Pulsa **New project**, escribe el nombre y confirma. Genesis crea un archivo `.dgseq` en `~/Documents/Studio Animations` y lo abre. Si usas una carpeta de proyectos personalizada, los guarda en su subcarpeta `Studio Animations`. Puedes volver a abrir una tarjeta con **Open** o buscar un archivo externo con **Open file…**. Desde el editor usa **Archivo → Studio Animations** o **Ctrl+Mayús+M**. También puedes abrir una secuencia directamente.

```sh
./scripts/deylam-genesis --studio
./scripts/deylam-genesis "Mi escena.dgseq"
```

1. **Add assets** añade una pista por archivo. Puedes seleccionar varios proyectos de Genesis o modelos OBJ, FBX, GLB y glTF. Cada pista usa el contenido guardado en disco.
2. Pulsa el nombre de una pista. **Motion** ofrece **Idle**, la animación activa del personaje, **Walk** y **Run**. Estos usan los clips guardados *Caminar* o *Walk* y *Correr* o *Run*, también con un sufijo como *Walk_Relaxed*. Si no existen, usan la caminata y la carrera de Genesis. Los demás modelos se animan con las transformaciones de la pista. **Start frame** marca la entrada. Desactiva **Loop clip** para mantener la última pose. Las caminatas y carreras avanzan según la zancada; desactiva **Move forward** para dejarlas en el lugar. **Follow character** mueve la cámara con el personaje.
3. **Clip**, a la derecha de los controles de reproducción, añade otra animación a la pista en el fotograma actual. Cada clip dura hasta que el siguiente termina de entrar. **Blend in** fija los fotogramas de esa transición y **Speed**, la velocidad del clip. En la pista seleccionada, la línea sube con la velocidad de cada clip y sus pendientes son las transiciones. Arrastra el nombre de un clip para moverlo o el anillo al final de la pendiente para cambiar la transición. Las demás pistas se muestran compactas; pulsa una para abrirla. La columna izquierda nombra las animaciones a la altura de su línea; deja el cursor encima para ver de quién es la pista. Arrastra los bordes de la línea de tiempo y del panel para cambiar su tamaño. En una ventana estrecha, las opciones de vista pasan al menú **View**. Solo se mezclan dos clips a la vez. Al pasar de caminar a correr, ambos comparten la cadencia y apoyan el mismo pie. **Remove clip** quita el clip seleccionado.
4. Haz clic o arrastra sobre la línea de tiempo. **Add key** fija la transformación actual. Al editar posición, rotación en grados o escala se crea o sustituye una clave en ese fotograma. Los valores se interpolan linealmente. **Delete key** conserva al menos una clave por pista.
5. Usa **Espacio** para reproducir o pausar, las flechas **izquierda** y **derecha** para avanzar por fotogramas, **Inicio** y **Fin** para ir a los extremos y **F** para encuadrar. Desactiva **Repeat** para que la reproducción se detenga al final. **Length** fija la duración en fotogramas a 30 fps. La reproducción apunta a 120 fps e interpola las poses entre fotogramas; los clips y las claves siguen a 30 fps. Reducir la duración conserva las claves posteriores.
6. El botón **Animation graph**, junto al tiempo, cambia la línea de tiempo por el grafo de la pista. El personaje está en el centro, cada familia de animaciones es una rama y las líneas claras son las transiciones de la línea de tiempo, con la duración de su mezcla en fotogramas. Al reproducir se ilumina la animación activa. Pulsa una animación o una transición para ir a la siguiente vez que aparece. Haz doble clic en una animación sin usar para añadirla en el fotograma actual. Pulsa una familia para plegarla, arrastra para mover la vista, usa la rueda para acercar y haz doble clic en el fondo para encuadrar. El buscador aparece cuando hay más de ocho animaciones.
7. **Ctrl+S** guarda la secuencia en un archivo `.dgseq` con rutas relativas a los originales. Conserva los archivos y sus clips junto a la secuencia si la trasladas. Esta vista previa no exporta vídeo ni combina los esqueletos en un GLB.

## Vista previa

El doble clic desde Analyzer usa `--preview` para mostrar un documento o una pieza en el visor 3D de Genesis. Arrastra para girar, usa la rueda para acercarte y pulsa **Abrir como proyecto** para editar. Cerrar la vista previa descarta la vista sin guardar cambios. La terminal permite elegir entre la vista previa y la edición directa.

```sh
./scripts/deylam-genesis --preview "/ruta/al/personaje/personaje.dgp"
./scripts/deylam-genesis --preview "/ruta/al/personaje/Rigs/Original.dgr"
```

Al abrir un esqueleto `.dgr` desde `Rigs/`, Genesis usa el único personaje `.dgc` de la carpeta hermana `Base/`, si existe. La vista previa muestra los huesos sobre el cuerpo. **Abrir como proyecto** activa el espacio de rig en una copia sin guardar. Si hay varias bases, Genesis pide elegir una.

Genesis aplica la pieza en una ventana independiente sobre una copia sin guardar. Busca en las carpetas superiores un `.dgp` con el nombre de la carpeta o un único archivo `.dgp` o `.dgc`. Si hay dudas, pide elegir un personaje. En modo de lote devuelve un error en ese caso. Para conservar la combinación, guarda un documento nuevo.

| Operación | Parámetros |
|---|---|
| scene.stats | Devuelve nombres, polígonos y vértices |
| scene.import | `path` de un modelo estático, objeto .dgo o pieza .dgx. Usa `paths` con varias rutas para importarlas en una sola operación. |
| scene.select | object por nombre y vertices opcional con índices desde cero |
| scene.export | path con extensión .obj o .glb |
| mesh.create | type entre cube, plane, cylinder, sphere y sculpt_sphere. Admite name, size en metros y beside |
| potion.create | Crea una poción por piezas en Objetos. Admite preset, fill y color |
| mesh.move_vertices | object, vertices, offset XYZ y symmetry opcional |
| mesh.transform | Igual que move_vertices con rotation en grados y scale XYZ opcionales alrededor del centro de selección |
| mesh.validate | Devuelve aislados, degenerados, aristas con más de dos caras y bordes abiertos por pieza |
| object.set | object y una o más propiedades entre position, rotation, scale y visible |
| object.transform | `objects` con los nombres de las mallas. `offset`, `rotation` en grados y `scale` positiva son vectores XYZ opcionales. Aplica cambios relativos alrededor del centro del grupo. |
| object.duplicate | Copia la pieza activa o la indicada en object a la derecha de la escena y selecciona la copia |
| object.delete | Elimina la pieza activa, la indicada en object o una lista de nombres en objects, junto con sus materiales. Si falla una pieza, se conserva el conjunto. |
| camera.set | view entre front, side (perfil izquierdo), sideRight (perfil derecho), back, top y orbit |
| view.set | quad, grid, guides opcionales y style entre solid, wire y edges |
| reference.load | path de imagen y view ortográfica |
| view.capture | path PNG del visor |
| history.undo y history.redo | Retroceder o avanzar un paso |
| project.new | Reiniciar la escena |
| project.open y project.save | path de un [documento Genesis](#formatos-de-archivo). Máximo de 256 MiB por archivo interno y 512 MiB en total, medidos sin comprimir. Si se supera un límite al guardar, se conserva el archivo anterior. |

```json
{"command":"mesh.move_vertices","object":"Body","vertices":[120,121,122],"offset":[0.01,0,0],"symmetry":true}
```

En modo interactivo los cambios pendientes se consultan antes de reemplazar el proyecto. Un lote con --quit parte de una nueva instancia y descarta al salir cualquier cambio que no se haya guardado.

## Escultura

`mesh.create` admite `sculpt_sphere`. Con `sculpt.dab` se aplica una impresión del pincel a la malla visible activa o a la indicada por `object`. Devuelve `modified` con el número de vértices afectados. Cada impresión por consola se puede deshacer.

```json
{"command":"sculpt.dab","brush":"draw","center":[0,0,0.5],"radius":0.12,"strength":0.5,"symmetry":true}
```

- `brush` admite draw, inflate, smooth, flatten, pinch, grab y volume. El pincel volume fusiona el campo de una esfera con la superficie bajo el trazo. La proyección tiene alcance local y conserva la conectividad de la malla.
- `center` es un punto XYZ de la superficie en coordenadas locales. `radius` es positivo y se mide en unidades de escena.
- `strength` va de 0 a 1 y vale 0.4 por defecto. `invert` invierte draw, inflate, pinch y volume.
- `symmetry` refleja la zona en X local. Si se omite, se utiliza la simetría de la escena.
- `grab` requiere además `offset` como desplazamiento XYZ local.

Para activar el panel en una sesión interactiva usa `{"command":"sculpt.mode","enabled":true}`. El modo y los ajustes del pincel son temporales.

## Topología

- `{"command":"topology.stats","object":"Body"}` cuenta vértices, aristas, caras de tres, cuatro o más lados, aristas abiertas y aristas con más de dos caras. También informa sobre orientaciones incompatibles y el número de caras del siguiente nivel.
- `{"command":"topology.subdivide","method":"catmull_clark","levels":1}` subdivide la pieza activa o la indicada por `object`. Los métodos disponibles son `catmull_clark` y `linear`. Se permiten de uno a tres niveles por operación y hasta 400 000 caras resultantes por pieza.
- `{"command":"topology.weld"}` une vértices de coordenadas idénticas dentro de una pieza. La operación se cancela si colapsa caras o produce aristas con orientaciones incompatibles o más de dos caras.
- `{"command":"topology.quads","angle":25}` empareja triángulos convexos por arista compartida. El ángulo máximo entre normales se expresa en grados, de 0 a 90. Prioriza ángulos interiores cercanos a 90° y conserva los triángulos sin pareja.
- `topology.quad` proyecta cuatro esquinas sobre la pieza activa (u `object`) y añade una cara a su malla de retopología. Cada esquina es una posición XYZ local o el índice de un vértice del destino. El resultado incluye el nombre de la pieza nueva. La selección sigue en el origen.

```json
{"command":"topology.quad","object":"plane","corners":[[-0.4,0,0],[0,0,0],[0,0,0.4],[-0.4,0,0.4]]}
```
- `{"command":"topology.mode","enabled":true,"draw":true}` abre el panel para trazar caras en una sesión interactiva. Omite `draw` para inspeccionar la malla.
- `{"command":"scene.export","path":"pieza.glb","activeOnly":true}` exporta solo la pieza activa. Selecciónala por nombre con `scene.select` antes de exportar.
- `{"command":"topology.project","object":"Body.Retopo"}` ajusta los vértices del resultado a los puntos más cercanos de la superficie de origen en coordenadas locales. Requiere que ambas piezas conserven la misma transformación.
- `{"command":"camera.frame","activeOnly":true}` encuadra la selección. Sin `activeOnly` encuadra la escena visible.

## Objetos y poción mágica

En el editor, `workspace.set` con `name` igual a `objects` abre un documento independiente del personaje. Usa `characters` para regresar al personaje, `outfit` para vestirlo y `animation` para animarlo. El editor conserva cada archivo, cámara, selección e historial durante la sesión. Guardar, exportar, deshacer y rehacer operan sobre el documento visible. En MCP conectado al editor, usa el argumento `workspace` de `genesis_view` para alternar entre documentos.

`mesh.create` admite un nombre opcional (`name`) y un lado o diámetro (`size`) de 0,01 a 100 metros. Por consola, la forma predeterminada mide un metro y queda centrada en el origen. Con `beside: true` la base se apoya en Y = 0 y, si ya hay piezas, la forma se coloca a la derecha. La biblioteca empieza con formas de 10 cm y esta colocación activa. El panel de Objetos muestra la posición en centímetros. Tanto `size` como `object.set` con `position` usan metros en la consola.

En el visor de Objetos, haz clic izquierdo en una pieza para seleccionarla o en el fondo para quitar la selección. Arrastra con el botón izquierdo para seleccionar las piezas que toca el rectángulo, incluidas las que quedan detrás de otras. Shift + arrastre añade piezas y Shift + clic alterna una pieza. Ctrl+A selecciona todas las piezas visibles. Las esquinas doradas marcan la selección. El borrado de varias piezas se deshace en un solo paso. Haz clic derecho sobre la pieza en el visor o en la lista y elige **Eliminar**. Esc cierra el menú sin borrar. Supr elimina la pieza activa, X pide confirmación y Ctrl+Z permite recuperarla. Durante una transformación, pulsa X, Y o Z para restringirla al eje correspondiente. Fuera de una transformación, Z abre la rueda de visualización con Sólido, Alambre y Con aristas. Elige con clic o flechas y Entrar. Esc cancela.

`object.duplicate` y `object.delete` requieren una escena sin base anatómica vinculada. La copia independiente conserva geometría, grupo, giro, escala y acabado. Se hace visible y se desvincula de la superficie de retopología. Genesis protege los originales que aún usa otra malla para su proyección. El borrado deja la escena sin selección. Cada operación se deshace en un paso.

```json
[
  {"command":"workspace.set","name":"objects"},
  {"command":"mesh.create","type":"cylinder","name":"Base","size":0.12,"beside":true},
  {"command":"celestial.material","enable":true,"values":{"role":"metal","color":"#efb747"}},
  {"command":"object.duplicate"},
  {"command":"object.delete","object":"Base.1"}
]
```

### Báculo del Alba

En **Objetos → Báculo** elige un elemento para crear un báculo de 1,83 m. Cada creación forma un grupo de piezas editables y se deshace en un paso. En la vista Sólido con materiales activos, **Previsualizar carga** aumenta el brillo de los orbes. El movimiento del orbe y el resplandor son efectos del visor de Genesis. El GLB conserva geometría y materiales estáticos.

`staff.create` admite `element` con los valores `light` (luz, predeterminado), `fire`, `water`, `nature`, `arcane` e `ice`. Cada variante cambia el color de los cristales, el orbe y el halo.

```json
[
  {"command":"staff.create","element":"light"},
  {"command":"project.save","path":"Alba.dgp"},
  {"command":"scene.export","path":"Alba.glb"}
]
```

### Pociones

`potion.create` abre Objetos y añade un frasco en un solo paso de historial. Selecciona el elixir y encuadra la escena. Si ya hay piezas, coloca el frasco a la derecha. El motor requiere una escena sin base anatómica vinculada.

El valor inicial de `preset` es `crimson`. Los seis frascos altos miden 20 cm, tienen 9 piezas por grupo y parten del 83 % de llenado. Para reproducir el diseño anterior en un script, usa `"preset":"lunar"` (21,1 cm, 25 piezas y 65 %). Los proyectos guardados mantienen sus mallas originales.

| preset | Receta | Color inicial |
|---|---|---|
| `crimson` | Carmesí | `#f10e32` |
| `sapphire` | Zafiro | `#0b50fc` |
| `emerald` | Esmeralda | `#60d90a` |
| `amethyst` | Amatista | `#a610f4` |
| `amber` | Ámbar | `#ff9704` |
| `aqua` | Aguamarina | `#02d5dd` |
| `lunar` | Elixir lunar | `#19dfdc` |

Puedes cambiar la altura del líquido con `fill` (entero de 25 a 90) y el tinte con `color` (`#RRGGBB`). En los seis frascos altos, el tinte también determina el color de la lágrima y del borde del líquido.

```json
[
  {"command":"workspace.set","name":"objects"},
  {"command":"potion.create"},
  {"command":"potion.create","preset":"sapphire","fill":55},
  {"command":"potion.create","preset":"lunar","color":"#19dfdc"},
  {"command":"project.save","path":"Pociones.dgp"},
  {"command":"scene.export","path":"Pociones.glb"}
]
```

Con Celestial activo, el visor dibuja el borde del líquido (`aura`), la esencia (`essence`) y el cristal (`glass`). Los proyectos anteriores conservan las piezas decorativas que ya tenían. El GLB conserva las piezas y usa materiales con transparencia y emisión. Los reflejos, la mezcla aditiva y el degradado se calculan en Genesis. Para seguir editando la poción, abre el archivo `.dgp`.

## Espacios y cuerpo

Usa `workspace.set` en el editor para cambiar el encuadre y las herramientas sin crear un paso de historial. Desde MCP conectado al editor usa `genesis_view` con el argumento `workspace`. Los espacios de personaje, vestimenta y animación comparten el personaje, la visibilidad guardada y el nivel de escultura del cuerpo nativo. En Rig y Animación el visor aplica la pose al nivel activo. El GLB animado incluye el detalle activo. La edición directa de vértices y la topología conservan la malla base.

La barra superior da acceso a Animación, Personajes, Vestimenta y Objetos. Personajes recuerda la última zona de Cuerpo y Cabeza. El comando abre cualquiera de ellos sin pasar por su etapa.

| name o workspace | Panel y vista |
|---|---|
| body | Cuerpo nativo aislado en gris y controles de anatomía |
| torso | Cuello, hombros y tórax con cuatro referencias, cinco cámaras y pulido regional |
| headNeck | Cabeza y cuello en reposo, con recortes de las láminas del torso y escultura regional |
| arms | Un brazo del hombro a la muñeca, con sus dibujos, error por tramo y pruebas de codo |
| legs | Las dos piernas de la pelvis al tobillo, con sus dibujos, error por tramo y pruebas de rodilla |
| feet | Pie activo, cuatro siluetas y cuatro cámaras de volumen, escultura local y pruebas de tobillo, antepié y dedos |
| hands | Mano derecha o izquierda, referencias locales, pruebas de pose y pinceles por dedo |
| face | Rostro con el cabello oculto |
| hair | Cabello y guías |
| expression | Rostro con la pestaña Expresión y el peinado visible |
| outfit | Vestimenta, con controles de corte, piezas, color y pruebas de movimiento |
| material | Luz y material, con el sombreado Celestial |
| rig | Animación con huesos al disponer de un clip |
| animation | Animación sin la superposición de huesos |
| preview | Personaje completo en reposo con las piezas visibles y el nivel de escultura activo en el cuerpo nativo |

Ejemplo de consola para una escena vacía. El destino del GLB debe ser una ruta de salida disponible.

```json
[
    {"command":"anatomy.create","profile":"male"},
    {"command":"workspace.set","name":"body"},
    {"command":"anatomy.sculpt","brush":"inflate","center":[0,1.17,0.09],"radius":0.1,"strength":0.15,"symmetry":true},
    {"command":"scene.export","bodyOnly":true,"path":"base.glb"},
    {"command":"workspace.set","name":"preview"}
]
```

`anatomy.sculpt` usa los parámetros de `sculpt.dab` sobre la superficie corporal neutra en reposo. Requiere una base nativa vinculada con transformación identidad. Ignora la pieza seleccionada. Si la deformación invierte triángulos o los distorsiona demasiado, se descarta el trazo. Reduce la intensidad en ese caso. Los pinceles del espacio Cuerpo siguen este mismo flujo. La escultura directa con `sculpt.dab` sigue editando una malla individual.

Con `bodyOnly` se exporta una única malla estática en reposo. En consola se admiten OBJ y GLB. Este selector es incompatible con `activeOnly` y `wardrobeOnly`. La exportación general y el guardado del proyecto siguen incluyendo el resto de las piezas.

### Taller del torso

Con una base nativa, abre `{"command":"workspace.set","name":"torso"}`. Genesis lee `referencia/Anatomia del torso.png` junto al archivo del proyecto. La lámina debe contener dos figuras separadas, de frente y de espalda con los brazos horizontales. La cámara se registra con la coronilla y los extremos de los brazos. La escala y los desplazamientos de cada referencia son locales a la sesión.

La segunda lámina opcional, `referencia/Anatomia del torso de perfil.png`, muestra dos perfiles de coronilla a cintura mirando hacia fuera. Genesis centra cada perfil a partir del cuello y sitúa el eje de los hombros al 45 % de la altura del recorte. Ajusta la alineación individual si tu dibujo usa otras proporciones. El visor y la comparación omiten el brazo a partir del hombro y cierran temporalmente el corte. La malla guardada conserva los brazos completos.

`{"command":"torso.compare","show":true}` devuelve la puntuación de cada vista cargada (`views.front.iou`, `views.back.iou`, `views.side.iou` y `views.sideRight.iou`) en porcentaje para la pose y el nivel de detalle activos. La comparación mide la intersección sobre unión de las siluetas dentro del ancho de cada recorte, entre el 34 % y el 82 % de su altura. El resultado depende de la pose y la alineación. La puntuación solo refleja contornos proyectados.

En MCP conectado, usa `genesis_view` con `{"workspace":"torso","torsoView":"front","torsoOverlay":true,"armTest":"horizontal"}`. Las vistas son `front`, `back`, `side` (perfil izquierdo), `sideRight` (derecho) y `oblique`. Las cuatro primeras admiten superposición. Las pruebas disponibles son `normal`, `down`, `rest`, `horizontal` y `raised`. Usa `genesis_compare` con `{"torso":true,"show":true}` para obtener el informe y un mapa PNG por vista cargada. El pincel vuelve a reposo al entrar en escultura.

### Cabeza y cuello

Con una base nativa, usa `{"command":"workspace.set","name":"headNeck"}`. El editor recorta las dos láminas del torso en memoria a escala de coronilla a hombros. Cada par de vistas es opcional. Los controles de escala, opacidad y desplazamiento son independientes de Torso.

`{"command":"headNeck.compare","show":true}` mide la intersección sobre unión de las siluetas en el 84 % superior de cada recorte en reposo. El resultado contiene `views.front.iou`, `views.back.iou`, `views.side.iou` y `views.sideRight.iou` para las vistas disponibles. El margen inferior sirve de contexto para las clavículas.

En frente y perfiles, cada vista puede incluir `jawIoU` y `jawRect`. Los perfiles también incluyen `chinIoU` y `chinRect`. Los rectángulos se expresan en píxeles del mapa como `[x,y,ancho,alto]` desde la esquina superior izquierda. Se omiten las ventanas recortadas o sin silueta. Los porcentajes miden la superposición de las siluetas dentro de la ventana. Comprueba el relieve con la vista de tres cuartos.

**Incluir orejas del rostro** está activado al abrir el editor. El visor y la comparación usan la misma pieza visible `Face.Ears` con la base neutra, sin cabello ni ojos. El campo `ears` del informe indica si la medición incluye esa pieza. Desactiva la casilla para comparar solo la base. Mientras esculpes, las orejas se ocultan y se excluyen de la medición para que el pincel actúe sobre el cuerpo. Vuelve con B para ver el conjunto. La selección de la casilla pertenece a la sesión del editor.

En MCP conectado, usa `genesis_view` con `{"workspace":"headNeck","headNeckView":"side","headNeckOverlay":true}`. Las vistas son `front`, `back`, `side`, `sideRight` y `oblique`. En la pestaña **Mandíbula**, `front`, `side` y `oblique` corresponden al frente, perfil y contrapicado. Las otras dos vistas carecen de dibujo mandibular. En **Referencia** y **Comparar**, `oblique` muestra tres cuartos.

La pestaña **Mandíbula** se activa al detectar `referencia/mandibula.png` en el directorio del DGEN. Genesis separa los tres dibujos por los espacios verticales de la lámina y abre el perfil. Usa un fondo uniforme o transparente. Los ajustes de superposición son temporales e independientes de los recortes de torso. El ángulo de la cámara inferior es una aproximación.

Usa `genesis_compare` con `{"headNeck":true,"show":true}` para obtener el informe y los mapas de las láminas del torso. Los dibujos parciales de la mandíbula se reservan para la inspección visual. La opción anterior `head` sigue usando la lámina craneal de IA multivista.

### Brazos y piernas

Con una base nativa, abre `{"command":"workspace.set","name":"arms"}` o `{"command":"workspace.set","name":"legs"}`. Las dos zonas usan los dibujos de cuerpo completo cargados en Cuerpo, en la misma posición y escala, así que las medidas de cada parte coinciden con las del conjunto. Los dibujos y los brazos se comparan en T si las láminas están en T.

| Espacio | Vistas con dibujo | Partes medidas |
|---|---|---|
| arms | `front`, `back`, `top`, `bottom` | `shoulder`, `upperArm`, `elbow`, `forearm`, `wrist` |
| legs | `front`, `back`, `side`, `sideRight` | `pelvis`, `thigh`, `knee`, `calf`, `ankle` |

`oblique` muestra el modelo en tres cuartos, sin dibujo. En las vistas superior e inferior, la profundidad del dibujo se ajusta al eje del brazo, porque esas láminas carecen de suelo.

`{"command":"arms.compare","show":true}` y `{"command":"legs.compare","show":true}` devuelven por vista `iou` en porcentaje, `meanErrorMm`, `zoneErrorsMm` con el error de cada parte y `source`, que indica si se usó el dibujo del cuerpo (`body`) o una lámina propia (`detail`). `pixelMm` es el tamaño de un píxel del dibujo. Un error menor queda por debajo de su resolución.

Una lámina de detalle aporta la forma del músculo sin cambiar las proporciones:

```json
[
    {"command":"arms.guide","view":"front","path":"brazo-guia.png","width":1536},
    {"command":"arms.detail","view":"front","path":"brazo-frente.png"},
    {"command":"arms.detail","view":"front","remove":true}
]
```

- `arms.guide` y `legs.guide` guardan el recorte ampliado del dibujo del cuerpo. Sirve de guía para dibujar o generar la lámina. El ancho va de 256 a 4096 píxeles.
- `arms.detail` y `legs.detail` ajustan la escala y la posición de la imagen sobre ese recorte y devuelven `match`, `scale` y `shiftMm`. Con menos del 85 % de coincidencia, la lámina se rechaza y se conserva la anterior.
- Usa fondo uniforme. La lámina de los brazos muestra el izquierdo y sirve también para el derecho, reflejada. Las láminas se guardan en el proyecto.

En MCP conectado, usa `genesis_view` con `{"workspace":"arms","armsSide":"left","armsView":"top","armsOverlay":true}` o `{"workspace":"legs","legsView":"side","legsOverlay":true}`. `armTest` y `legTest` prueban las articulaciones. La superposición solo se ve en la pose del dibujo. `genesis_compare` admite `{"arms":true}` y `{"legs":true}`.

### Taller de pies

Abre `{"command":"workspace.set","name":"feet"}` con un cuerpo nativo vinculado. En el editor, `{"command":"feet.compare","show":true}` compara el pie activo con la lámina externa `referencia/Pies.png`. También se puede cargar desde el panel. Las cuatro columnas representan el pie izquierdo en orden de empeine, planta, perfil interno y perfil externo. Usa fondo uniforme, márgenes y dedos orientados hacia arriba, arriba, derecha e izquierda respectivamente. La alineación automática usa la longitud en reposo. Imagen, posición, escala y opacidad duran la sesión.

Si falta `referencia/Pies.png`, también se busca `referencia/Pies referencia.png`. El lector admite una segunda distribución de cinco vistas. En la fila superior van el frente y los perfiles interno y externo, ambos con los dedos a la derecha. En la fila inferior van el empeine con los dedos hacia abajo y la planta con los dedos hacia arriba. La vista frontal sirve de guía adicional para `{"workspace":"feet","footView":"toeFront","footOverlay":true}`. El editor conserva las imágenes originales.

En los perfiles, el campo `iou` corresponde a la región desde la primera fila visible del tobillo hasta el suelo, incluidos los posibles salientes inferiores. `excludedAboveAnkle` cuenta los píxeles de referencia por encima del recorte y `fullIou` informa de la coincidencia con la imagen completa. La planta y el empeine se comparan completos.

En MCP conectado, usa `genesis_view` con `{"workspace":"feet","footSide":"left","footView":"sole","footOverlay":true,"legTest":"normal"}`. Elige `left` o `right`. Las vistas de silueta son `instep`, `sole`, `medial` y `lateral`. Pide `genesis_compare` con `{"feet":true,"show":true}` para recibir los PNG en ese orden, el lado, la pose, el nivel y los recuentos de intersección y unión por vista. Un dibujo vacío genera un aviso y se omite su PNG. La puntuación mide solo la silueta visible del pie aislado, incluido el tobillo. La alineación y la pose afectan al resultado.

Para medir volumen, llama a `genesis_view` con `{"workspace":"feet","footSide":"left","footView":"outerOblique","footSlice":67}`. Las cámaras de volumen son `innerOblique`, `outerOblique`, `toeFront` y `heelBack`. El corte acepta un entero del 5 al 98, como porcentaje de la longitud en reposo desde el talón. El resultado `footSection` y el estado `editor.footSection` incluyen `percent`, `distanceMm`, `empty` y, si hay intersección, `widthMm` y `depthMm`. El corte mide todos los contornos incluidos en ese plano. Cada cámara de volumen admite una guía manual por lado.

En consola, `{"command":"anatomy.footCheck","side":"left","pose":"ankleFlex"}` informa de pares de triángulos cruzados en `crossings` y hasta 256 posiciones en `markers`. Se excluyen caras con vértices compartidos y contactos coplanares. Usa `{"command":"anatomy.footRepair","side":"left","pose":"ankleFlex"}` para intentar reducirlos. Solo se mueven vértices afectados del lado indicado, hasta 1,5 mm. Se comprueban todas las otras poses antes de aceptar el cambio. Consulta `applied` y, si aparece, `blockedBy`. Las pruebas de `pose` y `legTest` son `normal`, `strideLeft`, `strideRight`, `liftLeft`, `liftRight`, `squat`, `ankleFlex`, `ankleExtend`, `toeCurl`, `toeLift`, `toeSpread`, `toePush`, `heelIn` y `heelOut`. Estas pruebas conservan las claves del clip.

### Taller de manos

Con un cuerpo nativo vinculado, abre `{"command":"workspace.set","name":"hands"}`. Al abrir un proyecto, el editor busca `referencia/Manos.png` en la carpeta del documento. La lámina debe tener fondo uniforme y cuatro dibujos verticales separados por márgenes. El orden horizontal es dorso, palma, perfil del pulgar y perfil del meñique. En dorso y palma se espera el pulgar a la izquierda del dibujo. La guía se refleja según el lado. La alineación inicial usa la punta del dedo medio en reposo. La imagen y sus ajustes manuales son ayudas de sesión externas al archivo `.dgp`.

En MCP conectado, llama a `genesis_view` con `{"workspace":"hands","handSide":"right","handView":"dorsal","handOverlay":true}`. Usa `left` o `right` y elige `dorsal`, `palm`, `thumb` o `little`. Las pruebas temporales de `armTest` admiten `normal`, `spread`, `grip`, `wristFlex`, `wristExtend`, `opposition` y `pinch`. La cámara es local a la mano y el clip conserva sus claves.

Para entrar en **Volumen** con el editor conectado, llama a `genesis_view` con `{"workspace":"hands","handSide":"left","handView":"palmTips","handSlice":33}`. Elige `palmThumb` o `palmLittle` para una vista de la palma a 45° desde cada lado, `fingertips` para mirar desde las yemas o `palmTips` para la palma inclinada. El control `handOverlay` usa la imagen que se haya cargado manualmente para ese ángulo y lado.

`handSlice` acepta enteros de 5 a 98 y activa Volumen si aún no estaba seleccionado. En Manos se puede enviar solo `{"handSlice":52}` para mover el corte. No lo combines con una cámara de silueta. El porcentaje se refiere a la distancia proyectada desde la muñeca hasta el extremo del dedo medio en reposo. El plano es perpendicular al eje longitudinal de la mano y acompaña el giro de la muñeca.

En Volumen, `genesis_view` devuelve `handSection` y `genesis_inspect` incluye `editor.handSection`. Los campos `percent`, `distanceMm` y `empty` indican la posición y si hay intersección. Si hay contornos, `widthMm` y `depthMm` miden la extensión total de la sección en los ejes transversal y dorsopalmar. El gráfico compara con la misma distancia en milímetros en la otra mano o en reposo. El corte es una ayuda visual temporal y conserva la malla, las claves y el historial. `genesis_compare` con `hands:true` mantiene las cuatro vistas de silueta y con `show:true` regresa a su panel.

**Comparar** mide las cuatro siluetas de la mano activa al nivel de detalle seleccionado. Los porcentajes se actualizan al cambiar de mano, modificar la pose, ajustar la escala o la posición de la referencia y terminar un trazo. Se conserva la proyección ortográfica de cada ángulo al girar la cámara. Cada porcentaje es la intersección dividida entre la unión de las dos siluetas por encima de la articulación de la muñeca. La opacidad solo afecta a la superposición. Las diferencias pueden deberse a la pose o la alineación. Esta medida no evalúa la anatomía interna ni las intersecciones entre dedos.

Usa `{"command":"hands.compare","show":true}` en la consola del editor, o llama a `genesis_compare` con `{"hands":true,"show":true}` por MCP conectado. Requiere el espacio Manos y su lámina. Con `show:false` se puede consultar sin cambiar el panel. El informe incluye `side`, `pose`, `level` y `views`. Cada vista devuelve `iou` en porcentaje y recuentos de píxeles en `modelOnly`, `referenceOnly`, `intersection` y `union`. MCP adjunta los PNG en orden `dorsal`, `palm`, `thumb`, `little`. Si un dibujo queda vacío sobre la muñeca, la vista contiene `warning` y se omite su PNG.

En la consola del editor, cada comando de revisión de cruces requiere `side` y admite la misma lista de pruebas en `pose` (por defecto `normal`).

```json
[
    {"command":"anatomy.handCheck","side":"right","pose":"grip"},
    {"command":"anatomy.handRepair","side":"right","pose":"grip"}
]
```

- `anatomy.handCheck` devuelve el número de pares de triángulos que se cruzan en el nivel activo (`crossings`) y hasta 256 posiciones aproximadas en metros (`markers`). El análisis es local a la mano y la muñeca. Excluye triángulos con vértices compartidos y contactos coplanares. Revisa también la silueta y el volumen.
- En la pose `pinch`, `padGapMm` estima la distancia mínima entre vértices de las falanges distales del pulgar y el índice. Depende del nivel de detalle. Comprueba también `crossings` para detectar intersecciones.
- Las bases genéricas masculina y femenina pueden presentar cruces en reposo y al flexionar. Comprueba la misma mano y el mismo nivel en reposo antes de atribuirlos a un gesto. Guardar un gesto no corrige la geometría.
- `anatomy.handRepair` opera sobre la mano indicada, incluso si los pinceles usan simetría. Aplica una relajación de hasta 1,5 mm a los vértices implicados. Solo guarda el cambio en el historial si disminuye el número de cruces en la prueba solicitada y no aumenta en las otras seis. `applied` indica si cambió la escena y `crossings` describe el estado resultante. Si se rechaza el intento, prueba a separar las superficies con el pincel Arrastrar en reposo.

### Pulido anatómico

Estas operaciones requieren un cuerpo nativo vinculado. Las regiones válidas para `region` son `all` (predeterminada), `torso`, `neck`, `shoulders`, `chest`, `back`, `abdomen`, `pelvis`, `arms`, `legs`, `hands`, `feet`, `head`, `headNeck`, `cranium`, `jaw`, `chin`, `nape`, `deltoids`, `axillae`, `clavicles`, `trapezius`, `neckBase`, `glutes`, `thighs`, `knees`, `calves`, `wrists`, `fingers`, `thumbs`, `ankles` y `forefeet`. Las máscaras se calculan sobre la topología de referencia y se atenúan en los bordes. `anatomy.sculpt` acepta la misma opción.

| Operación | Parámetros y resultado |
|---|---|
| anatomy.detail | `level` entero de 0 a 2. Con `clear:true` borra los desplazamientos del nivel 1 o 2 seleccionado. La capa 2 se suma tras subdividir la 1. La restauración de fábrica con `anatomy.refine` descarta ambas |
| anatomy.section | `heightMm` desde el origen del cuerpo. Devuelve los segmentos XZ en mm de todas las intersecciones en reposo y las dimensiones totales `widthMm` y `depthMm`. Usa `offsetMm` en lugar de `heightMm` para un corte sagital de la mandíbula |
| anatomy.volume | `region` (neckBase), `strength` de 1 a 100 (45), `iterations` de 1 a 8 (3), `preview` (true). `fuse` activa la guía de garganta en `neckBase` (por defecto) o las guías opcionales de mandíbula en `jaw`, mentón en `chin` y planos faciales en `headNeck`. En `jaw`, `separate:true` activa la separación cervical y `structure:true` activa la [estructura mandibular](#estructura-mandibular-avanzada). Elige una sola guía. Sin guías se aplica el suavizado |
| anatomy.diagnose | `region` opcional. Devuelve `before` con volumen global en litros, irregularidad local en mm, máximo firmado, posición en metros y número de vértices que superan ±0,65 mm |
| anatomy.polish | `strength` de 0 a 100 (55), `iterations` de 1 a 8 (3), `definition` de −100 a 100 (0), `preview` (false en consola) y `protect` (true). `headNeck`, `head`, `cranium`, `jaw`, `chin` y `nape` solo admiten suavizado |

El relieve se mide como la componente normal del desplazamiento respecto a los vecinos, descontando parte de la curvatura media local. `rmsMm` pondera por área. `angles` pondera también por orientación de la normal en cada giro de 45° y omite la oclusión. Compara valores del mismo nivel y la misma zona. Estas mediciones ayudan a localizar cambios de superficie y no miden la calidad artística.

El modo protegido conserva los extremos del cuerpo y comprueba la irregularidad regional y la variación de volumen global (hasta 0,01 % para suavizado y 0,5 % al definir músculo). Si están las tres referencias, exige conservar o mejorar cada IoU global a la precisión del comparador, en la pose del clip cuando esté disponible. Sin las tres vistas, los campos de referencia están vacíos. La comprobación geométrica de pliegues sigue activa con `protect:false`. `accepted` indica si se acepta la propuesta, `applied` si se aplicó y `reason` explica un rechazo.

```json
[
    {"command":"anatomy.detail","level":0},
    {"command":"anatomy.diagnose","region":"shoulders"},
    {"command":"anatomy.polish","region":"shoulders","strength":65,"iterations":4,"definition":10,"preview":true},
    {"command":"anatomy.polish","region":"shoulders","strength":65,"iterations":4,"definition":10,"preview":false}
]
```

En `hands` el suavizado redistribuye vértices en la unión de los dedos con la palma. La definición trabaja el relieve de los nudillos y la palma. Usa `wrists` para muñecas, `fingers` para los cuatro dedos largos y `thumbs` para pulgares. La definición positiva recupera parte del perfil de las falanges de la base nativa, con el primer anillo de cada dedo como referencia. Usa `feet` para arco, talón y empeine, `ankles` para tobillos y `forefeet` para la punta. El antepié conserva su superficie continua. Con tres referencias y protección activa se limitan los movimientos en la orientación del clip para conservar los contornos. Los ajustes de zona afectan a ambos lados.

```json
[
    {"command":"celestial.frame","region":"handLeft"},
    {"command":"anatomy.polish","region":"fingers","strength":50,"iterations":3,"definition":20,"protect":true,"preview":true}
]
```

En el editor conectado usa `genesis_view` con `{"workspace":"body","region":"handRight","armTest":"grip"}` y `genesis_polish` con `{"region":"thumbs","definition":20,"review":true}`. También puedes probar `{"workspace":"body","region":"footLeft","legTest":"ankleFlex"}` en `genesis_view`. En Cuerpo, la cámara sigue el lado elegido durante la prueba. Los sufijos Left y Right se refieren al personaje. Para cancelar la prueba envía `{"armTest":"normal"}` o `{"legTest":"normal"}`.

En `pelvis`, el suavizado redistribuye las filas de la cadera. La definición modela las crestas ilíacas y la transición al muslo. Usa `glutes` para el volumen posterior y el pliegue inferior, `thighs` para cuádriceps e isquiotibiales, `knees` para rótula y corva y `calves` para gemelos y tendón. Con `protect:true`, el pulido de glúteos estima el contorno posterior en 128 cortes horizontales y compensa los cambios de profundidad. En las piernas se atenúan los desplazamientos cerca de los contornos frontal y lateral.

```json
[
    {"command":"celestial.frame","region":"pelvis"},
    {"command":"anatomy.polish","region":"glutes","strength":100,"iterations":8,"definition":30,"protect":true,"preview":true}
]
```

En el editor conectado usa `genesis_view` con `{"workspace":"body","region":"legs","view":"orbit","legTest":"squat"}`. Para revisar la cadera llama a `genesis_view` con `{"region":"pelvis","view":"back","legTest":"normal"}` y a `genesis_polish` con `{"region":"glutes","strength":100,"iterations":8,"definition":30,"review":true}`.

`legTest` admite `strideLeft`, `strideRight`, `liftLeft`, `liftRight`, `squat`, `ankleFlex`, `ankleExtend`, `toeCurl`, `toeLift`, `toeSpread`, `toePush`, `heelIn`, `heelOut`, `kneeFold` (rodillas a unos 120°) y `normal`. Requiere un cuerpo nativo en Cuerpo. Solo puede estar activa una prueba de brazos o piernas. Elegir otra la sustituye. Enviar `bodyPose` sin prueba, entrar en escultura o salir de Cuerpo la cancela. La prueba se ve en capturas y giros, sin modificar el diagnóstico en reposo, el historial, el clip ni la exportación.

En `neckBase`, el suavizado redistribuye vértices entre el cuello y el tórax con compensación de volumen. La definición positiva desplaza la parte frontal hacia delante y mantiene una pequeña depresión entre las clavículas. Los valores negativos profundizan el surco. La máscara sigue la base anatómica aunque cambien la altura y las proporciones. Los proyectos anteriores conservan su geometría hasta aplicar el pulido.

```json
[
    {"command":"celestial.frame","region":"neckBase"},
    {"command":"anatomy.polish","region":"neckBase","strength":55,"iterations":3,"definition":30,"protect":true,"preview":true}
]
```

Desde MCP usa `genesis_view` con `{"workspace":"body","region":"neckBase","view":"orbit"}` y después `genesis_polish` con `{"region":"neckBase","strength":55,"iterations":3,"definition":30,"review":true}`. El encuadre solo mueve la cámara. Selecciona la zona de trabajo en cada operación.

Para revisar los hombros en el visor conectado, llama a `genesis_view` con `{"workspace":"body","region":"shoulders","armTest":"raised"}`. El argumento `armTest` acepta `down` (brazos bajos), `rest` (pose A), `horizontal` (pose T), `raised` (elevados), `spread`, `grip`, `wristFlex`, `wristExtend`, `elbowBend` (codos a 90°), `elbowFold` (codos cerrados) y `normal` (salir de la prueba). Requiere una base nativa. La prueba se refleja en las capturas, los giros y la revisión visual del pulido. El diagnóstico usa la superficie en reposo y el ajuste a referencias usa la pose indicada por `motion`. El clip, el historial y la exportación quedan intactos. Al entrar en escultura, salir de Cuerpo o enviar `bodyPose` sin `armTest`, se cancela la prueba.

Con MCP, abre Cuerpo con `genesis_view` y `{"workspace":"body","region":"full","view":"front","bodyPose":true}`. Pide `genesis_polish` con `{"region":"shoulders","review":true}`. Por defecto **MCP solo simula**. Devuelve el informe y ocho imágenes, antes a la izquierda y propuesta a la derecha. Se usa el encuadre actual, con proyección ortográfica, desde 0° hasta 315° en pasos de 45°. Para aplicar repite con `preview:false`. Un cambio aceptado constituye una entrada de historial. Una simulación o rechazo deja el documento intacto. Para subir de nivel usa `genesis_edit` con `{"commands":[{"command":"anatomy.detail","level":1}]}`.

### Mesa de referencias

Abre **Herramientas → Mesa de referencias…** (Ctrl+Mayús+G) o el botón de **Estudio → Referencias**. Necesita un personaje nativo sin cambios manuales en la malla.

1. **Ejemplo:** describe quién es, su **rostro**, su **cabello** y su **vestimenta**, y pulsa **Dibujar un ejemplo**. Con solo una frase en **Quién es**, **Completar con IA** escribe las demás partes y lo que no puede cambiar. **Otra propuesta con IA** las cambia. Lo que escribes o corriges tú no se reemplaza: borra una parte para que la proponga. El cuerpo lo da el modelo, que acompaña el pedido como guía. **Corregir el ejemplo** cambia lo que escribas y **Otro ejemplo** empieza de nuevo. Todos quedan en la tira inferior y puedes volver a cualquiera. También puedes abrir una imagen o usar tu modelo. **Lo que no puede cambiar** acompaña todos los pedidos, igual que los colores del ejemplo. **Me gusta** pasa a las vistas y dibuja los dos frentes.
2. **Vistas:** tres páginas. **Cabello y cuerpo** tiene la cabeza con su peinado, también desde arriba, y el cuerpo vestido. **Rostro y expresión** tiene la cabeza sin cabello, para diseñar bien el rostro, y cinco expresiones. **Prendas** separa el conjunto en ropa, capa, cinturón con sus accesorios y botas, para ver lo que unas tapan de otras. Las líneas marcan las alturas de tu modelo, y las vistas que faltan lo muestran atenuado. El botón principal empieza por la página abierta, avanza por rondas y se detiene en cada una para que la revises. Indica siempre cuántas imágenes pide:

   | Ronda | Imágenes | Parte de |
   | --- | --- | --- |
   | Frentes del cabello y del cuerpo | 2 | El ejemplo |
   | Demás vistas de cabello y cuerpo, y frente del rostro sin cabello | 8 | Los frentes |
   | Demás vistas del rostro sin cabello | 3 | Su frente |
   | Expresiones: alegre, enojo, triste, sorpresa y ojos cerrados | 5 | El frente del rostro sin cabello |
   | Frente de cada prenda | 4 | El frente del cuerpo |
   | Espalda de cada prenda, y perfil de la capa y las botas | 6 | El frente de la prenda y el cuerpo visto desde ese lado |

   En **Prendas** marca solo las que lleva el personaje: las demás no se piden. Lo que una prenda tapa de otra no está en el ejemplo, así que su dibujo es una propuesta: revisa el frente antes de completar.

   Puedes parar en cualquiera y seguir otro día. Una mesa anterior conserva sus dibujos y pide solo los nuevos.
   - **Ver de cerca y marcar** abre la vista elegida. Arrastra para señalar una zona con un recuadro numerado, escribe el cambio y pulsa **Corregir esta vista**. El clic derecho quita un recuadro.
   - **Versiones** conserva todos los intentos. Una vista marcada **otro frente** u **otro ejemplo** se dibujó a partir de una imagen distinta de la elegida. Las de otro ejemplo se vuelven a pedir al completar.
   - **Tu modelo encima del dibujo** compara ambos.
3. **Al modelo:** elige las vistas y pulsa **Usar**. La cabeza con peinado va a **Cabello**, la cabeza sin cabello a **Rostro**, las expresiones a **Expresión**, las prendas a **Vestimenta** y el cuerpo a las referencias generales. Si falta el rostro sin cabello, **Rostro** usa la cabeza con peinado. Las láminas del cuerpo sin ropa no cambian. Se puede deshacer.

Los dibujos se muestran sin su fondo en la mesa, los paneles y el visor. Genesis lo quita en tu equipo al mostrarlos, sin usar la API: los archivos y las láminas guardadas en el proyecto no cambian. Una imagen sin un fondo liso se muestra completa.

En **Vestimenta**, el panel de referencias tiene un botón para el conjunto y otro para cada prenda. El dibujo sigue la vista de la cámara. **Superponer** lo coloca sobre el modelo con la opacidad elegida, y empieza apagado.

Las vistas de un mismo pedido se dibujan a la vez. Cada una muestra un círculo con su tiempo, y la barra reúne el avance de todas. OpenAI no informa el avance: se estima con lo que tardó la última imagen de la misma calidad. Si la cuenta supera su límite de imágenes por minuto, las que faltan quedan **En espera** y se piden de nuevo, hasta tres veces.

**Completar con IA** usa GPT-6 Luna, que se cobra aparte y cuesta mucho menos que una imagen. Solo envía el texto de estos campos, sin imágenes ni datos del proyecto, y pide a OpenAI que no guarde la respuesta. **Idea al azar** no usa la API.

Cada imagen se cobra en tu cuenta de la API. **Detener** cancela las que faltan, aunque OpenAI puede cobrar las que ya empezó. Un error deja solo su vista sin dibujar. La mesa se guarda en `referencia/Mesa <proyecto>` y continúa donde quedó. En un proyecto sin guardar queda en `Diseños/Mesa sin título`.

Los dibujos son guías visuales. Genesis no los convierte en geometría.

### Generar referencias con Sunburst

Abre **Herramientas → Referencia suelta o lámina 2 × 2…**. La generación se inicia únicamente desde el botón del diálogo. La consola, los scripts y MCP siguen trabajando con imágenes locales.

1. Elige **Identidad**. Puedes usar una imagen incrustada, un archivo de la carpeta `referencia` junto al proyecto, otra imagen local o **Capturar visor** si el dispositivo permite capturas. Revisa la miniatura, incluidas las guías visibles en el visor. Usa **Detalle opcional** para añadir una segunda imagen, por ejemplo el perfil del mismo personaje. Para empezar con texto deja ambas guías vacías y describe al personaje.
2. Selecciona destino, vista, calidad y formato. **Cuerpo** requiere una base nativa vinculada o una escena vacía. **Rostro** y **Cabello** requieren la base vinculada. **Referencia general** usa las vistas del visor. Rostro admite frente y ambos perfiles. Los demás destinos admiten frente, ambos perfiles, espalda, cenital y una lámina cuadrada de cuatro vistas.
3. Escribe el detalle a mejorar. Por ejemplo, con el frente como identidad y el perfil como detalle, pide «Conserva la inclinación de las orejas, la longitud de la mandíbula y los ojos verdes. Despeja el cuello». Genesis añade las restricciones de cámara, pose y encuadre.
4. **Previsualizar guía 1 sin generar** funciona sin conexión y utiliza el destino y la vista seleccionados. **Generar · 1 imagen** solicita un PNG a OpenAI. Cada solicitud es independiente. **Cancelar solicitud** interrumpe la espera, aunque el proveedor puede haber iniciado el procesamiento y cobrado la solicitud.
5. Revisa la propuesta. En una lámina, ajusta **Corte X** y **Corte Y** y selecciona cada recorte en el desplegable. El orden es frente y perfil izquierdo en la fila superior, espalda y cenital en la inferior. Las líneas de corte solo se ven en la previsualización. Comprueba alturas de ojos, hombros, pelvis, rodillas y talones antes de ajustar una malla. Las vistas generadas pueden variar incluso con la misma guía.
6. **Aplicar** usa el destino que aparece en el botón y sustituye las vistas indicadas en un solo paso. Puedes deshacer con Ctrl+Z. Guarda el proyecto para incrustar las vistas. La operación conserva la geometría, los huesos y la animación.

Los PNG generados quedan en `referencia/Generadas` junto al proyecto, incluso si cierras sin aplicar. Una escena sin guardar usa `Deylam Genesis/referencia/Generadas` en la carpeta de imágenes del usuario. Selecciona un PNG previo en **Identidad** para seguir trabajando. Si falla la escritura del PNG, todavía puedes aplicar la imagen y guardar el proyecto.

#### Recordar la clave de OpenAI

Abre **Referencia suelta o lámina 2 × 2…**, pega tu clave en el campo protegido y pulsa **Guardar en llavero**. Si el escritorio te pide desbloquear el llavero, sigue sus indicaciones. Al terminar verás **Clave guardada en el llavero**. Guardarla no genera imágenes, no valida el saldo y no consume créditos.

- **Reemplazar** cambia la clave guardada para todos los proyectos de Genesis de ese usuario.
- **Olvidar** elimina la copia del llavero. Para revocar la clave en OpenAI usa [API Keys](https://platform.openai.com/api-keys).
- Al generar, una clave escrita en el campo tiene prioridad. Si lo dejas vacío, se usa la clave del llavero cuando has activado esa opción. Si el llavero no responde, la solicitud se detiene. Puedes desbloquearlo o escribir una clave temporal.
- Sin una clave guardada, Genesis usa `OPENAI_API_KEY` si está definida en el entorno de inicio. Sin soporte de `libsecret`, siguen disponibles la variable y el campo temporal.

Genesis guarda en las preferencias únicamente si elegiste usar el llavero. La clave escrita sin guardar se descarta al cerrar el diálogo. Evita introducirla en el chat, en el historial de comandos o en archivos del proyecto. El uso de la API se factura por separado de ChatGPT. Revisa [el modelo y sus tarifas](https://developers.openai.com/api/docs/models/gpt-image-2.6-sunburst).

Al pulsar **Generar**, Genesis envía por HTTPS a la API de OpenAI el texto, las instrucciones de encuadre, las opciones de generación y los píxeles de las guías seleccionadas. Las guías se vuelven a codificar como PNG con un máximo de 2048 píxeles por eje. El archivo del proyecto y las rutas permanecen locales. Las peticiones usan `gpt-image-2.6-sunburst` en `/v1/images/generations` para texto o `/v1/images/edits` para guías.

### Referencias corporales

Pasa `body` en `true` a `intelligence.load`, `intelligence.analyze`, `intelligence.fit`, `intelligence.compare` e `intelligence.refine` para trabajar con referencias de cuerpo. En el editor, el espacio Cuerpo las selecciona automáticamente. MCP acepta el mismo argumento en `genesis_views`, `genesis_analyze`, `genesis_fit`, `genesis_compare` y `genesis_refine`. Indícalo de forma explícita en las llamadas MCP.

```json
[
    {"command":"intelligence.load","body":true,"front":"frente.png","side":"perfil.png","back":"espalda.png"},
    {"command":"intelligence.compare","body":true,"motion":false},
    {"command":"intelligence.refine","body":true,"region":"torso","preview":true,"motion":false}
]
```

Para cargar un giro completo indica su carpeta con `folder`:

```json
{"command":"intelligence.load","body":true,"folder":"Personaje/Referencias/01_Cuerpo_completo"}
```

| Vista | Archivo PNG o JPEG | Orientación del dibujo |
|---|---|---|
| front | `01_Frente` | De frente |
| back | `02_Espalda` | De espaldas |
| side | `03_Perfil_izquierdo` | Mira hacia la izquierda |
| sideRight | `04_Perfil_derecho` | Mira hacia la derecha |
| top | `05_Superior` | La cara apunta al borde inferior |
| bottom | `06_Inferior` | Los dedos de los pies apuntan al borde superior |
| quarterFront | `07_Tres_cuartos_frontal` | Mira hacia la izquierda |
| quarterBack | `08_Tres_cuartos_posterior` | De espaldas, girado hacia la izquierda |

Las tres vistas `front`, `back` y `side` son obligatorias y las otras cinco, opcionales. La carpeta también admite los nombres cortos `Frente`, `Espalda` o `Atras`, `Perfil` y `Arriba`. Con un cuerpo nativo vinculado, `folder` apoya cada dibujo en el suelo y lo ajusta a la estatura. Con `body` retira además la calibración del atlas, porque medía los dibujos sustituidos. Conserva los anillos de las articulaciones y las zonas guía.

Se priorizan las vistas `body_*` y luego las de la lámina `head_*`. Si faltan ambos conjuntos se usan las vistas generales. Completa el conjunto corporal con las tres vistas obligatorias antes de comparar. De las opcionales, solo la superior interviene en el ajuste, para el grosor de los brazos. La comparación corporal excluye vestuario, cabello e identidad, salvo las orejas visibles, que también aparecen en los dibujos. El ajuste facial `region` igual a `head` se solicita por separado. Los parámetros `motion` y `tpose` controlan la pose de medición.

## Anatomía

- `{"command":"anatomy.create","profile":"male"}` crea un cuerpo en una escena vacía. También admite `female`.
- `{"command":"anatomy.bind","heads":8,"legs":50}` vincula todas las piezas de la escena a una base común. Asume una figura centrada, de pie en metros, eje Y vertical y brazos en A o T. Configura la proporción inicial de cabezas y el porcentaje de altura hasta la entrepierna.
- `{"command":"anatomy.refine"}` restaura la base nativa de fábrica y reemplaza el modelado personalizado. Para afinar la forma existente usa `intelligence.refine`. Requiere topología compatible y vínculo activo. Conserva proporciones, identidad, guías, vestuario, pose y referencias. Abrir un archivo existente conserva las mallas guardadas.
- `{"command":"anatomy.set","values":{"height":176,"heads":7.8,"shoulders":105}}` cambia las medidas indicadas. La altura se mide en cm y legs en porcentaje de altura. shoulders, chest, waist, hips, arms y depth son porcentajes relativos a la base.
- `anatomy.stats` devuelve el perfil, las medidas y la vigencia del vínculo. `anatomy.reset` restablece las proporciones de la base y conserva los rasgos activos.
- `{"command":"anatomy.mode","enabled":true}` muestra los controles y la iluminación de anatomía sin alterar la malla.

| Campo | Rango |
|---|---|
| height | 130–220 cm |
| heads | 6–9 |
| legs | 44–56 % |
| shoulders, arms | 85–115 % |
| chest, hips, depth | 80–120 % |
| waist | 75–125 % |

## Identidad

En una base nativa existente usa `identity.create` sin perfil. La escena debe conservar su vínculo original con Anatomy.

```json
[
    {"command":"identity.create","profile":"female"},
    {"command":"identity.set","values":{"ears":70,"irisColor":"#61bdae","gazeX":30}},
    {"command":"identity.expression","name":"happy","intensity":0.75},
    {"command":"identity.frame"},
    {"command":"identity.stats"}
]
```

| Operación | Parámetros y efecto |
|---|---|
| identity.create | En una escena vacía requiere profile male o female. Añade un rostro y lo encuadra. Conserva el color de piel del cuerpo y, si la cabeza está esculpida, sigue su forma |
| identity.mode | enabled activa o desactiva el panel del visor |
| identity.references | Imágenes de primer plano para front, side y sideRight. Se guardan juntas en el proyecto. |
| identity.clear | Quita el rostro y las orejas. Conserva el cuerpo, su piel, la escultura, el cabello y la ropa |
| identity.frame | Vista opcional en `view` con front, side, sideRight o top. Encuadra el rostro en vista ortográfica, frontal por defecto. Usa camera.set con view orbit para girar o camera.frame para ver la figura completa |
| identity.set | values acepta uno o varios de los campos siguientes |
| identity.expression | name admite neutral, happy, angry, sad, surprised o closed. intensity entre 0 y 1, por defecto 1. Sustituye blink, brow, smile y open |
| identity.reset | Restablece los rasgos y colores del perfil. Conserva las medidas de Anatomy |
| identity.stats | Devuelve values y current. Si el vínculo está inactivo, los cambios de parámetros quedan bloqueados |

En **Rostro**, selecciona una miniatura para encuadrar la cara de frente, de perfil izquierdo, de perfil derecho o desde arriba. En **Expresión**, cada botón muestra el dibujo de ese gesto, y **Neutral** muestra el frente del rostro. Al elegir una expresión en las propiedades, su dibujo aparece al lado. **Dibujar en la mesa…** abre la mesa de referencias. **Superponer** muestra la referencia en la vista ortográfica. El control de opacidad solo afecta al visor. Vuelve a pulsar **Rostro** para regresar desde **Comparar cráneo**. Las tres imágenes se guardan en el archivo DGEN sin sustituir las referencias de cuerpo ni las del ajuste de cráneo.

```json
{"command":"identity.references","front":"Frente.png","side":"Perfil izquierdo.png","sideRight":"Perfil derecho.png"}
```

En MCP conectado, usa `genesis_view` con `{"workspace":"face","view":"sideRight","faceOverlay":true}` para ver el perfil derecho superpuesto.

Los valores numéricos de identity.set son enteros. Los tamaños relativos usan 100 como referencia.

| Campo | Rango | Efecto |
|---|---|---|
| useSculptedHead | true / false | Vincula la forma de Rostro a la malla de Cabeza y cuello. Inicialmente desactivado. |
| anime | 0–100 | Estiliza los planos del rostro, afina párpados y labios, suaviza las sombras de la piel con Celestial y añade luz al iris. El valor inicial es 0. |
| angular | 0–100 | Rasgos angulares. Eleva los ojos, aplana el párpado inferior, afina la pupila, endereza las cejas y define el puente nasal y el labio. En 0 conserva el estilo anterior. |
| jaw | 80–115 | Anchura de la mandíbula |
| skullWidth, skullDepth | −100–100 | Anchura y profundidad craneal |
| forehead, occiput | −100–100 | Proyección de la frente y del occipital |
| nosePlane, jawRise | −100–100 | Puente nasal y elevación del borde inferior de la mandíbula |
| jawTaper, lowerFace | −100–100 | Contorno mandibular y proyección de la mitad inferior del rostro |
| earBase, earHeight | −100–100 | Posición de la base y altura de las orejas |
| earLength, earSweep | −100–100 | Longitud y desplazamiento hacia atrás de la punta |
| earRim | 0–100 | Hélix extendido. Suaviza la inclinación del borde superior y ensancha la base en proporción a la punta élfica (`ears`). El valor 0 conserva el contorno anterior. |
| jawAngle | −100–100 | Elevación y anchura del ángulo mandibular |
| cheeks | −100–100 | Volumen lateral y proyección de los pómulos |
| chinWidth, chinLength, chinDepth | −100–100 | Ancho, largo y proyección del mentón |
| upperLid, lowerLid | −100–100 | Curvatura y apertura de cada párpado. Se conserva al parpadear |
| lash | 50–160 | Grosor relativo del trazo de los párpados |
| nose | 40–155 | Proyección de la nariz |
| ears | 0–100 | De oreja redondeada a punta élfica |
| mouth | 70–130 | Anchura de la boca |
| width, opening | 80–115 y 70–125 | Ancho y alto de los ojos |
| spacing, iris | 88–110 y 75–120 | Separación ocular y tamaño del iris |
| eyeTaper | 0–100 | **Rostro → Ojos → Afinado**. Estiliza la abertura del ojo, el delineado y el pliegue superior. Ajusta el relieve y la altura de cejas e iris sin cambiar la dirección de la mirada ni la malla de la cabeza. El valor 0 conserva el aspecto anterior. |
| eyeProfile | 0–100 | **Rostro → Ojos → Perfil anime**. Ajusta la inclinación del párpado, la punta del delineado y la proporción del iris al girar el rostro. Con Volumen activo también modifica la curvatura del ojo. En 0 conserva la forma anterior. |
| eyeVolume | 0–100 | Curvatura de los ojos y relieve de los párpados. En 0 conserva el aspecto anterior. |
| tilt | −100–100 | Inclinación de los ojos |
| gazeX, gazeY | −100–100 | Mirada. Positivo hacia la derecha o arriba en vista frontal |
| blink, open | 0–100 | Cierre ocular y apertura bucal |
| brow, smile | −100–100 | Inclinación de cejas y curvatura de la boca |
| skinColor, irisColor, inkColor | #RRGGBB | Piel, iris y trazo |

Activa **Rostro → Malla y comparación → Usar malla de Cabeza y cuello** para conservar el perfil esculpido al añadir rasgos. El vínculo se guarda en el proyecto y se mantiene al restablecer el rostro.

```json
{"command":"identity.set","values":{"useSculptedHead":true}}
```

Con el vínculo activo, esculpe la forma en **Cabeza y cuello**. Rostro y Vista final usan esa superficie en los tres niveles de detalle. Los ojos, cejas, párpados y boca se adaptan a ella. Las expresiones animan los trazos y mantienen la mandíbula esculpida fija. Las orejas siguen siendo editables. Puedes comparar el cráneo con la referencia. Para volver a usar los controles de forma y el ajuste paramétrico del cráneo, desmarca la casilla o envía `false`. Se recuperan los parámetros de forma guardados.

En **Rostro → Ojos → Volumen**, la esclerótica, el iris y los brillos comparten una superficie curva. Los párpados la cubren al parpadear. Celestial añade un degradado siguiendo la mirada. El ajuste se guarda en el proyecto y se puede usar con la cabeza esculpida. Para comprobar el perfil del ojo, prueba este valor y gira la vista de tres cuartos a perfil.

```json
{"command":"identity.set","values":{"eyeVolume":78}}
```

Para probar el estilo del elfo en una identidad existente, usa el control **Rostro → Estilo anime** o ejecuta el siguiente comando.

```json
{"command":"identity.set","values":{"anime":100,"width":97,"opening":76,"iris":84,"irisColor":"#59b7b0","upperLid":-45,"lowerLid":-7,"lash":89,"tilt":39}}
```

Con `anime` activo, los trazos faciales se ajustan a la superficie de los niveles de detalle 1 y 2 al evaluar el personaje. La base neutra de Cuerpo se conserva. Para volver al estilo anterior pon `anime` en 0. El resto de controles mantiene sus valores. Los archivos con este rasgo requieren una compilación que lo reconozca.

El control **Rostro → Rasgos angulares** ajusta los trazos sobre la piel. La apertura, la mirada, el parpadeo y las expresiones siguen disponibles. Para usar un estilo de elfo de ojos oliva sobre la cabeza esculpida, combina los siguientes parámetros.

```json
{"command":"identity.set","values":{"useSculptedHead":true,"angular":100,"anime":100,"spacing":108,"tilt":62,"width":98,"opening":78,"upperLid":-52,"lowerLid":-15,"lash":84,"iris":84,"gazeY":-17,"inkColor":"#352222","irisColor":"#abad79","skinColor":"#f2c6ac","smile":-26,"mouth":94}}
```

Para probar los controles en un rostro existente usa `{"command":"identity.set","values":{"jawAngle":-20,"cheeks":15,"chinWidth":-42,"chinLength":40,"chinDepth":7,"upperLid":-25,"lowerLid":-22,"lash":115}}`. Los proyectos anteriores reciben valores neutros para los nuevos controles. [expressions.json](../tests/support/expressions.json) permite probar el ciclo de expresiones con `--replay`.

Para seguir editando usa project.save con un destino .dgp. scene.export guarda únicamente la geometría y los colores actuales. La opción activeOnly omite las otras capas del rostro.

## Cabello

En **Cabello → Referencia 2 × 2**, abre la lámina y elige la altura de la primera fila. Pulsa una miniatura para encuadrar el peinado y activa **Superponer** para ver la guía con opacidad ajustable. Las cuatro vistas quedan integradas en el proyecto al guardar.

```json
{"command":"strands.references","path":"Cabello.png","splitY":45}
```

Al trabajar sobre una base nativa editable, omite `profile` para conservar el cuerpo y el rostro actuales.

```json
[
    {"command":"strands.create","profile":"female","style":"vivo"},
    {"command":"strands.set","values":{"length":103,"volume":108,"wave":20,"color":"#a393c6"}},
    {"command":"strands.edit","index":0,"values":{"width":28,"twist":-20,"shade":114}},
    {"command":"strands.add","points":[[-18,234,55],[-4,209,105],[20,162,127],[8,111,128]],"width":18},
    {"command":"strands.mirror","index":0},
    {"command":"strands.frame"},
    {"command":"strands.stats","index":0}
]
```

| Comando | Parámetros y efecto |
|---|---|
| strands.create | Usa `style: "vivo"` para la melena hasta los hombros con raíces ajustadas y físicas en el clip activo. Se conservan short, bob y long para proyectos y scripts anteriores. En una escena vacía, profile male o female crea también cuerpo y rostro. Si ya hay cabello, sustituye el peinado |
| strands.mode | enabled abre o cierra el panel. guides controla la curva visible. Ambos valen true por defecto. `hairOnly` activa **Solo cabello**. `hairXray` admite `off`, `character` o `hair`. `xrayOpacity` fija la opacidad de la capa elegida entre 5 y 95 %. |
| strands.references | Importa una lámina 2 × 2 desde `path`. Arriba van frente y perfil izquierdo y debajo espalda y vista superior. `splitY` indica la altura porcentual de la primera fila, de 10 a 90, con 50 por defecto. Conserva las referencias del rostro y del cuerpo. |
| strands.frame | Encuadra el cabello en vista sólida. `view` admite las vistas de camera.set y usa front por defecto. |
| strands.set | values admite length y volume de 65 a 145, wave de 0 a 100, color #RRGGBB y los ajustes regionales frontVolume, crownVolume, backVolume, napeVolume y sideVolume de 75 a 125 |
| strands.stats | Devuelve count, style, values y current. Con index incluye guide y sus puntos originales |
| strands.edit | index y values con una o varias propiedades del mechón |
| strands.align | Ajusta una referencia de cabello de forma independiente. `view` admite front, side, back o top. `scale` de 50 a 160, `x` e `y` de −50 a 50, en porcentajes de la altura escalada de la lámina. X positivo desplaza a la derecha, Y positivo hacia abajo. Para restaurar usa 100, 0, 0. |
| strands.profile | Copia espesor, afinado y orientación de `index` a su capa, incluidos los mechones ocultos. Conserva las curvas, el ancho, el giro y el tono de cada guía. |
| strands.comb | Peina la capa de `index` alrededor del punto `knot` (desde 1 hasta el último). `radius` entre 1 y 160 y `delta` XYZ en unidades de cabeza. El desplazamiento disminuye con la distancia 3D. Omite raíces, guías ocultas y otras capas. |
| strands.add | points y propiedades opcionales en la raíz del comando. Agrega una guía al peinado |
| strands.layer | Añade una capa de mechones secundarios. count de 1 a 32, hasta 16 por omisión. Máximo de tres capas secundarias y 192 guías totales. Cada capa necesita al menos count guías base de ancho 10 o superior |
| strands.duplicate | index. Crea una copia desplazada ocho unidades hacia +X |
| strands.mirror | index. Refleja la curva, el eje, el giro y la onda sobre el plano X = 0 |
| strands.remove | index. Elimina la guía y renumera las posteriores |
| strands.diagnose | Distancia de cada raíz visible al cráneo esculpido, en milímetros |
| strands.anchor | Ancla las raíces y desvanece el desplazamiento en el primer tercio de cada guía |
| strands.hairline | Ancla y modifica el nacimiento de las guías frontales |
| strands.fit | Combina el ajuste del nacimiento con la adhesión al cráneo |
| strands.coverage | Mide el pelo cercano a la piel en la frente y las sienes. `lowerMm` desplaza el borde de estudio de −8 a 10 mm. Por defecto baja 8 mm. |
| strands.fill | Genera relleno editable a partir de los huecos. Usa el mismo `lowerMm` de cobertura. Admite `preview` y `replaceFill`, ambos falsos por defecto. |
| strands.compare | Mide la coincidencia con las vistas de cabello cargadas |
| strands.clear | Quita todo el cabello y mantiene la base y la identidad |

Los índices empiezan en 0 y se admiten hasta 192 guías. Los parámetros de ajuste numéricos son enteros. La lista `points` contiene de 3 a 16 posiciones XYZ desde la raíz a la punta. Se usan coordenadas locales con el origen a la altura del mentón, 225 unidades hasta la coronilla, +Y hacia arriba y +Z hacia el frente. Cada punto debe estar a menos de 1000 unidades del origen y separado al menos una unidad de sus vecinos. Los ajustes globales se aplican después de leer los puntos.

Cada guía admite `width` de 2 a 85 unidades, `twist` de −180 a 180 grados, `shade` de 55 a 155 y `axis` como vector inicial de anchura de longitud mayor que 0,01 y menor que 10. El campo booleano `mirrored` indica el sentido de la ondulación. Al exportar con scene.export se incluyen las mallas resultantes. Las guías solo se conservan mediante project.save con el vínculo activo.

**Volumen por zonas** modifica la silueta en el frente, la coronilla, la parte posterior, la nuca y los laterales. Cada valor parte de 100, también al abrir un proyecto anterior. El cambio se atenúa junto al casquete y las raíces. La nuca se comprime horizontalmente y mantiene la longitud. La protección aproxima el cráneo con la envolvente del casquete y no corrige cruces preexistentes. **Restablecer zonas** devuelve los cinco controles a 100 sin deshacer las ediciones de las guías.

```json
{"command":"strands.set","values":{"crownVolume":96,"backVolume":79,"napeVolume":84,"sideVolume":100}}
```

### Integración capilar

Los comandos de raíces admiten un `index` opcional. Si lo omites se revisan todas las guías visibles. `strands.edit` acepta `{"values":{"protected":true}}` para excluir una guía del ajuste, el peine y la copia del perfil de capa. La protección permite seguir editando esa guía directamente. Los controles globales de volumen siguen afectando a todo el peinado.

`strands.anchor`, `strands.hairline` y `strands.fit` admiten `preview:true` para calcular el informe sin escribir cambios. La raíz se sitúa 1 mm dentro del cráneo. Se mantiene la punta de la guía. Al cambiar las proporciones craneales se recalcula el contacto de las guías vinculadas. El informe contiene `changed`, `issues` y `roots`. Cada entrada incluye `index`, `beforeMm`, `distanceMm` y `state`. Las distancias negativas indican penetración.

| Color | Estado | Distancia |
|---|---|---|
| Verde | ok | −2 a 2 mm |
| Amarillo | gap | Más de 2 y hasta 5 mm |
| Rojo | deep o floating | Menos de −2 o más de 5 mm |
| Azul | protected | Guía protegida, excluida de las alertas |

Para el nacimiento usa `lowerMm` de −25 a 25 (positivo baja), `width` de 75 a 125 %, `peakMm` de 0 a 20 y `coverage` de 0 a 100 % para las sienes. Los valores iniciales son 0, 100, 0 y 0. En `strands.fit`, `adhesion` de 0 a 100 % controla cuánto se acercan los primeros puntos al cuero cabelludo y parte de 40. Los cambios de nacimiento se acumulan si vuelves a aplicarlos.

```json
{"command":"strands.fit","lowerMm":6,"peakMm":3,"coverage":25,"adhesion":5,"preview":true}
```

En **Cabello → Comparar**, turquesa indica pelo exclusivo del modelo y coral pelo exclusivo de la referencia. La máscara automática estima los tonos rubios. Usa el botón izquierdo para añadir y el derecho para borrar, pulsa **Recalcular** y después **Guardar máscaras**. **Automática** descarta la corrección de esa vista. Cargar otra lámina reinicia las máscaras.

`strands.compare` proyecta las mallas visibles en reposo con prueba de profundidad. Devuelve `iou` (intersección sobre unión en porcentaje), `manual` y `maskPixels` por vista. Una máscara vacía da una puntuación nula. En `front`, `fringe` mide el pelo en la zona del flequillo y `forehead` el espacio libre de pelo en una ventana central más estrecha. La alineación y la segmentación afectan a estos valores. Las medidas describen superficies proyectadas y dejan fuera el parecido del trazo o del color.

En MCP, `genesis_hair_roots` diagnostica sin argumentos. Usa `{"operation":"fit","lowerMm":6,"adhesion":5}` para simular. Admite también `anchor` y `hairline`. Aplica los cambios con `genesis_edit` sin el campo `preview`. Para recibir el informe y los PNG en orden frente, perfil, espalda y arriba, usa `genesis_compare` con `{"hair":true}`.

### Integración capilar multicapa

En **Cabello → Ajuste y revisión → Cobertura y relleno**, ajusta el borde de estudio y pulsa **Simular**. El mapa se lee de sien a sien con la parte alta del nacimiento arriba. Los puntos rojos siguen expuestos, los verdes reciben cobertura nueva y los grises ya estaban cubiertos. **Ver antes** restaura la escena inicial y **Aplicar** guarda una sola edición. Activa **Rehacer** para sustituir el relleno existente. Esto reemplaza también las ediciones manuales de esas dos capas. Si una guía de relleno está protegida, la operación se cancela.

```json
{"command":"strands.coverage","lowerMm":8}
{"command":"strands.fill","lowerMm":8,"preview":true}
{"command":"strands.fill","lowerMm":8}
```

Ejecuta cada línea por separado. Para consultar o simular por MCP usa `genesis_hair_roots` con `{"operation":"coverage"}` o `{"operation":"fill","lowerMm":8}`. Para aplicar envía `strands.fill` en `genesis_edit` sin `preview`.

El detector lanza 27 × 7 segmentos de 10 mm perpendiculares al cráneo esculpido. Busca cruces con los triángulos de mechones visibles y excluye el casquete. `samples` indica el total. `exposed` y `remaining` cuentan los puntos expuestos antes y después. Cada fila de `before` y `after` contiene un 1 para piel expuesta y un 0 para cobertura. La medición se limita a esta franja. Comprueba el resultado al girar el visor, en especial bajo el flequillo.

El motor conserva las capas exteriores 0 a 3. Añade guías interiores en la capa 4 y guías de transición en la 5. `inner` y `transition` indican cuántas se crean. `removed` cuenta las retiradas y `changed` suma altas y bajas. Si ya hay relleno, `layered` es verdadero y repetir la operación no añade duplicados. Con `replaceFill:true` se analiza el peinado exterior después de retirar ambas capas de relleno. Las escenas de versiones anteriores siguen siendo legibles. Guarda una copia para abrir el peinado original con un editor anterior.

### Inspección del contacto

Activa **Solo cabello** en el panel de **Cabello** para ver únicamente los mechones visibles. El personaje y el casquete `Hair.Cap` se ocultan en el visor y en el árbol de escena hasta que desactives la casilla o salgas de Cabello. La casilla de aislamiento solo afecta a este modo y se conserva al volver a él durante la sesión del documento. No cambia el historial ni la visibilidad guardada o exportada. En MCP conectado usa `genesis_view` con `{"workspace":"hair","hairOnly":true}` y cambia a `false` para volver a ver al personaje.

Para revisar la unión con la piel en vista sólida, desactiva **Solo cabello** y elige **Personaje translúcido** para ver los mechones a través de la cabeza o **Cabello translúcido** para seguir la superficie de la piel bajo el flequillo. Ajusta **Opacidad** y gira el visor. Los mechones de la nuca también pueden verse a través de la cara. Comprueba el perfil antes de interpretar una superposición como un cruce. **Vista normal** desactiva la transparencia. Cada documento abre con vista normal, sin aislamiento y con opacidad de inspección del 45 %. Estos ajustes solo afectan al visor de Cabello.

En la consola del editor usa `{"command":"strands.mode","hairOnly":false,"hairXray":"character","xrayOpacity":45}`. En MCP conectado usa `genesis_view` con `{"workspace":"hair","hairOnly":false,"hairXray":"hair","xrayOpacity":45}`. Para volver a la vista normal usa `"hairXray":"off"`.

En **Cabello**, elige una vista y activa **Superponer** para alinear la imagen. Selecciona una guía y pulsa **Perfil anime** para aplicar el segundo comando del ejemplo. **A la capa** comparte ese perfil. Activa **Peine** y arrastra un punto de la guía para ajustar el volumen de la zona. Cada arrastre se deshace en un paso y Esc lo cancela.

```json
[
    {"command":"strands.align","view":"front","scale":103,"x":0,"y":-2},
    {"command":"strands.edit","index":0,"values":{"thickness":52,"taper":22,"follow":80}},
    {"command":"strands.profile","index":0},
    {"command":"strands.comb","index":0,"knot":2,"radius":48,"delta":[4,2,-1]}
]
```

En `strands.add` y `strands.edit`, `thickness` controla el espesor relativo de la sección (20 a 140 %), `taper` afina la punta con valores positivos y conserva más ancho con valores negativos (−50 a 80). `follow` orienta la sección tangente al cráneo antes del giro (0 a 100 %). Los proyectos sin estos campos conservan los valores 100, 0 y 0. En el visor con iluminación Celestial, reducir el espesor también suaviza el volumen de la luz y dibuja reflejos en función de la posición dentro del mechón.

## Vestimenta

En una escena vacía, indica el perfil y el conjunto. Sobre una base nativa con vínculo activo, omite `profile` para vestir al personaje actual. Ejecutar `atelier.create` otra vez reemplaza el conjunto y sus ajustes.

```json
[
    {"command":"atelier.create","profile":"male","style":"aurora"},
    {"command":"atelier.set","values":{"length":80,"sleeve":12,"fabric":"#f2eff9","stone":"#55d9ff"}},
    {"command":"atelier.frame","region":"full"},
    {"command":"atelier.stats"}
]
```

| Operación | Efecto |
|---|---|
| atelier.create | style admite aurora, hooded, astral, ranger o academy. En una escena vacía se requiere profile male o female, que también crea rostro y cabello |
| atelier.mode | En el editor, enabled activa Vestimenta y encuadra la figura o vuelve a Personajes |
| atelier.preview | Solo en el editor con Vestimenta y un traje activos. Elige pose, frame entero desde 0 y play booleano. Por defecto usa base, 0 y false. Acepta wind en pruebas animadas con físicas. Devuelve pose, frame y frames |
| atelier.frame | region admite full, bust, waist o boots. Por defecto usa full |
| atelier.set | values actualiza una o más propiedades de la tabla siguiente |
| atelier.reset | Restablece el corte, los accesorios, el tejido y los colores del conjunto actual |
| atelier.clear | Retira todo el vestuario |
| atelier.stats | Devuelve current, values y parts, el número de mallas de vestuario vinculadas |

| Campo | Valores |
|---|---|
| ease | Holgura de 5 a 23 |
| sleeve | De 2 a 12 filas de la manga |
| length | Longitud del faldón de 22 a 84. El bajo se limita según la altura disponible |
| flare, folds | Vuelo e intensidad de los pliegues de 0 a 100 |
| jewel | Tamaño del broche de 60 a 140 % |
| slim | Entalle de 0 a 100. Corta la ropa sobre un maniquí con brazos, hombros y torso más delgados, sin modificar el cuerpo. Aurora empieza en 70, el Manto encapuchado en 85 y los demás conjuntos en 0, igual que los proyectos anteriores. Con un valor mayor que 0, `scene.export` omite la piel que cubre la ropa |
| simulate | Booleano. Activa la simulación del faldón o las tiras de Aurora ligera. Por defecto true, también al abrir conjuntos anteriores |
| weight, flexibility, dissipation | Peso, flexibilidad y amortiguación del tejido. Enteros de 0 a 100, con valor inicial 50 |
| coat, collar, belt, bracers, boots, brooch | Booleanos para faldón, cuello y hombros, cinturón, brazales, botas y broche |
| cape | Booleano para la capa, disponible en cualquier conjunto. Nace de los hombros, bajo la capucha caída. Ocupa la simulación del faldón: al activar `cape` se desactiva `coat`, y al revés. Un comando con ambos en true se rechaza. Por defecto false, también en los proyectos anteriores |
| capeEnd | Bajo de la capa: `straight` recto, `vee` en punta o `split` en dos colas. Empieza en `vee` |
| capeLength, capeFlare | Largo de la capa de 60 a 122 cm y vuelo de 0 a 100. Empiezan en 118 y 50. `folds` ajusta sus pliegues |
| hood | Booleano para la capucha, disponible en cualquier conjunto. El cabello se recoge debajo sin modificar las guías del peinado y se mueve con la cabeza. Al retirarla recupera su forma. Activa en `hooded`; es false en los demás conjuntos y en los proyectos anteriores |
| hoodDown | Booleano. Con `hood` activo, deja la capucha caída sobre la espalda y libera el cabello. Por defecto false, también en los proyectos anteriores |
| tail | Corte del faldón de Aurora y del Manto encapuchado: `classic` de una pieza, o cinco paneles con la espalda en V (`vee`), recta (`straight`) o en dos colas (`split`). El Manto encapuchado empieza en `vee`. Los demás conjuntos y los proyectos anteriores usan `classic` |
| points, opening, steps | Largo de las puntas laterales, abertura delantera y escalón entre paneles, de 0 a 100. Empiezan en 50, 25 y 50. Requieren un corte en paneles |
| border | Ancho de la banda del bajo de 12 a 60, en milésimas de la escala del cuerpo, con valor inicial 28. Requiere un corte en paneles |
| fabric, lining, leather, metal, stone | Colores #RRGGBB de tela, forro, cuero, metal y piedra |

En `atelier.preview`, las poses fijas son `base`, `down`, `raised`, `elbowBend` y `squat`. Las pruebas animadas son `breeze`, `walk`, `run`, `wave` y `current`. Esta última requiere un clip activo. `breeze` usa el reposo animado con viento 72. El parámetro opcional `wind` admite enteros de 0 a 100 y solo afecta a la prueba actual. Reproduce o detén la prueba en el panel sin cambiar el clip ni el historial. Salir de Vestimenta o elegir `base` cancela la prueba.

```json
[
    {"command":"workspace.set","name":"outfit"},
    {"command":"atelier.set","values":{"simulate":true,"weight":15,"flexibility":85,"dissipation":20}},
    {"command":"atelier.preview","pose":"breeze","wind":85,"frame":25},
    {"command":"atelier.preview","pose":"run","frame":4},
    {"command":"atelier.preview","pose":"base"}
]
```

Las prendas ajustadas toman las influencias de las articulaciones del cuerpo nativo. El visor y `motion.export` omiten las caras interiores cubiertas por las piezas visibles. El archivo DGEN conserva la malla completa. Los cuatro cortes nativos comparten la simulación del faldón. El editor ofrece los ajustes de seda (15, 85, 20), lino (50, 50, 50) y paño (90, 20, 85) en el orden `weight`, `flexibility`, `dissipation`.

En Aurora sin faldón, activa `belt` y `simulate` para que las dos tiras de la faja se muevan de forma independiente. Cada tira tiene diez segmentos. El borde superior sigue la cintura y el adorno dorado acompaña la punta. Los parámetros del tejido y del clip también se aplican a las tiras.

Con `coat` y `simulate` activos, `motion.set` controla el movimiento del faldón mediante `physics`, `clothSwing`, `stiffness`, `damping` y `wind`. Usa `physics: true` y un `clothSwing` mayor que cero. Los ajustes del tejido se guardan en el conjunto y los del clip en la animación. La simulación se calcula a 120 Hz sobre la pose final. Mantiene 15 anclajes de cintura y mueve 45 puntos compartidos por tela, forro y ribetes. La exportación animada GLB guarda rotaciones y traslaciones en los canales `Cloth.1.1` a `Cloth.15.3`. Los cortes en paneles usan 17 anclajes y mueven 85 puntos, de `Cloth.1.1` a `Cloth.17.5`.

Con `cape` y `simulate` activos, la capa cuelga de 13 anclajes en el pecho y mueve 65 puntos, de `Cloth.1.1` a `Cloth.13.5`. Choca con el torso, los brazos, las piernas y el calzado, y el aire de la carrera la levanta. Con `belt`, las dos tiras de la faja añaden 20 puntos a continuación. Como en los paneles, el cabello usa 14 cadenas.

Los contactos aproximan las piernas y el calzado con cápsulas. Comprueba manualmente los giros y posturas extremas. En los cortes en paneles, cada panel conserva su lugar sobre el vecino. La simulación no considera otras autocolisiones, el contacto con las manos ni los objetos de la escena.

Los controles numéricos aceptan enteros. Las distancias de corte se refieren a la base de 180 cm y se escalan con la estatura. La holgura usa milímetros de referencia y el largo usa centímetros.

`{"command":"scene.export","path":"vestuario.glb","wardrobeOnly":true}` exporta todas las piezas del conjunto activo, incluidas las ocultas en el árbol. No se puede combinar con `activeOnly`. Guarda los parámetros editables mediante project.save en un archivo .dgp.

## Celestial

Este lote aplica luz y cambia una pieza de un proyecto de Atelier abierto.

```json
[
    {"command":"celestial.apply","preset":"moon"},
    {"command":"celestial.set","values":{"azimuth":-45,"width":15,"ink":"#221d38"}},
    {"command":"celestial.material","object":"Wear.Jewels","values":{"role":"gem","color":"#56cbee","emission":22}},
    {"command":"celestial.frame","region":"portrait"},
    {"command":"view.capture","path":"retrato.png"}
]
```

| Operación | Efecto |
|---|---|
| celestial.mode | Abre el panel. Usa enabled false para cerrarlo sin afectar al sombreado |
| celestial.apply | Activa el sombreado y sustituye los ajustes globales con preset studio (predeterminado), sunset o moon. Conserva los ajustes por pieza |
| celestial.set | Cambia solo los campos de iluminación y líneas indicados en values |
| celestial.material | Modifica los campos de values de la malla object o de la selección actual. El parámetro opcional `enable: true` activa el sombreado en el mismo paso |
| celestial.clearMaterial | Restaura el material automático de object o de la selección |
| celestial.frame | `region` admite `portrait` para retrato, `shoulders` para los hombros, `neckBase` para la unión del cuello con el pecho, `pelvis` para la cadera, `legs` para ambas piernas y `full` para la escena completa. Para primeros planos usa `handLeft`, `handRight`, `footLeft` o `footRight`. Los pies se muestran a tres cuartos |
| celestial.stats | Devuelve lighting, materials y, si hay selección, object y el material resuelto |
| celestial.reset | Desactiva el sombreado y borra los ajustes de Celestial. Admite deshacer |

**Iluminación** admite enteros, booleanos y colores hexadecimales completos.

| Campos de values | Dominio y unidad |
|---|---|
| enabled, clean | Booleanos. clean oculta la cuadrícula, los ejes, las referencias y los rótulos en la vista de presentación |
| azimuth, elevation | De −180 a 180 y de −90 a 90 grados respecto a la cámara |
| threshold | De −100 a 100. Al subirlo aumenta el área de sombra |
| hairInk | De 0 a 100. **Material → Estilo → Trazo del pelo** realza los bordes de los mechones y afina la línea en las puntas. Usa el color de tinta y el grosor global. El valor 0 conserva el dibujo anterior. Solo afecta a la vista Celestial y a sus capturas. |
| rootShadow | De 0 a 100, inicialmente 0. Sombra sobre la piel que se atenúa en el primer 40 % del mechón. Se combina con hairShadow en el visor. |
| hairShadow | De 0 a 100. **Material → Luz → Sombra del pelo** oscurece la piel y las orejas junto a los mechones visibles. El valor inicial es 0. La sombra de contacto se calcula en el visor Celestial y se guarda como ajuste en el proyecto. No se hornea en las exportaciones. |
| softness, shadow, rim, gloss | De 0 a 100 para transición, intensidad de sombra, contraluz y reflejos |
| width | De 0 a 40 décimas de píxel. Cero desactiva el pase de tinta |
| clothFolds | De 0 a 100, inicialmente 80. **Material → Estilo → Pliegues de tela** dibuja los pliegues y una sombra plana sobre las prendas de tela. El valor 0 conserva el sombreado anterior. Solo afecta al visor |
| clothShade | #RRGGBB para la sombra de las prendas. **shadow** regula su intensidad |
| light, shade, ink, background | #RRGGBB para luz, sombra, contornos y fondo |

**Material por pieza** admite role (cloth, skin, hair, metal, gem, leather, eye, ink y, para objetos estáticos, glass, elixir, essence, aura, cabochon o polished), color (#RRGGBB), shine y emission (enteros de 0 a 100) y outline (booleano). Un cambio parcial conserva las propiedades que ya se editaron. El resto sigue el tipo de acabado y el color de la malla. El proyecto conserva los ajustes por nombre, incluso si una prenda se oculta o se regenera. Si otra pieza reutiliza ese nombre, heredará sus ajustes.

En un proyecto anterior utiliza celestial.apply o activa enabled mediante celestial.set para visualizar los cambios. Al desactivar enabled se recuperan también los colores originales en la exportación. GLB incluye el nombre de pieza y acabado, color, metalicidad, rugosidad y emisión aproximadas. OBJ utiliza el color difuso. Las bandas, el contorno y la iluminación del visor se conservan en el .dgp y se ven en las capturas PNG.

### Líneas anatómicas

```json
{"command":"celestial.set","values":{"lineMode":"anime","lineWidth":20,"lineColor":"#492935","lineOpacity":89,"lineJaw":100,"lineNeck":85,"lineTorso":84}}
```

En MCP envía el comando dentro de `commands` en `genesis_edit`. Lee los ajustes con `celestial.stats` en la consola. El pase de líneas interiores se aplica a la malla Body nativa en el visor Vulkan. La iluminación exterior y el contorno de Celestial mantienen sus propios controles.

| Campo en values | Efecto |
|---|---|
| lineMode | `auto` respeta la configuración anterior del espacio. `solid` desactiva la tinta, `anatomy` sombrea en gris y `anime` utiliza Celestial |
| lineColor | Color hexadecimal completo #RRGGBB |
| lineWidth | Entero de 0 a 40 en décimas de píxel lógico. Cero oculta los trazos interiores |
| lineOpacity, lineSoftness | Opacidad y suavizado de los bordes, de 0 a 100 |
| lineSensitivity | Influencia de la curvatura sobre las guías y los detalles de extremidades, de 0 a 100 |
| lineFade, lineAngle | Atenuación a distancia y en ángulos rasantes, de 0 a 100. `lineAngle` también atenúa la línea mandibular en contrapicado |
| jawShadow | Sombra bajo la mandíbula en Anime y Anatomía, de 0 a 100 (0 por defecto) |
| lineJaw, lineNeck, lineTorso, lineArms, lineHands, lineLegs, lineFeet, lineArt | Intensidad de cada zona y del dibujo libre, de 0 a 100 |
| lineStrokes | Lista de trazos. Cada trazo contiene dos o más puntos XYZ en la piel en reposo. El límite conjunto es de 96 puntos. Una lista vacía borra todos los trazos |

Los puntos se expresan en coordenadas locales relativas al origen anatómico, a escala de 1800 unidades de estatura. El visor interpola estas coordenadas mientras anima el personaje. Un cambio grande de proporciones o una nueva escultura puede desplazar la piel respecto a un trazo guardado. Para dibujar usa **Ctrl + Mayús + arrastre izquierdo** sobre la base sin pose ni mapas de diagnóstico. La selección de una luz con `celestial.apply` conserva los trazos y sus controles. `celestial.reset` borra todos los ajustes de Celestial, incluidos los trazos.

## Motion

El siguiente lote parte de un personaje nativo con el vínculo de Anatomía activo.

```json
[
    {"command":"motion.create","clip":"wave"},
    {"command":"motion.set","values":{"physics":true,"wind":24,"damping":55}},
    {"command":"motion.key","bone":"Head","frame":0,"rotation":[0,0,0]},
    {"command":"motion.key","bone":"Head","frame":36,"rotation":[-5,12,0]},
    {"command":"motion.seek","frame":18},
    {"command":"motion.mode","bones":true},
    {"command":"view.capture","path":"esqueleto.png"},
    {"command":"motion.export","path":"saludo.glb"}
]
```

En **Animación → Animaciones**, el buscador filtra los clips guardados por nombre, categoría o tipo de movimiento. Ignora las mayúsculas, los acentos y los separadores. Por ejemplo, busca `run relaxed` para encontrar `Run_Relaxed`. Las categorías se deducen del nombre y del movimiento de base. Cada tarjeta muestra el personaje en ese clip y su duración en segundos. Pasa el puntero para verla en movimiento y haz clic para abrirla. Las vistas previas se dibujan en segundo plano, sin el detalle fino del cuerpo, y se actualizan al cambiar el clip o el personaje. Filtrar mantiene la animación actual hasta que elijas otra.

| Operación | Efecto |
|---|---|
| motion.mode | enabled abre o cierra el panel. bones muestra el esqueleto y `strain` activa el mapa de deformación en el visor. Ambos están desactivados por defecto |
| motion.create | Crea y encuadra un clip. Reemplaza el anterior, incluidas claves y física, salvo que tenga nombre: en ese caso queda guardado. Admite deshacer. En `run`, el booleano opcional `stable` activa Carrera estable |
| motion.store | Guarda el clip activo dentro del proyecto con `name`, de 1 a 60 caracteres. Desde ese momento sus cambios se conservan con ese nombre. Si ya tenía otro, crea una copia y sigue en ella. Admite hasta 64 |
| motion.recall | Pone en pantalla la animación guardada `name`. Conserva los cambios de la que estaba activa y mantiene los pivotes del esqueleto actual, para que todas sigan al mismo cuerpo |
| motion.forget | Quita `name` de la lista. Si es la activa, sigue en pantalla sin nombre. Admite deshacer |
| motion.import | Importa una toma BVH local. Admite tramo, escala, eje vertical, nombres de huesos y desplazamiento de raíz |
| motion.blend, motion.unblend | Mezcla y retira una segunda toma del proyecto activo |
| motion.contacts | Mide avance y deslizamiento en todos los apoyos de la carrera o caminata. Solo lectura |
| motion.quality | Revisa un clip completo. Admite `full` y `summary`. Solo lectura |
| motion.preset | `name` igual a `run` aplica el ajuste de carrera y conserva las claves |
| motion.footRig | Mide los 34 pivotes de los pies y las alturas de apoyo en reposo o en un instante del clip |
| motion.strain | Consulta las deformaciones de la piel en `frame` o en el cuadro actual. Disponible en la consola del editor |
| motion.stats | Devuelve ready, clip, name, clips, frame, frames, fps, bones, keys, ik, interpolation, preserveVolume, physics, wind y damping |
| motion.play | Reproduce con la velocidad y el bucle elegidos en el editor. enabled false pausa. En lotes con --quit usa motion.seek para elegir el fotograma de cada captura |
| motion.seek | Pausa y muestra frame. La navegación no genera entradas de historial |
| motion.key | Añade o sustituye una clave para bone en frame. rotation es el ajuste local [X,Y,Z] en grados de −120 a 120 por eje |
| motion.tangent | Asigna una pendiente de entrada y salida a un eje de una clave FK |
| motion.ik | Guarda una clave IK para una muñeca o un tobillo con `bone`, `frame`, `target`, `pole`, `weight` y `radius` opcional |
| motion.removeIK | Retira la clave IK de `bone` en `frame` y conserva sus giros FK |
| motion.handPose | Escribe en `frame` las 15 rotaciones de los dedos de cada mano elegida. `side` admite `left`, `right` y `both`. `pose` admite `normal`, `spread`, `grip`, `opposition` y `pinch`. `strength` es un entero de 0 a 100, por defecto 100. El valor 0 escribe reposo. |
| motion.footPose | En `frame` guarda por pie una clave de talón, 15 de antepié y dedos o 16 en reposo, según el gesto. Usa `side` con `left`, `right` o `both`. Elige `pose` entre `normal`, `toeCurl`, `toeLift`, `toeSpread`, `toePush`, `heelIn` y `heelOut`. La intensidad `strength` va de 0 a 100 y se inicia en 100. |
| motion.transfer | Mueve las claves de `from` a `to` con `copy` en false o las duplica con true. El campo opcional `bone` limita la operación a un solo hueso. `layer` admite `fk`, `ik` o `all`. El valor predeterminado es `fk` si se indica hueso y `all` en caso contrario. El cursor pasa al destino |
| motion.remove | Elimina la clave de bone en frame |
| motion.set | Actualiza uno o más campos de values. `preserveVolume` y `physics` son booleanos, wind y damping son enteros de 0 a 100. `frames` admite de 12 a 600 fotogramas. `interpolation` admite `smooth`, `flow` y `linear` |
| motion.clear | Retira el clip y sus claves. Conserva las mallas |
| motion.export | Guarda las mallas visibles, el esqueleto, sus pesos y el clip completo en path con extensión .glb. `allClips` en true añade las animaciones guardadas sobre el mismo esqueleto, que sigue los ajustes de piel de la activa. La respuesta incluye los nombres en `clips` |

### Deformación anatómica

### Esqueleto anatómico

Con un cuerpo nativo activo, `{"command":"motion.skeleton"}` devuelve los 83 pivotes de reposo y sus padres en `joints`. Cada elemento de `shapes` describe una pieza visual por nombre, índice de matriz (`driver`), extremos y radio en metros. Las piezas siguen la animación y no añaden pistas editables. En las guías curvas del fémur y la tibia, `rings` contiene los siete centros interiores en metros, ordenados desde `start` hasta `end`. Si falta, los centros se interpolan en línea recta. En la rodilla, `Patella.L` y `Patella.R` siguen la mitad del giro cuando está activo `preserveVolume` y siguen la tibia al desactivarlo.

### Pivotes y límites

Con un clip activo se puede ajustar el rig sin reescribir las claves.

```json
{"command":"motion.rig","values":{"limits":true}}
{"command":"motion.pivot","bone":"Shin.L","offset":[3,0,-2],"mirror":true}
```

El desplazamiento XYZ absoluto se mide en mm desde la base del personaje. El máximo es 40 mm de distancia, o 5 mm en dedos, antepié y talón. Para volver al origen usa `[0,0,0]`. La simetría invierte X en el lado opuesto. Los límites actúan sobre los giros locales antes y después de IK. Pueden impedir alcanzar el objetivo. Los ajustes se conservan al reemplazar el clip y se eliminan con `motion.clear`.

En **Anatomía del rig**, mantén pulsado **Mínimo** o **Máximo** para probar el giro principal desde reposo. El arco dorado representa su intervalo. Los rangos son guías estilizadas.

### Escápulas y torsión

`{"command":"motion.rig","values":{"twist":true}}` activa dos escápulas y ocho soportes de torsión. La rotación escapular sigue la elevación y el avance del brazo. El giro de cada extremidad se distribuye según la distancia a la articulación. Los auxiliares son derivados, sin claves propias. Con esta opción la paleta GLB contiene 103 matrices, incluidas las diez ranuras de volumen. Con respuesta muscular, la paleta contiene 113 matrices. Los soportes de los codos `Olecranon.L` y `Olecranon.R` ocupan las dos últimas posiciones. Identifica los auxiliares por nombre si reutilizas un GLB anterior.

### Respuesta muscular

`{"command":"motion.rig","values":{"muscle":60}}` establece la intensidad entre 0 y 100. El valor cero desactiva la capa. La flexión mueve diez auxiliares para bíceps, cuádriceps, rótulas, palmas y codos. Se combina con `motion.set` y `preserveVolume` para sostener el contorno articular. El GLB incorpora los desplazamientos locales y las rotaciones. Es una aproximación artística al volumen.

### Curvas FK

`motion.tangent` ajusta un eje de una clave FK existente. La interpolación general se mantiene en los canales sin editar.

```json
{"command":"motion.tangent","bone":"Head","frame":0,"axis":"X","mode":"manual","in":-0.5,"out":1.25}
```

Elige X, Y o Z. En modo `manual`, `in` y `out` son grados por fotograma entre −120 y 120. `flat` frena al pasar por la clave. `linear` toma la pendiente de la recta al vecino de cada lado. `auto` quita el ajuste. Los segmentos que tocan una tangente explícita usan interpolación cúbica de Hermite en ese eje, limitada a ±120°. En el otro extremo se usa la pendiente de la interpolación elegida. Una sola clave mantiene un valor fijo.

`motion.transfer` incluye las tangentes de las claves FK. `motion.remove` las elimina junto con su clave. El editor grafica el ajuste local antes de las restricciones de IK, límites articulares y correcciones automáticas. El visor evalúa los segmentos editados en cuartos de fotograma y el GLB guarda 120 muestras por segundo para estos clips. La duración se mantiene.

### Peso e inercia

```json
{"command":"motion.set","values":{"inertia":90,"weightShift":45,"gazeStability":65}}
```

Los tres porcentajes van de 0 a 100 y parten de cero. `inertia` suaviza el recorrido de la pelvis con un filtro cuadrático cíclico y produce un pequeño retraso en la inclinación del tórax. `weightShift` desplaza el peso hacia la pierna que recibe la carga cuando hay contacto con el suelo. Se suma al equilibrio del rig. `gazeStability` amortigua giros rápidos en coordenadas globales y reparte la corrección entre la cabeza y el cuello. Las tres operaciones conservan las claves editables.

Al combinar `inertia` y `footLock`, la pelvis sigue una curva cúbica entre los cuadros resueltos y la rodilla del pie apoyado absorbe la diferencia. Se respeta la interpolación previa en intervalos con objetivos IK manuales activos. En carrera se reserva flexión al aterrizar según la longitud de la pierna para que la rodilla empiece a ceder antes del impacto.

La IK compensa el desplazamiento en los apoyos y los objetivos manuales antes de fijar los pies. El alcance del esqueleto y los límites articulares acotan la compensación. Durante el vuelo se mantiene separación positiva del suelo.

### Movimiento secundario

```json
{"command":"motion.set","values":{"physics":true,"secondaryDynamics":true,"hairSwing":75,"clothSwing":65,"stiffness":50,"wind":25,"damping":70}}
```

Con `physics` activo, `secondaryDynamics` selecciona la respuesta a la aceleración del cuerpo. Por defecto conserva el cálculo anterior. La intensidad de las puntas del cabello (`hairSwing`) y del faldón (`clothSwing`), la rigidez (`stiffness`), el viento y el amortiguamiento admiten enteros de 0 a 100. Una intensidad de cero conserva el giro de la pista original sin añadir oscilación en esa zona.

Desde **Cabeza → Cabello**, crea la melena viva o reemplaza el peinado actual. **Probar movimiento** activa la física del clip actual y abre la reproducción en Animación. Si no hay clip, crea una caminata. Los clips nuevos de esta melena activan la dinámica salvo en la pose de reposo. Ajusta **Cabello y faldón** y **Usar aceleración del cuerpo** en **Animación → Física**.

Genesis agrupa los mechones nativos por la trayectoria de sus guías en hasta 24 cadenas de cuatro articulaciones. Con un faldón en paneles son hasta 14, para respetar el máximo de 256 articulaciones. Las raíces siguen la cabeza. Los resortes se integran a 120 Hz con gravedad, inercia y viento. Las cápsulas de la cabeza, el cuello, la espalda alta y los hombros limitan la penetración de las guías. No se simulan choques entre mechones. Las claves de `HairSwing` mueven todas las cadenas. El GLB guarda los giros calculados en canales desde `Hair.1.1` hasta `Hair.24.4`. Para comprobar el resultado, usa Espacio o recorre los fotogramas con `motion.seek`.

Las sondas de frente, laterales, nuca y faldón limitan la oscilación cerca de la cara, los hombros, el cuello y los muslos. Son aproximaciones geométricas. Los mechones y las prendas aún pueden cruzarse. El GLB guarda los giros resultantes.

### Captura de movimiento BVH

```json
{"command":"motion.import","path":"/datos/toma.bvh","first":0,"last":119,"up":"Y","inPlace":true}
{"command":"motion.set","values":{"inPlace":false}}
```

La importación local reemplaza el clip en un cuerpo nativo y permite deshacer. Valida toda la jerarquía y las muestras antes de sustituir la animación. El resultado incluye la correspondencia entre nombres en `mapping`, la escala en metros por unidad, `sourceFps` y `frames`. El lector acepta una raíz con traslación, huesos con rotaciones en el orden declarado y ejes verticales Y o Z. La traslación animada de huesos secundarios se rechaza. Se admiten 32 MiB, 256 huesos y 64 niveles de jerarquía.

`first` y `last` son índices inclusivos en la frecuencia original, de base cero. Por defecto se importa todo el archivo. El tramo debe caber en 600 cuadros a 30 fps. Las capturas de menos de 12 cuadros mantienen la pose final hasta alcanzar ese mínimo. La escala se estima a partir de las longitudes de los segmentos. Se puede fijar con `"scale":0.01` para centímetros. El lector reconoce nombres habituales de BVH y Mixamo. Para resolver otros nombres usa, por ejemplo, `"mapping":{"Head":"Cranium","UpperArm.L":"Arm_A"}`. Se necesitan Hips y al menos otro hueso.

El proyecto contiene las pistas adaptadas y el desplazamiento relativo al primer cuadro. Abre sin el archivo BVH. `inPlace` comienza activo y oculta el desplazamiento horizontal, conservando la altura. La importación desactiva inicialmente el suelo, el balance y la física para respetar saltos. Las claves FK e IK corrigen la toma sin sobrescribir los datos importados. La última pose se mantiene hasta el final del GLB. El visor permite reiniciar la reproducción con **Bucle**.

### Transiciones y mezcla

```json
{"command":"motion.blend","clip":"wave","scope":"arms","mode":"window","amount":85,"start":6,"end":46}
{"command":"motion.blend","amount":70,"offset":3,"sync":true}
{"command":"motion.unblend"}
{"command":"motion.blend","path":"/datos/otra-toma.dgp","scope":"full","mode":"transition","start":12,"end":40}
```

`motion.blend` necesita un clip activo. Selecciona una segunda toma con `clip` (los mismos nombres que en `motion.create`) o con `path` para leer otro proyecto local. El editor guarda una copia de la animación de origen y usa las proporciones del personaje activo. Solo se admite una capa adicional. Si omites ambos campos, se editan los parámetros de la mezcla actual. `motion.unblend` recupera el clip base. La curva azul del indicador de tiempo muestra la influencia.

| Campo | Efecto |
|---|---|
| `scope` | `upper` aplica desde la columna hacia arriba, `arms` desde las clavículas, `lower` la pelvis y las piernas, `full` el cuerpo entero |
| `mode` | `mix` aplica una mezcla constante. `window` entra y sale suavemente en los cuartos inicial y final del tramo. `transition` mantiene la segunda toma después del fundido y termina sin volver al inicio |
| `start`, `end` | Cuadros de inicio y fin dentro del clip. Una ventana requiere tres o más cuadros. El modo constante ignora el tramo |
| `amount` | Influencia del 0 al 100 %. El valor cero permite comparar con el original |
| `sync` | Activo por defecto, ajusta la duración de la segunda toma a la primera. Desactivado, mantiene la velocidad original e inicia al principio del tramo |
| `offset` | Adelanta o atrasa la segunda toma de −600 a 600 cuadros |

La mezcla interpola rotaciones locales con cuaterniones y conserva los objetivos IK de la base. Para cambiar de velocidad en una carrera o caminata con avance, usa `full` o `lower`. La pista de raíz integra los pasos y el GLB guarda la distancia acumulada. Revisa la fase de ambas tomas con **Huellas y deslizamiento**. Si las poses de apoyo son opuestas, alinea los pies con **Desfase** antes de fundir.

### Movimiento anime

```json
{"command":"motion.set","values":{"anime":30,"silhouette":70,"anticipation":55,"overlap":65}}
```

Los cuatro campos son enteros de 0 a 100. `anime` es la intensidad general, con 0 de inicio. Vuelve a 0 para comparar sin perder las claves ni los otros tres ajustes. Los accesos **Sutil**, **Acción** y **Heroica** cambian únicamente la intensidad a 30, 60 y 90.

`silhouette` acentúa el arco de los brazos según la dirección del húmero. Al caminar y correr añade apertura e inclinación. En la carrera también realza la pierna en vuelo y conserva la orientación del pie. `anticipation` adelanta el pecho y los brazos hacia la pose siguiente. `overlap` retrasa codos y muñecas respecto al brazo y modula la mano durante el retorno. Los giros tienen un límite por articulación. La capa se aplica sobre las claves FK antes de resolver IK, apoyos y movimiento secundario. En una mezcla, cada toma conserva su propia intensidad.

### Revisión de animación

Desde la consola de Genesis, con un clip guardado en el personaje, puedes evaluar la animación sin mover el cursor ni crear un paso de edición.

```json
{"command":"motion.quality","summary":true}
{"command":"motion.quality","full":true}
```

- `summary` omite la lista `frames`. Con `full` se estudian todos los triángulos de área válida dentro de las seis regiones del cuerpo. El muestreo habitual parte de un máximo de 8192 caras repartidas por la malla. Ambos parámetros son booleanos y empiezan desactivados. Desde MCP, `genesis_motion_quality` usa el muestreo y devuelve el resumen. Pasa `{"frames":true}` para incluir los cuadros.
- `frameCount` cuenta fotogramas a 30 Hz. `sampleCount` incluye poses intermedias a `sampleHz` (60 Hz o 120 Hz si hay contacto con el suelo activado o tramos de curva de alta resolución). En un ciclo se comprueba la unión del último cuadro y el primero. Una toma abierta se detiene en su última pose. Los máximos de `peaks` indican el cuadro inicial y la fracción del intervalo. Una fracción de 1 corresponde al extremo siguiente.
- `support` identifica el apoyo inicial (`left`, `right`, `both`, `flight`, `off`). `slipMm` mide la raíz cuadrática media de las distancias horizontales de los mismos puntos de la planta entre los extremos del intervalo. Se conservan los puntos que se mantienen a 6 mm o menos del suelo en todas las muestras. `excursionMm` es el mayor desplazamiento individual respecto al inicio, incluso entre cuadros. `rmsSlipMm` pondera todos los puntos e intervalos válidos. Sin medición se devuelve `null`.
- `travel` indica si se compensó la trayectoria calculada (`track`), se estimó el avance de una marcha en el sitio (`estimated`) o se usó solo el desplazamiento propio de la pose (`none`). `rootMotion` controla la exportación. `distanceM` acumula el avance adicional empleado en la medición.
- `penetrationMm` mide la profundidad de la planta bajo el suelo. `boneErrorMm` compara las longitudes de hueso con el reposo. `turnDegS` identifica el mayor giro local por segundo y `accelerationMps2` toma el máximo de aceleración de la pelvis entre muestras consecutivas. `frameAccelerationMps2` mide la aceleración entre cuadros completos para distinguir los cambios breves. Una toma abierta carece de esta segunda medida en los dos extremos.
- `kneeDriftPct` y `elbowDriftPct` miden cuánto se aparta la piel de su posición si siguiera rígidamente a cada segmento. Se mide la distancia transversal RMS, en porcentaje de la longitud del hueso, sin contar el deslizamiento longitudinal. Se toman vértices entre el 25 y el 33 % de la longitud desde la articulación y a un radio máximo del 25 %. Se evalúan hasta 8192 vértices distribuidos por el cuerpo o todos con `full`. Se informa del máximo entre ambos lados y segmentos con muestras. Un valor superior al 6 % genera un aviso orientativo. Cada fila identifica el segmento en `kneeDriftPctBone` y `elbowDriftPctBone`, y cada máximo de `peaks` lo identifica en `bone`. Si ningún segmento tiene muestras, la fila devuelve `null` y se omite el máximo.
- `regions` agrega las muestras de triángulos de todo el clip. En cada cuadro, el detalle por región corresponde a la pose de mayor porcentaje afectado en ese intervalo. `strainPct` es el mayor de esos porcentajes y `collapsed` el máximo simultáneo de triángulos que conservan menos del 30 % del área inicial. La medición se limita a la piel del cuerpo. Para valorar el contorno, los pliegues y los cruces con la ropa conviene revisar también el visor.
- `thresholds` enumera los límites de revisión. Cada elemento de `alerts` identifica un valor superior a su límite y `alertFrames` cuenta cuadros afectados. En **Animación → Revisar animación…**, ordena por una columna, filtra con **Solo avisos** o haz doble clic para ir a un cuadro. **Guardar JSON…** escribe el informe que aparece en pantalla.

En una carrera activa puedes marcar **Probar ajuste de carrera** para comparar el resultado sin modificar el clip. **Aplicar ajuste** equivale a ejecutar una vez el siguiente comando.

```json
{"command":"motion.preset","name":"run"}
```

Activa suelo, fijación de pies, conservación de volumen, física y movimiento secundario. Ajusta la mezcla dual al 32 %, los cinco correctores al 100 %, inercia al 100 %, transferencia al 55 %, mirada al 70 %, rigidez al 56 %, pelo al 82 % y ropa al 62 %. El estilo anime usa 30 % con silueta 70, anticipación 55 y desfase 65. Conserva la duración, el cuadro, las claves FK e IK, la opción de avance, el viento y la amortiguación. La aplicación se puede deshacer en un paso.

### Correctores por pose

`{"command":"motion.set","values":{"shoulderShape":80,"elbowShape":90,"kneeShape":100,"hipShape":85,"toeShape":100}}` regula la respuesta de cada par de articulaciones entre 0 y 100. Por defecto las cinco intensidades son cero. Prueba el cuadro 2 de la carrera para comparar la rodilla de apoyo y la que se recoge. El descenso del brazo impulsa el corrector del hombro. Con `preserveVolume` activo, la elevación aplica la forma opuesta para comprimir menos la parte alta y sostener la axila. La flexión impulsa los de rodilla y codo. La cadera responde al avance del muslo. Los diez pesos se evalúan por separado y respetan la pose neutra.

Con `preserveVolume` activo, los perfiles de hombro, codo, rodilla y cadera equilibran el cambio de área de la piel con el volumen del cuerpo cerrado. El hombro limita además el ancho del deltoides y se desvanece antes del trapecio. La cadera reparte la flexión hasta el 65 % del muslo cuando `kneeShape` y `hipShape` están activos y mantiene continua la línea frontal al elevar la pierna. Los clips guardados conservan sus valores y usan estos perfiles al abrirse, por lo que la silueta de esas articulaciones puede variar respecto a versiones anteriores. El mapa de deformación mide solo el área: revisa también el grosor de la articulación desde el perfil. Detrás de la rodilla, la flexión se concentra en el pliegue y el gemelo acompaña a la tibia, así que conserva su volumen al doblarse. Con `elbowShape` y `kneeShape` activos, la piel interior del codo y de la rodilla se encuentra en una línea al doblarse, en lugar de dejar un hueco redondo, y el codo conserva su punta y el grosor del brazo. El pliegue se calcula al vincular la piel con el esqueleto, según el grosor de cada extremidad. Está ajustado hasta unos 105° en el codo y 120° en la rodilla: con el codo más cerrado, la piel puede cruzarse dentro del pliegue. La forma de la rodilla espera el pivote a la altura de la rótula y cerca del centro de la pierna. Si la esculpes, acércalo con `motion.pivot`.

`{"command":"motion.set","values":{"toeShape":100}}` activa la corrección del despegue sobre la malla `Body`. La extensión media de las cinco cadenas de dedos de cada pie controla su propia forma. El giro del tobillo por sí solo no la activa. El ajuste reduce los cambios de área de la piel en la base de los dedos sin alterar las claves. Compara el cuadro 6 de la carrera con `toeShape` a 0 y a 100 usando el mapa de deformación. Los proyectos anteriores se abren con este valor a 0. El ajuste de grosor de las puntas del rig depende de `adaptiveFeet` y funciona por separado.

Las formas se calculan sobre el cuerpo y las prendas a partir del rig en reposo. Se aplican al vértice y su normal antes de los pesos del esqueleto. Al exportar, las mallas afectadas tienen objetivos de morph dispersos `POSITION` y `NORMAL`, con sus nombres en `extras.targetNames` y una pista `weights`. Usa un reproductor que admita estos objetivos animados.

### Cuaterniones duales

`{"command":"motion.set","values":{"dualQuaternion":50}}` mezcla las posiciones y normales lineales con la rotación y traslación rígidas de los cuaterniones duales. Admite enteros de 0 a 100. Al abrir un clip anterior se usa 0. El campo se guarda en el proyecto. El mapa de deformación, el ajuste de silueta y la detección de apoyos usan el mismo porcentaje que Vulkan.

En zonas de torsión, aumenta el valor para mantener el radio. Si una rodilla flexionada gana demasiado volumen, bájalo. GLB usa la combinación lineal estándar con los auxiliares del rig y las trayectorias calculadas por el editor. Para comparar directamente el contorno con un reproductor GLB lineal usa 0.

### Apoyos y desplazamiento

En una carrera o caminata activa, usa la consola del editor.

```json
{"command":"motion.set","values":{"footLock":true,"rootMotion":true}}
{"command":"motion.mode","contacts":true}
{"command":"motion.contacts"}
```

Cada opción se guarda con el clip y activa el contacto vertical. Si desactivas `ground` desde `motion.rig`, se apagan ambas opciones. Las escenas anteriores conservan el movimiento original. Con cualquiera de las dos opciones la caminata usa una trayectoria de recuperación y giro del tobillo que admite avance. Las claves del usuario se aplican encima.

- `footLock` calcula el retroceso medio por intervalo siguiendo puntos de la planta a 6 mm o menos del suelo en ambos cuadros. Corrige la deriva horizontal con IK hasta 6 cm por cuadro de apoyo y enlaza la corrección durante el vuelo. Las pistas IK con peso positivo conservan el control.
- `rootMotion` añade avance uniforme en +Z al canal de traslación de Hips en el GLB, incluida la última clave. El visor sigue al personaje. Con la opción apagada, el GLB corre en el sitio.
- `contacts` en `motion.mode` muestra la cuadrícula móvil, el inicio de las huellas, el lado de apoyo, la velocidad y la distancia por ciclo. Es una ayuda temporal para clips con suelo activo.
- `motion.contacts` simula el suelo y devuelve `speedMps`, `distanceM`, `intervals`, `meanSlipMm`, `peakSlipMm` y `frames`. Cada lado de cada cuadro incluye la posición más baja en metros y el número de puntos comunes con el cuadro siguiente. `slipMm` es la longitud del desplazamiento medio horizontal de esos puntos tras compensar el avance, solo cuando hay puntos comunes. Un giro sobre el antepié puede mover puntos individuales aunque el promedio sea pequeño.

### Equilibrio y suelo

`{"command":"motion.rig","values":{"ground":true,"balance":45,"pelvis":[8,0,0]}}` sitúa la planta más baja sobre Y = 0 durante el apoyo. En la carrera de 60 cuadros hay un último apoyo en el 6 y un aterrizaje en el 10, repetidos cada diez cuadros. En vuelo, la altura del centro de masa estimado sigue una parábola entre ambos apoyos. Si un pie queda demasiado bajo se eleva la raíz para conservar la separación mínima. El apoyo usa los vértices de los pies del cuerpo nativo. Se corrige también al interpolar la pose. Con esta opción el GLB recibe la posición de la raíz a 120 Hz. Los giros y correctores se exportan a 30 Hz o a 120 Hz si hay tangentes editadas o interpolación de apoyos con inercia. El cálculo no considera zapatos, desniveles ni obstáculos.

`balance` (0 a 100) acerca lateralmente el centro de masa estimado al apoyo y usa IK para compensar el movimiento de los tobillos. `pelvis` desplaza la raíz en mm hasta 300 mm de distancia. El contacto vertical tiene prioridad sobre la altura manual y puede desplazar objetivos IK. El punto dorado marca el centro estimado y los círculos indican apoyo en verde, vuelo en azul o penetración en rojo.

### Adaptación al cuerpo

`{"command":"motion.rig","values":{"autoFit":true}}` vuelve a estimar los centros del torso, del cuello y de las extremidades sobre las bandas de la malla nativa. Cada lado se mide por separado. Los desplazamientos de **Aplicar pivote** se suman al final. Para desactivar el ajuste usa `false`. La adaptación conserva las claves y el orden de los huesos. Funciona con los dos perfiles de Genesis y los tres niveles de detalle de su topología. Las mallas importadas con otra topología quedan fuera de este flujo.

Ejemplo para una carrera con corrección moderada en un clip existente

```json
{"command":"motion.rig","values":{"autoFit":true,"limits":true,"twist":true,"muscle":55,"balance":30,"ground":true}}
```

### Pies adaptativos

Activa el ajuste sobre un cuerpo nativo con un clip. Después puedes consultar el reposo o una pose intermedia. Ejecuta cada línea por separado.

```jsonl
{"command":"motion.rig","values":{"adaptiveFeet":true}}
{"command":"motion.footRig","rest":true}
{"command":"motion.footRig","frame":5,"fraction":0.5}
```

`adaptiveFeet` se guarda con el rig. Empieza desactivado y funciona independientemente de `autoFit`. El motor busca cinco puntas separadas en cada pie de la malla evaluada. Usa las comisuras y secciones de los dedos para colocar las falanges y repartir sus pesos. Si la forma de un pie impide identificar las cinco cadenas, ese lado conserva el rig base. Los desplazamientos manuales se aplican después. Desactiva la opción para recuperar el reparto anterior.

`motion.footRig` y `genesis_foot_rig` conservan las claves y el cursor. Sin argumentos se mide el cuadro actual. `frame` es un cuadro entero del clip y `fraction` va de 0 incluido a 1 excluido, interpolando hacia el siguiente. Usa `rest:true` sin argumentos de tiempo para consultar la pose de reposo.

- `outside` enumera los pivotes fuera de la piel. En `left` y `right`, `fitted` indica si se pudo ajustar el pie. Cada entrada de `joints` incluye `inside` y `lateralMm`, la distancia al cruce más cercano con la piel a lo largo del eje lateral del pie. Es una medida direccional. Puede ser `null` si la recta no corta la malla.
- `heightMm` indica la altura mínima de la piel del talón (`heel`), antepié (`ball`) y dedos (`toes`) respecto al suelo Y = 0. Los valores negativos indican penetración. Una zona sin muestras devuelve `null`.

En **Rig → Anatomía del rig → Corte y apoyos del pie**, elige un lado y un pivote. El visor dibuja el corte de la piel animada, resalta el pivote seleccionado en dorado y marca en rojo los que quedan fuera de la piel en ambos pies.

### Control Rig

En **Animación → IK**, el círculo representa el objetivo de la muñeca o del tobillo y el rombo dirige el codo o la rodilla. Se mueven en el plano de la cámara. Pulsa X, Y o Z durante el arrastre para restringir los movimientos siguientes a ese eje de la escena. Puedes orbitar entre ajustes. Al soltar se registra una operación que admite deshacer. Esc cancela. Si el objetivo queda fuera de alcance, la extremidad mantiene su longitud. Los giros FK siguen definiendo la orientación de la mano o del pie.

Para probar la mano derecha en una pose base, ejecuta el siguiente lote en una copia. La primera operación sustituye el clip.

```json
[
    {"command":"motion.create","clip":"rest"},
    {"command":"motion.ik","frame":12,"bone":"Hand.R","target":[-0.38,1.23,0.28],"pole":[-0.60,1.10,-0.18],"weight":1,"radius":5},
    {"command":"motion.transfer","layer":"ik","bone":"Hand.R","from":12,"to":14,"copy":true},
    {"command":"motion.seek","frame":12}
]
```

- `Hand.L`, `Hand.R`, `Foot.L` y `Foot.R` son los cuatro extremos válidos. `target` y `pole` son posiciones XYZ en metros en la escena. `weight` va de 0 (FK) a 1 (IK). En el panel se expresa en porcentaje. Usa **Guardar IK** para registrar un cambio de influencia y **Ajustar a la pose FK** para llevar el objetivo a la posición FK del fotograma con influencia completa.
- `radius` admite enteros de 0 a media duración del clip. En una pista vacía, un radio positivo añade dos claves con influencia cero a esa distancia, contando desde el final si se cruza el inicio del ciclo. El visor usa cinco fotogramas. Por consola el radio predeterminado es cero. Una sola clave sin límites rige todo el ciclo. Las posiciones y la influencia se interpolan linealmente en modo lineal y con aceleración y frenado suaves en los otros modos.
- Al arrastrar la fila inferior se edita la pista seleccionada. La fila superior incluye FK e IK. Los anillos FK se activan en la pestaña **FK** y escriben la misma rotación local que `motion.key`. Los deslizadores conservan su vista previa y el botón **Guardar clave**.
- El proyecto conserva las pistas editables en `motion.json`. El GLB contiene los giros resueltos a 30 fps. Las guías y los objetivos son controles del editor. Con **Contacto con el suelo** activo, el ajuste vertical se aplica después de IK.

### Deformación anatómica

Para comparar el mismo fotograma de una carrera existente en la consola del editor, ejecuta las operaciones siguientes. En MCP, `genesis_edit` admite `motion.set` y `motion.seek`. El mapa es una vista local del editor.

```json
[
    {"command":"motion.seek","frame":2},
    {"command":"motion.set","values":{"preserveVolume":true}},
    {"command":"motion.mode","strain":true}
]
```

Con `preserveVolume` activo, la clavícula desciende hasta 6° cuando el brazo baja desde la postura de reposo. El húmero compensa ese giro. Al subir desde esa postura, la clavícula se eleva hasta 7° antes de llegar 8° por encima de la horizontal y el costado del tórax permanece en su lugar. Los diez soportes reciben la mitad del giro local alrededor de sus respectivos pivotes. Una franja central guía la piel de cada rodilla y codo. El talón se separa de la influencia de la tibia en la planta y los auxiliares `Volume.Foot.L` y `Volume.Foot.R` guían el tobillo. En cada dedo se estima la punta sobre la superficie para iniciar la flexión a partir del antepié. El visor y el GLB combinan hasta cuatro influencias por vértice. Al exportar, los nodos `Volume.` siguen a los 83 huesos editables. Se generan a partir de la pose, así que no aceptan claves propias. Si desactivas `preserveVolume`, recuperas la distribución clásica. El GLB tiene 83 huesos cuando también están desactivadas la torsión y la respuesta muscular. El ajuste está activo en los clips nuevos salvo `rest`. El lector lo deja desactivado si falta en el proyecto.

En `run` con `preserveVolume`, el motor distribuye hasta el 32 % de la extensión de la base del dedo entre las falanges siguientes, conservando la orientación final de la punta antes de los límites. El reparto se omite para todo el dedo cuando una de esas falanges tiene pista propia. Las claves originales se conservan.

El mapa compara el área de cada triángulo en la pose con su área de reposo. La intensidad sube entre el 10 % y el 50 % de variación, en azul para compresión y naranja para estiramiento. Es una ayuda visual que no se guarda ni se exporta. Usa `{"command":"motion.mode","strain":false}` para volver al sombreado normal.

La tabla del mapa cuenta los triángulos que pierden o ganan más del 30 % de su área en seis regiones del cuerpo. Usa una muestra fija de hasta 8192 caras de la malla corporal al nivel de detalle activo, con ambos lados agrupados. El porcentaje corresponde al número de triángulos medidos en cada región. Una flexión natural también puede superar el umbral. En el rig, el mapa de pesos tiene prioridad.

En la consola, `{"command":"motion.strain","frame":12}` devuelve `frame`, `threshold` y `regions` sin cambiar la pose ni el historial. Cada región (`shoulders`, `elbows`, `knees`, `ankles`, `toes`, `hips`) devuelve los recuentos `samples`, `compressed`, `stretched` y `collapsed`. Este último cuenta los triángulos comprimidos que conservan menos del 30 % del área original. Si omites `frame`, se usa el cuadro actual. La tabla del visor también evalúa las poses intermedias durante la reproducción.

Con un clip activo puedes enviar por consola o en `genesis_edit` una operación como `{"command":"motion.handPose","side":"right","pose":"pinch","strength":90,"frame":18}`. Reemplaza solo las claves de los dedos elegidos en ese fotograma. El control de intensidad interpola desde la rotación neutra. La pinza estima la flexión del índice a partir del alcance del pulgar. Revisa el contacto después de esculpir o cambiar proporciones.

Los pivotes `Thumb.1`, `Thumb.2` y `Thumb.3` con sufijo de lado representan CMC, MCP e IP. El GLB animado añade un nodo terminal `.Tip` bajo la última falange de cada dedo de las manos y los pies. Estos extremos siguen al hueso padre y quedan fuera de los 83 huesos animables.

En un clip activo, `{"command":"motion.footPose","side":"both","pose":"toePush","strength":65,"frame":12}` guarda el impulso de ambos antepiés sin tocar los tobillos. Usa `normal` para crear una clave de reposo. Las mismas poses están disponibles como pruebas temporales en Pies y Cuerpo.

Los dos últimos huesos son `Heel.L` y `Heel.R` (índices 81 y 82), hijos de `Foot.L` y `Foot.R`. El ejemplo `{"command":"motion.footPose","side":"left","pose":"heelIn","strength":50,"frame":12}` inclina el talón izquierdo 4° hacia dentro. `heelOut` invierte el sentido. Los gestos de talón conservan las claves del antepié y viceversa. Usa intensidad 0 con un gesto de talón para neutralizarlo sin afectar a los dedos. La pose `normal` restablece ambas ramas y conserva el tobillo.

Los primeros 51 índices se conservan. Tras ellos vienen `Forefoot.L` y `Forefoot.R`, seguidos por los dedos izquierdos y derechos. Se numeran desde `Toe1` hasta `Toe5`, del dedo gordo al meñique. Las falanges se cuentan desde la base, dos para el dedo gordo y tres para cada uno de los otros cuatro. Por ejemplo, `{"command":"motion.key","bone":"Toe5.3.R","frame":12,"rotation":[8,0,0]}` gira la última falange del meñique derecho. Guarda una copia si vas a volver a un editor anterior, que solo reconoce los nombres antiguos. La exportación GLB animada usa la superficie del nivel activo y mantiene la base editable en el proyecto.

Con un clip activo, esta secuencia de consola también se admite en el campo `commands` de `genesis_edit`. Parte de un clip sin claves, añade una pose en el fotograma 10, la duplica en el 40 y retrasa solo la cabeza dos fotogramas.

```json
[
    {"command":"motion.set","values":{"frames":120,"interpolation":"flow"}},
    {"command":"motion.key","bone":"Head","frame":10,"rotation":[0,12,0]},
    {"command":"motion.key","bone":"Neck","frame":10,"rotation":[0,5,0]},
    {"command":"motion.transfer","from":10,"to":40,"copy":true},
    {"command":"motion.transfer","from":40,"to":42,"bone":"Head","copy":false}
]
```

Solo se transfieren las claves explícitas del origen. Si falta el origen, se repite el fotograma o algún hueso afectado ya tiene clave en el destino, se rechaza toda la operación. Se conservan las claves de los demás huesos. Al cambiar la duración, la acción base se adapta al ciclo y las claves mantienen sus índices. Se rechaza cualquier recorte que descarte una clave.

**Suave** (`smooth`) conserva el comportamiento anterior y frena en cada clave. **Fluida** (`flow`) conecta tres o más claves con curvas esféricas y frena al invertir el giro. Con dos claves usa la curva suave. **Lineal** (`linear`) recorre cada arco a velocidad constante. La interpolación sigue siendo cíclica al desactivar la repetición en el visor.

Los clips y la exportación usan 30 muestras por segundo. El visor interpola las rotaciones locales y el desplazamiento entre muestras. El índice empieza en cero. Estas son las duraciones iniciales.

| clip | Fotogramas | Uso |
|---|---|---|
| idle | 0–89 | Respiración, predeterminado |
| wave | 0–71 | Saludo con la mano derecha |
| walk | 0–35 | Marcha en el sitio |
| run | 0–59 | Carrera en el sitio con seis pasos y claves editables de cuerpo, manos y pies |
| rest | 0–59 | Pose base para crear una animación propia. Desactiva physics para mantener los accesorios inmóviles |

En un personaje nativo, `{"command":"motion.create","clip":"run"}` genera la carrera a partir de las proporciones actuales del esqueleto. Está disponible en consola y en `genesis_edit`. Reemplaza el clip activo. Guarda una copia antes de cambiar de animación. El ciclo de dos segundos contiene tres zancadas completas. La cadera sube y baja, con desplazamiento lateral y sin avance longitudinal. El movimiento hacia delante corresponde al controlador del juego. Para revisar un apoyo usa el fotograma 2 y para el vuelo el 8. Si cambias las proporciones, puedes volver a crear la carrera para recalcular las claves de las piernas.

`{"command":"motion.create","clip":"run","stable":true}` equivale a **Carrera estable**. Calcula la zancada con las proporciones base y los desplazamientos manuales de pivotes. Al reproducirla, aplica el ajuste del esqueleto y de las falanges a la malla, los límites articulares y la torsión. Activa los apoyos, la inercia y los correctores de `motion.preset` con mezcla dual al 38 %, estilo anime al 15 %, respuesta muscular al 45 % y equilibrio al 30 %. La escena guarda las claves y los ajustes normales de `run`. Para conservar claves existentes usa `motion.preset` con `name` igual a `run`.

Las claves se suman como rotaciones locales a la acción del clip. Cada articulación se interpola por separado mediante cuaterniones, también entre la última y la primera clave. Una única clave aplica el mismo ajuste a todo el ciclo. Los nombres de los huesos principales son Hips, Spine, Chest, Neck y Head. Los pares Clavicle, UpperArm, Forearm, Hand, Thigh, Shin y Foot llevan sufijos .L y .R según el lado del personaje. HairSwing y CoatSwing controlan el movimiento secundario.

El rig incorpora `Clavicle.L` y `Clavicle.R` entre el pecho y los brazos. Al elevar el brazo más de 4° por encima de la horizontal, la clavícula absorbe el 40 % del exceso hasta 24°. El brazo compensa el giro automático para conservar su dirección. Las claves manuales de la clavícula se suman al movimiento. Los clips antiguos se leen por nombre. Para los dedos de la mano usa `Thumb`, `Index`, `Middle`, `Ring` o `Little`, el segmento de 1 a 3 desde la palma y el lado `L` o `R`, separados por puntos. Por ejemplo, en un clip activo, `{"command":"motion.key","frame":0,"bone":"Index.2.L","rotation":[12,0,0]}` crea una clave del índice izquierdo. Si un importador externo depende de índices fijos, actualiza la asignación por nombre.

El archivo .dgp guarda en motion.json el clip, la duración, la interpolación, el fotograma, las claves y los ajustes físicos. Las demás animaciones guardadas están en clips.json, que es opcional. Las versiones anteriores del programa abren el proyecto con la animación activa, pero al guardarlo descartan las otras. Los pesos y las transformaciones se recalculan con las proporciones actuales. Si se pierde el vínculo nativo, se conserva el clip y se desactiva su evaluación. Para recuperar el vínculo deshaz la edición o abre una copia previa. La exportación animada muestrea las rotaciones y la traslación de la pelvis, con una muestra final que repite la primera. scene.export mantiene su comportamiento estático.

## Intelligence

El siguiente ejemplo usa tres archivos locales que se mantienen fuera de Git. Sustituye las rutas por tus vistas. Las imágenes se procesan en memoria y se guardan en la sección de referencias del .dgp.

```json
[
    {"command":"intelligence.load","front":"vistas/frente.png","side":"vistas/perfil.png","back":"vistas/espalda.png"},
    {"command":"intelligence.analyze","profile":"female"},
    {"command":"intelligence.fit","profile":"female","strength":75,"height":168,"pose":true},
    {"command":"project.save","path":"base.dgp"}
]
```

| Operación | Efecto |
|---|---|
| intelligence.mode | Abre la pestaña IA multivista en Estudio. enabled false vuelve a Referencias |
| intelligence.load | Carga front, side, back y opcionalmente top, sideRight, bottom, quarterFront y quarterBack en una operación. folder las toma de una [carpeta](#referencias-corporales). Al omitir una vista opcional se retira la del conjunto anterior. Un error de lectura conserva las vistas anteriores. También puedes cargar las cuatro primeras una a una con reference.load |
| intelligence.headSheet | Importa las cuatro vistas sin cabello desde path. Conserva las vistas habituales |
| intelligence.compare | Con head activado compara la figura sin cabello ni vestuario contra la lámina. Superpone las tres siluetas obligatorias y las opcionales disponibles. outfit incluye vestuario, desactivado por defecto. motion usa el fotograma del clip activo si lo hay, activado por defecto. tpose levanta los brazos de un cuerpo nativo hasta la T sin crear un clip y tiene prioridad sobre motion |
| intelligence.analyze | Estima las proporciones sin cambiar la escena ni crear historial. profile puede ser male o female. Por defecto usa el perfil activo o male en una escena vacía |
| intelligence.fit | Aplica la propuesta en una operación reversible y alinea las imágenes en cuatro vistas. Acepta profile, height, strength y pose |
| intelligence.refine | Afina una base nativa existente por regiones. Acepta region, iterations, strength, motion, tpose, top y preview |

**Parámetros de ajuste inicial de intelligence.fit**

- height establece una estatura de 130 a 220 cm. Si se omite, conserva la actual o la predeterminada del perfil.
- strength es un entero de 0 a 100. Cero solo alinea referencias y aplica la estatura indicada. El valor predeterminado de 100 aplica la predicción completa. Los cambios parciales se calculan desde el estado actual.
- pose vale false inicialmente. Con true crea un clip rest con rotaciones de hombros simétricas y física desactivada. Rechaza la operación si ya existe un clip. Sal de Animación para revisar la geometría en la pose de trabajo.
- Una escena con geometría requiere un cuerpo nativo activo del mismo perfil. El ajuste conserva la longitud de brazos, apariencia, ropa, materiales y claves. En el visor la pestaña de comparación muestra las imágenes incluso con la vista limpia de Celestial.

**Informe**. values propone heads, legs, shoulders, chest, waist, hips y depth. applied contiene los valores anatómicos finales tras ajustar. views registra los rectángulos en píxeles y la posición relativa del cuello y la separación de las piernas. Un gap de cero indica falta de detección. features contiene esas dos posiciones, cuatro anchuras frontales y tres medidas de perfil, normalizadas por estatura. disagreement es la mayor diferencia porcentual entre anchos de frente y espalda. armAngle estima la rotación de hombros. warnings señala medidas ambiguas y límites del cuerpo.

**Modelo local**. Genesis entrena en memoria un regresor lineal regularizado por perfil con 1024 ejemplos sintéticos de su modelo anatómico. Al primer uso calcula proyecciones de puntos anatómicos y añade ruido a las medidas durante el entrenamiento. La predicción combina las tres siluetas. La prueba sintética mide la regresión con ejemplos separados y no evalúa la precisión en ilustraciones reales.

Usa una sola figura vertical por imagen, con pies y cabeza visibles, fondo uniforme o transparente y escala ortográfica. El lector del lote limita la entrada a 24 megapíxeles y 8192 píxeles por eje. El análisis reduce temporalmente el eje mayor a 1024 píxeles cuando es necesario. El pelo voluminoso, las mangas, las poses asimétricas y las prendas largas afectan la medición. Revisa las superposiciones antes de vestir al personaje.

### Comparación automática

En el editor, pulsa **Comparar** en IA multivista. La ventana muestra una vista ampliada, el error de cada zona y una tira con todas las vistas cargadas. Se actualiza al confirmar una edición o cambiar de fotograma manualmente. **Actualizar** fuerza un nuevo cálculo. En consola interactiva, `{"command":"intelligence.compare"}` abre la ventana. En un lote con `--quit` o al indicar opciones explícitas, devuelve el informe sin abrir paneles.

| Control | Uso |
|---|---|
| Vista ampliada | Acerca con la rueda, mueve arrastrando y vuelve a encuadrar con doble clic. Conserva la posición al actualizar |
| **Diferencia** | Muestra el dibujo donde ambas figuras coinciden, turquesa donde solo hay modelo y coral donde solo hay dibujo |
| **Superponer** | Mezcla el dibujo con el volumen del modelo según el deslizador y traza los dos contornos, en blanco donde coinciden |
| Zonas | Encuadran su franja y atenúan el resto. El borde coral marca la de mayor error a partir de 5 mm |
| Pose del modelo | **Modelo en T**, **Modelo en reposo** o **Fotograma actual**. La ventana elige la T si el dibujo de frente tiene los brazos en T y avisa cuando usas otra pose |
| **Cargar carpeta…** | Sustituye el conjunto por las vistas de una [carpeta](#referencias-corporales) |
| **Afinar silueta** | Despliega el [ajuste de la malla](#ajuste-de-la-malla-maestra). En Cuerpo requiere el nivel Base |

La comparación separa la figura principal en cada referencia y proyecta las mallas visibles en vista ortográfica. En las vistas de frente, espalda y perfil alinea ambas figuras por altura y centro horizontal. Los píxeles comunes muestran la referencia, los exclusivos del modelo se pintan en turquesa y los exclusivos de la referencia en coral. El campo `views` siempre contiene `front`, `side` y `back`. Para cada vista vertical, `iou` es la intersección dividida por la unión en porcentaje y `headIoU` aplica el mismo cálculo al 15 % superior. La pose, el cabello y las prendas afectan al resultado. El cálculo ignora el parecido de ojos, boca y texturas y no modifica la malla.

Los dibujos de tres cuartos giran el modelo hasta igualar la envergadura que muestran respecto al frente. El ángulo estimado aparece en `yaw`. Ambas figuras se alinean por el eje del cuerpo, porque cada brazo sobresale una distancia distinta.

| Campo de cada vista | Significado |
|---|---|
| `meanErrorMm` | Área que no coincide repartida a lo largo del contorno del dibujo, en milímetros |
| `zoneErrorsMm` | La misma medida en cada franja de altura |
| `pixelMm` | Milímetros que cubre un píxel del dibujo. Un error menor queda por debajo de su resolución |
| `warning` | Motivo por el que no se pudo medir una vista opcional |

Si el conjunto seleccionado incluye una vista superior válida, la tira muestra **Arriba** y el informe añade `views.top.iou`. El dibujo debe estar en pose T con la cara hacia el borde inferior. La proyección conserva la proporción entre anchura y profundidad, iguala la envergadura y alinea la mediana de los centros de las columnas ocupadas. Así se evita que la longitud de los pies desplace las dos líneas de brazos. La vista inferior sigue el mismo método. Ambas miden la silueta completa y carecen de franjas. Si la referencia superior es inválida se informa en `topWarning` y siguen disponibles las demás vistas.

La opción **Usar arriba** y el parámetro `top` de `intelligence.refine` determinan si se usa esa guía para afinar el grosor de los brazos. La cuarta puntuación se muestra también al simular. El criterio automático de aceptación sigue evaluando las tres vistas verticales.

El campo `referenceIoU` compara las máscaras de frente y espalda alineadas por altura y centro, con la espalda reflejada. `profileIoU` hace lo mismo con los dos perfiles. `referenceTpose` indica que el dibujo de frente tiene los brazos en T. En cada vista vertical, `regions` desglosa la puntuación por franjas horizontales aproximadas. Para la altura normalizada de 512 píxeles, los límites superiores incluidos son 0, 77, 125, 258, 383 y 480. Las claves respectivas son `head`, `arms`, `torso`, `thighs`, `calves` y `feet`. Las franjas son orientativas para una figura vertical en pose T. Una mano baja puede aparecer en la franja del torso.

### Ajuste del cráneo

Prepara una lámina de cuerpo entero sin cabello con cuatro cuadrantes iguales. Sitúa el frente y la espalda en la fila superior. Abajo coloca el perfil mirando a la izquierda y la vista desde arriba. Usa una base nativa con identidad activa y una pose que coincida con los dibujos.

```json
[
    {"command":"intelligence.headSheet","path":"Elfo/referencia/Pose sin cabello.png"},
    {"command":"intelligence.compare","head":true},
    {"command":"intelligence.refine","region":"head","iterations":5,"strength":85,"preview":true}
]
```

La carga valida los cuatro dibujos antes de sustituir el conjunto completo. El proyecto los guarda como `head_front`, `head_back`, `head_side` y `head_top`. El ajuste utiliza las tres vistas verticales. La comparación incluye la vista superior completa. El parámetro `top` del ajuste corporal carece de efecto en esta región.

Revisa `before`, `after` y la propuesta de controles en `values`. El indicador `headIoU` mide cuánto coinciden las siluetas en la franja superior del 15 % de la figura. La forma de los ojos, la expresión y otros detalles interiores requieren revisión visual. El ajuste acepta una propuesta si mejora al menos una de las tres puntuaciones sin reducir las demás a una décima de precisión. Repite el último comando con `preview` en `false` para aplicarla en un paso de historial.

En el editor, **Ocultar cabello en el visor** deja intactos los mechones y su visibilidad guardada. La comparación craneal excluye el peinado incluso si está visible en el visor.

### Ajuste de la malla maestra

Sobre una escena con base nativa activa, cuerpo visible y las tres vistas verticales, prueba primero una simulación.

```json
{"command":"intelligence.refine","preview":true,"region":"all","iterations":3,"strength":75,"motion":true}
```

| Campo | Efecto |
|---|---|
| region | `all` por defecto, `arms`, `shoulders`, `torso` o `legs`. El ajuste de hombros usa el borde superior común de frente y espalda y limita los desplazamientos con la máscara de hombros. Estas zonas preservan el rostro. Para modificarlo usa la región independiente `head` descrita arriba. |
| iterations | De 1 a 6 pasos, con 3 por defecto. Se detiene antes si no hay mejora segura. |
| strength | Intensidad inicial entera de 1 a 100, con 75 por defecto. En un intento fallido se reduce a la mitad. |
| motion | `true` por defecto. Usa el fotograma activo si existe y devuelve los desplazamientos a la malla de reposo. Con `false` trabaja directamente en reposo. |
| tpose | `false` por defecto. Levanta los brazos del modelo hasta la T para medir dibujos en esa pose y devuelve los desplazamientos a la malla de reposo. Tiene prioridad sobre `motion`. |
| top | Activa la imagen superior para el grosor de los brazos en `all`, `shoulders` o `arms`. Se activa por defecto cuando está cargada. Requiere brazos extendidos en el modelo y los dibujos. Usa `false` para omitirla. |
| preview | `true` calcula el informe sin modificar la escena ni su historial. Con `false`, valor predeterminado, se aplica el mejor resultado aceptado. |

El informe incluye `before`, `after`, las puntuaciones aceptadas en `steps`, la zona `region` y las banderas `top`, `preview` y `applied`. El ajuste ignora el vestuario en la medición. La vista superior complementa las secciones de los brazos y carece de puntuación independiente. Utiliza el perfil mirando hacia la izquierda y una postura simétrica. El programa combina ambos lados, descarta secciones contradictorias, suaviza desplazamientos y limita el cambio por vértice. Valida el sentido y el área de los triángulos del cuerpo y mantiene las caras originales. Acepta cada paso si mejora al menos una de las tres puntuaciones globales sin empeorar las demás, redondeadas a una décima. Una zona concreta puede retroceder.

El ajuste conserva la pose, los controles anatómicos y los rasgos de identidad. Las prendas cercanas acompañan el desplazamiento sin regenerar patrones. Revisa posibles intersecciones al animar. Si después modificas las proporciones con `anatomy.set` o vuelves a generar el vestuario, Genesis puede sustituir prendas personalizadas por piezas del patrón.

## Carpeta de proyectos

Los proyectos se guardan fuera del repositorio, en `Genesis Projects` dentro de la carpeta de documentos. El editor y el servidor MCP la crean si no existe. Para usar otra, define `GENESIS_PROJECTS` con el mismo valor en ambos procesos:

```sh
GENESIS_PROJECTS=/ruta/a/proyectos ./scripts/deylam-genesis
```

## Nueva base

**Archivo · Nueva base…**, o el botón de la pestaña **Bases** en **Inicio**, crea un cuerpo del que pueden salir muchos personajes:

1. Elige de dónde parte: hombre o mujer de fábrica, o uno de tus proyectos. Un cuerpo propio conserva su escultura, su esqueleto y sus animaciones, y el original no cambia.
2. Pulsa **Esbelto**, **Atlético**, **Robusto** o **Estilizado**. Cada tipo se suma a las medidas del cuerpo de partida y mantiene la estatura. **Original** vuelve a ellas.
3. Ajusta estatura, cabezas, piernas, hombros, tórax, cintura, cadera, brazos y profundidad. Mientras arrastras un control se ve la forma general, y al soltarlo vuelve el detalle esculpido.
4. Escribe el nombre y pulsa **Guardar base**. Aparece primero al crear un personaje.

Las medidas cambian proporciones, no añaden musculatura.

## Nuevo personaje

**Archivo · Inicio…** (`Ctrl+Shift+H`) muestra los proyectos de `Genesis Projects`. Al abrir Genesis sin un archivo aparece solo, y el editor se abre cuando eliges un proyecto, terminas de armar un personaje o pulsas **Ir al editor**. Si lo cierras antes, Genesis termina. Las tarjetas de personajes y bases muestran una sola escena, y las de objetos tienen un selector. Las demás versiones siguen en la carpeta y se abren con **Abrir archivo…**. Un personaje terminado muestra y abre su escena principal si lleva ropa; si no, la más reciente con ropa y, a falta de ella, con cabello. Mientras no lleva ropa, su foto es el frente del cuerpo dibujado en la mesa de referencias. Una base usa siempre su escena principal. La primera escena es la que lleva el nombre de la carpeta o, si no existe, la más reciente. La portada muestra la escena elegida.

Cada pestaña tiene sus acciones:

| Pestaña | Botón de la tarjeta | Acciones |
| --- | --- | --- |
| **Personajes** | **Seguir** retoma el paso y **Abrir** entra al editor | **Abrir archivo…** y **Nuevo personaje** |
| **Bases** | **Crear personaje** parte de su escena principal | **Nueva base** |
| **Objetos** | **Abrir** | **Importar modelo…** y **Nuevo objeto** |

Una tarjeta punteada crea un elemento de su pestaña. En **Objetos**, cada carpeta con escenas es una colección.

Sin una marca, un proyecto sin cuerpo es un objeto, y uno cuyo nombre termina en «Base» es una base. **•••**, o el botón derecho sobre la tarjeta, permite cambiar el nombre y abrir la carpeta. Los personajes y las bases también se duplican y pasan de una pestaña a otra con **Usar como base** y **Pasar a Personajes**. Una base se edita con **Abrir en el editor**. El nombre no cambia mientras el proyecto está abierto en el editor. **Eliminar…** envía la carpeta completa de un personaje a la papelera, después de confirmarlo. No se puede eliminar mientras está abierto en el editor. Un duplicado lleva la escena de la tarjeta y su mesa de referencias, sin las otras escenas.

Las fotos se dibujan en segundo plano y se guardan en la caché del usuario hasta que cambia el archivo.

**Nuevo personaje** (`Ctrl+Shift+N`) sigue cuatro pasos. Los tres primeros son páginas de **Inicio**, sin abrir el editor:

1. **Base:** elige el cuerpo de un proyecto, uno de fábrica u otro documento Genesis, y escribe el nombre. Se copian su cuerpo, su esqueleto y sus animaciones. Su rostro y sus láminas quedan en el proyecto original: una base se muestra y se usa sin rostro, y cada personaje crea el suyo. El personaje se guarda en `Genesis Projects/<nombre>/<nombre>.dgp`. Una carpeta existente no se sobrescribe.
2. **Referencias:** describe al personaje, aprueba un ejemplo y dibuja sus vistas en la [mesa de referencias](#mesa-de-referencias). **Seguir sin dibujos** pasa al armado, y **Seguir con estos dibujos** usa los que ya existen.
3. **Armado:** elige rostro, cabello, ropa, colores y animación entre los estilos incluidos y la biblioteca. El personaje empieza sin rostro: elige uno de la biblioteca o **Rostro inicial**, o créalo después en **Cabeza → Rostro** con **Crear rostro**. Pulsa **Piel**, **Tela** u otro color y haz clic en el dibujo para tomarlo.
4. **Modelado:** trabaja en el editor con los dibujos detrás del modelo.

Cada paso se guarda antes del siguiente. **Volver a Inicio** deja al personaje en ese paso para seguir otro día. El paso y la pestaña se anotan en `personaje.json`, en la carpeta del proyecto. Un proyecto sin ese archivo se abre directamente en el editor.

**Herramientas · Armar con piezas y colores…** repite el armado en cualquier personaje nativo sin cambios manuales en la malla. Se puede deshacer.

Los dibujos son guías visuales. Genesis no los convierte en geometría: la forma sale de la base y de las piezas elegidas.

En la consola, con un proyecto vacío:

```json
{"command":"character.create","base":"male","face":"/ruta/Rostro.dgpiece","hair":"style:vivo","outfit":"style:hooded","clips":["/ruta/Correr.dga"],"palette":{"skinColor":"#d9a883","hair":"#442211","outfit":{"fabric":"#223344"}}}
```

`base` admite `male`, `female` o un documento Genesis. Cada parte admite la ruta de una pieza, `style:<nombre>` y `none`. En `face`, `style:base` es el rostro inicial. Una parte omitida queda como en la base; si la base no tiene rostro, se crea el inicial.

## Formatos de archivo

Usa **Archivo → Guardar como…** para elegir el formato. **Guardar** conserva la ruta de un documento abierto, incluidos los antiguos. Para convertir una copia, elige un nombre nuevo y la extensión de destino. Cambiar el nombre en el explorador no convierte el contenido.

| Extensión | Uso |
|---|---|
| `.dgp` | Proyecto editable de Genesis. Es el formato predeterminado de los nuevos proyectos y guarda la escena actual con sus recursos integrados. Las escenas hermanas y la mesa externa se mantienen en su carpeta. |
| `.dgs` | Escena editable con una o varias mallas, o una escena vacía. |
| `.dgc` | Personaje con cuerpo vinculado y sus elementos editables. |
| `.dgo` | Un objeto de una sola malla sin personaje. |
| `.dgx` | Pieza compuesta de dos o más mallas editables sin personaje. Incluye la geometría y los materiales. |
| `.dgen` | Documento clásico que se puede seguir leyendo y escribiendo. |

Los documentos comparten el contenedor ZIP de formato 1. Las cinco extensiones nuevas indican el tipo en `manifest.json`. Si varios documentos coinciden con el nombre de la carpeta, Inicio elige primero el proyecto, después el personaje, la escena, la pieza compuesta, el objeto y finalmente el documento clásico.

```json
[
  {"command":"mesh.create","type":"cube"},
  {"command":"project.save","path":"Cube.dgo"},
  {"command":"project.save","path":"Studio.dgs"},
  {"command":"project.save","path":"Studio.dgp"}
]
```

### Piezas compuestas

En un documento vacío de **Objetos**, selecciona varios archivos con **Archivo → Importar** y elige **Archivo → Guardar como… → Pieza compuesta (*.dgx)**. Abrir el documento permite editar las mallas por separado. Importarlo en otro documento de objetos añade una copia del conjunto con sus posiciones y materiales. El archivo no mantiene vínculos con los originales. Si algún archivo falla, se cancela toda la importación.

```json
[
  {"command":"scene.import","paths":["Hood.dgo","Hood Lining.dgo","Hood Trim.dgo"]},
  {"command":"project.save","path":"Hood.dgx"}
]
```

En el visor de Objetos, pulsa **Ctrl+A** para seleccionar las mallas visibles. Usa **G** para mover, **R** para rotar y **S** para escalar la selección. Haz clic en una malla para volver a editarla por separado.

Para reutilizarla en otra escena de objetos, ejecuta `{"command":"scene.import","path":"Hood.dgx"}`. Un conjunto de vestuario `.dgw` conserva sus propios ajustes y no se actualiza al editar una pieza compuesta.

## Biblioteca de piezas

Una pieza guarda un recurso reutilizable y puede incluir una miniatura. La biblioteca elige la [extensión](#formatos-de-archivo) según el recurso. El editor las guarda en `Biblioteca`, dentro de la carpeta de proyectos, y las muestra en **Herramientas · Biblioteca de piezas** (`Ctrl+Shift+B`). La miniatura es la vista del visor en el momento de guardar.

```json
{"command":"piece.save","kind":"outfit","name":"Manto oscuro","path":"/ruta/Manto oscuro.dgw"}
{"command":"piece.apply","path":"/ruta/Manto oscuro.dgw"}
```

| kind | Contenido | Al aplicar |
| --- | --- | --- |
| face · `.dgpiece` | Rasgos, ojos y color de iris y tinta | Crea el rostro si falta. Conserva la piel y la cabeza esculpida del cuerpo que la recibe |
| material · `.dgm` | Color y acabado de la malla activa | Sustituye el material de la malla seleccionada |
| rig · `.dgr` | Ajustes del esqueleto y pivotes | Conserva el clip activo |
| texture · `.dgt` | Imagen PNG de la referencia frontal | Actualiza la referencia frontal. No aplica un mapa UV |
| hair · `.dgh` | Peinado, guías, color y materiales | Reemplaza el peinado y vuelve a fijar las raíces ancladas |
| outfit · `.dgw` | Conjunto, ajustes, tintes y materiales | Corta de nuevo la ropa sobre el cuerpo |
| colors · `.dgpiece` | Piel, iris, tinta, cabello y tintes de la ropa | Cambia solo las partes que existen |
| clip · `.dga` | Animación activa con sus ajustes | La añade a las animaciones guardadas. Con un clip en pantalla no lo reemplaza. Un nombre repetido recibe un número |

Usa **Archivo → Aplicar pieza desde archivo…** para cargar una pieza fuera de la biblioteca. Las piezas antiguas `.dgpiece` siguen siendo válidas. También puedes usar un `.dga` como segunda toma de `motion.blend`.

Salvo los materiales y las texturas, las piezas necesitan un cuerpo nativo sin cambios manuales en la malla. Si no se puede aplicar, el personaje no cambia. `piece.save` reemplaza el archivo de la ruta indicada. La escultura del cuerpo y los cambios de proporciones no forman parte de ninguna pieza.

## Servidor MCP local

```sh
./scripts/deylam-genesis-codex
./scripts/deylam-genesis-codex mcp get deylam-genesis
```

El primer comando inicia una sesión de Codex CLI con el servidor registrado solo en esa ejecución. El segundo consulta la configuración efectiva. Para otros clientes configura el transporte stdio con la ruta absoluta de scripts/deylam-genesis-mcp. Opcionalmente proporciona los argumentos --root y la ruta de una carpeta existente. Sin carpeta se usa la [carpeta de proyectos](#carpeta-de-proyectos). Al indicar `--root` se usa una sesión independiente sin interfaz. También se puede compilar solo el servidor y usar el binario directamente.

```sh
(cd Compiler && cmake --preset release && cmake --build --preset release --target deylam-genesis-mcp)
./Compiler/build/release/deylam-genesis-mcp --root
```

En el escritorio, el lanzador se conecta al documento activo. Una sesión sin interfaz mantiene su propia escena y debe guardarse antes de cerrar el cliente. Las rutas de herramientas son relativas a la carpeta de trabajo. No se permite salir de ella, escribir sobre archivos existentes ni abrir enlaces simbólicos finales. Usa proyectos de confianza y guarda cambios en nombres nuevos.

| Herramienta | Argumentos |
|---|---|
| genesis_foot_rig | Consulta de ambos pies con los mismos argumentos opcionales que `motion.footRig` |
| genesis_inspect | Sin argumentos. Consulta objetos, referencias, anatomía, rostro y clip. La conexión al editor incluye archivo, PID, cámara, workspace, bodyPose, número de pasos de deshacer, estado de cambios, dispositivo Vulkan en `editor.device` y FPS medidos en `editor.viewportFps` |
| genesis_views | front, side y back en PNG o JPEG. top, sideRight, bottom, quarterFront y quarterBack son opcionales |
| genesis_head_sheet | path de la lámina 2×2 sin cabello, relativo a la carpeta de trabajo |
| genesis_analyze | profile opcional |
| genesis_fit | profile, height, strength y pose opcionales |
| genesis_refine | Admite los campos de `intelligence.refine`. Con `preview:true` devuelve la propuesta sin modificar la escena |
| genesis_diagnose | `region` opcional. Mide la superficie del nivel activo |
| genesis_volume | Como `anatomy.volume`. Con el editor conectado en Cuerpo, `review:true` devuelve ocho pares de vistas. Solo se modifica el documento al aceptar una propuesta con `preview:false` |
| genesis_section | Como `anatomy.section`. Requiere exactamente uno de `heightMm` u `offsetMm` |
| genesis_polish | Parámetros de `anatomy.polish` con `preview:true` predeterminado. `review:true` añade las comparaciones visuales en el editor con Cuerpo activo |
| genesis_turntable | Solo con editor. Devuelve ocho PNG y restaura la cámara y el modo de vistas |
| genesis_edit | commands con 1 a 16 operaciones, incluida anatomy.sculpt. Si una falla, el lote se descarta. Consulta tools/list para ver las operaciones admitidas |
| genesis_piece | operation save o apply y path de pieza. save requiere kind y name y no sobrescribe |
| genesis_open | path de un documento Genesis. Reemplaza la escena de esta sesión |
| genesis_save | path de un documento Genesis nuevo sin miniatura |
| genesis_export | path de un nuevo GLB. Usa animated true para incluir el clip de Motion, con allClips true para todas las animaciones guardadas, o bodyOnly true para la base estática |
| genesis_view | Solo con editor. workspace elige el espacio. reliefMap activa el mapa de relieve. bodyPose alterna la pose del clip en Cuerpo. armTest permite probar brazos, muñecas y dedos. legTest permite probar piernas, tobillos y dedos del pie. region puede ser current, full, portrait, shoulders, neckBase, pelvis, legs, handLeft, handRight, footLeft, footRight o face. view admite front, side, back, top y orbit. hideHair activa o desactiva la ocultación temporal del cabello |
| genesis_compare | Devuelve el informe y un PNG por vista medida, en el orden front, side, back, top, sideRight, bottom, quarterFront y quarterBack. Admite outfit, motion, tpose, head y body. Con editor, show activa el panel en la misma ventana |
| genesis_capture | Solo con editor. Devuelve un PNG del visor visible como imagen MCP en memoria, sin argumentos ni archivos |

El servidor intercambia JSON-RPC 2.0 mediante [stdio](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports). Implementa [inicialización](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle), ping y operaciones de [herramientas MCP](https://modelcontextprotocol.io/specification/2025-11-25/server/tools). El proceso no carga imágenes en servicios externos. El cliente que lo inicia gestiona el contexto y las respuestas de las herramientas.

## Vista en vivo y repetición

En el escritorio, abre `./scripts/deylam-genesis` una vez. El indicador **MCP disponible** señala que el editor acepta conexiones del usuario local. Al volver a ejecutar el lanzador normal se solicita activar la misma ventana. Si indicas un archivo al volver a ejecutarlo, debe ser un [documento Genesis](#formatos-de-archivo) dentro de la [carpeta de proyectos](#carpeta-de-proyectos) y el editor debe estar sin cambios pendientes.

El cliente stdio se conecta al editor en cada llamada. Si el editor está cerrado, abre la aplicación y repite la llamada. Cerrar el cliente deja abierta la escena. Para comprobar qué documento se va a modificar, consulta `genesis_inspect` antes de editar. Todas las conexiones al mismo directorio de proyectos comparten el estado del visor. Si una llamada se rechaza durante un arrastre o mientras hay un diálogo abierto, repítela al terminar.

1. Usa `genesis_view` con `{"region":"face","view":"front"}` para encuadrar el rostro. Gira la cámara manualmente o solicita otra vista.
2. Envía una operación por llamada a `genesis_edit` para ver y deshacer cada ajuste por separado. Cada lote válido actualiza el visor una vez y añade una entrada de Codex al historial. Un lote fallido deja intacta la escena.
3. Solicita `genesis_capture` para revisar los cambios desde la cámara actual. La captura incluye el área 3D del editor, sin el resto del escritorio.
4. Usa **Ctrl+Z** para deshacer o **Ctrl+S** para guardar en el editor. `genesis_save` escribe una copia nueva y deja activo el documento actual. `genesis_open` rechaza reemplazarlo si tiene cambios pendientes.

Para probar el visor sin iniciar un cliente MCP, reproduce la secuencia de expresiones desde la raíz del repositorio. El archivo es una lista JSON de 1 a 16 operaciones admitidas por `genesis_edit`. La repetición parte de una escena vacía y no guarda un proyecto.

```sh
./scripts/deylam-genesis --replay tests/support/expressions.json
```

Para activar la interfaz desde un cliente stdio que filtra el entorno, permite que el servidor herede las variables del escritorio. En Codex, incluye esta línea en la sección `[mcp_servers.deylam-genesis]` y reinicia la sesión.

```toml
env_vars = ["DISPLAY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR", "XAUTHORITY", "LANG", "DEYLAM_LIVE"]
```

El lanzador usa `deylam-genesis-mcp --attach <ruta-a-projects>` en el escritorio. Sin DISPLAY ni WAYLAND_DISPLAY, o con `DEYLAM_LIVE=0`, utiliza el servidor sin ventana con once herramientas. El modo anterior `deylam-genesis --live-mcp <carpeta>` sigue disponible para solicitar explícitamente una vista independiente de solo lectura.

## Anatomía volumétrica

En un cuerpo nativo de 180 cm, estos comandos permiten inspeccionar el cuello y evaluar una corrección antes de aplicarla.

```json
{"command":"anatomy.section","heightMm":1520}
```

```json
{"command":"anatomy.volume","region":"neckBase","strength":40,"iterations":3,"preview":true}
```

La guía usa anclajes del cuerpo maestro para unir un cilindro cervical y un plano torácico con una unión suave de campos de distancia. Proyecta la corrección sobre los vértices del nivel activo. El suavizado de Taubin pondera longitud y orientación de las aristas y compensa el cambio de volumen en la región. `fusionMl` mide el aporte de la guía y `driftMl` la desviación tras el suavizado.

`before` y `after` reúnen el diagnóstico de superficie desde ocho direcciones. En `neck`, `neckBase` y `jaw` con guía mandibular activa, `neckPoses` incluye seis rotaciones en grados y el número de triángulos en riesgo en cada pose. Se marca un triángulo si su normal gira al menos 90° respecto del reposo o si conserva menos de un cuarto de su área. Esta prueba no detecta todas las autointersecciones.

Consulta `accepted` y `reason`. Se rechazan nuevas alertas de movimiento por pose, una deriva superior a 0,05 ml, aumentos de irregularidad superiores al 5 % con tolerancia numérica y propuestas sin cambios. Los límites de distorsión del trazo siguen activos. Repite el comando con `preview:false` y comprueba `applied`. El mapa de curvatura del editor aproxima la curvatura firmada en la zona seleccionada.

### Estructura mandibular avanzada

En un cuerpo nativo usa `anatomy.volume` con `region:"jaw"` y `structure:true`. Omite `fuse` y `separate` o déjalos en `false`. MCP admite los mismos argumentos en `genesis_volume` sin la clave `command`.

```json
{"command":"anatomy.volume","region":"jaw","structure":true,"masseter":55,"jawThickness":74,"mandibleAngle":58,"submandibular":65,"neckClearance":60,"jawShadow":58,"strength":45,"iterations":3,"preview":true}
```

Cada control geométrico admite enteros de −100 a 100. Un valor negativo invierte el desplazamiento. Para aislar una zona, usa cero en las otras cuatro. El suavizado sigue activo en la región mandibular.

| Campo | Inicial | Efecto positivo |
|---|---:|---|
| `masseter` | 55 | Aumenta el volumen lateral bajo el pómulo |
| `jawThickness` | 74 | Engrosa el borde inferior |
| `mandibleAngle` | 58 | Marca el giro bajo la oreja |
| `submandibular` | 65 | Eleva la cara inferior de la mandíbula |
| `neckClearance` | 60 | Retrae la transición hacia la garganta |

Los campos de distancia siguen curvas de Bézier simétricas. En **Cabeza y cuello**, el selector de mapas permite inspeccionar cada influencia o ver las cinco a la vez. Son máscaras de trabajo sobre una única malla. El mapa se oculta al salir y queda fuera del proyecto.

Compara `jawWidthMm`, `cheekWidthMm`, `submentalDepthMm` y `neckPoses` de `before` y `after`. El corte central puede mantenerse igual al cambiar los laterales. El corte sagital de esta guía se abre a 24 mm del centro y puedes desplazarlo hasta 35 mm a cada lado. Tras revisar `accepted`, repite con `preview:false` para aplicar una vez sobre el nivel activo. Aplicar de nuevo acumula el efecto.

El parámetro opcional `jawShadow` admite enteros de 0 a 100. Al omitirlo se conserva el valor del proyecto. Se guarda con la escultura solo al aplicar una propuesta aceptada. Para cambiar únicamente la sombra usa el siguiente comando.

```json
{"command":"celestial.set","values":{"lineMode":"anime","jawShadow":58}}
```

La sombra modifica la iluminación y el tono del plano inferior en el visor Vulkan con `lineMode` en `anime` o `anatomy`. Desactiva los mapas para verla. El ajuste se guarda en el DGEN y no se exporta como shader de Unity.

### Mandíbula, pómulos y planos faciales

En una base nativa, usa `anatomy.volume` con `region:"headNeck"` y `fuse:true`. La herramienta MCP `genesis_volume` acepta los mismos campos sin `command`. Con `fuse:false` u omitido, `headNeck` conserva el suavizado general y rechaza los cuatro controles específicos.

```json
{"command":"anatomy.volume","region":"headNeck","fuse":true,"jawBlend":46,"jawUnderside":35,"cheekProjection":48,"cheekPlane":12,"strength":45,"iterations":3,"preview":true}
```

Cada control acepta enteros de −100 a 100. El cero elimina su contribución a la guía. La intensidad global y el suavizado siguen activos.

| Control | Inicial | Negativo | Positivo |
|---|---:|---|---|
| `jawBlend` | 46 | Ensancha el ángulo | Afina los laterales de la mandíbula |
| `jawUnderside` | 35 | Baja el plano inferior | Eleva la superficie bajo la mandíbula |
| `cheekProjection` | 48 | Retrae los pómulos | Proyecta el relieve hacia delante y hacia los lados |
| `cheekPlane` | 12 | Rellena la mejilla | Profundiza el plano bajo el pómulo |

En `before` y `after`, `jawWidthMm` y `cheekWidthMm` miden la distancia entre los extremos de la línea discontinua del corte transversal. El motor usa 225 unidades desde el mentón teórico hasta la coronilla. El corte mandibular se sitúa a 24 unidades de altura y 42 de profundidad hacia delante. El de pómulos se sitúa a 63 y 86 unidades respectivamente. La altura se redondea al milímetro y la anchura devuelve `null` si la línea no atraviesa ambos lados. Son medidas locales de la malla en reposo.

Comprueba las seis poses de `neckPoses`, revisa `accepted` y repite el comando con `preview:false` para aplicar un ajuste acumulativo al nivel activo.

### Perfil del mentón

En una base nativa, `anatomy.volume` y `genesis_volume` comparten la guía de mentón. Requiere `region:"chin"` y `fuse:true`. Si omites `fuse`, la operación sobre `chin` conserva el suavizado de versiones anteriores.

```json
{"command":"anatomy.volume","region":"chin","fuse":true,"strength":45,"iterations":3,"chinProjection":-3,"chinHeight":12,"chinRoundness":35,"chinDefinition":100,"preview":true}
```

Los cuatro parámetros son enteros de −100 a 100. El cero anula la contribución de ese control. La intensidad global y el suavizado siguen activos.

| Control | Inicial | Negativo | Positivo |
|---|---:|---|---|
| `chinProjection` | −3 | Retrae la punta | Adelanta la punta |
| `chinHeight` | 12 | Baja la base | Eleva la base |
| `chinRoundness` | 35 | Acentúa la esquina inferior | Redondea la punta y afina los laterales |
| `chinDefinition` | 100 | Rellena el surco | Marca el surco bajo el labio inferior |

La guía modifica la escultura del nivel activo. Respeta la zona de la garganta y se atenúa al acercarse al labio inferior. En `before` y `after`, revisa `submentalDepthMm` y las seis poses de `neckPoses`. Para comparar la curva completa usa `anatomy.section` con `offsetMm:0` antes y después. Cada aplicación parte de la geometría actual y se acumula sobre la anterior.

### Guía mandibular

```json
{"command":"anatomy.volume","region":"jaw","fuse":true,"strength":45,"iterations":3,"jawEdge":100,"jawAngle":80,"chinTaper":65,"underChin":82,"preview":true}
```

En MCP usa `genesis_volume` con los mismos parámetros excepto `command`. La curva simétrica se adapta a la altura de la cabeza y actúa sobre el nivel de detalle activo. Los cuatro controles admiten enteros de 0 a 100 y parten de 100. Con `region:"jaw"` y `fuse:true` puedes ajustar los siguientes valores.

| Control | Efecto |
|---|---|
| `jawEdge` | Define el borde ascendente entre mentón y ángulo mandibular |
| `jawAngle` | Marca el cambio de plano bajo la oreja |
| `chinTaper` | Estrecha el mentón y ajusta su proyección |
| `underChin` | Eleva la superficie entre el mentón y la garganta |

Una intensidad alta puede superar el límite de irregularidad incluso con el suavizado adaptativo. En ese caso, reduce `strength` y vuelve a simular. Para comparar la escena después de aplicar, usa `genesis_compare` con `{"headNeck":true,"show":true}`.

### Separación mandibular y corte sagital

```json
{"command":"anatomy.section","offsetMm":0}
```

`offsetMm` sitúa un plano entre −35 y 35 mm del eje central en X. Se admiten fracciones de milímetro. No combines esta opción con `heightMm`. El resultado incluye `plane` con valor `sagittal` y `segmentsMm` con pares de puntos del perfil en orden `[z1,y1,z2,y2]`. El corte abarca la zona inferior de la cabeza y la parte alta del cuello.

`submentalDepthMm` es la diferencia firmada entre los valores de Z más adelantados a las alturas `chinHeightMm` y `throatHeightMm`. Las alturas se sitúan 8 unidades por encima y 18 por debajo del mentón teórico, con 225 unidades por cabeza. El resultado es `null` si falta alguna intersección. En los cortes laterales los dos puntos pueden caer en el cuello y el valor puede ser negativo. Usa el centro para comparar la proyección del mentón entre dos versiones de la misma base.

```json
{"command":"anatomy.volume","region":"jaw","separate":true,"border":100,"recess":100,"throat":55,"muscle":72,"strength":76,"iterations":4,"preview":true}
```

`separate:true` requiere `region:"jaw"` y es incompatible con `fuse:true`. Los controles enteros `border` (borde inferior), `recess` (hueco), `throat` (retracción) y `muscle` (relieve cervical) van de 0 a 100 y parten de 100. Los campos de distancia alrededor de curvas Bézier desplazan la superficie existente. El suavizado bilateral compensa la deriva de volumen. Los informes `before` y `after` incluyen `submentalDepthMm` del plano central y `neckPoses`. Revisa `accepted` y `reason` antes de repetir con `preview:false`. Las intensidades altas pueden rechazarse en bases muy lisas.

Para MCP utiliza `genesis_section` y `genesis_volume` respectivamente, omitiendo `command`.

## Atlas anatómico

Abre **Herramientas → Anatomía · 31 zonas**. Con `{"command":"atlas.import","path":"/ruta/referencia"}` se leen las 31 carpetas numeradas del atlas, de `01_Cuerpo_completo` a `31_Dedos_de_los_pies`. Cada `Lamina.png` queda en el proyecto con hasta 1600 px por lado. Las cuatro primeras vistas de cuerpo se guardan a su resolución original en `body_front`, `body_side`, `body_back` y `body_top`. Las vistas individuales, el recorte y la escala se consultan en disco. La reimportación sustituye el atlas y reinicia su calibración en un paso de historial. Un error de lectura conserva el estado anterior.

Si una zona no tiene `Lamina.png`, se admiten ocho vistas sueltas: `01_Frente.png`, `02_Espalda.png`, `03_Perfil_izquierdo.png`, `04_Perfil_derecho.png`, `05_Superior.png`, `06_Inferior.png`, `07_Tres_cuartos_frontal.png` y `08_Tres_cuartos_posterior.png`. Genesis compone con ellas una lámina de 1600 × 800 px. En `01_Cuerpo_completo` también sustituyen a los archivos `Vista-0N.png` ausentes. Las zonas compuestas son guías visuales. `atlas.fitRegion` las rechaza porque su encuadre no coincide con las ventanas de medición. El resultado indica en `guides` cuántas zonas se importaron de esta forma.

`atlas.calibrate` recibe `height` entero en cm (130–220), `profile` (`male` predeterminado o `female`) y `opacity` de 0 a 1. Registra frente, perfil y espalda por estatura y la planta superior por envergadura. `sectionsCm` mide el ancho total visible, incluyendo ambas piernas, y la profundidad a cinco alturas. Revisa `warnings` y `disagreement` antes de modelar. Recalibrar reemplaza las medidas y puntos del atlas.

`atlas.landmarks` estima ocho niveles sobre el frente. Ajusta uno o varios con `levels`, por ejemplo `{"command":"atlas.landmarks","levels":{"chin":0.128,"knee":0.66}}`. Las fracciones crecen desde la coronilla hacia el suelo en el orden `chin`, `shoulder`, `chest`, `waist`, `hip`, `crotch`, `knee`, `ankle`. Si los brazos están en T, el ancho del hombro se estima desde el pecho. Los puntos son aproximaciones editables. Modificarlos invalida la planificación posterior.

`atlas.skeleton` construye una guía de 19 articulaciones en metros para una referencia en T. La profundidad se estima por el centro del perfil y los pares se reflejan respecto del eje del cuerpo. El panel dibuja la jerarquía sobre el frente. Las posiciones de manos y codos se estiman a partir de la envergadura.

`atlas.volumes` mide diez segmentos del tronco y extremidades. Las cápsulas translúcidas indican el ancho transversal. La profundidad del brazo se aproxima con su grosor frontal. `muscle` (85–115, por defecto 100) escala los diámetros del vientre muscular. `jointWidth` conserva la lectura de la articulación sin este factor. Se rechazan secciones ausentes o que abarcan dos extremidades.

`atlas.build` requiere una escena sin objetos ni clip y las etapas anteriores. Crea una base procedural nativa, ajusta los diámetros en el marco de cada hueso, aproxima la altura de las rodillas con un límite de 1,9 % de la estatura y verifica que el desplazamiento no invierta caras. El clip `rest` coloca los brazos en T para `intelligence.compare` con `body` y `motion` activados. La malla de reposo mantiene los brazos inclinados. Los porcentajes son IoU de silueta, no precisión anatómica.
Con `fit:true` se prueban hasta cinco pasadas de ajuste contra las cuatro siluetas. La opción está activada en el panel y desactivada por defecto en consola.

`atlas.topology` redistribuye los anillos de la jaula nativa por deslizamiento tangencial cerca de los ejes de flexión. Ejecuta en nivel base antes de añadir accesorios. `region` admite `all`, `elbows` o `knees` y `strength` acepta 1–100 (65 por defecto). Una región ajustada queda protegida frente a pasadas acumulativas. Deshaz para volver a ajustar. Los índices de vértices y cuadriláteros se mantienen.

`atlas.weights` activa el ajuste de pivotes, los auxiliares de torsión y la conservación de volumen en el clip activo. Valida la suma y los índices de los pesos, evalúa cuatro mezclas de cuaterniones duales y conserva la de menor variación máxima de volumen global entre elevación de pierna, sentadilla y brazos levantados. `trials` permite comprobar la decisión. Esta medida global puede ocultar errores locales. El ajuste se guarda con el clip.

`atlas.correct` explora intensidades 0, 50 y 100 para cinco correctores del clip. Prueba la combinación en todos los cuadros enteros con los triángulos de las seis zonas de tensión. Exige reducir los casos con cambio de área superior al 30 % o los colapsos sin aumentar ninguno de los dos totales, los colapsos de cada zona de corrección ni el máximo por cuadro. `preview:true` devuelve la propuesta sin aplicarla. Las claves y los objetivos IK se conservan.

Al crear la malla se desactiva la opacidad de las referencias generales de frente, espalda, perfil y arriba. Se conservan sus imágenes y las copias calibradas del modo Cuerpo. En Animación se muestra el clip sin la lámina encima.

`atlas.validate` analiza el clip activo en modo completo y devuelve `clips`, `frameCount` y `alertFrames`. Con `suite:true` añade en memoria una marcha y una carrera de prueba con los pivotes, auxiliares y ajustes de piel actuales. Son movimientos estándar de diagnóstico con contacto del suelo. Pueden diferir de una carrera estable del artista. El primer informe tiene `source` igual a `active`, los otros dos indican `test`. Cada informe incluye los cuadros, submuestras, umbrales, máximos y alertas de `motion.quality`. El análisis no añade entradas al historial. El diálogo permite cancelar el análisis, ordenar por zona y guardar el informe JSON.

La tensión local se mide por el cambio de área de los triángulos en hombros, codos, rodillas, tobillos, dedos del pie y caderas. Un colapso indica menos del 30 % del área original. Estas pruebas no descartan todas las intersecciones ni sustituyen la revisión visual.

### Ajustar contorno por zona

En **Herramientas → Anatomía · 31 zonas → Ajustar contorno por zona**, selecciona la región, fija la intensidad y pulsa **Simular**. Compara los trazos de la base, la referencia y la propuesta. El gráfico centra cada sección y escala por separado el ancho y la profundidad. **Aplicar a la base** recalcula el ajuste y lo registra en un paso de historial si supera las comprobaciones. Cambiar la zona o la intensidad requiere otra simulación.

```json
[
  {"command":"atlas.fitRegion","zone":25,"strength":25,"preview":true},
  {"command":"atlas.fitRegion","zone":25,"strength":25}
]
```

El comando trabaja sobre un cuerpo nativo del atlas en nivel cero con un clip activo, sin objetos adicionales. Usa la lámina guardada en el proyecto, incluso si el visor muestra otro archivo. Espera ocho vistas distribuidas en cuatro columnas y dos filas, con fondo uniforme y la zona extendida en vertical. Las columnas se cuentan desde 1 en la fila superior.

| Zona | Ancho | Profundidad |
|---|---|---|
| 11 Abdomen, 12 Cintura | 1 frontal | 2 lateral |
| 13 Brazos, 15 Antebrazos | 1 frontal | 2 lateral |
| 14 Codos | 1 frontal | 4 lateral |
| 23 Piernas completas | 1 frontal con ambas piernas separadas | 2 lateral |
| 24 Muslos, 25 Rodillas, 27 Espinillas, 28 Tobillos | 1 frontal de una extremidad | 2 lateral |
| 26 Pantorrillas | 4 frontal | 2 lateral |

Las ventanas de medición se basan en los encuadres del atlas y las articulaciones de la malla en reposo. Otros encuadres o ángulos pueden dar medidas incorrectas. Las demás zonas siguen disponibles para consulta visual. La zona 1 se compara mediante `intelligence.compare` con `body:true`.

`strength` es un entero de 1 a 100, con 25 por defecto. A máxima intensidad el desplazamiento propuesto por pasada se limita a 4 mm por vértice. Los extremos de la zona se atenúan y el ajuste actúa en ambos lados del cuerpo. La altura, la conectividad y las claves del clip se conservan. Las zonas vecinas pueden solaparse. Revisa la silueta completa y los demás clips después de combinar ajustes.

`preview:true` solo simula. El valor predeterminado es `false`. El resultado contiene `views` con las columnas utilizadas y `profilesMm` con dos series de 17 secciones, ancho y profundidad. Cada fila contiene los diámetros inicial, de referencia y propuesto en milímetros. El dibujo se normaliza al diámetro medio de la zona en la malla. `beforeMm` y `afterMm` miden el error absoluto medio contra ese objetivo. `moved` y `maxMoveMm` describen la propuesta.

Solo se aplica si baja el error medio y el análisis completo del clip activo no añade ni agrava alertas ni aumenta los colapsos en ningún cuadro. `safe` describe esa comparación. Puede haber alertas previas. `alertFrames` indica cuántos cuadros quedarían con alertas y `applied` confirma si se modificó el proyecto. Una lámina ilegible o un trazo que pliega la superficie produce un error y conserva el estado previo.

### Ejemplo de atlas desde una escena vacía

Usa una carpeta con la estructura descrita arriba. Revisa las alturas propuestas antes de continuar. Si prefieres analizar un movimiento propio, abre su copia y ejecuta solo los pasos de pesos, corrección y validación. Crear un clip reemplaza las claves del clip anterior.

```json
[
  {"command":"atlas.import","path":"referencia"},
  {"command":"atlas.calibrate","height":174,"profile":"male","opacity":0.35},
  {"command":"atlas.landmarks"},
  {"command":"atlas.skeleton"},
  {"command":"atlas.volumes"},
  {"command":"atlas.build","fit":true},
  {"command":"atlas.topology"},
  {"command":"motion.create","clip":"run","stable":true},
  {"command":"atlas.weights"},
  {"command":"atlas.correct","preview":true},
  {"command":"atlas.validate","suite":true}
]
```

## Pruebas por área

Desde la raíz del repositorio, compila el preset que vayas a probar. El lanzador usa los ejecutables ya compilados. La opción `-L` selecciona un grupo y `-R` filtra por nombre de prueba. Añade `-N` para ver la selección sin ejecutarla.

```sh
(cd Compiler && cmake --preset debug && cmake --build --preset debug)
./scripts/run-tests debug --print-labels
./scripts/run-tests debug -N -L animation
./scripts/run-tests debug -L animation
./scripts/run-tests debug -L graphics
./scripts/run-tests debug -R '^motion$'
./scripts/run-tests debug
```

Para probar la versión optimizada, sustituye `debug` por `release` en la compilación y en el lanzador. Consulta el [mapa de pruebas](structure.md#pruebas-por-área) para elegir una etiqueta.
