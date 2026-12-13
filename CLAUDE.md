# RecompDev – Static-Recompilation-Projekte (PSX, SNES, ...)

Der Nutzer schreibt Deutsch: Antworten auf Deutsch. Stand: 2026-11-26.

Jedes Projekt hat sein eigenes Framework als Submodul im Projektordner: PSX nutzt `psxrecomp/`, SNES nutzt `snesrecomp/` (+ `recomp-ui/`). Weitere Plattformen kommen später: dann hier eine Zeile in der Tabelle und einen eigenen Abschnitt ergänzen. "Gemeinsamer Workflow (PSX)" und die PSX-Spielabschnitte gelten nur für PSX-Projekte, der Terranigma-Abschnitt nur für SNES.

| Projekt | Ordner | Plattform | Serial / ROM | Stand |
|---|---|---|---|---|
| Alundra (DE) | `alundra-recomp` | PSX | SLES-01256 | 16:9, HUD-Ecken, Wolken, weicher Kartenrand fertig |
| Breath of Fire III | `bof3-recomp` | PSX | SLES-01304 | 16:9 fertig, bestätigt |
| Breath of Fire IV (EU) | `bof4-recomp` | PSX | SLES-03552 | gebaut, ungetestet, kein Widescreen |
| Legend of Dragoon (DE, 4 CDs) | `lod-recomp` | PSX | SCES-03045 | 16:9 im Kampf fertig |
| Terranigma (DE, Rev 1) | `terranigma-recomp` | SNES | `Terranigma (Germany) (Rev 1).sfc`, HiROM, kein Coprozessor | gebaut, siehe SNES-Abschnitt |
| Illusion of Time (DE, Rev 1) | `illusionoftime-recomp` | SNES | `Illusion of Time (Germany) (Rev 1).sfc`, HiROM, kein Coprozessor, CRC32 4bd8e60b | gebaut (Debug), Boot ungetestet |
| A Link to the Past (DE) | `alttp-recomp` | SNES | `Legend of Zelda, The - A Link to the Past (Germany).sfc`, LoROM, kein Coprozessor, CRC32 6a6c2091 | gebaut (Debug), Intro+Titel laufen, 16:9 offen |
| Dark Cloud (EU) | `darkcloud-recomp-nativ` | PS2 | `Dark Cloud.iso` in `C:\Discs\DarkCloud`, SCES-50295, ELF `SCES_502.95` | seit 2026-11-30 auf `ps2-native-recomp` (bootet, Grafik ungeprüft, Mods geplant: Widescreen, 60 fps) |
| Majora's Mask 3D (EU) | `3dsrecomp` + `zakuro` | 3DS | `Legend of Zelda, The - Majora's Mask 3D (Europe) (En,Fr,De,Es,It) (Rev 1).3ds` in `C:\Roms`, Title-ID 0004000000125600 | läuft (Zakuro + recompilierte DLL) |

Projekt-Memory (Status, Erkenntnisse): `docs/memory/` (Index `MEMORY.md`), neue Erkenntnisse dort ablegen.

Weitere Doku in `docs/`: `ALUNDRA_WIDESCREEN_HANDOFF.md`, `BREATH_OF_FIRE_3_WIDESCREEN_HANDOFF.md`, `PAL_ZU_60HZ.md`, `PSX_SPIEL_PORTIEREN.md`, `alundra-dialogbox-plan.md`.

## Gemeinsamer Workflow (PSX)

**Testen (Nutzerwunsch, 2026-11-22):** Vorerst nur das Debug-Build bauen und testen (`build-debugtools`, mit `-DPSX_DEBUG_TOOLS=ON`). Der Nutzer spielt damit auch zwischendurch, um Bugs zu finden. Das Release-Build nur auf Nachfrage neu bauen.

**Build** (Git Bash). Toolchain auf den PATH, dann:
```
export PATH="$HOME/.local/share/retcomm/toolchains/cmake-clang-v1/1.0.14/bin:$PATH"
python psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . --build-dir build-release --no-pgo
```
- Debug-Build: `--build-dir build-debugtools --cmake-extra=-DPSX_DEBUG_TOOLS=ON` (ohne den Extra bleibt das GPU-Ring leer, `gpu_frame_dump` liefert nichts).
- Vor dem Rebuild `taskkill //F //IM <Spiel>.exe`.
- "Generate failed" nach "Generate complete" ist harmlos.
- **Neue Hook-Sites** (`[recompiler] mod_instruction_sites` in `game.toml`, `[widescreen.cull]` usw.) brauchen `generate`; ein Rebuild allein ignoriert sie stillschweigend. Das dauert einige Minuten, bei BoF3 über 10 Minuten. Reine Plugin-Änderungen brauchen nur einen Rebuild (~2 Minuten).
- Neues Plugin: in `CMakeLists.txt` per `target_sources(psx-runtime PRIVATE .../mods/xyz.c)` eintragen. Features und Plugins stehen im Manifest `mods/preloaded/packages/<id>/1.0.0/manifest.toml`.
- Instruction-Hook: `psx_mod_register_instruction_plugin(id, adresse, instruktionswort, fn)`. Läuft direkt vor der Instruktion, das Wort muss mit dem RAM übereinstimmen. Kann Register und Daten ändern, aber den PC nicht umlenken.
- Features lassen sich in `build-*/mods/state.toml` ausschalten: `[[feature]]` mit `id = ...` und `enabled = false`.

