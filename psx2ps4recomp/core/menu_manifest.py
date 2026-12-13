"""Feature defaults in the copied manifests of the console package: the cheats in
PS4R_CHEATS on (so the menu can switch them), the features in PS4R_OFF off."""
import glob, os, re, sys

wanted = {f: value for var, value in (("PS4R_CHEATS", "true"), ("PS4R_OFF", "false"))
          for f in os.environ.get(var, "").split(",") if f}
found = set()
for path in glob.glob(sys.argv[1] + "/*/*/manifest.toml"):
    text = open(path, encoding="utf-8").read()
    for feature, value in wanted.items():
        text, n = re.subn(r'(\[\[feature\]\]\s*\nid = "%s"(?:(?!\[\[).)*?default_enabled = )(?:true|false)' % re.escape(feature),
                          r"\g<1>" + value, text, flags=re.S)
        if n:
            found.add(feature)
            open(path, "w", encoding="utf-8", newline="\n").write(text)
missing = set(wanted) - found
if missing:
    sys.exit("features not found: " + ", ".join(sorted(missing)))
