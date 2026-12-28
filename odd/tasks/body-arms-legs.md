# Arms and legs spaces with consistent references
Objective: complete the Cuerpo stage and give every section its own drawings. Branch: main, tree with earlier uncommitted work of the user, so nothing is committed without a request.
Delivery: ask-on-risk. Test runner: CTest presets `debug` and `release`, `check-viewport` and `check-editor` need Vulkan.

## Specs
- S1. "okey implementa los nuevos apartado en cuerpo". The approved proposal names two: **Brazos** (hombro, axila, codo, antebrazo y muñeca) and **Piernas** (pelvis, glúteo, muslo, rodilla y pantorrilla).
- S2. Each new space shows "la lámina junto al modelo desde el mismo ángulo, el error en milímetros y pruebas con la articulación doblada".
- S3. "de cada apartado quiero que generes nuevas referencia usando /home/dav3e/Dev/c++/Deylam Genesis/projects/Personaje-01/Referencias/01_Cuerpo_completo usando IA para imagenes".
- S4. "pero quiero que sean iguales y bien proporcionado". Every generated drawing is measured against the silhouette of the body drawings before it is accepted.
- S5. Standing rule: "solo quiero una escena donde vaya haciendo la mejoras". `projects/Elfo Base/Elfo Base.dgen` (named Personaje-01 until 2026-12-23), with a numbered copy in Versiones/.
- Assumption: "cada apartado" covers Torso, Cabeza y cuello, Brazos, Piernas, Manos and Pies.

## Tasks
- [x] T1 (S1, S2) Engine: frames, crops, registration, comparison and bent-joint tests. Route: inline.
- [x] T2 (S1, S2) Editor: both spaces, panels, overlay, MCP, docs and tests. Route: inline.
- [x] T3 (S3, S4) Guides cut from the body drawings and prompts for every section. Route: inline.
- [x] T4 (S3) Generate the drawings. The user authorized their Codex session on 2026-12-22 ("si").
- [x] T5 (S4, S5) Measure, accept and store them in the scene, with a numbered copy.

- [x] T6 (S5) Sculpt the legs from the drawings. Route: inline.
- [x] T7 (S5) Glutes, groin, waist and front of the thigh. Route: inline.
- [x] T8 (S5) Knee joint in the middle of the knee. Route: inline.
- [x] T9 (S5) Sculpt shoulders and arms from the drawings, elbow shape and shoulder joint. Route: inline.
- [x] T10 Torso of `Personaje-01.dgen` sculpted from its plates, posture of the body drawing (inline, version 15).
- [x] T11: proportions and definition of the whole body, raised shoulder in the rig. Inline. No commit (mixed tree).
- [x] T13 Fold of elbows and knees: flesh meets in a line instead of a round pocket. Engine, inline. No commit (mixed tree).
- [x] T14 Armpits: the gap between arm and trunk ends in a point instead of a round arch. Scene only, inline. Version 18.
- [x] T15 Named clips in a project and a clip that shows what the hands can do. Engine, panel and scene, inline. Version 19.

