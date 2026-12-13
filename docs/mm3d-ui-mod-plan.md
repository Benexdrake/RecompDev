# Majora's Mask 3D: UI-Mod (Plan)

Stand: 2026-12-05. Phase 0 und Phase 1 sind erledigt, ein Prototyp für Phase 2/3 läuft (Herzen, Rubinen, Item-Spalte). Details und Zahlen: `docs/memory/mm3d-ui-erkundung.md`.

## Stand auf einen Blick

- **Phase 0 (Test-Cheat):** erledigt. `tools/mm3d_cheat_state.sh` legt `2.state` mit allen Items, Masken und 500 Rubinen an.
- **Phase 1 (Erkundung):** erledigt. Der untere Bildschirm nutzt einen zentralen Batch-Renderer mit Einheits-Quads, die Positionen stehen im Klartext in den Vertex-Shader-Uniforms (320x240, 4 Register pro Quad ab c10). HUD-Atlas 512x256. Die Spieladressen, die die Draws auslösen, wurden nicht gesucht, weil der GPU-Weg sie nicht braucht.
- **Entscheidung:** Umlenken im GPU-Pfad von Zakuro (`zakuro-gpu/src/lib.rs`, `raster.rs`), nicht per Spiel-Override. Kein DLL-Neubau nötig. Der Override bleibt Fallback.
- **Phase 2/3 (Prototyp):** läuft hinter `ZAKURO_UI_ELEMENTS="sx0,sy0,sx1,sy1,scale,tx,ty[,widest]; ..."`. Die Draws des unteren Bildschirms werden gemerkt und beim Transfer des oberen Bildschirms (Ausgabe 0x019001E0) quadweise in dessen Puffer gezeichnet. Nur Quads, die im Rechteck liegen und schmaler als `widest` sind, daher keine Hintergrundkästen. Getestet (Feld-Seite): Herzen, Rubinen mit Ziffern, Item-Spalte I/X/Y/II.
- **Preset:** `ZAKURO_UI_ELEMENTS=mm3d` (getestete Feld-Seite), `top_only` existiert schon als Layout.
- **Magie-Leiste:** erledigt (im Preset, Adressen in der Erkundung). **Menü-Modus:** erledigt (Items/Masken/Karte erscheinen bei offenem Menü als ganzer unterer Bildschirm mittig oben). **Noch offen:** Dialoge, Ausrüstungsseite, **Frontend-Einstellung** (Pro-Spiel-Haken `ui_on_top`, setzt auch `top_only`) ist umgesetzt, GUI ungetestet. Noch offen: 3D-Regler (rechtes Auge), Phase 4 (Menüs ohne Touch).
- **Phase 4:** Steuerkreuz unbelegt. In `input.rs` umgesetzt (ungetestet im GUI, nur für MM3D EU aktiv): ZL = Slot I, ZR = Slot II, Select + Kreuz = Reiter Items/Masken/Karte/Ausrüstung.
- **Nicht committet:** Alle Änderungen liegen unversioniert in `..\zakuro` (`lib.rs`, `raster.rs`, `examples/boot.rs` mit `ZAKURO_POKE`).


## Ziel

1. Den unteren Bildschirm abschalten ("Top only").
2. HUD-Elemente des unteren Bildschirms (Herzen, Magie, Rubine, Item-Symbole) sauber auf den oberen Bildschirm zeichnen, in der Auflösung des oberen Bildschirms, nicht als vergrößerter Ausschnitt.
3. Die Menüs des unteren Bildschirms (Items, Karte, Masken, Ocarina) ohne Touch erreichen, per Tastendruck.

## Rahmenbedingungen

- Zakuro (`..\zakuro`, Submodul fearkov/zakuro) ist der Emulator, 3dsrecomp (`..\3dsrecomp`) erzeugt die DLL `%APPDATA%\3dsrecomp\0004000000125600.dll`.
- Overrides: C-Funktionen, die eine Spielfunktion an ihrer Adresse ersetzen (`RECOMP_OVERRIDE(addr)`, `RECOMP_ORIGINAL`). Doku `3dsrecomp/docs/overrides.md`. Neubau der DLL ca. 10 Minuten.
- Das Steuerkreuz ist im Spiel vermutlich für die Transformationsmasken belegt (zu prüfen). Menü-Kürzel deshalb mit Modifikator-Taste (z. B. ZL halten + Steuerkreuz), Entscheidung beim Nutzer.
- Die Änderungen liegen in den Checkouts `..\zakuro` und `..\3dsrecomp`. Ob das ein eigener Fork wird, ist offen (siehe Fragen). Der Prototyp ändert nur `..\zakuro`, `..\3dsrecomp` ist unberührt.

