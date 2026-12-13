# Lists the sources of the PC runtime target (from its build.ninja), without
# the generated game shards.
import re, sys
game_c = re.compile("/generated/" + sys.argv[2])
for line in open(sys.argv[1], encoding="utf-8"):
    m = re.match(r"build \S*CMakeFiles/psx-runtime\.dir/\S+\.(?:obj|res): \S+ (.+?)(?: \|| \|\||$)", line.rstrip("\n"))
    if m:
        p = m.group(1).replace("$ ", " ").replace("$:", ":")
        if not game_c.search(p.replace("\\", "/")) and not p.endswith(".rc"):
            print(p.replace("\\", "/"))
