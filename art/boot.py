# /// script
# dependencies = ["numpy", "scipy", "pillow"]
# ///
from letters import *; from tree import scraggly
def label(txt, size=46, fnt="Nimbus Mono PS:bold", bg="ink", seed=1, pad=16):
    m = text_mask(txt, face(fnt, size), pad); h, w = m.shape; a = torn(h, w + 20, seed, 10); m = np.pad(m, ((0, 0), (10, 10)))
    base = paper(a.shape, seed); 
    if bg == "ink": base = ink(base, toner(np.ones(a.shape) * .97, seed, .03), INK); base = base * (1 - m[..., None]) + PAPER * m[..., None]
    else: base = ink(base, m, INK)
    return Piece(base, a)
def sheet():
    img = paper((BH, BW), 3, dirt=.07); y, x = np.mgrid[0:BH, 0:BW]
    # the real board, photocopied, along the bottom, torn off by hand
    ph, pw = 60 * S, BW; g = photo(BOARD, (40, 560, 40 + 2440, 560 + int(2440 * ph / pw)), (pw, ph), .85)
    strip = paper((ph, pw), 9, dirt=.1); strip = ink(strip, np.ones((ph, pw)) * .95, E, 0, 0); strip = ink(strip, toner(halftone(np.clip(g * 1.05, 0, 1), 15, 45, .5) * .55 + g * .5, 4, .02, 8), INK, -5, -3)
    r = np.random.default_rng(4); e = np.interp(np.arange(pw), np.linspace(0, pw, 46), r.uniform(4, 34, 46)) + r.uniform(0, 5, pw); yy = np.arange(ph)[:, None]
    white = nd.uniform_filter1d(r.uniform(6, 22, pw), 25); a = (yy > e).astype(float); edge = (yy < e + white); strip[edge] = [.985, .975, .95]
    paste(img, Piece(strip, a), BW / 2, BH - ph / 2 + 2, .45)
    return img
if __name__ == "__main__":
    img = sheet(); L = letters(); x = 14.0
    for k in range(6): Y = int((27 + 11.5 * k) * S); img[Y - 2:Y + 3 - k // 3] = INK
    for p, t, dy, w in L: paste(img, p.turn(t), (x + w / 2) * S, (52 + dy) * S); x += w - 1.6
    paste(img, label("no. 1 of 1", 44, seed=3).turn(-3), 36 * S, 12 * S)
    im = reduce(img); im.resize((960, 540), 0).save(f"{OUT}/boot.png")
    t = scraggly(60 * S); Image.fromarray((255 - t * 255).astype(np.uint8)).save(f"{OUT}/tree.png")
