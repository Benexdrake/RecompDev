---
name: ps4-port
description: PS4-pkg-Port (zuerst Alundra) - Nutzerentscheidung, Toolchain, Test-pkg, offene Punkte
metadata:
  type: project
---

**Aktuell (2026-12-13):** Projekt `psx2ps4recomp/`, Alundra pkg 1.23 vom Nutzer bestaetigt, naechstes Spiel BoF3. Anleitung: `psx2ps4recomp/README.md`. Alles darunter ist Vorgeschichte.

**Stand 2026-12-13:** Nutzer hat PS4 Pro, FW 11.02, GoldHEN. Will ein natives pkg (kein PS4-Linux), zuerst nur Alundra.

- Toolchain: OpenOrbis v0.5.4 in `~/.local/share/openorbis-0.5.4/x/OpenOrbis/PS4Toolchain`; Compiler = retcomm-clang. PkgTool braucht `DOTNET_ROLL_FORWARD=Major`, create-fself braucht `OO_PS4_TOOLCHAIN`.
- Test-pkg `ps4/probe/` (`bash build.sh`): Video, Pad, Audio, eigene Fiber-Umschaltung, pthread, /data, CPU-Bench (PC-Referenz 0,157 ms/Frame). Log `/data/recompdev/probe.log`. Auf der Konsole noch nicht getestet.
- Offen für den Port: Framework auf SDL2 + Software-Renderer (kein Desktop-GL), Overlays statisch statt zur Laufzeit kompiliert (`overlay_static_sources.cmake`), kein `makecontext` in OpenOrbis, Launcher weglassen, Pfade/Disc unter /data.

PS4-Probe auf Konsole bestaetigt: alles OK, 60 fps (CPU-Bench-Wert noch nicht notiert).

PC-Messung Debug-Build, Software-Renderer, `PSX_INTERNAL_RESOLUTION=native PSX_SUPERSAMPLE=1.0 --headless`: 4,4 ms CPU/Bild (Titel und Spielszenen gleich), 4x: ~18 ms. Profil: Runtime-Kern (psx_check_interrupts, dispatch) und Debug-Tracing dominieren, Rasterizer klein. Release-Build ohne Debug-Tools noch nicht gemessen.

**CPU-Messung 2026-12-13:** PS4-Probe 1,84 ms vs PC 0,157 ms = Faktor 12 (synthetisch, echter Code evtl. 4-6). PC-Build ohne Debug-Tools (`alundra-recomp/build-ps4ref`, Software-Renderer, 1x, warmer Overlay-Cache): Spielszene ca. 7 ms/Bild, Titel 3,8 ms. Profil Spiel: Rasterizer ~16-20 %, Interpreter ~15 %, keine einzelne grosse Stelle. 60 fps auf PS4 damit unwahrscheinlich; vorgeschlagen: Probe v2 mit echtem Rasterizer + recompiliertem Code vor dem Vollport.

**Probe v2 `ps4/bench/` (2026-12-13):** echter `gpu_sw_renderer.c` + kompletter rekompilierter Spielcode mit Ersatz-Runtime (`stubs.c`), braucht `alundra-recomp/build-ps4ref` + `ram.bin`. PC-Referenz: raster 1,73 ms (Check 96A5BCD1), code 23 ms (Check 422551C4). pkg RCDP00002 enthält Spielcode/RAM: nur privat. Fallen: CPUState braucht read_/write_-Zeiger, kein __builtin_longjmp. Konsolenwert offen.

**Konsolenergebnis 2026-12-13:** raster 16,13 ms (PC 1,73, Faktor 9,3), code 197 ms (PC 23, Faktor 8,6), Prüfsummen identisch. Spielszene ~7 ms PC -> ~60 ms PS4 (~1/4 Tempo). Empfehlung: nativen Port nicht machen; Alternative Streaming (Sunshine + inoffizieller PS4-Moonlight github.com/JaimeJimenezG/Moonlight-ps4, ungeprüft). Nutzerentscheidung offen.

**Voller PS4-Build 2026-12-13 (`ps4/alundra/`, `bash build.sh`):** alle 375 Quellen uebersetzen und linken (braucht `alundra-recomp/build-ps4ref`). Port-Teile: `compat/orbis_compat.h` (SDL 2.0.9-Luecken), `port/` (main, SDL/Pad/FPS-Anzeige, Fibers, emutls, GL/VK-Stubs), `-femulated-tls`, `fix_gp4.py`. pkg RCDP00010 (615 MB, Disc enthalten, nur privat). Log auf Konsole: `/data/recompdev/alundra/log.txt`. Konsolentest offen.

