#!/usr/bin/env python3
"""PSX to PS4: builds a pkg from a PSXRecomp PC project without changing it.

  python ps4recomp.py <game> [step ...] [--all]

Steps (default: build pkg):
  ref     PC build in work/<game>/ref; supplies source list, BIOS and mods
  aot     translate code the game loads from disc (needs aot_profile)
  build   compile and link for PS4 (--all: recompile every file)
  pkg     package work/<game>/<content id>.pkg

Optional speed-up (profile-guided), then run build pkg again:
  pgo-build  instrumented PC build in work/<game>/pgo
  pgo-run    play it (load a game, change maps), quit, profile is saved
"""
import os, shutil, subprocess, sys, tomllib

ROOT = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/")
CORE = ROOT + "/core"
LLVM = os.path.expanduser("~/.local/share/retcomm/toolchains/cmake-clang-v1/1.0.14/bin").replace("\\", "/")


def run(*cmd, env):
    print("+", " ".join(cmd), flush=True)
    if subprocess.run(cmd, env=env).returncode:
        sys.exit("step failed")


def write_menu(g, work):
    """Table of the game's menu entries (core/compat/orbis_menu.h)."""
    menu = g.get("menu", {})
    rows = [(1, c["label"], c["package"], c["feature"], c["plugin"]) for c in menu.get("cheats", [])]
    rows += [(2, m["label"], m["package"], m["feature"], "") for m in menu.get("mods", [])]
    text = '#include "orbis_menu.h"\nconst OrbisMenuItem orbis_menu_items[] = {\n'
    for kind, *values in rows:
        text += "    { %d, %s },\n" % (kind, ", ".join('"%s"' % v for v in values))
    text += '    { 0, "", "", "", "" } };\nconst int orbis_menu_item_count = %d;\n' % len(rows)
    path = work + "/gen/orbis_menu_items.c"
    if not os.path.exists(path) or open(path).read() != text:
        with open(path, "w", newline="\n") as f:
            f.write(text)


def pgo_run(g, proj, work, env):
    """Run the instrumented PC build like the console runs the game."""
    d, raw = work + "/pgo", work + "/profile"
    os.makedirs(raw, exist_ok=True)
    os.makedirs(d + "/saves", exist_ok=True)
    with open(proj + "/" + g["game_toml"], encoding="utf-8") as f:
        toml = f.read().replace('renderer = "opengl"', 'renderer = "software"')
    with open(d + "/game.toml", "w", encoding="utf-8", newline="\n") as f:
        f.write(toml)
    env = dict(env, LLVM_PROFILE_FILE=raw + "/run-%p.profraw",
               PSX_INTERNAL_RESOLUTION="native", PSX_SUPERSAMPLE="1.0")
    subprocess.run([d + "/" + g["exe"] + ".exe", "--no-launcher", "--renderer", "software",
                    "--game", d + "/game.toml", "--disc", g["disc_dir"] + "/" + g["cue"],
                    "--memcard-dir", d + "/saves"], cwd=d, env=env)
    files = [raw + "/" + f for f in os.listdir(raw) if f.endswith(".profraw") and os.path.getsize(raw + "/" + f)]
    if not files:
        sys.exit("no profile written: quit the game normally (close the window)")
    run(LLVM + "/llvm-profdata.exe", "merge", "-o", work + "/game.profdata", *files, env=env)


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    if not args:
        sys.exit(__doc__)
    name, steps = args[0], args[1:] or ["build", "pkg"]
    gdir = ROOT + "/games/" + name
    with open(gdir + "/ps4.toml", "rb") as f:
        g = tomllib.load(f)
    proj = os.path.abspath(os.path.join(ROOT, g["project"])).replace("\\", "/")
    work = ROOT + "/work/" + name
    os.makedirs(work + "/gen", exist_ok=True)

    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")       # keep the PC project clean
    env["PATH"] = LLVM.replace("/", os.sep) + os.pathsep + env["PATH"]
    values = {"PROJECT": proj, "WORK": work, "NAME": name, "DATA": "/data/recompdev/" + name,
              "DISC_DIR": g["disc_dir"], "CUE": g["cue"], "BIN": g["bin"], "EXE": g["exe"],
              "GAME_C": g["game_c"], "GAME_TOML": g["game_toml"], "TITLE": g["title"],
              "TITLE_ID": g["title_id"], "CONTENT_ID": g["content_id"], "VERSION": g["version"],
              "IDLE_SITES": ",".join(g.get("idle_sites", []))}
    env.update({"PS4R_" + k: v for k, v in values.items()})
    env["PS4R_COVER"] = gdir + "/" + g["cover"] if "cover" in g else ""
    env["PS4R_OFF"] = ",".join(g.get("features_off", []))
    env["PS4R_CHEATS"] = ",".join(c["feature"] for c in g.get("menu", {}).get("cheats", []))
    bash = shutil.which("bash", path=r"C:\Program Files\Git\bin") or "bash"

    for step in steps:
        if step == "ref":
            run("cmake", "-S", proj, "-B", work + "/ref", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                "-DCMAKE_C_COMPILER=" + LLVM + "/clang.exe", "-DCMAKE_CXX_COMPILER=" + LLVM + "/clang++.exe", env=env)
            run("cmake", "--build", work + "/ref", "--parallel", env=env)
        elif step == "aot":
            run(sys.executable, proj + "/psxrecomp/tools/aot_overlay_pipeline.py", "static",
                "--profile", gdir + "/" + g["aot_profile"], "--game-toml", proj + "/game.toml",
                "--recompiler", proj + "/psxrecomp/recompiler/build/psxrecomp-game.exe",
                "--work-dir", work + "/aot/work", "--out-dir", work + "/aot/static", env=env)
        elif step == "build":
            with open(work + "/sources.txt", "w") as out:
                subprocess.run([sys.executable, CORE + "/list_sources.py", work + "/ref/build.ninja", g["game_c"]],
                               stdout=out, env=env, check=True)
            run(sys.executable, CORE + "/gen_prof.py", work + "/gen", env=env)
            run(sys.executable, CORE + "/gen_rthread.py", work + "/gen", env=env)
            write_menu(g, work)
            run(sys.executable, CORE + "/compile.py", *[a for a in argv if a == "--all"], env=env)
            run(bash, CORE + "/link.sh", env=env)
        elif step == "pkg":
            run(bash, CORE + "/package.sh", env=env)
        elif step == "pgo-build":
            flag = "-fprofile-instr-generate"
            run("cmake", "-S", proj, "-B", work + "/pgo", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                "-DCMAKE_C_COMPILER=" + LLVM + "/clang.exe", "-DCMAKE_CXX_COMPILER=" + LLVM + "/clang++.exe",
                "-DCMAKE_C_FLAGS=" + flag, "-DCMAKE_CXX_FLAGS=" + flag, "-DCMAKE_EXE_LINKER_FLAGS=" + flag,
                "-DPSX_NATIVE_STATIC_CALLS=ON", env=env)
            run("cmake", "--build", work + "/pgo", "--parallel", env=env)
        elif step == "pgo-run":
            pgo_run(g, proj, work, env)
        else:
            sys.exit("unknown step " + step)


if __name__ == "__main__":
    main(sys.argv[1:])
