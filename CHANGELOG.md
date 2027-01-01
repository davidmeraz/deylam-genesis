# Historial

## 0.84.0 · Animaciones a la vista

- Las animaciones del proyecto se muestran como tarjetas con el personaje, que se mueven al pasar el puntero. Sustituyen a la lista desplegable.
- La línea de tiempo añade una tira con las poses del clip, una pista por zona del cuerpo, segundos, acercamiento y desplazamiento. Las claves seguidas se unen con una línea.
- Los botones de reproducción usan iconos e incluyen ir al principio y al final.
- **Nueva** empieza desde la pose base. Al cambiar de animación con cambios sin guardar, Genesis pregunta antes.

## 0.83.0 · Descripción automática

- **Completar con IA** convierte una frase en la descripción del personaje: rostro, cabello, vestimenta y lo que no puede cambiar. **Otra propuesta con IA** la cambia.
- Lo que escribe o corrige la persona no se reemplaza, y cada propuesta se puede deshacer en su campo.

## 0.82.0 · Prendas por separado

- La mesa de referencias añade **Prendas**: ropa, capa, cinturón con accesorios y botas, diez vistas que se piden solo para las prendas marcadas. El botón principal empieza por la página abierta.
- **Vestimenta** tiene su panel de referencias, con el conjunto y cada prenda. El dibujo ya no se mezcla siempre con el modelo: **Superponer** lo activa y regula su opacidad.
- Las referencias se muestran sin fondo en la mesa, los paneles y el visor, también las que ya estaban en un proyecto. Los archivos originales no cambian.
- **Rostro**, **Expresión**, **Cabello** y **Vestimenta** muestran la figura a todo el tamaño del panel.

## 0.81.0 · Rostro propio

- Las bases se muestran y se usan sin rostro. Cada personaje nuevo empieza con la cabeza lisa y crea el suyo, y el archivo de la base no cambia. El armado añade **Sin rostro** y **Rostro inicial**.
- La mesa de referencias suma la vista desde arriba, cuatro vistas del rostro sin cabello y cinco expresiones, en dos páginas y por rondas. Las mesas anteriores conservan sus dibujos.
- **Expresión** tiene su propio panel de referencias, que sigue la expresión elegida. **Rostro** añade la vista desde arriba.
- **Quitar el rostro** y el comando `identity.clear` devuelven la cabeza lisa.
- **Crear rostro** conserva el color de piel del cuerpo y sigue la forma de una cabeza esculpida. Las orejas redondas se apoyan en ella en lugar de flotar.
- Un botón bloqueado se ve apagado en todas las ventanas.

## 0.80.0 · Editor despejado

- Quita la barra de herramientas de la izquierda y los botones de tema, deshacer, rehacer y guardar. Sus acciones siguen en el menú **Genesis** y con sus atajos. El tema se cambia en **Genesis → Ventana**.
- La barra de estado muestra **Sin guardar** mientras haya cambios pendientes.
- Las propiedades de **Rostro** y **Cabello** se ordenan en secciones que se pliegan y recuerdan su estado. **Expresión** muestra solo sus controles.
- Unifica pestañas, secciones, deslizadores y campos en todos los paneles. Un control bloqueado se ve apagado y **Cráneo** indica cuándo sigue la malla.
- **Vestimenta** abandona el violeta y usa el dorado del resto de la interfaz.
- Añade un orientador en la esquina del visor. Sus bolas cambian la vista y al arrastrarlo gira la cámara. A la izquierda del visor están Encuadrar, Cuatro vistas, Perspectiva, Modo de visualización, Líneas y Comparar.
- Quita la segunda barra superior. Los espacios de cada etapa y las herramientas de Objetos pasan a la barra principal, y el visor gana altura.
- **Cuerpo** aparece solo en bases y escenas nuevas. En un personaje se abre desde **Genesis → Espacios**.
- Las capturas y miniaturas no incluyen los controles del visor.

## 0.79.0 · Inicio ordenado y vistas a la vez

- La mesa de referencias dibuja al mismo tiempo todas las vistas de un pedido. Cada una tiene su círculo de carga y la barra reúne el avance de todas.
- Si OpenAI pide esperar por exceso de imágenes, repite solo las que faltan. Un error en una vista ya no detiene las demás.
- Un personaje terminado muestra y abre su escena vestida más reciente. Las tarjetas de personajes y bases ya no tienen selector; las demás versiones siguen en su carpeta.
- Mientras un personaje no tiene ropa, su tarjeta muestra el dibujo de frente de su mesa de referencias.
- Una base muestra y abre su escena principal.
- Añade **Eliminar…** al menú de un personaje. Pide confirmación y envía su carpeta a la papelera.

## 0.78.0 · Del ejemplo al personaje

- **Nuevo personaje** y **Nueva base** transcurren dentro de **Inicio**. El editor se abre al terminar el armado.
- La mesa de referencias empieza por una descripción de rostro, cabello y vestimenta, y un ejemplo sobre el cuerpo base que se corrige con palabras. Conserva todos los ejemplos.
- **Me gusta** aprueba el ejemplo y dibuja los dos frentes. Las otras seis vistas se piden después de revisarlos.
- Marca las vistas que se dibujaron con otro ejemplo.
- Una barra acompaña cada dibujo con el tiempo transcurrido. Desde la segunda imagen, el avance se estima con lo que tardó la anterior.
- Las imágenes del modelo para la mesa y el armado ya no dependen del visor.

## 0.77.0 · Pestañas de Inicio