Erster Konsolenstart: Absturz vor main. Ursache sehr wahrscheinlich .bss 664 MB (Debug-Ringpuffer); per `PATCHES` in compile.py auf 170 MB verkleinert, pkg 1.01 mit Startmarken `/data/recompdev/alundra/boot.txt`. Konsolentest offen.

**pkg 1.02:** 1.01 startete mit schwarzem Bild, Log leer. Ursachen: OpenOrbis-musl `freopen`(dup3)/`getcwd`/`readlink` sind Attrappen, `CLOCK_MONOTONIC`=1 ist auf PS4 CLOCK_VIRTUAL (muss 4), `.init_array.N` (Konstruktor-Prioritaet) wird nicht ausgefuehrt. Fix: `port/orbis_fixes.c` (--wrap), dup2-Log, Startmarken in boot.txt. Konsolentest offen.

**pkg 1.04:** 1.03-Absturz = Endlosrekursion `orbis_SDL_Init` (Force-Include vor `ORBIS_SDL_IMPL`), behoben. Log per --wrap `_write/_writev` statt dup2. Konsolentest offen. Launcher ist im PS4-Build nicht enthalten.

**pkg 1.06:** 1.04 lief bis "mandatory write/MMIO history allocation failed" (Fenster/Renderer/Pad/BIOS ok). Debug-Ringe in debug_server.c auf 1024 gekuerzt, grosse Allokationen werden geloggt. Konsolentest offen; Logs vom Nutzer liegen in `ps4/boot.                                                                                                                     txt`/`log.txt`.

**pkg 1.06 laeuft (2026-12-13): 8 fps** (Titel/Intro). emutls nicht heiss. pkg 1.07 loggt Zeit pro Bild je Kategorie (`gen_prof.py` -> --wrap-Timer: upload/copy/clear/present/raster/scanout/overlay/spu/gte/sleep). Messung offen.

**Messung Konsole pkg 1.07 (Boost an, Controller ok, erste Spielszene laeuft):** stabil 100 ms/Bild (9-10 fps): Emulationskern ~48 ms (Kategorie "overlay" umfasst faktisch den ganzen Kern inkl. kompiliertem Code), SDL_RenderPresent ~45 ms (Skalierung+Flip, inkl. vsync-Quantisierung), Raster ~5 ms, SPU ~1 ms. Present auf eigenen Kern -> ca. 18 fps; mit statischen Overlays/PGO evtl. 25-30; 60 nicht erreichbar.

**PAUSIERT (2026-12-13, Nutzer):** "wir pausieren erstmal". Streaming vom PC lehnt der Nutzer ab (will direkt auf der PS4 spielen).

**Neue Richtung (2026-12-13, Nutzer):** will Alundra nativ portieren (Dekompilierung), und Claude soll die PS4 per Netzwerk selbst testen koennen. Plan: `docs/alundra-ps4-nativ/` (eine .md je Phase). Regel des Nutzers: nach jedem Durchlauf Stand und Protokoll in der Phasendatei nachtragen.
- PS4 192.168.0.209: GoldHEN FTP 2121, BinLoader 9090, Klog 3232 offen (12800 nicht).
- `ps4/agent/` (`bash build.sh`, nur Module: `bash build.sh mod`): Agent-pkg RCDP00003 (TCP 9500), Client `ps4/ps4.py` (ping/log/shot/press/run/restart/klog). Installiert und getestet: Laden von .sprx aus /data, Screenshot, Fern-Neustart, Absturz-Neustart gehen. Modul-Einstieg ist `_init` (DT_INIT), nicht `module_start`. Videopuffer-Groesse laesst sich nicht umschalten (80290009), unnoetig.
- Phase-0-Messung: 2 MB an 0x80000000 + Scratchpad mit `__ptr32` OK; Bildausgabe direkt ueber sceVideoOut 1,4-1,9 ms (1 Kern), 60 fps (vorher SDL ~45 ms).
- Agent 1.01 (Absturz-Faenger fest drin) liegt in `/data/pkg`, noch zu installieren. Tasten-Injektion noch nicht geprueft.

**Phase 1 (2026-12-13), Ordner `alundra-decomp/`** (README dort): Spiel = `EASY_CD.EXE` (= DEBUG.EXE), SLUS nur Titel/Vorspann. 995 Spiel-Funktionen, Pilot 20 geprueft. Folge fuer den alten Recomp-Port: im pkg war nur SLUS kompiliert, das Spiel lief im Interpreter (Erklaerung fuer 9 fps, ungetestete Option: EASY_CD statisch mitkompilieren). Offen: injizierte Tasten wirken im Spiel nicht (headless, Debug-Server `press`), Savestates laden geht.

