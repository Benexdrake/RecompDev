#!/bin/bash
# MM3D Test-Cheat (Phase 0 des UI-Mods): fuellt Items/Masken/Rubinen im Spielstand-RAM und legt einen neuen Zakuro-Save-State an.
# Nutzung (Git Bash): tools/mm3d_cheat_state.sh [quell-state-nr=1] [ziel-state-nr=2]
# Inventar-Adressen (EU, Rev 1, App-RAM, statisch): Rubinen u16 0x775318, Items[24] ab 0x775355, Masken[24] ab 0x77536D.
# Achtung: Masken-Index 4 (ID 0x36) loest ein Dunkel-Menue aus, wird ausgelassen. Nur mit Test-Spielstand nutzen.
SRC=${1:-1}; DST=${2:-2}
Z="c:/Users/BeneX Drake/Desktop/Development/zakuro"
D="$APPDATA/zakuro/states/0004000000125600"
ROM="C:/Roms/Legend of Zelda, The - Majora's Mask 3D (Europe) (En,Fr,De,Es,It) (Rev 1).3ds"
FRAME=$(python -c "
import struct,sys
print(58527)")   # Frame des Quell-States (State 1); fuer andere States anpassen
ITEMS=$(python -c "l=[0,1,2,3,4,6,7,8,9,0xa,0xc,0xe,0xf,0x10]+list(range(0x30,0x37))+[0xff]*3;print(''.join('%02x'%i for i in l))")
MASKS=$(python -c "print(''.join('ff' if i==4 else '%02x'%(0x32+i) for i in range(24)))")
cd "$Z"
ZAKURO_FIND_RECOMPILED=1 ZAKURO_RASTERIZER=hardware ZAKURO_RESOLUTION=1 ZAKURO_DATA="$APPDATA/zakuro" \
ZAKURO_LOAD="$D/$SRC.state" \
ZAKURO_POKE="$FRAME:0x775316:3030;$FRAME:0x77531e:01;$FRAME:0x775355:$ITEMS;$FRAME:0x77536D:$MASKS;$FRAME:0x775318:f401" \
ZAKURO_SAVE_AT="$((FRAME+30)):$D/$DST.state" \
target/release/examples/boot.exe "$ROM" $((FRAME+40)) 2>&1 | grep -E "poked|saved|could not"
