"""wires: pigeons on power lines over a flat suburb, somebody skating home under them with a guitar on their back."""
from posters import *
M = SPOT["marigold"]; WH = WHITE_
def plate(body, w, h): return svg(body, w * S, h * S)
def cutout(w, h, layers, fringe=1.0):                # layers: (svg, colour); a thin ink outline round the whole figure
    img = np.ones((h * S, w * S, 3)) * INK; al = np.zeros((h * S, w * S))
    for body, col in layers: m = plate(body, w, h); img = img * (1 - m[..., None]) + col * m[..., None]; al = np.maximum(al, m)
    if fringe: al = np.maximum(al, nd.gaussian_filter((nd.binary_dilation(al > .5, iterations=int(S * fringe))).astype(float), 1))
    return img, al
G1, G2 = INK * .55 + PAPER * .45, INK * .25 + PAPER * .75
def bird(pose, hot=False):
    B, N = (M, WH) if hot else (G2, M)
    if pose < 2:                                      # sitting, looking left / looking at you
        hx = 5.2 if pose == 0 else 6.4
        L = [(f'<path d="M4.6 7 C5 4.6 8 4.4 10.4 6.6 L18.4 12.6 L16.6 13.6 L11.6 13.2 C7 14.2 4 11.4 4.6 7Z" fill="#fff"/><circle cx="{hx}" cy="4.6" r="2.75" fill="#fff"/>', B), ('<path d="M8.6 7.6 C11 8 13.4 10 15.4 12 C12 12.8 9.4 11.4 8.6 7.6Z" fill="#fff"/>', G1 if not hot else INK),
             (f'<path d="M4.4 7.6 C5.6 6.6 7.4 6.8 8 7.4 C7.4 9 5.4 9.4 4.5 9Z" fill="#fff"/>', N), (f'<path d="M{hx-2.4} 4.5 L{hx-5.2} 5.7 L{hx-2.2} 6Z" fill="#fff"/>' if pose == 0 else f'<path d="M{hx-.8} 5.2 L{hx} 7.4 L{hx+.8} 5.2Z" fill="#fff"/>', WH if hot else M),
             (f'<circle cx="{hx-.7}" cy="4.2" r=".75" fill="#fff"/>' if pose == 0 else f'<circle cx="{hx-1.2}" cy="4.2" r=".7" fill="#fff"/><circle cx="{hx+1.2}" cy="4.2" r=".7" fill="#fff"/>', INK), ('<path d="M8 13.4 V16 M10.4 13.4 V16" stroke="#fff" stroke-width="1"/>', M)]
        return cutout(20, 17, L)
    W3 = ['<path d="M9 11 C8 5 12 1 17 0 C16 5 16 8 15.4 11Z" fill="#fff"/>', '<path d="M8.4 10.4 C11 8.4 19 7.4 23.6 9 C20 11.4 16 12.6 13 12.8Z" fill="#fff"/>', '<path d="M8.6 11 C8 15 11 19 15.4 20.4 C16 16 15.8 14 14.8 11.6Z" fill="#fff"/>'][pose - 2]
    return cutout(26, 21, [('<path d="M4.4 9.6 C6 7.8 10 8.6 13.4 10.2 L22 12.6 L21 14.6 L13 14 C8 14.4 5 12.6 4.4 9.6Z" fill="#fff"/><circle cx="5" cy="8.6" r="2.4" fill="#fff"/><path d="M3 8.4 L.4 9 L3 9.9Z" fill="#fff"/>', M), (W3, WH), ('<circle cx="4.5" cy="8.2" r=".7" fill="#fff"/>', INK)])
