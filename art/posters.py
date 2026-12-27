"""The flyers in the menu. Each one: a black plate, a spot plate, one torn title strip."""
from letters import *; from tree import scraggly; from boot import label
import subprocess, io
def svg(body, w=BW, h=BH):                            # white shapes on black -> 0..1
    s = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w/S:g} {h/S:g}"><rect width="100%" height="100%" fill="#000"/>{body}</svg>'
    return np.asarray(Image.open(io.BytesIO(subprocess.run(["rsvg-convert"], input=s.encode(), stdout=subprocess.PIPE, check=True).stdout)).convert("L")) / 255.0
def title(txt, size, seed, fnt="Nimbus Sans Narrow:bold", bg="ink", spot=None, track=-6, turn=-3):
    m = text_mask(txt, face(fnt, size), 34, track); h, w = m.shape; m = np.pad(m, ((0, 0), (22, 22))); a = torn(h, w + 44, seed, 20); r = np.random.default_rng(seed); X = np.arange(w + 44)
    e1, e2 = (np.interp(X, np.linspace(0, w + 44, 9), r.uniform(0, 14, 9)) for _ in "ab"); Y = np.arange(h)[:, None]; a = a * (Y > e1) * (Y < h - e2)
    if bg == "ink": rgb = ink(paper(a.shape, seed), toner(np.ones(a.shape) * .97, seed, .04), INK); rgb = rgb * (1 - m[..., None]) + WHITE_ * m[..., None]
    else: rgb = paper(a.shape, seed, WHITE_); rgb = ink(rgb, m, spot, 8, 5) if spot is not None else rgb; rgb = ink(rgb, toner(m, seed, .03), INK)
    return Piece(rgb, a).turn(turn)
WHITE_ = np.array([.985, .975, .95])

def guitar():                                         # an offset body from a pawn shop, seen close, strings running off the sheet
    E = SPOT["ember"]; T = 'transform="translate(128 74) rotate(-14) scale(1.16)"'
    BODY = "M-86 -8 C-92 -44 -66 -60 -38 -50 C-20 -44 -8 -46 6 -56 C26 -70 52 -64 56 -48 C58 -38 44 -34 44 -22 C44 -12 58 -8 60 4 L60 12 C52 16 46 20 46 30 C46 42 30 52 8 46 C-10 41 -22 44 -40 52 C-66 62 -82 34 -86 -8Z"
    GUARD = "M-20 -30 C-4 -40 14 -46 30 -44 C40 -42 34 -32 34 -22 L52 -6 L52 14 L30 22 C24 36 4 38 -14 30 C-34 24 -34 -14 -20 -30Z"
    body = svg(f'<g {T}><path d="{BODY}" fill="#fff"/></g>'); guard = svg(f'<g {T}><path d="{GUARD}" fill="#fff"/></g>')
    neck = svg(f'<g {T}><path d="M40 -13 L190 -9 L190 11 L40 13Z" fill="#fff"/></g>')
    frets = svg(f'<g {T} stroke="#fff" stroke-width="1.1">' + "".join(f'<path d="M{x:.1f} -12 V12"/>' for x in (50, 58, 66.5, 75.5, 85, 95, 106, 117.5, 130)) + '</g>'); dots = svg(f'<g {T} fill="#fff">' + "".join(f'<circle cx="{x}" cy="0" r="2"/>' for x in (62, 80, 100.5)) + '</g>')
    pick = svg(f'<g {T} fill="#fff"><rect x="8" y="-15" width="15" height="30" rx="2"/><rect x="-22" y="-15" width="15" height="30" rx="2"/></g>'); pole = svg(f'<g {T} fill="#fff">' + "".join(f'<circle cx="{px}" cy="{-10 + 4 * k}" r="1.15"/>' for px in (15.5, -14.5) for k in range(6)) + '</g>')
    metal = svg(f'<g {T}><rect x="-47" y="-14" width="11" height="28" rx="1.5" fill="#fff"/><circle cx="-14" cy="25" r="4.6" fill="#fff"/><circle cx="2" cy="30" r="4.6" fill="#fff"/><path d="M-42 -14 L-56 -30 L-64 -34" stroke="#fff" stroke-width="2.4" fill="none"/></g>')
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 21, dirt=.07)
    img = ink(img, halftone(np.clip(.52 - .5 * np.hypot(x - 700, y - 420) / 800, 0, 1), 26, 20, .4), E, strength=.55)
    sh = nd.shift(body, (26, 20), order=1); img = ink(img, halftone(np.maximum(sh, 0) * .7, 18, 45, .4) * (1 - body), INK)
    light = np.clip(.95 - (y * 1.0 + x * .25) / 1150, 0, 1); img = img * (1 - body[..., None]) + paper((BH, BW), 4) * body[..., None]; img = ink(img, body, E, 7, 5); img = ink(img, halftone(np.clip(.62 - light * .72, 0, 1), 17, 45, .5) * body, INK)
    edge = np.clip(nd.gaussian_filter(body, 2) - nd.binary_erosion(body > .5, iterations=9), 0, 1); img = ink(img, toner(edge, 3, .06), INK)
    img = img * (1 - guard[..., None]) + WHITE_ * guard[..., None]; ge = np.clip(guard - nd.binary_erosion(guard > .5, iterations=6), 0, 1); img = ink(img, ge, INK); img = ink(img, halftone(np.clip((y - 380) / 620, 0, .5), 14, 45, .5) * guard, INK, strength=.8)
    img = ink(img, neck, INK); img = img * (1 - frets[..., None] * neck[..., None]) + PAPER * (frets * neck)[..., None]; img = img * (1 - dots[..., None]) + WHITE_ * dots[..., None]
    img = ink(img, pick, INK); img = img * (1 - pole[..., None]) + WHITE_ * pole[..., None]; img = ink(img, metal, INK); hl = nd.shift(nd.binary_erosion(metal > .5, iterations=8).astype(float), (-5, -5), order=1); img = img * (1 - hl[..., None] * .75) + PAPER * hl[..., None] * .75
    st = svg(f'<g {T} stroke="#fff">' + "".join(f'<path d="M-42 {-10 + 4 * k} L190 {-7.6 + 3.05 * k:.2f}" stroke-width="{1.25 - .12 * k:.2f}"/>' for k in range(6)) + '</g>'); stS = nd.shift(st, (5, 2), order=1)
    img = img * (1 - stS[..., None] * .6) + INK * stS[..., None] * .6; img = img * (1 - st[..., None]) + WHITE_ * st[..., None]
    sticker = label("coo", 60, "Nimbus Sans Narrow:bold", bg="paper", seed=5, pad=10); paste(img, sticker.turn(17), 48 * S, 77 * S, .5)
    paste(img, title("chords", 300, 8), 64 * S, 27 * S, .5); return img
def guts():                                           # the thing itself
    E = SPOT["ember"]; g = photo(BOARD, (60, 520, 60 + 2510, 520 + int(2510 * H / W)), (BW, BH), 1.0); img = paper((BH, BW), 2)
    img = ink(img, toner(halftone(g, 13, 45, .7) * .5 + g * .52, 5, .02, 8), INK); return img
if __name__ == "__main__":
    for n, f in (("guitar", guitar), ("guts", guts)): reduce(f()).resize((960, 540), 0).save(f"{OUT}/p_{n}.png")
