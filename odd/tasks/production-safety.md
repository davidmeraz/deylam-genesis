# Safer saving and a verified path to Unity
Objective: the six improvements of the analysis of 2026-12-29. Branch: feat/v0.71-production, from feat/v0.70-cape. Delivery: ask-on-risk, nothing is pushed without a request.
Test runner: scripts/run-tests release|debug. Real projects live in ~/Documents/Genesis Projects and are only read.

## Specs
- S1. "Guardar tarda 7 segundos": unchanged drawings are written with their original PNG bytes. The project format does not change and older projects open.
- S2. "No hay autoguardado": "una copia de recuperación cada pocos minutos". It never blocks the editor, never writes over the project, and is offered after a crash.
- S3. "Todo vive en un solo disco": a private remote for the software and for each project. Destination and account are the user's decision.
- S4. "`editor/main.cpp` concentra demasiado": split by responsibility without changing behavior, "sin una reescritura grande".
- S5. "Red de seguridad automática": CI for the tests without a window, compiler warnings, an ASan/UBSan variant, and the cause of the unstable `viewport` test in debug.
- S6. "cerrar el camino a Unity": "un personaje completo a Unity (GLB, pesos, clips y materiales)", checked in Unity.

## Tasks
- [x] T1 S1 fast save (inline) bb2596d
- [x] T2 S4 split of Studio (inline) 3044103
- [x] T3 S2 recovery copies (inline) 89dd4b7
- [ ] T4 S5 warnings, sanitizers, CI (inline) c03ca1d. Open: CI never ran without a remote, and the cause of the viewport failures is not proven
- [ ] T5 S6 GLB for Unity (inline) 0e82fe1. Open: import in Unity, which needs an active license
- [ ] T6 S3 remotes: waits for the user

## Log
- L1 (2026-12-29, verbatim): "arregla esto 6 punto tomate tu tiempo", answering the six numbered points quoted in S1 to S6.
- Baseline: Elfo Base.dgen opens in 0.8 s and saves in 7.0 s; 6.2 s go to encoding 47 drawings again.
- T1: Elfo Base saves in 0.37 s, 1.0 s when all drawings are new. The 234 real projects are identical after a save. A previous build opens the new files.
- T2: line by line, only signatures and headers changed. main.cpp went from 3005 to 135 lines.
- T3: the real editor was killed with unsaved work and offered it on the next start. A false "file in use" error was fixed on the way.
- T4: viewport passed 6 of 6 in debug on XWayland and 4 of 4 on Wayland, so the failures of 2026-12-23 are not reproduced.
- T5: Khronos validator, 0 errors and 0 warnings. Blender imports 2 clips of Elfo Base and 9 of Manto encapuchado. Finding: the mantle has 244 meshes and 57 distinct materials, one draw call each.
- Final: release 27/27, debug 27/27, sanitize 26/26, and viewport, editor and performance in release and debug. gentle-ai is not installed, so there is no native risk assessment.
