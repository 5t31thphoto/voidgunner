#!/usr/bin/env python3
"""
VoidGunner sprite slicer: cuts named, background-free sprites out of the source
art sheets in assets/source/ and writes them to assets/sprites/<name>.png at
the size the game draws them (320x240 screen).

Every sprite is listed by name in MANIFEST below, so the name always matches
the art. To change a sprite: fix its entry and re-run, or drop your own PNG
into assets/sprites/ (and remove its entry here so it is not overwritten).

  python3 tools/atlas/slice_sheets.py      # writes assets/sprites/*.png + preview
  python3 tools/atlas/bake_sprites.py      # packs them into src/gen/

Entry fields:
  sheet  key into SHEETS
  box    (x0, y0, x1, y1) in sheet pixels, or ("cell", col, row[, colspan, rowspan])
         for the 14x7 grid sheets
  rot    degrees counter-clockwise (art drawn facing right -> 90 faces up)
  h / w  target height or width in screen pixels (aspect kept)
  flip   mirror horizontally after rotation
"""
import os
from collections import deque
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "assets", "source")
OUT = os.path.join(ROOT, "assets", "sprites")
PREVIEW = os.path.join(ROOT, "tools", "out", "atlas", "sprites_preview.png")

SHEETS = {
    "P": "sheet_player.jpg",    # player ships, hardpoint guns, shots, thrusters, shields, impacts
    "E": "sheet_enemies.jpg",   # enemies, bosses, enemy fire, pickups
    "F": "sheet_fx.jpg",        # projectile / fx grid (module cards)
    "W": "sheet_world_a.jpg",   # relays, asteroids, turrets, salvage, credits, sirens, vortexes
    "B": "sheet_world_b.jpg",   # alternates: repair canisters, power nodes
    "Q": "sheet_quest.jpg",     # freighter states, salvage drone, receptacles, gates, cargo pods
}
GRID_COLS, GRID_ROWS = 14, 7

M = {}
def add(name, sheet, box, h=None, w=None, rot=0, flip=False, tol=None, pal=None):
    M[name] = dict(sheet=sheet, box=box, h=h, w=w, rot=rot, flip=flip, tol=tol, pal=pal)

# ---------------------------------------------------------------- friend / foe colour language
# yours  = lime + teal  (player, allies, pickups, quest objects)
# hostile = plum + magenta (enemy lights, enemy fire, armed hazards, bosses)
# pal="hostile": enemy art keeps its teal/white hull but its lime/green lights turn magenta
# pal="fire":    enemy projectiles: every saturated hue goes magenta, cores stay white-hot
# pal="friendly": pickups / allied art: plum and purple parts turn lime-teal
PAL = {
    "hostile":  ((65, 168), 312),
    "turret":   ((65, 205), 312),
    "fire":     ((40, 260), 312),
    "friendly": ((250, 345), 150),
}

