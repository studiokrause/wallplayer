"""Draws the icons of the file types WallPlayer registers: res/filetypes/<ext>.ico and res/filetypes.rc.

    python scripts/file-icons.py

Each size has its own layout and the text is drawn at that size, so it stays sharp. Below 32 px no outline
font is readable: a 5-pixel-high alphabet is used instead. The list of extensions and their order come from
src/core/FileTypes.cpp; resource ids start at 101 in that order (FileTypes::iconId).
Needs Pillow and Bahnschrift, which comes with Windows 10 and 11.
"""
import re
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT = Path("C:/Windows/Fonts/bahnschrift.ttf")
S = 8  # supersampling of the shapes
SIZES = (16, 20, 24, 32, 40, 48, 64, 256)
FIRST_ID = 101

BLUE1, BLUE2 = (30, 144, 255), (20, 90, 220)
YELLOW, WHITE, INK = (255, 204, 0), (255, 255, 255), (20, 20, 20)
# Dark enough for white letters (contrast about 5:1); the playlist keeps the yellow of the program, with dark ink.
GROUP = {"video": (194, 65, 12), "picture": (21, 128, 61), "list": (255, 204, 0)}

# Layouts drawn for one size and scaled to its neighbours: sheet (left, top, right, bottom, fold), emblem, band.
BASE = {
    256: dict(sheet=(36, 4, 220, 252, 56), emblem=(64, 28, 192, 140), band=(8, 152, 248, 232)),
    48: dict(sheet=(7, 0, 41, 48, 11), emblem=(12, 3, 36, 22), band=(0, 24, 48, 43)),
    32: dict(sheet=(5, 0, 27, 32, 8), emblem=(8, 2, 24, 15), band=(0, 16, 32, 30)),
    16: dict(sheet=(2, 0, 14, 16, 4), emblem=(4, 1, 12, 8), band=(0, 8, 16, 16)),
}


def layout(size):
    if size in BASE:
        return BASE[size]
    if size <= 24:  # the pixel alphabet needs 7 rows of band, the rest is the picture
        return dict(sheet=(3, 0, size - 3, size, 5), emblem=(5, 1, size - 5, size - 10),
                    band=(0, size - 9, size, size - 1))
    base = 256 if size >= 64 else 48
    k = size / base
    return {key: tuple(round(v * k) for v in values) for key, values in BASE[base].items()}


def poly_gradient(img, pts):
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).polygon(pts, fill=255)
    grad = Image.linear_gradient("L").rotate(90).resize(img.size)
    rgb = Image.merge("RGB", [grad.point(lambda v, a=a, b=b: int(b + (a - b) * v / 255)) for a, b in zip(BLUE1, BLUE2)])
    img.paste(rgb, (0, 0), mask)


