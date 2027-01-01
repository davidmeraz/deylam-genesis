# Rostro, cabello y vestimenta

[Inicio](../../README.md) · [Comandos](../commands.md)

## Rostro

Pulsa **I** con el foco en el visor o elige **Rostro**. En una escena vacía, elige **Masculino** o **Femenino**. En un personaje nuevo o en una base sin rostro, pulsa **Crear rostro**. También puedes abrir una base nativa de 0.4.0 con el vínculo intacto. Los modelos importados y las bases personalizadas carecen de la distribución de vértices que usa esta herramienta.

1. Usa **Retrato**, **¾** y **Cuerpo** para revisar el frente, el volumen y las proporciones generales.
2. Elige los colores de piel, iris y trazo. En **Rostro** ajusta la mandíbula, la nariz, el tamaño de la boca y la punta de las orejas. En **Ojos** cambia las dimensiones, separación, inclinación y tamaño del iris.
3. En **Expresión**, elige una de las seis poses y modifica mirada, parpadeo, cejas, sonrisa y apertura de boca. **Neutral** conserva la dirección de la mirada, las proporciones y los colores. **Restablecer rostro** recupera todos los valores faciales del perfil.
4. Pulsa **A** para ajustar la anatomía y **I** para volver al retrato. Cada cambio parte de la base original. Ctrl + Z deshace el último gesto.
5. Para conservar los controles al esculpir, entra en **Cuerpo**, **Manos** o **Pies** antes de pulsar **B**. La escultura directa fuera de este espacio y los cambios de topología pueden bloquear los controles para proteger la geometría. Deshaz el cambio para recuperarlos. Vincular la escena de nuevo crea una base personalizada con el rostro fijo.

La mandíbula, la nariz y el mentón deforman la cabeza. Los ojos y la boca combinan superficies de color ajustadas al rostro. Estas capas tienen bordes abiertos y cambian de topología al parpadear o abrir la boca. Las orejas son piezas cerradas independientes. **Exportar escena** conserva la pose estática en GLB u OBJ. La animación facial, las cavidades de boca y ojos y los controles de rig quedan pendientes.

## Mandíbula y estructura facial

1. En **Cabeza y cuello**, selecciona un perfil y pulsa **Definir mandíbula…**. Ajusta el borde mandibular, el ángulo bajo la oreja, la forma del mentón y la transición hacia la garganta.
2. Pulsa **Simular** y alterna **Ver antes** y **Ver después**. Si aumenta la irregularidad o aparecen pliegues, baja la intensidad. **Aplicar** modifica el nivel de detalle activo y admite **Ctrl+Z**.
3. En **Comparar**, elige **Mandíbula** o **Mentón** en la zona de escultura para ampliar la medición. El mentón se mide en los perfiles porque de frente se superpone al cuello. Revisa también **Tres cuartos** para apreciar el relieve que la silueta deja fuera.

## Separación mandibular y anatomía cervical

En **Cabeza y cuello**, selecciona un perfil y pulsa **Separar mandíbula y cuello…**. La herramienta esculpe el plano inferior de la mandíbula y la parte alta del cuello en una sola malla. Mantiene fijos el frente del mentón, la nariz y la boca.

1. Pulsa **Simular**. En el corte sagital, el naranja muestra el contorno anterior y el turquesa muestra la propuesta. Los dos puntos indican dónde se mide la diferencia de proyección.
2. Usa **Corte sagital · X** para recorrer hasta 35 mm a cada lado. Vuelve a 0 para medir el centro del mentón. En los laterales, el plano puede pasar únicamente por el cuello.
3. Ajusta el borde, el hueco, la garganta y el relieve cervical. Vuelve a simular después de cada ajuste. Comprueba las seis poses y alterna **Ver antes** y **Ver después**. Baja la intensidad si el editor detecta irregularidades.
4. **Aplicar** guarda el trazo en el nivel activo. **Cerrar** descarta la simulación. Revisa el volumen en **Tres cuartos** y el contorno en **Comparar**.

## Mentón y perfil facial

En **Cabeza y cuello**, elige un perfil y abre **Refinar mentón…**. Ajusta la proyección, la altura, la redondez y la definición del surco bajo el labio. Pulsa **Simular** para ver el corte sagital y comprobar seis poses del cuello. El trazo naranja muestra la forma anterior y el turquesa muestra la propuesta.

Usa **Ver antes** para alternar las dos formas. **Cerrar** descarta la simulación. **Aplicar** modifica la escultura del nivel activo y se puede deshacer. Cada aplicación suma un ajuste. Si el rostro usa la malla de **Cabeza y cuello**, comparte esta escultura.