**Debug-Workflow:** `cd build-debugtools; PSX_DEBUG_SERVER=1 ./<Spiel>.exe --debug-port 4370`. Der Server steht nach ~15 s, der Nutzer lädt den Spielstand von Hand. Client: `python psxrecomp/tools/debug_client.py <cmd> k=v`.
- `gpu_ring_stats` (newest_frame), `gpu_frame_dump frame=N` (Einträge mit op/src/ot/w; abwechselnde Frames können leer sein), `screenshot_wide_hires path=...` (per Read ansehbar), `screenshot_file` (4:3 nativ), `vram_peek x= y= w= h=`, `read addr len`, `disasm addr= count=` (Hauptprogramm-Code, JSON mit `lines[].text`).
- `wtrace_add lo hi` / `wtrace` / `wtrace_del 0`: Write-Trace, Ring nur 256 Einträge, nach Adresse filtern, zuerst die alten Boot-Watches löschen. Runtime-interne Schreibzugriffe werden nicht getrackt.
- Keine riesigen Ausgaben ausgeben (Zähler statt Listen).
- 4:3 zum Vergleich: Feature `widescreen` per `state.toml` abschalten (Original als `state.toml.orig` sichern).

**CHD-Discs:** kein `chdman`. libchdr bauen (`ninja chdr` in `psxrecomp/recompiler/build`), dann `python tools/psx_chd.py <chd> --extract <dir> --no-hash` bzw. auf `.cue` + `.bin` umwandeln. `setup_project.ps1` prüft nur `.cue`. Nicht zwei `setup_project.ps1` parallel laufen lassen, mit `-ExecutionPolicy Bypass` und `-NoBuild` starten.

**PAL → 60 Hz:** `psx_video_timing.c` erzwingt in allen vier Projekten standardmäßig NTSC-60-Hz-Timing. `PSX_FORCE_60HZ=0` stellt 50 Hz wieder her. Das Spiel läuft dadurch ~20 % schneller (so gewollt). Doku: `docs/PAL_ZU_60HZ.md`. Debug-Builds wurden dafür nicht neu gebaut.

**Widescreen-Grundlagen:**
- Der Runtime erzwingt 4:3 aus der toml. Nur ein vertrauenswürdiges Mod-Plugin kann mit `psx_mod_set_fixed_display_aspect(16, 9)` 16:9 aktivieren (Manifest `format_version = 11`).
- 3D-Spiele: `[widescreen] gte_game_mode = true` plus Cull-Sites. 2D-Spiele: `full_2d = true`, NICHT `gte_game_mode`.
- Cull-Sites für Bildschirm-X im Hauptprogramm suchen, nicht nur in Overlay-Captures.
- Für 2D-PSX-Spiele: Kachel- oder Cull-Schleife per `wtrace` auf ein Kachelpaket finden. Schleifen auf die Kartenbreite begrenzen statt Randspalten zu klonen. Wenn ein Grafikfehler nur in 16:9 auftritt, Pakete von 4:3 und 16:9 bei gleicher Kamera vergleichen und RAM-Tabellen prüfen, bevor man die Hooks verdächtigt.

---

## Terranigma / SNES (`terranigma-recomp`)

Framework: `snesrecomp/` (RetroPortingToolkit, Submodul), Launcher `recomp-ui/`. Doku im Framework: `snesrecomp/docs/GETTING_STARTED.md`, `GAME_PROJECT_SETUP.md`, `DEBUG_ROUTES.md`, `LUA_TCP.md`. ROM: `C:\Roms\Terranigma (Germany) (Rev 1).sfc` (nicht im Repo, `rom.cfg` zeigt per absolutem Pfad darauf). Spiel-Glue: `src/game_rtl.c`. Analyse-Eingaben: `recomp/symbols.toml`, `recomp/bank*.cfg`. `src/gen/` ist generiert, nie von Hand editieren.

**Toolchain (anders als PSX):** VS 18 mit C++-Workload, Rust (`cargo`), CMake, Git Bash. In neuen Terminals den PATH neu laden (winget ändert nur den Windows-PATH).

**Build** (PowerShell, im Projektordner):
```
& 'C:\Program Files\Git\bin\bash.exe' tools/regen.sh    # nur nach Änderung an recomp/*
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --parallel          # oder Debug / RelWithDebInfo
```
- Vor dem Rebuild `Get-Process TerranigmaSNESRecomp | Stop-Process`. EXE: `build\Release\TerranigmaSNESRecomp.exe`. Der Launcher wartet auf **Play**.
- Kein eigenes `build-debugtools`: Debug-Config nutzen. Debug-Werkzeuge des Frameworks: TCP-Debug-Server (`snesrecomp/tools/sneslib`, Port 4377), Lua (`-DSNESRECOMP_ENABLE_LUA=ON`, `SNESRECOMP_LUA_PORT`), Trace-Env-Variablen (`SNESRECOMP_WRAM_TRACE_FILE` usw.), `snesref` / `snes_cosim.py` als Referenzvergleich. Ob der Debug-Server im Terranigma-Build aktiv ist, noch nicht geprüft.
- Nach Verschieben des Projektordners `build/` löschen (feste Pfade im CMake-Cache).

