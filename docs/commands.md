# Comandos de Genesis 0.1

La consola acepta un objeto JSON por línea. El parámetro `--script` acepta un archivo con un array de esos objetos. Las rutas relativas se resuelven desde el directorio de ejecución. Con `--quit` se escribe un resultado JSON por operación, con ok y datos o error, y se cierra al terminar. Un fallo de comando detiene el lote con código 1. Se necesita sesión gráfica incluso en modo de lote. Las operaciones de archivo pueden sobrescribir el destino. Revisa los scripts antes de ejecutarlos.

```sh
./scripts/deylam-genesis --script examples/demo.json --quit
```

| Operación | Parámetros |
|---|---|
| scene.stats | Devuelve nombres, polígonos y vértices |
| scene.import | path de una malla estática |
| scene.select | object por nombre y vertices opcional con índices desde cero |
| scene.export | path con extensión .obj o .glb |
| mesh.create | type entre cube, plane, cylinder y sphere |
| mesh.move_vertices | object, vertices, offset XYZ y symmetry opcional |
| mesh.transform | Igual que move_vertices con rotation en grados y scale XYZ opcionales alrededor del centro de selección |
| mesh.validate | Devuelve aislados, degenerados, aristas con más de dos caras y bordes abiertos por pieza |
| object.set | object y una o más propiedades entre position, rotation, scale y visible |
| camera.set | view entre front, side, back, top y orbit |
| view.set | quad, grid, guides opcionales y style entre solid, wire y edges |
| reference.load | path de imagen y view ortográfica |
| view.capture | path PNG del visor |
| history.undo y history.redo | Retroceder o avanzar un paso |
| project.new | Reiniciar la escena |
| project.open y project.save | path de proyecto .dgen |

```json
{"command":"mesh.move_vertices","object":"Body","vertices":[120,121,122],"offset":[0.01,0,0],"symmetry":true}
```

En modo interactivo los cambios pendientes se consultan antes de reemplazar el proyecto. Un lote con --quit parte de una nueva instancia y descarta al salir cualquier cambio que no se haya guardado.
