"""A little print shop. Everything is composed 6x too big as separate plates (black toner, one spot colour, paper), printed slightly
out of register, then reduced to 240x135. Colours only ever come from the inks."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy import ndimage as nd
S = 6; W, H = 240, 135; BW, BH = W * S, H * S
PAPER, INK = np.array([0xF3, 0xE9, 0xD8]) / 255, np.array([0x0C, 0x0F, 0x1A]) / 255
SPOT = {k: np.array([int(v[i:i+2], 16) for i in (0, 2, 4)]) / 255 for k, v in dict(ember="F0583A", marigold="FFB84D", moss="3F8F7C", plum="8C5A9C", blue="4F8FCB").items()}
rng = np.random.default_rng(7)
def noise(shape, scale, seed=0):                      # smooth noise 0..1, features about `scale` px
    r = np.random.default_rng(seed); h, w = shape; n = r.random((int(h / scale) + 4, int(w / scale) + 4))
    z = nd.zoom(n, scale, order=3)[:h, :w]; return np.clip(z, 0, 1)
def font(name, size, index=0): return ImageFont.truetype(name, size, index=index)
F = "/usr/share/fonts/"; import subprocess, functools
@functools.lru_cache(None)
def find(pattern): return subprocess.check_output(["fc-match", "-f", "%{file}", pattern], text=True)
def face(pattern, size): return ImageFont.truetype(find(pattern), size)

def halftone(g, cell=24, angle=45, soft=.10):         # g = darkness 0..1 -> ink 0..1 in round dots
    h, w = g.shape; y, x = np.mgrid[0:h, 0:w]; a = np.deg2rad(angle)
    u, v = (x * np.cos(a) + y * np.sin(a)) / cell, (-x * np.sin(a) + y * np.cos(a)) / cell
    t = (np.cos(2 * np.pi * u) + np.cos(2 * np.pi * v)) / 4 + .5
    return np.clip((g - (1 - t)) / soft + .5, 0, 1)
def toner(g, seed=0, wear=.10, contrast=9):           # what a tired photocopier makes of a grey image
    n = noise(g.shape, 40, seed) * .6 + noise(g.shape, 5, seed + 1) * .4
    k = 1 / (1 + np.exp(-contrast * (g - .5 + (n - .5) * .22)))
    worn = noise(g.shape, 7, seed + 2) * .5 + noise(g.shape, 60, seed + 3) * .5
    return k * np.where(worn > 1 - wear * 1.9, .25, 1)
def paper(shape, seed=0, tint=PAPER, dirt=.05):
    g = noise(shape, 3, seed) * .5 + noise(shape, 90, seed + 5) * .5
    p = tint[None, None] * (1 - dirt * (g[..., None] - .3)); specks = np.random.default_rng(seed).random((shape[0] // 4 + 1, shape[1] // 4 + 1)) > .9985
    s = np.kron(specks, np.ones((4, 4)))[:shape[0], :shape[1]]; return p * (1 - .6 * s[..., None])
def ink(img, plate, colour, dx=0, dy=0, strength=.96):  # multiply an ink over the sheet, shifted
    m = nd.shift(plate, (dy, dx), order=1, mode="constant") if dx or dy else plate
    return img * (1 - m[..., None] * strength) + (img * colour if colour.sum() > .5 else colour) * m[..., None] * strength
def text_mask(txt, f, pad=0, track=0):
    if track: ws = [f.getlength(c) + track for c in txt]
    x0, y0, x1, y1 = f.getbbox(txt); w = int(sum(ws)) if track else x1 - x0
    im = Image.new("L", (w + 2 * pad, y1 - y0 + 2 * pad)); d = ImageDraw.Draw(im)
    if track:
        x = pad
        for c, cw in zip(txt, ws): d.text((x - x0, pad - y0), c, font=f, fill=255); x += cw
    else: d.text((pad - x0, pad - y0), txt, font=f, fill=255)
    return np.asarray(im) / 255.0
def cut(w, h, seed, rough=5, skew=7):                 # outline of a piece cut out with scissors: straight-ish, never square
    r = np.random.default_rng(seed); M = 3 * S; im = Image.new("L", (w + 2 * M, h + 2 * M)); j = lambda: r.uniform(-skew, skew)
    c = [(M + j(), M + j()), (M + w + j(), M + j()), (M + w + j(), M + h + j()), (M + j(), M + h + j())]; pts = []
    for a, b in zip(c, c[1:] + c[:1]):
        k = r.uniform(.3, .7); mid = (a[0] + (b[0] - a[0]) * k + r.uniform(-rough, rough), a[1] + (b[1] - a[1]) * k + r.uniform(-rough, rough)); pts += [a, mid]
    ImageDraw.Draw(im).polygon(pts, fill=255); return np.asarray(im.filter(ImageFilter.GaussianBlur(1))) / 255.0, M
def torn(h, w, seed, amp=14):                         # a strip whose left and right ends are torn
    y = np.arange(h); r = np.random.default_rng(seed); e = lambda: np.interp(y, np.linspace(0, h, 14), r.uniform(0, amp, 14)) + r.uniform(0, 3, h)
    x = np.arange(w)[None]; return ((x > e()[:, None]) & (x < w - e()[:, None])).astype(float)
class Piece:                                          # RGB + alpha
    def __init__(s, rgb, a): s.rgb, s.a = rgb, a
    def turn(s, deg):
        im = Image.fromarray((np.dstack([s.rgb * s.a[..., None], s.a]).clip(0, 1) * 255).astype(np.uint8), "RGBA").rotate(deg, Image.BICUBIC, expand=True)
        z = np.asarray(im) / 255.0; a = z[..., 3]; return Piece(np.where(a[..., None] > .01, z[..., :3] / np.maximum(a, .01)[..., None], 0).clip(0, 1), a)
def paste(sheet, p, cx, cy, shadow=.35, alpha=None):  # glued on: a thin dark edge on one side, as a copier sees it
    h, w = p.a.shape; x, y = int(cx - w / 2), int(cy - h / 2)
    def put(img, rgb, a, x, y):
        x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, img.shape[1]), min(y + h, img.shape[0])
        if x1 <= x0 or y1 <= y0: return
        sa = a[y0-y:y1-y, x0-x:x1-x, None]; img[y0:y1, x0:x1] = img[y0:y1, x0:x1] * (1 - sa) + (rgb[y0-y:y1-y, x0-x:x1-x] if rgb.ndim == 3 else rgb) * sa
        if alpha is not None: alpha[y0:y1, x0:x1] = np.maximum(alpha[y0:y1, x0:x1], sa[..., 0])
    if shadow: put(sheet, INK, nd.gaussian_filter(p.a, 3) * shadow, x + 5, y + 6)
    put(sheet, p.rgb, p.a, x, y)
def photo(path, box, size, gamma=1.0):                # grey crop of a photo, darkness 0..1, local contrast up
    im = Image.open(path).convert("L").crop(box).resize(size, Image.LANCZOS); g = np.asarray(im) / 255.0
    g = g - nd.gaussian_filter(g, size[0] / 9) * .55; lo, hi = np.percentile(g, (2, 98)); return 1 - np.clip((g - lo) / (hi - lo), 0, 1) ** gamma
def reduce(img, sharpen=60):
    h, w = img.shape[0] // S, img.shape[1] // S
    im = Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).resize((w, h), Image.LANCZOS); return im.filter(ImageFilter.UnsharpMask(1, sharpen, 0))
