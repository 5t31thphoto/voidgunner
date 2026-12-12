#!/usr/bin/env python3
"""Builds the standalone Livery Studio: studio_template.py + the game's hull sprites and built-in
liveries -> website/downloads/voidgunner_livery_studio.py (one file, stdlib only).
Run from the repo root after re-baking skins (tools/atlas/bake_skins.py) or editing skins.cpp."""
import re, os

src = open("src/gen/skin_sprites.cpp").read()
arrays = dict((m.group(1), [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2))])
              for m in re.finditer(r"static const uint8_t (\w+)\[\d+\] = \{(.*?)\};", src, re.S))
sprites = []
for w, h, name in re.findall(r"\{(\d+), (\d+), (\w+)\}", src.split("SKIN_SPRITES[SKN_COUNT]")[1]):
    w, h, b = int(w), int(h), arrays[name]
    stride = (w + 1) // 2
    rows = []
    for y in range(h):
        rows.append("".join("%x" % ((b[y * stride + x // 2] & 15) if x & 1 else (b[y * stride + x // 2] >> 4)) for x in range(w)))
    sprites.append((w, h, rows))

sk = open("src/game/skins.cpp").read()
body = sk.split("static const SkinDef BUILTIN[] = {")[1].split("};")[0]
PAT = ["NONE", "STRIPES", "TIGER", "ZEBRA", "CAMO", "DIGI", "CHECKER", "SPLIT", "RACING", "CHEVRON", "FADE", "FLAMES",
       "SPOTS", "PLATES", "CARBON", "CIRCUIT", "STARS", "SCALES", "DAZZLE", "GRID", "SPLATTER"]
ANI = ["NONE", "PRISM", "PULSE", "TWINKLE", "BREATHE", "SCROLL"]
RAR = {"C": 0, "R": 1, "E": 2, "L": 3}
MASK = {"H": 1, "P": 2, "T": 4, "G": 8}
builtins = []
for m in re.finditer(r'\{"([^"]+)", (\w), PT_(\w+), ([^,]+), (\d+), AN_(\w+), (0x\w+), (0x\w+), (0x\w+), (0x\w+), (0x\w+|0), (0x\w+|0)\}', body):
    name, r, pat, mask, scale, anim, hull, paint, trim, glow, p1, p2 = m.groups()
    mk = 0 if mask.strip() == "0" else sum(MASK[t.strip()] for t in mask.split("|"))
    builtins.append(dict(name=name, rarity=RAR[r], pattern=PAT.index(pat), mask=mk, scale=int(scale), anim=ANI.index(anim),
                         hull=int(hull, 16), paint=int(paint, 16), trim=int(trim, 16), glow=int(glow, 16),
                         pat=int(p1, 16), pat2=int(p2, 16)))

def sprite_lit(s):
    w, h, rows = s
    return "(%d, %d, [%s])" % (w, h, ", ".join("[%s]" % ",".join(str(int(c, 16)) for c in r) for r in rows))

t = open("tools/livery_studio/studio_template.py").read()
t = t.replace("SPRITES = None  # @@SPRITES@@", "SPRITES = [\n    " + ",\n    ".join(sprite_lit(s) for s in sprites) + "]  # hull S1, S2, S3, escort, drone")
t = t.replace("BUILTINS = None  # @@BUILTINS@@", "BUILTINS = [\n    " + ",\n    ".join(repr(b) for b in builtins) + "]")
os.makedirs("website/downloads", exist_ok=True)
out = "website/downloads/voidgunner_livery_studio.py"
open(out, "w").write(t)
print(out, len(builtins), "liveries", len(sprites), "sprites", os.path.getsize(out) // 1024, "KB")