## Phase 0: Test-Cheat "alle Items"

Zweck: Alle Seiten des unteren Bildschirms (Items, Masken, Karte, Ausrüstung, Quest-Gegenstände) füllen, damit man in Phase 1 und 4 sieht, was wo liegt und wie es aussieht. Reines Testwerkzeug, kein Teil des fertigen Mods.

Wege (in dieser Reihenfolge prüfen):
1. **Inventar im Speicher setzen:** Die Inventar-Struktur des Spiels im RAM finden (per `ZAKURO_DUMP_MEM` vor und nach dem Einsammeln eines Gegenstands vergleichen). Alle Slots, Masken, Flaschen, Herzteile, Rubine, Magie und Munition per Debug-Schreibzugriff oder kleinem Override auf einen Tastendruck füllen.
2. **Spielstand editieren:** Falls die Save-Struktur bekannt ist, den Spielstand im Save-Verzeichnis (`%APPDATA%\zakuro\user`) mit allen Items vorbereiten. Spielstand vorher sichern.
3. **Zakuro-Save-State** (`%APPDATA%\zakuro\states`) nach dem Setzen als Ausgangspunkt für spätere Tests ablegen.

Hinweise: Das Spiel kann Story-Flags prüfen (z. B. Masken nur nach Ereignissen), ein "alles" kann Anzeigefehler zeigen. Nur mit einem Test-Spielstand arbeiten, nicht mit dem echten.

## Phase 1: Erkundung (nur lesen)

Vorher: laufendes `zakuro.exe` beenden (`taskkill //F //IM zakuro.exe`).

1. **Screenshots** von Spiel mit beiden Bildschirmen (Layout "Stacked"). Festhalten, was oben und was unten liegt, in welchen Situationen (Feld, Menü, Dialog, Kampf, Schwimmen, Masken).
2. **Texturen dumpen** mit `ZAKURO_DUMP_TEXTURES` (Optionen in `zakuro-gpu` und `loader.rs` nachlesen). Prüfen, welche Texturen zum HUD gehören (Herzen, Magie, Rubine, Item-Slots).
3. **Speicher dumpen** (`ZAKURO_DUMP_MEM`, `ZAKURO_DUMP_MEM_AT`) in einer Szene mit sichtbarem HUD, um Layout-/Positionsdaten zu finden.
4. **Zeichenaufrufe verfolgen:** Trace (`zakuro-core/examples/trace.rs`, `ZAKURO_LOG_FROM`) und das GPU-Log. Ziel: Welche Funktion schickt die HUD-Zeichenbefehle an den unteren Framebuffer, und welche Adressen sind das?
5. **Ergebnis** in `docs/memory/mm3d-ui-erkundung.md` festhalten: Adressen, Zeichenpfad, Aufbau (zentral oder pro Element), Position fest im Code oder aus Layoutdaten.

**Entscheidungspunkt:** Gibt es einen zentralen Zeichenpfad oder Layoutdaten, die man ändern kann? Ja: Phase 2 (Override). Nein oder zu aufwendig: Fallback Overlay-Ausschnitt (siehe unten).

## Phase 2: Prototyp Herzen

**Stand:** Anders umgesetzt als geplant, im GPU-Pfad von Zakuro statt per Spiel-Override (siehe "Stand auf einen Blick"). Die Schritte unten gelten nur noch für den Fallback.

1. Override-Datei `overrides/mm3d_ui.c` (neuer Ordner im Projekt, Ort noch festlegen).
2. Nur die Herzen: Zeichenziel bzw. Position auf den oberen Bildschirm umlenken, Skalierung und Ecke wählbar.
3. DLL neu bauen mit `3dsrecomp build <rom> --overrides overrides/`, mit Zakuro starten, Screenshot, mit dem Original vergleichen.
4. Prüfen: Herzteile, Überheilung, Magie-Leiste, Wechsel zwischen Feld, Menü und Dialog, Speichern/Laden.

