# Anatomía y modelado

[Inicio](../../README.md) · [Comandos](../commands.md)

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
4. Guarda en .dgp para seguir ajustando la base en otra sesión. La exportación OBJ o GLB contiene la forma actual como geometría estática.

### Vincular un modelo propio

Usa una escena con un solo personaje vertical en metros, centrado en X, de frente hacia +Z y con Y hacia arriba, preferiblemente en pose A o T. Pulsa **Vincular escena como base**. Introduce las proporciones iniciales del personaje. La herramienta incluye todas las piezas, también las ocultas. Retira del proyecto los objetos que no pertenezcan a la figura antes de vincularla. Los accesorios altos y las poses asimétricas pueden alterar las medidas.

Los cambios se recalculan a partir de los vértices guardados. Si esculpes, cambias las posiciones o transformaciones o añades piezas, Genesis bloquea el vínculo para proteger los cambios. Puedes deshacerlos o vincular el nuevo estado. Si guardas con el vínculo inactivo, se conserva la geometría actual sin los parámetros anteriores. Mantén una copia de la maestra antes de pasar a escultura o retopología.

## Anatomía volumétrica

En **Torso** o **Cabeza y cuello**, pulsa **Acercar cuello** y selecciona **Base del cuello**. El **Mapa de curvatura** muestra salientes en naranja y depresiones en azul. Desactívalo para revisar las sombras en modo sólido.

1. Abre **Anatomía volumétrica…** en Torso o **Estructura mandibular…** en Cabeza y cuello y elige **Garganta · fusión con el pecho**. Para otra zona, selecciónala previamente en el panel y usa la segunda opción de suavizado.
2. Pulsa **Simular**. Desplaza el corte horizontal en milímetros para comparar el perfil anterior en naranja y el propuesto en turquesa. Usa **Ver antes** y **Ver después** para alternar la superficie en el visor.
3. Revisa la irregularidad, el volumen añadido y la deriva del suavizado. En cuello y base del cuello se comprueban seis poses. **Cerrar** descarta la propuesta. **Aplicar** registra un cambio que puedes deshacer con **Ctrl+Z**.

La corrección se guarda en el nivel seleccionado. Empieza en Base para modificar la malla de animación y revisa los detalles finos después. El pincel **Volumen SDF** también permite añadir volumen local con simetría y retirarlo con **Invertir**.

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

## Pelvis, glúteos y piernas

En **Cuerpo → Encuadres por zona**, pulsa **Pelvis** para revisar la unión con el abdomen y los muslos o **Piernas** para ver hasta los pies. Gira a tres cuartos, abre **Probar poses** y elige **Paso izquierdo**, **Paso derecho**, **Elevar rodilla izquierda**, **Elevar rodilla derecha** o **Sentadilla**. Elige **Sin prueba de piernas** para volver al clip o al reposo. Las pruebas son temporales y alternan con las de brazos.

En **Pulido anatómico**, selecciona **Pelvis** para suavizar franjas en la cadera, **Glúteos** para separar los volúmenes posteriores o **Muslos**, **Rodillas** y **Pantorrillas** para definir cada tramo. Empieza con **Simular** y revisa el perfil y la espalda antes de aplicar. Cada zona limita también los pinceles. Los proyectos existentes conservan la geometría en reposo hasta que apliques cambios. La nueva distribución de pesos se usa al posar el cuerpo y al exportar la animación.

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

## Pulgares y gestos

Abre **Manos** y selecciona **Oposición del pulgar** o **Pinza pulgar–índice**. Pulsa **Revisar cruces** en la pinza para estimar la separación entre las yemas en milímetros. Estas pruebas son temporales.

En **Rig** puedes seguir la cadena del pulgar desde la base de la palma (CMC) hasta el nudillo (MCP), la articulación interfalángica (IP) y la yema. Los puntos de las yemas siguen a la última falange. Los primeros 51 huesos conservan sus nombres e índices. Los clips anteriores se abren con los nuevos pivotes y pesos, por lo que puede cambiar el recorrido del pulgar.

Para animar, elige un fotograma del clip en **Rig** o **Animación** y abre la pestaña **Manos** del panel. Selecciona una mano o ambas, el gesto y su intensidad. **Guardar gesto en este fotograma** reemplaza las claves de los cinco dedos de cada mano elegida en ese instante. Las claves de muñeca y de otros fotogramas se conservan. Usa **Ctrl+Z** para deshacer la operación completa.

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

## Pulido anatómico

En **Cuerpo → Pulido anatómico**, selecciona una zona. **Diagnosticar superficie** calcula el relieve local en reposo. Activa **Relieve** para ver las protuberancias en naranja y las concavidades en azul. Un pliegue intencional también puede aparecer coloreado. Las flechas permiten revisar el contorno en ocho ángulos.

- Para limpiar una zona, deja **Definición** en cero. Ajusta **Suavizar** y **Pasadas**. La compensación de volumen se limita a la zona seleccionada.
- Para definir el cuerpo, prueba una intensidad muscular de 15 a 25 %. La intensidad se suma en cada aplicación. **Simular** evalúa la propuesta y **Aplicar** la registra si supera la protección. **Ctrl+Z** revierte una operación. La selección de zona se aplica también a los pinceles al pulsar **B**.
- **Base vinculada** modifica el personaje y mantiene el rig. Los niveles **Detalle 1** y **Detalle 2** subdividen la base con Catmull-Clark y guardan desplazamientos independientes. Puedes volver a un nivel inferior y recuperar el detalle al subir. **Borrar nivel** quita solo los desplazamientos del nivel activo.
- El nivel elegido en **Cuerpo**, **Manos** o **Pies** se muestra en todos los espacios del personaje y se aplica al exportar el cuerpo estático o el GLB animado. La edición de vértices y las herramientas de topología siguen usando la base vinculada. Vuelve a Base para ajustar la silueta con IA multivista.

El [flujo MCP de revisión](../commands.md#pulido-anatómico) permite obtener las capturas de antes y después sin guardar archivos ni mover la cámara de trabajo.

## Topología

Selecciona una pieza visible y pulsa **T** o **Topología**. El panel cuenta caras y aristas de la pieza activa y estima cuántas caras generará una subdivisión. Los bordes abiertos son normales en un parche sin cerrar. Los conflictos incluyen aristas con más de dos caras o con orientaciones inconsistentes.

### Dibujar una superficie nueva

1. Pulsa **Trazar cuadriláteros** y haz cuatro clics siguiendo el perímetro de una cara sobre el modelo. El cuarto clic crea una pieza vinculada con el sufijo `.Retopo`. El original conserva sus vértices.
2. Continúa sobre la pieza original. Pulsa cerca de un punto verde para compartir una esquina. El ajuste busca en un radio de 10 píxeles y descarta puntos alejados de la superficie pulsada.
3. Clic derecho o Retroceso quitan el último punto pendiente. Esc cancela la cara incompleta. Ctrl + Z deshace una cara confirmada. El trazado se superpone al modelo, por lo que puedes ver también las caras del reverso.
4. **Seleccionar resultado** aísla y encuadra la pieza nueva. Puedes subdividirla y pulsar **Ajustar al origen** para acercar sus vértices a la superficie inicial. Mantén las transformaciones de ambas piezas iguales. Cerca de labios, dedos o pliegues, comprueba que la proyección al punto más próximo haya quedado en el lado esperado.
5. Usa **Volver al origen** para continuar dibujando o **Archivo → Exportar pieza activa** para guardar solo el resultado en OBJ o GLB. El proyecto .dgp conserva el vínculo entre las piezas.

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
