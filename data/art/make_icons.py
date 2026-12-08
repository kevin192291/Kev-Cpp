#!/usr/bin/env python3
"""Cuts the toolbar/panel icons out of icon-sprite-sheet.png and classic-toolbar-sheet.png, and draws
the few the sheets lack.

Writes data/icons/hicolor/<size>x<size>/actions/kevc-*.png and data/kevcpp-ui-icons.gresource.xml.
The output is committed, so building Kev-C++ doesn't need Python or Pillow; run this again only
after changing the sheet or this script:

    python3 data/art/make_icons.py [--preview preview.png]
"""
import argparse
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
DATA = HERE.parent
SHEET = HERE / "icon-sprite-sheet.png"
# Classic Dev-C++ toolbar icons (8 x 4; the table in docs/ICONS.md). Named kevc-classic-<name>.
CLASSIC_SHEET = HERE / "classic-toolbar-sheet.png"
CLASSIC_NAMES = [
    "new-file", "open-file", "save", "save-all", "close-file", "print", "undo", "redo",
    "find", "find-previous", "find-next", "replace", "go-to-line", "project-options", "compiler-options", "new-project",
    "compile", "run", "compile-and-run", "rebuild-all", "debug", "help", "tips", "resources",
    "insert", "toggle", "go-to", "project-folder", "source-file", "resource-file", "compile-log", "application",
]
# Most classic icons are about 150 sheet pixels across; smaller ones (the question mark) keep their
# smaller look rather than being blown up to fill the button.
CLASSIC_MIN_SIDE = 150
# Language logos for the New Project dialog, from Wikimedia Commons (see docs/ICONS.md).
LOGOS = {"cpp-logo": "cpp.png", "c-logo": "c.png", "ts-logo": "typescript.png", "svelte-logo": "svelte.png"}
SIZES = (16, 24, 32, 48)
GRID = 8
# Icons are cut from squares at least this big (sheet pixels), so small ones such as Stop keep
# their smaller look next to Debug instead of being blown up to fill the button.
MIN_SIDE = 116
BOLD_FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

# Sheet order, left to right and top to bottom (see the table in docs/ICONS.md).
SHEET_NAMES = [
    "integer-variable", "float-variable", "string-variable", "bool-variable",
    "char-variable", "array-variable", "pointer-variable", "const-variable",
    "global-variable", "local-variable", "parameter", "member-variable",
    "static-variable", "enum", "struct", "class",
    "public-member", "protected-member", "private-member", "function",
    "method", "constructor", "namespace", "header-file",
    "cpp-file", "c-file", "resource-file", "project",
    "workspace", "folder", "folder-open", "document",
    "new-file", "open", "save", "save-all", "print", "cut", "copy", "paste",
    "undo", "redo", "find", "find-in-files", "replace", "settings", "help", "about",
    "compile", "build-project", "rebuild", "clean", "run", "stop", "pause", "debug",
    "breakpoint", "step-into", "step-over", "step-out", "watch", "call-stack", "memory", "error-list",
]

OUTLINE = (24, 24, 32, 255)


def sheet_icon(sheet, name):
    """The named icon, cropped to its pixels, without the semi-transparent halo the sheet has."""
    n = SHEET_NAMES.index(name)
    w = sheet.width / GRID
    r, c = divmod(n, GRID)
    tile = sheet.crop((round(c * w), round(r * w), round((c + 1) * w), round((r + 1) * w)))
    alpha = tile.getchannel("A").point(lambda a: 255 if a >= 128 else 0)
    tile.putalpha(alpha)
    return tile.crop(alpha.getbbox())


def spans(alpha, horizontal):
    """The runs of columns (or rows) holding any icon pixels; the empty runs between them are the gaps."""
    n = alpha.width if horizontal else alpha.height
    out, start = [], None
    for i in range(n):
        line = alpha.crop((i, 0, i + 1, alpha.height) if horizontal else (0, i, alpha.width, i + 1))
        empty = line.getextrema()[1] < 32
        if not empty and start is None:
            start = i
        if empty and start is not None:
            out.append((start, i))
            start = None
    if start is not None:
        out.append((start, n))
    return out