## Log
- L1 (2026-12-22, verbatim): "okey implementa los nuevos apartado en cuerpo y de cada apartado quiero que generes nuevas referencia usando /home/dav3e/Dev/c++/Deylam Genesis/projects/Personaje-01/Referencias/01_Cuerpo_completo usando IA para imagenes pero quiero que sean iguales y bien proporcionado"
- Engram is not available in this session. Mirror pending.
- T1: `engine/reach.*`, `compareReach`, tests `elbowBend`, `elbowFold`, `kneeFold`, zones `upperArms`, `elbows`, `forearms`. `check-reach` was RED on the registration of an identical picture (96 %, 9 mm off): the trunk cut by the edge was removed as a sheet separator. GREEN after reading single limb pictures without that step (99 %, 0 mm).
- T2: spaces Brazos and Piernas, `editor/reachpanel.*`, MCP options, docs. The row of spaces needed up to 1552 px of 1440, so it shows "Cabeza" and "3/4" and keeps the full names in the menu.
- T3: 20 guides and one Prompts.txt per section in `projects/Personaje-01/Referencias/02_…07_`, made with `Herramientas/laminas.cpp`. Rehearsed in a copy with the guides in the place of the drawings: the six sections load them. Right profiles are mirrors of the left ones (95 % against the original).
- Checks: ctest release and debug pass except `mcp` (moved `examples/`, exit 0 with `projects/examples`). `check-editor` passes in both. `check-viewport` release 1 of 1, debug 4 of 5 (one exit 59, light azimuth, GPU at 94 %).
- T4 waits for the user: 13 pictures, 20 guides sent to OpenAI through their Codex session, or the API key of the Sunburst dialog.
- T4: 13 drawings with the image tool of Codex (17 requests). Four were refused by the OpenAI filter (torso front and side, legs back and side). They passed once with plain shorts painted on the guide, one retry each. Right profiles are mirrors.
- T5: match with the body drawings: arms 93.2, 92.6, 95.1, 94.2; legs 96.8, 96.2, 93.7, 94.1; torso 97.7, 97.6, 98.1. Arms and legs are details inside Personaje-01.dgen, the other sheets are in `projects/Personaje-01/referencia/`. Copy in `Versiones/10-Laminas.dgen`, previous state in 09. Mesh, clip and the 39 earlier references are unchanged. The hand sheet is cut at a height computed from the hand length of the body drawing, not from the best score.
- T5, combined sheets against their guides: head front 94.2 and side 94.3, palm 91.1, thumb edge 93.8, little finger edge 85.3, outer foot 84.7. The three-quarter head, the instep and the inner side of the foot have no body drawing to measure against.
- L2 (2026-12-22, verbatim): "Si empieza a esculpir con mas precision y ya tenemos buena referencias".
- T6: outline error of the legs 5.9 -> 0.7 mm (0.1 mm in calf and knee) with the patella of the drawing (625 mm) taken to the one of the model (530 mm). The glute fold was applied at 40 % because the full one left a step while running. Same drawings, old legs against new legs in the program: 91-93 % -> 96-97 %.
- The sculpt showed a rig defect: the knee band reached the calf from behind and left a corner in a bent knee (27 and 26 degrees on the factory bodies). `checkCalfLine` was RED, GREEN after concentrating the hinge behind the knee in `bindSkin` (19 and 22). It changes how every character with "Conservar volumen" bends the knee.
- Run: 0 alerts of 60, knee skin 8.1 %, 0 crossings in the ankles, back of the thigh 13.4 -> 15.9 % (worst frame), body volume lost 744 -> 694 cm3.
- The leg drawings inside the scene are adapted to the knee at 52 cm. Originals in `Referencias/06_Piernas`, adapted in `06_Piernas/Rodilla_52`. Previous scene in `Versiones/10-Laminas.dgen`.
- Checks: ctest, `check-editor` and `check-viewport` pass in release and debug, except `mcp`, which passes with the examples of git. The user moved `projects/examples` and other folders to the trash at 21:05.
- L3 (2026-12-22, verbatim): "Quiero que los gluteos tambien los pulas".
- T7: hips sculpted as a depth map towards one fixed goal (`Herramientas/hips2.h`), waist 17 mm forward as in the body drawing, continuous groin, stronger front of the thigh. Torso side in the program 74.4 -> 79.5 %, legs 96-97 %. Run: 0 alerts of 60, 0 crossings in the hips at rest and in frames 0, 4, 12 and 14. No program code changed.
- Calf in a deep bend stays at 30 degrees. Tried and dropped: knee shape without the inward push (engine), straighter top, 25 and 50 % less volume. It needs its own pose shape.
- L4 (2026-12-22, verbatim): "puedes mejorear el rig o esquelo quiero que el nodo quede mas arriba a la rodilla o que me recomiendas".
- T8: knee joint 34 mm up and 17 mm forward (offset 0, 14, 25), from 30 % to 41-45 % of the depth. Moving it alone gave alerts, because the knee shape was fitted to the old hinge. New `kneeFold` and knee band in `bindSkin`, searched on three bodies with the skin of the whole leg, the thickness of the knee and the calf corner. `checkKneePivot` was 8.9 % with the old engine and is 6.2 % now (limit 7.5).
- Both positions on the new engine: thickness of the bent knee 84 -> 97 %, calf corner 31 -> 28 degrees, 0 alerts, 0 crossings. Cost: knee skin 5.0 -> 8.6 % (limit 10), volume of the body lost 584 -> 796 cm3.
- Scene in version 13. Tool: `Herramientas/rodilla.cpp`.
- L5 (2026-12-22, verbatim): "SI", answering "¿Querés que siga con los hombros y los brazos de `Personaje-01.dgen`, primero la forma y después el rig?".
- T9, form: outline error of the arm 4.2 -> 1.1 mm in T with the collar of the drawing. Upper arm, elbow and forearm within 1 mm, except the armpit side. The shoulder is sculpted at rest, because its skin is squeezed in T and a change there comes back several times larger (first attempts broke the crown). The model keeps its bone lengths (525 mm against 445 of the drawing).
- T9, rig: the bent elbow lost 28 % of its volume on the factory male. `checkElbowVolume` was RED (72 %), GREEN with a new `elbowFold` and a shorter hinge band in the crease (`bindSkin`). Above 120 degrees the skin of the crease touches itself, as before (149 -> 184 triangles at 135). Shoulder joint 6 mm lower (offset 0, -18, 0). Elbow joint not moved, it is centred.
- Tried and dropped: raising the collar before the horizontal (skin of the shoulder in T 15 -> 31 %, volume test broken).
- Run: 0 alerts of 60, shoulders 8.1 -> 9.2 % (limit 10), elbows 0.5 -> 2.3 %, body volume lost 796 -> 395 cm3, 0 crossings in seven poses. Head, trunk and legs did not move.
- The arm drawings inside the scene are adapted to the arm of the model. Originals in `Referencias/04_Brazos`, adapted in `04_Brazos/Largo_modelo`. Brazos in the program, same drawings, old arm against new: front 84.1 -> 89.1 %, back 83.5 -> 90.1, below 85.5 -> 89.6, above 88.7 -> 90.0. The shoulder stays at 21-25 mm: the drawing has the collar raised.
- Scene in version 14. Tools: `Herramientas/brazos.cpp`, `arms2.h`, `armplates.cpp`, `tuneelbow.cpp`.
- Checks: ctest passes in release and debug (28 of 29, viewport and editor included), except `mcp` (missing `examples/`).
- L6 (2026-12-22, verbatim): "Si", answering "¿Querés que esculpa el torso de `Personaje-01.dgen` con tus láminas, con este mismo método?".
- T10, form: collarbones, pectorals, rib arch, abdomen, serratus, trapezius, shoulder blades, lats and spine as smooth relief on both detail levels (`Herramientas/torso2.h`). The heights of the drawing are remapped below the chest, because its waist is about 40 mm higher.
- T10, posture: the first version aligned the profile plate by the torso itself and pushed the back out, and the program answered 79.5 -> 76.4 %. Aligned by the head and the legs of the body drawing, the model had the waist and the hips 25-28 mm too far back. The trunk now leans like the drawing (90 %), the skeleton follows the skin.
- Program, same drawings: torso side 79.5 -> 86.2 %, right 80.0 -> 86.7 %. Whole body, side 83.3 -> 91.3 %, torso error 18.4 -> 5.0 mm on the left profile and 11.2 -> 4.7 on the right. Front torso error 6.2 -> 7.0 mm, back 5.9 -> 6.7.
- Run: 0 alerts of 60, shoulders 9.65 % at the worst frame (9.96 before) after moving the shoulder joint to 0, -17, -2. Body volume lost 395 -> 378 cm3. Back of the thigh 11.4 -> 12.7 %. 0 crossings in trunk, arms and feet. Head and hands did not move.
- The two leg profiles inside the scene got the lean back that `warp.h` had removed (`06_Piernas/Postura`), still 97 %. Without it they answered about 90 %.
- No program code changed, so ctest was not repeated. Scene in version 15. Tools: `Herramientas/tronco.cpp`, `posture.cpp`, `trunkself.cpp`.
- L7 (2026-12-22, verbatim): "aun falta muchos detalles en el cuerpo y las proporciones", with a picture of the T pose from behind.
- T11, cause: in T the side of the rib cage turned with the arm and stuck out as a ball below the armpit, and the collar did not rise. It is a rig defect, also in the factory bodies (bulge 28 and 37 mm). `checkRaisedArm` was RED, GREEN with the flank kept on the ribs (`bindSkin`), the opposite of the lowered shape while the arm rises (`driveCorrectives`), up to 7 degrees of collar before the horizontal (`liftShoulders`) and a new `shoulderFold` fitted to three bodies. The first version of that shape drew a crease on the deltoid, from a hard stop in `shape`. The stop is rounded for the shoulder and the test measures the crease (16.1 with the hard stop, limit 14).
- T11, form (`Herramientas/cuerpo2.h`): legs 13 mm further apart from the knee down, lower ribs up to 10 mm narrower per side, shoulder blade blended into the shoulder, hamstrings, deeper valleys on level 1 and crisper ones on level 2. Elbow joint 2 mm inwards.
- Program in T, same drawings: front 79.3 -> 87.9 %, back 81.3 -> 88.9 %, mean error 13.0 -> 7.2 and 12.0 -> 6.9 mm, torso 7.0 -> 3.8 mm.
- Run: 0 alerts of 60 on levels 1 and 2, shoulders 9.7 -> 7.3 %, hips 9.4 % at the worst frame, body volume lost 378 -> 159 cm3. 0 crossings in trunk and arms on level 1. Level 2 has 4 pairs in the web of the thumbs, already in version 15.
- The scene now opens on level 2 (226k vertices): 217 FPS against 279 on level 1 in the benchmark at 1080p.
- Leg front and back drawings of the scene opened like the legs (`06_Piernas/Apertura`), arm drawings raised with the collar (`04_Brazos/Clavicula`). Originals unchanged.
- Scene in version 16.

