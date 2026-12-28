# Hooded mantle

Objective: a new outfit cut in Genesis that follows the user's two drawings, and an improved scene for "Elfo Base - Arcane".
Branch: `feat/v0.68-hooded-mantle` (from `75edbbd`). Delivery: `ask-on-risk`, only if the user asks to publish.
Runner: `scripts/run-tests` with the `debug` and `release` presets.

## Specs

- **S1** "Quiero mejorar mi traje conlas nuevas mejoras del genesis para saber como se mira". The outfit uses the 0.67 folds, painted braids and **Entalle**, and photographs show it beside the drawings.
- **S2** "usa el proyecto elfo base arcane es el mejor que tengo". The character comes from `projects/Elfo Base - Arcane`. Body, face and hair stay as they are.
- **S3** "ya tengo un diseno viejo pero lo quiero mejorar". The old scenes are not overwritten. The result is a new `.dgen` in `Vestuario/`.
- **S4** "darle los mejoress detalles posible con todo lo que ofrece genesis". Parts read from the drawings: hood with band and lining, open collar, diagonal lapel, yellow gem brooch, sash, belt with hexagonal buckle, two ribbons, pointed bracers, stepped skirt with an inverted V at the back, pointed knee guards, shin gems, boots with toe cap, gold line and heel.
- **S5** Earlier: "pero sin la integracion de la cara casi no me gusta ese efecto de giro en la cara". The face is not touched.
- **S6** (project rule, `AGENTS.md`) Scenes saved before this version load and look the same.

## Tasks

- [x] T1 · S4, S6 · inline · new cut and hood piece in the engine, with bone weights and tests
- [x] T2 · S1, S4 · inline · folds and seams for the new pieces in the shader
- [x] T3 · S4 · inline · panel, documentation and version 0.68.0
- [x] T4 · S1, S2, S3, S5 · inline · improved scene, photographs beside the drawings, movement check

## Log

- **L1** (2026-12-28, original request) "[Image #8] Quiero mejorar mi traje conlas nuevas mejoras del genesis para saber como se mira [Image #9] usa el proyecto elfo base arcane es el mejor que tengo ya tengo un diseno viejo pero lo quiero mejorar darle los mejoress detalles posible con todo lo que ofrece genesis"
- Decision: a separate style instead of changing `aurora`, so that saved scenes keep their pieces, topology and cloth (S6).
- Skirt: the table of steps let a column move back over the previous one before the steps opened, which drew broken lines at the back. The closed positions are now computed so that they always advance.
- Evidence (2026-12-28): `scripts/run-tests` passes 29 of 29 in release and 29 of 29 in debug. `Manto de Aurora - Telas` and `Aurora ligera - Puños y tiras` give the same GLB geometry and animation bytes as 0.67.0 and no different pixels from the front, side and back.
- Evidence: `Vestuario/Manto encapuchado.dgen` was saved from a new file, opened again and photographed still and in three clips (breeze, walk, run). The checksums of the other scenes did not change.
- Open: the hood is rounder at the back than in the drawing, the shoulders are softer and the side points of the train open less.
- Engram mirror pending: its tools were not available in this session.