**Region/PAL:** Die DE-Fassung ist PAL und zeigt sonst "This game pak is not designed for your Super Famicom or Super NES". Lokaler Patch im Submodul `snesrecomp`: `g_snes_ppu_report_pal` (`runner/src/snes/ppu.c/.h`, `$213F` Bit 4), gesetzt in `GameInitialize()` in `src/game_rtl.c`. Der Patch liegt NUR im Working Tree des Submoduls (nicht committet, kein Fork). Takt bleibt NTSC 60 Hz, das Framework hat keinen PAL-Timing-Modus.

**Stand (2026-11-26):** Spiel bootet und ist spielbar (Nutzer bestätigt). Debug-Build läuft. **16:9 in Arbeit:** Mod-Paket `terranigma.widescreen` (`mods/preloaded/packages/`, Plugin `src/terranigma_widescreen.c`, 398x224 PPU-Frame, Option `edge_policy`, Env-Override `TERRA_WS`), Menü mit `clamp` bestätigt; Spielwelt (Welt, Kartenrand, Räume, NPCs außerhalb 4:3) mit `TERRA_WS=natural` bestätigt, BG3-Randstreifen offen (Details `docs/memory/terranigma-widescreen-status.md`). Doku: `docs/TERRANIGMA_WIDESCREEN_HANDOFF.md`. Debug-Server (Port 4377) nur mit `-DSNESRECOMP_ENABLE_TRACE=ON` im Build. Zweiter lokaler Submodul-Patch: `ppu_read` ohne `assert` im Default. GitHub: Benexdrake/Terranigma-Recomp, Submodul im Meta-Repo.

---

## Illusion of Time / SNES (`illusionoftime-recomp`)

Angelegt 2026-11-26 mit `snesrecomp/tools/new_project/setup_project.ps1` (1 Spieler, kein Netplay/GitHub). Gleiche Toolchain und Build wie Terranigma. ROM: `C:\Roms\Illusion of Time (Germany) (Rev 1).sfc` (per `rom.cfg`). Exe: `build\Debug\IllusionOfTimeSNESRecomp.exe`. PAL-Patch wie bei Terranigma: `patches/snesrecomp-pal.patch` (per `bash tools/apply_framework_patches.sh`, noch nicht in CMake eingebunden), `GameInitialize()` in `src/game_rtl.c` setzt `g_snes_ppu_report_pal`. Stand (2026-11-26): Boot bestaetigt (Intro, Titel, Menue, Schule, Feld laufen). **16:9 Grundgeruest:** Mod-Paket `illusionoftime.widescreen` (`mods/preloaded/packages/`, Plugin `src/illusionoftime_widescreen.c`, 398x224, Option `edge_policy` = clamp/mirror/repeat, Env `IOT_WS`), Aufruf in `GameDrawPpuFrame`, Breite in `main.c`. Feldszenen: Randspalten aus dem Spiel-Builder `$C2:B6A6` (offline per Snapshot, Details `docs/memory/illusionoftime-widescreen-status.md`) + Objekt-Cull-Hooks; sonst `clamp`. Patch `patches/snesrecomp-pal.patch` enthaelt auch den `cart_readHirom`-Assert-Fix. Debug-Build mit `-DSNESRECOMP_ENABLE_TRACE=ON`, Debug-Server Port 4377 (Start per ROM-Argument ueberspringt den Launcher).

---

## A Link to the Past / SNES (`alttp-recomp`)

Angelegt 2026-11-27, Toolchain und Build wie Terranigma. Framework auf 7b3461a0 gepinnt (neueres braucht zlib). Intro (Triforce-Thread) in `src/game_rtl.c` gelöst, Intro und Titel laufen, Details, Referenz-Repo mstan/ZeldaAlttPSNESRecomp und Plan: `docs/memory/alttp-recomp-setup.md`. Ziel: 16:9, Kamera/Seitenrand nicht über die Karte hinaus. 16:9-Grundgerüst steht (Paket `alttp.widescreen`, 398x224, clamp, getestet in Haus-Innenraum), `natural`-Ränder/Cull offen. UI-Layout (2026-11-27, Option `hud_layout`, `ALTTP_HUD=classic`): Magic + Herzen links, Zähler mittig, Item-Box rechts, Etagenanzeige K1 unter den Herzen, per lokalem Framework-Patch `PpuSetWidescreenHudLayout` (`patches/snesrecomp-pal.patch`), Details in `docs/memory/alttp-recomp-setup.md`.

---

## Dark Cloud / PS2 (`darkcloud-recomp-nativ`)

