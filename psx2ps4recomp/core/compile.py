"""Compiles one game's runtime for Orbis from the PC build's source list.
Started by ps4recomp.py, which passes the game settings in PS4R_* variables."""
import os, re, subprocess, sys, shlex, hashlib
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.environ["PS4R_PROJECT"]     # the PC recomp project, only read
WORK = os.environ["PS4R_WORK"]        # everything written goes here
REF = WORK + "/ref"
T = (os.environ.get("OO_PS4_TOOLCHAIN") or os.path.expanduser("~/.local/share/openorbis-0.5.4/x/OpenOrbis/PS4Toolchain")).replace("\\", "/")
LLVM = os.path.expanduser("~/.local/share/retcomm/toolchains/cmake-clang-v1/1.0.14/bin").replace("\\", "/")
OUT = WORK + "/obj"
os.makedirs(OUT, exist_ok=True)

ninja = open(REF + "/build.ninja", encoding="utf-8").read()
block = re.search(r"\nbuild \S*psx-runtime\.dir/\S*main\.cpp\.obj:.*?\n((?:  .*\n)+)", ninja).group(1)
var = dict(l.strip().split(" = ", 1) for l in block.splitlines() if " = " in l)
def split(s):
    return shlex.split(s.replace("$ ", " ").replace("$:", ":").replace("$$", "$"))
def keep_define(d):
    return not re.match(r"-D(PSX_SDL3|LNG_SDL3|PSX_HAVE_VULKAN|RECOMP_|PSX_NATIVE_STATIC_CALLS|PSX_HAS_SETUP_WIZARD|PSX_HAS_CODEGEN_SETUP_HOST)", d)
def keep_include(i):
    return not re.search(r"VulkanSDK|cmake-clang-v1/latest/deps", i) and i != "-isystem"

# every source keeps the DEFINES/INCLUDES the PC build gives it
RULES = {}
for m in re.finditer(r"\nbuild \S*\.dir/\S+\.obj: \S+ (.+?)(?= \||\n)[^\n]*\n((?:  [^\n]*\n)*)", ninja):
    src = m.group(1).replace("$ ", " ").replace("$:", ":").replace("\\", "/")
    v = dict(l.strip().split(" = ", 1) for l in m.group(2).splitlines() if " = " in l)
    RULES[src] = ([d for d in split(v.get("DEFINES", "")) if keep_define(d)],
                  [i for i in split(v.get("INCLUDES", "")) if keep_include(i)])
defines = [d for d in split(var["DEFINES"]) if keep_define(d)]
inc = [i for i in split(var["INCLUDES"]) if keep_include(i)]
# code loaded from disc at run time, recompiled ahead of time (optional per game)
AOT = WORK + "/aot/static"
ORBIS = ["-DPSX_ORBIS=1", "-DPSX_NATIVE_STATIC_CALLS=1", "-DPSX_HAS_OVERLAY_DISPATCH=1", "-D_GNU_SOURCE", "-D_BSD_SOURCE",
         *("-DORBIS_%s=\"%s\"" % (k, os.environ["PS4R_" + k]) for k in ("DATA", "EXE", "CUE", "NAME"))]

COMMON = ["--target=x86_64-pc-freebsd12-elf", "-fPIC", "-funwind-tables", "-femulated-tls", "-march=btver2",
          "-O3", "-DNDEBUG", "-ffp-contract=off", "-isysroot", T] + [
          *ORBIS, "-DPSX_DISABLE_AUDIO_PCM_HISTORY=1", 
          "-I" + HERE + "/compat", "-I" + REF + "/_deps/psx_libchdr-src/deps/miniz-3.1.1",
          "-I" + REF + "/_deps/psx_libchdr-build/deps/miniz-3.1.1", "-DFMT_CONSTEVAL=",
          "-isystem", T + "/include/SDL2", "-include", "orbis_compat.h"]
SKIP = re.compile(r"/psx_runtime_menu\.c|/psx_fiber\.c|/recomp-ui/|gpu_vk_renderer|gpu_vk_pipeline|netplay_host_cpu_sdl3|/codegen_setup\.c|psxrecomp_codegen_host")

