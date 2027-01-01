# Animación y exportación

[Inicio](../../README.md) · [Comandos](../commands.md)

## Movimiento

1. Abre un personaje nativo o créalo en **Vestimenta**. Pulsa **M** en el visor y pulsa **Nueva**.
2. Pulsa **Espacio** en el visor para reproducir o pausar. Arrastra la línea de tiempo para revisar un fotograma.
3. Activa **Mostrar esqueleto** y haz clic en una articulación. También puedes seleccionarla en la lista de **Claves**. Introduce los giros locales X, Y y Z en grados y pulsa **Guardar clave**. Añade otra en un fotograma distinto para ver la interpolación en bucle.
4. Ajusta el viento y la amortiguación del cabello y del faldón en **Física**. **Esc** vuelve a la geometría de trabajo y conserva el clip. Pulsa **M** para recuperarlo.
5. Guarda el .dgp para seguir editando. **Exportar GLB animado** incluye las piezas visibles con el detalle activo, 83 huesos editables, diez auxiliares de volumen y hasta veinte de torsión, escápulas y músculos según los ajustes y el ciclo completo con movimiento secundario a 30 fps. **Archivo → Exportar escena** conserva la geometría estática.

**Carrera** genera seis pasos en dos segundos con claves para el torso, las piernas, los brazos y los dedos. El personaje corre en el sitio para que el juego controle la velocidad de avance. Revisa el apoyo y el impulso de los pies de perfil a 0,25×.

**Nueva** inicia otro clip desde la pose base y admite deshacer. Si el actual tiene cambios sin guardar, Genesis pregunta antes. Guárdalo con otro nombre para conservar variantes. El esqueleto se adapta a las proporciones de los cuerpos nativos. Las mallas importadas siguen siendo estáticas. La marcha es en el sitio y los resortes de cabello y ropa no resuelven colisiones. Revisa cruces en poses extremas. El GLB utiliza materiales PBR aproximados y conserva el movimiento de los resortes en las pistas de animación.

## Animación y edición de poses

En **Animación → Estudio → Línea de tiempo**, arrastra el cursor sobre la regla para revisar un gesto. La tira **Vista previa** muestra las poses del clip. **Todas las claves** reúne las de cada fotograma y la pista siguiente muestra las del hueso elegido. Debajo hay una pista por zona del cuerpo: haz clic en su nombre para elegir su hueso principal. **Ctrl** y la rueda acercan, **Mayús** y la rueda desplazan, y el botón central arrastra la vista. Arrastra un rombo para moverlo o mantén **Ctrl** al soltar para copiarlo. **Esc** cancela el arrastre. Genesis protege las claves que ya existen en el destino.

En **Claves**, mueve los controles X, Y y Z para probar un giro. Pulsa **Guardar clave** para conservarlo o **Descartar vista previa** para recuperar la pose. Al cambiar de fotograma o reproducir se descarta el giro provisional. Para trabajar con números, elige **Destino** y pulsa **Mover** o **Copiar**. Desmarca **Todos los huesos** para limitar esas operaciones y la navegación al hueso seleccionado.

