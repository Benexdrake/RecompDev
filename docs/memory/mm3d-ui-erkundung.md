---
name: mm3d-ui-erkundung
description: MM3D UI-Mod Phase 1 - Headless-Harness von Zakuro (boot-Beispiel), erste Draw-Erkenntnisse zum unteren Bildschirm
metadata:
  type: project
---

Stand 2026-12-05, Plan: `docs/mm3d-ui-mod-plan.md`. Phase 0 (Test-Cheat) weitgehend fertig, Phase 1 angefangen, Phase 2-4 offen. Nutzer 2026-12-05: Menue-Kuerzel erstmal ZL/Modifikator + Steuerkreuz, ob das Steuerkreuz im Spiel belegt ist, soll mit dem Cheat getestet werden.

**Headless-Werkzeug (funktioniert):** In `..\zakuro` `cargo build --release -p zakuro-core --example boot` (~1 Min), dann (Git Bash)
`ZAKURO_FIND_RECOMPILED=1 ZAKURO_RASTERIZER=hardware ZAKURO_RESOLUTION=1 ZAKURO_DATA="$APPDATA/zakuro" ZAKURO_LOAD=<state> target/release/examples/boot.exe "<rom>" <frame>`.
Der State `%APPDATA%\zakuro\states\0004000000125600\1.state` liegt bei Frame 58527 (Deku-Link im Deku-Palast, Gear/Map-Seite unten). `frames` ist ABSOLUT (> State-Frame). Screens landen als `%TEMP%\zakuro-top.ppm` / `zakuro-bottom.ppm`. Eingabe-Skripte: `ZAKURO_INPUT=frame:BUTTON,...`, Touch `frame:@XxY`. Verbose ab Frame: `ZAKURO_LOG_FROM=N RUST_LOG="info,cranelift_jit=warn,zakuro_gpu=trace"`.

**Unterer Bildschirm (Gear/Map-Seite):** Herzen oben, Rubinen+Magie links, X/Y/I/II-Slots, Reiter Masks/Map/Items, View/Gear. Oben nur A/B-Anzeige.

**GPU-Trace eines Frames:** Unterer Bildschirm = 15 Draws mit Viewport 240x320 (um 90 Grad gedreht), oberer = 63 Draws mit Viewport 480x400 (2x). Beide auf Color-Buffer 0x18237FC0. UI-Draws sind Array-Draws (Quad-Batches, 6-66 Vertices, Vertexdaten bei 0x18000000, 16 B pro Vertex, Format 0xF) mit Texturen um 0x040B..0x040CA..., Format 0x9/0xC/0xD. Das spricht für einen zentralen 2D-Batch-Renderer, noch nicht bestätigt.

**Noch offen:** Wer (Spieladresse) ruft die Draws auf, wo kommen Vertex-Positionen her (Layout fest oder aus Archiv), Inventar-Struktur im RAM (Phase 0).

## Phase 0: Test-Cheat (2026-12-05)
- Live-Spielstand im App-RAM (statisch, EU Rev 1): Name "Link" UTF-16 bei 0x775300, **Rubinen u16 0x775318**, **Items[24] ab 0x775355** (1 Byte/Slot, 0xFF = leer), **Masken[24] ab 0x77536D** (direkt dahinter). Die Save-Datei (79384 B) liegt zusätzlich unverändert bei 0x6B7CA0 (Kopie der Datei-Auswahl, nicht der Live-Stand).
- Item-IDs sind NICHT N64-identisch. Mit IDs `0,1,2,3,4,6,7,8,9,0xa,0xc,0xe,0xf,0x10` zeigt das Gitter 14 Items (Okarina, Bogen, Feuer-/Eispfeil, Bombe, Bombchu, Stab, Nuss, Bohne, Bild-Box, Feen-Schwert, Haken...). `0x30..0x36` (Flaschen?) bleiben unsichtbar, Lichtpfeil/Linse/Flaschen-Slots noch offen. Zellen verschwinden bei ungültiger ID, einzelne Slots versteckt.
- Masken: IDs `0x32+i` (i=0..23), i=0 zeigt nichts, **i=4 (0x36) löst ein Dunkel-Menü aus (Spiel schließt Menü), auslassen**. 22 Masken sichtbar.
- Werkzeug: `ZAKURO_POKE="frame:addr:hex;..."` im `boot`-Beispiel (neu, unversioniert in `..\zakuro`). `tools/mm3d_cheat_state.sh [quelle=1] [ziel=2]` pokt und legt `states/0004000000125600/2.state` an (Frame 58557, Items+Masken+500 Rubinen), Nutzer lädt `2.state` im Zakuro-GUI. `1.state` bleibt unangetastet.
- Touch auf den unteren Bildschirm: `frame:@XxY`; Reiter Items (215,225), Masks (100,222). Ein zu früher Touch (Frame 58540) wirkt trotz Hold nur bei bestimmten Zuständen, im Zweifel Touch später setzen.
- Falle: Python `subprocess.run(['bash',...])` startet auf diesem Rechner die WSL-bash. Immer `C:/Program Files/Git/bin/bash.exe`.