LIBS = {}
for m in re.finditer(r"\nbuild (\S+\.obj): \S+ (.+?)(?= \||\n)[^\n]*\n((?:  [^\n]*\n)*)", ninja):
    tm = re.search(r"CMakeFiles/(\S+?)\.dir/", m.group(1))
    src = m.group(2).replace("$ ", " ").replace("$:", ":").replace("\\", "/")
    if not tm or tm.group(1) in ("psx-runtime", "chdr-benchmark", "webpencode", "webpdemux", "sharpyuv"):
        continue
    if "_deps/" not in src and tm.group(1) != "psx_texture_image_decode":
        continue
    v = dict(l.strip().split(" = ", 1) for l in m.group(3).splitlines() if " = " in l)
    LIBS[src] = ([d for d in split(v.get("DEFINES", "")) if d != "-DMINIZ_NO_DEFLATE_APIS"]
                 + [i for i in split(v.get("INCLUDES", "")) if keep_include(i)])

# The framework keeps large debug history rings in .bss (~450 MB). A PS4 app
# cannot load that, so shrink them in patched copies (submodule stays untouched).
PATCHES = {
    "include/fntrace.h": [("FNTRACE_RING_CAP", "(1u << 10)")],
    "include/sio.h": [("SIO_TRACE_CAP", "(1 << 10)"), ("SIO_TXN_CAP", "(1 << 8)"),
                      ("SIO_IRQ_RING_CAP", "(1 << 10)")],
    "src/audio_trace.c": [("EV_RING_CAP", "(1u << 10)")],
    "src/spu.c": [("SPU_EVENT_CAP", "(1u << 10)")],
    "src/device_trace.c": [("DEVTRACE_RING_CAP", "(1u << 10)")],
    "src/parity_trace.c": [("PARITY_RING_CAP", "1024u")],
    "src/guest_cycle_profile.c": [("GCP_CAP", "(1u << 10)")],
    "src/debug_server.c": [(n, "1024") for n in ("""REC_CAP WRITE_TRACE_CAP WRITE_TRACE_BOOT_CAP WRITE_TRACE_ALL_CAP WRITE_TRACE_TRANS_CAP SIO_PC_TRACE_CAP SIO_CTRL_REG_TRACE_CAP RESTORE_TRACE_CAP THREAD_TRACE_CAP SREG_TRACE_CAP PROBE_TRACE_CAP DISPATCH_TRACE_CAP CHAIN_TRACE_CAP FN_TRACE_CAP FN_EXIT_TRACE_CAP CARD_MGR_TRACE_CAP BIOSCALL_RING_CAP MMIO_TRACE_CAP CARD_TRACE_CAP GP1_TRACE_CAP""").split()],
}
# Native-wide (16:9): a draw window inside a framebuffer (e.g. Alundra's
# dialogue text, clipped to x 32..289) must still be mirrored into the wide surface.
TEXT_PATCHES = {"src/gpu.c": ([(
    """    uint32_t base = draw_area_left;
    if (ws_is_fb_base(base)) gr_wide_set_target((int)base);""",
    """    uint32_t base = draw_area_left;
    for (int i = 0; i < ws_fb_n && !ws_is_fb_base(base); i++)
        if (draw_area_left > ws_fb_base[i] &&
            draw_area_right < ws_fb_base[i] + ws_nw_present_width() - 2 * ws_nw_offset())
            base = ws_fb_base[i];
    if (ws_is_fb_base(base)) gr_wide_set_target((int)base);""")], "")}
PATCHED = WORK + "/patched"
# Diagnostics the framework runs even with PSX_NO_DEBUG_TOOLS (write history,
# dispatch history): about 15 % of a frame on the console. Cut them out.
def cut(text, after, before):
    i = text.index(after) + len(after)
    return text[:i] + "\n" + text[text.index(before, i):]

def strip_fntrace(t):
    t = cut(t, "mod_runtime_on_dispatch(target);\n", "    /* On-the-fly string translation")
    t = cut(t, "text_xlate_on_dispatch(cpu, target);\n", "    if (!s_game_started && s_game_entry_phys != 0) {")
    i = t.index("    /* Honor the one-shot capture freeze")
    j = t.index("e->sp     = cpu->gpr[29];\n", i) + len("e->sp     = cpu->gpr[29];\n")
    return t[:i] + t[j:]