# ---------------------------------------------------------------- player
add("ship_s1", "P", (42, 113, 212, 318), h=28, pal="friendly")
add("ship_s2", "P", (259, 115, 490, 321), h=31, pal="friendly")
add("ship_s3", "P", (517, 75, 774, 348), h=40, pal="friendly")
# unrecoloured hull sources for the palette-indexed livery system (tools/atlas/bake_skins.py);
# not packed into the atlas
add("skin_ship_s1", "P", (42, 113, 212, 318), h=28)
add("skin_ship_s2", "P", (259, 115, 490, 321), h=31)
add("skin_ship_s3", "P", (517, 75, 774, 348), h=40)
add("skin_escort", "Q", ("cell", 2, 0), h=15, rot=90)
add("skin_drone", "P", (1153, 270, 1221, 341), h=10)
# hardpoint attachments, mounted on the hull pointing up
add("hp_pulse",   "P", (1163, 75, 1321, 128), h=15, rot=-90)
add("hp_rail",    "P", (981, 75, 1135, 132), h=17, rot=90)
add("hp_scatter", "P", (1162, 143, 1322, 203), h=15, rot=-90, pal="friendly")
add("hp_hunter",  "P", (994, 232, 1038, 335), h=12, pal="friendly")
add("hp_aegis",   "P", (1153, 270, 1221, 341), h=10)
add("hp_tractor", "P", (1215, 221, 1276, 300), h=11)
# player shots (pointing up)
add("shot_base",    "P", (203, 438, 247, 466), h=8, rot=90)
add("shot_pulse",   "P", (58, 439, 103, 466), h=8, rot=90)
add("shot_rail",    "P", (318, 440, 584, 477), h=22, rot=-90)
add("shot_scatter", "P", (615, 416, 779, 543), w=10, rot=90)
add("shot_missile", "P", (809, 430, 1000, 472), h=13, rot=90)
add("muzzle_s", "P", (1046, 455, 1100, 506), h=8)
add("muzzle_m", "P", (1136, 436, 1219, 522), h=12)
add("boom_y",   "P", (1238, 411, 1356, 545), h=26)
# thrusters (hang below the engines), shield bubble, impacts
add("plume_s", "P", (42, 629, 166, 675), w=6, rot=90)
add("plume_l", "P", (207, 631, 381, 736), w=11, rot=90)
add("shield_bub", "P", (422, 617, 567, 755), h=40)
add("hit_0", "P", (612, 650, 686, 716), h=9)
add("hit_1", "P", (722, 638, 818, 730), h=13)
add("hit_2", "P", (850, 622, 988, 748), h=18)
add("hit_3", "P", (1016, 613, 1168, 753), h=24)
add("hit_4", "P", (1205, 613, 1356, 752), h=28)

# ---------------------------------------------------------------- enemies (already face down)
add("scout_a", "E", (17, 68, 108, 156), h=19, pal="hostile")
add("scout_b", "E", (126, 69, 203, 159), h=19, pal="hostile")
add("scout_c", "E", (222, 68, 302, 156), h=19, pal="hostile")
add("scout_d", "E", (322, 68, 395, 151), h=18, pal="hostile")
add("scout_e", "E", (416, 70, 503, 153), h=18, pal="hostile")
add("inter_a", "E", (16, 191, 180, 327), h=26, pal="hostile")
add("bug_a",   "E", (215, 189, 339, 326), h=24, pal="hostile")
add("spider_a", "E", (374, 188, 500, 329), h=26, pal="hostile")
add("gunship_a", "E", (16, 365, 241, 537), h=32, pal="hostile")
add("heavy_a", "E", (254, 367, 561, 526), h=46, rot=-90, pal="hostile")
add("boss_levi", "E", (565, 71, 983, 541), h=118, pal="hostile")
add("boss_cita", "E", (1012, 82, 1395, 539), h=114, pal="hostile")
# enemy fire (pointing down)
add("ebolt_m", "E", (17, 622, 193, 660), h=12, rot=-90, pal="fire")
add("ebolt_p", "E", (17, 662, 193, 700), h=12, rot=-90, pal="fire")
add("eorb_m", "E", (217, 625, 275, 683), h=8, pal="fire")
add("eorb_p", "E", (277, 625, 335, 683), h=8, pal="fire")
add("eorb_v", "E", (278, 685, 335, 745), h=9, pal="fire")
add("eswirl", "E", (350, 623, 411, 683), h=10, pal="fire")
add("ebeam",  "E", (439, 621, 667, 662), h=18, rot=-90, pal="fire")
# pickups
add("pk_pulse",   "E", (709, 624, 763, 665), w=16, pal="friendly")
add("pk_rail",    "E", (764, 624, 815, 665), w=16, pal="friendly")
add("pk_scatter", "E", (819, 624, 869, 665), w=16, pal="friendly")
add("pk_hunter",  "F", (1216, 227, 1298, 319), w=16, pal="friendly")
add("pk_aegis",   "F", (1015, 337, 1097, 429), w=16, pal="friendly")
add("pk_xp_s", "E", (1243, 673, 1281, 748), h=10, pal="friendly")
add("pk_xp_m", "E", (1286, 648, 1330, 748), h=12, pal="friendly")
add("pk_xp_l", "E", (1336, 626, 1386, 748), h=15, pal="friendly")
add("pk_tractor", "W", ("cell", 13, 4), h=13, pal="friendly")
add("pk_repair",  "W", ("cell", 11, 4), h=14, pal="friendly")
add("pk_bomb",    "W", ("cell", 2, 5), h=12, pal="friendly")
add("pk_data",    "Q", ("cell", 11, 3), h=12, pal="friendly")
add("pk_credit",  "W", ("cell", 11, 3), h=10, pal="friendly")