- Separa **Inicio** en tres pestañas, **Personajes**, **Bases** y **Objetos**, cada una con sus acciones y el menú de sus tarjetas. Toma el diseño de Deylam Hub.
- Cada tarjeta tiene su portada, un selector de escena y el botón que entra. La portada muestra la escena elegida.
- Los objetos se reparten por carpetas, y **Importar modelo…** crea un proyecto a partir de un OBJ, FBX o GLB.

## 0.76.0 · Bases

- Rediseña **Inicio**: el proyecto elegido en grande con sus pasos, y debajo **Personajes**, **Bases** y **Objetos**.
- Añade **Archivo · Nueva base…**: parte de un cuerpo de fábrica o de uno propio, con su escultura, y ajusta estatura, cabezas y proporciones con vista en vivo. Incluye los tipos esbelto, atlético, robusto y estilizado.
- Cambia el nombre, duplica y abre la carpeta de un proyecto desde **Más** o con el botón derecho. **Usar como base** pasa un personaje a **Bases**.
- Las fotos de los proyectos muestran la figura completa con el mismo encuadre y se dibujan en segundo plano.

## 0.75.0 · Inicio

- Añade **Archivo · Inicio** (`Ctrl+Shift+H`), que aparece solo al abrir Genesis sin un proyecto. El editor se abre con la elección. Muestra los proyectos con su imagen, sus escenas y el paso en que quedó cada personaje.
- **Nuevo personaje** sigue cuatro pasos: base, referencias, armado y modelado. Cada uno se guarda antes del siguiente y se puede retomar otro día.
- Añade **Herramientas · Armar con piezas y colores** para vestir al personaje abierto con la biblioteca y tomar los colores de sus dibujos.
- El diseño con imágenes de la ventana anterior pasa a la mesa de referencias, junto con **Idea al azar**.
- Corrige la vista previa de otro personaje cuando el abierto tiene detalle esculpido: mostraba el abierto.

## 0.74.0 · Mesa de referencias

- Añade **Herramientas · Mesa de referencias** (`Ctrl+Shift+G`): una imagen de origen, ocho vistas de cabeza y cuerpo sobre las alturas del modelo, y su lugar detrás de él.
- Corrige una vista con recuadros numerados sobre el dibujo y conserva todas las versiones.
- Dibuja primero los frentes y después el resto. El botón indica cuántas imágenes pide.
- Guarda la mesa junto al proyecto para continuar otro día.
- La ventana anterior sigue en **Herramientas · Referencia suelta o lámina 2 × 2** y admite el perfil derecho del cuerpo y del cabello.

## 0.73.0 · Nuevo personaje

- Añade **Archivo · Nuevo personaje…** (`Ctrl+Shift+N`): elige cuerpo base, rostro, cabello, ropa, colores y animación, con vista previa en el visor, y crea el proyecto en su propia carpeta.
- Diseña al personaje con imágenes de OpenAI en la misma ventana. El modelo armado puede ir como guía y un diseño se puede retocar. **Idea al azar** compone una descripción sin usar la API.
- Toma los colores de piel, cabello, iris y ropa con un clic sobre la imagen.
- Añade `character.create` en la consola.

## 0.72.0 · Biblioteca de piezas

- Añade **Herramientas · Biblioteca de piezas** (`Ctrl+Shift+B`) para guardar el rostro, el cabello, la ropa, los colores o la animación de un personaje y aplicarlos a otro, cada uno por separado.
- Cada pieza guarda sus controles, no sus mallas. El cuerpo que la recibe vuelve a cortar la ropa y a fijar el cabello, y conserva sus proporciones. Aplicar una pieza se puede deshacer.
- Añade `piece.save` y `piece.apply` en la consola y `genesis_piece` en MCP.
- Las pruebas de GitHub reutilizan la compilación anterior.

## 0.71.0 · Trabajo protegido

- Guarda los proyectos con láminas sin volver a codificarlas. Elfo Base pasa de 7 segundos a menos de medio. El formato no cambia.
- Escribe copias de recuperación cada dos minutos mientras haya cambios sin guardar y las ofrece tras un cierre inesperado.
- Exporta todas las animaciones guardadas en un solo GLB, con un esqueleto común, desde el editor, la consola y MCP.
- El GLB animado conserva la transparencia y el metal pulido, como el estático.
- Corrige un aviso falso de archivo en uso al guardar un proyecto nuevo.
- Los proyectos viven en `Genesis Projects`, dentro de la carpeta de documentos. `GENESIS_PROJECTS` permite elegir otra.
- Divide la ventana principal por responsabilidad y añade avisos del compilador, el preset `sanitize` y pruebas en GitHub.

## 0.70.0 · Capa

- Añade la pieza **Capa** en Vestimenta, disponible en todos los conjuntos. Nace bajo la capucha caída, con forro, banda y ribetes, y ocupa el lugar del faldón.
- Añade la pestaña **Capa** con la forma del bajo (recto, en punta o dos colas), **Largo** y **Vuelo**.
- Simula la capa con 65 puntos que chocan con el torso, los brazos y las piernas. El aire la levanta al correr y el movimiento cierra en cada ciclo. Las tiras de la faja conservan su propia física.
- Los proyectos anteriores conservan su traje.

## 0.69.0 · Faldón en paneles