## Phase 1 Zwischenstand (2026-12-05, mit 2.state / Cheat-Spielstand)
- Trace-Befehl (Git Bash, in `..\zakuro`): `ZAKURO_LOAD=<2.state> ZAKURO_LOG_FROM=58570 RUST_LOG="info,cranelift_jit=warn,zakuro_gpu=trace" target/release/examples/boot.exe "<rom>" 58572`. Pro Frame: erst alle Draws des unteren Bildschirms (Topologie-Reg 0x2, Viewport 240x320), dann Display-Transfer + Memory-Fill, dann der obere (Topologie 0x306 = Geometry-Shader, Viewport 480x400, Draws mit 18..948 Vertices, meist Textur 0x0307FF70).
- Unterer Bildschirm: Vertexpuffer liegt im VRAM (Raw 0x18000000 = Gast 0x1F000000), enthaelt nur Einheits-Quad-Daten (0/1/2/3/4 als Floats, 16 B/Vertex) und KEINE Bildschirmpositionen. Positionen/Groessen kommen also vermutlich aus Vertex-Shader-Uniforms (pro Draw 1..11 Quads, Index im Vertex). Ein Umlenken per Vertex-Daten ist damit ausgeschlossen, Ansatz: Uniform-Schreiber finden oder Uniforms/Projektion pro Draw im GPU-Pfad aendern.
- Die Command-Listen werden synchron in `System::submit_command_list` (`zakuro-core/src/lib.rs`) abgearbeitet. Im recompilierten Modus gibt es keinen PC pro Schreibzugriff (nur `watch_physical` auf Seitenebene), den Aufrufer also ueber Command-Listen-Adresse + Seiten-Watch oder per Override-Log finden.
- Naechster Schritt: (1) in `zakuro-gpu/src/raster/hardware.rs` pro Draw die VS-Float-Uniforms (Quad-Position/Skala) loggen, (2) Projektionsmatrix des unteren Bildschirms pruefen (aenderbar = Umlenken auf den oberen ohne Spiel-Override moeglich?), (3) Command-Listen-Adresse + Schreiber suchen.

## Phase 1: VS-Uniforms (2026-12-05)
- Neues Log in `..\zakuro\crates\zakuro-gpu\src\raster.rs` (`draw`, unversioniert): mit `ZAKURO_LOG_UNIFORMS=1` plus `zakuro_gpu=trace` und `ZAKURO_LOG_FROM` steht pro Draw `vs uniforms entry N (k): cI=[x,y,z,w] ...` im Log. 79 Zeilen pro Frame, Bottom-Draws zuerst.
- Bottom-UI = Instanz-Quads: c0..c9 sind Konstanten (u. a. c6=(-160,1,0,0), c7=(1,0,160,0): Ortho-Projektion fuer eine 320x240-Flaeche, c8/c9 Farb-/Skalenwerte). Ab c10/c11 stehen pro Quad 3 vec4 (z. B. c11=[160,0,0,160] c12=[0,0,240,0] c13=[0,1,0,0], naechstes Quad c14..c16 usw.) mit Pixelwerten fuer Position/Groesse, Einheits-Quad aus dem Vertexpuffer waehlt per Index (0..n) das Quad-Set.
- Schluss: Positionen stehen im Klartext in Uniforms, fest 320x240-Koordinaten. Zwei Wege: (a) im GPU-Pfad die Bottom-Draws erkennen (Viewport 240x320, Topologie 0x2) und Position/Skala der Uniforms oder die Ortho-Konstanten c6/c7 umrechnen, (b) Override auf den Spiel-Code, der die Uniforms fuellt. (a) braucht keinen DLL-Neubau, ist aber zuerst zu pruefen.
- Offen: Welches Quad ist Herz/Magie/Rubine (Texturen 0x040B..0x040CA zuordnen per ZAKURO_DUMP_TEXTURES), Aufrufer im Spielcode.

