"""PC game.toml -> console game.toml: software renderer, pad on player 1, no
runtime overlay compiler, and the game's audited VSync wait loops."""
import os, re, sys

s = open(sys.argv[1], encoding="utf-8").read()
s = s.replace("overlay_cache = true", "overlay_cache = false")
sites = os.environ.get("PS4R_IDLE_SITES", "")
if sites:
    quoted = ", ".join('"%s"' % x for x in sites.split(","))
    s = s.replace("[runtime]", "[runtime]\nidle_skip_store_counter_sites = [%s]" % quoted)
s = s.replace('renderer = "opengl"', 'renderer = "software"')
s = s.replace("[controller]", '[controller]\np1_device = "controller"')
open(sys.argv[2], "w", encoding="utf-8", newline="\n").write(s)