- Corta el faldón del **Manto encapuchado** en cinco paneles independientes: dos delanteros, dos laterales y uno trasero. Cada uno tiene sus propios puntos en la simulación, choca con las piernas y conserva su lugar sobre el panel vecino, por lo que los pliegues ya no se abren al correr.
- Añade la pestaña **Faldón** en Vestimenta, con la forma de la espalda (en V, recta o dos colas), **Puntas**, **Abertura**, **Escalones** y **Ribete**. Los paneles también están disponibles en Aurora.
- Añade **Capucha hacia atrás**. La tela descansa sobre la espalda con el forro a la vista, y el cabello recupera su forma y su movimiento.
- Los faldones en paneles usan 85 puntos de simulación y dejan 14 cadenas para el cabello. Los demás conjuntos conservan 24.
- Los proyectos anteriores conservan su faldón y su capucha.

## 0.68.0 · Manto encapuchado

- Añade el conjunto **Manto encapuchado**: túnica cruzada con broche, camisa oscura, fajín con hebilla hexagonal, faldón en paneles escalonados, brazales y rodilleras en punta y botas con tacón.
- Añade la pieza **Capucha** en Vestimenta, disponible en todos los conjuntos. Tiene forro, banda y ribetes, gira con la cabeza y apoya su caída en los hombros.
- Recoge el cabello bajo la capucha sin modificar el peinado. Al retirarla recupera su forma.
- Dibuja en el shader los pliegues de la capucha y del fajín, y las costuras quebradas de la túnica y del faldón.
- Los proyectos anteriores conservan su traje.

## 0.67.0 · Telas dibujadas

- Dibuja pliegues y una sombra plana de borde nítido sobre las prendas de tela. **Pliegues de tela** regula la intensidad y **Sombra de tela** el color. El rostro conserva su sombreado.
- Traza las costuras doradas de Aurora en el shader, con un grosor mínimo de un píxel. El visor usa cuatro muestras por píxel cuando el dispositivo lo permite, y las líneas finas dejan de verse punteadas.
- Añade **Entalle** en Vestimenta, que corta la ropa sobre un maniquí más delgado sin modificar el cuerpo. Aurora empieza en 70. Los proyectos anteriores conservan su corte.
- Remata en punta las dos esquinas largas del faldón de Aurora.
- Omite la piel cubierta al exportar una escena estática con entalle, para que no atraviese la ropa.

## 0.66.0 · Brazos, piernas, telas y objetos

- Añade los espacios **Brazos** y **Piernas**, con la lámina junto al modelo desde el mismo ángulo, el error en milímetros y pruebas con la articulación doblada.
- Pliega codos, rodillas, caderas y hombros sin huecos redondeados, con pruebas de calidad por articulación.
- Guarda varios clips con nombre en un mismo proyecto.
- Incorpora el peinado `vivo` y cadenas de pelo con movimiento propio.
- Simula el faldón y las tiras de Aurora. Las prendas siguen los pesos de la piel que cubren.
- Añade pociones, báculos y materiales de vidrio, elixir, gema y aura en **Objetos**.
- Renueva el tema, los iconos, el menú radial y el panel de comparación.
- Comprueba el tamaño del proyecto al guardar y al abrir. `scripts/run-tests` ejecuta las pruebas sin mostrar sus ventanas.

## 0.65.0 · Ajuste regional del atlas

- Añade simulación y ajuste de ancho y profundidad en 11 regiones con las láminas guardadas. El editor y la consola usan el mismo comando `atlas.fitRegion`.
- Compara 17 secciones por zona y verifica los cuadros del clip activo antes de modificar la malla.

## 0.64.0 · Validación en movimiento

- Revisa el clip activo, la marcha y la carrera con informes por cuadro y por región. Permite ordenar y guardar las mediciones sin alterar la animación activa.
- Evita que las referencias generales oculten el movimiento al crear la base.

## 0.55.0 a 0.63.0 · Construcción anatómica

- 0.55.0 integra 31 láminas y un explorador de vistas locales.
- 0.56.0 registra las cuatro vistas de cuerpo y mide secciones en centímetros.
- 0.57.0 incorpora ocho marcadores de altura ajustables.
- 0.58.0 proyecta una guía de 19 articulaciones en pose T.
- 0.59.0 estima diez volúmenes del tronco y las extremidades.
- 0.60.0 genera una base nativa y compara sus cuatro proyecciones.
- 0.61.0 ajusta los anillos de flexión de codos y rodillas.
- 0.62.0 audita pesos y compara la variación de volumen en tres poses.
- 0.63.0 selecciona correctores por región y verifica la combinación en el clip.

## 0.54.1 · Clave de OpenAI en el llavero

- Añade los botones **Guardar en llavero**, **Reemplazar** y **Olvidar** a Generar referencias. La clave se comparte entre los proyectos del usuario en el equipo y permanece fuera del archivo de escena.
- Conserva el campo temporal y la variable de entorno. El acceso al llavero del escritorio mediante libsecret es opcional.

## 0.54.0 · Referencias con Sunburst

- Genera referencias con GPT-Image-2.6 Sunburst desde el editor con texto y hasta dos guías. La generación es opcional y requiere una clave de API propia.
- Guarda cada propuesta en un PNG independiente y permite reutilizarla como guía del personaje.
- Previsualiza láminas locales y generadas, ajusta ambos cortes y revisa cada cuadrante antes de aplicar las cuatro vistas en un único paso de historial.
- Admite perfiles individuales en Rostro y Cabello. Conserva el formato de los proyectos y el resto de las referencias.

## 0.53.0 · Flexión de rodillas y codos

- Concentra la flexión alrededor de la rodilla y el codo al combinar conservación de volumen y correctores por pose. Ajusta el deslizamiento de la piel en las caderas y la transición entre la espinilla y el pie adaptativo.
- Añade la desviación transversal de la piel en **Revisar animación** y en `motion.quality`. Identifica el segmento y el instante de máxima desviación.
- Las escenas existentes conservan el formato, los pivotes y las claves. La nueva distribución de pesos se calcula al evaluar la malla.