## Phase 1: Texturen (2026-12-05)
- `ZAKURO_DUMP_TEXTURES=<ordner>` (+ State 2, 58572 Frames) legt 39 PNGs ab (`tex1_<BxH>_<hash>_<fmt>_mip0.png`). Pillow ist nicht installiert (pip-Install wird vom Auto-Modus verweigert), PNGs einzeln per Read ansehen.
- **HUD-Atlas:** `tex1_512x256_54267E58CE0ECCB7_13_mip0.png` (Format 0xD = ETC1A4): A/B-Knoepfe, Rubine, Magie-Balken, Herzen (rechts oben, 4 Farben), Reiter Gear/Map/Masks/Items, View/Return, Aktionstexte ("Attack", "Check"...), Ziffern, Item-Symbole. Fast alle Bottom-Draws nutzen ihn (Texturadresse 0x040C90D0 / 0x040CA0E0 / 0x040B3D20 = 3 Atlas-Teile oder Kopien, noch zu klaeren).
- Weitere: 256x128 (Rahmen, Kreise, Rubin-Kreis), Format 0xC-Texturen (0x040BC540 usw.) sind Hintergruende/Karte.

## Prototyp "Bottom-UI in den oberen Bildschirm" (2026-12-05, funktioniert)
- Umsetzung in `..\zakuro\crates\zakuro-gpu\src\lib.rs` (unversioniert, alles hinter Env `ZAKURO_UI_TOP="scale,x,y"`, ohne Variable keine Wirkung): Jeder Draw mit Viewport 240x320 wird als `UiSnap` gemerkt (Register, VS/GS-Units, Fixed Attributes). Display-Transfer Ausgabe 0x014000F0 (unten fertig) markiert `ui_ready`, Transfer Ausgabe **0x019001E0** (oben: 480x400, horizontal 2x supersampled, per Downscale auf 240x400) loest `replay_ui` aus: Snapshots werden mit geaendertem Viewport (Breite 240*scale in Pixeln des 2x-Puffers, Hoehe 320*scale, Offset x*2/y) erneut gezeichnet, kein Scissor-Register noetig (Scissor kommt aus dem Viewport).
- Test `ZAKURO_UI_TOP="0.5,0,0"`: kompletter unterer Bildschirm (Herzen, Rubinen, Magie, Slots, Reiter, Karte) erscheint halb gross in der **rechten unteren** Ecke des Top-Bildschirms (Puffer-Ursprung (0,0) = Bildschirm unten rechts, wegen 90-Grad-Rotation). Viewport-Offset wirkt damit: x -> Bildschirm-y von unten, y -> Bildschirm-x von rechts.
- Noch offen: einzelne Elemente statt des ganzen Bildschirms (Herzen, Magie, Rubinen, Items) einzeln in Ecken setzen (per Textur/Quad-Gruppe filtern oder Uniform-Positionen pro Quad umrechnen), Karte/Menue ausblenden, ZAKURO_UI_TOP in den Frontend-Einstellungen, 3D-Slider (rechtes Auge), "top_only"-Layout. Hilfsskript PPM->PNG: `$TEMP/ppm2png.py` (Pillow fehlt).

