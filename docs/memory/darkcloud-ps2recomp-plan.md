---
name: darkcloud-ps2recomp-plan
description: Plan, Dark Cloud mit PS2Recomp (ran-j) zum Laufen bringen, VU1/MPG-Fehler per Vergleich mit ps2-native-recomp
metadata:
  type: project
---

Nutzerwunsch (2026-11-30): Das Dark-Cloud-Archiv `darkcloud-ps2recomp-archiv` (PS2Recomp, `..\PS2Recomp`) soll doch laufen, `ps2-native-recomp` (`darkcloud-recomp`) bleibt als Fallback und Referenz. Stand siehe [[darkcloud-recomp-setup]].

**Why:** Der Nutzer will das PS2Recomp-Framework ans Laufen bringen. Ghidra-Export ist nicht der Verdacht: der Fehler liegt im Runtime (VU1-Programm-Upload per VIF1-MPG, Ziel `0x692f8` statt maskiert, Float-Daten laufen als Code). `ps2-native-recomp` bootet dasselbe Spiel und hat die VU1-Programme aufgezeichnet.

**How to apply (Schritte, der Reihe nach):**
1. **Referenz holen:** `ps2-native-recomp/games/Dark-Cloud/vu1/*.bin` (Dateiname = Hash_Zieladresse, z. B. `3ACE35E0C26B61EE_0468.bin`, `4A86905EAE47E22D_0000.bin`). Liste der Ziele/Größen notieren. Zusätzlich `PS2_VU_RECORD`-Log oder `[vif1]`-Zeilen aus `games/Dark-Cloud/logs/` lesen.
2. **PS2Recomp loggen:** `PS2X_MPGDBG=1` laufen lassen, Ziele und Zähler pro MPG mit Schritt 1 vergleichen. Erwartung: Ziele wie 0x0000, 0x0468, 0x0008 usw., nie 0x692f8.
3. **Dekodierung vergleichen:** `PS2Recomp/ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp` gegen `ps2-native-recomp/runtime/src/vif.cpp` (MPG bei ~Z. 481 Länge `(num ? num : 256) * 2`, ~Z. 519 Handler). Verdächtig: `imm` ohne `& 0xFFFF`, `num == 0` als 256, VIFcode-Feld (cmd/num/imm) falsch geschnitten, Stream um ein Wort verschoben, Offset-/Unpack-Modi (STCYCL, MSKPATH3).
4. **Fix, bauen, testen:** Runtime bauen (MSVC-Shim, siehe CLAUDE.md alt/Archiv), `PS2X_VUDBG=1` darf keine "[VU1 reserved lower]" mehr melden, dann Titelszene prüfen.
5. **Danach erwartbar weitere Fehler** (GS-Rasterung, Texturen, Z-Test, Alpha). Als Referenzbild `ps2run`-Screenshot der gleichen Szene aus `ps2-native-recomp/games/Dark-Cloud/shots` bzw. Fenster nutzen.
6. **Abbruchkriterium:** Wenn nach MPG-Fix mehr als ~2 weitere Runtime-Bugs (GS/VU) auftauchen, Aufwand mit `ps2-native-recomp` neu abwägen (dort Mods Widescreen/60 fps geplant, siehe CLAUDE.md).

Nicht angefasst: `darkcloud-ps2recomp-archiv/` (3,5 GB, untracked), Ghidra-Export, Overlay-Skripte (`tools/make_overlays.py`) bleiben wie sie sind.
