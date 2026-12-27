# /// script
# dependencies = ["numpy", "scipy", "pillow"]
# ///
"""MATILDA: seven letters cut out of seven different things."""
from press import *
import os; OUT = os.environ.get("OUT", "/tmp/matilda-art"); os.makedirs(OUT, exist_ok=True)
BOARD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "board.jpg")
def letter(ch, fnt, w, h, bg, fg, seed, spot=None, tex=None, fill=.80, dx=0, stretch=None):
    """bg/fg: 'paper' 'ink' 'spot'; tex: None, 'dots', 'lines', 'tab', 'board'"""
    a, M = cut(w * S, h * S, seed); hh, ww = a.shape; col = {"paper": PAPER, "ink": INK, "spot": spot, "white": np.array([.98, .97, .94])}
    rgb = paper((hh, ww), seed, col["paper"] if bg != "white" else col["white"], .10); y, x = np.mgrid[0:hh, 0:ww]
    if bg == "ink": rgb = ink(rgb, toner(np.ones((hh, ww)) * .97, seed, .055), INK)
    if bg == "spot": rgb = ink(rgb, np.ones((hh, ww)) * (.92 + .08 * noise((hh, ww), 9, seed)), spot)
    if tex == "dots": rgb = ink(rgb, halftone(.15 + .5 * y / hh, 20), INK if bg != "ink" else PAPER)
    if tex == "tab":
        for k in range(6): rgb = ink(rgb, ((np.abs(y - hh * (.14 + .145 * k)) < 1.6)).astype(float), INK, strength=.55)
    if tex == "lines": rgb = ink(rgb, (np.sin(y * 2 * np.pi / 17) > .45).astype(float), INK if bg != "ink" else PAPER, strength=.45)
    if tex == "board":
        g = photo(BOARD, (1380, 620, 1380 + int(ww * 1.55), 620 + int(hh * 1.55)), (ww, hh), .8); rgb = ink(paper((hh, ww), seed), np.ones((hh, ww)), spot); rgb = ink(rgb, toner(g, seed, .02, 7) * .9, INK)
    m = text_mask(ch, face(fnt, 400)); th = int(h * S * fill); tw = int(m.shape[1] * th / m.shape[0]); mw = int(w * S * .86)
    if stretch: tw = int(w * S * stretch)
    tw = min(tw, mw); im = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).resize((tw, th), Image.LANCZOS)) / 255.0
    plate = np.zeros((hh, ww)); oy, ox = (hh - th) // 2, (ww - tw) // 2 + dx * S; plate[oy:oy + th, ox:ox + tw] = im
    if fg == "spot": k = nd.gaussian_filter(plate, 1.2) * (.80 + .20 * halftone(.25 + .75 * y / hh, 18)); rgb = rgb * (1 - k[..., None]) + spot * k[..., None]
    elif fg == "both": rgb = ink(rgb, plate, spot, 9, 5); rgb = ink(rgb, toner(plate, seed, .05), INK, -2, -1)
    elif fg == "ink": rgb = ink(rgb, toner(plate, seed, .05), INK)
    else:
        k = nd.gaussian_filter(plate, 1.2) * (1 - .25 * (noise((hh, ww), 6, seed) > .83)); rgb = rgb * (1 - k[..., None]) + col[fg] * k[..., None]
        if fg == "paper" and tex == "board":
            e = nd.binary_dilation(plate > .5, iterations=9) & (plate < .5); rgb[e] = INK; rgb = rgb * (1 - k[..., None]) + col[fg] * k[..., None]
    return Piece(rgb, a)
E = SPOT["ember"]
LET = [  # char, font, w, h, background, letter, seed, texture, height share, tilt, y offset
 ("M", "Nimbus Sans Narrow:bold", 38, 50, "ink", "white", 11, None, .80, 4, -3, .82),
 ("a", "C059:bold:italic", 33, 40, "spot", "ink", 22, None, .74, -6, 5, None),
 ("T", "Monaspace Xenon:weight=205", 30, 47, "white", "ink", 33, "tab", .78, 3, -4, .80),
 ("I", "URW Bookman:demibold", 24, 45, "paper", "paper", 44, "board", .74, -4, 4, .60),
 ("L", "Geist:weight=210", 28, 42, "paper", "both", 55, "lines", .82, 6, -2, .72),
 ("D", "Noto Sans Math", 36, 50, "white", "ink", 66, None, .80, -3, 1, .84),
 ("a", "URW Bookman:demibold:italic", 36, 38, "ink", "spot", 77, None, .74, 7, 7, None)]
def letters():
    out = []
    for i, (c, f, w, h, bg, fg, sd, tx, fl, t, dy, st) in enumerate(LET):
        c = "\U0001D56F" if c == "D" else c; out.append((letter(c, f, w, h, bg, fg, sd, E, tx, fl, stretch=st), t, dy, w))
    return out
