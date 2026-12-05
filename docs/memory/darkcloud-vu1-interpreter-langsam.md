---
name: darkcloud-vu1-interpreter-langsam
description: Dark Cloud: PS2Recomp-Build 6 fps in der 3D-Szene wegen VU1-Interpreter, ps2-native-recomp laeuft fluessig (Entscheidung 2026-11-30)
metadata:
  type: project
---

Messung (2026-11-30, `darkcloud-ps2recomp/build3` Release, `PS2X_PERF_LOG=1 PS2X_GS_STATS=1 PS2X_VUPROF=1`, `PS2X_PADAUTO="400,10"`): 3D-Szene nach der Sprachwahl nur 5-6 Gast-VBlanks/s statt 60. GS-Thread zu ~62 % idle, `VU1Interpreter::run` frisst 96 % der Wanduhr (~10 Mio. VU-Zyklen/s, Bedarf ~100 Mio./s).

**Why:** PS2Recomp hat nur einen Interpreter fuer VU1, `ps2-native-recomp` hat einen VU-JIT (`runtime/src/vu_jit.cpp`). Der Nutzer bestaetigte: dort laeuft die Szene fluessig (~50 fps = PAL). Damit ist das PS2Recomp-Abbruchkriterium aus [[darkcloud-ps2recomp-plan]] erreicht.

**How to apply:** Dark Cloud nur noch in `ps2-native-recomp` (`darkcloud-recomp-nativ`) weiterentwickeln (Widescreen, 60 fps, Grafik pruefen). `darkcloud-ps2recomp` nicht weiterpflegen. Siehe [[darkcloud-recomp-setup]]. Lokaler Zusatz im PS2Recomp-Checkout: `PS2X_VUPROF` in `ps2_vu1_core.cpp` (harmlos).
