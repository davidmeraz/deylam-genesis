# Historial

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
