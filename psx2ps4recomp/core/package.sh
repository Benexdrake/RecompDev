#!/usr/bin/env bash
# Builds the pkg of one game from $PS4R_WORK/game.elf (started by ps4recomp.py).
# The pkg holds the game disc and recompiled game code: private use only.
set -euo pipefail
CORE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$PS4R_PROJECT"
DISC="$PS4R_DISC_DIR"
T="${OO_PS4_TOOLCHAIN:-$HOME/.local/share/openorbis-0.5.4/x/OpenOrbis/PS4Toolchain}"
export OO_PS4_TOOLCHAIN="$(cygpath -m "$T")" DOTNET_ROLL_FORWARD=Major
BIN="$T/bin/windows"
TITLE="$PS4R_TITLE"
TITLE_ID="$PS4R_TITLE_ID"
CONTENT_ID="$PS4R_CONTENT_ID"
VERSION="$PS4R_VERSION"
cd "$PS4R_WORK"

P=pkg
mkdir -p $P/sce_sys/about $P/sce_module $P/assets/disc $P/assets/data/bios
cp "$T/samples/SDL2/sce_module/"*.prx $P/sce_module/
cp "$T/samples/SDL2/sce_sys/about/right.sprx" $P/sce_sys/about/
cp "$T/samples/SDL2/sce_sys/icon0.png" $P/sce_sys/
rm -f $P/sce_sys/pic1.png
if [ -n "$PS4R_COVER" ]; then python "$CORE/art.py" "$PS4R_COVER" $P/sce_sys; fi
cp "$DISC/$PS4R_CUE" $P/assets/disc/
[ -f "$P/assets/disc/$PS4R_BIN" ] || cp "$DISC/$PS4R_BIN" $P/assets/disc/

D=$P/assets/data
cp "ref/bios/openbios.bin" $D/bios/
cp "ref/$PS4R_EXE.execution.json" $D/
mkdir -p $D/mods && cp -r "ref/mods/bundled" $D/mods/
# game config for the console
python "$CORE/game_toml.py" "$PROJ/$PS4R_GAME_TOML" $D/game.toml
# cheats must be part of the mod plan; the menu keeps them off until switched on
python "$CORE/menu_manifest.py" $D/mods/bundled
(cd $D && find . -type f | sed 's|^\./||' | sort) > $P/assets/files.txt

export MSYS2_ARG_CONV_EXCL='*'
"$BIN/create-fself.exe" -in game.elf --out game.oelf --eboot $P/eboot.bin --paid 0x3800000000000011
cd $P
sfo() { "$BIN/PkgTool.Core.exe" "$@" >/dev/null; }
sfo sfo_new sce_sys/param.sfo
set_int() { sfo sfo_setentry sce_sys/param.sfo "$1" --type Integer --maxsize 4 --value "$2"; }
set_str() { sfo sfo_setentry sce_sys/param.sfo "$1" --type Utf8 --maxsize "$2" --value "$3"; }
set_int APP_TYPE 1
set_str APP_VER 8 "$VERSION"
set_int ATTRIBUTE 0
set_str CATEGORY 4 gd
set_str CONTENT_ID 48 "$CONTENT_ID"
set_int DOWNLOAD_DATA_SIZE 0
set_int SYSTEM_VER 0
set_str TITLE 128 "$TITLE"
set_str TITLE_ID 12 "$TITLE_ID"
set_str VERSION 8 "$VERSION"
FILES="eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png"
[ -f sce_sys/pic1.png ] && FILES="$FILES sce_sys/pic1.png"
FILES="$FILES $(find sce_module assets -type f | sort | tr '\n' ' ')"
"$BIN/create-gp4.exe" -out pkg.gp4 --content-id="$CONTENT_ID" --files "$FILES"
MSYS2_ARG_CONV_EXCL= python "$CORE/fix_gp4.py" pkg.gp4
"$BIN/PkgTool.Core.exe" pkg_build pkg.gp4 .. >/dev/null
cd ..
echo "validation failures: $("$BIN/PkgTool.Core.exe" pkg_validate "$CONTENT_ID.pkg" | grep -c FAIL || true)"
ls -l ./*.pkg