def skater(pose):                                     # hoodie, big jeans, guitar bag; seen from the side, going right
    P = [dict(hip=(17, 25), kf=(22, 30), ff=(24, 37), kb=(15, 31), fb=(13, 37), sh=(18, 14), hd=(20, 7.6), h1=(26, 20), h2=(11, 20)),
         dict(hip=(17, 24), kf=(22, 29.6), ff=(23, 37), kb=(12, 30), fb=(5, 38.4), sh=(19.4, 13.6), hd=(22, 7.6), h1=(25, 21), h2=(14, 21)),
         dict(hip=(17, 27), kf=(24, 28), ff=(24, 37), kb=(12, 30), fb=(12, 37), sh=(18, 17), hd=(20.6, 10.6), h1=(28, 17), h2=(8, 17)),
         dict(hip=(17, 21), kf=(24, 24), ff=(24, 30), kb=(13, 25), fb=(12, 32), sh=(18, 11), hd=(20, 5), h1=(28, 9), h2=(7, 10))][pose]
    l = lambda *p, w: f'<path d="M{" L".join(f"{a} {b}" for a, b in p)}" stroke="#fff" stroke-width="{w}" fill="none" stroke-linejoin="round" stroke-linecap="round"/>'
    hx, hy = P["hd"]; sx, sy = P["sh"]; px, py = P["hip"]; dy = -7 if pose == 3 else 0; tilt = -14 if pose == 3 else 0
    bag = f'<g transform="translate({sx-5.4} {sy+4}) rotate(24)"><path d="M-3.4 12 C-5.6 9 -4.4 5 -2.6 3 C-3.4 0 -1.6 -2 -1.3 -4 L-1.3 -13 L1.3 -13 L1.3 -4 C1.6 -2 3.4 0 2.6 3 C4.4 5 5.6 9 3.4 12 C1.6 14 -1.6 14 -3.4 12Z" fill="#fff"/></g>'
    seam = f'<g transform="translate({sx-5.4} {sy+4}) rotate(24)"><path d="M-1.5 9.6 C-2.6 7.6 -1.6 5.6 -.6 4.4 M0 -11 V-3" stroke="#fff" stroke-width=".9" fill="none"/></g>'
    deck = f'<g transform="translate(18 {39.4 + dy}) rotate({tilt})"><path d="M-14.5 -2.2 L-10 0 H10 L14.5 -2.2 L14.8 -.8 L10.6 1.6 H-10.6 L-14.8 -.8Z" fill="#fff"/></g>'; wh = f'<g transform="translate(18 {39.4 + dy}) rotate({tilt})"><circle cx="-8" cy="3" r="1.9" fill="#fff"/><circle cx="8" cy="3" r="1.9" fill="#fff"/></g>'
    L = [(l(P["sh"], P["h2"], w=4.4), G1), (bag, INK * .8 + M * .2), (seam, M), (l(P["hip"], P["kb"], P["fb"], w=6.4), G1), (l(P["hip"], P["kf"], P["ff"], w=6.6), G2), (l((sx, sy + 1.5), P["hip"], w=9.4), M), (l((sx + .6, sy + 1), P["h1"], w=4.6), M),
         (f'<circle cx="{hx-.4}" cy="{hy+1}" r="5" fill="#fff"/>', M), (f'<ellipse cx="{hx+1.6}" cy="{hy+1.2}" rx="3.2" ry="3.6" fill="#fff"/>', WH), (f'<path d="M{hx-1.6} {hy-1.6} C{hx} {hy-4} {hx+4} {hy-3.6} {hx+5} {hy-.4} L{hx+1} {hy-.2} L{hx-1} {hy+4} C{hx-2.4} {hy+2} {hx-2.6} {hy} {hx-1.6} {hy-1.6}Z" fill="#fff"/>', INK),
         (l((P["ff"][0] - .6, P["ff"][1] + .3), (P["ff"][0] + 2.6, P["ff"][1] + .6), w=3), WH), (l((P["fb"][0] - .6, P["fb"][1] + .3), (P["fb"][0] + 2.4, P["fb"][1] + .6), w=3), WH), (deck, M * .85 + INK * .15), (wh, WH)]
    return cutout(36, 46, L, .8)
