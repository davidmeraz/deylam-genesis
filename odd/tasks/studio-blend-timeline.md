# Studio: combined clips and animation graph
Branch: `feat/studio-animations`. Tests: `scripts/run-tests release`. Delivery: ask-on-risk, nothing is pushed.
Nothing here may contain BFRES code or game data; that work stays in `local/bfres`.

## Specs
- S1: "crear un mejor linea del tiempo con animaciones comibinas": several clips per track, overlapping clips blend, each clip has its own speed, walk and run keep their feet in step. Old scenes keep opening.
- S2: "crear un grafo para ver visual como estan conectdas": the character in the centre, a coloured branch per family, a point per animation and a line per transition. Own design, not a copy of the reference picture.

- S3: "hacermos la linea de aniimacion con un efecto igual a mi herramienta analyzer". Accepted: a line of light whose height is the pace of each clip, slopes as blends, a point and a name per clip, compact tracks when not selected, the panel split in Clip, Movement and Transform, and a timeline that can be resized.
- S4: "hacer la interfaz mas adaptativa y en el track poner nombre de las animaciones mejor sin el xdav3e y quita esto texto drago o name etc para hacer mas espacio".
- S5: "mejorar el diseno a uno mas profesional el estilo de los botones la poiscion". Accepted: time on the left, playback centred, editing on the right, icons, a round Play, quiet buttons and blue only for main actions.

## Tasks
- T1 (S1, inline): several clips per track in the engine, file format and timeline. Done, 32 of 32 tests pass.
- T3 (S3, inline): line of light timeline and grouped panel. Done, 32 of 32 tests pass.
- T4 (S4, inline): adaptive window, animation names in the column, no help line. Done, 32 of 32 tests pass.
- T5 (S5, inline): transport bar, toolbar and panel style. Done, 32 of 32 tests pass.
- T2 (S2, inline): graph view over the same clips and transitions. Done, 32 of 32 tests pass.

## Log
- L1 (2027-01-01): "Mi idea como en la guia combinar las animaciones quiero crear un mejor linea del tiempo con animaciones comibinas y crear un grafo para ver visual como estan conectdas como este [Image #7]". Accepted order: timeline first, then the graph.
- 2027-01-01: T1 done. A clip lasts until the next one has blended in, so transitions are plain data for the graph. New scenes store `clips` per track; older builds cannot read them, old scenes still open.
- 2027-01-01: T2 done. `motionGraph` is independent from the view and was checked with 362 names. Families come from words in the name.
- 2027-01-01: graph at rest, requested through another session of the user: stronger transitions with their blend in frames ("16 f"), dimmer branches. Playback keeps its look. 32 of 32 tests pass.
