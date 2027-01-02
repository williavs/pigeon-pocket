# /// script
# dependencies = ["pillow"]
# ///
"""The pictures on docs/laptop.html: uv run laptop.py -> ../docs/img/laptop-*.png"""
import os, subprocess
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "../docs/img")
PAPER, WHITE, INK, EMBER, GOLD, MOSS, PLUM, BLUE, GREY, DARK = "#f3e9d8", "#fffaf0", "#0c0f1a", "#f0583a", "#ffb84d", "#3f8f7c", "#8c5a9c", "#4f8fcb", "#a5a29c", "#5c5a5e"
W, H = 240, 135
def face(p, s): return ImageFont.truetype(subprocess.check_output(["fc-match", "-f", "%{file}", p], text=True), s)
HEAD, MONO, MONOS = (lambda s: face("Nimbus Sans Narrow:bold", s)), face("JetBrainsMono Nerd Font:bold", 11), face("JetBrainsMono Nerd Font:bold", 9)
def sheet(bg):
    im = Image.new("RGB", (W, H), bg); d = ImageDraw.Draw(im); d.fontmode = "1"; return im, d
def dots(d, box, col, top=0, step=4):                       # halftone that fades out upwards
    x0, y0, x1, y1 = box
    for j, y in enumerate(range(y0, y1, step)):
        r = top + (2.4 - top) * (y - y0) / max(1, y1 - y0)
        for x in range(x0 + (j % 2) * step // 2, x1, step):
            if r >= .5: d.ellipse([x - r / 2, y - r / 2, x + r / 2, y + r / 2], fill=col)
def label(d, x, y, s, bg=WHITE, fg=INK, f=None):            # a strip of paper, slightly torn at both ends
    f = f or MONO; w = int(d.textlength(s, font=f)); a, b = f.getmetrics(); h = a + b
    for k in range(h + 1):
        j = (k * 7 % 5) % 3; d.line([x - 5 + j, y + k, x + w + 4 - (k * 5 % 4) % 3, y + k], fill=bg)
    d.text((x, y), s, font=f, fill=fg); return x + w
def title(d, s, x=8, y=4, size=34, spot=EMBER):
    f = HEAD(size); w = d.textlength(s, font=f); h = size + 4
    d.polygon([(x - 8, y - 4), (x + w + 7, y - 2), (x + w + 3, y + h), (x - 8, y + h - 3)], fill=WHITE)
    d.text((x + 1, y - 1), s, font=f, fill=spot); d.text((x, y - 2), s, font=f, fill=INK)
def key(d, x, y, w, h, s, bg=PAPER, f=None):
    d.rounded_rectangle([x + 2, y + 3, x + w + 2, y + h + 3], 4, fill=DARK); d.rounded_rectangle([x, y, x + w, y + h], 4, fill=bg, outline=INK, width=2)
    d.text((x + w / 2, y + h / 2), s, font=f or MONO, fill=INK, anchor="mm")
def pigeon():                                               # the one from "ask", cut off its blue rays
    im = Image.open(os.path.join(OUT, "ask.png")).convert("RGB").resize((W, H), Image.NEAREST).crop((130, 50, 212, 135)); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b = px[x, y]
            if b > r + 40 and not (36 <= y <= 47 and 30 <= x <= 62): px[x, y] = (12, 15, 26)
    return im
def save(im, n): im.resize((W * 2, H * 2), Image.NEAREST).quantize(32, dither=0).save(os.path.join(OUT, f"laptop-{n}.png"), optimize=True); print(n)

def charge():
    im, d = sheet(INK); dots(d, (0, 50, W, 112), EMBER); d.rectangle([0, 110, W, H], fill=DARK)
    d.polygon([(84, 46), (196, 46), (200, 104), (80, 104)], fill=GREY, outline=PAPER); d.rectangle([90, 51, 190, 98], fill=INK)
    d.polygon([(72, 104), (208, 104), (214, 112), (66, 112)], fill=PAPER, outline=INK)
    d.rectangle([118, 66, 158, 84], outline=PAPER, width=2); d.rectangle([159, 71, 162, 79], fill=PAPER); d.rectangle([122, 70, 128, 80], fill=EMBER)
    d.rectangle([52, 106, 67, 111], fill=WHITE); d.line([(52, 108), (38, 108), (30, 116), (0, 116)], fill=WHITE, width=2)
    title(d, "feed it"); label(d, 10, 118, "half an hour. then the button"); save(im, "charge")
def power():
    im, d = sheet(PAPER); dots(d, (0, 60, W, H), "#d9cdb8")
    d.rounded_rectangle([-20, 50, 226, 170], 8, fill=GREY, outline=INK, width=2)
    d.rectangle([-5, 60, 180, 76], fill=INK)                # touch bar
    for x, s in ((6, "esc"), ): d.text((x, 62), s, font=MONOS, fill=PAPER)
    for i in range(6): d.ellipse([62 + i * 18, 65, 68 + i * 18, 71], fill=GOLD if i % 2 else EMBER)
    d.rounded_rectangle([188, 60, 214, 76], 3, fill=EMBER, outline=INK, width=2)
    for r in range(3):
        for c in range(9): d.rounded_rectangle([-12 + c * 26 + r * 4, 82 + r * 20, 9 + c * 26 + r * 4, 98 + r * 20], 3, fill=INK)
    d.rectangle([217, 50, 226, 135], fill=GREY); d.line([(226, 54), (226, 135)], fill=INK, width=2)
    d.line([(201, 30), (201, 52)], fill=INK, width=3); d.polygon([(194, 48), (208, 48), (201, 57)], fill=INK)
    title(d, "the button"); label(d, 160, 16, "this one", INK, WHITE); save(im, "power")
def password():
    im, d = sheet(INK); dots(d, (0, 0, W, H), "#27406b", 1.2)
    d.rectangle([40, 68, 200, 92], fill=INK, outline=BLUE, width=2)
    for i in range(4): d.ellipse([54 + i * 15, 76, 62 + i * 15, 84], fill=WHITE)   # not the real length
    d.rectangle([117, 73, 124, 87], fill=EMBER)
    title(d, "password", spot=BLUE); label(d, 10, 114, "it came by text. not from here"); save(im, "password")
def wifi():
    im, d = sheet(MOSS); dots(d, (0, 40, W, H), "#2f6f60")
    d.rectangle([0, 0, W, 17], fill=INK); d.ellipse([222, 6, 227, 11], fill=PAPER)
    for k, x in enumerate((134, 152, 170)): d.ellipse([x, 6, x + 5, 11], fill=GREY)
    def fan(cx, cy, r, c):
        for q in (1, .66, .33): d.arc([cx - r * q, cy - r * q, cx + r * q, cy + r * q], 225, 315, fill=c, width=max(2, int(r / 7)))
    fan(195, 15, 11, WHITE); d.rectangle([186, 2, 204, 16], outline=EMBER, width=2)
    fan(164, 112, 58, WHITE); d.ellipse([159, 105, 169, 115], fill=WHITE)
    d.line([(195, 46), (195, 24)], fill=INK, width=3); d.polygon([(188, 27), (202, 27), (195, 19)], fill=INK)
    title(d, "wifi", y=26, spot=MOSS); label(d, 10, 114, "top right. pick yours"); save(im, "wifi")
def helper():
    im, d = sheet(GOLD); dots(d, (0, 30, W, H), EMBER)
    title(d, "the helper"); key(d, 12, 52, 82, 30, "command"); d.text((106, 66), "+", font=HEAD(26), fill=INK, anchor="mm"); key(d, 118, 52, 64, 30, "enter", WHITE)
    d.rectangle([12, 94, 226, 126], fill=INK); d.text((20, 103), "> opencode", font=MONO, fill=WHITE); d.rectangle([92, 104, 98, 116], fill=EMBER); d.text((120, 103), "then enter", font=MONO, fill=GREY); save(im, "helper")
def ask():
    im, d = sheet(INK); im.paste(pigeon(), (158, 50))
    title(d, "ask it", spot=BLUE)
    label(d, 12, 56, "show me around", EMBER, INK); label(d, 12, 78, "teach me to draw"); label(d, 12, 100, "make it purple", PLUM, WHITE); save(im, "ask")
def stuff():
    im, d = sheet(PLUM); dots(d, (0, 40, W, H), "#6b4179"); d.rectangle([0, 0, W, 17], fill=INK)
    def grid(x, y, s, g, c):
        for i in range(9): d.rectangle([x + i % 3 * (s + g), y + i // 3 * (s + g), x + i % 3 * (s + g) + s - 1, y + i // 3 * (s + g) + s - 1], fill=c)
    grid(28, 4, 2, 2, WHITE); d.rectangle([24, 1, 41, 16], outline=EMBER, width=2); title(d, "my stuff", x=100, y=26, spot=PLUM)
    for i, (s, c) in enumerate((("draw", EMBER), ("vector", GOLD), ("code", BLUE), ("helper", MOSS), ("sound", WHITE), ("read me", GREY))):
        x, y = 12 + i % 3 * 74, 72 + i // 3 * 29; d.rectangle([x + 3, y + 3, x + 69, y + 26], fill=INK); d.rectangle([x, y, x + 66, y + 23], fill=c, outline=INK, width=2); d.text((x + 33, y + 12), s, font=MONO, fill=INK, anchor="mm")
    save(im, "stuff")
def keys():
    im, d = sheet(BLUE); dots(d, (0, 40, W, H), "#35679a"); title(d, "six keys", spot=BLUE)
    key(d, 12, 56, 84, 42, "command"); d.text((110, 77), "+", font=HEAD(26), fill=INK, anchor="mm")
    for i, (s, c) in enumerate((("space", WHITE), ("K", GOLD), ("W", EMBER), ("1 2 3", WHITE))): key(d, 126 + i % 2 * 54, 52 + i // 2 * 30, 46, 22, s, c, MONO)
    label(d, 10, 116, "command is next to space"); save(im, "keys")
def nap():
    im, d = sheet(INK); d.ellipse([172, 14, 216, 58], fill=GREY); d.ellipse([160, 8, 202, 50], fill=INK)
    for x, y in ((20, 62), (120, 20), (146, 70), (226, 76), (100, 58), (60, 80)): d.point((x, y), fill=WHITE); d.point((x + 1, y), fill=WHITE)
    dots(d, (0, 74, W, 104), "#27406b"); d.rectangle([0, 104, W, H], fill=DARK)
    d.polygon([(70, 96), (186, 96), (190, 104), (66, 104)], fill=PAPER, outline=INK); d.line([(70, 99), (186, 99)], fill=INK)
    d.line([(190, 101), (206, 101), (214, 110), (W, 110)], fill=WHITE, width=2)
    for i, s in enumerate((12, 17, 22)): d.text((126 + i * 14, 80 - i * 17), "z", font=HEAD(s), fill=GOLD)
    title(d, "every day", spot=GOLD); label(d, 10, 114, "plugged in is where it lives"); save(im, "nap")
for f in (charge, power, password, wifi, helper, ask, stuff, keys, nap): f()
