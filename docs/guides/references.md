# Referencias y ajuste del personaje

[Inicio](../../README.md) · [Comandos](../commands.md)

## Referencias con Sunburst

**Herramientas → Mesa de referencias…** (**Ctrl+Mayús+G**) parte de una descripción, que puede completarse a partir de una frase, y un ejemplo aprobado, dibuja sus vistas con cabello, del cuerpo, del rostro sin cabello, de cinco expresiones y de cada prenda por separado, y las coloca sin fondo detrás del modelo. Para una sola referencia o una lámina 2 × 2, abre **Herramientas → Referencia suelta o lámina 2 × 2…**. Elige una guía de identidad entre las imágenes del proyecto, una referencia incrustada o una captura del visor. Puedes incluir una segunda guía para detalles o empezar con una descripción escrita.

**Previsualizar guía 1 sin generar** permite probar el encuadre y los recortes en local. **Generar · 1 imagen** usa [GPT-Image-2.6 Sunburst](https://developers.openai.com/api/docs/models/gpt-image-2.6-sunburst) y consume saldo de la API de OpenAI. Pega la clave en el campo protegido y pulsa **Guardar en llavero** para reutilizarla al abrir Genesis. También puedes usarla solo durante esa sesión del diálogo o configurar `OPENAI_API_KEY` antes de iniciar el editor. Consulta [uso, privacidad y almacenamiento](../commands.md#generar-referencias-con-sunburst).

## Atlas anatómico

Abre **Herramientas → Anatomía · 31 zonas**. Importa la carpeta de láminas, calibra la estatura y revisa los ocho puntos de altura sobre la vista frontal. Proyecta el esqueleto y mide los volúmenes. En una escena vacía puedes crear una base, comparar su silueta y preparar codos y rodillas para la animación.

Las cuatro vistas ortográficas del cuerpo guían el ajuste. En [Ajustar contorno por zona](../commands.md#ajustar-contorno-por-zona) puedes simular cambios en 11 regiones del tronco y las extremidades a partir de las láminas guardadas. El editor comprueba la deformación durante el clip antes de aplicar cada cambio. Las otras 19 láminas sirven de guía visual. Una vez elegido un clip, evalúa los pesos y las correcciones. **Validar cuadro por cuadro** permite revisar también la marcha y la carrera sin reemplazar el clip activo. Consulta el [flujo completo y los comandos](../commands.md#atlas-anatómico).

## Afinar una base existente

1. En **IA multivista → Abrir carpeta…** o en **Comparar → Cargar carpeta…**, elige la carpeta de referencias. Genesis reconoce las [ocho vistas numeradas de un giro](../commands.md#referencias-corporales), desde `01_Frente.png`, y los nombres `Frente.png`, `Perfil.png`, `Atras.png` y `Arriba.png`. Bastan el frente, la espalda y el perfil izquierdo.
2. En **Comparar**, elige una vista de la tira y la zona que quieras revisar. Con dibujos en T, el modelo levanta los brazos sin necesitar un clip. **Fotograma actual** evalúa la pose de la animación. Usa **Superponer** para ver el dibujo sobre el volumen del modelo.
3. En **Afinar silueta**, elige cuerpo, torso, brazos o piernas. Para una pose T puedes usar la referencia superior para ajustar el grosor de los brazos. Empieza con tres pasos al 75 %.
4. Pulsa **Simular** para ver los contornos y las puntuaciones previstas en el panel. **Actualizar** devuelve la comparación actual. **Aplicar** modifica la base editable en una sola operación reversible con **Ctrl+Z**. Guarda con **Ctrl+S**.

**Arriba** aparece en la tira si hay una referencia superior válida del mismo conjunto. Mide la silueta completa, sin franjas. El personaje debe mirar hacia el borde inferior del dibujo. **Usar arriba** controla si el ajuste de brazos utiliza esa referencia. Puedes desmarcarlo y seguir viendo la comparación.

Cada zona muestra su coincidencia y su error medio en milímetros. Debajo de la imagen se indica cuántos milímetros cubre un píxel del dibujo. Un dibujo de cuerpo entero de 600 píxeles cubre unos 3 mm por píxel. Sirve para las proporciones, mientras que el rostro, las manos y los pies necesitan láminas propias.

Cada paso aceptado mejora la puntuación global en al menos una de las tres vistas verticales y mantiene o mejora las otras dos a la precisión mostrada. Revisa por separado la puntuación superior al simular. Los dibujos de frente y espalda pueden diferir entre sí. El indicador de coincidencia entre referencias ayuda a interpretar ese límite. La forma del rostro y el peinado se conservan. Examina los pliegues de la ropa y la postura de las manos después del ajuste.

## Refinamiento del personaje

1. Abre tu personaje. Usa **Cuerpo → Crear cuerpo nuevo → Restaurar base anatómica** únicamente si quieres reemplazar la forma personalizada por la malla de fábrica. Para conservar el trabajo existente, usa **Comparar → Afinar silueta**.
2. En **Rostro → Mandíbula y mentón** ajusta el ángulo de mandíbula, los pómulos y el mentón. En **Párpados** controla los dos bordes y el grosor del trazo.
3. En **Cabello** selecciona cuántos mechones secundarios necesitas y usa **Añadir capa**. Cada guía se puede retocar por separado.
4. Abre **IA multivista → Comparar**. La ventana se actualiza al confirmar cambios. El turquesa indica dónde sobresale la malla y el coral dónde asoma la referencia. Elige **Cabeza** para encuadrar esa zona y leer su error en milímetros. Usa **Fotograma actual** para medir la pose del clip y **Vestuario** para incluir las prendas.

La medida es el solapamiento de las siluetas. Los rasgos internos, la expresión y los materiales requieren una revisión visual. Consulta los [controles y comandos](../commands.md) y la [prueba de expresiones](../../tests/support/expressions.json).

## Ajustar el cráneo con una lámina

En **Rostro → Malla y comparación**, abre **Lámina 2×2…** con cuatro vistas del personaje sin cabello. Coloca frente y espalda arriba, perfil izquierdo y vista superior abajo. El proyecto conserva por separado las referencias con el peinado.

Pulsa **Comparar cráneo**, selecciona **Cráneo** y usa **Simular** antes de **Aplicar**. Para inspeccionar el perfil activa **Ocultar cabello en el visor**. Puedes retocar la forma en las secciones **Cráneo** y **Orejas**. Consulta el [flujo por comandos](../commands.md#ajuste-del-cráneo).

## Intelligence

Pulsa **Ctrl+Mayús+I** o abre **Herramientas → IA multivista**. Carga tres imágenes individuales de cuerpo entero o una carpeta con front_ortho.png, side_ortho.png y back_ortho.png. Las referencias deben mostrar la misma figura de frente, de perfil y de espalda.

1. Elige el perfil y la estatura. **Analizar** muestra una propuesta y avisos sin alterar la geometría.
2. Revisa la intensidad y activa **Aproximar brazos con Motion** si quieres un clip de pose y todavía no tienes otro.
3. Pulsa **Ajustar base** para crear o modificar un cuerpo nativo y comparar las vistas. Usa **Ctrl+Z** para deshacer el ajuste. Guarda el .dgp para conservar la malla y las referencias.

El regresor local aprende siete proporciones de ejemplos sintéticos. Funciona sin pesos descargados y sin API. El ajuste inicial modifica los controles anatómicos. El refinamiento posterior trabaja sobre los vértices de la base. La cara, el pelo, las prendas y las texturas se diseñan por separado.

Para trabajar con Codex en una sola ventana, abre `./scripts/deylam-genesis` y usa `./scripts/deylam-genesis-codex`. En el escritorio, las trece herramientas MCP operan en la [escena activa](../commands.md#vista-en-vivo-y-repetición), con rutas relativas a la [carpeta de proyectos](../commands.md#carpeta-de-proyectos). Cada edición se puede deshacer. Usa `genesis_view` para encuadrar y `genesis_capture` para revisar el visor sin guardar capturas. Consulta los [comandos y la configuración de MCP](../commands.md#servidor-mcp-local).