STRIP = 640
def suburb():                                         # one long street, repeats after 640 px
    H0 = 46; r = np.random.default_rng(12); far, wall, roof, lit, trim, sign, signink = ([] for _ in range(7)); w = STRIP
    def house(x, k):
        W1 = r.integers(44, 58); h = r.integers(11, 14); y = H0 - h; wall.append(f'<rect x="{x}" y="{y}" width="{W1}" height="{h}"/>'); roof.append(f'<path d="M{x-3} {y+.6} L{x+7} {y-7} H{x+W1-9} L{x+W1+3} {y+.6}Z"/>')
        if k % 2: roof.append(f'<rect x="{x+12}" y="{y-11}" width="4" height="6"/>')
        gx = x + W1 - 19; trim.append("".join(f'<rect x="{gx}" y="{y+3+j*2.6}" width="15" height="1.4"/>' for j in range(3))); on = r.random() < .6
        (lit if on else trim).append(f'<rect x="{x+5}" y="{y+3.4}" width="7" height="4.6"/>'); (lit if r.random() < .5 else trim).append(f'<rect x="{x+16}" y="{y+3.4}" width="5" height="4.6"/>')
    for i, x in enumerate((8, 74, 304, 370, 570)): house(x, i)
    # strip mall: a flat roof, bright windows, a sign on a pole
    wall.append(f'<rect x="150" y="{H0-15}" width="112" height="15"/>'); roof.append(f'<rect x="148" y="{H0-18}" width="116" height="4"/>'); lit.append("".join(f'<rect x="{154+k*21}" y="{H0-10}" width="17" height="8"/>' for k in (0, 1, 3, 4))); trim.append(f'<rect x="{154+42}" y="{H0-10}" width="17" height="8"/>')
    sign.append(f'<rect x="266" y="{H0-37}" width="33" height="13"/>'); roof.append(f'<rect x="279" y="{H0-25}" width="3" height="25"/>')
    # water tower
    far.append(f'<path d="M448 {H0-40} C448 {H0-46} 478 {H0-46} 478 {H0-40} V{H0-31} C476 {H0-27} 450 {H0-27} 448 {H0-31}Z"/><path d="M451 {H0-28} L448 {H0} M463 {H0-28} V{H0} M475 {H0-28} L478 {H0} M450 {H0-16} H477" stroke="#fff" stroke-width="1.6"/>')
    img = np.ones((H0 * S, w * S, 3)) * INK; al = np.zeros((H0 * S, w * S)); g = lambda L: plate(f'<g fill="#fff">{"".join(L)}</g>', w, H0)
    ht = halftone(np.full((H0 * S, w * S), .45), 15, 45, .4)
    for L, col in ((far, INK * .62 + PAPER * .38), (wall, INK * .80 + PAPER * .20), (roof, INK * .55 + PAPER * .45), (trim, INK * .92 + PAPER * .08), (lit, M), (sign, WH)):
        m = g(L); c = np.ones_like(img) * col; 
        if L is wall: c = c * (1 - ht[..., None] * .55) + INK * ht[..., None] * .55
        img = img * (1 - m[..., None]) + c * m[..., None]; al = np.maximum(al, m)
    def put(txt, size, x, y, col, fnt="Nimbus Sans Narrow:bold"):
        m = text_mask(txt, face(fnt, size)); h, ww = m.shape; yy, xx = int(y * S), int(x * S); img[yy:yy+h, xx:xx+ww] = img[yy:yy+h, xx:xx+ww] * (1 - m[..., None]) + col * m[..., None]
    put("TACOS", 60, 268.5, H0 - 35, INK)
    # the woods
    t = scraggly(36 * S, 5); h, ww = t.shape; x0, y0 = int(506 * S), (H0 - 36) * S; img[y0:y0+h, x0:x0+ww] = img[y0:y0+h, x0:x0+ww] * (1 - t[..., None]) + PAPER * t[..., None]; al[y0:y0+h, x0:x0+ww] = np.maximum(al[y0:y0+h, x0:x0+ww], t)
    m = g([f'<rect x="534" y="{H0-15}" width="27" height="10"/><rect x="546.6" y="{H0-6}" width="1.6" height="6"/>']); img = img * (1 - m[..., None]) + WH * m[..., None]; al = np.maximum(al, m); put("the woods", 38, 535.5, H0 - 13, INK)
    return img, al