def strip_write_history(t):
    head = """static void history_record_live_write(uint32_t phys, uint32_t old_val,
                                    uint32_t new_val, uint8_t width)
{
"""
    assert t.count(head) == 1
    return t.replace(head, head + "    return;\n")

def strip_parity_writes(t):
    """Last-writer table of the parity tool: diagnostics only, on every RAM write."""
    t, n = re.subn(r"(?m)^[ \t]+parity_trace_note_write\(phys, \d, effective_store_pc\(\)\);\n", "", t)
    assert n == 3, n
    return t

def strip_slow_motion(t):
    """Touch pad + L3 cycled the game to 50/10/1 % speed: a debugging aid."""
    head = "const int slow_down = p1_host_present() &&"
    assert t.count(head) == 1
    return t.replace(head, "const int slow_down = 0 && p1_host_present() &&")

def menu_hooks_main(t):
    """In-game menu (port/orbis_menu.c): draw it while paused, and open the save
    state menu once Cross is released."""
    for old, new in (
        ("static void rewind_pause_present(void) {\n",
         'extern "C" void orbis_menu_draw(SDL_Renderer *r);\n'
         'extern "C" int orbis_menu_savestate_pending(void);\n'
         'extern "C" void orbis_menu_savestate_done(void);\n'
         "static void rewind_pause_present(void) {\n"),
        ("\n                           &s_sw_hold_dst);\n        host_osd_draw_sdl(sdl_renderer);\n",
         "\n                           &s_sw_hold_dst);\n        host_osd_draw_sdl(sdl_renderer);\n        orbis_menu_draw(sdl_renderer);\n"),
        ("    runtime_menu_chord_was = down;\n}\n",
         "    runtime_menu_chord_was = down;\n"
         "    if (orbis_menu_savestate_pending() && !p1_host_button_down(nullptr, SDL_CONTROLLER_BUTTON_A)) {\n"
         "        orbis_menu_savestate_done();\n"
         "        if (!savestate_menu_open) savestate_menu_toggle(0);\n"
         "    }\n}\n")):
        assert t.count(old) == 1, old
        t = t.replace(old, new)
    return strip_slow_motion(t)

def menu_gate_plugins(t):
    """Cheats are vblank plugins; the menu switches them while the game runs."""
    old = "            mod_invoke_vblank_plugin(plugin.id);\n"
    assert t.count(old) == 1
    t = t.replace(old, "            if (orbis_menu_plugin_allowed(plugin.id.c_str()))\n    " + old)
    head = 'extern "C" void mod_runtime_on_vblank(void) {'
    assert t.count(head) == 1
    return t.replace(head, 'extern "C" int orbis_menu_plugin_allowed(const char *id);\n' + head)

STRIP = {"src/mod_runtime.cpp": menu_gate_plugins, "src/main.cpp": menu_hooks_main, "src/fntrace.c": strip_fntrace, "src/debug_server.c": strip_write_history,
         "src/memory.c": strip_parity_writes}

# profile of an instrumented PC run (ps4recomp.py <game> pgo-run), optional
PROFILE = WORK + "/game.profdata"
if os.path.exists(PROFILE):
    # functions that differ from the PC build are reported in pgo-warnings.txt
    COMMON += ["-fprofile-instr-use=" + PROFILE, "-Wno-profile-instr-unprofiled",
               "-Wprofile-instr-out-of-date"]