def classic_icons(sheet):
    """The classic sheet's icons by name. Its rows aren't evenly spaced (row 1 reaches below a
    quarter of the height), so cells are found from the transparent gaps between icons."""
    alpha = sheet.getchannel("A")
    cols, rows = spans(alpha, True), spans(alpha, False)
    if len(cols) != 8 or len(rows) != 4:
        raise SystemExit(f"{CLASSIC_SHEET.name}: expected 8 x 4 icons, found {len(cols)} x {len(rows)}")
    icons = {}
    for n, name in enumerate(CLASSIC_NAMES):
        r, c = divmod(n, 8)
        tile = sheet.crop((cols[c][0], rows[r][0], cols[c][1], rows[r][1]))
        a = tile.getchannel("A").point(lambda v: 255 if v >= 128 else 0)  # drop the faint halo
        tile.putalpha(a)
        icons["classic-" + name] = square(tile.crop(a.getbbox()), min_side=CLASSIC_MIN_SIDE)
    return icons


def square(img, min_side=MIN_SIDE, pad=4):
    side = max(img.width, img.height, min_side) + 2 * pad
    out = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    out.alpha_composite(img, ((side - img.width) // 2, (side - img.height) // 2))
    return out


def scaled(img, size):
    # Premultiplied, so transparent pixels don't bleed their (black) colour into the edges.
    return img.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA")


def fit(img, box):
    """`img` scaled to fit a box of `box` pixels, keeping its aspect ratio."""
    k = box / max(img.width, img.height)
    return img.convert("RGBa").resize((max(1, round(img.width * k)), max(1, round(img.height * k))),
                                      Image.LANCZOS).convert("RGBA")


def with_badge(base, badge, fraction, corner="br"):
    """`base` with `badge` scaled to `fraction` of its side, in a corner."""
    out = square(base)
    b = fit(badge, round(out.width * fraction))
    x = out.width - b.width if corner[1] == "r" else 0
    y = out.height - b.height if corner[0] == "b" else 0
    out.alpha_composite(b, (x, y))
    return out


def pixels_where(img, test, margin):
    """Crop of `img` around the pixels matching `test`, widened by `margin` for their outline."""
    px = img.load()
    xs, ys = [], []
    for y in range(img.height):
        for x in range(img.width):
            if px[x, y][3] and test(*px[x, y][:3]):
                xs.append(x)
                ys.append(y)
    box = (max(0, min(xs) - margin), max(0, min(ys) - margin),
           min(img.width, max(xs) + margin + 1), min(img.height, max(ys) + margin + 1))
    return img.crop(box)


def circle_badge(img, test, margin=7):
    """A round badge (e.g. the red X on the error-list page) lifted off its background."""
    crop = pixels_where(img, test, margin)
    mask = Image.new("L", crop.size, 0)
    ImageDraw.Draw(mask).ellipse((0, 0, crop.width - 1, crop.height - 1), fill=255)
    out = Image.new("RGBA", crop.size, (0, 0, 0, 0))
    out.paste(crop, (0, 0), mask)
    return out


def is_red(r, g, b):
    return r > 150 and g < 90 and b < 90


def canvas():
    img = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def draw_warning():
    img, d = canvas()
    tri = [(64, 8), (122, 116), (6, 116)]
    d.polygon(tri, fill=(250, 204, 20, 255))
    d.polygon([(64, 22), (106, 104), (64, 104)], fill=(228, 172, 0, 255))  # shaded right half
    d.line(tri + [tri[0]], fill=OUTLINE, width=8, joint="curve")
    d.rounded_rectangle((56, 40, 72, 84), radius=5, fill=OUTLINE)
    d.ellipse((55, 90, 73, 108), fill=OUTLINE)
    return img


def draw_globe():
    img, d = canvas()
    d.ellipse((8, 8, 120, 120), fill=(40, 96, 220, 255))
    d.pieslice((8, 8, 120, 120), 20, 200, fill=(28, 72, 190, 255))  # darker lower half
    green, edge = (52, 170, 72, 255), (20, 100, 40, 255)
    for shape in ([(30, 30), (58, 22), (66, 38), (54, 56), (60, 74), (48, 96), (38, 80), (26, 58)],
                  [(74, 24), (98, 30), (110, 52), (96, 60), (84, 52), (76, 40)],
                  [(80, 70), (102, 72), (98, 96), (84, 104), (76, 88)]):
        d.polygon(shape, fill=green, outline=edge, width=3)
    d.arc((20, 20, 108, 108), 200, 250, fill=(190, 220, 255, 255), width=6)  # highlight
    d.ellipse((8, 8, 120, 120), outline=OUTLINE, width=8)
    return img


def outlined(d, points, fill):
    """A filled shape with the sheet's dark outline around it."""
    d.line(points + [points[0]], fill=OUTLINE, width=13, joint="curve")
    d.polygon(points, fill=fill)


def draw_check():
    """A green tick: the web icons that check something (types, tests) carry it as a badge."""
    img, d = canvas()
    outlined(d, [(13, 69), (32, 51), (53, 72), (96, 24), (115, 43), (53, 109)], (52, 190, 60, 255))
    d.line([(35, 61), (53, 80), (96, 35)], fill=(150, 235, 150, 255), width=5)  # highlight
    return img


def draw_down_arrow():
    """A blue arrow pointing down: Install Dependencies brings packages in."""
    img, d = canvas()
    outlined(d, [(45, 13), (83, 13), (83, 59), (109, 59), (64, 115), (19, 59), (45, 59)], (47, 125, 225, 255))
    d.line([(53, 21), (53, 64)], fill=(150, 200, 255, 255), width=5)
    return img


def draw_crate():
    """A taped cardboard box: a project's npm packages."""
    img, d = canvas()
    d.rectangle((16, 45, 109, 115), fill=(214, 160, 62, 255), outline=OUTLINE, width=6)   # body
    d.rectangle((22, 51, 103, 58), fill=(236, 190, 96, 255))                              # its lit top edge
    d.rectangle((80, 61, 103, 109), fill=(184, 128, 44, 255))                             # its shaded side
    d.rectangle((8, 21, 117, 48), fill=(240, 198, 106, 255), outline=OUTLINE, width=6)    # lid
    d.rectangle((53, 21, 72, 75), fill=(250, 236, 190, 255), outline=OUTLINE, width=6)    # tape
    return img


def draw_terminal():
    img, d = canvas()
    d.rounded_rectangle((6, 14, 122, 114), radius=6, fill=(196, 196, 204, 255), outline=OUTLINE, width=7)
    d.rectangle((12, 20, 116, 36), fill=(32, 80, 200, 255))  # title bar, as on the sheet's windows
    d.rectangle((16, 42, 112, 106), fill=(16, 16, 20, 255))
    d.line([(26, 56), (46, 72), (26, 88)], fill=(80, 220, 90, 255), width=8, joint="curve")
    d.line([(54, 92), (84, 92)], fill=(80, 220, 90, 255), width=8)
    return img


def draw_exec_arrow():
    img, d = canvas()
    arrow = [(10, 44), (64, 44), (64, 16), (118, 64), (64, 112), (64, 84), (10, 84)]
    d.polygon(arrow, fill=(48, 182, 72, 255))
    d.polygon([(14, 48), (68, 48), (68, 26), (106, 60), (14, 60)], fill=(110, 220, 120, 255))  # highlight
    d.line(arrow + [arrow[0]], fill=OUTLINE, width=8, joint="curve")
    return img


def draw_pin():
    """A red pushpin, head up and to the right, its needle to the bottom left (Welcome page pins)."""
    img = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    red, dark, light = (222, 44, 44, 255), (160, 20, 24, 255), (255, 140, 130, 255)
    d.line([(80, 96), (80, 150)], fill=OUTLINE, width=12)                   # needle, outlined
    d.line([(80, 96), (80, 148)], fill=(196, 200, 210, 255), width=5)
    d.rounded_rectangle((46, 82, 114, 100), radius=8, fill=red, outline=OUTLINE, width=6)   # collar
    d.polygon([(60, 36), (100, 36), (94, 84), (66, 84)], fill=dark, outline=OUTLINE, width=6)  # body
    d.rounded_rectangle((44, 10, 116, 40), radius=12, fill=red, outline=OUTLINE, width=6)   # head
    d.rounded_rectangle((54, 16, 74, 24), radius=4, fill=light)            # highlight
    d.line([(74, 44), (72, 78)], fill=(205, 60, 60, 255), width=5)         # body highlight
    img = img.rotate(-40, resample=Image.BICUBIC, expand=True)
    return img.crop(img.getchannel("A").getbbox())


def draw_lightbulb():
    """Possible fixes (the hover's button, the fixes list): a lit bulb, as Visual Studio shows."""
    img, d = canvas()
    glass, shade, shine = (255, 214, 40, 255), (236, 168, 0, 255), (255, 248, 200, 255)
    metal, ridge = (178, 180, 190, 255), (110, 112, 124, 255)
    neck = [(40, 66), (88, 66), (80, 96), (48, 96)]
    # The outline is the same shapes drawn larger in black underneath.
    d.ellipse((16, 0, 112, 96), fill=OUTLINE)
    d.polygon([(34, 62), (94, 62), (86, 102), (42, 102)], fill=OUTLINE)
    d.ellipse((24, 8, 104, 88), fill=glass)
    d.polygon(neck, fill=glass)
    d.pieslice((24, 8, 104, 88), -10, 100, fill=shade)  # shaded lower right
    d.polygon([(64, 66), (88, 66), (80, 96), (64, 96)], fill=shade)
    d.ellipse((38, 20, 58, 44), fill=shine)              # highlight
    d.line([(52, 92), (56, 62), (64, 72), (72, 62), (76, 92)], fill=(196, 110, 0, 255), width=5, joint="curve")
    d.rounded_rectangle((42, 94, 86, 120), radius=6, fill=metal, outline=OUTLINE, width=6)
    for y in (103, 111):
        d.line([(46, y), (82, y)], fill=ridge, width=3)
    d.rounded_rectangle((54, 118, 74, 127), radius=4, fill=OUTLINE)
    return img


def draw_conflict():
    """A red badge with an exclamation mark: the Project tab's files with merge conflicts."""
    img, d = canvas()
    d.ellipse((8, 8, 120, 120), fill=(214, 40, 40, 255), outline=OUTLINE, width=8)
    d.rounded_rectangle((55, 26, 73, 76), radius=5, fill=(255, 255, 255, 255))
    d.ellipse((54, 84, 74, 104), fill=(255, 255, 255, 255))
    return img


def draw_star():
    """A yellow five-pointed star: the Project tab's new files, not committed yet."""
    img, d = canvas()
    cx, cy, outer, inner = 64, 68, 60, 25
    points = []
    for i in range(10):
        r = outer if i % 2 == 0 else inner
        a = math.radians(-90 + 36 * i)
        points.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    outlined(d, points, (250, 204, 20, 255))
    d.polygon([(cx, cy), points[0], points[1], points[2], points[3], points[4]], fill=(252, 224, 90, 255))  # lit
    d.polygon([(cx, cy), points[4], points[5], points[6]], fill=(228, 172, 0, 255))                       # shaded
    return img


def draw_pencil():
    """A blue pencil writing towards the lower left: the Project tab's changed files."""
    img, d = canvas()
    tip, h = (12, 116), 17
    u, n = (0.7071, -0.7071), (0.7071, 0.7071)  # along the pencil, across it

    def at(t, s):
        return (tip[0] + t * u[0] + s * n[0], tip[1] + t * u[1] + s * n[1])

    outlined(d, [at(0, 0), at(30, -h), at(128, -h), at(128, h), at(30, h)], (52, 120, 220, 255))
    d.polygon([at(30, -h), at(98, -h), at(98, -h / 3), at(30, -h / 3)], fill=(120, 172, 250, 255))  # lit side
    d.polygon([at(0, 0), at(30, -h), at(30, h)], fill=(240, 204, 156, 255))                         # wood
    d.polygon([at(0, 0), at(12, -h * 12 / 30), at(12, h * 12 / 30)], fill=OUTLINE)                  # lead
    d.polygon([at(98, -h), at(110, -h), at(110, h), at(98, h)], fill=(196, 200, 210, 255))          # band
    d.polygon([at(110, -h), at(128, -h), at(128, h), at(110, h)], fill=(240, 130, 150, 255))        # eraser
    for t in (30, 98, 110):
        d.line([at(t, -h), at(t, h)], fill=OUTLINE, width=4)
    return img


def draw_up_arrow():
    """A purple arrow pointing up: the Project tab's files committed but not pushed yet."""
    img, d = canvas()
    outlined(d, [(45, 115), (83, 115), (83, 69), (109, 69), (64, 13), (19, 69), (45, 69)], (150, 96, 222, 255))
    d.line([(53, 107), (53, 64)], fill=(206, 178, 255, 255), width=5)
    return img


def draw_breakpoint_kind(kind):
    """The gutter marks of the other breakpoint kinds, beside the sheet's red dot: an IF breakpoint
    (red with a question mark), a live one (a teal diamond: it never stops) and a value watch (an
    amber dot with a delta: stops when the value changes)."""
    img, d = canvas()
    font = ImageFont.truetype(BOLD_FONT, 86)
    if kind == "live":
        diamond = [(64, 6), (122, 64), (64, 122), (6, 64)]
        d.polygon(diamond, fill=(26, 170, 196, 255))
        d.polygon([(64, 20), (100, 56), (64, 56), (28, 56)], fill=(110, 214, 232, 255))  # highlight
        d.line(diamond + [diamond[0]], fill=OUTLINE, width=8, joint="curve")
        return img
    fill = (214, 40, 40, 255) if kind == "if" else (236, 168, 20, 255)
    d.ellipse((8, 8, 120, 120), fill=fill, outline=OUTLINE, width=8)
    text = "?" if kind == "if" else "\u0394"
    colour = (255, 255, 255, 255) if kind == "if" else OUTLINE
    d.text((64, 66), text, font=font, fill=colour, anchor="mm")
    return img


def greyed(img):
    """The same icon in light grey: the "not pinned" state."""
    out = img.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = px[x, y]
            v = round(0.3 * r + 0.59 * g + 0.11 * b)
            v = 110 + v // 2  # lighter, so it reads as off next to the red one
            px[x, y] = (v, v, v + 6, a)
    return out


def relabel(page, text, fill, stroke):
    """A source-file page (the C++ one) with its label replaced, for JS and TS files."""
    page = page.copy()
    px = page.load()
    is_letter = lambda r, g, b: b > 120 and b > r + 50
    xs =[x for y in range(page.height) for x in range(page.width) if px[x, y][3] and is_letter(*px[x, y][:3])]
    ys = [y for y in range(page.height) for x in range(page.width) if px[x, y][3] and is_letter(*px[x, y][:3])]
    box = (min(xs) - 6, min(ys) - 6, max(xs) + 6, max(ys) + 6)
    paper = px[box[0] - 4, (box[1] + box[3]) // 2]
    ImageDraw.Draw(page).rectangle(box, fill=paper)
    font = ImageFont.truetype(BOLD_FONT, 40)
    d = ImageDraw.Draw(page)
    w = d.textlength(text, font=font)
    cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
    d.text((cx - w / 2, cy), text, font=font, fill=fill, stroke_width=3, stroke_fill=stroke, anchor="lm")
    return page


def library(pages, gear, gears):
    """`pages` with gears on it, like the Windows DLL icon: `gears` is a list of
    (fraction of the side, centre x, centre y), the centre as a fraction of the side too."""
    out = square(pages)
    for fraction, cx, cy in gears:
        g = fit(gear, round(out.width * fraction))
        out.alpha_composite(g, (round(out.width * cx - g.width / 2), round(out.height * cy - g.height / 2)))
    return out


def logo(path):
    """A logo with the same margin as the sheet's icons, which keep a few pixels clear of the edge."""
    img = Image.open(path).convert("RGBA")
    return square(img, min_side=0, pad=round(max(img.size) * 0.03))


def build(sheet):
    icons = {name: square(sheet_icon(sheet, name)) for name in SHEET_NAMES}
    get = lambda name: sheet_icon(sheet, name)

    play = get("run")
    icons["compile-run"] = with_badge(get("compile"), play, 0.55)
    pause = get("pause")
    bar = pause.crop((0, 0, round(pause.width * 0.42), pause.height))
    cont = Image.new("RGBA", (MIN_SIDE, MIN_SIDE), (0, 0, 0, 0))
    b = fit(bar, round(MIN_SIDE * 0.72))
    p = fit(play, round(MIN_SIDE * 0.72))
    x0 = (MIN_SIDE - (b.width + 6 + p.width)) // 2
    cont.alpha_composite(b, (x0, (MIN_SIDE - b.height) // 2))
    cont.alpha_composite(p, (x0 + b.width + 6, (MIN_SIDE - p.height) // 2))
    icons["continue"] = square(cont)

    sparkle_page = get("new-file")
    sparkle = pixels_where(sparkle_page, lambda r, g, b: r > 180 and g > 140 and b < 110, 7)
    keep = sparkle.copy()
    kp = keep.load()
    for y in range(keep.height):
        for x in range(keep.width):
            r, g, b, a = kp[x, y]
            if min(r, g, b) > 150 and max(r, g, b) - min(r, g, b) < 50:  # the page, not the sparkle
                kp[x, y] = (0, 0, 0, 0)
    icons["new-project"] = with_badge(get("project"), keep, 0.5, corner="tr")

    icons["error"] = square(circle_badge(get("error-list"), is_red), min_side=0)
    icons["breakpoint-dot"] = square(circle_badge(get("breakpoint"), is_red), min_side=0)
    for kind in ("if", "live", "change"):
        icons["breakpoint-" + kind] = square(draw_breakpoint_kind(kind), min_side=0)
    icons["warning"] = square(draw_warning(), min_side=0)
    icons["globe"] = square(draw_globe(), min_side=0)
    icons["servers"] = with_badge(draw_globe(), get("stop"), 0.5)  # Running Servers: the dev server's globe, Stop
    icons["terminal"] = square(draw_terminal(), min_side=0)
    icons["exec-arrow"] = square(draw_exec_arrow(), min_side=0)
    icons["lightbulb"] = square(draw_lightbulb(), min_side=0)
    pin = draw_pin()
    icons["pinned"] = square(pin, min_side=0)
    icons["unpinned"] = square(greyed(pin), min_side=0)
    icons["git-pushed"] = square(draw_check(), min_side=0)       # committed and pushed
    icons["git-unpushed"] = square(draw_up_arrow(), min_side=0)  # committed, not pushed yet
    icons["git-edited"] = square(draw_pencil(), min_side=0)      # changed since the last commit
    icons["git-new"] = square(draw_star(), min_side=0)           # new, not committed yet
    icons["git-conflict"] = square(draw_conflict(), min_side=0)  # merge conflicts

    cpp = get("cpp-file")
    icons["ts-file"] = square(relabel(cpp, "TS", (32, 80, 210, 255), (16, 32, 96, 255)))
    icons["js-file"] = square(relabel(cpp, "JS", (236, 196, 20, 255), OUTLINE))
    icons["svelte-file"] = square(relabel(cpp, "SV", (255, 62, 0, 255), (110, 22, 0, 255)))

    # A web project's own toolbar icons, so it doesn't wear the compiler's: the globe is the dev
    # server, the tick is a check that passed, the box is npm's packages.
    icons["web-run"] = with_badge(draw_globe(), play, 0.6)                      # Run in Browser
    icons["web-check"] = with_badge(icons["ts-file"], draw_check(), 0.62)       # Check Types
    icons["web-build"] = with_badge(get("compile"), draw_globe(), 0.55)         # Production Build
    icons["web-tests"] = with_badge(get("paste"), draw_check(), 0.62)           # Run Tests
    icons["web-install"] = with_badge(draw_crate(), draw_down_arrow(), 0.6)     # Install Dependencies
    icons["web-packages"] = with_badge(draw_crate(), get("settings"), 0.58)     # Packages

    gear = get("settings")
    for name, file in LOGOS.items():
        icons[name] = logo(HERE / "logos" / file)
    # The New Project dialog's library templates: the C++ logo their neighbours in the list wear,
    # with one gear for a static library and two meshing ones for a shared library.
    # (Low enough to leave the logo's ++ showing.)
    icons["static-library"] = library(icons["cpp-logo"], gear, [(0.46, 0.75, 0.77)])
    icons["shared-library"] = library(icons["cpp-logo"], gear, [(0.38, 0.44, 0.81), (0.44, 0.77, 0.78)])
    icons.update(classic_icons(Image.open(CLASSIC_SHEET).convert("RGBA")))
    return icons


def write(icons):
    files = []
    for size in SIZES:
        folder = DATA / "icons" / "hicolor" / f"{size}x{size}" / "actions"
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("kevc-*.png"):
            old.unlink()
        for name, img in sorted(icons.items()):
            path = folder / f"kevc-{name}.png"
            scaled(img, size).save(path, optimize=True)
            files.append(path.relative_to(DATA).as_posix())
    xml = ['<?xml version="1.0" encoding="UTF-8"?>',
           "<!-- Generated by data/art/make_icons.py; do not edit. -->",
           "<gresources>", '  <gresource prefix="/org/kevcpp/KevCpp">']
    xml += [f"    <file>{f}</file>" for f in files]
    xml += ["  </gresource>", "</gresources>", ""]
    (DATA / "kevcpp-ui-icons.gresource.xml").write_text("\n".join(xml))
    return len(icons)


def preview(icons, path):
    names = sorted(icons)
    cols = 8
    cell_w, cell_h = 220, 64
    rows = math.ceil(len(names) / cols)
    out = Image.new("RGBA", (cols * cell_w, rows * cell_h), (246, 245, 244, 255))
    d = ImageDraw.Draw(out)
    font = ImageFont.truetype(BOLD_FONT, 10)
    for i, name in enumerate(names):
        x, y = (i % cols) * cell_w, (i // cols) * cell_h
        d.rectangle((x + 100, y, x + cell_w - 1, y + 52), fill=(40, 40, 46, 255))  # dark-theme check
        ox = x + 4
        for size in (16, 24, 48):
            out.alpha_composite(scaled(icons[name], size), (ox, y + 2))
            ox += size + 4
        out.alpha_composite(scaled(icons[name], 24), (x + 110, y + 14))
        out.alpha_composite(scaled(icons[name], 16), (x + 140, y + 18))
        d.text((x + 4, y + 52), name, font=font, fill=(0, 0, 0, 255))
    out.save(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview", help="also write a contact sheet of every icon to this PNG")
    args = parser.parse_args()
    icons = build(Image.open(SHEET).convert("RGBA"))
    print(f"wrote {write(icons)} icons in sizes {', '.join(map(str, SIZES))}")
    if args.preview:
        preview(icons, args.preview)


if __name__ == "__main__":
    main()
