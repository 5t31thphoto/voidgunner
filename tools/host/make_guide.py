#!/usr/bin/env python3
"""docs/DEV_GUIDE.md -> docs/dev-guide.html (one self-contained file, images embedded)."""
import base64, os, re, markdown
src = open("docs/DEV_GUIDE.md").read()
html = markdown.markdown(src, extensions=["tables"])
def embed(m):
    p = os.path.join("docs", m.group(1))
    b = base64.b64encode(open(p, "rb").read()).decode()
    return f'src="data:image/png;base64,{b}"'
html = re.sub(r'src="(guide_img/[^"]+)"', embed, html)
page = f"""<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>VoidGunner field guide (dev notes)</title><style>
body{{background:#121417;color:#d8e2dc;font:15px/1.5 system-ui,sans-serif;max-width:900px;margin:0 auto;padding:20px}}
h1,h2{{color:#87f53c}} h2{{border-top:1px solid #2a3036;padding-top:18px;margin-top:30px}}
a{{color:#3cf0e0}} code{{background:#1d2227;padding:1px 4px;border-radius:3px;color:#9ef}}
img{{max-width:100%;image-rendering:pixelated;border-radius:6px;margin:6px 0}}
table{{border-collapse:collapse;width:100%;margin:10px 0;font-size:14px}} td,th{{border:1px solid #2a3036;padding:6px 8px;vertical-align:top}}
th{{background:#1a1f24;color:#87f53c;text-align:left}} td img{{max-width:220px}} strong{{color:#fff}}
</style></head><body>{html}</body></html>"""
open("docs/dev-guide.html", "w").write(page)
print("docs/dev-guide.html", os.path.getsize("docs/dev-guide.html") // 1024, "KB")
