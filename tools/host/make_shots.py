#!/usr/bin/env python3
"""Turns harness shots into website/img/*.png, docs/guide_img/*.png and the friend/foe legend."""
import os, sys
from PIL import Image, ImageDraw, ImageFont
F = sys.argv[1] if len(sys.argv) > 1 else "/tmp/vg_shots"
os.makedirs("website/img", exist_ok=True); os.makedirs("docs/guide_img", exist_ok=True)
def shot(t): return Image.open(f"{F}/title.ppm" if t == "title" else f"{F}/shot_{t}.ppm").convert("RGB")
def big(im, k=2): return im.resize((im.size[0] * k, im.size[1] * k), Image.NEAREST)
WEB = {"title": "title", "52.0": "defend", "91.3": "fork", "157.0": "warpgate", "200.0": "salvage", "363.0": "citadel", "580.0": "leviathan"}
for t, n in WEB.items(): big(shot(t)).save(f"website/img/screen_{n}.png", optimize=True)
GUIDE = {"title": "title", "20.6": "relay", "52.0": "defend", "70.0": "module_toast", "91.3": "fork", "92.6": "warp", "118.0": "gates",
         "157.0": "jumpstart", "200.0": "salvage", "363.0": "citadel", "433.6": "tow", "485.1": "hostile_fire", "485.4": "core_overload", "580.0": "leviathan"}
for t, n in GUIDE.items(): big(shot(t)).save(f"docs/guide_img/{n}.png", optimize=True)
for t, n in [("70.0", "ship_modules"), ("206.0", "ship_shield"), ("485.1", "ship_damaged")]:
    x, y = [int(v) for v in open(f"{F}/shot_{t}.txt").read().split()]
    big(shot(t).crop((x - 36, y - 34, x + 36, y + 30)), 4).save(f"docs/guide_img/{n}.png")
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
print("website/img:", len(WEB), " docs/guide_img:", len(GUIDE) + 4)