**2026-12-13, Entscheidung:** Nutzer ist mit dem Recomp-Port unzufrieden und will Alundra komplett nativ auf der PS4. Phase 3 begonnen: 101 Funktionen, 98 geprueft (`alundra-decomp/`, Test `tools/build_test.py`). Naechstes: restliche in Spielbildern erreichte Funktionen (`build/reached.txt`, 104 offen), von klein nach gross.

Wiedereinstieg (alter Recomp-Port):
- Stand: `ps4/alundra/` (nicht committet) baut mit `bash build.sh` (braucht `alundra-recomp/build-ps4ref`); zuletzt pkg VERSION 1.07 (`out/IV0000-RCDP00010_00-ALUNDRARECOMP000.pkg`), laeuft auf der Konsole. Konsolen-Logs: `ps4/boot.txt`, `ps4/log.txt`.
- Befund: Im pkg ist nur das Hauptprogramm (`generated/SLUS_005.53_*`) kompiliert. Nachgeladener Spielcode (Overlays, am PC zur Laufzeit zu DLLs) laeuft auf der PS4 im Interpreter (`overlay_cache=false`, kein Compiler). Anteil an den 48 ms unbekannt.
- Schritt 1: am PC messen, `build-ps4ref` mit und ohne Overlay-Cache (ms/Bild in derselben Spielszene).
- Schritt 2: Overlays statisch einbauen (`psxrecomp/tools/aot_overlay_pipeline.py static`, `GAME_OVERLAY_STATIC_C`, `runtime/overlay_static_sources.cmake`, `docs/AOT_SHARDING.md`; Quelle: Captures/Cache aus `build-debugtools`). Fuer Alundra ungetestet.
- Schritt 3: Present auf GPU (Piglet/GNM, auf 11.02 nicht belegt) oder eigenen CPU-Kern; dazu PGO.
- Ziel 30 fps moeglich, nicht sicher (Spiellogik bildgekoppelt = halbes Tempo); 60 fps nicht versprochen.

**pkg 1.08 (2026-12-13):** `EASY_CD.EXE` statisch eingebaut (`ps4/alundra/aot_overlays.json` + `aot_overlay_pipeline.py static` nach `out/aot/static`, Datenbereich ab 0x8009AF00 ausgeschlossen), SDL-Video ersetzt durch `port/orbis_video.c` (direktes sceVideoOut, `--wrap`). Die App hoert auf TCP 9501 (ping/shot/press/quit): `PS4_PORT=9501 python ps4/ps4.py shot x.png`. pkg liegt in `/data/pkg`, Nutzer muss installieren. Log: `/data/recompdev/alundra/log.txt` (Zeilen "orbis: video ms/shown frame", "orbis: ms/frame", "guest N fps").

**Messung pkg 1.08 auf der Konsole:** Spielszene (Schiff) 32-33 fps statt 9-10, ~29,7 ms/Bild: Spielcode ca. 15,5, Raster 9,5, Videoausgabe 3,3, SPU 1,3. Titel (SLUS) 14 fps. Sound ruckelt wegen ~55 % Tempo. Fernsteuerung (shot/press) funktioniert. Naechste Idee: Raster + Videoausgabe auf eigene Kerne, PGO. Schwarze Streifen in Screenshots sind vermutlich Aufnahme-Artefakt (wandern).

**pkg 1.09 (2026-12-13):** Rasterizer (`gen_rthread.py` -> `port/orbis_rthread.c`, per `--wrap`, Breitbild-Scanout 1 Bild verzoegert) und Videoausgabe (`port/orbis_video.c`) auf eigenen Threads. PC-Test `ps4/alundra/out/rt_test/` (direkt vs. Thread): VRAM und 600 Bilder identisch. Nutzerziel: 60 fps sind Pflicht. Falls nicht erreicht: PGO (PC-Profil mit -fprofile-instr-generate ist uebertragbar, noch nicht versucht).

**Messung pkg 1.09:** Schiffsszene inkl. Laufen 58-59 fps (17,0 ms/Bild: Code 15,7 + SPU 1,3; Raster 10 und Video 2,1 auf eigenen Threads). Titelbildschirm/Menue (SLUS) nur 10-16 fps, Ursache noch nicht untersucht. Offen: PGO als Reserve, Titel, weitere Gebiete/Menues/FMV testen. Schwarze Streifen waren Screenshot-Artefakt (weg). Selbsttest: `ps4.py press cross` auf Port 9501 startet das Spiel aus dem Titel, ~90 s spaeter Schiffsszene.

