# Cloth shading, crisp braids and a slimmer cut for Aurora (0.67.0)
Objective: bring the Aurora outfit closer to the drawings of the character. Branch: `feat/v0.66-v0.67`, after the ten commits that close 0.66.0.
Delivery: local commits only, no push. Test runner: CTest presets `debug` and `release`, `check-viewport` and `check-editor` need Vulkan.

## Specs
- S1. "Ropa: se ve casi sin sombras. Los pliegues se pueden dibujar en el shader, como hice acá."
- S2. "Costuras doradas: salen punteadas. Calculadas en el shader, quedan nítidas a cualquier distancia."
- S3. "Silueta: los brazos y hombros son más musculosos que en el dibujo, y las puntas de la falda quedaron redondeadas."
- S4. "pero sin la integracion de la cara casi no me gusta ese efecto de giro en la cara". The face, its drawing and its shading stay as they are.
- Assumption: the body of the character is not resculpted. The clothes get the slimmer cut, and older projects keep theirs until someone changes the new setting.

## Tasks
- [ ] T1 (S1) Folds and one flat shade for garments, with settings `clothFolds` and `clothShade`. Route: inline.
- [ ] T2 (S2) Several samples per pixel and braids drawn on the cloth. Route: inline.
- [ ] T3 (S3) Setting `slim`, pointed skirt, covered skin left out of still exports. Route: inline.
- [ ] T4 (S1-S4) Docs, before and after photos, performance, both presets. Route: inline.

## Log
- L1 (2026-12-28), original request: "okey implementalo y termina la version la siguiente version seria" followed by S1 to S3 and "Cara: se pueden calcar los rasgos y hacer que cambien al girar", "pero sin la integracion de la cara casi no me gusta ese efecto de giro en la cara para eganar al usuario".
- Measured on the front drawing at 1.8 m: upper arm 66 mm wide, half chest 98 mm. The outfit had 105 mm and 160 mm.
