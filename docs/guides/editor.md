# Primeros pasos y proyectos

[Inicio](../../README.md) · [Comandos](../commands.md)

## Inicio

**Todos** reúne personajes, bases y objetos por fecha de modificación. Pulsa **Ctrl+F** para buscar por nombre en la pestaña activa. La búsqueda se conserva al cambiar de pestaña. Usa la cruz del buscador para volver a ver todos los proyectos. La lista empieza por los más recientes y se puede ordenar por **Nombre A–Z**. Al cambiar el ancho de la ventana, las tarjetas se distribuyen en columnas. El menú **•••** de cada tarjeta conserva las acciones del proyecto.

Al abrir Genesis sin un proyecto aparece solo **Inicio** (**Ctrl+Mayús+H** desde el editor) con tus personajes, bases y objetos en pestañas por categoría, y el paso en que quedó cada personaje. El editor se abre al elegir un proyecto o al terminar de armar un personaje. **Nueva base** crea un cuerpo a partir de medidas. **Nuevo personaje** te lleva por cuatro pasos: base, referencias, armado y modelado. Consulta [Inicio y nuevo personaje](../commands.md#nuevo-personaje).

## Primera edición

1. Importa OBJ, FBX, GLB o glTF. Selecciona una pieza en Escena o con clic sobre su superficie. F encuadra el conjunto.
2. En Estudio → Referencias elige Frente, Perfil o Espalda y carga una imagen PNG o JPG por vista. Ajusta la opacidad y la escala. Los desplazamientos se expresan en fracciones de la altura de la imagen. Bloquea los ajustes y activa las guías para comparar proporciones.
3. Activa 4 vistas para comparar los tres perfiles con una cámara libre. Usa el botón central para orbitar, Shift y botón central para desplazar y la rueda para acercar. Las cámaras comparten el encuadre.
4. Con el foco en el visor, pulsa **Ctrl+Tab** para editar y Shift + clic para sumar o quitar vértices. La simetría usa el plano X local con tolerancia de 0,0001 unidades. Los puntos naranjas están seleccionados. Los rojos carecen de pareja tras un desplazamiento simétrico. Si seleccionas ambos lados, prevalece el positivo.
5. Pulsa G, R o S y mueve el ratón. Puedes restringir con X, Y o Z. Confirma con clic izquierdo o Enter y cancela con Esc. Usa la pestaña Propiedades para introducir cifras. Ctrl + Z y Ctrl + Shift + Z recorren hasta 40 operaciones.
6. Guarda con Ctrl + S. Exporta con Ctrl + E y revisa la topología desde Herramientas. Los resultados se muestran en Consola.

En el teclado numérico, 1, 3 y 7 muestran frente, lateral y superior. Ctrl + 1 muestra la espalda. 5 alterna proyección y el punto encuadra la selección.

## Trabajar por espacios

En **Genesis → Ventana**, elige **Cambiar a Alba de plata** o **Cambiar a Noche astral** para alternar entre el tema claro y el oscuro. Genesis recuerda tu elección al abrirse. El tema cambia la interfaz y el fondo de trabajo del visor. Los materiales, la iluminación y el fondo de la escena se conservan.

Pulsa **Tab** con el foco en el visor o haz clic en **Genesis** para abrir el menú circular. Elige una categoría con el ratón o usa las flechas y **Enter**. Pulsa **Esc** o **Tab** para cerrar la rueda. Los campos de los paneles conservan la navegación habitual con Tab.

La barra superior tiene cuatro botones fijos. **Animación**, **Personajes** y **Vestimenta** comparten el mismo personaje. El color indica el entorno activo. **Objetos** mantiene un segundo documento con su propia cámara, selección, historial y archivo. Puedes alternar entre ambos sin modificar la visibilidad del personaje ni desvincular su rig. **Guardar**, **Nuevo**, **Deshacer** y la exportación actúan en el documento activo. Si quedan cambios pendientes al cerrar, Genesis ofrece guardar cada documento por separado.

En **Objetos**, abre o pliega **Biblioteca** para dejar más espacio al visor. Elige el tamaño en centímetros y la colocación antes de pulsar una miniatura de **Formas básicas**. Con **Al lado de las piezas**, cada forma nueva descansa en el suelo y deja sitio a las anteriores.

En **Biblioteca → Pociones** elige una de las seis miniaturas y pulsa **Crear poción**. La selección inicial es **Carmesí**. Le siguen **Zafiro**, **Esmeralda**, **Amatista**, **Ámbar** y **Aguamarina**. Cada frasco mide 20 cm y tiene su propio grupo de 9 piezas, entre ellas la lágrima del tapón, el broche y el líquido. **Elixir lunar** sigue disponible debajo de las miniaturas. Al elegir una receta se recuperan su color y su nivel de llenado. Los ajustes se aplican al siguiente frasco.

Busca por pieza o grupo en **Piezas**. Por ejemplo, escribe «zafiro» para ver las piezas de la poción azul o «lágrima» para encontrar las gemas de todos los frascos. Pulsa el ojo para ocultar el cristal y trabajar en el interior, haz doble clic en una pieza para enfocarla y pulsa **F** para ver el conjunto. También puedes elegir la **Pieza activa** en **Propiedades**, duplicarla o eliminarla. **Ctrl+Z** deshace cada cambio.

**Material** ofrece seis acabados y un selector de color. **Ajustar** abre los controles de luz, brillo y emisión. En **Transformación**, la posición se expresa en centímetros y **Mantener proporciones** vincula los tres ejes de escala. Elige **Vértices** para acceder al desplazamiento y la simetría. Desde **Exportar** puedes guardar la escena o la pieza activa como GLB u OBJ, o capturar el visor en PNG.

Guarda el proyecto como `.dgp` para conservar las piezas y los materiales editables. El GLB incluye la geometría, los colores, la emisión y las transparencias. El degradado del líquido, los destellos y los reflejos dependen del visor de Genesis. Consulta los [comandos de objetos](../commands.md#objetos-y-poción-mágica) para elegir el color y el nivel de llenado al crear la poción.

En **Animación**, elige la tarjeta de un clip, pulsa **Nueva** o importa una captura BVH a la izquierda. Selecciona una articulación en **Esqueleto** para mostrar los huesos y editar la pose FK. Arriba puedes ir directamente a Pose FK, Pose IK, Manos, Pies y Física. A la derecha se editan las propiedades. La línea de tiempo inferior permite reproducir, mover claves y abrir **Curvas FK**. Si la escena está vacía, pulsa **Ir a Cuerpo** para crear el personaje.

En **Personajes**, la barra superior ofrece **Cabeza** y, si trabajas en una base o en una escena nueva, también **Cuerpo**. Para ajustar el cuerpo de un personaje, abre **Cuerpo** desde **Genesis → Espacios**. A continuación aparecen los espacios de la etapa elegida. Al volver a una etapa se abre el último espacio que usaste. El menú **Espacios** reúne los quince. Todos comparten el documento y el historial.

En la vista final puedes alternar entre **Personaje** y **Luz y material**. Usa **Cámara** para cambiar el ángulo o la proyección. A su lado tienes **Encuadrar**, **4 vistas**, **Cuadrícula** y **Ejes**.

En **Vestimenta**, las seis pestañas de Propiedades se distribuyen en dos filas cuando falta espacio. La sección elegida se mantiene al cambiar el ancho del panel.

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
5. Guarda el proyecto en `.dgp` para conservar todas las capas. **Archivo → Exportar cuerpo base…** genera solo la superficie neutra en GLB u OBJ estático.

La escultura vinculada funciona en los cuerpos nativos. Para modelos importados sigue disponible **Herramientas → Anatomía**. Consulta los [comandos de espacios y cuerpo](../commands.md#espacios-y-cuerpo).

## Copias de recuperación

Mientras haya cambios sin guardar, el editor escribe cada dos minutos una copia de cada documento en la carpeta de datos del usuario, sin tocar el proyecto. Si el editor se cierra de forma inesperada, la próxima vez ofrece **Recuperar**, **Descartar** o **Más tarde**. La copia desaparece al guardar o al cerrar con normalidad.

## Datos y límites

Los [documentos Genesis](../commands.md#formatos-de-archivo) comparten el contenedor ZIP de formato 1, compatible con los archivos `.dgen`. Cada documento contiene manifest.json, scene.json, polígonos en QDataStream Qt 6.0, colores, imágenes y una miniatura cuando Vulkan admite captura. Se escribe con QSaveFile. El historial vive en memoria. El lector limita el contenido descomprimido a 512 MiB y cada entrada a 256 MiB. Abre únicamente archivos de confianza.

La importación conserva superficies estáticas, nombres, grupos de origen y color difuso. Se aplican las transformaciones de los nodos a la geometría. El árbol agrupa las piezas por ruta de origen. Los huesos, animaciones, UV, texturas y expresiones de archivos externos se omiten al importar. Conserva tus originales. OBJ puede generar un archivo MTL junto al modelo. Exportar escena incluye todas las piezas, incluso las ocultas. Exportar pieza activa incluye únicamente la seleccionada.

La vista triangula en abanico para dibujar y seleccionar. Los polígonos cóncavos complejos pueden requerir triangulación previa. Los recuentos editables de polígonos y vértices pueden diferir de los de una importación triangulada con costuras.

Consulta [los comandos](../commands.md) y [el plan de versiones](../ROADMAP.md).
