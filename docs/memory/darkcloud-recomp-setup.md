---
name: darkcloud-recomp-setup
description: Dark Cloud (PS2, EU) mit PS2Recomp - Pipeline, Build-Fallen, offene Overlay-Frage
metadata:
  type: project
---

**NEUESTER STAND (2026-11-30, Abend): Widescreen + 60 fps als pnach-Mod laufen** (`darkcloud-recomp-nativ/mods/`, `apply.sh`). Quelle PCSX2-Patches (CRC 0BAA8DD8): `Widescreen 16:9` (FOV-Wort 0x12E228 + `--widescreen`) und `No-Interlacing` (Videomodus NTSC -> Runtime 60 Hz, Zyklen/Frame 5,9M -> 4,9M gemessen; `--ntsc` allein croppt das Bild auf 640x410, nicht nutzen). Das Spiel rendert pro VBlank ein neues Bild (60 verschiedene Frames in 60 VBlanks), also reicht der Modus fuer 60 fps. Headless bis zur Dschungel-Szene geprueft (640x480, sauber); echtes Fenster/16:9-Ausgabe nicht von mir gesehen. Fork: Benexdrake/ps2-native-recomp, Branch `darkcloud`. `darkcloud-ps2recomp` ist geloescht.

**AKTUELL (2026-11-30, spaet): Wechsel auf ps2-native-recomp.** PS2Recomp zeigte VU1-Grafikfehler; `..\ps2-native-recomp` (exoteric33) bootet Dark Cloud nach einem FILEIO-Fix (Open-Paket mit Pfad bei +8, Patch in `darkcloud-recomp/patches/`). Der Nutzer arbeitet dort weiter (Mods: Widescreen, 60 fps). Alles unten ist das Archiv `darkcloud-ps2recomp-archiv`. Siehe CLAUDE.md-Abschnitt Dark Cloud.

Dark Cloud EU (SCES-50295) wird mit ran-j/PS2Recomp (lokal `..\PS2Recomp`) recompiliert. Stand 2026-11-30: Ghidra-Export + `ps2_recomp` laufen (27111 .cpp, 196 MB), Linken mit Runtime wird gebaut, nichts getestet.

- Ghidra 12.2 braucht JDK 25+, Emotion-Engine-Erweiterung v2.1.39 (R5900), Sprache `r5900:LE:32:default:default`.
- ELF hat Symbole (MWCC, C++-Namen), 4259 Funktionen laut Ghidra.
- `ps2_runtime` baut unter MSVC nur mit `__attribute__`-Shim (siehe CLAUDE.md), sonst Fehler in `gs_cpu_backend.cpp` / `ps2_gs_memory.cpp`.
- Retcomm-cmake kennt VS 18 nicht, VS-eigenes cmake 4.3 nutzen.
- Exportierte TOML: `ghidra_output` ohne `.csv`, manuell korrigiert.

**Why:** Overlays `DUN.BIN`/`TITLE.BIN` (ELF-Abschnitte `.reldun/.reltitle/.relmain`) liegen nicht im Hauptcode, der Spielcode dort fehlt in der Recompilation.
**How to apply:** Nach dem ersten Start prüfen, wie das Spiel die Overlays lädt (CD-Lesen, Relokation), dann separat analysieren/recompilieren. Siehe [[alundra-recomp-hinweise]] für das gleiche Overlay-Problem bei PSX.

**Stand 2026-11-30:** `darkcloud-recomp\build\Release\DarkCloud.exe <Pfad>\disc\SCES_502.95` baut (848 Unity-Pakete, ca. 25 min) und startet: ELF geladen, 9 IRX emuliert, `DATA.DAT` gefunden (Runtime nutzt den ELF-Ordner als Disc-Root, deshalb ganze ISO nach `disc/` entpackt, 1,8 GB), GS-/DMA-Aufrufe laufen. Ob ein Bild erscheint, ist ungeprüft (Lauf nur per Timeout). Chronicle (`..\Chronicle`, TheMoonPeople) ist eine Dekompilierung, unterstützt aber nur NTSC 1.02 und einen PAL-Prototyp (12.07.2001), die EU-Verkaufsdisc hat andere Hashes (TITLE.BIN/DUN.BIN); als Wissensquelle nutzbar (`docs/LOADING.md`, `PC.md`).

**Stand 2026-11-30 (abends):**
- Erster Bildschirm = Sprachwahl (TIM2 640x448 T8 per CT32-Upload, GS rendert halbhoch 640x224 im Feldmodus). Die Texturdekodierung der Runtime stimmt (gegen Chronicle-Referenz `Conv8to32` geprueft), das "Rauschen" ist Dithering der Quelldatei. Fehler war nur die Anzeige: Feldausgabe (<320 Zeilen) wurde nicht vertikal verdoppelt -> lokaler Fix in `PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` (aspectY=2, Bilinear, Fenster 640x480).
- Nach Sprachwahl + Memory-Card-Dialog (X, X) ruft `main` (0x141060) Overlay-Code ab 0x1DBF180 (TITLE.BIN id 1, DUN.BIN id 2, MWo3-Format, Datei liegt linear ab 0x1DBF180: Text, danach .data inkl. sinit-Code). Loesung: `tools/make_overlays.py` (synthetische ELFs + CSV aus ELF-.symtab, Sektion 6/8) -> `config_title.toml` / `config_dun.toml` -> `ps2_recomp` -> `output_title/`, `output_dun/` -> `python tools/make_overlays.py finalize` (overlay_table.cpp). Runtime: `PS2OverlayTable` + `ps2SetActiveOverlay` (ps2_runtime.h/.cpp), Hook auf `mwOverlayInit` (0x122DE0) in `src/darkcloud_overrides.cpp` waehlt Tabelle nach Overlay-ID. CMake: Objekt-Libraries DarkCloudOv_title / _dun.
- Ergebnis: Overlay TITLE laeuft, 3D-Szene wird in den Framebuffer gezeichnet, aber verzerrt/dunkel, Fenster schwarz. stderr zeigt viele "[VU1 reserved lower]" mit Muellbefehlen (0xfffffffb, Float-Daten als Code) -> VU1-Mikroprogramm-Upload/Ausfuehrung der Runtime fehlerhaft. Naechster Schritt: VU1/VIF1-MPG-Pfad untersuchen (`ps2_vif1_interpreter.cpp`, `vu/`).
- Debug-Helfer in der Runtime (nur per Env/Datei): `PS2X_TEXDUMP=1` (texdump_N.ppm, xfer_*.bin, [xfer]-Log), Datei `vram.req` im Arbeitsordner -> `vram.bin` + `vram_ct32.ppm`; Stack-Heuristik `[run:bt]` im Tick-Log. Testskripte (Tasten per keybd_event, Screenshots): `%TEMP%/dcs/play.ps1`. Eingabe: X = Bestaetigen, Pfeiltasten.

