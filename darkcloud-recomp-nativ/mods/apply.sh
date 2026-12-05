#!/usr/bin/env bash
# Dark Cloud (EU): Widescreen + 60 fps als PCSX2-pnach-Mod in den nativen Port einbauen (ca. 2-3 Min).
# Die Patches stehen in SCES-50295_0BAA8DD8.pnach (aus PCSX2 pcsx2_patches, per `scripts/pnach.py fetch`):
#   [Widescreen 16:9]  -> FOV-Wort bei 0x0012E228 + ps2run --widescreen (16:9-Ausgabe)
#   [No-Interlacing]   -> setzt den Videomodus auf NTSC; die Runtime folgt dem Modus, also 60 Hz statt 50 Hz
set -e
here="$(cd "$(dirname "$0")" && pwd)"
native="$here/../../../ps2-native-recomp"
cd "$native"
export PATH="$PWD/tools/portable/python:$PATH"
bash scripts/port.sh Dark-Cloud "C:/Discs/DarkCloud/Dark Cloud.iso" --native-only \
  --pnach "$here/SCES-50295_0BAA8DD8.pnach" --pnach-section "Widescreen 16:9" --pnach-section "No-Interlacing"