Usa **Fluida** para enlazar varios giros, **Suave** para detenerte en cada pose o **Lineal** para mantener una velocidad angular constante entre dos claves. La velocidad del visor y **Bucle** solo afectan a la revisión. La duración y la curva sí se guardan y se usan en el GLB. Consulta los [comandos de animación](../commands.md#motion).

## Clips incluidos

Un proyecto puede tener varias animaciones. En **Animación**, **Guardar…** le pone nombre a la actual. Cada una aparece como una tarjeta con tu personaje, que se mueve al pasar el puntero. Un clic la abre y conserva los cambios de la anterior. **Quitar** la retira de la lista.

El panel **Animación** solo ofrece **Pose base**. Las capturas BVH y las claves manuales siguen disponibles. Los proyectos anteriores conservan sus clips al abrirlos. Respiración, Saludo, Caminata y Carrera se mantienen en la consola y MCP mediante `motion.create`, y la validación del atlas usa marcha y carrera como prueba de deformación.

## Esqueleto anatómico

Con un clip activo entra en **Rig → Anatomía del rig**. Baja **Piel** a cero para aislar la estructura o súbela para ver el contorno del cuerpo. Selecciona un pivote en el visor. **Pesos del hueso activo** colorea la piel desde azul oscuro (sin influencia) hasta naranja (influencia máxima). Los ejes rojo, verde y azul corresponden a X, Y y Z locales.

Para revisar la rodilla, mírala de perfil y activa **Conservar volumen**. La rótula acompaña la mitad del giro de la tibia y se apoya en la tróclea del fémur. El punto de giro queda detrás de la rótula. Las superficies de la articulación son guías visuales y conservan los pivotes del clip.

**Adaptar al cuerpo** coloca las articulaciones sobre la malla nativa. Para afinar un lado, selecciona un pivote, ajusta XYZ en milímetros y pulsa **Aplicar pivote**. La simetría refleja el cambio. Mantén pulsado **Mínimo** o **Máximo** para previsualizar una flexión.

Durante una carrera puedes combinar **Escápulas y torsión**, **Respuesta muscular** y **Contacto con el suelo**. El punto dorado indica el centro de masa aproximado. Los círculos de los pies cambian de verde a azul durante el vuelo. Consulta el [manual de ajustes del rig](../commands.md#esqueleto-anatómico) para la configuración por comandos, las prioridades de IK y los límites del sistema.

## Control Rig

En **Animación → IK**, elige una mano o un pie. Arrastra el círculo para mover la muñeca o el tobillo. El rombo dorado dirige la flexión del codo o la rodilla. Al soltar guardas una clave. Esc cancela el arrastre. El primer ajuste de cada extremidad vuelve a la pose original en cinco fotogramas a cada lado. Puedes mover esas claves en la línea de tiempo.

En **FK**, activa **Anillos de giro FK**, selecciona un hueso y arrastra el anillo rojo (X), verde (Y) o azul (Z). Para que un brazo o una pierna siga únicamente sus giros FK en un fotograma, guarda una influencia IK del 0 % allí. El [manual de animación](../commands.md#control-rig) explica la mezcla y la exportación.

## Deformación anatómica

En **Animación**, pausa en una flexión y alterna **Conservar volumen**. El talón sigue al pie y el giro se reparte desde el tobillo hacia el empeine. El antepié y los dedos se flexionan por separado durante el despegue. Las rodillas y los codos mantienen una franja central que gira con la articulación. Las clavículas acompañan el descenso de los brazos. La opción queda guardada con el clip y admite deshacer. Está activa de entrada en los clips nuevos salvo **Pose base**. Los clips que ya tenían la opción activada reciben la corrección al abrirlos. Para revisar la carrera, compara de perfil los cuadros 6 (despegue) y 12 (recogida) con **Mapa de deformación**.

En **Rig → Anatomía del rig**, ajusta **Respuesta muscular** para dar relieve a las rótulas y los codos al doblarse. En **Carrera**, activa **Contacto con el suelo** para que el centro de masa describa un arco entre apoyos. Revisa los cuadros 6 a 10 de perfil. **Conservar volumen** reparte el impulso entre las falanges de cada dedo del pie. Añadir una clave en una falange posterior a la base devuelve el control de ese dedo a la animación manual.

Activa **Mapa de deformación** y revisa el ciclo a 0,25×. El azul marca compresión y el naranja, estiramiento. La tabla indica qué porcentaje de los triángulos muestreados por zona pierde o gana más del 30 % de su área. También puedes consultar un cuadro desde la consola con `{"command":"motion.strain","frame":12}`. Una articulación puede cambiar de área durante una flexión natural. Revisa también la silueta al apagar el mapa.

En **Animación → Correctores por pose** prueba los cinco ajustes por separado. Los cambios de forma responden a los giros sin modificar la malla de reposo ni las claves de rotación. Se incluyen en el GLB como formas animadas.

**Mezcla dual** regula la conservación del radio en torsiones. Compara 0, 50 y 100 % con el mapa activo. Las rodillas en flexión pueden requerir menos mezcla. El GLB estándar mantiene los pesos lineales.

En **Animación → Apoyos y avance**, usa **Fijar pies con IK** y **Huellas y deslizamiento** para comprobar la carrera o caminata. El visor mantiene al personaje centrado. Activa **Exportar avance en GLB** para desplazarlo por el eje Z a la velocidad calculada a partir de los apoyos.

## Flexión de rodillas y codos

En **Animación**, activa **Conservar volumen** y ajusta **Codos**, **Rodillas** y **Caderas** en **Correctores por pose**. Al subir la intensidad, la flexión se concentra cerca de la articulación y la piel puede deslizarse a lo largo del hueso. Las carreras estables guardadas ya usan estos ajustes al abrirlas con esta versión. Conservan sus claves.

En **Revisar animación**, ordena por **Rodilla %** o **Codo %** para localizar los cuadros donde la piel se desvía más de la dirección del hueso. Pasa el puntero sobre una cifra para identificar el segmento y haz doble clic para ver la pose. El aviso del 6 % sirve de guía visual. Revisa también el mapa de deformación para detectar pliegues comprimidos.

## Curvas de animación

En **Animación → FK**, elige un hueso y pulsa **Curvas FK** en la línea de tiempo. Elige X, Y o Z. Haz doble clic para insertar una clave, arrastra en vertical para cambiar su ángulo o mantén Mayús para moverla de cuadro. En **Manual** arrastra los puntos dorados o escribe las pendientes. Esc cancela el arrastre. La rueda amplía el tiempo y **Encuadrar** recupera el ciclo completo.

## Captura de movimiento

En **Animación → Importar captura BVH** selecciona los cuadros de origen y el eje vertical. **Captura en el sitio** permite practicar poses sobre la toma. Desmárcalo para recuperar el recorrido. Guarda el proyecto para conservar las pistas junto al personaje. Consulta las [opciones de importación y asignación de huesos](../commands.md#captura-de-movimiento-bvh).

## Mezclar dos animaciones

En **Animación → Mezclar animaciones**, carga una segunda toma con **Desde otro proyecto…**, selecciona **Solo brazos** y prueba **Por tramo**. Ajusta la influencia y el desfase. Usa **Transición** para terminar en otra acción o **Quitar mezcla** para recuperar el clip base. También puedes cargar una toma desde otro proyecto.

## Movimiento anime

En **Animación → Movimiento anime** prueba **Sutil** para una carrera cercana al movimiento original o sube a **Acción** para separar más los brazos y acentuar el impulso. Ajusta la anticipación del torso y el desfase de las manos mientras reproduces el clip. **Original** conserva las claves y deja en cero la intensidad del estilo. El GLB incluye la interpretación que ves en las poses.

## Peso e inercia

En **Animación → Peso e inercia** ajusta el paso de la pelvis por el despegue, el traslado del peso hacia el pie de apoyo y la estabilidad de la mirada. Activa el contacto con el suelo para usar **Transferencia**.

## Cabello y faldón

Activa **Animación → Física → Usar aceleración del cuerpo** para ajustar cómo siguen las puntas del pelo y la ropa al personaje. Sube **Rigidez** para que reaccionen antes y **Amortiguación** para reducir el rebote. El faldón requiere una prenda vinculada a ese hueso.

## Pies adaptativos

Con un clip en el cuerpo nativo, abre **Rig → Anatomía del rig** y activa **Ajustar dedos a la malla**. Genesis busca las cinco puntas de cada pie, identifica sus comisuras y ajusta las falanges y los pesos a la forma esculpida. El ajuste se guarda con la escena. Al abrir proyectos anteriores queda desactivado. Si un pie tiene los dedos unidos y no se puede ajustar, conserva sus posiciones y pesos de base.

Para comprobar una flexión, activa **Corte y apoyos del pie**. Elige un pie y una articulación, baja **Piel** y desplázate por la línea de tiempo. El gráfico muestra el corte transversal por el pivote, su distancia lateral al borde y la altura mínima del talón, antepié y dedos. El contador incluye ambos pies. Los pivotes que salen de la piel se marcan en rojo. El corte es una ayuda temporal y se puede cerrar sin desactivar el ajuste.

## Despegue y ajuste de falanges

En **Animación → Correctores por pose → Dedos del pie**, sube la intensidad para reducir la compresión y el estiramiento cuando el talón se levanta. Cada pie responde a la extensión de sus propios dedos. En **Carrera**, pausa en el cuadro 6 y alterna entre 0 y 100 % con el **Mapa de deformación** activo. El valor se guarda con el clip y empieza en cero en escenas anteriores.

Al ajustar los dedos a la malla, el visor anatómico mide siete secciones a lo largo de cada punta para limitar el grosor del hueso dibujado. El ajuste conserva las posiciones de las articulaciones. Con **Conservar volumen** activo, el hueso auxiliar del tobillo reparte la flexión entre el pie y la espinilla. El preajuste de carrera activa el corrector de los dedos al 100 %.

## Carrera estable

En la consola, ejecuta `{"command":"motion.create","clip":"run","stable":true}`. Genera 60 cuadros a 30 fps con corrección de piel, inercia y fijación de los pies. El panel lo muestra como **Clip guardado: run** y se puede editar. Usa **Revisar animación** para comprobar apoyos y deformación en tu personaje.

Ese comando genera claves nuevas. Si quieres conservar las claves de una carrera ya editada, usa el ajuste de carrera en **Revisar animación**.

## Revisión de animación

Abre **Animación → Revisar animación…** para localizar deslizamientos, giros rápidos o compresión de la piel. Ordena por una columna y haz doble clic para saltar al cuadro en el visor. Marca **Todas las caras de las seis zonas** para comprobar la malla corporal con más detalle. Puedes seguir la medición y cerrar la ventana para cancelarla.

En **Carrera**, **Probar ajuste de carrera** compara los apoyos, el peso y los correctores sobre una copia temporal. **Aplicar ajuste** conserva las claves y permite deshacer el cambio. Usa **Guardar JSON…** para comparar informes. Los [criterios de revisión](../commands.md#revisión-de-animación) orientan la inspección visual del resultado.

## Llevar un personaje a Unity

En **Animación**, pulsa **Exportar GLB animado…**. Si el proyecto tiene varias animaciones, elige **Todas** para reunirlas en un archivo con un solo esqueleto. Copia el GLB en la carpeta `Assets` de un proyecto con el paquete `com.unity.cloud.gltfast`. Desde la consola usa `motion.export` con `allClips`.
