# Studio: combined clips and animation graph
Branch: `feat/studio-animations`. Tests: `scripts/run-tests release`. Delivery: ask-on-risk, nothing is pushed.
Nothing here may contain BFRES code or game data; that work stays in `local/bfres`.

## Specs
- S1: "crear un mejor linea del tiempo con animaciones comibinas": several clips per track, overlapping clips blend, each clip has its own speed, walk and run keep their feet in step. Old scenes keep opening.
- S2: "crear un grafo para ver visual como estan conectdas": the character in the centre, a coloured branch per family, a point per animation and a line per transition. Own design, not a copy of the reference picture.

## Tasks
- T1 (S1, inline): several clips per track in the engine, file format and timeline. Done, 32 of 32 tests pass.
- T2 (S2, inline): graph view over the same clips and transitions. Pending.

## Log
- L1 (2027-01-01): "Mi idea como en la guia combinar las animaciones quiero crear un mejor linea del tiempo con animaciones comibinas y crear un grafo para ver visual como estan conectdas como este [Image #7]". Accepted order: timeline first, then the graph.
- 2027-01-01: T1 done. A clip lasts until the next one has blended in, so transitions are plain data for the graph. New scenes store `clips` per track; older builds cannot read them, old scenes still open.
