#!/usr/bin/env python3
"""docs/DEV_GUIDE.md -> the Field Guide, two ways:
   website/guide.html   second page of the web flasher site (images in website/img/guide/)
   docs/field-guide.html  one self-contained file with images embedded (offline copy)"""
import base64, os, re, shutil, markdown
src = open("docs/DEV_GUIDE.md").read()
body = markdown.markdown(src, extensions=["tables", "fenced_code", "toc"])
used = sorted(set(re.findall(r'src="guide_img/([^"]+)"', body)))

# ---- website page: same look as the installer page
os.makedirs("website/img/guide", exist_ok=True)
for f in os.listdir("website/img/guide"):
    if f not in used: os.remove(os.path.join("website/img/guide", f))
for f in used: shutil.copyfile(os.path.join("docs/guide_img", f), os.path.join("website/img/guide", f))
from PIL import Image
def sized(m):   # width/height stop lazy images from shifting the page under #anchors
    w, h = Image.open(os.path.join("docs/guide_img", m.group(1))).size
    return 'loading="lazy" width="%d" height="%d" src="img/guide/%s"' % (w, h, m.group(1))
web = re.sub(r'src="guide_img/([^"]+)"', sized, body)
toc = "".join('<a href="#%s">%s</a>' % (m.group(1), re.sub(r"^\d+\.\s*", "", re.sub("<[^>]+>", "", m.group(2))))
              for m in re.finditer(r'<h2 id="([^"]+)">(.*?)</h2>', body))
page = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Field Guide · VOIDGUNNER · Basalt Softworks</title>
<meta name="description" content="The VoidGunner Field Guide: friend-or-foe colours, weapons, quests, bosses, the hangar, and making your own ship liveries.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Archivo:wdth,wght@62..125,400..900&display=swap" rel="stylesheet">
<style>
  :root { --bg: #121212; --surface: #232323; --text: #f0ffff; --neon: #00ff00; --teal: #007373;
          --dim: rgba(240, 255, 255, 0.68); --rule: #2e2e2e; --wide: 125%; }
  * { box-sizing: border-box; }
  html { -webkit-text-size-adjust: 100%; scroll-behavior: smooth; }
  body { margin: 0; background: var(--bg); color: var(--text); font-family: "Archivo", system-ui, sans-serif; font-size: 17px; line-height: 1.6; }
  a { color: #3fb7b7; text-underline-offset: 3px; }
  a:hover { color: var(--text); }
  :focus-visible { outline: 2px solid var(--neon); outline-offset: 3px; border-radius: 4px; }
  .wrap { max-width: 860px; margin: 0 auto; padding: 0 24px; }
  .top { position: sticky; top: 0; z-index: 2; background: rgba(18,18,18,0.94); backdrop-filter: blur(6px); border-bottom: 1px solid var(--rule); }
  .top .wrap { display: flex; align-items: center; gap: 18px; height: 54px; }
  .top .brand { font-stretch: var(--wide); font-weight: 800; color: var(--neon); text-decoration: none; letter-spacing: -0.01em; }
  .top .back { margin-left: auto; font-size: 14px; text-decoration: none; border: 1px solid var(--teal); border-radius: 6px; padding: 6px 12px; color: var(--neon); font-weight: 700; }
  .top .back:hover { border-color: var(--neon); }
  nav.toc { display: flex; flex-wrap: wrap; gap: 6px 14px; padding: 18px 0 8px; font-size: 14px; }
  nav.toc a { color: var(--dim); text-decoration: none; }
  nav.toc a:hover { color: var(--neon); }
  h1 { font-stretch: var(--wide); font-weight: 800; font-size: clamp(32px, 5vw, 48px); letter-spacing: -0.02em; margin: 36px 0 8px; color: var(--neon); }
  h2 { font-stretch: var(--wide); font-weight: 800; font-size: 24px; margin: 48px 0 12px; padding-top: 28px; border-top: 1px solid var(--rule); scroll-margin-top: 64px; }
  h3 { font-size: 18px; margin: 28px 0 8px; color: var(--text); scroll-margin-top: 64px; }
  p, li { color: var(--dim); }
  strong { color: var(--text); }
  code { background: #1b1f22; padding: 1px 5px; border-radius: 4px; color: #9ef7c8; font-size: 0.9em; }
  pre { background: #181c1f; border: 1px solid var(--rule); border-radius: 8px; padding: 14px 16px; overflow-x: auto; }
  pre code { background: none; padding: 0; color: #d6f5e4; }
  img { max-width: 100%; height: auto; image-rendering: pixelated; border: 1px solid var(--rule); border-radius: 6px; margin: 6px 0; }
  .tbl { overflow-x: auto; }
  table { border-collapse: collapse; width: 100%; margin: 12px 0; font-size: 14px; }
  th, td { border: 1px solid var(--rule); padding: 7px 9px; vertical-align: top; text-align: left; }
  th { background: var(--surface); color: var(--neon); }
  td { color: var(--dim); }
  td img { max-width: 240px; }
  footer { padding: 36px 0 64px; color: var(--dim); font-size: 14px; border-top: 1px solid var(--rule); margin-top: 48px; }
</style>
</head>
<body>
  <div class="top"><div class="wrap">
    <a class="brand" href="index.html">VOIDGUNNER</a><span style="color:var(--dim);font-size:14px">Field Guide</span>
    <a class="back" href="index.html">Install the game</a>
  </div></div>
  <div class="wrap">
    <nav class="toc" aria-label="Sections">@@TOC@@</nav>
    @@BODY@@
    <footer>Basalt Softworks · M5Stack Core2 · <a href="index.html">Install VoidGunner</a> · <a href="downloads/voidgunner_livery_studio.py" download>Livery Studio</a></footer>
  </div>
</body>
</html>
""".replace("@@TOC@@", toc).replace("@@BODY@@", re.sub(r"(<table>.*?</table>)", r'<div class="tbl">\1</div>', web, flags=re.S))
open("website/guide.html", "w").write(page)

# ---- offline copy: images embedded, downloads pointed at the website folder
def embed(m):
    b = base64.b64encode(open(os.path.join("docs", m.group(1)), "rb").read()).decode()
    return 'src="data:image/png;base64,%s"' % b
off = re.sub(r'src="(guide_img/[^"]+)"', embed, body).replace('href="downloads/', 'href="../website/downloads/')
off_page = page.replace(page[page.index('<div class="wrap">\n    <nav'):], '<div class="wrap">%s</div></body></html>' % off)
off_page = off_page.replace('href="index.html"', 'href="../website/index.html"')
open("docs/field-guide.html", "w").write(off_page)
if os.path.exists("docs/dev-guide.html"): os.remove("docs/dev-guide.html")
print("website/guide.html", os.path.getsize("website/guide.html") // 1024, "KB,", len(used), "images;",
      "docs/field-guide.html", os.path.getsize("docs/field-guide.html") // 1024, "KB")