**VU1 Branch-in-Delay-Slot (2026-11-30):** PS2Recomp/ps2xRuntime/src/lib/vu/ps2_vu1_core.cpp (run-Schleife): Sprung im Delay-Slot eines Sprungs nimmt jetzt erst Ziel 1 fuer eine Instruktion, dann Ziel 2 (vorher ging Ziel 1 verloren, VU1 lief hinter das E-Bit). Gebaut, Lauf 60 s ohne [vudbg]-Meldung; Spiel steht danach in Schleife pc 0x12d1d4..0x12d200 (gif=0, vif=0), Ursache offen. Debug: PS2X_VUDBG=1, Start nur mit ELF-Pfad als argv[1] (disc\SCES_502.95).

**Stand 2026-11-30 (spaet, Sitzung 2):**
- **WaitVSync-Hang geloest:** Das Spiel wartete in `WaitVSync__Fi` (0x12D1B0) per Busy-Loop auf den VSync-Zaehler (gp-0x73E0, vom GS-VSync-Callback 0x12C190 hochgezaehlt). Der EE-Zyklenzaehler der Runtime lief dabei so langsam, dass VBlank nur ~10 Hz kam. Fix: Override `waitVSyncHook` in `src/darkcloud_overrides.cpp` (`runtime->eeWaitVSyncTicks(1, 0x12D1B0)`, solange Zaehler == a0). Jetzt 60 Hz, Spiel laeuft weiter.
- **Eingabe-Test:** Tastatur per keybd_event erreicht das Fenster nicht zuverlaessig. Neue Test-Hilfe in `PS2Recomp/.../Pad.cpp`: `PS2X_PADAUTO="400,10"` drueckt Kreuz periodisch (Port 0). Skript `%TEMP%/dcs/auto.ps1` startet mit PADAUTO und macht Screenshots. Damit: Sprachwahl -> Overlay TITLE (id 1) laedt, 3D-Szene wird gezeichnet, aber nur diagonale Linien (VU1 liefert falsche Geometrie).
- **VU1-Spur:** Mit `PS2X_VUDBG=1` laeuft ein Mikroprogramm nach Branch 0x438 (`B` -> 0x468) in Muell (Float-Daten statt Code bei 0x468; Reserved-Instruction). `PS2X_MPGDBG=1` (neu in `ps2_vif1_interpreter.cpp`) zeigt MPG-Uploads: Programm wird in 256er-Bloecken nach 0x320, 0xB20, 0x1320, 0x1B20, 0x2320 geladen; 0x0..0x31F und 0x468 stammen aus keinem dieser MPGs -> Verdacht: es fehlt ein MPG-Upload fuer 0x000-0x31F (Code ab 0x8..0x470 laeuft aber) bzw. ein Upload mit dest 0x692f8 (imm ohne 0xFFFF-Maske? count=254) landet falsch. Naechster Schritt: MPG-Dest maskieren (`imm & 0xFFFF`), pruefen warum dest=0x692f8 entsteht (imm vermutlich nicht maskiert, VIFcode-Feld falsch dekodiert / Stream verschoben).
- Weitere Debug-Env der Runtime (nur Stderr): `PS2X_IRQDBG`, `PS2X_DMADBG`, `PS2X_PADDBG`, `PS2X_MPGDBG`.

**VIF1-Stream-Fix (2026-11-30, Sitzung 3):** Ursache der VU1-Garbage/`dest=0x692f8` gefunden: `processVIF1Data` (PS2Recomp `ps2_vif1_interpreter.cpp`) behandelte nach einem DIRECT, dessen GIF-IMAGE-Tag mehr Daten ankuendigt, den rohen Stream als Pixeldaten und verschluckte dabei das naechste VIFcode (DIRECT) -> Stream verschoben. Fix: Pending-IMAGE-Reste werden nur noch im Payload eines folgenden DIRECT/DIRECTHL verbraucht. Danach: keine `[VU1 reserved lower]`-Meldungen, nur noch gueltige MPG-Ziele (0x0/0x320/0xb20/0x1320/0x1b20/0x2320). Grafik danach noch nicht visuell geprueft. Neues Build-Verzeichnis `darkcloud-ps2recomp-archiv/build2` (alter Cache zeigte auf `darkcloud-recomp/build`; Configure mit `-DCMAKE_CXX_FLAGS="/FIC:/ps2shim/msvc_attr_shim.h /EHsc /DWIN32 /D_WINDOWS"`). Debug-Env `PS2X_VIFCMDDBG=1` loggt VIFcodes (Bereich fest im Code).