## Mandíbula y pómulos

Abre **Cabeza y cuello → Mandíbula y pómulos…**. Ajusta el ángulo mandibular, el plano inferior, la proyección del pómulo y el volumen de la mejilla. Pulsa **Simular** y alterna los cortes de **Mandíbula** y **Pómulos**. La línea discontinua indica dónde se mide el ancho en milímetros. Cambiar de corte conserva la propuesta.

Usa **Ver antes** para comparar, **Cerrar** para descartar o **Aplicar** para modificar la escultura del nivel activo. Revisa también el resultado en tres cuartos. En el visor Vulkan, la línea de la mandíbula se desvanece al mirar desde abajo. Puedes regular el efecto en los ajustes de líneas.

## Estructura mandibular avanzada

En **Cabeza y cuello**, abre el selector **Sin mapa mandibular** y elige **Todas las capas** o una zona concreta. El mapa muestra dónde actúa cada control. Vuelve a **Sin mapa mandibular** para juzgar el volumen y las sombras.

Abre **Estructura mandibular…** para ajustar el masetero, el grosor del borde, el ángulo bajo la oreja, el plano inferior y la separación del cuello. Pulsa **Simular**, desplaza el corte sagital y alterna **Ver antes** y **Ver después**. Revisa las seis poses del cuello antes de pulsar **Aplicar**. Cada aplicación modifica la escultura actual. El mapa es una ayuda visual y los cinco controles se aplican juntos en un paso del historial.

