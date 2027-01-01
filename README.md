# Deylam Genesis 0.84.0

Editor de geometría 3D para personajes anime. Permite estimar proporciones a partir de tres vistas, crear cuerpos maestros, ajustar sus proporciones y expresiones faciales, peinar mechones mediante curvas, diseñar conjuntos de ropa y accesorios, iluminar retratos con sombreado anime, animar el esqueleto y exportar clips GLB, trazar cuadriláteros sobre una superficie, subdividir, esculpir, comparar una malla con dibujos ortográficos, modificar vértices con simetría y guardar la escena en un proyecto portátil. Funciona en Linux con Qt y Vulkan.

## Atlas anatómico

Abre **Herramientas → Anatomía · 31 zonas**. Importa la carpeta de láminas, calibra la estatura y revisa los ocho puntos de altura sobre la vista frontal. Proyecta el esqueleto y mide los volúmenes. En una escena vacía puedes crear una base, comparar su silueta y preparar codos y rodillas para la animación.

Las cuatro vistas ortográficas del cuerpo guían el ajuste. En [Ajustar contorno por zona](docs/commands.md#ajustar-contorno-por-zona) puedes simular cambios en 11 regiones del tronco y las extremidades a partir de las láminas guardadas. El editor comprueba la deformación durante el clip antes de aplicar cada cambio. Las otras 19 láminas sirven de guía visual. Una vez elegido un clip, evalúa los pesos y las correcciones. **Validar cuadro por cuadro** permite revisar también la marcha y la carrera sin reemplazar el clip activo. Consulta el [flujo completo y los comandos](docs/commands.md#atlas-anatómico).

## Inicio

Al abrir Genesis sin un proyecto aparece solo **Inicio** (**Ctrl+Mayús+H** desde el editor) con tus personajes, bases y objetos en tres pestañas, y el paso en que quedó cada personaje. El editor se abre al elegir un proyecto o al terminar de armar un personaje. **Nueva base** crea un cuerpo a partir de medidas. **Nuevo personaje** te lleva por cuatro pasos: base, referencias, armado y modelado. Consulta [Inicio y nuevo personaje](docs/commands.md#nuevo-personaje).

## Referencias con Sunburst

**Herramientas → Mesa de referencias…** (**Ctrl+Mayús+G**) parte de una descripción, que puede completarse a partir de una frase, y un ejemplo aprobado, dibuja sus vistas con cabello, del cuerpo, del rostro sin cabello, de cinco expresiones y de cada prenda por separado, y las coloca sin fondo detrás del modelo. Para una sola referencia o una lámina 2 × 2, abre **Herramientas → Referencia suelta o lámina 2 × 2…**. Elige una guía de identidad entre las imágenes del proyecto, una referencia incrustada o una captura del visor. Puedes incluir una segunda guía para detalles o empezar con una descripción escrita.

**Previsualizar guía 1 sin generar** permite probar el encuadre y los recortes en local. **Generar · 1 imagen** usa [GPT-Image-2.6 Sunburst](https://developers.openai.com/api/docs/models/gpt-image-2.6-sunburst) y consume saldo de la API de OpenAI. Pega la clave en el campo protegido y pulsa **Guardar en llavero** para reutilizarla al abrir Genesis. También puedes usarla solo durante esa sesión del diálogo o configurar `OPENAI_API_KEY` antes de iniciar el editor. Consulta [uso, privacidad y almacenamiento](docs/commands.md#generar-referencias-con-sunburst).

## Flexión de rodillas y codos

En **Animación**, activa **Conservar volumen** y ajusta **Codos**, **Rodillas** y **Caderas** en **Correctores por pose**. Al subir la intensidad, la flexión se concentra cerca de la articulación y la piel puede deslizarse a lo largo del hueso. Las carreras estables guardadas ya usan estos ajustes al abrirlas con esta versión. Conservan sus claves.

En **Revisar animación**, ordena por **Rodilla %** o **Codo %** para localizar los cuadros donde la piel se desvía más de la dirección del hueso. Pasa el puntero sobre una cifra para identificar el segmento y haz doble clic para ver la pose. El aviso del 6 % sirve de guía visual. Revisa también el mapa de deformación para detectar pliegues comprimidos.

## Clips incluidos

Un proyecto puede tener varias animaciones. En **Animación**, **Guardar…** le pone nombre a la actual. Cada una aparece como una tarjeta con tu personaje, que se mueve al pasar el puntero. Un clic la abre y conserva los cambios de la anterior. **Quitar** la retira de la lista.

El panel **Animación** solo ofrece **Pose base**. Las capturas BVH y las claves manuales siguen disponibles. Los proyectos anteriores conservan sus clips al abrirlos. Respiración, Saludo, Caminata y Carrera se mantienen en la consola y MCP mediante `motion.create`, y la validación del atlas usa marcha y carrera como prueba de deformación.

## Llevar un personaje a Unity

En **Animación**, pulsa **Exportar GLB animado…**. Si el proyecto tiene varias animaciones, elige **Todas** para reunirlas en un archivo con un solo esqueleto. Copia el GLB en la carpeta `Assets` de un proyecto con el paquete `com.unity.cloud.gltfast`. Desde la consola usa `motion.export` con `allClips`.

## Copias de recuperación

Mientras haya cambios sin guardar, el editor escribe cada dos minutos una copia de cada documento en la carpeta de datos del usuario, sin tocar el proyecto. Si el editor se cierra de forma inesperada, la próxima vez ofrece **Recuperar**, **Descartar** o **Más tarde**. La copia desaparece al guardar o al cerrar con normalidad.

## Carrera estable

En la consola, ejecuta `{"command":"motion.create","clip":"run","stable":true}`. Genera 60 cuadros a 30 fps con corrección de piel, inercia y fijación de los pies. El panel lo muestra como **Clip guardado: run** y se puede editar. Usa **Revisar animación** para comprobar apoyos y deformación en tu personaje.

Ese comando genera claves nuevas. Si quieres conservar las claves de una carrera ya editada, usa el ajuste de carrera en **Revisar animación**.

## Despegue y ajuste de falanges

En **Animación → Correctores por pose → Dedos del pie**, sube la intensidad para reducir la compresión y el estiramiento cuando el talón se levanta. Cada pie responde a la extensión de sus propios dedos. En **Carrera**, pausa en el cuadro 6 y alterna entre 0 y 100 % con el **Mapa de deformación** activo. El valor se guarda con el clip y empieza en cero en escenas anteriores.

Al ajustar los dedos a la malla, el visor anatómico mide siete secciones a lo largo de cada punta para limitar el grosor del hueso dibujado. El ajuste conserva las posiciones de las articulaciones. Con **Conservar volumen** activo, el hueso auxiliar del tobillo reparte la flexión entre el pie y la espinilla. El preajuste de carrera activa el corrector de los dedos al 100 %.

## Pies adaptativos

Con un clip en el cuerpo nativo, abre **Rig → Anatomía del rig** y activa **Ajustar dedos a la malla**. Genesis busca las cinco puntas de cada pie, identifica sus comisuras y ajusta las falanges y los pesos a la forma esculpida. El ajuste se guarda con la escena. Al abrir proyectos anteriores queda desactivado. Si un pie tiene los dedos unidos y no se puede ajustar, conserva sus posiciones y pesos de base.

Para comprobar una flexión, activa **Corte y apoyos del pie**. Elige un pie y una articulación, baja **Piel** y desplázate por la línea de tiempo. El gráfico muestra el corte transversal por el pivote, su distancia lateral al borde y la altura mínima del talón, antepié y dedos. El contador incluye ambos pies. Los pivotes que salen de la piel se marcan en rojo. El corte es una ayuda temporal y se puede cerrar sin desactivar el ajuste.

## Curvas de animación

En **Animación → FK**, elige un hueso y pulsa **Curvas FK** en la línea de tiempo. Elige X, Y o Z. Haz doble clic para insertar una clave, arrastra en vertical para cambiar su ángulo o mantén Mayús para moverla de cuadro. En **Manual** arrastra los puntos dorados o escribe las pendientes. Esc cancela el arrastre. La rueda amplía el tiempo y **Encuadrar** recupera el ciclo completo.

## Peso e inercia

En **Animación → Peso e inercia** ajusta el paso de la pelvis por el despegue, el traslado del peso hacia el pie de apoyo y la estabilidad de la mirada. Activa el contacto con el suelo para usar **Transferencia**.

## Cabello y faldón

Activa **Animación → Física → Usar aceleración del cuerpo** para ajustar cómo siguen las puntas del pelo y la ropa al personaje. Sube **Rigidez** para que reaccionen antes y **Amortiguación** para reducir el rebote. El faldón requiere una prenda vinculada a ese hueso.

## Captura de movimiento

En **Animación → Importar captura BVH** selecciona los cuadros de origen y el eje vertical. **Captura en el sitio** permite practicar poses sobre la toma. Desmárcalo para recuperar el recorrido. Guarda el proyecto para conservar las pistas junto al personaje. Consulta las [opciones de importación y asignación de huesos](docs/commands.md#captura-de-movimiento-bvh).

## Mezclar dos animaciones

En **Animación → Mezclar animaciones**, carga una segunda toma con **Desde otro proyecto…**, selecciona **Solo brazos** y prueba **Por tramo**. Ajusta la influencia y el desfase. Usa **Transición** para terminar en otra acción o **Quitar mezcla** para recuperar el clip base. También puedes cargar una toma desde otro proyecto.

## Movimiento anime

En **Animación → Movimiento anime** prueba **Sutil** para una carrera cercana al movimiento original o sube a **Acción** para separar más los brazos y acentuar el impulso. Ajusta la anticipación del torso y el desfase de las manos mientras reproduces el clip. **Original** conserva las claves y deja en cero la intensidad del estilo. El GLB incluye la interpretación que ves en las poses.

## Revisión de animación

Abre **Animación → Revisar animación…** para localizar deslizamientos, giros rápidos o compresión de la piel. Ordena por una columna y haz doble clic para saltar al cuadro en el visor. Marca **Todas las caras de las seis zonas** para comprobar la malla corporal con más detalle. Puedes seguir la medición y cerrar la ventana para cancelarla.

En **Carrera**, **Probar ajuste de carrera** compara los apoyos, el peso y los correctores sobre una copia temporal. **Aplicar ajuste** conserva las claves y permite deshacer el cambio. Usa **Guardar JSON…** para comparar informes. Los [criterios de revisión](docs/commands.md#revisión-de-animación) orientan la inspección visual del resultado.

## Esqueleto anatómico

Con un clip activo entra en **Rig → Anatomía del rig**. Baja **Piel** a cero para aislar la estructura o súbela para ver el contorno del cuerpo. Selecciona un pivote en el visor. **Pesos del hueso activo** colorea la piel desde azul oscuro (sin influencia) hasta naranja (influencia máxima). Los ejes rojo, verde y azul corresponden a X, Y y Z locales.

Para revisar la rodilla, mírala de perfil y activa **Conservar volumen**. La rótula acompaña la mitad del giro de la tibia y se apoya en la tróclea del fémur. El punto de giro queda detrás de la rótula. Las superficies de la articulación son guías visuales y conservan los pivotes del clip.

**Adaptar al cuerpo** coloca las articulaciones sobre la malla nativa. Para afinar un lado, selecciona un pivote, ajusta XYZ en milímetros y pulsa **Aplicar pivote**. La simetría refleja el cambio. Mantén pulsado **Mínimo** o **Máximo** para previsualizar una flexión.

Durante una carrera puedes combinar **Escápulas y torsión**, **Respuesta muscular** y **Contacto con el suelo**. El punto dorado indica el centro de masa aproximado. Los círculos de los pies cambian de verde a azul durante el vuelo. Consulta el [manual de ajustes del rig](docs/commands.md#esqueleto-anatómico) para la configuración por comandos, las prioridades de IK y los límites del sistema.

## Control Rig

En **Animación → IK**, elige una mano o un pie. Arrastra el círculo para mover la muñeca o el tobillo. El rombo dorado dirige la flexión del codo o la rodilla. Al soltar guardas una clave. Esc cancela el arrastre. El primer ajuste de cada extremidad vuelve a la pose original en cinco fotogramas a cada lado. Puedes mover esas claves en la línea de tiempo.

En **FK**, activa **Anillos de giro FK**, selecciona un hueso y arrastra el anillo rojo (X), verde (Y) o azul (Z). Para que un brazo o una pierna siga únicamente sus giros FK en un fotograma, guarda una influencia IK del 0 % allí. El [manual de animación](docs/commands.md#control-rig) explica la mezcla y la exportación.

## Deformación anatómica

En **Animación**, pausa en una flexión y alterna **Conservar volumen**. El talón sigue al pie y el giro se reparte desde el tobillo hacia el empeine. El antepié y los dedos se flexionan por separado durante el despegue. Las rodillas y los codos mantienen una franja central que gira con la articulación. Las clavículas acompañan el descenso de los brazos. La opción queda guardada con el clip y admite deshacer. Está activa de entrada en los clips nuevos salvo **Pose base**. Los clips que ya tenían la opción activada reciben la corrección al abrirlos. Para revisar la carrera, compara de perfil los cuadros 6 (despegue) y 12 (recogida) con **Mapa de deformación**.

En **Rig → Anatomía del rig**, ajusta **Respuesta muscular** para dar relieve a las rótulas y los codos al doblarse. En **Carrera**, activa **Contacto con el suelo** para que el centro de masa describa un arco entre apoyos. Revisa los cuadros 6 a 10 de perfil. **Conservar volumen** reparte el impulso entre las falanges de cada dedo del pie. Añadir una clave en una falange posterior a la base devuelve el control de ese dedo a la animación manual.

Activa **Mapa de deformación** y revisa el ciclo a 0,25×. El azul marca compresión y el naranja, estiramiento. La tabla indica qué porcentaje de los triángulos muestreados por zona pierde o gana más del 30 % de su área. También puedes consultar un cuadro desde la consola con `{"command":"motion.strain","frame":12}`. Una articulación puede cambiar de área durante una flexión natural. Revisa también la silueta al apagar el mapa.

En **Animación → Correctores por pose** prueba los cinco ajustes por separado. Los cambios de forma responden a los giros sin modificar la malla de reposo ni las claves de rotación. Se incluyen en el GLB como formas animadas.

**Mezcla dual** regula la conservación del radio en torsiones. Compara 0, 50 y 100 % con el mapa activo. Las rodillas en flexión pueden requerir menos mezcla. El GLB estándar mantiene los pesos lineales.

En **Animación → Apoyos y avance**, usa **Fijar pies con IK** y **Huellas y deslizamiento** para comprobar la carrera o caminata. El visor mantiene al personaje centrado. Activa **Exportar avance en GLB** para desplazarlo por el eje Z a la velocidad calculada a partir de los apoyos.

## Animación y edición de poses

En **Animación → Estudio → Línea de tiempo**, arrastra el cursor sobre la regla para revisar un gesto. La tira **Vista previa** muestra las poses del clip. **Todas las claves** reúne las de cada fotograma y la pista siguiente muestra las del hueso elegido. Debajo hay una pista por zona del cuerpo: haz clic en su nombre para elegir su hueso principal. **Ctrl** y la rueda acercan, **Mayús** y la rueda desplazan, y el botón central arrastra la vista. Arrastra un rombo para moverlo o mantén **Ctrl** al soltar para copiarlo. **Esc** cancela el arrastre. Genesis protege las claves que ya existen en el destino.

En **Claves**, mueve los controles X, Y y Z para probar un giro. Pulsa **Guardar clave** para conservarlo o **Descartar vista previa** para recuperar la pose. Al cambiar de fotograma o reproducir se descarta el giro provisional. Para trabajar con números, elige **Destino** y pulsa **Mover** o **Copiar**. Desmarca **Todos los huesos** para limitar esas operaciones y la navegación al hueso seleccionado.

Usa **Fluida** para enlazar varios giros, **Suave** para detenerte en cada pose o **Lineal** para mantener una velocidad angular constante entre dos claves. La velocidad del visor y **Bucle** solo afectan a la revisión. La duración y la curva sí se guardan y se usan en el GLB. Consulta los [comandos de animación](docs/commands.md#motion).

## Integración capilar multicapa

En **Cabello → Ajuste y revisión → Cobertura y relleno** revisa los huecos entre la frente y las sienes. Pulsa **Simular** para añadir mechones cortos bajo el peinado y **Ver antes** para comparar. Al aplicar, puedes editar las guías **Interior** y **Transición** por separado. Usa la vista de personaje o cabello translúcido para revisar la unión con la piel. Consulta los [comandos de cobertura](docs/commands.md#integración-capilar-multicapa).

## Integración capilar avanzada

En **Cabello → Integración**, pulsa **Diagnosticar base** para ver el contacto de cada raíz con la cabeza esculpida. Ajusta el nacimiento, el pico central, las sienes, la adhesión y la sombra. Cada simulación parte de la escena inicial. **Aplicar** guarda el ajuste en un paso del historial. Puedes proteger guías individuales antes de empezar.

En **Cabello → Comparar**, revisa el frente, el perfil, la espalda y la vista superior de tu lámina. Corrige la máscara automática con el ratón si confunde piel y cabello. Las máscaras se guardan con el proyecto. Consulta los [comandos de integración](docs/commands.md#integración-capilar).

## Estructura mandibular avanzada

En **Cabeza y cuello**, abre el selector **Sin mapa mandibular** y elige **Todas las capas** o una zona concreta. El mapa muestra dónde actúa cada control. Vuelve a **Sin mapa mandibular** para juzgar el volumen y las sombras.

Abre **Estructura mandibular…** para ajustar el masetero, el grosor del borde, el ángulo bajo la oreja, el plano inferior y la separación del cuello. Pulsa **Simular**, desplaza el corte sagital y alterna **Ver antes** y **Ver después**. Revisa las seis poses del cuello antes de pulsar **Aplicar**. Cada aplicación modifica la escultura actual. El mapa es una ayuda visual y los cinco controles se aplican juntos en un paso del historial.

Para cambiar solo el sombreado, abre **Líneas → Zonas → Sombra mandibular** y elige el modo **Anime** o **Anatomía**. [Consulta los parámetros de consola y MCP](docs/commands.md#estructura-mandibular-avanzada).

## Mandíbula y pómulos

Abre **Cabeza y cuello → Mandíbula y pómulos…**. Ajusta el ángulo mandibular, el plano inferior, la proyección del pómulo y el volumen de la mejilla. Pulsa **Simular** y alterna los cortes de **Mandíbula** y **Pómulos**. La línea discontinua indica dónde se mide el ancho en milímetros. Cambiar de corte conserva la propuesta.

Usa **Ver antes** para comparar, **Cerrar** para descartar o **Aplicar** para modificar la escultura del nivel activo. Revisa también el resultado en tres cuartos. En el visor Vulkan, la línea de la mandíbula se desvanece al mirar desde abajo. Puedes regular el efecto en los ajustes de líneas.

## Mentón y perfil facial

En **Cabeza y cuello**, elige un perfil y abre **Refinar mentón…**. Ajusta la proyección, la altura, la redondez y la definición del surco bajo el labio. Pulsa **Simular** para ver el corte sagital y comprobar seis poses del cuello. El trazo naranja muestra la forma anterior y el turquesa muestra la propuesta.

Usa **Ver antes** para alternar las dos formas. **Cerrar** descarta la simulación. **Aplicar** modifica la escultura del nivel activo y se puede deshacer. Cada aplicación suma un ajuste. Si el rostro usa la malla de **Cabeza y cuello**, comparte esta escultura.

## Líneas anatómicas

En los botones del lado izquierdo del visor, abre **Líneas**. Elige **Anatomía** para revisar la piel en gris o **Anime** para combinar las marcas con el sombreado Celestial. **Sólido sin tinta** permite inspeccionar la geometría. **Según el espacio** recupera el comportamiento anterior del visor.

- En **Ajustar líneas…**, usa **Trazo** para el color, grosor, suavizado y atenuación. **Zonas** regula por separado mandíbula, cuello, torso, brazos, manos, piernas, pies y trazos libres. **Cancelar** revierte la previsualización.
- Para dibujar, coloca el personaje en reposo, activa **Anime** o **Anatomía** y arrastra con **Ctrl + Mayús + botón izquierdo** sobre la piel. Suelta para confirmar, usa **Esc** para cancelar o **Ctrl+Z** para deshacer. El menú también permite borrar el último trazo.
- Los mapas de relieve y curvatura tienen prioridad. Desactívalos y sal de edición de vértices, alambre o topología para ver las líneas.

La tinta se guarda en el proyecto y aparece en las capturas del visor Vulkan. Los archivos GLB y OBJ exportados conservan los materiales compatibles sin este efecto. Consulta [los comandos de Celestial](docs/commands.md#líneas-anatómicas) para reproducir los ajustes mediante consola o MCP.

## Separación mandibular y anatomía cervical

En **Cabeza y cuello**, selecciona un perfil y pulsa **Separar mandíbula y cuello…**. La herramienta esculpe el plano inferior de la mandíbula y la parte alta del cuello en una sola malla. Mantiene fijos el frente del mentón, la nariz y la boca.

1. Pulsa **Simular**. En el corte sagital, el naranja muestra el contorno anterior y el turquesa muestra la propuesta. Los dos puntos indican dónde se mide la diferencia de proyección.
2. Usa **Corte sagital · X** para recorrer hasta 35 mm a cada lado. Vuelve a 0 para medir el centro del mentón. En los laterales, el plano puede pasar únicamente por el cuello.
3. Ajusta el borde, el hueco, la garganta y el relieve cervical. Vuelve a simular después de cada ajuste. Comprueba las seis poses y alterna **Ver antes** y **Ver después**. Baja la intensidad si el editor detecta irregularidades.
4. **Aplicar** guarda el trazo en el nivel activo. **Cerrar** descarta la simulación. Revisa el volumen en **Tres cuartos** y el contorno en **Comparar**.

## Mandíbula y estructura facial

1. En **Cabeza y cuello**, selecciona un perfil y pulsa **Definir mandíbula…**. Ajusta el borde mandibular, el ángulo bajo la oreja, la forma del mentón y la transición hacia la garganta.
2. Pulsa **Simular** y alterna **Ver antes** y **Ver después**. Si aumenta la irregularidad o aparecen pliegues, baja la intensidad. **Aplicar** modifica el nivel de detalle activo y admite **Ctrl+Z**.
3. En **Comparar**, elige **Mandíbula** o **Mentón** en la zona de escultura para ampliar la medición. El mentón se mide en los perfiles porque de frente se superpone al cuello. Revisa también **Tres cuartos** para apreciar el relieve que la silueta deja fuera.

## Anatomía volumétrica

En **Torso** o **Cabeza y cuello**, pulsa **Acercar cuello** y selecciona **Base del cuello**. El **Mapa de curvatura** muestra salientes en naranja y depresiones en azul. Desactívalo para revisar las sombras en modo sólido.

1. Abre **Anatomía volumétrica…** en Torso o **Estructura mandibular…** en Cabeza y cuello y elige **Garganta · fusión con el pecho**. Para otra zona, selecciónala previamente en el panel y usa la segunda opción de suavizado.
2. Pulsa **Simular**. Desplaza el corte horizontal en milímetros para comparar el perfil anterior en naranja y el propuesto en turquesa. Usa **Ver antes** y **Ver después** para alternar la superficie en el visor.
3. Revisa la irregularidad, el volumen añadido y la deriva del suavizado. En cuello y base del cuello se comprueban seis poses. **Cerrar** descarta la propuesta. **Aplicar** registra un cambio que puedes deshacer con **Ctrl+Z**.

La corrección se guarda en el nivel seleccionado. Empieza en Base para modificar la malla de animación y revisa los detalles finos después. El pincel **Volumen SDF** también permite añadir volumen local con simetría y retirarlo con **Invertir**.

## Pies

Abre un cuerpo nativo y pulsa **Pies** junto a **Manos**. Elige el lado y usa **4 vistas** para ver el empeine, la planta y ambos perfiles. **F** centra la vista activa.

- **Volumen** permite comparar un corte del pie con el otro pie reflejado o con el mismo pie en reposo. Desliza el plano desde el talón o pulsa **Talón**, **Arco**, **Antepié** o **Dedos**. La cuadrícula mide 10 mm. La línea turquesa corresponde al pie activo.
- En **Pies · Corrección**, elige una de las catorce poses y pulsa **Revisar cruces**. **Corregir cruces** solo aplica un cambio si reduce el número de cruces de esa pose sin aumentar el de las demás. Usa **Ctrl+Z** para deshacer.
- Para esculpir, elige el nivel y la zona, pulsa **B** y usa **Shift** para suavizar. Desactiva **Simetría X** para modificar un solo pie. Pulsa **B** para volver a las pruebas. Las zonas de los dedos son máscaras de escultura sobre la malla continua.
- Para **Comparar**, guarda una lámina en `referencia/Pies.png` junto al proyecto o pulsa **Abrir lámina…**. Dibuja el pie izquierdo en cuatro columnas separadas, sobre fondo uniforme o transparente. Coloca primero el empeine y la planta con los dedos hacia arriba, luego el perfil interno con los dedos hacia la derecha y el externo con los dedos hacia la izquierda. Incluye el tobillo hasta la misma altura en ambas vistas laterales. La guía se refleja al cambiar de lado. Ajusta la superposición antes de interpretar el porcentaje de coincidencia de silueta.

También puedes usar una lámina de **cinco vistas en dos filas**. El editor busca `referencia/Pies referencia.png` si no encuentra `referencia/Pies.png`. Separa los dibujos con espacios de fondo uniforme o transparente.

| Fila | Primer dibujo | Segundo dibujo | Tercer dibujo |
|---|---|---|---|
| Superior | Frente con dedo gordo a la derecha | Perfil interno hacia la derecha | Perfil externo hacia la derecha |
| Inferior | Empeine con dedos abajo y dedo gordo a la derecha | Planta con dedos arriba y dedo gordo a la izquierda | |

En **Volumen → Desde los dedos**, activa **Superponer** para ver el frente. **Comparar** puntúa las otras cuatro siluetas. Los perfiles se alinean por la planta y se miden hasta el corte superior del tobillo. Pasa el cursor por un perfil para conocer también el porcentaje con toda la pierna dibujada.

### Articular los pies

En **Rig** activa **Mostrar esqueleto**. Cada tobillo conecta con dos ramas independientes, el talón y el antepié. Una línea en el visor une los centros de ambas ramas y se ilumina al seleccionar cualquiera de los dos nodos. Esta guía conserva la jerarquía de la animación y del GLB. Del antepié salen cinco cadenas con dos falanges en el dedo gordo y tres en cada dedo pequeño. La posición de las puntas se estima sobre la malla del nivel activo.

En **Animación → Pies**, elige un pie o ambos y guarda un gesto en el fotograma actual. Puedes flexionar, elevar o separar los dedos, simular el impulso del antepié o volver al reposo. Para inclinar el talón sin modificar las claves de los dedos, usa **Talón hacia dentro** o **Talón hacia fuera**. La intensidad al 100 % gira el talón 8° sobre el eje Z. Al 0 % solo el talón vuelve a su ángulo neutro. **Reposo** restablece las dos ramas del pie sin girar el tobillo.

Para animar una sola articulación usa **Claves**. Los talones son `Heel.L` y `Heel.R`. Por ejemplo, `Toe1.2.L` es la última falange del dedo gordo izquierdo. En una base con dedos unidos, un giro amplio puede estirar la piel entre ellos. Comprueba el resultado en **Pies → Revisar cruces** para las poses de prueba.

## Pulgares y gestos

Abre **Manos** y selecciona **Oposición del pulgar** o **Pinza pulgar–índice**. Pulsa **Revisar cruces** en la pinza para estimar la separación entre las yemas en milímetros. Estas pruebas son temporales.

En **Rig** puedes seguir la cadena del pulgar desde la base de la palma (CMC) hasta el nudillo (MCP), la articulación interfalángica (IP) y la yema. Los puntos de las yemas siguen a la última falange. Los primeros 51 huesos conservan sus nombres e índices. Los clips anteriores se abren con los nuevos pivotes y pesos, por lo que puede cambiar el recorrido del pulgar.

Para animar, elige un fotograma del clip en **Rig** o **Animación** y abre la pestaña **Manos** del panel. Selecciona una mano o ambas, el gesto y su intensidad. **Guardar gesto en este fotograma** reemplaza las claves de los cinco dedos de cada mano elegida en ese instante. Las claves de muñeca y de otros fotogramas se conservan. Usa **Ctrl+Z** para deshacer la operación completa.

## Manos, dedos, muñecas y pies

En **Manos**, elige derecha o izquierda y cambia entre dorso, palma y los perfiles del pulgar y del meñique. **4 vistas** muestra los cuatro ángulos a la vez. **F** vuelve a centrar la mano.

1. Coloca una lámina horizontal de cuatro vistas en `referencia/Manos.png` junto al proyecto y ábrelo. También puedes usar **Abrir lámina…**. Activa **Superponer** y ajusta opacidad, escala y posición en cada vista.
2. Pulsa **Comparar** para ver la coincidencia de silueta en las cuatro vistas. Selecciona un ángulo para ampliar el resultado. El turquesa indica partes que solo aparecen en el modelo y el coral indica partes que solo aparecen en el dibujo. **Referencia** vuelve a mostrar la lámina. Para comparar proporciones elige una pose parecida a la del dibujo.
3. Prueba el agarre, los dedos abiertos y la flexión o extensión de la muñeca. **Revisar cruces** señala intersecciones en la mano activa. **Corregir cruces** intenta reducirlas y comprueba las otras poses antes de aplicar el cambio. Usa **Ctrl+Z** para deshacer.
4. Selecciona la zona y pulsa **B** para esculpir en reposo. Puedes aislar un dedo o trabajar la muñeca. **Shift** suaviza y **B** vuelve a las pruebas. Revisa **Simetría X** antes de retocar un solo lado. El nivel activo se mantiene al pasar a **Rig**, **Animación** y los demás espacios del personaje.

### Revisar el volumen de la mano

En **Manos → Volumen**, prueba **Palma inclinada** para ver el hueco central y **Desde las yemas** para revisar la curvatura de los dedos. Las dos vistas a 45° muestran los lados del pulgar y del meñique. **4 vistas** reúne las cuatro cámaras de volumen. Pulsa **F** para volver al encuadre seleccionado tras girar.

- Mueve el corte turquesa o elige **Base**, **Palma**, **Nudillos** o **Dedos**. El porcentaje indica la posición del plano desde la muñeca hasta la punta del dedo medio en reposo.
- En el gráfico, el dorso queda arriba y el lado del pulgar a la izquierda para ambas manos. Cada cuadro mide 10 mm. La anchura y la profundidad abarcan todos los contornos del corte, incluidos los dedos que lo atraviesan.
- Compara el corte con el de la otra mano reflejada o el de la misma mano en reposo, en dorado. Para ver cómo cambia el volumen al doblar los dedos, elige **Dedos** y alterna entre **Reposo** y **Agarre**.
- **Abrir imagen del ángulo…** carga una guía opcional para la mano y la cámara elegidas. Ajusta su escala, posición y opacidad con **Superponer**. Cada guía dura hasta que cambias de proyecto o cierras la sesión. **Comparar** vuelve a las cuatro siluetas de la lámina.

En **Cuerpo → Encuadres por zona**, pulsa **Mano izq.**, **Mano der.**, **Pie izq.** o **Pie der.** según el lado del personaje. El encuadre sigue la extremidad durante las pruebas de pose. Desplaza el centro de la cámara para dejar de seguirla.

- El selector de brazos incluye **Separar dedos**, **Agarre suave**, **Flexionar muñecas** y **Extender muñecas**. El de piernas incorpora **Elevar puntas** y **Estirar pies**. Estas pruebas conservan el clip y el historial.
- En **Pulido anatómico** usa **Manos** para la palma y las uniones entre dedos. **Dedos de la mano** trabaja del índice al meñique. Los **Pulgares** y las **Muñecas** tienen sus propias zonas. Prueba primero con tres pasadas, 50 % de suavizado y 20 % de definición. Los ajustes se realizan en ambos lados aunque solo encuadres uno.
- Selecciona **Pies** para el arco y el talón, **Tobillos** para los maléolos y **Antepiés** para el relieve de la punta. Los dedos de los pies comparten una superficie continua.
- En **Animación** puedes guardar claves de las tres articulaciones de cada dedo de la mano. Por ejemplo, `Index.2.L` controla la articulación media del índice izquierdo. El rig y el GLB animado incluyen los 30 huesos nuevos.

## Pelvis, glúteos y piernas

En **Cuerpo → Encuadres por zona**, pulsa **Pelvis** para revisar la unión con el abdomen y los muslos o **Piernas** para ver hasta los pies. Gira a tres cuartos, abre **Probar poses** y elige **Paso izquierdo**, **Paso derecho**, **Elevar rodilla izquierda**, **Elevar rodilla derecha** o **Sentadilla**. Elige **Sin prueba de piernas** para volver al clip o al reposo. Las pruebas son temporales y alternan con las de brazos.

En **Pulido anatómico**, selecciona **Pelvis** para suavizar franjas en la cadera, **Glúteos** para separar los volúmenes posteriores o **Muslos**, **Rodillas** y **Pantorrillas** para definir cada tramo. Empieza con **Simular** y revisa el perfil y la espalda antes de aplicar. Cada zona limita también los pinceles. Los proyectos existentes conservan la geometría en reposo hasta que apliques cambios. La nueva distribución de pesos se usa al posar el cuerpo y al exportar la animación.

## Torso superior

Abre **Cuerpo → Torso**. Genesis busca dos láminas opcionales en la carpeta `referencia` del proyecto. También puedes abrirlas por separado en el panel izquierdo.

- **Frente y espalda…** carga `Anatomia del torso.png`. Usa un fondo uniforme, el frente a la izquierda y la espalda a la derecha, con los brazos en T recortados a ambos lados.
- **Perfiles…** carga `Anatomia del torso de perfil.png`. Coloca dos figuras desde la coronilla a la cintura, con la primera mirando a la izquierda y la segunda a la derecha.

1. Elige **Frente**, **Espalda** o uno de los perfiles y pulsa **Comparar**. El color turquesa indica dónde sobresale la malla y el coral muestra dónde falta volumen en la proyección. Las franjas oscuras quedan fuera de la medición. Usa **Superponer** y ajusta cada alineación por separado.
2. Usa **4 vistas** para ver las cuatro proyecciones. Los perfiles ocultan los brazos a partir del hombro y cierran el corte solo en pantalla. Para revisar el brazo completo y la unión con la axila, elige **Tres cuartos**. En ese ángulo se desactiva la superposición.
3. Selecciona una zona, por ejemplo **Base del cuello**, **Clavículas** o **Trapecios**. Activa **Mapa de relieve** para ver salientes y hundimientos. **Simular** muestra el diagnóstico del pulido antes de **Aplicar**.
4. **B** activa los pinceles en reposo. Pulsa **B** de nuevo y elige **En T · referencia** para volver a comparar. Las pruebas de movilidad son temporales. Guarda el proyecto para conservar la escultura en el modelo compartido.

## Brazos y piernas

**Cuerpo → Brazos** encuadra un brazo del hombro a la muñeca y **Cuerpo → Piernas** las dos piernas desde la pelvis. Ambos usan los dibujos de cuerpo completo que cargas en **Proporciones → Referencias**.

1. Elige una vista en el panel izquierdo. **Dibujo** muestra el recorte de la zona y **Comparar** mide la diferencia de cada tramo en milímetros. El turquesa indica dónde sobresale el modelo y el coral dónde falta volumen.
2. **Superponer** coloca el dibujo sobre el modelo. Solo se ve en la pose del dibujo, así que al activarlo se vuelve a ella.
3. En **Propiedades**, prueba **Codos a 90°**, **Codos cerrados** o **Rodillas flexionadas** para ver cómo se dobla la articulación. La prueba no cambia el cuerpo ni la animación.
4. Elige una zona, por ejemplo **Codo** o **Pantorrillas**, y pulsa **B** para esculpir solo ahí. Los dos lados cambian juntos con la simetría.

En **Lámina de detalle** puedes añadir un dibujo más grande de cada vista. **Guardar recorte…** crea la guía para dibujarlo o generarlo y **Cargar…** lo ajusta sobre el cuerpo. Si cambia las proporciones, se rechaza. Los dibujos del cuerpo mandan en tamaño y las láminas aportan la forma del músculo.

## Cabeza y cuello

Abre **Cabeza y cuello** entre **Torso** y **Brazos**. Genesis recorta automáticamente las dos láminas del torso desde la coronilla hasta las clavículas. Conserva los originales y la alineación de Torso. Si tienes solo una lámina, puedes usar las dos vistas que contiene.

Si existe `referencia/mandibula.png` junto al proyecto, **Mandíbula** se abre en **Perfil**. La lámina debe contener tres dibujos de izquierda a derecha con fondo uniforme o transparente y espacio entre ellos. **Frente**, **Perfil** y **Contrapicado** cambian a la vez el recorte y la cámara. También puedes elegir otra imagen con **Abrir lámina…**.

Usa **Superponer** para ajustar la opacidad, escala y posición de cada vista. El contrapicado es aproximado. **Restablecer alineación** afecta solo a la vista elegida. Estos ajustes duran hasta que vuelvas a abrir el proyecto. **Referencia** y **Comparar** conservan las láminas completas para medir la silueta de la cabeza y el cuello.

1. Elige **Frente**, **Espalda** o uno de los dos perfiles. Usa **Superponer** para ajustar la guía o **Comparar** para ver la diferencia de siluetas, incluidas las orejas. La parte oscura de los hombros queda fuera de la puntuación. **Tres cuartos** permite inspeccionar el volumen sin superposición.
2. Elige el nivel de detalle y una zona. Pulsa **B** para esculpir la base en reposo y mantén **Shift** para suavizar. Pulsa **B** de nuevo para cambiar de zona. **Acercar cuello** centra la unión con el torso y **Encuadrar** recupera el recorte completo.
3. La escultura se comparte con el cuerpo. El modo **Rostro** conserva los controles de identidad y los rasgos faciales.

## Hombros y cuello

En **Cuerpo → Encuadres por zona**, pulsa **Hombros**. En **Probar poses**, elige **Brazos bajos**, **Pose A**, **Pose T** o **Brazos elevados** para revisar cómo se unen los brazos al torso. Vuelve a **Sin prueba de brazos** para recuperar la vista anterior del clip. La prueba es temporal y se cancela al esculpir o cambiar de espacio.

En **Pulido anatómico**, usa **Clavículas** para el relieve frontal, **Trapecios** para la transición hacia la espalda, **Cuello** para los cordones laterales, **Deltoides** para el volumen exterior y **Axilas** para los pliegues bajo el brazo. En **Comparar → Afinar silueta → Hombros** ajusta el contorno superior con los dibujos de frente y espalda. Para comparar una pose T, usa el fotograma correspondiente del clip.

### Suavizar la unión del cuello con el pecho

En **Cuerpo → Pulido anatómico**, selecciona **Base del cuello** y pulsa **Encuadrar base del cuello**. **Suavizar** redistribuye los vértices de la transición. **Definición** positiva rellena el surco y conserva la pequeña depresión entre las clavículas. Prueba primero con 55 % de suavizado, 30 % de definición y tres pasadas. Pulsa **Simular** antes de aplicar. Comprueba el perfil y la vista a 45° con los brazos bajos y elevados. Cada aplicación se suma a la anterior y admite **Ctrl+Z**.

## Pulido anatómico

En **Cuerpo → Pulido anatómico**, selecciona una zona. **Diagnosticar superficie** calcula el relieve local en reposo. Activa **Relieve** para ver las protuberancias en naranja y las concavidades en azul. Un pliegue intencional también puede aparecer coloreado. Las flechas permiten revisar el contorno en ocho ángulos.

- Para limpiar una zona, deja **Definición** en cero. Ajusta **Suavizar** y **Pasadas**. La compensación de volumen se limita a la zona seleccionada.
- Para definir el cuerpo, prueba una intensidad muscular de 15 a 25 %. La intensidad se suma en cada aplicación. **Simular** evalúa la propuesta y **Aplicar** la registra si supera la protección. **Ctrl+Z** revierte una operación. La selección de zona se aplica también a los pinceles al pulsar **B**.
- **Base vinculada** modifica el personaje y mantiene el rig. Los niveles **Detalle 1** y **Detalle 2** subdividen la base con Catmull-Clark y guardan desplazamientos independientes. Puedes volver a un nivel inferior y recuperar el detalle al subir. **Borrar nivel** quita solo los desplazamientos del nivel activo.
- El nivel elegido en **Cuerpo**, **Manos** o **Pies** se muestra en todos los espacios del personaje y se aplica al exportar el cuerpo estático o el GLB animado. La edición de vértices y las herramientas de topología siguen usando la base vinculada. Vuelve a Base para ajustar la silueta con IA multivista.

El [flujo MCP de revisión](docs/commands.md#pulido-anatómico) permite obtener las capturas de antes y después sin guardar archivos ni mover la cámara de trabajo.

## Trabajar por espacios

En **Genesis → Ventana**, elige **Cambiar a Alba de plata** o **Cambiar a Noche astral** para alternar entre el tema claro y el oscuro. Genesis recuerda tu elección al abrirse. El tema cambia la interfaz y el fondo de trabajo del visor. Los materiales, la iluminación y el fondo de la escena se conservan.

Pulsa **Tab** con el foco en el visor o haz clic en **Genesis** para abrir el menú circular. Elige una categoría con el ratón o usa las flechas y **Enter**. Pulsa **Esc** o **Tab** para cerrar la rueda. Los campos de los paneles conservan la navegación habitual con Tab.

La barra superior tiene cuatro botones fijos. **Animación**, **Personajes** y **Vestimenta** comparten el mismo personaje. El color indica el entorno activo. **Objetos** mantiene un segundo documento con su propia cámara, selección, historial y archivo. Puedes alternar entre ambos sin modificar la visibilidad del personaje ni desvincular su rig. **Guardar**, **Nuevo**, **Deshacer** y la exportación actúan en el documento activo. Si quedan cambios pendientes al cerrar, Genesis ofrece guardar cada documento por separado.

En **Objetos**, abre o pliega **Biblioteca** para dejar más espacio al visor. Elige el tamaño en centímetros y la colocación antes de pulsar una miniatura de **Formas básicas**. Con **Al lado de las piezas**, cada forma nueva descansa en el suelo y deja sitio a las anteriores.

En **Biblioteca → Pociones** elige una de las seis miniaturas y pulsa **Crear poción**. La selección inicial es **Carmesí**. Le siguen **Zafiro**, **Esmeralda**, **Amatista**, **Ámbar** y **Aguamarina**. Cada frasco mide 20 cm y tiene su propio grupo de 9 piezas, entre ellas la lágrima del tapón, el broche y el líquido. **Elixir lunar** sigue disponible debajo de las miniaturas. Al elegir una receta se recuperan su color y su nivel de llenado. Los ajustes se aplican al siguiente frasco.

Busca por pieza o grupo en **Piezas**. Por ejemplo, escribe «zafiro» para ver las piezas de la poción azul o «lágrima» para encontrar las gemas de todos los frascos. Pulsa el ojo para ocultar el cristal y trabajar en el interior, haz doble clic en una pieza para enfocarla y pulsa **F** para ver el conjunto. También puedes elegir la **Pieza activa** en **Propiedades**, duplicarla o eliminarla. **Ctrl+Z** deshace cada cambio.

**Material** ofrece seis acabados y un selector de color. **Ajustar** abre los controles de luz, brillo y emisión. En **Transformación**, la posición se expresa en centímetros y **Mantener proporciones** vincula los tres ejes de escala. Elige **Vértices** para acceder al desplazamiento y la simetría. Desde **Exportar** puedes guardar la escena o la pieza activa como GLB u OBJ, o capturar el visor en PNG.

Guarda el proyecto como `.dgen` para conservar las piezas y los materiales editables. El GLB incluye la geometría, los colores, la emisión y las transparencias. El degradado del líquido, los destellos y los reflejos dependen del visor de Genesis. Consulta los [comandos de objetos](docs/commands.md#objetos-y-poción-mágica) para elegir el color y el nivel de llenado al crear la poción.

En **Animación**, elige la tarjeta de un clip, pulsa **Nueva** o importa una captura BVH a la izquierda. Selecciona una articulación en **Esqueleto** para mostrar los huesos y editar la pose FK. Arriba puedes ir directamente a Pose FK, Pose IK, Manos, Pies y Física. A la derecha se editan las propiedades. La línea de tiempo inferior permite reproducir, mover claves y abrir **Curvas FK**. Si la escena está vacía, pulsa **Ir a Cuerpo** para crear el personaje.

En **Personajes**, la barra superior ofrece **Cabeza** y, si trabajas en una base o en una escena nueva, también **Cuerpo**. El cuerpo de un personaje viene de su base; para un ajuste puntual, ábrelo desde **Genesis → Espacios**. A continuación aparecen los espacios de la etapa elegida. Al volver a una etapa se abre el último espacio que usaste. El menú **Espacios** reúne los quince. Todos comparten el documento y el historial.

| Etapa | Espacios |
|---|---|
| **Cuerpo** (bases y escenas nuevas) | Proporciones, Torso, Cabeza y cuello, Brazos, Manos, Piernas y Pies |
| **Cabeza** | Rostro, Expresión y Cabello |


- **Genesis → Espacios** conserva los accesos a **Vestimenta**, **Personaje** y **Luz y material**.
- **Genesis → Malla** añade una pieza. Al crearla, Genesis sale de la edición anatómica y la selecciona. **Genesis → Herramientas** reúne Mover (**G**), Rotar (**R**), Escalar (**S**), Esculpir (**B**) y Topología (**T**). **Ctrl+Tab** edita los vértices.
- Guarda con **Ctrl+S**, deshaz con **Ctrl+Z** y rehaz con **Ctrl+Shift+Z**. También están en **Genesis → Archivo** y **Editar**. La barra de estado muestra **Sin guardar** mientras haya cambios pendientes.
- El **orientador**, en la esquina superior derecha del visor, cambia la cámara. Pulsa **Z** para ver el frente, **X** para el perfil izquierdo e **Y** para la vista superior. Los círculos huecos muestran los lados opuestos. Si pulsas la vista activa, pasas a la contraria. Arrastra sobre el orientador para girar libremente. En manos, pies y demás zonas con cámaras propias, cada bola numerada es una de ellas y su nombre aparece al pasar el cursor.
- Los botones redondos del lado izquierdo del visor son Encuadrar (**F**), Cuatro vistas, Perspectiva u ortográfica, Modo de visualización, Líneas y Comparar. Estos controles no aparecen en las capturas. El menú **Genesis → Vista** conserva todas las cámaras.
- **Comparar** muestra u oculta el panel izquierdo, con la comparación de dibujos o la guía de la zona. Cada uno conserva el ancho que le das al arrastrar el borde.
- **Propiedades** y **Escena** son pestañas de la columna derecha. **Ventana → Escena en un panel aparte** muestra las dos a la vez.
- **Estudio**, en la barra de estado, abre el panel inferior con las referencias, la consola, el historial e IA multivista. En **Animación** ese espacio se dedica a la línea de tiempo.
- Las secciones de **Propiedades** se pliegan desde su título y conservan su estado entre sesiones. **Ventana → Restablecer disposición** recupera los paneles iniciales.

1. En **Cuerpo → Proporciones** abre una base nativa o crea una masculina o femenina en **Crear cuerpo nuevo**. El visor muestra una única superficie gris con cabeza neutra. Ajusta las proporciones con las guías o desmarca **Mostrar proporciones**.
2. En **Referencias**, pulsa **Cargar carpeta…** para guardar las vistas corporales y abrir la comparación. También puedes aprovechar la lámina sin cabello. **Comparar** permite revisar las siluetas, simular el ajuste y aplicarlo. **IA multivista…** estima las proporciones. En **Probar poses**, activa **Ver pose del clip** para comprobar una pose distinta a la de reposo.
3. Pulsa **B** para esculpir la base en reposo. Activa **Simetría X** si la necesitas. Mantén **Shift** para suavizar y usa **Esc** durante un trazo para cancelarlo. **B** vuelve a las proporciones. Cada trazo confirmado admite **Ctrl+Z** y conserva el vínculo con la base.
4. **Rostro** oculta el peinado. **Cabello** abre las guías y **Expresión** encuadra el rostro con el cabello visible. **Genesis → Espacios → Personaje** muestra las piezas visibles del personaje completo.
5. Guarda el proyecto en `.dgen` para conservar todas las capas. **Archivo → Exportar cuerpo base…** genera solo la superficie neutra en GLB u OBJ estático.

La escultura vinculada funciona en los cuerpos nativos. Para modelos importados sigue disponible **Herramientas → Anatomía**. Consulta los [comandos de espacios y cuerpo](docs/commands.md#espacios-y-cuerpo).

## Ajustar el cráneo con una lámina

En **Rostro → Malla y comparación**, abre **Lámina 2×2…** con cuatro vistas del personaje sin cabello. Coloca frente y espalda arriba, perfil izquierdo y vista superior abajo. El proyecto conserva por separado las referencias con el peinado.

Pulsa **Comparar cráneo**, selecciona **Cráneo** y usa **Simular** antes de **Aplicar**. Para inspeccionar el perfil activa **Ocultar cabello en el visor**. Puedes retocar la forma en las secciones **Cráneo** y **Orejas**. Consulta el [flujo por comandos](docs/commands.md#ajuste-del-cráneo).

## Inicio rápido

En Arch Linux las dependencias se distribuyen en los paquetes gcc, cmake, ninja, qt6-base, qt6-svg, vulkan-headers, vulkan-icd-loader, shaderc, assimp y libarchive. Se necesita un controlador Vulkan 1.2 y una sesión gráfica. Para guardar la clave instala `pkgconf` y `libsecret` antes de configurar CMake y usa un servicio de llavero compatible con Secret Service, como GNOME Keyring. CMake también busca las cabeceras en `build/sdk/usr/include` cuando se usa un SDK local.

```sh
./scripts/deylam-genesis
./scripts/deylam-genesis --script examples/motion.json
./scripts/deylam-genesis --script examples/celestial.json
./scripts/deylam-genesis --script examples/strands.json
./scripts/deylam-genesis --script examples/identity.json
./scripts/deylam-genesis --script examples/anatomy.json
./scripts/deylam-genesis "/ruta/a/mi personaje.fbx"
```

El lanzador compila Release si falta el ejecutable. Para recompilar tras realizar cambios y ejecutar las pruebas usa lo siguiente.

```sh
cmake --preset release
cmake --build --preset release
./scripts/run-tests release
```

El preset debug utiliza el mismo procedimiento. El preset `sanitize` detiene las pruebas ante el primer error de memoria o comportamiento indefinido. Es más lento y sirve para las pruebas sin ventana: `QT_QPA_PLATFORM=offscreen ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/sanitize -j 8 -E "^(viewport|editor|performance|keyring)$"`. El flujo `.github/workflows/tests.yml` ejecuta las pruebas sin ventana en cada envío a GitHub. Las pruebas `viewport` y `editor` se registran al configurar con DISPLAY o WAYLAND_DISPLAY. Ambas muestran el personaje de `~/Documents/Genesis Projects/Elfo Base/Elfo Base.dgen`: toman una copia reducida, que se renueva cuando cambia la escena. Si el archivo no existe, usan el cuerpo de fábrica. Para elegir otra escena, configura con `-DGENESIS_CHARACTER=/ruta/a/escena.dgen`. Cuando una comprobación falla, el mensaje indica su línea. En Hyprland, `run-tests` abre sus ventanas en un espacio oculto que no toma el foco. En Hyprland con XWayland disponible, la prueba `viewport` prefiere el backend `xcb` para que las ventanas superpuestas no interrumpan las capturas Vulkan. Para probar Wayland nativo usa `QT_QPA_PLATFORM=wayland ./scripts/run-tests release -R viewport`. En otros escritorios se ven mientras duran las pruebas. Acepta las opciones de `ctest`, por ejemplo `./scripts/run-tests debug -R viewport`. El comando `./scripts/deylam-genesis modelo.fbx --benchmark` solicita un área de 1920 × 1080 y mide durante cinco segundos los fotogramas generados al orbitar. Imprime el tamaño real del área Vulkan y el promedio.

Con la ventana visible, la barra de estado actualiza cada medio segundo el dispositivo Vulkan, los FPS del visor y el tiempo medio por fotograma. Con la cámara quieta se solicitan repintados cada 16 ms en GPU y cada 200 ms en el modo de respaldo por CPU. La cámara y los pinceles pueden solicitar fotogramas adicionales. La frecuencia del clip de animación se mantiene independiente.

Si aparece **CPU** después de una actualización de NVIDIA, comprueba que la versión del módulo cargado coincida con las bibliotecas del sistema. El lanzador `./scripts/deylam-genesis` admite una copia local compatible en `build/nvidia-compat/<versión del módulo>/` mientras el sistema carezca de la biblioteca de esa versión. Este ajuste solo afecta al proceso que inicia el lanzador.

## Refinamiento del personaje

1. Abre tu personaje. Usa **Cuerpo → Crear cuerpo nuevo → Restaurar base anatómica** únicamente si quieres reemplazar la forma personalizada por la malla de fábrica. Para conservar el trabajo existente, usa **Comparar → Afinar silueta**.
2. En **Rostro → Mandíbula y mentón** ajusta el ángulo de mandíbula, los pómulos y el mentón. En **Párpados** controla los dos bordes y el grosor del trazo.
3. En **Cabello** selecciona cuántos mechones secundarios necesitas y usa **Añadir capa**. Cada guía se puede retocar por separado.
4. Abre **IA multivista → Comparar**. La ventana se actualiza al confirmar cambios. El turquesa indica dónde sobresale la malla y el coral dónde asoma la referencia. Elige **Cabeza** para encuadrar esa zona y leer su error en milímetros. Usa **Fotograma actual** para medir la pose del clip y **Vestuario** para incluir las prendas.

La medida es el solapamiento de las siluetas. Los rasgos internos, la expresión y los materiales requieren una revisión visual. Consulta los [controles y comandos](docs/commands.md) y la [prueba de expresiones](examples/expressions.json).

## Afinar una base existente

1. En **IA multivista → Abrir carpeta…** o en **Comparar → Cargar carpeta…**, elige la carpeta de referencias. Genesis reconoce las [ocho vistas numeradas de un giro](docs/commands.md#referencias-corporales), desde `01_Frente.png`, y los nombres `Frente.png`, `Perfil.png`, `Atras.png` y `Arriba.png`. Bastan el frente, la espalda y el perfil izquierdo.
2. En **Comparar**, elige una vista de la tira y la zona que quieras revisar. Con dibujos en T, el modelo levanta los brazos sin necesitar un clip. **Fotograma actual** evalúa la pose de la animación. Usa **Superponer** para ver el dibujo sobre el volumen del modelo.
3. En **Afinar silueta**, elige cuerpo, torso, brazos o piernas. Para una pose T puedes usar la referencia superior para ajustar el grosor de los brazos. Empieza con tres pasos al 75 %.
4. Pulsa **Simular** para ver los contornos y las puntuaciones previstas en el panel. **Actualizar** devuelve la comparación actual. **Aplicar** modifica la base editable en una sola operación reversible con **Ctrl+Z**. Guarda con **Ctrl+S**.

**Arriba** aparece en la tira si hay una referencia superior válida del mismo conjunto. Mide la silueta completa, sin franjas. El personaje debe mirar hacia el borde inferior del dibujo. **Usar arriba** controla si el ajuste de brazos utiliza esa referencia. Puedes desmarcarlo y seguir viendo la comparación.

Cada zona muestra su coincidencia y su error medio en milímetros. Debajo de la imagen se indica cuántos milímetros cubre un píxel del dibujo. Un dibujo de cuerpo entero de 600 píxeles cubre unos 3 mm por píxel. Sirve para las proporciones, mientras que el rostro, las manos y los pies necesitan láminas propias.

Cada paso aceptado mejora la puntuación global en al menos una de las tres vistas verticales y mantiene o mejora las otras dos a la precisión mostrada. Revisa por separado la puntuación superior al simular. Los dibujos de frente y espalda pueden diferir entre sí. El indicador de coincidencia entre referencias ayuda a interpretar ese límite. La forma del rostro y el peinado se conservan. Examina los pliegues de la ropa y la postura de las manos después del ajuste.

## Intelligence

Pulsa **Ctrl+Mayús+I** o abre **Herramientas → IA multivista**. Carga tres imágenes individuales de cuerpo entero o una carpeta con front_ortho.png, side_ortho.png y back_ortho.png. Las referencias deben mostrar la misma figura de frente, de perfil y de espalda.

1. Elige el perfil y la estatura. **Analizar** muestra una propuesta y avisos sin alterar la geometría.
2. Revisa la intensidad y activa **Aproximar brazos con Motion** si quieres un clip de pose y todavía no tienes otro.
3. Pulsa **Ajustar base** para crear o modificar un cuerpo nativo y comparar las vistas. Usa **Ctrl+Z** para deshacer el ajuste. Guarda el .dgen para conservar la malla y las referencias.

El regresor local aprende siete proporciones de ejemplos sintéticos. Funciona sin pesos descargados y sin API. El ajuste inicial modifica los controles anatómicos. El refinamiento posterior trabaja sobre los vértices de la base. La cara, el pelo, las prendas y las texturas se diseñan por separado.

Para trabajar con Codex en una sola ventana, abre `./scripts/deylam-genesis` y usa `./scripts/deylam-genesis-codex`. En el escritorio, las trece herramientas MCP operan en la [escena activa](docs/commands.md#vista-en-vivo-y-repetición), con rutas relativas a la [carpeta de proyectos](docs/commands.md#carpeta-de-proyectos). Cada edición se puede deshacer. Usa `genesis_view` para encuadrar y `genesis_capture` para revisar el visor sin guardar capturas. Consulta los [comandos y la configuración de MCP](docs/commands.md#servidor-mcp-local).

## Movimiento

1. Abre un personaje nativo o créalo en **Vestimenta**. Pulsa **M** en el visor y pulsa **Nueva**.
2. Pulsa **Espacio** en el visor para reproducir o pausar. Arrastra la línea de tiempo para revisar un fotograma.
3. Activa **Mostrar esqueleto** y haz clic en una articulación. También puedes seleccionarla en la lista de **Claves**. Introduce los giros locales X, Y y Z en grados y pulsa **Guardar clave**. Añade otra en un fotograma distinto para ver la interpolación en bucle.
4. Ajusta el viento y la amortiguación del cabello y del faldón en **Física**. **Esc** vuelve a la geometría de trabajo y conserva el clip. Pulsa **M** para recuperarlo.
5. Guarda el .dgen para seguir editando. **Exportar GLB animado** incluye las piezas visibles con el detalle activo, 83 huesos editables, diez auxiliares de volumen y hasta veinte de torsión, escápulas y músculos según los ajustes y el ciclo completo con movimiento secundario a 30 fps. **Archivo → Exportar escena** conserva la geometría estática.

**Carrera** genera seis pasos en dos segundos con claves para el torso, las piernas, los brazos y los dedos. El personaje corre en el sitio para que el juego controle la velocidad de avance. Revisa el apoyo y el impulso de los pies de perfil a 0,25×.

**Nueva** inicia otro clip desde la pose base y admite deshacer. Si el actual tiene cambios sin guardar, Genesis pregunta antes. Guárdalo con otro nombre para conservar variantes. El esqueleto se adapta a las proporciones de los cuerpos nativos. Las mallas importadas siguen siendo estáticas. La marcha es en el sitio y los resortes de cabello y ropa no resuelven colisiones. Revisa cruces en poses extremas. El GLB utiliza materiales PBR aproximados y conserva el movimiento de los resortes en las pistas de animación.

## Luz y material

El sombreado anime se llama Celestial en los comandos. Pulsa **C** en el visor y elige **Estudio**, **Ocaso** o **Luna**. Usa **Retrato** para encuadrar la cabeza y los hombros de un personaje nativo. **Cuerpo entero** también funciona con mallas importadas.

- **Luz** controla la dirección de la fuente respecto a la cámara, la transición entre bandas y el color de la sombra.
- **Estilo** regula el contraluz, los reflejos, el trazo y el fondo. Oculta guías y referencias para capturar una presentación limpia.
- **Material** permite editar el acabado, color, brillo, emisión y contorno de la pieza seleccionada. **Restaurar material** vuelve a los valores automáticos. Cada arrastre se deshace en un paso.

Desmarca **Sombreado anime** para comparar con el original. **Esc** cierra el panel y conserva el aspecto. Escultura, topología, anatomía, edición de vértices y vista de alambre conservan sus modos técnicos.

En **Material → Estilo**, **Pliegues de tela** dibuja pliegues y una sombra plana sobre las prendas, y **Sombra de tela** elige su color. Las costuras doradas de Aurora se trazan sobre la tela con un grosor mínimo de un píxel. Estos efectos pertenecen al visor y no se incluyen en GLB ni OBJ.

El archivo .dgen guarda los ajustes en celestial.json. Los proyectos anteriores usan el sombreado original hasta activarlo. La luz por bandas se calcula a partir de las normales y no proyecta sombras entre mallas. Para conservar el aspecto del visor usa **Archivo → Capturar PNG**. Las exportaciones GLB incluyen materiales estáticos aproximados. Replicar las bandas y la tinta en Unity requiere un shader equivalente.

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
7. Guarda el personaje editable en .dgen. **Exportar traje…** guarda solo ropa y accesorios en GLB u OBJ. **Exportar escena** incluye al personaje completo. Ambas opciones incluyen las piezas ocultas en el árbol. Para excluir un accesorio del archivo, desactívalo en **Piezas**.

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

## Cabello

Pulsa **H** con el foco en el visor o elige **Cabello**. Puedes empezar en una escena vacía con un cuerpo y un rostro nativos, o abrir una base editable de Anatomy o Identity. Elige **Corto**, **Melena** o **Largo** y pulsa **Crear cabello**. **Reemplazar** sustituye el peinado y sus ajustes. Ctrl + Z recupera el anterior.

1. Ajusta el color, la longitud, el volumen y la ondulación del conjunto. Usa **Frente**, **Perfil**, **Nuca** y **¾** para encuadrar el cabello completo.
2. Selecciona un mechón visible con clic o elígelo en la lista. **Ver guía** muestra la curva activa, incluso en las zonas ocultas por otras piezas. El punto ámbar indica la raíz.
3. Arrastra un punto en el plano de la vista. Para ajustar la profundidad, cambia al perfil y arrastra otra vez. Esc cancela el arrastre y Ctrl + Z deshace un gesto completo. El botón central permite girar el modelo.
4. Ajusta el ancho, giro y tono de ese mechón. **+ Guía** añade un mechón frontal editable. **Duplicar** lo copia con desplazamiento y **Reflejar** crea una copia independiente al otro lado de la cabeza. **Quitar** retira solo el mechón elegido.
5. Guarda en .dgen para conservar las guías. Puedes alternar entre **A**, **I** y **H** para ajustar cuerpo, expresión y peinado. Los cambios de estatura o proporción de cabeza adaptan las curvas al nuevo tamaño.

Cada mechón es una malla cerrada con sección aplanada que se afina hacia la punta. Las guías no simulan gravedad ni colisiones. Revisa posibles cruces con orejas, hombros y otras capas tras cambiar el peinado. El brillo es una previsualización de Vulkan. **Exportar escena** guarda las mallas estáticas y sus colores en GLB u OBJ. Conserva una copia del .dgen antes de esculpir, editar directamente la malla o volver a vincular la base, ya que estas operaciones pueden desactivar los controles paramétricos.

## Rostro

Pulsa **I** con el foco en el visor o elige **Rostro**. En una escena vacía, elige **Masculino** o **Femenino**. En un personaje nuevo o en una base sin rostro, pulsa **Crear rostro**. También puedes abrir una base nativa de 0.4.0 con el vínculo intacto. Los modelos importados y las bases personalizadas carecen de la distribución de vértices que usa esta herramienta.

1. Usa **Retrato**, **¾** y **Cuerpo** para revisar el frente, el volumen y las proporciones generales.
2. Elige los colores de piel, iris y trazo. En **Rostro** ajusta la mandíbula, la nariz, el tamaño de la boca y la punta de las orejas. En **Ojos** cambia las dimensiones, separación, inclinación y tamaño del iris.
3. En **Expresión**, elige una de las seis poses y modifica mirada, parpadeo, cejas, sonrisa y apertura de boca. **Neutral** conserva la dirección de la mirada, las proporciones y los colores. **Restablecer rostro** recupera todos los valores faciales del perfil.
4. Pulsa **A** para ajustar la anatomía y **I** para volver al retrato. Cada cambio parte de la base original. Ctrl + Z deshace el último gesto.
5. Para conservar los controles al esculpir, entra en **Cuerpo**, **Manos** o **Pies** antes de pulsar **B**. La escultura directa fuera de este espacio y los cambios de topología pueden bloquear los controles para proteger la geometría. Deshaz el cambio para recuperarlos. Vincular la escena de nuevo crea una base personalizada con el rostro fijo.

La mandíbula, la nariz y el mentón deforman la cabeza. Los ojos y la boca combinan superficies de color ajustadas al rostro. Estas capas tienen bordes abiertos y cambian de topología al parpadear o abrir la boca. Las orejas son piezas cerradas independientes. **Exportar escena** conserva la pose estática en GLB u OBJ. La animación facial, las cavidades de boca y ojos y los controles de rig quedan pendientes.

## Anatomía

Pulsa **A** con el foco en el visor o elige **Anatomía**. Las dos bases nativas funcionan sin archivos externos. Son maniquíes de trabajo en pose A, con dedos individuales y sin rasgos faciales terminados, cabello, ropa ni esqueleto.

| Base | Altura inicial | Proporción de referencia | Malla |
|---|---|---|---|
| Masculina | 180 cm | 8 cabezas | 14.114 vértices, 14.112 cuadriláteros |
| Femenina | 168 cm | 8 cabezas | 14.114 vértices, 14.112 cuadriláteros |

Las dos bases comparten índices de vértices y caras. Para empezar una nueva, pulsa **Masculino** o **Femenino**. Si ya existe una escena, guarda el trabajo que quieras conservar antes de cambiar de proyecto.

1. Ajusta estatura, cabezas y piernas. El porcentaje de piernas representa la distancia del suelo a la entrepierna respecto de la estatura. En las vistas ortográficas frontal, lateral y trasera se dibujan las divisiones de referencia y las cotas del suelo, entrepierna y coronilla. Pulsa F para volver a encuadrar.
2. Modifica hombros, tórax, cintura, cadera, brazos y profundidad. Estos valores controlan la deformación con respecto a la forma inicial. Un ajuste de 100 % conserva la referencia en esa zona. Las medidas de cabezas y entrepierna son guías normalizadas, no mediciones automáticas de la anatomía.
3. Arrastra un deslizador o introduce una cifra y pulsa Enter. Ctrl + Z deshace un gesto completo. **Restablecer proporciones** recupera las posiciones originales de la última vinculación.
4. Guarda en .dgen para seguir ajustando la base en otra sesión. La exportación OBJ o GLB contiene la forma actual como geometría estática.

### Vincular un modelo propio

Usa una escena con un solo personaje vertical en metros, centrado en X, de frente hacia +Z y con Y hacia arriba, preferiblemente en pose A o T. Pulsa **Vincular escena como base**. Introduce las proporciones iniciales del personaje. La herramienta incluye todas las piezas, también las ocultas. Retira del proyecto los objetos que no pertenezcan a la figura antes de vincularla. Los accesorios altos y las poses asimétricas pueden alterar las medidas.

Los cambios se recalculan a partir de los vértices guardados. Si esculpes, cambias las posiciones o transformaciones o añades piezas, Genesis bloquea el vínculo para proteger los cambios. Puedes deshacerlos o vincular el nuevo estado. Si guardas con el vínculo inactivo, se conserva la geometría actual sin los parámetros anteriores. Mantén una copia de la maestra antes de pasar a escultura o retopología.

## Topología

Selecciona una pieza visible y pulsa **T** o **Topología**. El panel cuenta caras y aristas de la pieza activa y estima cuántas caras generará una subdivisión. Los bordes abiertos son normales en un parche sin cerrar. Los conflictos incluyen aristas con más de dos caras o con orientaciones inconsistentes.

### Dibujar una superficie nueva

1. Pulsa **Trazar cuadriláteros** y haz cuatro clics siguiendo el perímetro de una cara sobre el modelo. El cuarto clic crea una pieza vinculada con el sufijo `.Retopo`. El original conserva sus vértices.
2. Continúa sobre la pieza original. Pulsa cerca de un punto verde para compartir una esquina. El ajuste busca en un radio de 10 píxeles y descarta puntos alejados de la superficie pulsada.
3. Clic derecho o Retroceso quitan el último punto pendiente. Esc cancela la cara incompleta. Ctrl + Z deshace una cara confirmada. El trazado se superpone al modelo, por lo que puedes ver también las caras del reverso.
4. **Seleccionar resultado** aísla y encuadra la pieza nueva. Puedes subdividirla y pulsar **Ajustar al origen** para acercar sus vértices a la superficie inicial. Mantén las transformaciones de ambas piezas iguales. Cerca de labios, dedos o pliegues, comprueba que la proyección al punto más próximo haya quedado en el lado esperado.
5. Usa **Volver al origen** para continuar dibujando o **Archivo → Exportar pieza activa** para guardar solo el resultado en OBJ o GLB. El proyecto .dgen conserva el vínculo entre las piezas.

### Operaciones sobre la pieza activa

- **Soldar vértices coincidentes** une coordenadas locales idénticas. Revisa las costuras antes de soldar.
- **Unir triángulos** empareja caras vecinas que forman un cuadrilátero convexo dentro del ángulo máximo. Puede dejar triángulos sueltos. Para definir los bucles de una cara destinada a animación, usa el trazado manual.
- **Catmull–Clark** suaviza y subdivide. **Lineal** mantiene las posiciones de los vértices originales. Los dos métodos agregan un punto por arista y uno por cara. Elige de uno a tres niveles y pulsa **Aplicar subdivisión**. El límite es de 400 000 caras resultantes por pieza.
- Estas operaciones cambian la geometría y los índices, limpian la selección de vértices y se deshacen con Ctrl + Z. Guarda una copia antes de cambiar una malla maestra.

## Esculpir

Elige **Malla → Esfera de escultura** para practicar con 12.642 vértices. En un personaje, selecciona la pieza en Escena y pulsa **Esculpir** o **B** con el foco en el visor. Elige un pincel en el panel derecho. Sitúa el aro sobre la superficie y arrastra con el botón izquierdo. Al soltar se registra una sola acción.

| Pincel | Para qué sirve |
|---|---|
| Volumen | Elevar o hundir una zona siguiendo su normal media |
| Inflar | Expandir o contraer siguiendo la normal de cada vértice |
| Suavizar | Reducir irregularidades promediando posiciones vecinas |
| Aplanar | Acercar la superficie al plano medio del área |
| Pellizcar | Concentrar o separar los vértices alrededor del centro |
| Arrastrar | Mover una zona desde el inicio del trazo en el plano de la cámara |

- **Radio** se mide en píxeles del visor. También se ajusta con las teclas de corchetes. Acércate para trabajar en una zona más pequeña.
- **Intensidad** regula el efecto por impresión. Empieza con 15–30 % para detalles. Con **Simetría X**, el reflejo usa el plano local del objeto.
- Mantén **Shift** al iniciar un trazo para suavizar o **Ctrl** para invertir Volumen, Inflar y Pellizcar. **Alt + clic** selecciona otra pieza. El pincel actúa sobre la pieza activa visible.
- **Esc** cancela el trazo en curso. Sin trazo, sale del modo. **Ctrl + Z** deshace un trazo confirmado.
- La iluminación de arcilla sigue a la cámara. Desactívala para ver los colores de las piezas. No modifica los materiales guardados.
- La escultura utiliza los vértices existentes. Una cara grande sin vértices dentro del aro requiere ampliar el radio o importar una superficie más densa. El suavizado repetido puede reducir el volumen. Trabaja en una copia si deseas conservar la forma base.

Los proyectos de las versiones 0.1.0, 0.2.0 y 0.3.0 se abren directamente. Guardar conserva las posiciones esculpidas. Los pinceles, su radio y el historial solo duran durante la sesión.

## Primera edición

1. Importa OBJ, FBX, GLB o glTF. Selecciona una pieza en Escena o con clic sobre su superficie. F encuadra el conjunto.
2. En Estudio → Referencias elige Frente, Perfil o Espalda y carga una imagen PNG o JPG por vista. Ajusta la opacidad y la escala. Los desplazamientos se expresan en fracciones de la altura de la imagen. Bloquea los ajustes y activa las guías para comparar proporciones.
3. Activa 4 vistas para comparar los tres perfiles con una cámara libre. Usa el botón central para orbitar, Shift y botón central para desplazar y la rueda para acercar. Las cámaras comparten el encuadre.
4. Con el foco en el visor, pulsa **Ctrl+Tab** para editar y Shift + clic para sumar o quitar vértices. La simetría usa el plano X local con tolerancia de 0,0001 unidades. Los puntos naranjas están seleccionados. Los rojos carecen de pareja tras un desplazamiento simétrico. Si seleccionas ambos lados, prevalece el positivo.
5. Pulsa G, R o S y mueve el ratón. Puedes restringir con X, Y o Z. Confirma con clic izquierdo o Enter y cancela con Esc. Usa la pestaña Propiedades para introducir cifras. Ctrl + Z y Ctrl + Shift + Z recorren hasta 40 operaciones.
6. Guarda con Ctrl + S. Exporta con Ctrl + E y revisa la topología desde Herramientas. Los resultados se muestran en Consola.

En el teclado numérico, 1, 3 y 7 muestran frente, lateral y superior. Ctrl + 1 muestra la espalda. 5 alterna proyección y el punto encuadra la selección.

## Datos y límites

El archivo .dgen es un ZIP de formato 1. Contiene manifest.json, scene.json, polígonos en QDataStream Qt 6.0, colores, imágenes y una miniatura cuando Vulkan admite captura. Se escribe con QSaveFile. El historial vive en memoria. El lector limita el contenido descomprimido a 512 MiB y cada entrada a 256 MiB. Abre únicamente archivos de confianza.

La importación conserva superficies estáticas, nombres, grupos de origen y color difuso. Se aplican las transformaciones de los nodos a la geometría. El árbol agrupa las piezas por ruta de origen. Los huesos, animaciones, UV, texturas y expresiones de archivos externos se omiten al importar. Conserva tus originales. OBJ puede generar un archivo MTL junto al modelo. Exportar escena incluye todas las piezas, incluso las ocultas. Exportar pieza activa incluye únicamente la seleccionada.

La vista triangula en abanico para dibujar y seleccionar. Los polígonos cóncavos complejos pueden requerir triangulación previa. Los recuentos editables de polígonos y vértices pueden diferir de los de una importación triangulada con costuras.

Consulta [los comandos](docs/commands.md) y [el plan de versiones](ROADMAP.md).