## Einzelne Elemente (2026-12-05, funktioniert)
- `ZAKURO_UI_TOP` ist ersetzt durch **`ZAKURO_UI_ELEMENTS="sx0,sy0,sx1,sy1,scale,tx,ty;..."`** (`zakuro-gpu/src/lib.rs`, `replay_ui`): Rechteck des unteren Bildschirms (320x240, Pixel ab links oben), Skalierung, Ziel (linke obere Ecke des Elements auf dem oberen Bildschirm, 400x240). Pro Element werden alle gemerkten Bottom-Draws neu gezeichnet und per `Resources::ui_crop` (raster.rs, Scissor-Ersatz, Fensterkoordinaten) auf das Rechteck beschnitten. Dabei wird `buffer_size` ohne Viewport gerechnet, sonst waechst der Puffer (Viewport ragt ueber 512 hinaus) und nichts erscheint.
- Debug: `ZAKURO_UI_LOG=1` (Snap-Liste), `ZAKURO_UI_ONLY=n,m` (nur diese Snaps). Snap-Indizes sind szenenabhaengig, deshalb Rechtecke statt Draws benutzen.
- Getestet (Feld-Seite im State 2): `76,0,134,18,1,8,6;0,60,70,100,1,8,26;262,0,320,240,0.6,338,4` = Herzen oben links, Rubinen darunter, Item-Spalte (I/X/Y/II) rechts oben, jeweils mit dem Hintergrund-Streifen des Originals (dunkler Kasten, noch nicht entfernt). Bottom-Koordinaten: Herzen sx 76..134 sy 0..18, Rubinen sx 0..58 sy 60..100, Item-Spalte sx 262..320.
- Offen: Magie-Leiste und Gear/Map-Reiter-Rechtecke, dunklen Kasten hinter Herzen/Rubinen entfernen (Draw nach Textur/Format weglassen), Layout aendert sich je nach Seite (Items/Masken/Karte) und im Dialog, Einstellung im Frontend, bottom abschalten.

## Sprites statt Ausschnitt (2026-12-05, funktioniert, ersetzt den reinen Crop)
- Nutzer: Ausschnitt sieht schlecht aus. Jetzt wird pro **Quad** (Sprite) entschieden. Vertexdaten: je Quad 6 Vertices, Komponente 0 = 4*q (Quad-Index). Uniforms: ab c10 **4 Register pro Quad** (c10+4q Kopf (0,3,Tiefe,..), c11+4q=(x,0,0,Breite), c12+4q=(y,0,Hoehe,0), c13+4q=(0,1,0,0)), Bottom-Koordinaten 320x240.
- `replay_ui` zeichnet nur Quads, die vollstaendig im Rechteck liegen (Toleranz 1 px) und schmaler als der optionale 8. Wert sind (`widest`, Hintergrundplatten sind breiter), per Vertex-Offset (`REG_VERTEX_OFFSET`) in zusammenhaengenden Laeufen. Format: `sx0,sy0,sx1,sy1,scale,tx,ty[,widest]`.
- Getestete Konfiguration (Feld-Seite): `76,0,134,18,1,8,6;0,62,56,95,1,8,26,40;262,0,320,240,0.6,338,4,64` = Herzen, Rubin-Symbol + Ziffern, Item-Spalte I/X/Y/II. Alles saubere Sprites, kein Kasten mehr bei Herzen/Rubinen. Die Item-Slots haben noch ihre runden Platten (gewollt).
- Noch nicht: Magie-Leiste, Reiter, andere Seiten, Frontend-Einstellung, Layout je Seite (Items/Masken/Karte).

## Preset und Stand (2026-12-05, spaeter)
- `ZAKURO_UI_ELEMENTS=mm3d` ist ein Preset fuer die getestete Feld-Seite (Herzen, Rubinen, Item-Spalte), Ausgabe identisch zur langen Koordinatenliste. Layout `top_only` gibt es schon in Zakuro (`settings.rs`, pro Spiel waehlbar), muss also nur kombiniert werden: `layout = "top_only"` + Env `mm3d`.
- Magie-Leiste: im Cheat-State (2.state) keine Magie vorhanden, Rechteck deshalb nicht abgestimmt (Bereich links unter den Rubinen, sx 0..56, sy ~95..175 im Bottom). Dafuer erst Magie-Byte im Save finden und per `ZAKURO_POKE` setzen.
- **Magie (2026-12-05, bestaetigt):** Magie-Wert u8 bei 0x775316 (0x30 = 48 = volle Leiste Stufe 1), Erwerbs-Flag u8 bei 0x77531E (=1, sonst keine Leiste). Leben: Kapazitaet u16 0x775312, aktuell 0x775314. Leiste im Bottom bei sx 74..248, sy 24..42; im Preset `mm3d` mit scale 0.7 bei (8,64). `tools/mm3d_cheat_state.sh` setzt Magie jetzt mit (2.state neu anlegen, um sie im State zu haben).

