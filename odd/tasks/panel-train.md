# Panel train and lowered hood

Objective: rebuild the train of the hooded mantle as five panels that work with the cloth simulation, let the user shape it, and add a hood worn down.
Branch: `feat/v0.69-panel-train` (from `19f5801`). Delivery: `ask-on-risk`, only if the user asks to publish.
Runner: `scripts/run-tests` with the `debug` and `release` presets.

## Specs

- **S1** "me gustaria personalizar mejor el faldon un diseno ques interactue bien con la fisica y que se mire bien". The user's picture shows slits that open along the folds of the train in a run. Accepted proposal: five panels (two front, two side, one back) that move on their own, overlap and collide with the legs, with controls for the points, the opening, the steps, the border and the shape of the back (V, straight or two tails).
- **S2** "quiero que la capucha tengo un modo donde la tenga hacia atras". Accepted proposal: the hood is up, down or absent. Down, the cloth rests on the back with the lining in sight and the hair moves again. No animation between modes.
- **S3** Accepted: the current scene stays as it is. Scenes saved before this version keep their train and their hood.
- **S4** Accepted: tested in the run, the walk and the breeze from every side.

## Tasks

- [x] T1 · S1, S3 · inline · panel cut, solver with sheets and seams between them, tests · `95a59c3`
- [x] T2 · S1 · inline · folds, seams and controls of the panel train · `95a59c3`
- [x] T3 · S2, S3 · inline · lowered hood, hair and weights, tests · `c888792`
- [x] T4 · S4 · inline · documentation, version 0.69.0, new scene and checks in motion · release commit

## Log

- **L1** (2026-12-28, original request) "Me gusto el nuevo diseno pero me gustaria personalizar mejor el faldon un diseno ques interactue bien con la fisica y que se mire bien tambien quiero que la capucha tengo un modo donde la tenga hacia atras qued opinas o que me recomiendas". Answer to the proposal: "Si".
- Cause of the slits: the stepped train is one sheet folded over itself, and the solver has 15 columns and 3 rows, so each fold falls between two nodes.
- Bones: with loose hair the skeleton already uses 254 of 256 joints, not 158 as first told to the user. Panel trains take 85 nodes and leave 14 chains for the hair. Other outfits keep 24.
- Layers: the test measures how far a panel sinks into the one underneath in the run and the walk. With the layer order switched off it reached 20 mm. With it, every back shape stays below 5 mm.
- The front crossing was missing from that test. Once added it showed 34 mm with the opening closed. Each point now looks for the cloth it touches at every step. Ordering the guides as well did not help and was removed. The closed end of the opening was shortened instead, which leaves 9 mm. The default cut is unchanged and stays at 4.4 mm.
- The strips of the sash ride on the front panels. Before, a lifted knee buried them.
- Known limit: opening 0, steps 0 and a straight back together still fold a small corner of the front panel in the run.
- Checks: 29 of 29 in release and in debug, and 29 of 29 for `95a59c3` alone. `Manto de Aurora - Telas`, `Aurora ligera - Puños y tiras` and `Manto encapuchado` (0.68.0) give the same GLB data and 0 different pixels. No native review: `gentle-ai` is not installed.
- Risk: items 1 and 3. New keys in the saved outfit and a new skeleton layout for panel trains, both covered by tests. No independent verifier.