## 0.52.2 · Carrera estable

- Añade **Carrera estable** al selector de Animación y `stable` a `motion.create` para el clip `run`. Calcula las claves sobre las proporciones del personaje y usa el esqueleto ajustado a la malla para reproducir la zancada.
- Activa la fijación de pies, la inercia, la conservación de volumen y los correctores por pose en esta variante. Los clips existentes y la opción **Carrera** conservan su comportamiento.

## 0.52.1 · Articulación de la rodilla

- Añade los cóndilos, la tróclea y la meseta tibial al visor anatómico para dar continuidad al fémur y la tibia en ambas rodillas.
- Separa la posición de la guía de la rótula del desplazamiento muscular de la piel. Con **Conservar volumen** activo, la rótula sigue la mitad de la flexión. Los pivotes, las claves y los pesos de la animación se conservan.

## 0.52.0 · Despegue y ajuste de falanges

- Ajusta el grosor de los extremos de las falanges a la piel esculpida. El visor conserva los pivotes manuales y el grosor de referencia cuando el pie no admite el ajuste.
- Añade **Dedos del pie** a los correctores por pose. Calcula una forma por pie al vincular la piel al rig y regula su intensidad durante la extensión de los dedos.
- Refuerza la influencia del hueso auxiliar en el pliegue de los tobillos con ajuste adaptativo y conservación de volumen. Reduce la compresión durante el vuelo también en reproductores GLB con deformación lineal.
- Guarda `toeShape` en el clip y exporta las dos formas con sus normales y pesos animados a GLB. El valor inicial de las escenas anteriores es cero.

## 0.51.0 · Pies adaptativos

- Adapta por separado las 14 falanges de cada pie a las secciones de los dedos esculpidos. Limita la influencia de los dedos vecinos más allá de la comisura y conserva las claves y los ajustes manuales.
- Añade un corte transversal en el visor anatómico, avisos de pivotes fuera de la piel y alturas del talón, antepié y dedos durante la reproducción.
- Permite evaluar la pose de reposo, cuadros y poses intermedias con `motion.footRig` y `genesis_foot_rig`. El visor y la exportación GLB usan el mismo ajuste de pivotes y pesos.

## 0.50.0 · Revisión de animación

- Revisa cada cuadro y sus poses intermedias. El informe mide el apoyo de los mismos puntos de la planta, los giros, la aceleración de la pelvis y la longitud de los huesos.
- Suaviza la trayectoria entre cuadros al combinar inercia y fijación de pies. La rodilla absorbe el aterrizaje y el GLB incluye las poses intermedias.
- Unifica los pesos del omóplato compartidos por el tórax y la clavícula. Evita referencias duplicadas a un mismo hueso al exportar.
- Añade correctores de flexión para ambas caderas y amplía el mapa de deformación a esa región. Permite revisar todas las caras de las seis zonas, probar un ajuste de carrera y guardar un informe JSON.

## 0.49.0 · Movimiento anime

- La carrera gana impulso en la pierna libre, separación de los brazos e inclinación del torso. Los ajustes se aplican antes de resolver las restricciones.
- Los controles permiten graduar la anticipación del tórax y el retraso de antebrazos y manos. El valor cero recupera la interpretación original.

## 0.48.0 · Transiciones y mezcla

- Combina un clip base con una toma de otro proyecto o una animación incluida. La segunda capa queda guardada sin enlace externo.
- Elige una zona, desplaza la fase y selecciona mezcla constante, intervención temporal o transición. La línea de tiempo dibuja la influencia.

## 0.47.0 · Captura de movimiento BVH

- El lector BVH respeta el orden de canales y adapta los ejes de brazos y piernas al cuerpo. La toma se guarda en el proyecto.
- La pista de desplazamiento puede reproducirse sobre el sitio o en el espacio. El exportador finaliza en el último fotograma de la toma.

## 0.46.0 · Movimiento secundario

- El cabello reacciona a la cabeza y el faldón a la pelvis después de resolver los apoyos. El cálculo periódico permite saltar a cualquier cuadro.
- Se pueden graduar las dos influencias, la rigidez y el amortiguamiento. Se conservan las pistas de giro y la física anterior.

## 0.45.0 · Peso e inercia corporal

- La pelvis conserva el arco de la zancada mientras suaviza cambios bruscos de velocidad al despegar.
- El apoyo dirige el desplazamiento lateral. El cuello y la cabeza estabilizan la mirada. Los tres controles son independientes y reversibles.

## 0.44.0 · Curvas de animación

- El editor de curvas muestra los tres ejes del hueso activo. Permite arrastrar claves y ajustar las pendientes de entrada y salida.
- Las tangentes por eje se guardan, copian y trasladan con la clave. Los clips con tangentes usan cuatro muestras por fotograma en GLB.

## 0.43.0 · Correctores por pose

- Seis formas correctivas reaccionan al descenso de los hombros y la flexión de codos y rodillas. Cada zona tiene intensidad propia.
- Los desplazamientos se evalúan en reposo antes de deformar la piel y se exportan como objetivos de morph animados en GLB.

## 0.42.0 · Cuaterniones duales

- Mezcla dual conserva el radio de los miembros durante la torsión. El porcentaje se guarda con el clip.
- Las comparaciones, apoyos y mediciones comparten la deformación del visor. La exportación GLB estándar conserva el skinning lineal.

## 0.41.0 · Apoyos y desplazamiento