def background(size, kind):
    """The sheet of paper and a small copy of the program's picture."""
    lay = layout(size)
    img = Image.new("RGBA", (size * S, size * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    l, t, r, b, f = [v * S for v in lay["sheet"]]
    edge = max(S, size * S // 80)
    d.polygon([(l, t), (r - f, t), (r, t + f), (r, b - 1), (l, b - 1)], fill=(248, 248, 248), outline=(140, 140, 140), width=edge)
    d.polygon([(r - f, t), (r - f, t + f), (r, t + f)], fill=(210, 210, 210), outline=(140, 140, 140), width=edge)
    x0, y0, x1, y1 = [v * S for v in lay["emblem"]]
    w, h = x1 - x0, y1 - y0
    P = lambda u, v: (x0 + u * w, y0 + v * h)
    if kind == "list":
        d.rounded_rectangle([P(.05, .05), P(.95, .95)], radius=w * .12, fill=BLUE2)
        for v in (.28, .5, .72) if size > 24 else (.3, .7):
            d.rectangle([P(.2, v - .08), P(.8, v + .08)], fill=WHITE)
    else:
        poly_gradient(img, [P(.1, .14), P(.88, .04), P(.84, .96), P(.16, .82)])
        if size >= 32:
            lw = max(S, int(w * .05))
            d.line([P(.88, -.1), P(.88, 1.1)], fill=YELLOW, width=lw)
            d.line([P(-.1, .04), P(1.1, .04)], fill=YELLOW, width=lw)
        if size >= 48:
            r0 = w * .07
            for u, v in [(.1, .14), (.84, .96), (.16, .82)]:
                cx, cy = P(u, v)
                d.ellipse([cx - r0, cy - r0, cx + r0, cy + r0], fill=WHITE)
        cx, cy = P(.88, .04)
        r2 = w * (.12 if size >= 32 else .16)
        d.ellipse([cx - r2, cy - r2, cx + r2, cy + r2], fill=YELLOW)
    return img.resize((size, size), Image.LANCZOS)


PIXELS = {
    "A": [".X.", "X.X", "XXX", "X.X", "X.X"], "B": ["XX.", "X.X", "XX.", "X.X", "XX."],
    "C": [".XX", "X..", "X..", "X..", ".XX"], "D": ["XX.", "X.X", "X.X", "X.X", "XX."],
    "E": ["XXX", "X..", "XX.", "X..", "XXX"], "F": ["XXX", "X..", "XX.", "X..", "X.."],
    "G": [".XX", "X..", "X.X", "X.X", ".XX"], "I": ["X", "X", "X", "X", "X"],
    "J": ["..X", "..X", "..X", "X.X", ".X."], "K": ["X.X", "X.X", "XX.", "X.X", "X.X"],
    "L": ["X..", "X..", "X..", "X..", "XXX"], "N": ["X..X", "XX.X", "X.XX", "X..X", "X..X"],
    "O": [".X.", "X.X", "X.X", "X.X", ".X."], "P": ["XX.", "X.X", "XX.", "X..", "X.."],
    "S": [".XX", "X..", ".X.", "..X", "XX."], "T": ["XXX", ".X.", ".X.", ".X.", ".X."],
    "V": ["X.X", "X.X", "X.X", "X.X", ".X."], "X": ["X.X", "X.X", ".X.", "X.X", "X.X"],
    "M": ["X...X", "XX.XX", "X.X.X", "X...X", "X...X"], "W": ["X...X", "X...X", "X.X.X", "XX.XX", "X...X"],
    "2": ["XX.", "..X", ".X.", "X..", "XXX"], "3": ["XX.", "..X", ".X.", "..X", "XX."],
    "4": ["X.X", "X.X", "XXX", "..X", "..X"],
}
SHORT = {"MPEG": "MPG", "WEBM": "WBM", "M2TS": "M2T", "JPEG": "JPG", "WEBP": "WBP"}


def pixel_width(text):
    return sum(len(PIXELS[c][0]) for c in text) + len(text) - 1


def label(img, size, text, kind):
    d = ImageDraw.Draw(img)
    x0, y0, x1, y1 = layout(size)["band"]
    ink = INK if kind == "list" else WHITE
    d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=GROUP[kind])
    if size <= 24:
        if pixel_width(text) > size - 1:
            text = SHORT.get(text, text[:3])
        x = x0 + (x1 - x0 - pixel_width(text) + 1) // 2
        y = y0 + (y1 - y0 - 5) // 2
        for c in text:
            for j, row in enumerate(PIXELS[c]):
                for i, ch in enumerate(row):
                    if ch == "X":
                        d.point((x + i, y + j), fill=ink)
            x += len(PIXELS[c][0]) + 1
        return
    big = size >= 64
    room_w, room_h = x1 - x0 - (size // 16 if big else 2), y1 - y0 - (size // 12 if big else 2)
    for px in range(y1 - y0, 4, -1):
        for condensed in (False, True):  # narrower letters before smaller ones
            f = ImageFont.truetype(str(FONT), px)
            f.set_variation_by_axes([700, 75 if condensed else 100])
            l, t, r, b = d.textbbox((0, 0), text, font=f)
            if r - l <= room_w and b - t <= room_h:
                d.text((x0 + (x1 - x0 - (r - l)) // 2 - l, y0 + (y1 - y0 - (b - t)) // 2 - t), text, font=f, fill=ink)
                return
    raise SystemExit(f"{text} does not fit at {size} px")


def icon(text, kind, size):
    img = background(size, kind)
    label(img, size, text, kind)
    return img


def extensions():
    source = (ROOT / "src/core/FileTypes.cpp").read_text(encoding="utf-8")
    lists = {}
    for name in ("videoExtensions", "pictureExtensions", "playlistExtensions"):
        body = re.search(name + r"\(\) \{\s*static const QStringList list\{(.*?)\};", source, re.S).group(1)
        lists[name] = re.findall(r'"(\w+)"', body)
    return ([(e, "video") for e in lists["videoExtensions"]] + [(e, "picture") for e in lists["pictureExtensions"]]
            + [(lists["playlistExtensions"][0], "list")])


def main():
    out = ROOT / "res/filetypes"
    out.mkdir(exist_ok=True)
    rc = ["// Made by scripts/file-icons.py: the icons of the registered file types, ids as in FileTypes::iconId."]
    for n, (ext, kind) in enumerate(extensions()):
        text = "LIST" if kind == "list" else ext.upper()
        images = [icon(text, kind, s) for s in SIZES]
        images[-1].save(out / f"{ext}.ico", format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[:-1])
        rc.append(f'{FIRST_ID + n} ICON "filetypes/{ext}.ico"')
    (ROOT / "res/filetypes.rc").write_text("\n".join(rc) + "\n", encoding="utf-8")
    print(f"{len(rc) - 1} icons in {out}")


if __name__ == "__main__":
    main()