- L8 (2026-12-23, verbatim): "quiero mejorar la forma del trasero o nalga con la union de las piernas para que se mire mejor la quiero hacer un poco mas grande que tenga volumen las pantorillas siento que esta un poco grande comprado con las piernas pero le quiero quitar poco para que se mire bien que opinas o que me recomiendas", then "Si" to "¿Querés que aplique estos cambios de glúteo y pantorrilla en `Personaje-01.dgen`?".
- T12, form (`Herramientas/volumen.h`, `volumen.cpp` with 1.35 1.4 1.2 .96 .4 -5): glute 20 mm further back with its peak at 990 instead of 1020, 30 mm beyond the thigh (15 before); the seam under it is one curve. Calf girth 403 -> 368 mm, 76 % of the thigh (83 % before). Nothing above the waist, in the arms or in the feet moved more than 0.1 mm.
- T12, rig: the hip joint follows the shape and had moved 2 mm back. Forward steps raised the hip strain (10.4-11.2 %), 5 mm back from version 16 keeps the full volume at 0 alerts.
- Run: 0 alerts of 60 on levels 1 and 2. Worst frame 9.3 -> 9.8 % (hips on level 1, knees on level 2), skin behind the thigh 6.3 -> 5.5 % of its area, volume change 168 -> 183 cm3. 0 crossings in the hips; level 2 keeps the 4 pairs in the thumbs.
- Against the leg drawings 94.9-97.4 -> 94.1-94.8 %, calf 3-4 mm thinner: on purpose, the user asked for it.
- Scene in version 17. No code changed. Release suite 29 of 29 with the new character.