- La carrera y la caminata permiten fijar los apoyos con IK y exportar la distancia recorrida en el canal de la pelvis.
- El visor dibuja el recorrido y señala el deslizamiento medido entre cuadros sobre la planta.

## 0.40.0 · Deformación anatómica dinámica

- La carrera con contacto de suelo mantiene la trayectoria del centro de masa durante el vuelo al cambiar de pie.
- Los codos y las rótulas responden al ángulo de flexión. El giro de tobillos y dedos se distribuye durante el impulso y respeta las pistas manuales de las falanges.
- **Mapa de deformación** muestra una tabla por zona durante la reproducción. La consola permite consultar un cuadro con `motion.strain`.
- El GLB con respuesta muscular incluye 113 matrices. Se conservan los 83 huesos editables y las claves de proyectos anteriores.

## 0.39.0 · Piel guiada por el esqueleto

- **Conservar volumen** incorpora soportes en ambos tobillos, mantiene el talón ligado al pie y distribuye la flexión de los dedos desde el antepié.
- La piel de codos y rodillas sigue el giro intermedio. Se suaviza la transición hacia la pelvis, la axila y la base del cuello.
- El visor y el GLB usan los mismos pesos. Se mantienen los 83 huesos editables y las claves guardadas.

## 0.38.0 · Adaptación del esqueleto

- Ajuste automático de pivotes a las proporciones y la superficie de los cuerpos nativos.
- Corrección del apoyo entre fotogramas y muestreo de la raíz a 120 Hz en GLB cuando el contacto está activo.

## 0.37.0 · Equilibrio y apoyo

- Contacto de las plantas, vuelo de la carrera y equilibrio lateral con control de pelvis.

## 0.36.0 · Deformación muscular

- Respuesta graduable de bíceps, muslos, rótulas y arco de la palma según la flexión.

## 0.35.0 · Escápulas y torsión

- Rotación escapular y reparto progresivo del giro de brazos y piernas en el visor y en GLB.

## 0.34.0 · Límites articulares

- Prueba de flexión, límites de giro y pivotes simétricos en milímetros.

## 0.33.0 · Esqueleto anatómico

- Vista ósea 3D, piel graduable, ejes locales y mapa de pesos por articulación.

## 0.32.0 · Control Rig

- Objetivos IK para manos y pies, guías para codos y rodillas y anillos FK sobre los huesos editables.
- Pistas IK con influencia animable, edición de claves en la línea de tiempo y previsualización durante el arrastre.
- Los proyectos sin pistas IK conservan sus poses. La exportación GLB incluye el movimiento resuelto en los huesos existentes.

## 0.31.0 · Deformación anatómica

- **Conservar volumen** reparte el giro mediante ocho huesos auxiliares y ajusta la transición entre tórax, axilas y brazos. El GLB incluye las rotaciones auxiliares cuando la opción está activa.
- El **Mapa de deformación** muestra los cambios de área durante la reproducción y la edición de poses en Vulkan.
- Los clips existentes y la pose base para el ajuste multivista conservan el comportamiento anterior. La opción se puede cambiar sin sustituir las claves.
- El clip **Carrera** genera seis pasos en dos segundos con apoyo, impulso y vuelo. El movimiento longitudinal queda a cargo del juego.

## 0.30.0 · Animación y edición de poses

- La línea de tiempo de Estudio permite recorrer, copiar y mover las claves de un hueso o de todo el fotograma. Una colisión en el destino cancela la operación completa.
- Los controles de giro permiten revisar la pose en el visor antes de guardar una clave.
- La reproducción interpola entre fotogramas. Admite cinco velocidades, reproducción única o en bucle y clips de 12 a 600 fotogramas.
- Las curvas Suave, Fluida y Lineal se guardan en el proyecto y se aplican al exportar. Los proyectos anteriores mantienen sus tiempos y su curva suave.
- La consola y MCP admiten `motion.transfer` y ajustes de duración e interpolación mediante `motion.set`.

## 0.29.0 · Integración capilar multicapa

- **Cabello → Cobertura y relleno** detecta huecos en la línea frontal y las sienes. Permite simular, aplicar y deshacer el relleno en una sola edición.
- Dos capas editables de apoyo con raíces proyectadas sobre la escultura, contornos suaves y sombra de contacto atenuada en las puntas. Hasta 192 guías por peinado.
- Inspección con personaje o cabello translúcido y opacidad ajustable. Nuevas operaciones de cobertura y relleno en consola y MCP.

## 0.28.0 · Integración capilar avanzada

- Ajuste de las raíces al cráneo esculpido y mapa de distancias en **Cabello**. Incluye protección por guía, simulación y deshacer.
- Controles de nacimiento, pico central, sienes, adhesión, volumen frontal y sombra de raíces. Al abrir un proyecto anterior, se conserva la forma guardada hasta que se aplica el ajuste.
- Comparación de cabello visible en cuatro vistas con máscara editable y medidas locales de flequillo y frente libre. Diagnóstico y comparación disponibles en consola y MCP.

## 0.27.0 · Estructura mandibular avanzada

- **Cabeza y cuello** permite dar volumen al masetero, marcar el borde y el ángulo mandibular, y modelar el plano inferior y la transición al cuello. Un mapa de color muestra las cinco zonas juntas o por separado.
- La simulación incluye el corte sagital y la revisión de seis poses. El editor, la consola y MCP comparten la operación sobre el nivel de detalle activo.
- **Líneas** incorpora una sombra de intensidad regulable que sigue el giro de la cabeza en Vulkan. Los proyectos anteriores se abren con esta sombra a cero.