## Phase 3: Restliche UI

1. Magie, Rubine, Item-Symbole (X/Y/I/II), weitere Anzeigen (Uhrzeit, Schlüssel, Karte), jeweils auf den oberen Bildschirm.
2. Layout-Optionen (Größe, Ecken, Abstand), wenn möglich als Einstellung statt fest im C-Code.
3. Unteren Bildschirm abschalten: `layout = "top_only"` pro Spiel in `%APPDATA%\zakuro\settings.toml` (`[per_game.0004000000125600]`).

## Phase 4: Menüs ohne Touch

1. Prüfen, wie die Menüs des unteren Bildschirms ausgelöst werden (Touch-Koordinaten oder Logik, die sich direkt ansteuern lässt).
2. Zakuros Touch-Eingabe (`crates/zakuro/src/input.rs`, `touch(Option<(u16,u16)>)`) für feste Taps nutzen: Modifikator-Taste + Steuerkreuz tippt auf das passende Symbol.
3. Alternative, falls Taps nicht reichen: Menülogik per Override direkt aufrufen.
4. Belegung festlegen (Nutzerentscheidung) und testen.

### Masken-Taste mit Doppelfunktion

Eine Taste (oder Steuerkreuz-Richtung) pro Maske, zwei Funktionen:
- **Kurz drücken:** Maske an- oder ausziehen.
- **Gedrückt halten (ca. 400 ms, einstellbar):** Masken-Menü öffnen (Tap auf das Masken-Symbol oder direkter Aufruf).

Umsetzung: Zustandsautomat in Zakuros Eingabe (`input.rs`). Tastendruck merken, beim Loslassen vor Ablauf der Haltezeit = kurzer Druck, nach Ablauf = langer Druck (oder schon beim Erreichen der Haltezeit auslösen). Der kurze Druck wird erst beim Loslassen ausgelöst, das ergibt eine kleine spürbare Verzögerung.

Offen: Ob das Anziehen per Taste im Spiel auslösbar ist oder nur über das Menü, und ob die Transformationsmasken (Deku, Goron, Zora) dieselbe Logik brauchen oder weiter wie im Original laufen. Das Muster (kurz = benutzen, lang = Menü) ließe sich auch auf andere Menüs übertragen.

## Fallback: Overlay-Ausschnitt

Falls kein sauberer Override möglich ist: Zakuro schneidet den HUD-Bereich aus dem unteren Bildschirm aus und zeichnet ihn über den Overlay-Pfad (`Overlay`, `OverlayMesh`, `OverlayTexture` in `zakuro-gpu`) in eine Ecke des oberen Bildschirms. Rust-Änderung in Zakuro, ohne DLL-Neubau. Weniger sauber, weil der Ausschnitt skaliert wird.

## Risiken

- Das HUD hat keinen zentralen Zeichenpfad: Aufwand pro Element.
- Positionen kommen aus Layoutdaten in komprimierten Archiven: dann Override auf die Ladefunktion.
- Mehrere Zeichenpässe pro HUD-Element (Hintergrund, Füllung, Rahmen): alle müssen umgelenkt werden.
- Jede Override-Änderung braucht einen DLL-Neubau (ca. 10 Minuten): Änderungen bündeln.
- Alte Save States passen evtl. nicht mehr zur neuen DLL.

## Offene Fragen an den Nutzer

1. Belegung der Menü-Kürzel (Modifikator-Taste, welche Menüs).
2. Zakuro/3dsrecomp als eigenen Fork führen oder nur lokal ändern?
3. Wo auf dem oberen Bildschirm sollen die Elemente sitzen (Ecken wie bei Alundra)?
4. Haltezeit für "gedrückt halten" (Vorschlag 400 ms), und soll die Doppelfunktion nur für Masken gelten oder auch für Items?

## Ergebnisdateien

- Test-Cheat / Testspielstand (Phase 0), Ablage noch offen
- `docs/memory/mm3d-ui-erkundung.md` (Phase 1)
- `overrides/mm3d_ui.c` (Phase 2 ff.)
- Eintrag im 3DS-Abschnitt von `CLAUDE.md`, sobald etwas läuft
