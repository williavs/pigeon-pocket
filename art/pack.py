"""Reduce, snap to the 16 inks and write C arrays. Index 0 = see-through. The spot inks are a parameter at draw time."""
from press import *
def mix(a, b, t): return a * (1 - t) + b * t
WHITE = np.array([.985, .975, .95])
def inks(spot):                                       # 1..15
    if isinstance(spot, str): return [mix(INK, PAPER, t) for t in (0, .16, .33, .50, .67, .84, 1)] + [WHITE, mix(INK, SPOT["ember"], .35), mix(INK, SPOT["ember"], .68), SPOT["ember"], SPOT["marigold"], SPOT["blue"], SPOT["plum"], np.array([0x24, 0x30, 0x4C]) / 255]   # "all": every ink at once, for the pigeons
    return [mix(INK, PAPER, t) for t in (0, .16, .33, .50, .67, .84, 1)] + [WHITE] + [mix(INK, spot, t) for t in (.35, .68, 1)] + [mix(spot, PAPER, t) for t in (.35, .68)] + [mix(PAPER, INK, .08), np.array([0x24, 0x30, 0x4C]) / 255]
out = ["// Made by art/make.py - do not edit.\n#pragma once\n#include <stdint.h>\nstruct Art { int16_t w, h; const uint8_t *px; };   // 4 bits per pixel, high nibble first, rows padded to a byte\nstruct Glyph { int8_t x, y, w, h, adv; uint16_t at; };\nstruct Face { const Glyph *g; const uint8_t *px; int8_t up; };   // characters 32..126, 2 bits of coverage\n"]
prev = []; total = 0
def bytes_c(b): return ",".join(map(str, b))
def emit(name, idx):
    global total; h, w = idx.shape; p = np.pad(idx, ((0, 0), (0, w % 2))); b = (p[:, 0::2] << 4 | p[:, 1::2]).astype(np.uint8).tobytes(); total += len(b)
    out.append(f"static const uint8_t px_{name}[] = {{{bytes_c(b)}}};\nstatic const Art {name} = {{ {w}, {h}, px_{name} }};\n")
def snap(rgb, spot):                                  # nearest ink, a little perceptual weighting
    pal = np.array(inks(spot)); d = (((rgb[..., None, :] - pal) * np.array([.55, .75, .42])) ** 2).sum(-1); return d.argmin(-1).astype(np.uint8) + 1
def art(name, rgb, spot, a=None, sharpen=60):
    im = np.asarray(reduce(rgb, sharpen)) / 255.0; idx = snap(im, spot)
    if a is not None: al = np.asarray(Image.fromarray((a * 255).astype(np.uint8)).resize((im.shape[1], im.shape[0]), Image.LANCZOS)) / 255.0; idx = np.where(al > .5, idx, 0).astype(np.uint8)
    emit(name, idx); prev.append((name, idx, spot)); return idx
def piece(name, p, spot, shadow=True, sharpen=60):    # a cut-out with its thin copier shadow baked in, cropped to a multiple of S
    h, w = p.a.shape; H2, W2 = (h // S + 3) * S, (w // S + 3) * S; img = np.ones((H2, W2, 3)) * PAPER; al = np.zeros((H2, W2)); paste(img, p, W2 / 2, H2 / 2, .5 if shadow else 0, al)
    if shadow: s = nd.shift(al, (5, 5), order=1); al = np.maximum(al, (s > .5) * 1.0)
    ys, xs = np.where(al > .5); y0, x0 = ys.min() // S * S, xs.min() // S * S; y1, x1 = -(-ys.max() // S) * S, -(-xs.max() // S) * S
    return art(name, img[y0:y1, x0:x1], spot, al[y0:y1, x0:x1], sharpen)
def face_c(name, pattern, size, up=8, gamma=.8, extra=0):   # coverage font
    f = face(pattern, size * up); gl, px = [], []
    for c in range(32, 127):
        ch = chr(c); x0, y0, x1, y1 = f.getbbox(ch, anchor="ls"); adv = f.getlength(ch) / up + extra; x0, y0 = int(np.floor(x0 / up)), int(np.floor(y0 / up)); w, h = int(np.ceil(x1 / up)) - x0, int(np.ceil(y1 / up)) - y0
        if ch == " ": gl.append((0, 0, 0, 0, round(adv), len(px))); continue
        im = Image.new("L", (w * up, h * up)); ImageDraw.Draw(im).text((-x0 * up, -y0 * up), ch, font=f, fill=255, anchor="ls")
        q = (np.clip((np.asarray(im.resize((w, h), Image.BOX)) / 255.0), 0, 1) ** gamma * 3 + .5).astype(int); at = len(px)
        for r in q: r = list(r) + [0] * (-w % 4); px += [r[i] << 6 | r[i+1] << 4 | r[i+2] << 2 | r[i+3] for i in range(0, len(r), 4)]
        gl.append((x0, y0, w, h, round(adv), at))
    out.append(f"static const uint8_t px_{name}[] = {{{bytes_c(px)}}};\nstatic const Glyph gl_{name}[] = {{{','.join('{%d,%d,%d,%d,%d,%d}' % g for g in gl)}}};\nstatic const Face {name} = {{ gl_{name}, px_{name}, {size} }};\n")
def palettes():
    v = lambda c: "0x%04X" % (int(c[0] * 31 + .5) << 11 | int(c[1] * 63 + .5) << 5 | int(c[2] * 31 + .5))
    for k, c in list(SPOT.items()) + [("all", "all")]: out.append(f"static const uint16_t INKS_{k.upper()}[16] = {{ 0, {', '.join(v(x) for x in inks(c))} }};\n")
def write(path, sheet=None):
    palettes(); open(path, "w").write("".join(out)); print(f"{total/1024:.0f} KB of art -> {path}")
    if sheet:
        W2 = 980; im = Image.new("RGB", (W2, 6000), (120, 120, 120)); x = y = 6; rowh = 0
        for n, idx, spot in prev:
            pal = np.array([[.45, .45, .5]] + inks(spot)); h, w = idx.shape; t = Image.fromarray((pal[idx] * 255).astype(np.uint8)).resize((w * 2, h * 2), 0)
            if x + w * 2 > W2: x, y, rowh = 6, y + rowh + 6, 0
            im.paste(t, (x, y)); x += w * 2 + 6; rowh = max(rowh, h * 2)
        im.crop((0, 0, W2, y + rowh + 6)).save(sheet)