## 0.26.0 · Mandíbula, pómulos y planos faciales

- **Cabeza y cuello** incorpora una guía bilateral de la mandíbula y las mejillas con cuatro controles y dos cortes transversales.
- El editor, la consola y MCP comparten los ajustes y las medidas de anchura local. Los proyectos mantienen el formato anterior.
- El trazo mandibular se atenúa al mirar desde abajo y sigue la inclinación de la cabeza durante la animación.

## 0.25.0 · Mentón y perfil facial

- **Refinar mentón…** permite esculpir la punta, la base y el surco bajo el labio en Cabeza y cuello.
- El corte sagital compara la propuesta con la escultura actual y permite revisar el perfil antes de aplicar.
- La consola y MCP admiten la misma guía con cuatro controles independientes. Se conserva el formato de los proyectos anteriores.

## 0.24.0 · Líneas anatómicas y sombreado anime

- El visor Vulkan combina guías de la mandíbula, cuello y músculos con curvatura de la superficie y atenuación según la vista.
- El menú Líneas ofrece previsualización de color, grosor y controles por zona. El dibujo sobre la piel admite cancelación, deshacer y guardado en el proyecto.
- Los proyectos anteriores abren con su sombreado existente. El cambio de iluminación conserva los ajustes de tinta interior y los trazos.

## 0.23.0 · Separación mandibular y anatomía cervical

- Cabeza y cuello permite separar visualmente la mandíbula de la garganta con cuatro controles de forma, simulación reversible y comprobación de seis poses.
- Los cortes sagitales muestran el perfil anterior y propuesto, con dos puntos de medición de profundidad en milímetros.
- La consola y MCP ofrecen cortes y guías cervicales. Los proyectos conservan la malla, el esqueleto y el formato existentes.

## 0.22.0 · Mandíbula y estructura facial

- Cabeza y cuello incorpora una guía de cuatro controles para modelar la mandíbula, el mentón y la transición a la garganta. La simulación comprueba seis poses cervicales antes de aplicar el cambio.
- Comparar amplía la zona seleccionada y mide por separado las siluetas de la mandíbula y del mentón.
- Rostro permite vincular los rasgos a la cabeza esculpida y ajustar el estilo angular de los ojos y las cejas.
- La consola y MCP admiten los controles de la guía. Se conserva el formato de proyecto.

## 0.21.0 · Anatomía volumétrica

- Torso y Cabeza y cuello incorporan el inspector de cortes horizontales, la simulación de volumen y el mapa de curvatura.
- El pincel Volumen SDF y la guía de garganta desplazan vértices de la superficie existente. El suavizado bilateral de Taubin compensa la variación de volumen.
- La transición de pesos entre pecho y cuello se extiende a lo largo de 65 mm en el cuerpo maestro. Se comprueban seis poses antes de aplicar cambios de volumen en el cuello.
- La consola y MCP ofrecen cortes y simulaciones con informes. El formato de proyecto y la jerarquía de huesos se conservan.

## 0.20.0 · Pies

- El espacio Pies aísla un pie en el visor y permite esculpir nueve zonas en tres niveles de detalle.
- Las referencias del pie izquierdo se alinean por longitud. La comparación por vista muestra la intersección sobre unión de las siluetas. Volumen permite inspeccionar cortes desde el talón y contrastar los dos pies sin lámina.
- Se pueden revisar y corregir cruces en reposo y siete pruebas de piernas. El editor y MCP comparten las mismas vistas, medidas y pruebas. Se conserva el formato de proyecto y el esqueleto.

## 0.19.0 · Advanced Hand Rig

- El pulgar articula CMC, MCP e IP con pesos progresivos en la base de la palma. El visor y el GLB muestran el extremo de los diez dedos manteniendo 51 huesos animables.
- Manos y Cuerpo permiten probar oposición y pinza. En pinza, Revisar cruces estima también la separación entre yemas.
- Rig y Animación guardan gestos de una mano o ambas mediante `motion.handPose` con intensidad por fotograma. Los proyectos previos conservan sus claves y se evalúan con los nuevos pivotes.
- Manos incorpora cámaras de volumen y cortes con medición del ancho y el grosor.

- Manos permite comparar cuatro siluetas con la referencia y ver los porcentajes y las diferencias de cada ángulo en el panel y por MCP.

- El espacio Manos reúne referencias de cuatro ángulos, cámara local, máscaras por dedo y revisión de cruces en siete poses. La corrección local comprueba las demás poses antes de modificar la mano activa.

- La comparación incluye la vista superior del conjunto activo con una puntuación de silueta completa. El panel y MCP conservan las tres vistas verticales cuando falta la superior.

## 0.18.0 · Manos, dedos, muñecas y pies

- Tres articulaciones por dedo de la mano con pesos derivados de los anillos de la malla. Animación por claves y exportación GLB con 51 huesos. Los índices de los primeros 21 se conservan.
- Definición de manos y pies, con cinco zonas adicionales para pulir muñecas, dedos de la mano, pulgares, tobillos y antepiés. Se mantienen los índices de la malla y el formato del proyecto.
- Encuadre por lado y pruebas temporales de separación de dedos, agarre suave y flexión y extensión de muñecas y tobillos en Cuerpo y por MCP.

## 0.17.0 · Pelvis, glúteos y piernas

- Pulido de la pelvis y cuatro zonas nuevas para diagnóstico, pinceles y definición de glúteos, muslos, rodillas y pantorrillas. El pulido protegido de glúteos toma como guía el perfil lateral por secciones.
- Ajuste del eje de las rodillas y de los pesos de cadera y pierna en el visor y la exportación animada. Se conserva la estructura del esqueleto.
- Encuadres de pelvis y piernas y cinco pruebas temporales de flexión en Cuerpo y por MCP, sin introducir fotogramas en el clip.

