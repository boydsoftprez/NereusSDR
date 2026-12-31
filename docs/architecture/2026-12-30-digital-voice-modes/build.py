"""Puts the app captures into mockup.src.html and writes mockup.html, one self-contained page.

Usage: build.py <main-window capture, 3024x1738> <Spot Hub FreeDV capture>
       <phone Roundtable capture> <phone Modes capture>
"""
import base64
import io
import pathlib
import sys

from PIL import Image

here = pathlib.Path(__file__).parent


def webp(image, quality):
    out = io.BytesIO()
    image.save(out, "WEBP", quality=quality)
    return "data:image/webp;base64," + base64.b64encode(out.getvalue()).decode()


window = Image.open(sys.argv[1]).convert("RGB")
# The pan is drawn live, so its picture is not carried.
window.paste((8, 8, 10), (0, 700, 2294, 1500))
hub = Image.open(sys.argv[2]).convert("RGB")
hub = hub.crop((10, 70, hub.width - 10, hub.height - 10))
page = (here / "mockup.src.html").read_text(encoding="utf-8")
page = page.replace("__BASE__", webp(window, 90)).replace("__FDV__", webp(hub, 88))
page = page.replace("__PHA__", webp(Image.open(sys.argv[3]).convert("RGB"), 88))
page = page.replace("__PHB__", webp(Image.open(sys.argv[4]).convert("RGB"), 88))
(here / "mockup.html").write_text(page, encoding="utf-8", newline="\n")
print(len(page))