# ---------------------------------------------------------------- world hazards
add("rock_0", "W", ("cell", 3, 1), h=22)
add("rock_1", "W", ("cell", 4, 1), h=22)
add("rock_2", "W", ("cell", 5, 1), h=22)
add("rock_s", "W", ("cell", 4, 0), h=14)
add("turret_a", "W", ("cell", 7, 0), h=19, rot=-90, pal="turret")
add("turret_b", "W", ("cell", 6, 1), h=19, rot=-90, pal="turret")
add("mine_a", "Q", ("cell", 11, 1), h=14, pal="hostile")
add("mine_hot", "W", ("cell", 11, 0), h=14, pal="hostile")
add("scrap_0", "W", ("cell", 7, 3), h=10)
add("scrap_1", "W", ("cell", 9, 3), h=10)
add("scrap_2", "W", ("cell", 10, 1), h=10)

# ---------------------------------------------------------------- quest primitives
add("relay_off", "W", ("cell", 1, 0), h=16, pal="friendly")
add("relay_cue", "W", ("cell", 0, 1), h=16)
add("relay_on",  "W", ("cell", 2, 0), h=18)
add("recept_off", "Q", ("cell", 7, 0), h=20)
add("recept_on",  "Q", ("cell", 8, 1), h=22)
add("gate_l", "Q", ("cell", 10, 0), h=24)
add("gate_r", "Q", ("cell", 10, 1), h=24)
add("vortex_t", "W", ("cell", 0, 6), h=30)
add("vortex_p", "W", ("cell", 1, 6), h=30)
# sub-space portal: the arc-ringed star (two sizes, alternated so it breathes) and the anchor you tow in
add("portal",   "W", ("cell", 13, 5), h=48, pal="friendly")
add("portal_l", "W", ("cell", 13, 5), h=54, pal="friendly")
add("portal_anchor", "W", ("cell", 10, 5), h=17)
add("siren_g", "W", ("cell", 10, 6), h=12)
add("siren_r", "Q", ("cell", 12, 2), h=12)
add("siren_p", "W", ("cell", 11, 6), h=12)
add("core_cell", "Q", ("cell", 12, 4), h=14)
add("cargo_pod", "Q", ("cell", 8, 5), h=16, pal="friendly")
add("cargo_hot", "Q", ("cell", 9, 5), h=18, pal="friendly")
add("cargo_burn", "Q", ("cell", 10, 5), h=18)
add("drone_salv", "Q", ("cell", 5, 1), h=15)
add("escort_a", "Q", ("cell", 2, 0), h=15, rot=90, pal="friendly")
add("freighter",   "Q", ("cell", 0, 0, 2, 1), w=92)
add("freighter_d", "Q", ("cell", 0, 4, 2, 1), w=92)
add("freighter_f", "Q", ("cell", 0, 2, 2, 1), w=92)
add("freighter_w", "Q", ("cell", 0, 3, 2, 1), w=92)
add("wreck",       "Q", ("cell", 3, 4, 2, 1), w=96)
add("flash_g", "W", ("cell", 7, 5), h=16)
add("flash_c", "Q", ("cell", 6, 3), h=18)
add("node_core", "B", ("cell", 10, 6), h=18)


def load(sheet):
    return np.array(Image.open(os.path.join(SRC, SHEETS[sheet])).convert("RGB")).astype(np.int32)