Seit 2026-11-30 auf dem Framework **ps2-native-recomp** (`..\ps2-native-recomp`, eigener Fork Benexdrake/ps2-native-recomp = `origin`, Original exoteric33 = `upstream`, Arbeitsbranch `darkcloud`, lokaler Checkout, kein Submodul; Widescreen und 60 fps entstehen dort als Mod, Toolchain unter `tools/portable`). Das Projekt `darkcloud-recomp-nativ` ist dünn: `play.cmd` (Start), `rebuild.sh` (Runtime + ps2run neu bauen), `patches/` (lokale Runtime-Fixes), `mods/` (leer, geplant Widescreen per pnach und 60 fps), `README.md`. Spielordner mit Disc, generiertem Code und Logs: `ps2-native-recomp/games/Dark-Cloud` (gitignored), Build `ps2-native-recomp/build/native-Dark-Cloud/ps2run.exe`. Komplett neu: `bash scripts/port.sh Dark-Cloud "C:/Discs/DarkCloud/Dark Cloud.iso" --native-only` (ca. 1 Min). Logs: `games/Dark-Cloud/logs/`. Die Runtime liegt separat in `build/runtime-native-*`: erst dort `ninja ps2runtime`, dann in `build/native-Dark-Cloud` `ninja ps2run`.

**Lokaler Runtime-Fix:** `runtime/src/iop/sif.cpp`, FILEIO-Open mit Pfad bei +8 (Dark Clouds `sceOpen`), Kopie `darkcloud-recomp/patches/fileio-open-path-at-8.patch`, im Fork committet (Branch darkcloud, 406ea07). Ohne ihn endet das Spiel nach ~17 Frames. Stand: bootet, `DATA.HD2`/`TITLE.BIN` werden geöffnet; Titel, Dungeon und Grafik noch nicht geprüft.

**Zweiter Runtime-Fix (2026-11-30):** Dungeon-Eintritt stürzte ab (`open cdrocdrom0:\DUN.BIN` -> -2, danach Sprung auf 0x0). Dark Cloud lässt bei +4 Stack-Müll ("cdro") vor dem Namen bei +8; `ee_open_name_at4()` in `sif.cpp` bevorzugt jetzt einen bekannten Gerätenamen. Patch `darkcloud-recomp-nativ/patches/fileio-open-name-known-device.patch`, im Fork committet (Branch darkcloud, 406ea07). Test per `--load-state newest --press 17440:cross:5`: DUN.BIN öffnet (fd 3), Overlay wird übersetzt, kein Absturz.

**Speed-Taste (2026-11-30):** F6 schaltet zwischen x1 und x4 (`PS2_SPEED=<2..16>` ändert den Faktor), Code in `ps2-native-recomp/host/window.cpp` (`g_speed`, `pace()`), im Fork committet (Branch darkcloud, 406ea07). Nur `ninja ps2run` in `build/native-Dark-Cloud` nötig (`rebuild.sh` scheitert an zwei `runtime-native-*`-Ordnern).

Altes PS2Recomp-Setup (ran-j, Ghidra, VU1-Grafikfehler) wurde am 2026-11-30 gelöscht (`darkcloud-ps2recomp`, Sackgasse); Details in `docs/memory/darkcloud-recomp-setup.md`.

---

## Nintendo 3DS / Majora's Mask 3D (`3dsrecomp`, `zakuro`)