for rel in sorted(set(PATCHES) | set(TEXT_PATCHES) | set(STRIP)):
    text = open(PROJ + "/psxrecomp/runtime/" + rel, encoding="utf-8").read()
    for name, value in PATCHES.get(rel, []):
        text, n = re.subn(r"(?m)^(#define\s+%s)\s+(\([^)]*\)|\S+)" % name, r"\g<1> " + value, text)
        assert n == 1, (rel, name, n)
    subs, tail = TEXT_PATCHES.get(rel, ([], ""))
    for old, rep in subs:
        assert text.count(old) == 1, (rel, old)
        text = text.replace(old, rep)
    text = STRIP.get(rel, lambda x: x)(text) + tail
    out_path = PATCHED + "/" + rel
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    if not os.path.exists(out_path) or open(out_path, encoding="utf-8").read() != text:
        with open(out_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

def sources():
    lines = open(WORK + "/sources.txt", encoding="utf-8").read().split("\n")
    out = [s for s in lines if s and not SKIP.search(s)]
    out += [PROJ + "/generated/" + f for f in sorted(os.listdir(PROJ + "/generated"))
            if re.match(os.environ["PS4R_GAME_C"], f)]
    for extra in (AOT, HERE + "/port", WORK + "/gen"):
        if os.path.isdir(extra):
            out += [extra + "/" + f for f in sorted(os.listdir(extra)) if f.endswith((".c", ".cpp"))]
    out = [x for x in out if x not in LIBS] + sorted(LIBS)
    return out

def obj(src):
    return OUT + "/" + os.path.basename(src) + "." + hashlib.md5(src.encode()).hexdigest()[:6] + ".o"

warnings = []

def one(src):
    if not os.path.isabs(src):
        src = PROJ + "/" + src
    o = obj(src)
    patched = PATCHED + "/" + src.split("/psxrecomp/runtime/")[-1]
    stale = src.split("/psxrecomp/runtime/")[-1] in (set(PATCHES) | set(TEXT_PATCHES) | set(STRIP)) and os.path.exists(o) \
        and os.path.getmtime(patched) > os.path.getmtime(o)
    stale = stale or (os.path.exists(PROFILE) and os.path.exists(o) and os.path.getmtime(PROFILE) > os.path.getmtime(o))
    if "--all" not in sys.argv and not stale and os.path.exists(o) and os.path.getmtime(o) > os.path.getmtime(src):
        return None
    cpp = src.endswith(".cpp")
    d, i = RULES.get(src, (defines, inc))
    base = COMMON[:10] + ["-I" + PATCHED + "/include"] + d + i + COMMON[10:]
    if src in LIBS:
        base = COMMON[:5] + ["-O3", "-DNDEBUG", "-isysroot", T] + LIBS[src] + [a for a in COMMON if a.startswith(("-fprofile", "-Wno-profile", "-Wprofile"))]
    if src.endswith("/runtime/src/main.cpp"):
        base = base + ["-Dmain=psx_runtime_main"]
    if src.startswith(AOT):
        base = ["-O2" if a == "-O3" else a for a in base]
    real = src
    rel = src.split("/psxrecomp/runtime/")[-1]
    if rel in PATCHES or rel in TEXT_PATCHES or rel in STRIP:
        real = PATCHED + "/" + rel
        base = base + ["-iquote", os.path.dirname(src)]
    cmd = [LLVM + ("/clang++" if cpp else "/clang")] + base
    cmd += ["-std=gnu++20", "-fexceptions", "-isystem", T + "/include/c++/v1"] if cpp else ["-std=gnu11"]
    cmd += ["-isystem", T + "/include", "-c", real, "-o", o]
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    if r.returncode:
        if os.path.exists(o):
            os.remove(o)
        return src, r.stderr
    warnings.extend(src + ": " + l for l in r.stderr.splitlines() if "profile" in l)
    return None

with ThreadPoolExecutor(os.cpu_count()) as ex:
    failed = [r for r in ex.map(one, sources()) if r]
with open(WORK + "/errors.txt", "w", encoding="utf-8") as f:
    for src, err in failed:
        f.write("=== " + src + "\n" + err + "\n")
with open(WORK + "/pgo-warnings.txt", "w", encoding="utf-8") as f:
    f.write("\n".join(warnings))
print("sources", len(sources()), "failed", len(failed), "profile warnings", len(warnings))
for src, err in failed:
    first = next((l for l in err.splitlines() if "error:" in l), "?")
    print(" ", os.path.basename(src), "|", re.sub(r"^.*?(error:)", r"\1", first)[:150])
with open(WORK + "/objs.rsp", "w", encoding="utf-8") as f:
    for s in sources():
        f.write('"' + obj(s if os.path.isabs(s) else PROJ + "/" + s) + '"\n')
sys.exit(1 if failed else 0)