def poster_wires():
    img = np.ones((BH, BW, 3)) * INK; y, x = np.mgrid[0:BH, 0:BW]; d = np.hypot(x - 1090, y - 560); img = ink(img + 0, np.zeros((BH, BW)), M)
    moon = np.clip((250 - d) / 6 + .5, 0, 1); crater = noise((BH, BW), 70, 3); mm = halftone(np.clip(.95 - .5 * (crater > .56) - .25 * (x < 1010), 0, 1), 19, 45, .3) * moon; img = img * (1 - mm[..., None]) + M * mm[..., None]
    halo = halftone(np.clip(.42 - (d - 250) / 700, 0, .42) * (d > 250), 22, 45, .3); img = img * (1 - halo[..., None] * .55) + M * halo[..., None] * .55
    sag = lambda k, xx: 300 + k * 74 + ((xx - 820) / 1000) ** 2 * -90 + (xx - 720) * (.10 - .028 * k)
    for k in range(6): dl = np.abs(y - sag(k, x)); m = np.clip(4.6 - k * .15 - dl, 0, 1); img = img * (1 - m[..., None]) + PAPER * m[..., None]
    for k, bx, p in ((0, 470, 0), (0, 590, 1), (1, 980, 0), (2, 700, 0), (3, 1180, 1), (4, 850, 0), (2, 1290, 0), (5, 1010, 0), (3, 330, 0)):
        b, a = bird(p); z = 1.75 if p < 2 else 1.6; hh, ww = a.shape; im = Image.fromarray((np.dstack([b, a]).clip(0, 1) * 255).astype(np.uint8), "RGBA").resize((int(ww * z), int(hh * z)), Image.LANCZOS); q = np.asarray(im) / 255.0
        paste(img, Piece(q[..., :3], q[..., 3]), bx, sag(k, bx) - q.shape[0] / 2 + 10, 0)
    b, a = bird(2); im = Image.fromarray((np.dstack([b, a]).clip(0, 1) * 255).astype(np.uint8), "RGBA").resize((int(a.shape[1] * 2.2), int(a.shape[0] * 2.2)), Image.LANCZOS); q = np.asarray(im) / 255.0; paste(img, Piece(q[..., :3], q[..., 3]), 960, 130, 0)
    paste(img, title("wires", 320, 15, bg="paper", spot=M, turn=3), 57 * S, 26 * S, 0); return img
if __name__ == "__main__":
    def show(parts, w, h, bgc=INK * .8 + PAPER * .2):
        img = np.ones((h * S, w * S, 3)) * bgc; x = 2 * S
        for i, a in parts: hh, ww = a.shape; img[2*S:2*S+hh, x:x+ww] = img[2*S:2*S+hh, x:x+ww] * (1 - a[..., None]) + i * a[..., None]; x += ww + 2 * S
        return reduce(img).resize((w * 4, h * 4), 0)
    show([bird(k) for k in range(5)] + [bird(0, True)], 160, 26).save(f"{OUT}/x1.png"); show([skater(k) for k in range(4)], 160, 50).save(f"{OUT}/x2.png")
    i, a = suburb(); sheet = np.ones((50 * S * 2, 322 * S, 3)) * INK; sheet[:46*S, :320*S] = (sheet[:46*S, :320*S] * (1 - a[:, :320*S, None]) + i[:, :320*S] * a[:, :320*S, None]); sheet[50*S:96*S, :320*S] = i[:, 320*S:] * a[:, 320*S:, None] + INK * (1 - a[:, 320*S:, None]); reduce(sheet).resize((322 * 4, 400), 0).save(f"{OUT}/x3.png")
    reduce(poster_wires()).resize((960, 540), 0).save(f"{OUT}/x4.png")