Beide sind Submodule (fearkov/3dsrecomp, fearkov/zakuro), kein eigener Projektordner. Zakuro ist der 3DS-Emulator, 3dsrecomp erzeugt daraus eine recompilierte DLL (statt JIT), Nicht-Erkanntes läuft im Interpreter. ROM: `C:\Roms\Legend of Zelda, The - Majora's Mask 3D (Europe) (En,Fr,De,Es,It) (Rev 1).3ds` (entschlüsselt, nicht im Repo). Start: `zakuro <rom>` (installiert in `~\.cargo\bin`). Die DLL liegt unter `%APPDATA%\3dsrecomp\0004000000125600.dll` (Build-Zwischenstand in `%LOCALAPPDATA%\3dsrecomp\`), neu bauen: `3dsrecomp build <rom>` (ca. 10 Min, braucht C-Compiler) oder in Zakuro \"Recompile\". Einstellungen: `%APPDATA%\zakuro\settings.toml` (Vulkan, 3x Auflösung). Die gebauten Checkouts mit `target/` liegen als Geschwister `..\zakuro` und `..\3dsrecomp` (gleiche Commits wie die Submodule hier, die Submodule selbst sind unbebaut). Offen: Widescreen/Mods, Overrides (`3dsrecomp build --overrides`, Doku `3dsrecomp/docs/overrides.md`).

---

## Alundra (`alundra-recomp`)

Release: `build-release\Alundra.exe`, Debug: `build-debugtools\Alundra.exe`. Beide enthalten alle Funktionen unten (Stand 2026-11-21 16:02). Disc: `C:\RecompDev\Alundra (DE).chd`, umgewandelt nach `C:\Discs\Alundra\Alundra.cue` + `game.bin`. Boot `SLES_012.56`, Entry 0x800360F4. Das Disc-File `SLES_012.56` stimmt NICHT mit dem RAM zur Laufzeit überein, nicht für statische Lookups nutzen. Statischer Code liegt in `build-debugtools/cache/tmp/*/out/overlay_8002A000.psx_full.c` (`generated/SLES_012.56_full_*.c` ist falsch). Ältere Details: `docs/ALUNDRA_WIDESCREEN_HANDOFF.md`.

Code: `mods/alundra_widescreen.c` (Widescreen, Feature `widescreen`, Plugin `alundra.widescreen`), `mods/alundra_hud.c` (HUD, Feature `hud_corners`, Plugin `alundra.hud`). Backups: `mods/alundra_widescreen.c.pre_diag`, `.bak2`.

**Ungetestet:** Sprite-/Objekt-Pop-in, Menüs, Dialoge mit neuem HUD, FMV, Audio, Save/Load, Kantenquad auf anderen Karten. Innenräume haben evtl. andere Kartenbreite als 52 (`ALU_MAP_COLS` ist fest 52). Das Release-Exe hing einmal beim ersten Start (kein Fenster, 0 % CPU, Debug startete normal), noch einmal prüfen.

### 16:9 Kacheln
Reines 2D-Kachelspiel, also `full_2d = true`. Kachelschleife im Hauptprogramm 0x8002CE..0x8002D440 (24x16-Sprites, Befehl 0x65, jetzt 21 Spalten, private X-Tabelle in Expansion-1-Mod-Speicher), verbreitert über Instruction-Hooks. `gpu` Debug zeigt `ws.active 0` auch wenn es klappt; `present_native_43` prüfen (0 = 16:9). Kachelpuffer: s0 = 0x800DD878 + 13600*Parität, 12000 B (600 Pakete à 20 B). Paketlayout: base = ptr-13, +4..6 rgb, +7 cmd, +8 x s16, +10 y, +12 u, +13 v, +14 clut. Kacheln werden zeilenweise per Head-Insert in OT-Slots eingetragen, OT-Basis bei sp+0x58.

Nützliche Adressen: Kamera X/Y 0x800E4328/32C, Karten-Zeilenbasis-Pointer 0x800DD86C (Einträge 8 B, Zeilen 416 B, 60 Zeilen, Extras-Pool bei ptr+26500), Farbpalettentabelle-Pointer 0x800E4320, Kachel-Frame-Tabelle 0x800E42F0 (7 B pro Seite).

### Kartenrand
Karte 52 Spalten breit (Kamera X max 927). Spaltenzahl in den Hooks 0x8002CED0 / 0x8002CF04 wird auf `52 - first_col` begrenzt, jenseits des Rands ist es schwarz (bestätigt). Vom Nutzer abgelehnt: Randspalte klonen (Streifen) und Klon per Sprite-Modulation ausblenden. Sites 0x8002D150 / 0x8002D220 / 0x8002D390 stehen noch in `mod_instruction_sites` (für Paket-Hooks ohne Regen nutzbar; bei der nächsten Regen entfernen, wenn unbenutzt).

### Weicher Kartenrand (fertig, bestätigt)
Pro Kartenseite ein Gouraud-Semitrans-Quad (cmd 0x3A, davor E1 0xE1000040, subtraktiv B-F), Breite `ALU_EDGE_W` = 28 px, Farbe 0xFF am Rand → 0 nach innen, y 0..240. Hook `alundra_after_tiles` auf Site 0x8002D444. Quad wird in OT-Slot 959 head-eingefügt (über der Welt, unter Wolken und HUD). Pakete (2 x 64 B) in 128-B-`psx_mod_alloc_gpu_dma_memory`-Arena, jeden Frame neu geschrieben. Kartenrand-Bildschirm-X = -camX (links) bzw. 52*24-camX (rechts), Quad wird übersprungen, wenn außerhalb des Bildes. Die alte gestufte Kachelmodulation ist über `ALU_EDGE_TILE_SHADE 0` aus (Nutzer fand die Stufen hässlich). Stellschrauben: `ALU_EDGE_W`, `ALU_EDGE_DARK`, `ALU_EDGE_SLOT`.

### Wolken/Schatten-Overlay (fertig, bestätigt)
Verbreitert über Hooks 0x8005C538 / 0x8005C5F4 / 0x8005C4E8 in eine 28-KB-GPU-DMA-Arena (Makro `ALU_CLOUD_WIDEN 1`, 0 schaltet Arena und Hooks ab). Originalpuffer: zwei Display-Buffer 0x80187A58 / 0x8018A4D8 (5440 B pro Layer), Auswahl per Flag 0x8018CF5C, Pointer-Ablage 0x80181BE0 durch 0x8005C8B8.

### Speicher-/Laderaum-Wolken (fertig, flackerfrei bestätigt)
Diese Szene nutzt NICHT die Routine 0x8005C294 (Overlay nicht geladen, die Hooks oben sind dort irrelevant). Der Nebel besteht aus 6 Semitrans-Sprite-Streifen (cmd 0x66, 64x128, y=0x78, Texturperiode 320 px = 5 Streifen, k=0..4, Streifen k=4 auf Texpage E1 0x1D, die anderen 0x1C), gezeichnet über die generische Objektzeichenfunktion im Hauptprogramm (Schreibzugriffe 0x80025FFC..0x80026048, 20-B-Pakete in zwei Puffern 0x801572D0 / 0x80159550, E1-Paket s1 separat). Originale sind immer 6 aufeinanderfolgende Streifen x_l+64i mit x_l in [-64,0), deckten also nur 4:3 ab. Fix: Hook `alundra_cloud_strip` auf Site 0x800262EC (Wort 0x8FBF008C, direkt nach dem letzten OT-Link; fp = Objekt, s0 = Sprite-Paket, s1 = E1-Paket, OT-Basis bei 0x8015AE90, Slot = fp.s16[4]*4+0x70, nur wenn fp+8 == -1) fügt um ±320 px verschobene Kopien für Streifen mit 0<=x<64 (Kopie bei x+320) und 192<x<256 (Kopie bei x-320) hinzu, nur wenn sichtbar (View-Margin). Erste Version mit x<=64 / x<=256 doppelte einen Streifen einen Frame pro ~3,5 s (Flackern am Rand). Der Kantenquad wird in diesem Raum nicht gezeigt (nicht nötig).

### HUD in Bildschirmecken (fertig, bestätigt "Sehr gut", 2026-11-21)
Eigenes schaltbares Feature `hud_corners` (Plugin `alundra.hud`, Datei `mods/alundra_hud.c`, Manifest `mods/preloaded/packages/alundra.enhancement.widescreen/1.0.0/manifest.toml`, Eintrag in `CMakeLists.txt`). Sites in `game.toml`: 0x8004C0C0 (pre, Wort 0x00003021) und 0x8004C220 (post, Wort 0x8E03827C).
- HUD-Pakete liegen in einem statischen GPU-Puffer 0x80175D00..0x80176700 (zwei Paritäten, OT-Slots 0..4), gebaut jeden Frame von der Routine bei ~0x8004C0C0 aus der HUD-Basis (0x800A8258 x, 0x800A825A y; = 0,16).
- Post-Hook scannt den Puffer (0x65/0x64-Sprites mit n=4, 0x3B-Quads mit n=8) und verschiebt nach Gruppe anhand des Original-x: x<0x70 Item-Slots → linker Rand, y+176 (unten); 0x70<=x<0xF0 Herzen und "10/10"-Glyphen → x-104-Margin, oben; x>=0xF0 Gilder → x+Margin, y+192 (rechts unten).
- Pre-Hook (und Anfang des Post-Hooks) macht die Verschiebung pro Paket über eine Record-Tabelle rückgängig, nur wenn Vertex 0 noch den verschobenen Wert hat.
- Bug (behoben): Die Glyphenpakete von "/10" werden nicht jeden Frame vom Spiel neu geschrieben. Das Zurücksetzen muss wertgenau sein, sonst werden sie doppelt verschoben (landeten dann unten links bei den Items).
- Menü-Slide (2026-11-21, bestätigt): Beim Öffnen des Start-Menüs gleitet die HUD-Basis (0x800A825A) von 16 nach -41. Post-Hook blendet das HUD aus (dy -400), solange die Basis-Y != 0x10 ist, sonst erschien es kurz doppelt.
- 10-HP-Stein (fertig, bestätigt, 2026-11-21): Das Spiel fasst 10 HP zu einem großen Stein zusammen (Sprite 0x65, u=96 v=40, clut 31186). Er sitzt oben links über den kleinen HP-Punkten (`ALU_HUD_STONE_Y`), die "/N"-Glyphen (clut 31058, x<0xF0) sind ausgeblendet. Erkennung über die Textur, nicht über die Position.
- **Startzustand-Falle:** Bis zum ersten Start-Menü schreibt das Spiel HUD-Pakete an anderen Positionen (Stein bei 51,192; 6. Herz-Spalte und "/N" bei x=3). Das war schon zweimal die Ursache für Fehlplatzierungen. HUD immer frisch testen (neu starten, laden, Start NICHT drücken), Pakete per Textur erkennen. Details in `docs/memory/alundra-hud-stein-startzustand.md`.
- Schalter: `build-*/mods/state.toml`, `[[feature]] id = "hud_corners"`, `enabled = false`. Der Schalter selbst ist noch nicht getestet. Menüs und Dialoge mit dem HUD ungetestet.

### Grüne-Blöcke-Bug (gelöst, Ursache unklar, 2026-11-21)
Dunkelgrüne 24x16-Blöcke in Baumkronen. Ursache: Kachel-Tabelleneinträge (Page, u, v bei 0x800DCD28 + id*3; IDs 0x4f und 0xA4 bei 0x800DCE15 / 0x800DCF14) wurden in u/v überschrieben durch `SH 1` des OT-Flag-Arrays des Spiels (0x800DC5A8 + a2*2, 960 Einträge), das über sein Ende hinaus indiziert. NICHT durch die Kachel- oder Wolken-Hooks verursacht (per Abschalten verifiziert), trat nur in manchen Läufen auf (evtl. Lade-Race oder alter automatisch gespeicherter Debug-Zustand). Schnelltest: `read 0x800DCF10 8` → `0001480001600001` korrekt, `...0100...` kaputt. Falls es wiederkommt: herausfinden, wer ins Flag-Array schreibt (Index >960 heißt Page-Byte 255 oder Zeile >59).

### Debug-Hinweise Alundra
- Wenn `gpu_frame_dump` nur ~50 Einträge pro Frame zeigt, sind das trotzdem die echten Pakete. Den Schreiber per `wtrace_add` auf die Paketadressen finden (Paketadressen per RAM-Scan in 64-KB-Blöcken über 2 MB finden).
- Im Dump hat jeder Eintrag `ot` (OT-Slot); Welt liegt in Slots ~721..954, HUD in 0..4. `pc` im Dump ist nur der DMA-Walker, nicht der Schreiber.
- Wenn eine Packet-Position nach einem Hook "driftet", prüfen, ob die Routine das Paket wirklich jeden Frame neu schreibt.

### Kantenquad dunkle Kacheln + Spielstand-Ladezeit (fertig, bestätigt, 2026-11-21)
- Kantenquad: `alundra_tiles_overlap` ignoriert rgb-0-Sprites und verlangt >=2 verschiedene helle Kacheln (clut|v|u) in der Quadzone, sonst kein Quad (schwarzer Balken in Raum mit Kamera X=0 weg). Ungetestet: Außenrand mit einheitlichem Gras.
- Spielstand laden: Das BIOS liest die ganze Memory Card sektorweise (~34 ms/Sektor, 2 Vblanks). Framework-Fix: `g_psx_card_read_activity` (`sio.c`) hält in `main.cpp` Turbo (`turbo_loads_active`) an, solange Sektoren gelesen werden. Gilt für alle Projekte nach Rebuild. Release + Debug gebaut.
- Profiling-Hilfe: `psxrecomp/tools/host_profile.py --port 4370 --exe <exe> --since SEQ` (Host-Sampler, SEQ ~ ms seit Start). Der Debug-Befehl `pc` existiert nicht.

### Ring-/Lichtmaske gestreckt (fertig, bestätigt, 2026-11-21)
Overlay aus 120 0x67-Streifen (4 px hoch) wird per Hook `alundra_mask_stretch` (Site 0x8005D5E0) durch um 4/3 gestreckte Quads ersetzt. Details: `docs/memory/alundra-ring-maske-stretch.md`.

### Mine / dunkle Räume (fertig, bestätigt, 2026-11-22)
Die Dunkelheit ist die Wolken-/Schattenschicht (0x7F-Sprites, nur 4:3 breit). Links/rechts erscheinen 90-%-Schwarz-Füllquads (subtraktiv, Slot 959), erkannt über Randspalten-Zählung in `alundra_cloud_loop`. Details: `docs/memory/alundra-mine-dunkel-fuellung.md`. Debug-Build gebaut, Release noch nicht neu gebaut.
Später (2026-11-22): `ALU_DARK_FILL_COLOR` jetzt 0x66 (~40 %). Mine-Raum 3 (Hash `0x56AA69AF`, Spalten 8..22, Füllung (8,8,0)) per Raumfarben-Switch, Details `docs/memory/alundra-raumfarbe-switch.md`. Nur Debug gebaut.

### Tor-Schatten (fertig, bestätigt, 2026-11-22)
Unter dem Tor erschien ein schwarzer Schatten-Kreis am Säulenfuß (Spiellogik: zweite Schatten-Definition im Spieler-Slot). Hook `alundra_shadow_part` auf Site 0x8002DDF4 klappt das Quad zusammen. Details: `docs/memory/alundra-tor-schatten.md`. Release + Debug gebaut.

### Kachelpuffer-Überlauf (fertig, bestätigt, 2026-11-22)
Im 16:9 liefen die 600 Kachelpakete des Spiels (0x800DD878 + 13600*Parität) bei zwei Ebenen über, zerstörte E1-Pool und Variablen, der GPU-Walker führte sie aus -> VRAM-Rauschen. Hook 0x8002CFD8 `alundra_tilebuf` legt beide Puffer in eine private Arena, Paketvorlage wird im Hook nachgeschrieben. Details: `docs/memory/alundra-kachelpuffer-ueberlauf.md`. Alte Save States laden nicht mehr. Nur Debug gebaut.

### Skelett-Raum ohne Randquads (fertig, bestätigt, 2026-11-22)
Räume `0x793D39CF` und `0x1B8E3013`: Kantenquads/Füllung flackerten bzw. sahen wie Blöcke aus, jetzt zeichnet der Mod dort am Rand nichts (`room_fill`), Hintergrund = Spiel-Clear (0,8,0). Spaltenlimit war falsch (Karte geht weiter). Details: `docs/memory/alundra-raum-hintergrund-clear.md`. Nur Debug gebaut.

### Schwarze 4:3-Balken (2026-11-23)
Feature `pillarbox` (`mods/alundra_pillarbox.c`): Raumliste, in gelisteten Szenen schwarze Seitenbalken in OT-Slot 959. Kein Cutscene-Flag gefunden. Details: `docs/memory/alundra-pillarbox-raumliste.md`. Nur Debug gebaut.

### Release 0.2.0 (2026-11-24)
USA-Fassung (SLUS-00553) als Windows-ZIP, Draft auf GitHub, Nutzer-getestet. Befehl, Stolpersteine und Identitaetsdateien: `docs/memory/alundra-release-0-2-0.md`. Der Arbeitsstand in `alundra-recomp` ist inzwischen US, nicht DE (`*.de_main` sind die DE-Kopien).

### Kamera-Begrenzung (fertig, bestätigt, 2026-11-26)
Feature `camera_clamp` (`mods/alundra_camclamp.c`, Hook 0x8002D1B8, Wort 0x3C04801F): Kamera X wird in 16:9 um den Seitenrand enger geklemmt, keine Sicht über den Kartenrand, in allen Räumen (Fallback 52 Spalten). Randverlauf entfällt in Dorf/Wald. Details `docs/memory/alundra-kamera-begrenzung.md`. Nur Debug gebaut.

### Offene Idee
`docs/alundra-dialogbox-plan.md`: Sprechboxen durch eigene Grafik und TTF-Text ersetzen (nur Plan, nichts implementiert).

---

## Breath of Fire III (`bof3-recomp`)

SLES-01304, 16:9 läuft (Kampf + Feld vom Nutzer bestätigt, 2026-11-20). Randlücken (schwarze Keile) behoben. Doku: `docs/BREATH_OF_FIRE_3_WIDESCREEN_HANDOFF.md`.
- `mods/bof3_widescreen.c` setzt 16:9, `game.toml`: `[widescreen] gte_game_mode = true`. Der Analyzer-`auto_screen_x` greift nicht, weil BoF3 die gepaarte `sltiu 0x140/0xE0`-Form nicht nutzt.
- Das Hauptprogramm hat Objekt-/Kachel-SX-Culls (`lhu SX; addiu +bias; andi 0xFFFF; sltiu W`, jeweils mit Y-Test gepaart): 0x8014C73C, 0x80153668, 0x80156344, 0x8015656C, 0x80156810, 0x80157CC4 (Fenster ~[-50..370], schmaler als 16:9 mit ~-53..373). Eingetragen in `game.toml` `[widescreen.cull] screen_x_sites`, Regen + Rebuild erledigt.
- Die Y-gepaarten `sltiu` bei 0x8014C758, 0x80153688, 0x80156360, 0x80156588, 0x80157CE4 sind NICHT X.
- Falls weitere Lücken: Hauptprogramm (`disc/SLES_013.04`, Text bei 0x80096800, Dateioffset 0x800) nach weiteren SX-Vergleichen (slti/sltiu mit anderen Immediates, bltz-Ketten) und RTP4/RTPT-Aufrufern (0x80156xxx-0x801581xx Kachelrenderer) absuchen.
- `ws_census` nimmt Positionsargumente (start end file). Backups: `game.toml.bak`, `CMakeLists.txt.bak`.
- Ungetestet: Weltkarte, Städte, Menüs, FMVs.

## Breath of Fire IV (`bof4-recomp`)
SLES-03552, Boot `SLES_035.52`, Entry 0x80136DA0, `build-release\BreathOfFire4.exe`, Disc `C:\Discs\BOF4\*.cue` (2 Tracks). Eingerichtet und gebaut am 2026-11-20, ungetestet, kein 16:9. 3D-Spiel: als nächstes gte_game_mode + Mod für festes Seitenverhältnis + screen_x-Cull-Sites wie bei BoF3.

## Legend of Dragoon (`lod-recomp`)
SCES-03045 (CD 2-4: SCES-13045/23045/33045), Boot `SCES_030.45`, Ladeadresse 0x80188888, Entry 0x801C0620, nur 73 Seeds (overlay-lastig, evtl. Seed-Arbeit nötig), `build-release\LegendOfDragoon.exe`. Discs in `C:\Discs\LOD\D1..D4`, `game.toml` hat von Hand `discs` + `disc_serials` (Schrägstriche, LF-Zeilenenden).
- 16:9 im Kampf bestätigt (2026-11-20), Randpolygon-Pop-in behoben: `mods/lod_widescreen.c` (setzt nur 16:9) + Manifest + `[widescreen] gte_game_mode` + `[widescreen.cull] slti_sites` (39x `slti x,193`) / `slti_lower_sites` (40x `slti x,-192`) im Kampf-Overlay 0x800CC..0x800DE (per `overlay_xref.py` über Captures gefunden). LoD zeichnet mit Zentrums-Ursprung, 384 breit, daher ±192. Overlay-Sites brauchen keine Spiel-Regen.
- Feldszenen: vorgerenderte scrollende Hintergrundstreifen (4-6 Kacheln à 128x256) bleiben 4:3 breit, schwarze Seitenränder bleiben (Nutzer wollte es so lassen). Stretch-Versuch (Kacheln per `gpu_ws_tag_background_prim` in einem List-Kick-Hook) füllte die Breite, erzeugte aber cyanfarbene CLUT-Artefakte; Referenzkopie `lod-recomp/analysis/lod_widescreen_backdrop_stretch.c.txt`.
- Ungetestet: Weltkarte, Städte, Menüs, FMV.

---

## PS4 (`psx2ps4recomp/`)
Baut aus einem PSX-Recomp-Projekt ein PS4-pkg, liest das PC-Projekt nur. Alundra läuft (pkg 1.23), als Nächstes BoF3. Anleitung für neue Spiele, Stand und Messwerte: `psx2ps4recomp/README.md`. Nutzerregel: nach jedem Durchlauf dort die Abschnitte "Games" und "History" nachtragen (auf Englisch). `ps4/`, `alundra-decomp/` und `docs/alundra-ps4-nativ/` sind abgelöst bzw. pausiert.
