# Dark Cloud (EU, SCES-50295) auf ps2-native-recomp

Framework: `..\..\ps2-native-recomp` (Fork Benexdrake/ps2-native-recomp, Branch `darkcloud`, Upstream exoteric33).
Spielordner dort: `games/Dark-Cloud` (gitignored). Disc: `C:\Discs\DarkCloud\Dark Cloud.iso`.

- Starten: `play.cmd` (Extra-Argumente werden durchgereicht). Bauen: `rebuild.sh`.
- `patches/fileio-open-path-at-8.patch`: lokaler Runtime-Fix (FILEIO-Open mit Pfad bei +8). Ist im Fork (Branch `darkcloud`) schon committet; sonst
  mit `git apply` anwenden, sonst endet das Spiel nach ~17 Frames.
- `mods/`: Widescreen 16:9 + 60 fps als PCSX2-pnach (`SCES-50295_0BAA8DD8.pnach`). `bash mods/apply.sh` baut den Port damit neu (~3 Min), danach startet `play.cmd` den gepatchten ELF.
  60 fps = Sektion `No-Interlacing` (Videomodus NTSC, Runtime laeuft dann mit 60 Hz; Spiel rendert pro VBlank ein Bild, ~20 % schneller als PAL).