Para cambiar solo el sombreado, abre **Líneas → Zonas → Sombra mandibular** y elige el modo **Anime** o **Anatomía**. [Consulta los parámetros de consola y MCP](../commands.md#estructura-mandibular-avanzada).

## Líneas anatómicas

En los botones del lado izquierdo del visor, abre **Líneas**. Elige **Anatomía** para revisar la piel en gris o **Anime** para combinar las marcas con el sombreado Celestial. **Sólido sin tinta** permite inspeccionar la geometría. **Según el espacio** recupera el comportamiento anterior del visor.

- En **Ajustar líneas…**, usa **Trazo** para el color, grosor, suavizado y atenuación. **Zonas** regula por separado mandíbula, cuello, torso, brazos, manos, piernas, pies y trazos libres. **Cancelar** revierte la previsualización.
- Para dibujar, coloca el personaje en reposo, activa **Anime** o **Anatomía** y arrastra con **Ctrl + Mayús + botón izquierdo** sobre la piel. Suelta para confirmar, usa **Esc** para cancelar o **Ctrl+Z** para deshacer. El menú también permite borrar el último trazo.
- Los mapas de relieve y curvatura tienen prioridad. Desactívalos y sal de edición de vértices, alambre o topología para ver las líneas.

La tinta se guarda en el proyecto y aparece en las capturas del visor Vulkan. Los archivos GLB y OBJ exportados conservan los materiales compatibles sin este efecto. Consulta [los comandos de Celestial](../commands.md#líneas-anatómicas) para reproducir los ajustes mediante consola o MCP.

## Cabello

Pulsa **H** con el foco en el visor o elige **Cabello**. Puedes empezar en una escena vacía con un cuerpo y un rostro nativos, o abrir una base editable de Anatomy o Identity. Elige **Corto**, **Melena** o **Largo** y pulsa **Crear cabello**. **Reemplazar** sustituye el peinado y sus ajustes. Ctrl + Z recupera el anterior.

1. Ajusta el color, la longitud, el volumen y la ondulación del conjunto. Usa **Frente**, **Perfil**, **Nuca** y **¾** para encuadrar el cabello completo.
2. Selecciona un mechón visible con clic o elígelo en la lista. **Ver guía** muestra la curva activa, incluso en las zonas ocultas por otras piezas. El punto ámbar indica la raíz.
3. Arrastra un punto en el plano de la vista. Para ajustar la profundidad, cambia al perfil y arrastra otra vez. Esc cancela el arrastre y Ctrl + Z deshace un gesto completo. El botón central permite girar el modelo.
4. Ajusta el ancho, giro y tono de ese mechón. **+ Guía** añade un mechón frontal editable. **Duplicar** lo copia con desplazamiento y **Reflejar** crea una copia independiente al otro lado de la cabeza. **Quitar** retira solo el mechón elegido.
5. Guarda en .dgp para conservar las guías. Puedes alternar entre **A**, **I** y **H** para ajustar cuerpo, expresión y peinado. Los cambios de estatura o proporción de cabeza adaptan las curvas al nuevo tamaño.

Cada mechón es una malla cerrada con sección aplanada que se afina hacia la punta. Las guías no simulan gravedad ni colisiones. Revisa posibles cruces con orejas, hombros y otras capas tras cambiar el peinado. El brillo es una previsualización de Vulkan. **Exportar escena** guarda las mallas estáticas y sus colores en GLB u OBJ. Conserva una copia del .dgp antes de esculpir, editar directamente la malla o volver a vincular la base, ya que estas operaciones pueden desactivar los controles paramétricos.

## Integración capilar avanzada

En **Cabello → Integración**, pulsa **Diagnosticar base** para ver el contacto de cada raíz con la cabeza esculpida. Ajusta el nacimiento, el pico central, las sienes, la adhesión y la sombra. Cada simulación parte de la escena inicial. **Aplicar** guarda el ajuste en un paso del historial. Puedes proteger guías individuales antes de empezar.

En **Cabello → Comparar**, revisa el frente, el perfil, la espalda y la vista superior de tu lámina. Corrige la máscara automática con el ratón si confunde piel y cabello. Las máscaras se guardan con el proyecto. Consulta los [comandos de integración](../commands.md#integración-capilar).

## Integración capilar multicapa

En **Cabello → Ajuste y revisión → Cobertura y relleno** revisa los huecos entre la frente y las sienes. Pulsa **Simular** para añadir mechones cortos bajo el peinado y **Ver antes** para comparar. Al aplicar, puedes editar las guías **Interior** y **Transición** por separado. Usa la vista de personaje o cabello translúcido para revisar la unión con la piel. Consulta los [comandos de cobertura](../commands.md#integración-capilar-multicapa).

## Vestimenta

En la barra superior, pulsa **Vestimenta** o usa **V** en el visor. Para volver, pulsa **Personajes** o **V** de nuevo. Si empiezas en una escena vacía, elige el cuerpo y el conjunto. Genesis añade también un rostro y un peinado. Sobre un personaje nativo editable, **Vestir** conserva el cuerpo, el rostro y el cabello actuales.

| Conjunto | Corte inicial |
|---|---|
| Manto de Aurora | Cuello alto, hombrera plegada, broche, fajín, faldón forrado con abertura delantera y botas con cristales |
| Manto encapuchado | Capucha forrada con banda, túnica cruzada con broche, fajín, faldón de cinco paneles, brazales y rodilleras en punta y botas con tacón |
| Astral | Manga larga, faldón abierto, panel bordado y detalles dorados |
| Explorador | Manga corta, faldón con picos, solapas diagonales y brazales |
| Academia | Chaqueta con forro claro, manga intermedia y falda de pliegues sobre el pantalón |

1. En **Corte**, ajusta la holgura, el largo de manga, el largo y vuelo del faldón, los pliegues, el tamaño de la gema y el entalle. Arrastra o escribe un valor y pulsa Enter. Ctrl + Z deshace un gesto. **Entalle** afina mangas, hombros y torso de la ropa sin modificar el cuerpo. Los proyectos anteriores empiezan en 0 y conservan su corte hasta que lo cambies.
2. **Piezas** permite añadir o retirar el faldón, capa, cuello y hombros, capucha, cinturón, brazales, botas y broche. La capucha recoge el cabello sin modificar el peinado. **Capucha hacia atrás** la deja caer sobre la espalda y libera el cabello. Los ajustes de una pieza desactivada se conservan. En **Color** puedes cambiar tela, forro, cuero, metal y piedra.
3. Los botones **Conjunto**, **Torso**, **Cintura** y **Botas** encuadran cada zona. Gira con el botón central para revisar la espalda. En **Anatomía** cambia las proporciones y vuelve con **V** para ver el ajuste.
4. **Reemplazar** aplica otro conjunto con sus valores iniciales. **Restablecer** recupera los ajustes del conjunto actual. **Quitar conjunto** conserva las demás capas del personaje.
5. En **Probar en movimiento** elige una postura, reproduce una caminata, carrera o saludo, o revisa el clip del personaje. Pausa y mueve el control de fotogramas para revisar hombros y rodillas. **Pose base** termina la prueba. La prueba conserva el clip, sus claves y el historial.
6. **Solo prendas** aísla el conjunto. **Ver piel cubierta** muestra temporalmente el cuerpo completo para comprobar el ajuste.
7. Guarda el personaje editable en .dgp. **Exportar traje…** guarda solo ropa y accesorios en GLB u OBJ. **Exportar escena** incluye al personaje completo. Ambas opciones incluyen las piezas ocultas en el árbol. Para excluir un accesorio del archivo, desactívalo en **Piezas**.

Las prendas ajustadas siguen las articulaciones de la base nativa. El visor y la exportación animada omiten la piel cubierta bajo las piezas visibles. Al quitar una prenda se recupera la piel del proyecto. El panel requiere un vínculo activo con la base original. Conserva una copia del proyecto editable antes de esculpir o modificar la topología.

### Dar forma al faldón

En la pestaña **Faldón**, **Espalda** elige entre el corte de una pieza y tres cortes en paneles: en V, recta o con dos colas. Los paneles están disponibles en Aurora y en el Manto encapuchado, que empieza en V.

- **Puntas** alarga las esquinas de los paneles laterales.
- **Abertura** separa los dos paneles delanteros.
- **Escalones** marca la diferencia de largo entre paneles.
- **Ribete** cambia el ancho de la banda del bajo.

El largo, el vuelo y los pliegues se ajustan en **Corte**. Cada panel se mueve por separado. Pulsa **Correr** en **Probar en movimiento** para revisarlo.

### Llevar una capa

Activa **Capa** en **Piezas**. Ocupa el lugar del faldón y nace bajo la capucha, por lo que combina mejor con **Capucha hacia atrás**. En la pestaña **Capa** elige el **Bajo** (recto, en punta o dos colas), el **Largo** y el **Vuelo**. Los pliegues se ajustan en **Corte**. Pulsa **Correr** en **Probar en movimiento** para verla ondear.

### Simular el faldón

1. Activa **Faldón** en **Piezas** y **Simular faldón** en **Tela**. Elige **Brisa en reposo** en **Probar en movimiento**.
2. Prueba **Seda** para una respuesta ligera, **Lino** para una caída intermedia o **Paño** para un movimiento más contenido. Ajusta **Peso**, **Flexibilidad** y **Amortiguar**. Este último regula cuánto tarda en detenerse la oscilación. El proyecto guarda los tres valores.
3. Cambia a **Caminar** o **Correr** y mira el faldón de perfil y de espaldas. El deslizador **Viento** afecta solo a esa prueba. Para conservar el viento en una animación, ajústalo en **Animación** con las físicas activas y el balanceo del faldón por encima de cero.
4. La exportación animada a GLB incluye el movimiento calculado. **Exportar traje…** conserva la prenda estática.

Los cuatro conjuntos nativos mantienen la cintura fija a la pelvis y simulan el faldón con sus ribetes y su forro. Las piernas y el calzado se aproximan con cápsulas. Revisa los movimientos extremos y los cambios de proporción. Las mangas y la hombrera siguen el esqueleto. En los cortes en paneles, cada panel conserva su lugar sobre el vecino. La simulación no resuelve otros choques de la tela consigo misma, con las manos ni con objetos de la escena.

## Luz y material

El sombreado anime se llama Celestial en los comandos. Pulsa **C** en el visor y elige **Estudio**, **Ocaso** o **Luna**. Usa **Retrato** para encuadrar la cabeza y los hombros de un personaje nativo. **Cuerpo entero** también funciona con mallas importadas.

- **Luz** controla la dirección de la fuente respecto a la cámara, la transición entre bandas y el color de la sombra.
- **Estilo** regula el contraluz, los reflejos, el trazo y el fondo. Oculta guías y referencias para capturar una presentación limpia.
- **Material** permite editar el acabado, color, brillo, emisión y contorno de la pieza seleccionada. **Restaurar material** vuelve a los valores automáticos. Cada arrastre se deshace en un paso.

Desmarca **Sombreado anime** para comparar con el original. **Esc** cierra el panel y conserva el aspecto. Escultura, topología, anatomía, edición de vértices y vista de alambre conservan sus modos técnicos.

En **Material → Estilo**, **Pliegues de tela** dibuja pliegues y una sombra plana sobre las prendas, y **Sombra de tela** elige su color. Las costuras doradas de Aurora se trazan sobre la tela con un grosor mínimo de un píxel. Estos efectos pertenecen al visor y no se incluyen en GLB ni OBJ.

El archivo .dgp guarda los ajustes en celestial.json. Los proyectos anteriores usan el sombreado original hasta activarlo. La luz por bandas se calcula a partir de las normales y no proyecta sombras entre mallas. Para conservar el aspecto del visor usa **Archivo → Capturar PNG**. Las exportaciones GLB incluyen materiales estáticos aproximados. Replicar las bandas y la tinta en Unity requiere un shader equivalente.