**Fehler (pkg 1.09):** Im Dialog werden Box und YES/NO gezeichnet, der Fliesstext im grossen Feld fehlt (fps 56, Raster 12 ms). Ursache offen (Zeichen-Thread, statisches EASY_CD oder Mods). pkg 1.10 (in `/data/pkg`) hat Diagnose auf Port 9501: `ps4.py rt 0|1`, `vram <datei>`, `ram <datei>`, `stats` (static hits / interp_insns, auch fuer den langsamen Titel).

**Dialogtext (pkg 1.12, noch ungeprueft):** Ursache belegt per RAM-Dump: Textfenster hat eigene Draw Area (x 32..289), `ws_nw_sync_target` in `gpu.c` schaltet dann die 16:9-Spiegelung ab. Fix als Patch-Kopie (`TEXT_PATCHES` in `compile.py`). 1.11 (Upload/Copy-Spiegelung) war die falsche Hypothese, wieder entfernt. 1.12 hat zusaetzlich Sampling-Profiler: `PS4_PORT=9501 ps4.py prof 3` (sceKernelRaiseException, ungeprueft auf Konsole). Statische Treffer im Spiel 100 %, Titel: Interpreter praktisch unbeteiligt.

**Profil Titel (pkg 1.12, Profiler funktioniert):** 36 % in `memcmp` (musl vergleicht byteweise; Framework prueft Code gegen Original), dirty_ram_text_native_ok* ~8 %, fntrace_record 4 %. pkg 1.13: SSE2-`memcmp` per `--wrap` (`port/orbis_memcmp.c`), noch ungemessen.

**Richtungswechsel (2026-12-13, Nutzer):** kein kompletter Neubau von Alundra. Stattdessen ein PS4-Wrapper fuer psxrecomp, den spaeter auch andere Recomp-Projekte nutzen. Ziel: mindestens das Original-Tempo (30 fps), 60 waere super, mehr nicht. Basis: `ps4/alundra/`; alle vier PSX-Projekte pinnen psxrecomp cb7b947f.

**pkg 1.14 (2026-12-13, gebaut, ungemessen):** Profil Titel (1.13, 25 fps): ~24 % Code-Pruefung (memcmp/native_ok), ~14 % Mitschreib-Code trotz PSX_NO_DEBUG_TOOLS, VSync-Warteschleife func_800353E0. Aenderungen: idle_skip + idle_skip_store_counters per Env (orbis_main), PSX_NATIVE_STATIC_CALLS=1, Historie in fntrace.c/debug_server.c im PS4-Build gestrichen (compile.py STRIP), SDL-Logspam "FFS - Video" gefiltert. Weitere Reserven: PGO, ThinLTO.

**Messung 1.14:** Titel 28 fps (vorher 25); Code-Cache wirkt (memcmp weg). idle_skip greift nur bei in `idle_skip_store_counter_sites` eingetragenen Schleifen (Log: "0 audited site(s)"). **pkg 1.15** (in /data/pkg, ungemessen): v_wait-Stellen 0x800353D8/E0/424 (SLUS) und 0x8008D0F0/13C (EASY_CD) eingetragen. Fuer jedes neue Spiel im Wrapper diese Schleife suchen.

**Messung 1.15 (Konsole):** Titel 59 fps (PS4 wartet 70 % der Zeit), Schiffsszene meist 59, Nutzer bestaetigt 59. Kleine Ruckler beim Sprechen (Fenster mit 5-s-Mittel 51-53 fps, Code ~17 ms, Raster-Thread 12 ms); Ursache offen, waehrend offenem Dialog profilen.

**pkg 1.16 (in /data/pkg, ungemessen):** Videoausgabe blockiert den Spiel-Thread nicht mehr (Bild auslassen statt auf vsync warten, sonst kann der Pacer nicht nachholen); Logzeile "orbis: pacing: late/worst/dropped/raster stall/idle skips". Ruckeln reproduzierbar: Viereck im Dialog gedrueckt halten (schneller Text), Fernsteuerung `ps4.py press square 420`. Achtung: `ps4.py prof` loest mit out/alundra.elf auf, muss zur installierten Version passen.

**Messung 1.16:** Normal late 0, worst 17,1 ms, 59 fps, idle skips 300/5s. Schneller Dialogtext (Viereck halten): 63 verspaetete Bilder, bis 22,5 ms, raster stall (drain in gr_vram_upload_begin, unnoetig beim Software-Renderer). **pkg 1.17** (in /data/pkg, ungemessen): drain dort entfernt; Videoausgabe wartet bis 8 ms, bevor sie ein Bild auslaesst.

**Stand 2026-12-13:** pkg 1.17 vom Nutzer bestaetigt. Aktueller Plan: `psx2ps4recomp/README.md`.
