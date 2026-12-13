#!/usr/bin/env python3
"""Turns harness shots into website/img/*.png, docs/guide_img/*.png and the friend/foe legend."""
import os, sys
from PIL import Image, ImageDraw, ImageFont
F = sys.argv[1] if len(sys.argv) > 1 else "/tmp/vg_shots"
os.makedirs("website/img", exist_ok=True); os.makedirs("docs/guide_img", exist_ok=True)
def shot(t):
    if t in ("title", "hangar"): return Image.open(f"{F}/demo/{t}.ppm").convert("RGB")
    if t == "over": return Image.open(f"{F}/late/over.ppm" if os.path.exists(f"{F}/late/over.ppm") else f"{F}/over.ppm").convert("RGB")
    if t.startswith("L"): return Image.open(f"{F}/late/shot_{t[1:]}.ppm").convert("RGB")   # late-game run
    return Image.open(f"{F}/shot_{t}.ppm").convert("RGB")
def big(im, k=2): return im.resize((im.size[0] * k, im.size[1] * k), Image.NEAREST)
WEB = {"title": "title", "hangar": "hangar", "52.0": "defend", "365.0": "warpgate", "91.0": "fork",
       "610.0": "salvage", "800.0": "flagship", "L2185.0": "leviathan", "L1770.0": "seraph"}
for t, n in WEB.items(): big(shot(t)).save(f"website/img/screen_{n}.png", optimize=True)
GUIDE = {"title": "title", "hangar": "hangar", "19.5": "relay", "52.0": "defend", "91.0": "fork", "92.8": "warp",
         "119.0": "gates", "150.0": "tow", "196.0": "leviathan_g1", "238.0": "courier", "365.0": "jumpstart",
         "380.8": "evolution", "610.0": "salvage", "800.0": "flagship", "1044.8": "courier_drop", "1076.0": "leviathan_g2",
         "1250.0": "tier_halo", "L2055.6": "core_overload", "L2185.0": "leviathan_g4", "L1770.0": "tier_seraph",
         "L2000.0": "depth5_lance", "L1705.0": "citadel_deep", "over": "game_over"}
for t, n in GUIDE.items(): big(shot(t)).save(f"docs/guide_img/{n}.png", optimize=True)
for t, n in [("380.8", "ship_modules"), ("L1770.0", "ship_seraph"), ("L2054.0", "ship_damaged")]:
    tf = f"{F}/late/shot_{t[1:]}.txt" if t.startswith("L") else f"{F}/shot_{t}.txt"
    x, y = [int(float(v)) for v in open(tf).read().split()]
    big(shot(t).crop((x - 48, y - 34, x + 48, y + 30)), 3).save(f"docs/guide_img/{n}.png")
S = "assets/sprites"
groups = [("YOURS  -  lime + teal: collect it, protect it, fly it", (135, 240, 60),
           ["ship_s1", "ship_s2", "ship_s3", "escort_a", "shot_base", "shot_pulse", "shot_rail", "shot_scatter", "pk_pulse", "pk_rail", "pk_hunter",
            "pk_aegis", "pk_tractor", "pk_xp_m", "pk_repair", "pk_bomb", "pk_credit", "relay_cue", "core_cell", "cargo_pod"]),
          ("HOSTILE  -  plum + magenta: it hurts you", (255, 40, 220),
           ["scout_a", "scout_d", "inter_a", "bug_a", "spider_a", "gunship_a", "turret_a", "mine_hot", "eorb_m", "eorb_p", "eorb_v", "ebolt_m", "ebolt_p", "eswirl", "ebeam"]),
          ("SOLID  -  grey: blocks shots, hurts on contact", (170, 170, 180), ["rock_0", "rock_1", "rock_s", "mine_a"])]
K, W = 3, 1040
rows = [(t, c, [Image.open(f"{S}/{n}.png").convert("RGBA") for n in ns]) for t, c, ns in groups]
H = sum(40 + max(i.size[1] for i in ims) * K + 18 for _, _, ims in rows) + 10
L = Image.new("RGB", (W, H), (16, 18, 22)); d = ImageDraw.Draw(L)
try: font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 18)
except Exception: font = None
y = 10
for title, col, ims in rows:
    d.text((14, y), title, fill=col, font=font); y += 34
    x = 14; mh = max(i.size[1] for i in ims) * K
    for im in ims:
        b = im.resize((im.size[0] * K, im.size[1] * K), Image.NEAREST)
        if x + b.size[0] > W - 10: break
        L.paste(b, (x, y + (mh - b.size[1]) // 2), b); x += b.size[0] + 12
    y += mh + 18
L.save("docs/guide_img/friend_foe.png")
# sub-space
def sub(d, t): return Image.open(f"{F}/{d}/shot_{t}.ppm").convert("RGB")
big(sub("portal_tow", "1579.8")).save("docs/guide_img/portal_tow.png", optimize=True)
big(sub("portal_open", "1589.0")).save("docs/guide_img/portal_open.png", optimize=True)
row = Image.new("RGB", (3 * 320 + 2 * 6, 240), (16, 18, 22))
for i, L in enumerate((1, 3, 6)): row.paste(sub("sub_l%d" % L, "803.5"), (i * 326, 0))
big(row).save("docs/guide_img/subspace_layers.png", optimize=True)
print("website/img:", len(WEB), " docs/guide_img:", len(GUIDE) + 4)