def crop_box(img, box):
    H, W, _ = img.shape
    if box[0] == "cell":
        _, c, r = box[:3]
        cs = box[3] if len(box) > 3 else 1
        rs = box[4] if len(box) > 4 else 1
        cw, ch = W / GRID_COLS, H / GRID_ROWS
        ins = 5   # stay off the grid lines
        return (int(c * cw) + ins, int(r * ch) + ins, int((c + cs) * cw) - ins, int((r + rs) * ch) - ins)
    pad = 3
    x0, y0, x1, y1 = box
    return (max(0, x0 - pad), max(0, y0 - pad), min(W, x1 + pad), min(H, y1 + pad))


def recolor(im, pal):
    """Rotate the hues inside a band to a target hue (keeps light/dark shading)."""
    (lo, hi), to = PAL[pal]
    a = np.array(im).astype(np.float32) / 255.0
    rgb = a[..., :3]
    mx = rgb.max(2); mn = rgb.min(2); d = mx - mn
    sat = np.where(mx > 0, d / np.maximum(mx, 1e-6), 0)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    hue = np.zeros_like(mx)
    m = d > 1e-6
    rm = m & (mx == r); gm = m & (mx == g) & ~rm; bm = m & ~rm & ~gm
    hue[rm] = (60 * ((g - b)[rm] / d[rm])) % 360
    hue[gm] = 60 * ((b - r)[gm] / d[gm]) + 120
    hue[bm] = 60 * ((r - g)[bm] / d[bm]) + 240
    sel = (hue >= lo) & (hue <= hi) & (sat > 0.28) & (mx > 0.18)
    if pal == "fire": sat = np.where(sel, np.maximum(sat, 0.75), sat)
    nh = np.where(sel, to, hue) / 60.0
    i = np.floor(nh) % 6; f = nh - np.floor(nh)
    v = mx; p = v * (1 - sat); q = v * (1 - sat * f); t = v * (1 - sat * (1 - f))
    out = np.zeros_like(rgb)
    for k, (cr, cg, cb) in enumerate(((v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q))):
        mk = (i == k)
        out[..., 0] = np.where(mk, cr, out[..., 0]); out[..., 1] = np.where(mk, cg, out[..., 1]); out[..., 2] = np.where(mk, cb, out[..., 2])
    res = np.where(sel[..., None], out, rgb)
    return Image.fromarray(np.dstack([(res * 255).clip(0, 255).astype(np.uint8), (a[..., 3] * 255).astype(np.uint8)]), "RGBA")


def drop_specks(a):
    """Clear opaque islands far smaller than the main shape (grid-line and jpeg crumbs)."""
    h, w = a.shape
    seen = np.zeros((h, w), bool)
    comps = []
    for y0 in range(h):
        for x0 in range(w):
            if a[y0, x0] == 0 or seen[y0, x0]: continue
            pts = [(y0, x0)]; seen[y0, x0] = True; i = 0
            while i < len(pts):
                y, x = pts[i]; i += 1
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        ny, nx = y + dy, x + dx
                        if 0 <= ny < h and 0 <= nx < w and a[ny, nx] and not seen[ny, nx]:
                            seen[ny, nx] = True; pts.append((ny, nx))
            comps.append(pts)
    if not comps: return
    big = max(len(c) for c in comps)
    for c in comps:
        if len(c) < big * 0.02 and len(c) < 400:
            for y, x in c: a[y, x] = 0


def cut(img, b, tol):
    """RGBA crop with the sheet background flood-filled away from the border."""
    x0, y0, x1, y1 = b
    c = img[y0:y1, x0:x1]
    h, w, _ = c.shape
    border = np.concatenate([c[0], c[-1], c[:, 0], c[:, -1]])
    bg = np.median(border, axis=0)
    diff = np.abs(c - bg).sum(2)
    near = diff < tol
    out = np.zeros((h, w), bool)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if near[y, x] and not out[y, x]: out[y, x] = True; q.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if near[y, x] and not out[y, x]: out[y, x] = True; q.append((y, x))
    while q:
        y, x = q.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if 0 <= ny < h and 0 <= nx < w and near[ny, nx] and not out[ny, nx]:
                out[ny, nx] = True; q.append((ny, nx))
    # enclosed pockets that are plainly background (gaps between laser pairs, shield hexes)
    out |= diff < tol * 0.45
    a = np.where(out, 0, 255).astype(np.uint8)
    drop_specks(a)
    rgba = np.dstack([c.clip(0, 255).astype(np.uint8), a])
    im = Image.fromarray(rgba, "RGBA")
    bb = im.getbbox()
    return im.crop(bb) if bb else im


