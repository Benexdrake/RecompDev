#!/bin/bash
# Nur Runtime + ps2run neu bauen (nach Aenderungen in ps2-native-recomp/runtime). Git Bash.
# Vorher: taskkill //F //IM ps2run.exe
N="$(cd "$(dirname "$0")/../../ps2-native-recomp" && pwd)"
export PATH="$N/tools/portable/llvm-mingw/bin:$N/tools/portable/cmake/bin:$N/tools/portable/ninja:$PATH"
(cd "$N/build/runtime-native-"* && ninja ps2runtime) && (cd "$N/build/native-Dark-Cloud" && ninja ps2run)
# Komplett neu (Recompile aus der Disc): bash "$N/scripts/port.sh" Dark-Cloud "C:/Discs/DarkCloud/Dark Cloud.iso" --native-only