## Phase 4: Steuerkreuz-Test (2026-12-05)
- Im Cheat-State (2.state, Deku-Link im Deku-Palast, Feld) loesen UP/DOWN/LEFT/RIGHT (6x je 4 Frames gehalten, Screenshot nach 110 Frames) weder oben noch unten eine Aenderung aus; Touch auf den Reiter Items wirkt im selben Aufbau (Eingabe kommt also an). Steuerkreuz ist hier damit **nicht belegt**, aber nur als Deku-Link getestet: als Mensch-Link (Maskenkuerzel?) und mit Ocarina/Kampf nochmal pruefen, bevor man die Belegung festlegt.

## Tastenbelegung ohne Touch (2026-12-05, Code + Unit-Test, im GUI ungetestet)
- `..\zakuro\crates\zakuro\src\input.rs`, `Keyboard::state()` (unversioniert): **ZL tippt Item-Slot I (291,28), ZR tippt Slot II (291,212)** (Nutzerhinweis: I/II sind Touch, ZL/ZR doppeln L/R); **Select gehalten + Steuerkreuz** tippt Reiter: Hoch = Items (215,225), Links = Masken (100,222), Rechts = Karte (160,218), Runter = Ausruestung (28,120). Die ausgeloesten Tasten werden dem Spiel nicht mehr als Button gemeldet. Koordinaten Slot II, Karte, Ausruestung aus dem Screenshot geschaetzt, im GUI pruefen. Gilt fuer alle Spiele (noch nicht pro Spiel begrenzt), echtes Touch wird bei Kollision ueberschrieben.
- **Nur noch MM3D (2026-12-05):** `Keyboard.mm3d_shortcuts` wird in `start_game` (`lib.rs`) auf `program_id == 0x0004000000125600` (EU) gesetzt, andere Spiele behalten ZL/ZR/Select normal (Unit-Test deckt beides ab). US/JP-IDs fehlen noch.
- Offen: Kurz/Lang-Druck fuer Masken, GUI-Test der Tap-Koordinaten.

## Menue-Modus im Preset (2026-12-05, funktioniert, Headless getestet)
- Preset `mm3d` zeichnet bei offenem Menue (Items, Masken, Karte) den **ganzen unteren Bildschirm bei Massstab 1 mittig** (`0,0,320,240,1,40,0`) auf den oberen. Erkennung in `replay_ui` (`zakuro-gpu/src/lib.rs`, `ui_has_hearts`): Gibt es im Bottom kein Herz-Quad (x 75..135, y 0..19, Breite <=60), ist ein Menue offen. Feld-Seite unveraendert (Herzen, Rubinen, Item-Spalte, Magie).
- Test: 2.state, Touch auf Reiter ab Frame 58570 (`ZAKURO_INPUT=58570:@215x225,...`), `zakuro-top.ppm` per `$TEMP/ppm2png.py zakuro-top.ppm out.png` (nur Dateinamen, Skript haengt $TEMP selbst an).
- Schoenheitsfehler: Der Seitentitel, den das Spiel selbst oben links zeichnet ("Items", "Masks", "Map"), ragt links neben dem Panel hervor und wird angeschnitten.
- `ZAKURO_UI_LOG` / `ZAKURO_UI_ONLY` existieren im Code nicht mehr (nur in diesen Notizen).
- Ungetestet: Dialoge, Kampf/Schwimmen, Ocarina-Seite, Seite "Ausruestung" (Gear), Kartenseite mit echter Karte.

## Frontend-Einstellung (2026-12-05, Headless getestet, GUI ungetestet)
- Pro-Spiel-Option **"HUD and menus on the top screen"** (`ui_on_top`, `settings.rs` `GameSettings`/`Settings`, Menue `menus.rs` unter "Settings for <Spiel>", Haken setzen). Durchreichen: `Settings.ui_on_top` -> `Config.ui_on_top` (`zakuro/src/lib.rs`) -> `loader.rs` -> `Gpu::set_ui_preset` (`zakuro-gpu`). `Settings::for_game` setzt bei aktiver Option das Layout auf `TopOnly`. Wirkt erst beim Spielstart. Allgemein steht sie auf false, das Preset ist MM3D-spezifisch, also nur pro Spiel setzen (`[per_game.0004000000125600] ui_on_top = true`).
- `ZAKURO_UI_ELEMENTS` bleibt als Dev-Override (eigene Rechtecke). `boot`-Beispiel: `ZAKURO_UI_ON_TOP=1` entspricht der Option.
- Offen: Haken im GUI ausprobieren, Layout-Wechsel waehrend das Spiel laeuft, 3D-Regler.
