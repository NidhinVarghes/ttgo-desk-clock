"""Look at the clock themes on a PC, no hardware needed.

    python tools/preview/preview.py

Compiles preview.cpp (g++; on Windows through WSL), which draws each theme's picture with the same
code the clock runs, then adds the time, date and status text and writes docs/themes/<id>.png and
docs/themes/all.png. The text uses a PC font, so letter shapes differ a little from the clock's;
positions and colours are the real ones. Needs Pillow:  pip install pillow
"""
import json, os, shutil, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "docs" / "themes"
SCALE = 3


def wsl_path(p):
    p = str(Path(p).resolve()).replace("\\", "/")
    return "/mnt/" + p[0].lower() + p[2:]


def render(tmp):
    if shutil.which("g++"):
        exe = str(Path(tmp) / "preview")
        subprocess.run(["g++", "-std=c++14", "-O1", "-o", exe, str(HERE / "preview.cpp")], check=True)
        return subprocess.run([exe, tmp], check=True, capture_output=True, text=True).stdout
    if os.name == "nt" and shutil.which("wsl"):
        cmd = "g++ -std=c++14 -O1 -o /tmp/clock_preview '%s' && /tmp/clock_preview '%s'" % (wsl_path(HERE / "preview.cpp"), wsl_path(tmp))
        return subprocess.run(["wsl", "-e", "sh", "-c", cmd], check=True, capture_output=True, text=True).stdout
    sys.exit("g++ not found (on Windows: install it in WSL)")


def font(size, bold=False):
    for name in (["arialbd.ttf", "DejaVuSans-Bold.ttf"] if bold else ["arial.ttf", "DejaVuSans.ttf"]):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def centred(d, text, y, f, fill):
    d.text((120 * SCALE, y * SCALE), text, font=f, fill=fill, anchor="mm")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=str(HERE)) as tmp:
        themes = json.loads(render(tmp))
        tiles = []
        for t in themes:
            art = Image.open(Path(tmp) / (t["id"] + ".ppm")).convert("RGB").resize((240 * SCALE, 135 * SCALE), Image.NEAREST)
            d = ImageDraw.Draw(art)
            if t["id"] != "crown":
                centred(d, "10:42", 54, font(52 * SCALE, True), tuple(t["time"]))      # clock font 7: 48 px digits
                centred(d, "Fri 18 Dec 2026", 97, font(21 * SCALE), tuple(t["date"]))  # font 4
                centred(d, "online", 124, font(13 * SCALE), tuple(t["dim"]))           # font 2
                art.save(OUT / (t["id"] + ".png"))
            else:
                centred(d, "classic crown: unchanged", 62, font(14 * SCALE), tuple(t["date"]))
            tiles.append((t, art))
    cols = 3
    rows = (len(tiles) + cols - 1) // cols
    w, h, pad, cap = 240 * SCALE, 135 * SCALE, 16, 30
    sheet = Image.new("RGB", (cols * (w + pad) + pad, rows * (h + pad + cap) + pad), (40, 40, 44))
    d = ImageDraw.Draw(sheet)
    for i, (t, art) in enumerate(tiles):
        x, y = pad + (i % cols) * (w + pad), pad + (i // cols) * (h + pad + cap)
        sheet.paste(art, (x, y))
        d.text((x, y + h + 4), "%s  (%s)" % (t["label"], t["id"]), font=font(22), fill=(230, 230, 230))
    sheet.save(OUT / "all.png")
    print("wrote", len(tiles), "themes to", OUT)


if __name__ == "__main__":
    main()