- L9 (2026-12-23, verbatim): "hay algo que no me gusta son las parte donde se dobla las piernas y las manos hay como una curvatura lo notas" with five captures of the run.
- T13, cause: skinning turns the inner skin in an arc, so every fold kept a round pocket. The factory bodies had it too. Ball that fits in the fold, character: elbow 60/90/115 degrees 21/14/10 mm, knee 60/90 degrees 34/20 mm.
- T13, change: `fitFolds` in `engine/correctives.cpp` poses each hinge at bind time, keeps both walls straight up to the plane between the limbs and stores the way back to rest. Elbow and knee profiles retuned, wider and eased elbow band in `engine/rig.cpp`. Only with `preserveVolume` and the corrective of that joint: skin of the other cases is byte-identical to the previous engine (male and female, 14 settings).
- T13, result: elbow 14/5/2 mm, knee 14/6 mm. Elbow drift of the factory runs 6 -> 4 %. Run of the character: 0 alerts of 60 on levels 1 and 2, worst frame 9.8 % (hips, unchanged), elbows 2.7 %, knees 8.8 -> 7.0 %, volume change 183 -> 119 cm3. Clothes: no skin through trousers, doublet, boots or bracers. Binding 226k vertices 52 -> 68 ms.
- T13, discarded: a knee band of .31 raised the hips to 10.4 % (6 alerts), so it stays at .26. A bell-shaped filling left a square bottom.
- T13, limits: crossings inside the elbow fold start at 120 degrees (66 pairs, 0 before) and grow at 135 (182 -> 256). The knee at 120 goes from 72 to 0.
- T13, tests: `checkFolds` (RED: 15 mm at 70 degrees against a limit of 14). `stableRun` compared the drift of both runs; the forearm twist of the stable one counts as drift, so it compares without twist and adds absolute limits (5 and 3 %), which the previous engine fails. `performance` allows shapes of 35 mm in elbows and knees.
- Release and debug suites 29 of 29. Scene unchanged, version 17.
- L10 (2026-12-23, verbatim): "un pequeno detalle en las axilas se mirea como redondo lo notas o no" with two captures of the run from the front.
- T14, cause: the sculpt, not the engine. The factory bodies close the armpit; in the character the fold sat 32 mm under the joint and the inner arm had a hollow right below it.
- T14, change: `mkaxila` with 7.16 1.41 110 -2 .388 1.33 53.8 33.4 0 22 5.39 .977 and the shoulder joint moved 1.73 .342 .298 mm. Skin moves 8.3 mm at most, nothing beyond 20 cm of the shoulders.
- T14, result (level 1, seen from the front in the run): gap top 54 -> 77 mm under the joint, width near the top 5/6 -> 3/4 mm, largest ball 5 -> 2 mm. Shoulder skin 7.9 -> 8.8 % on level 2. 0 alerts of 60 on levels 1 and 2 (hips 9.8 %). T match 88.0/89.0 -> 87.7/88.9 %.
- T14, limits: one pair of triangles touches at the bottom of the fold in 4 of 20 frames on level 2 (0 before). The shaded arch between chest and arm is narrower, not gone.
- T14, discarded: versions that closed more gave 3 to 12 alerts on level 2 or 10 to 24 crossings. `axfit` measures the skin more loosely than the program, so `axtune` uses `StrainProbe`. Always check level 2, the one the user opens.
- T14, tests: release 29/29, hidden. No engine code changed, so debug was not repeated.
- L11 (2026-12-23, verbatim): "Quiero hacer una animacion de las manos moviendo los dedos para ver el nivel de rig que tenemos y guarda nuestra animacion correr"
- T15, change: a project held one clip. `motion.store`, `motion.recall` and `motion.forget` keep several by name in the optional `clips.json` (`engine/clips.cpp`); the active one stays in `motion.json`. Panel row `savedClips`, tests in `tests/motion.cpp` and `tests/viewport.cpp`. Older versions open the project but drop the other clips when they save.
- T15, scene: "Correr" is identical to the run of version 18 (60 frames). "Manos" has 392 frames: open, fist finger by finger, thumb to each finger, two ripples with the backs to the front, quick fist. Built by `Herramientas/manos.cpp` from `dedos.json`. Mesh and 47 drawings unchanged.
- T15, checks of "Manos": 0 alerts of 392 on levels 1 and 2 (worst 9.2 %, shoulders), 0 crossings on level 1, the 1 or 2 per hand that the rest pose already had on level 2 (every 28 frames).
- T15, findings about the hand rig: knuckles flatten to 81-92 % of their height in the fist (1 to 2 mm); the wrist keeps 86 % of its girth when the back turns to the front, because the hand takes most of the roll in one joint; the thumb cannot lie over the fingers in the fist without crossing the index, so it rests at the side; the little finger is short.
- T15, discarded: turning the backs with the elbows at the sides (elbow skin 12.5 %, or a wrist stopped by its limit).
- T15, tests: release 29/29 and debug 29/29, hidden.
- 2026-12-23 (verbatim): "/home/dav3e/Dev/c++/Deylam Genesis/projects/Personaje-01 le puedes cambiar el nombre a Elfo Base". Folder and scene renamed; earlier entries keep the old name.