def shrink(im, tw, th):
    """Area-average on premultiplied colour, then a hard alpha edge (pixel art)."""
    a = np.array(im).astype(np.float32) / 255.0
    pm = a.copy(); pm[..., :3] *= pm[..., 3:4]
    chans = [Image.fromarray((pm[..., k] * 255).astype(np.uint8)).resize((tw, th), Image.BOX) for k in range(4)]
    r = np.dstack([np.array(ch).astype(np.float32) / 255.0 for ch in chans])
    al = r[..., 3]
    col = np.where(al[..., None] > 1e-3, r[..., :3] / np.maximum(al[..., None], 1e-3), 0)
    # a touch of contrast so the downsized art stays crisp on the LCD
    col = np.clip((col - 0.5) * 1.12 + 0.5 + 0.02, 0, 1)
    keep = al > 0.42
    outa = np.where(keep, 255, 0).astype(np.uint8)
    rgb = (col * 255).astype(np.uint8)
    rgb[~keep] = 0
    return Image.fromarray(np.dstack([rgb, outa]), "RGBA")


def main():
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(os.path.dirname(PREVIEW), exist_ok=True)
    cache = {}
    made = {}
    for name, e in M.items():
        if e["sheet"] not in cache: cache[e["sheet"]] = load(e["sheet"])
        img = cache[e["sheet"]]
        tol = e["tol"] or (34 if e["sheet"] in "PE" else 40)
        im = cut(img, crop_box(img, e["box"]), tol)
        if e["pal"]: im = recolor(im, e["pal"])
        if e["rot"]: im = im.rotate(e["rot"], expand=True)
        if e["flip"]: im = im.transpose(Image.FLIP_LEFT_RIGHT)
        w, h = im.size
        if e["h"]: th = e["h"]; tw = max(1, round(w * th / h))
        else: tw = e["w"]; th = max(1, round(h * tw / w))
        sm = shrink(im, tw, th)
        arr = np.array(sm); al = arr[..., 3].copy(); drop_specks(al); arr[..., 3] = al; arr[al == 0] = 0
        sm = Image.fromarray(arr, "RGBA")
        bb = sm.getbbox()
        if bb: sm = sm.crop(bb)
        sm.save(os.path.join(OUT, name + ".png"))
        made[name] = sm
        print(f"  {name:12s} {sm.size[0]:3d}x{sm.size[1]:3d}")
    # preview sheet at 3x on the game's background colour
    cols, cell = 10, 130
    rows = (len(made) + cols - 1) // cols
    P = Image.new("RGB", (cols * cell, rows * cell), (16, 16, 16))
    d = ImageDraw.Draw(P)
    for i, (n, im) in enumerate(made.items()):
        s = 3 if max(im.size) <= 38 else (1 if max(im.size) > 100 else 2)
        big = im.resize((im.size[0] * s, im.size[1] * s), Image.NEAREST)
        x, y = (i % cols) * cell, (i // cols) * cell
        if big.size[0] > cell or big.size[1] > cell - 12:
            big.thumbnail((cell, cell - 12), Image.NEAREST)
        P.paste(big, (x + (cell - big.size[0]) // 2, y + 2), big)
        d.text((x + 3, y + cell - 12), n, fill=(255, 230, 0))
    P.save(PREVIEW)
    print(f"{len(made)} sprites -> assets/sprites/, preview {os.path.relpath(PREVIEW, ROOT)}")


if __name__ == "__main__":
    main()