## 0.16.1 · Base del cuello

- Corrección localizada del surco entre garganta y clavículas mediante relleno frontal y redistribución de vértices.
- Región `neckBase` para diagnóstico, pulido, pinceles y encuadre en el visor. La operación se aplica a petición del artista y conserva la topología y el rig.

## 0.16.0 · Hombros, axilas, cuello y clavículas

- Dos clavículas articuladas y pesos graduales entre pecho, cuello y brazo. El visor y la exportación GLB usan el mismo movimiento.
- Pulido localizado de cuello, deltoides, axilas, clavículas y trapecios. Las máscaras también delimitan el diagnóstico y los pinceles.
- Encuadre de hombros y cuatro pruebas temporales de brazos en Cuerpo, disponibles en el editor y por MCP.
- Ajuste multivista del contorno de hombros con protección del resto de la malla corporal.

## 0.15.0 · Anatomical Sculpting

- Cuerpo incorpora once regiones y una máscara global para pinceles, suavizado con compensación de volumen y definición muscular por zona.
- Diagnóstico de relieve en milímetros, mapa de color en Vulkan y revisión en ocho direcciones. El pulido protegido descarta cambios que empeoren las mediciones.
- Dos niveles de detalle editables y reversibles sobre la base. Los proyectos anteriores se abren en nivel cero. Las capas nuevas se guardan como campos opcionales dentro del archivo.
- MCP permite simular, aplicar y obtener ocho pares de capturas en una sola ventana. Se conserva el encuadre de trabajo.

## 0.14.0 · Workspaces & Body Mode

- Nueve espacios accesibles desde la barra y el menú Espacios. Los paneles actuales de identidad, cabello, prendas, materiales y movimiento siguen trabajando sobre el mismo personaje.
- Cuerpo muestra una base nativa gris, con cabeza neutra, guías, referencia opcional y vista de la pose actual. La selección y los pinceles se limitan a esta superficie.
- Escultura en reposo con simetría, suavizado, cancelación y deshacer. Las pinceladas se transfieren a la base vinculada y las prendas cercanas acompañan el desplazamiento.
- Referencias corporales independientes con comparación y ajuste por zonas. Exportación de la base aislada en GLB u OBJ. Se mantiene el formato de proyecto anterior.
- Control de espacios, comparación, pinceladas y exportación de la base desde MCP.

## 0.13.0 · Cranial & Facial Anatomy

- Doce controles de identidad para cráneo, frente, perfil nasal, mandíbula y orejas. Las escenas anteriores conservan valores neutros al abrirse.
- Las raíces del peinado acompañan los cambios de volumen craneal. El visor permite ocultar el cabello temporalmente.
- Carga de una lámina 2×2 sin pelo junto a las referencias originales. El ajuste automático comprueba el contorno frontal, lateral y posterior antes de aplicar la propuesta.
- Las operaciones están disponibles en el editor, la consola y MCP. El editor permite simular y deshacer el ajuste completo.

## 0.12.0 · Multi-View Anatomical Fitting

- Ajuste iterativo de la malla de reposo por cuerpo, torso, brazos o piernas. Conserva el rig, la identidad y las caras de la base. Acompaña el movimiento de las prendas cercanas.
- El panel Comparación permite simular cambios, revisar las puntuaciones antes y después y aplicar cada ajuste con un único paso de deshacer.
- Seis franjas de comparación y medición de la coincidencia entre las referencias frontal y posterior. Vista superior opcional para el grosor de los brazos en pose T.
- Apertura de carpetas con nombres de vistas en español. Nuevas operaciones `intelligence.refine` y `genesis_refine` en consola y MCP.
- El botón que reemplaza la malla personalizada por la de fábrica ahora se llama **Restaurar base anatómica**. Se mantiene el formato de los proyectos existentes.

## 0.11.0 · Anatomy & Identity Refinement

- Bases masculina y femenina con mandíbula definida, cuello perfilado y manos con dedos flexionados en reposo. Actualización opcional de cuerpos nativos compatibles.
- Nuevas superficies faciales, ajuste independiente de pómulos, mentón, mandíbula y párpados. Lectura de identidades anteriores.
- Hasta tres capas de mechones secundarios editables, con persistencia de las guías.
- Comparación automática de tres siluetas en el visor y mediante MCP. Datos de solapamiento para cuerpo entero y cabeza.
- Corrección de las llamadas MCP que omiten el campo opcional de argumentos.

- Editor compartido con Codex en una ventana, historial de cambios y protección de documentos sin guardar.
- Herramientas `genesis_view` y `genesis_capture` para encuadrar y revisar el visor. El lanzador utiliza `projects/` como raíz predeterminada.
- Vista independiente opcional con pausa e historial de 32 pasos.
- Repetición local de una secuencia de diseño y creación de un cuerpo base desde `genesis_edit`.

## 0.10.0 · Intelligence

- Análisis local de tres siluetas mediante regresión supervisada entrenada con cuerpos sintéticos de Genesis.
- Panel IA multivista, alineación en cuatro vistas, intensidad regulable y pose de brazos opcional con Motion.
- Conservación de referencias en proyectos .dgen de formato 1 sin modificar el esquema.
- Servidor MCP por stdio con ocho herramientas, sesiones independientes, rutas acotadas y edición por lotes.
- Pruebas de medidas, archivos inválidos, historial, visor Vulkan, intercambio JSON-RPC y exportación sin sesión gráfica.

