#!/usr/bin/env bash
set -euo pipefail
W="$PS4R_WORK"
T="${OO_PS4_TOOLCHAIN:-$HOME/.local/share/openorbis-0.5.4/x/OpenOrbis/PS4Toolchain}"
TW="$(cygpath -m "$T")"
export PATH="$HOME/.local/share/retcomm/toolchains/cmake-clang-v1/1.0.14/bin:$PATH"
# video side of SDL replaced by port/orbis_video.c
VIDEO=""
for f in Init InitSubSystem WasInit CreateWindow DestroyWindow GetWindowSize GetWindowFlags GetWindowID CreateRenderer DestroyRenderer RenderSetLogicalSize RenderGetLogicalSize GetRendererOutputSize CreateTexture DestroyTexture UpdateTexture LockTexture UnlockTexture SetTextureBlendMode SetRenderDrawColor RenderClear RenderFillRect RenderCopy RenderPresent; do VIDEO="$VIDEO --wrap=SDL_$f"; done
ld.lld -m elf_x86_64 -pie --script "$TW/link.x" --eh-frame-hdr -o "$W/game.elf" \
    "-L$TW/lib" -lc -lkernel -lkernel_exception -lc++ -lSceUserService -lSceVideoOut -lSceAudioOut \
    --wrap=clock_gettime --wrap=getcwd --wrap=realpath --wrap=malloc --wrap=calloc --wrap=realloc --wrap=freopen --wrap=_write --wrap=write --wrap=_writev --wrap=memcmp --wrap=stat --wrap=lstat --wrap=fstat $VIDEO -lSceSystemService \
    -lScePad -lSceSysmodule -lSceNet -lSDL2 "$TW/lib/crt1.o" "@$W/gen/wraps.txt" "@$W/gen/wraps_rt.txt" "@$W/objs.rsp" "$@"
