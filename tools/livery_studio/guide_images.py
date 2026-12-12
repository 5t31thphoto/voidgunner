#!/usr/bin/env python3
"""Guide images for the custom-livery section: the colour-group map and a pattern gallery.
Uses the studio's own painter, so the pictures match the game."""
import importlib.util
from PIL import Image, ImageDraw
spec = importlib.util.spec_from_file_location("st", "website/downloads/voidgunner_livery_studio.py")
st = importlib.util.module_from_spec(spec); spec.loader.exec_module(st)
BG = (14, 18, 26)

def paint(img, spr, d, ox, oy, z, t=1.3):
    for y, row in enumerate(st.bake(spr, d, t)):
        for x, c in enumerate(row):
            if c:
                r, g, b = st.from565(c)
                img.paste((int(r * 255), int(g * 255), int(b * 255)), (ox + x * z, oy + y * z, ox + x * z + z, oy + y * z + z))

# colour-group map: each group in a loud colour, labelled
d = st.default_skin(); d.update(hull=0xF0F0F0, paint=0x2E7BFF, trim=0xFF8A1E, glow=0x8CF03C)
z = 8
img = Image.new("RGB", (640, 360), BG); dr = ImageDraw.Draw(img)
s3 = st.SPRITES[2]
paint(img, s3, d, 40, 20, z)
paint(img, st.SPRITES[0], d, 380, 60, 6)
for i, (txt, col, desc) in enumerate([("hull", (240, 240, 240), "light armour plates, 4 shades"),
                                      ("paint", (46, 123, 255), "main colour panels, 3 shades"),
                                      ("trim", (255, 138, 30), "accents, fins, stage-3 tendrils"),
                                      ("glow", (140, 240, 60), "engines + lights; tints plumes too")]):
    y = 250 + i * 24
    dr.rectangle((380, y, 396, y + 16), fill=col)
    dr.text((404, y + 2), "%s: %s" % (txt, desc), fill=(220, 228, 224))
img.save("docs/guide_img/livery_groups.png")

# pattern gallery: every pattern on the stage-3 hull
pats = st.PATTERNS[1:]
cols, z = 5, 4
cw, ch = s3[0] * z + 28, s3[1] * z + 26
img = Image.new("RGB", (cols * cw, ((len(pats) + cols - 1) // cols) * ch), BG); dr = ImageDraw.Draw(img)
for i, p in enumerate(pats):
    d = st.default_skin()
    d.update(hull=0xE6ECF2, paint=0xC4CED8, trim=0x3A4652, glow=0x7ADCFF, pattern=st.PATTERNS.index(p),
             pat=0x1E3A5A, pat2=0xF2A21E, mask=st.G_HULL | st.G_PAINT, scale=4)
    ox, oy = (i % cols) * cw + 14, (i // cols) * ch + 4
    paint(img, s3, d, ox, oy, z)
    dr.text((ox, oy + s3[1] * z + 4), p, fill=(135, 245, 60))
img.save("docs/guide_img/livery_patterns.png")
print("ok")