## 0.9.0 · Motion

- Esqueleto automático de 19 huesos y deformación de cuerpo, rostro, cabello y ropa en Vulkan.
- Panel Motion con tecla M, selección de articulaciones, línea de tiempo y reproducción con Espacio.
- Respiración, saludo, caminata en el sitio y pose base con claves de rotación local e interpolación cíclica.
- Movimiento secundario de cabello y faldón mediante resortes con viento y amortiguación ajustables.
- Sección opcional motion.json en proyectos de formato 1. Las versiones anteriores pueden descartar el clip al guardar.
- Exportación GLB animada y pruebas del esqueleto, persistencia, captura de fotogramas, selección y reproducción.

## 0.8.0 · Celestial

- Sombreado anime en Vulkan con bandas de luz, brillo de cabello, reflejos, contraluz y contornos de grosor ajustable en pantalla.
- Panel Celestial con tecla C, tres ambientes de luz, ocho acabados, controles por pieza y retrato ajustado al peinado.
- Ajustes opcionales en celestial.json dentro del .dgen de formato 1. Un lector anterior puede perder estos ajustes al volver a guardar.
- Exportación de color en OBJ y materiales con nombres de pieza, metalicidad, rugosidad y emisión en GLB.
- Pruebas de comandos, persistencia, GLB, historial, cambios de modo y capturas Vulkan.

## 0.7.0 · Atelier

- Tres conjuntos para los cuerpos nativos con prendas de grosor definido y accesorios opcionales.
- Panel Vestuario, tecla V, ajustes por gesto, selección de piezas y cinco colores.
- Adaptación al cambiar proporciones y conservación del vestuario al cambiar la expresión o el cabello.
- Exportación de ropa y accesorios por separado en GLB u OBJ.
- Parámetros opcionales en anatomy/atelier.json del formato .dgen 1. Los proyectos antiguos se leen directamente. Los lectores anteriores pueden rechazar o perder las capas nuevas.
- Pruebas de superficies cerradas, ajuste del bajo, historial, guardado y exportación.

## 0.6.0 · Strands

- Cabello para cuerpos nativos con tres peinados y guías Catmull–Rom centrípetas.
- Panel Cabello, tecla H, selección de mechones, arrastre de puntos, copias reflejadas y ajustes individuales y globales.
- Reutilización de la geometría del cabello al cambiar de expresión y adaptación al tamaño de la cabeza.
- Previsualización de brillo en Vulkan y exportación de mallas estáticas con color.
- Guías opcionales en anatomy/strands.json del formato .dgen 1. El lector sigue admitiendo proyectos antiguos. Las versiones anteriores pueden perder datos o rechazar proyectos con cabello.
- Pruebas de superficies cerradas, reflejo con ondulación, visibilidad, persistencia, exportación y gestos en el visor.

## 0.5.0 · Identity

- Rostros para los dos cuerpos nativos, orejas humanas o élficas y ajuste de rasgos al cambiar la anatomía.
- Panel Identidad con retrato, vista de tres cuartos, quince controles, tres colores y seis expresiones.
- Parámetros faciales opcionales en anatomy/profile.json de los proyectos .dgen de formato 1. Las versiones anteriores pueden perder esos controles al volver a guardar.
- Correcciones del perfil nasal, cierre de los polos de las orejas y protección de cambios manuales de topología.
- Pruebas de expresiones, persistencia, exportación GLB, edición por gesto y cambio de modos en Vulkan.

## 0.4.0 · Anatomy

- Dos cuerpos maestros de topología compartida en pose A y vinculación de escenas con varias piezas.
- Panel Anatomía con nueve controles, regla de proporciones y ajuste reversible por gesto.
- Posiciones originales y parámetros opcionales en el directorio anatomy de los proyectos .dgen de formato 1. Las versiones anteriores no conservarán esos parámetros al guardar.
- Correcciones de simetría del torso, orientación de manos e influencia de los brazos sobre la pelvis.
- Pruebas de conectividad, estabilidad de proporciones, historial, persistencia e interacción.

## 0.3.0 · Topology

- Panel Topología con análisis de caras, límites y previsión de subdivisión.
- Trazado de cuadriláteros conectados sobre una pieza original y ajuste de la nueva superficie tras subdividir.
- Subdivisión Catmull–Clark y lineal, soldado exacto de vértices y unión de triángulos compatibles.
- Inspección aislada, encuadre y exportación de la pieza activa en OBJ o GLB.
- Formato .dgen 1 con el campo opcional source. Las versiones antiguas pueden perder el vínculo al volver a guardar.
- Comandos JSON y pruebas de geometría, proyección, historial, guardado e interacción.

## 0.2.0 · Sculpt

- Seis pinceles con radio, intensidad, simetría X, previsualización e historial por trazo.
- Esfera densa para practicar y sombreado de arcilla opcional.
- Comandos sculpt.dab y sculpt.mode y ejemplo de ejecución local.
- Corregidos el solapamiento de la cuadrícula en vista ortográfica y los arrastres centrados con simetría.
- Pruebas de interacción, costuras, superficies desconectadas y persistencia. Se mantiene el formato .dgen 1.

## 0.1.0 · Foundation

- Primera versión de escritorio para Linux con C++23, Qt 6 y Vulkan.
- Visor de una y cuatro cámaras, herramientas de edición simétrica y referencias alineadas.
- Importación estática, guardado de proyectos portátiles y exportación OBJ y GLB.
- Consola JSON, ejecución de lotes y pruebas de motor y de interacción.
