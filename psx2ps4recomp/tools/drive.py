"""Runs the instrumented game and plays it from a command file.
Keys go to the game window only (PostMessage), so the desktop stays usable.
usage: python tools/drive.py <game> <command file>   (run pgo-build first)
The command file may grow while the script runs; screenshots land next to it.
commands: tap KEY [n] | hold KEY seconds | walk seconds | shot name | wait s | quit"""
import ctypes, ctypes.wintypes as W, os, subprocess, sys, time

GAME, CMDS = sys.argv[1], os.path.abspath(sys.argv[2])
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HERE = os.path.dirname(CMDS)
sys.path.insert(0, ROOT + "/tools")
import ps4                                   # png writer

u, g, k = ctypes.windll.user32, ctypes.windll.gdi32, ctypes.windll.kernel32
u.SetProcessDPIAware()
VK = {"up": (0x26, 1), "down": (0x28, 1), "left": (0x25, 1), "right": (0x27, 1),
      "cross": (0x58, 0), "circle": (0x53, 0), "square": (0x5A, 0), "triangle": (0x41, 0),
      "start": (0x0D, 0)}
Proc = ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)


def window():
    found = []
    def cb(h, _):
        pid = W.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(pid))
        p = k.OpenProcess(0x1000, False, pid.value)
        if p:
            buf, n = ctypes.create_unicode_buffer(600), W.DWORD(600)
            if k.QueryFullProcessImageNameW(p, 0, buf, ctypes.byref(n)):
                if "\\work\\%s\\pgo\\" % GAME in buf.value.lower() and u.IsWindowVisible(h):
                    r = W.RECT()
                    u.GetClientRect(h, ctypes.byref(r))
                    if r.right > 200:
                        found.append(h)
            k.CloseHandle(p)
        return True
    u.EnumWindows(Proc(cb), 0)
    return found[0] if found else None


def key(h, name, down):
    vk, ext = VK[name]
    lp = 1 | (u.MapVirtualKeyW(vk, 0) << 16) | (ext << 24)
    if not down:
        lp |= 0xC0000000
    u.PostMessageW(h, 0x100 if down else 0x101, vk, W.LPARAM(ctypes.c_long(lp & 0xFFFFFFFF).value))


def hold(h, name, sec):
    key(h, name, True)
    time.sleep(sec)
    key(h, name, False)
    time.sleep(0.08)


def shot(h, path):
    r = W.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    w, ht = r.right, r.bottom
    dc = u.GetDC(h)
    mem = g.CreateCompatibleDC(dc)
    bmp = g.CreateCompatibleBitmap(dc, w, ht)
    g.SelectObject(mem, bmp)
    u.PrintWindow(h, mem, 3)                 # client area, full content
    class BMI(ctypes.Structure):
        _fields_ = [("size", W.DWORD), ("w", W.LONG), ("h", W.LONG), ("planes", W.WORD), ("bits", W.WORD),
                    ("comp", W.DWORD), ("img", W.DWORD), ("x", W.LONG), ("y", W.LONG), ("used", W.DWORD), ("imp", W.DWORD)]
    bi = BMI(40, w, -ht, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * ht * 4)
    g.GetDIBits(mem, bmp, 0, ht, buf, ctypes.byref(bi), 0)
    g.DeleteObject(bmp); g.DeleteDC(mem); u.ReleaseDC(h, dc)
    step = max(1, w // 960)
    sw, sh = w // step, ht // step
    raw = buf.raw
    small = b"".join(raw[(y * step * w + x * step) * 4:(y * step * w + x * step) * 4 + 4]
                     for y in range(sh) for x in range(sw))
    ps4.png(path, sw, sh, small)


log = open(HERE + "/drive.log", "w")
game = subprocess.Popen([sys.executable, "ps4recomp.py", GAME, "pgo-run"], cwd=ROOT,
                        stdout=log, stderr=log)
done = 0
while game.poll() is None:
    lines = open(CMDS).read().split("\n")[:-1] if os.path.exists(CMDS) else []
    h = window()
    if done >= len(lines) or not h:
        time.sleep(0.5)
        continue
    a = lines[done].split()
    done += 1
    if not a:
        continue
    if a[0] == "tap":
        for _ in range(int(a[2]) if len(a) > 2 else 1):
            hold(h, a[1], 0.12)
            time.sleep(0.5)
    elif a[0] == "hold":
        hold(h, a[1], float(a[2]))
    elif a[0] == "walk":                     # wander and talk/advance text
        end = time.time() + float(a[1])
        i = 0
        while time.time() < end and game.poll() is None:
            hold(h, ("up", "left", "down", "right", "up", "down")[i % 6], 0.9)
            for _ in range(3):
                hold(h, "cross", 0.12)
                time.sleep(0.25)
            i += 1
    elif a[0] == "shot":
        shot(h, HERE + "/" + a[1] + ".png")
    elif a[0] == "wait":
        time.sleep(float(a[1]))
    elif a[0] == "quit":
        u.PostMessageW(h, 0x0010, 0, 0)      # WM_CLOSE
        game.wait(120)
    print("done", done, lines[done - 1], flush=True)
print("game ended", game.returncode, flush=True)
