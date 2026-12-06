#!/usr/bin/env python3
"""Bake VoidGunner sprite atlas from the master sheet (IMG_7806 style)."""
from PIL import Image
import numpy as np
import os, json, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "..", "attachments", "IMG_7806.jpeg")
OUT = os.path.join(ROOT, "tools", "out", "atlas")
GEN = os.path.join(ROOT, "src", "gen")
os.makedirs(OUT, exist_ok=True)

im = Image.open(SRC).convert("RGBA")
arr = np.array(im)
bri = arr[:,:,:3].mean(axis=2)
arr[bri < 8, 3] = 0
im = Image.fromarray(arr)

COLS = [0, 100, 201, 301, 402, 503, 603, 704, 805, 905, 1006, 1107, 1207, 1308, 1408]
ROWS = [0, 109, 219, 329, 439, 548, 658, 768]

def cell(c0, r0, dc=1, dr=1, scale=0.30):
    x0, y0 = COLS[c0], ROWS[r0]
    x1, y1 = COLS[min(c0+dc, len(COLS)-1)], ROWS[min(r0+dr, len(ROWS)-1)]
    spr = im.crop((x0+2, y0+2, x1-2, y1-2))
    a = np.array(spr)
    if a[:,:,3].max() < 5: return None
    ys, xs = np.where(a[:,:,3] > 10)
    if len(xs)==0: return None
    spr = spr.crop((max(0,xs.min()-1), max(0,ys.min()-1),
                    min(a.shape[1],xs.max()+2), min(a.shape[0],ys.max()+2)))
    nw = max(4, int(spr.size[0]*scale)); nh = max(4, int(spr.size[1]*scale))
    return spr.resize((nw, nh), Image.Resampling.LANCZOS)

LAYOUT = {
    "ship_s1": (0,0,1,1,0.32), "ship_s1b": (0,1,1,1,0.32),
    "ship_s2": (1,0,2,2,0.28), "ship_s3": (6,0,3,2,0.26),
    "trail_a": (3,0,1,1,0.28), "trail_b": (4,0,1,1,0.28), "trail_c": (5,0,1,1,0.28),
    "trail_d": (3,1,1,1,0.28), "trail_e": (4,1,1,1,0.28),
    "bolt_a": (3,2,1,1,0.30), "bolt_b": (4,2,1,1,0.30), "bolt_c": (5,2,1,1,0.30),
    "laser_a": (6,2,2,1,0.30), "missile_a": (9,2,2,1,0.28),
    "orb_a": (3,3,1,1,0.30), "fire_a": (4,3,1,1,0.30), "shield_a": (5,3,1,1,0.30),
    "muzzle_a": (11,2,1,1,0.30), "muzzle_b": (12,2,1,1,0.30),
    "impact_a": (11,3,1,1,0.30), "impact_b": (12,3,1,1,0.30),
    "explode_a": (9,3,1,1,0.32), "explode_b": (10,3,1,1,0.32),
    "scout_a": (0,4,1,1,0.30), "scout_b": (1,4,1,1,0.30), "scout_c": (2,4,1,1,0.30),
    "drone_a": (3,4,1,1,0.30), "inter_a": (0,5,2,1,0.30), "inter_b": (1,5,1,1,0.30),
    "bug_a": (2,5,1,1,0.30), "gunship_a": (0,6,3,1,0.28), "heavy_a": (3,5,2,2,0.26),
    "boss_levi": (5,4,3,3,0.30), "boss_cita": (8,4,3,3,0.30),
    "pod_a": (9,0,1,1,0.28), "pod_b": (10,0,1,1,0.28),
    "pickup_w": (12,5,1,1,0.28), "pickup_s": (13,5,1,1,0.28),
}

sprites = {}
for name, args in LAYOUT.items():
    spr = cell(*args)
    if spr is None: continue
    sprites[name] = spr
    spr.save(os.path.join(OUT, f"{name}.png"))
    print(f"{name:12s} {spr.size[0]}x{spr.size[1]}")

atlas_w, pad = 256, 1
items = sorted(sprites.items(), key=lambda kv: (-kv[1].size[1], -kv[1].size[0]))
shelves, atlas_h, pos = [], pad, {}
for name, spr in items:
    sw, sh = spr.size
    placed = False
    for i,(sy,shs,sx) in enumerate(shelves):
        if sh <= shs and sx+sw+pad <= atlas_w:
            pos[name] = (sx,sy,sw,sh); shelves[i] = (sy,shs,sx+sw+pad); placed = True; break
    if not placed:
        sy = atlas_h; pos[name] = (pad,sy,sw,sh)
        shelves.append((sy,sh,pad+sw+pad)); atlas_h = sy+sh+pad

atlas = Image.new("RGBA",(atlas_w,atlas_h),(0,0,0,0))
for n,(x,y,w,h) in pos.items(): atlas.paste(sprites[n],(x,y),sprites[n])
atlas.save(os.path.join(OUT,"atlas.png"))
print(f"atlas {atlas_w}x{atlas_h}")

a = np.array(atlas)
rgb, alpha = a[:,:,:3].astype(np.uint16), a[:,:,3]
r,g,b = (rgb[:,:,0]>>3)&31, (rgb[:,:,1]>>2)&63, (rgb[:,:,2]>>3)&31
pix = (r<<11)|(g<<5)|b
pix = np.where((pix==0)&(alpha>10), np.uint16(1), pix)
pix = np.where(alpha<=10, np.uint16(0), pix)
pix.astype('<u2').tofile(os.path.join(OUT,"atlas.rgb565"))

names = sorted(pos.keys())
hdr = ["#pragma once","// Auto-generated VoidGunner sprite atlas","#include <stdint.h>","",
       f"#define ATLAS_W {atlas_w}", f"#define ATLAS_H {atlas_h}", f"#define ATLAS_COUNT {len(names)}","",
       "struct SpriteRec { uint16_t x,y,w,h; int16_t ox,oy; };","", "enum SpriteId : uint16_t {"]
for i,n in enumerate(names): hdr.append(f"  SPR_{n.upper()} = {i},")
hdr += ["  SPR_COUNT","};","","static const SpriteRec SPRITES[SPR_COUNT] = {"]
for n in names:
    x,y,w,h = pos[n]; hdr.append(f"  {{{x},{y},{w},{h},{w//2},{h//2}}}, // {n}")
hdr += ["};", "", f"extern const uint16_t ATLAS_DATA[{pix.size}];", ""]
open(os.path.join(GEN,"sprites.h"),"w").write("\n".join(hdr)+"\n")

flat = pix.flatten()
with open(os.path.join(GEN,"sprites_data.cpp"),"w") as f:
    f.write('#include <stdint.h>\n')
    f.write(f'extern const uint16_t ATLAS_DATA[{pix.size}] = {{\n')
    for i in range(0,len(flat),12):
        f.write("  "+", ".join(f"0x{v:04X}" for v in flat[i:i+12])+",\n")
    f.write("};\n")
print(f"payload {pix.size*2} bytes, {len(names)} sprites")
