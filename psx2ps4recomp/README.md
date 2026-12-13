# psx2ps4recomp

Run statically recompiled PlayStation games natively on the **PS4**, built on
[psxrecomp](https://github.com/mstan/psxrecomp) and the
[OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain).

`psx2ps4recomp` takes a finished PSXRecomp PC project and builds a PS4 pkg from
it. The PC project is only read; everything that gets generated lands in
`work/<game>/`.

| | |
|---|---|
| Input | a built PSXRecomp PC project and your own disc (`.cue` + `.bin`) |
| Output | a PS4 pkg for a jailbroken console |
| Build host | Windows |
| Tested on | PS4 Pro, firmware 11.02, GoldHEN |

## Games

| Game | PC project | Status |
|---|---|---|
| Alundra (US, SLUS-00553) | [Alundra-Recomp](https://github.com/Benexdrake/Alundra-Recomp) | **Runs at full speed** (59 fps) with 16:9, menu and save states |
| Breath of Fire III | [BreathOfFire3-Recomp](https://github.com/Benexdrake/BreathOfFire3-Recomp) | next |
| Breath of Fire IV | [BreathOfFire4-Recomp](https://github.com/Benexdrake/BreathOfFire4-Recomp) | open |
| Legend of Dragoon | [LegendOfDragoon-Recomp](https://github.com/Benexdrake/LegendOfDragoon-Recomp) | open |

## Download

There is no download. A pkg contains the recompiled game code and the game disc,
so none is published here: you build it yourself from your own copy of the game,
for private use only.

## What is built in

- **Native code instead of emulation:** the game runs as compiled x86-64 code,
  including the code it loads from disc (translated ahead of time).
- **Video** directly through `sceVideoOut`, with drawing and output on their own
  threads.
- **Pad and sound.**
- **In-game menu** with save/load, FPS display, restart, and per-game cheats and
  mod switches.
- **Save states and fast forward.**
- **Mods of the PC project**, such as 16:9 widescreen and the HUD in the screen
  corners.
- **Speed work:** VSync wait loops are skipped, and an optional profile-guided
  build roughly halved the stutter on Alundra's map changes.
- **Home screen icon and background** from your own cover image.
- **Remote control from the PC** for testing: screenshots, button presses,
  profiling (`tools/ps4.py`).

### Controls

The buttons are the same as on the PlayStation. Options is Start, a touch pad
click is Select.

| Buttons | Action |
|---|---|
| Touch pad + L3 | menu |
| Touch pad + R1 | save states (D-pad: slot, square: save, cross: load, circle: close) |
| Touch pad + L1 (hold) | fast forward |
| Touch pad + R3 | rewind (feature off by default) |
| L1 + R1 + square | toggle the HP cheat, if enabled in the menu |

### Not yet tested

For Alundra: later areas, videos, long play sessions, and 16:9 switched off with
the other mods on. There is still a short drop in frame rate on map changes.

Only Alundra has been built so far, so a second game will probably show things
that are still hard-wired to it.

## Requirements

- the retcomm Clang toolchain (`cmake-clang-v1` 1.0.14)
- [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) v0.5.4
  (another location: set `OO_PS4_TOOLCHAIN`)
- Git Bash
- Python 3.11 or newer with Pillow
- the PC project of the game, including `generated/`, with `psxrecomp` at commit
  `cb7b947f`
- your own disc as `.cue` + `.bin`

## Quick start

The PC project is expected next to this folder. `games/<game>/ps4.toml` holds the
paths, so adjust `disc_dir` to where your disc is.

```bash
cd psx2ps4recomp
python ps4recomp.py alundra ref aot build pkg   # first build
python ps4recomp.py alundra                     # later: build + pkg
```

The result is `work/alundra/<content id>.pkg`. Copy it to the console and install
it there.

Optional profile-guided build: run `pgo-build pgo-run`, play for a while, close
the window, then run `build pkg` again.

## Adding a game

### 0. Prerequisites

- The PC project has been built once: `generated/` exists, the disc is available
  as `.cue` + `.bin`, and there is a `packaging/release/game.toml`.
- `psxrecomp` is at commit `cb7b947f` (the Alundra, Breath of Fire III/IV and
  Legend of Dragoon projects are all on it). The PS4 adaptations replace text
  passages in copies of the framework and stop with an `assert` if that code has
  changed.

### 1. Create `games/<game>/ps4.toml`

Use `games/alundra/ps4.toml` as the template.

| Field | Meaning |
|---|---|
| `project` | path to the PC project, e.g. `../bof3-recomp` |
| `disc_dir`, `cue`, `bin` | disc files, they go into the pkg |
| `game_toml` | `packaging/release/game.toml` |
| `game_c` | regex for the game files in `generated/`, e.g. `SLES_013\.04_(dispatch\|full_\d+)\.c$` |
| `exe` | name of the PC exe without `.exe` |
| `title`, `title_id`, `content_id`, `version` | every game needs its own title ID (`RCDP00011`, ...); raise the version with every pkg |
| `cover` | square image in the game folder, becomes icon and background (not in git) |
| `idle_sites` | VSync wait loops (step 3), empty at first |
| `aot_profile` | `aot_overlays.json` (step 4) |
| `features_off` | mod features that are off by default on the console |
| `[menu]` | `cheats` and `mods`; labels may only use capitals, digits, `/ - : + *` |

### 2. First without mods and in 4:3

Put all mods of the game into `features_off`. Only when that runs, add 16:9, then
the other mods. 3D games (such as Breath of Fire III) need `gte_game_mode` and
the cull sites of the PC project for 16:9. PAL games run at 60 Hz, as on the PC.

### 3. Find the VSync wait loop (most important speed step)

Without an entry the PS4 emulates every round of the wait loop (Alundra title
screen: 25 instead of 59 fps). Find the hot function with
`PS4_PORT=9501 python tools/ps4.py prof 5`, check in the PC project that it only
waits for the VBlank counter (a timeout counter on the stack, nothing else), and
enter the addresses. Alundra has one loop in the title program and one in the
game program. `idle skips 300` per 5 s in the log means it works.

### 4. Translate loaded code ahead of time

Code that the game loads from disc otherwise runs in the interpreter (Alundra
without this: 9 fps). Create `aot_overlays.json` with the disc hash, the file and
the excluded data ranges, then run the `aot` step. Check with
`python tools/ps4.py stats`: static hits are high and `interp_insns` hardly grows.

### 5. Menu and cheats

The menu on touch pad + L3 exists for all games (save/load, FPS display,
restart). Cheats must be vblank plugins of the game; they take effect at once.
Mods take effect from the next start.

### 6. Profile-guided build (only when everything runs)

Run `pgo-build`, then play: either yourself (`pgo-run`, close the window
normally) or by script with `python tools/drive.py <game> <command file>`
(commands `tap`, `hold`, `walk`, `shot`, `wait`, `quit`; key presses only go to
the game window). Then run `build pkg`. `work/<game>/pgo-warnings.txt` shows what
does not match the profile.

### 7. Check on the console

Screenshots and buttons: `PS4_PORT=9501 python tools/ps4.py shot x.png`, then
`press up 70`, `stats` or `prof 5`. `prof` needs the `work/<game>/game.elf` that
matches the installed version (default is Alundra, otherwise pass the path as the
second argument).

The log is in `/data/recompdev/<game>/log.txt` (FTP port 2121), start markers in
`boot.txt`. The line `orbis: pacing:` reports late frames and the longest frame.

In Git Bash, set `export MSYS_NO_PATHCONV=1` before calling `tools/ps4.py` with
console paths, otherwise `/data/...` is turned into a Windows path. Example
upload: `python tools/ps4.py put work/<game>/<content_id>.pkg /data/pkg/<NAME>.pkg`.

## What the core already handles

- Picture directly through `sceVideoOut`, drawing and output on their own
  threads.
- Pad, sound, menu, home screen images.
- Workarounds for the PS4 toolkit (`core/port/orbis_fixes.c`,
  `orbis_memcmp.c`): `CLOCK_MONOTONIC` has a different number on the PS4;
  `getcwd`, `realpath` and `freopen` are stubs; `memcmp` is slow; `stat` returns a
  different structure (otherwise dates show 1970 and file sizes are wrong); there
  is no time zone without `TZ`.
- Framework adaptations as copies (`core/compile.py`): small debug buffers
  (otherwise the app does not start), debug recording removed, slow-motion button
  removed, 16:9 mirroring for the game's own drawing windows (dialog text).

Still to be generalised for more games: only Alundra has been built so far,
`tools/ps4.py prof` defaults to Alundra's `game.elf`, and `tools/drive.py` only
knows the default key mapping.

## Measurements (Alundra)

| Scene | 1.13 | 1.17 | 1.18 (PGO) |
|---|---|---|---|
| Title screen | 25 fps | 59 fps | 59 fps |
| Ship | 51 to 59 fps | 59 fps | 59 fps |

59 fps is full speed (59.94 Hz, rounded down).

Map change (door on the ship, 5 s window containing the change):

| | 1.17 | 1.18 |
|---|---|---|
| missing frames out of 300 | 62 to 72 | 33 to 41 |
| longest frame | 59 ms | 45 ms (first change 65 ms) |

The cause is pure CPU load while the map is loaded (not the disc), spread across
the runtime. Possible reserves: ThinLTO, a better profile.

## History (Alundra)

All entries are from 2026-12-13.

| Version / step | Result |
|---|---|
| 1.14: code cache, debug recording removed, log filter | title screen 28 fps |
| 1.15: wait loops entered | title screen 59 fps, ship mostly 59, stutter while talking |
| 1.16, 1.17: output no longer blocks, needless wait on VRAM upload removed | confirmed on the console |
| map change profiled | CPU load, not the disc |
| `psx2ps4recomp/` created | same sources and game data as 1.17, PC project unchanged |
| 1.18: profile recorded by script on the PC, parity recording removed | stutter on map changes roughly halved |
| 1.19, 1.20: slow motion removed, own menu | menu in use on the console |
| 1.21, 1.22: cover as icon and background, soft map edge off, FPS display off | built and uploaded |
| 1.23: save state date and time zone | confirmed: log shows `TZ LOC-1:00`, date and size are correct |

## Layout

| Path | Contents |
|---|---|
| `ps4recomp.py` | entry point for all build steps |
| `core/` | shared by all games: video, pad, sound, threads, framework adaptations (applied to copies), build, packaging |
| `games/<game>/` | `ps4.toml` (title ID, disc, wait loops, menu), `aot_overlays.json`, your `cover.jpg` (not in git) |
| `tools/` | `ps4.py`: remote control of the console (address: `PS4_IP`); `drive.py`: plays the PC build for the profile |
| `work/` | build output, never committed |

## Legal

You must own the original game. No disc images, game data, BIOS dumps, cover art
or pkg files are part of this project, and none of them may be committed. A built
pkg contains game code and the disc and must not be shared.

The original code here is under the [MIT license](LICENSE); the framework and
toolchain have their own terms, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). This is an unofficial fan
project, not affiliated with Sony or any game publisher.
