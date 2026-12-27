"""potholes: the skater without the board, the board on its own, and what is lying about on a bad road. And the foot for click."""
from wires_art import *
K = SPOT["ember"]; PL = SPOT["plum"]
l = lambda *p, w: f'<path d="M{" L".join(f"{a} {b}" for a, b in p)}" stroke="#fff" stroke-width="{w}" fill="none" stroke-linejoin="round" stroke-linecap="round"/>'
def body(P, col=M, w=40, h=44):                       # same person as in wires, any pose
    hx, hy = P["hd"]; sx, sy = P["sh"]; ba = P.get("bag", 24)
    T = f'transform="translate({sx-5.4} {sy+4}) rotate({ba})"'
    bag = f'<g {T}><path d="M-3.4 12 C-5.6 9 -4.4 5 -2.6 3 C-3.4 0 -1.6 -2 -1.3 -4 L-1.3 -13 L1.3 -13 L1.3 -4 C1.6 -2 3.4 0 2.6 3 C4.4 5 5.6 9 3.4 12 C1.6 14 -1.6 14 -3.4 12Z" fill="#fff"/></g>'
    seam = f'<g {T}><path d="M-1.5 9.6 C-2.6 7.6 -1.6 5.6 -.6 4.4 M0 -11 V-3" stroke="#fff" stroke-width=".9" fill="none"/></g>'
    hood = f'<g transform="rotate({P.get("nod", 0)} {hx} {hy})">'
    L = [(l(P["sh"], P["h2"], w=4.4), G1), (bag, INK * .8 + col * .2), (seam, col), (l(P["hip"], P["kb"], P["fb"], w=6.4), G1), (l(P["hip"], P["kf"], P["ff"], w=6.6), G2), (l((sx, sy + 1.5), P["hip"], w=9.4), col), (l((sx + .6, sy + 1), P["h1"], w=4.6), col),
         (hood + f'<circle cx="{hx-.4}" cy="{hy+1}" r="5" fill="#fff"/></g>', col), (hood + f'<ellipse cx="{hx+1.6}" cy="{hy+1.2}" rx="3.2" ry="3.6" fill="#fff"/></g>', WH), (hood + f'<path d="M{hx-1.6} {hy-1.6} C{hx} {hy-4} {hx+4} {hy-3.6} {hx+5} {hy-.4} L{hx+1} {hy-.2} L{hx-1} {hy+4} C{hx-2.4} {hy+2} {hx-2.6} {hy} {hx-1.6} {hy-1.6}Z" fill="#fff"/></g>', INK),
         (l((P["ff"][0] - .6, P["ff"][1] + .3), (P["ff"][0] + 2.6, P["ff"][1] + .6), w=3), WH), (l((P["fb"][0] - .6, P["fb"][1] + .3), (P["fb"][0] + 2.4, P["fb"][1] + .6), w=3), WH)]
    return cutout(w, h, L, .8)
BODY = [dict(hip=(18,26), kf=(23,31), ff=(25,38), kb=(16,32), fb=(14,38), sh=(19,15), hd=(21,8.6), h1=(27,21), h2=(12,21)),            # 0 roll
        dict(hip=(18,25), kf=(23,30.6), ff=(24,38), kb=(13,31), fb=(6,39.4), sh=(20.4,14.6), hd=(23,8.6), h1=(26,22), h2=(15,22)),      # 1 push
        dict(hip=(17,29), kf=(25,30), ff=(26,38), kb=(11,32), fb=(12,38), sh=(19,19), hd=(22,12.6), h1=(29,20), h2=(9,18)),             # 2 crouch
        dict(hip=(18,25), kf=(26,26), ff=(26,33), kb=(12,28), fb=(12,34), sh=(19,14), hd=(21,7.6), h1=(31,10), h2=(7,12)),              # 3 air
        dict(hip=(18,26), kf=(26,25), ff=(26,33), kb=(12,28), fb=(12,34), sh=(21,16), hd=(24,9.6), h1=(22,35), h2=(8,7)),               # 4 grab
        dict(hip=(16,24), kf=(24,27), ff=(25,37), kb=(10,29), fb=(12,37), sh=(18,13), hd=(20,6.6), h1=(30,12), h2=(5,12)),              # 5 grind
        dict(hip=(15,38), kf=(24,32), ff=(31,38), kb=(22,36), fb=(28,40), sh=(9,30), hd=(8,22), h1=(4,40), h2=(2,38), bag=-60, nod=-12)]  # 6 sitting in the road
def deck(k, col=K):                                   # 0 flat 1 on edge 2 upside down 3 other edge 4 end-on 5 nose up
    w, h = 34, 14; c = f'transform="translate(17 {6.4})' + (' rotate(-14)"' if k == 5 else '"'); D = "M-14.5 -2.2 L-10 0 H10 L14.5 -2.2 L14.8 -.8 L10.6 1.6 H-10.6 L-14.8 -.8Z"; W4 = '<circle cx="-8" cy="3" r="1.9" fill="#fff"/><circle cx="8" cy="3" r="1.9" fill="#fff"/>'
    if k in (0, 5): return cutout(w, h, [(f'<g {c}><path d="{D}" fill="#fff"/></g>', col * .85 + INK * .15), (f'<g {c}>{W4}</g>', WH)], .8)
    if k == 2: return cutout(w, h, [(f'<g transform="translate(17 7.6) scale(1 -1)"><path d="{D}" fill="#fff"/></g>', col), (f'<g transform="translate(17 7.6) scale(1 -1)">{W4}</g>', WH)], .8)
    if k == 4: return cutout(w, h, [('<rect x="13" y="5" width="8" height="2.6" rx="1" fill="#fff"/>', col), ('<circle cx="14.6" cy="9.4" r="1.9" fill="#fff"/><circle cx="19.4" cy="9.4" r="1.9" fill="#fff"/>', WH)], .8)
    f = 1 if k == 1 else -1; return cutout(w, h, [('<rect x="2.4" y="3.2" width="29.2" height="7.6" rx="3.8" fill="#fff"/>', col if k == 1 else INK * .5 + PAPER * .5), (f'<rect x="7" y="{7 - 1.2 + f * 1.2}" width="3.4" height="2.4" fill="#fff"/><rect x="23.6" y="{7 - 1.2 + f * 1.2}" width="3.4" height="2.4" fill="#fff"/>' + ('<path d="M13 5 L16 9 M16 5 L13 9 M18 5 V9" stroke="#fff" stroke-width=".9"/>' if k == 1 else ""), WH)], .8)
def hole(w, seed):                                    # seen at a low angle: a broken rim, black inside, an old patch around it
    r = np.random.default_rng(seed); h = 13; n = 22; cx, cy = w / 2, 6.6; pts = lambda rx, ry, j: " ".join(f"{cx + np.cos(a) * (rx + r.uniform(-j, j)):.1f},{cy + np.sin(a) * (ry + r.uniform(-j * .35, j * .35)):.1f}" for a in np.linspace(0, 2 * np.pi, n, endpoint=False))
    return cutout(w, h, [(f'<polygon points="{pts(w / 2 - 1.6, 5.4, 1.6)}" fill="#fff"/>', INK * .45 + PAPER * .55), (f'<polygon points="{pts(w / 2 - 4, 4.0, 1.5)}" fill="#fff"/>', INK), (f'<path d="M{cx - w * .26} {cy + 1.8} L{cx + w * .2} {cy + 2.4}" stroke="#fff" stroke-width=".8"/>', INK * .6 + PAPER * .4)], 0)
def hydrant(): return cutout(16, 22, [('<path d="M4.5 21 V9 C4.5 4.6 11.5 4.6 11.5 9 V21Z M3 19.4 H13 V21.4 H3Z M2.4 10.6 H13.6 V14 H2.4Z M7 2.6 H9 V5 H7Z" fill="#fff"/>', K), ('<circle cx="8" cy="12.3" r="1.7" fill="#fff"/><path d="M4.5 8.2 H11.5" stroke="#fff" stroke-width="1"/>', WH)])
def cone(): return cutout(18, 20, [('<path d="M7.6 2 H10.4 L14 17 H4Z M2 16.6 H16 V19 H2Z" fill="#fff"/>', K), ('<path d="M6.5 6.4 H11.5 L12.4 10 H5.6Z" fill="#fff"/>', WH)])
def sfry(): return cutout(8, 14, [('<path d="M2.2 1.6 L5.6 1.2 L6.0 12.6 L2.4 12.8Z" fill="#fff"/>', M), ('<path d="M2.2 1.6 L3.6 1.4 L3.9 12.7 L2.4 12.8Z" fill="#fff"/>', WH)], .8)
def barr(): return cutout(24, 17, [('<path d="M4 6 L2 16 M20 6 L22 16 M5 12 H19" stroke="#fff" stroke-width="1.8" stroke-linecap="round"/>', G1), ('<rect x="2" y="2.4" width="20" height="5.4" rx=".8" fill="#fff"/>', WH), ('<path d="M5 2.4 L8.5 2.4 L5.5 7.8 L2 7.8Z M12 2.4 L15.5 2.4 L12.5 7.8 L9 7.8Z M19 2.4 L22 2.4 L19.5 7.8 L16 7.8Z" fill="#fff"/>', K)], .8)
def cart(): return cutout(32, 27, [('<path d="M2 3.4 H6.4 L10 18.6 H27 M8 7.4 H30 L27.4 16 H9.6 M12.6 7.4 L13.6 16 M17.4 7.4 V16 M22 7.4 L21.6 16 M26 7.4 L25 16 M8.6 11.6 H28.6 M10 18.6 L8.4 21.4 H26" stroke="#fff" stroke-width="1.5" fill="none"/>', PAPER), ('<circle cx="11" cy="23.6" r="2" fill="#fff"/><circle cx="24" cy="23.6" r="2" fill="#fff"/>', G1), ('<path d="M1.4 3.4 H6" stroke="#fff" stroke-width="2.4"/>', K)])
def snow():                                           # what a plough leaves: a ramp
    y, x = np.mgrid[0:20 * S, 0:64 * S]; ed = 19 - 15.5 * np.clip(x / (46 * S), 0, 1) ** 1.35 + np.clip((x - 48 * S) / (12 * S), 0, 2) ** 1.5 * 16; ed = (ed + (noise((1, 64 * S), 14, 3)[0] - .5) * 2.2) * S; a = ((y > ed) & (y < 19.4 * S)).astype(float)
    rgb = np.ones((20 * S, 64 * S, 3)) * WH; g = halftone(np.clip((y - ed) / (17 * S) * .75 + (x > 47 * S) * .25, 0, .85), 13, 45, .4); rgb = rgb * (1 - g[..., None] * .62) + (INK * .4 + PAPER * .6) * g[..., None] * .62; rim = (np.abs(y - ed) < 5); rgb[rim & (a > 0)] = WH; return rgb, a
def rail(): return cutout(100, 20, [('<path d="M3 4 H97" stroke="#fff" stroke-width="3" stroke-linecap="round"/><path d="M12 4 V19 M88 4 V19 M50 4 V19" stroke="#fff" stroke-width="2.2"/>', G2), ('<path d="M4 3.2 H96" stroke="#fff" stroke-width=".9"/>', WH)])
def ledge(): return cutout(84, 19, [('<rect x="2" y="3" width="80" height="15" fill="#fff"/>', INK * .72 + PAPER * .28), ('<rect x="2" y="3" width="80" height="3" fill="#fff"/>', G2), ('<path d="M8 9.6 H22 M30 13 H50 M58 10 H76" stroke="#fff" stroke-width=".9"/>', INK)], 0)
def moon(R=21):
    n = (2 * R + 4) * S; y, x = np.mgrid[0:n, 0:n]; d = np.hypot(x - n / 2, y - n / 2); a = (d < R * S).astype(float); cr = noise((n, n), 34, 8); rgb = np.ones((n, n, 3)) * (INK * .28 + PAPER * .72); g = halftone(np.clip(.12 + .5 * (cr > .56) + .55 * np.clip((x - n * .55) / (n * .45), 0, 1), 0, .9), 17, 45, .35); return rgb * (1 - g[..., None] * .8) + (INK * .72 + PAPER * .28) * g[..., None] * .8, a
def up(p, z):
    b, a = p; q = np.asarray(Image.fromarray((np.dstack([b, a]).clip(0, 1) * 255).astype(np.uint8), "RGBA").resize((int(a.shape[1] * z), int(a.shape[0] * z)), Image.LANCZOS)) / 255.0; return Piece(q[..., :3], q[..., 3])
def poster_potholes():
    y, x = np.mgrid[0:BH, 0:BW]; img = np.ones((BH, BW, 3)) * INK; hz = 470
    sky = halftone(np.clip(.75 - np.abs(y - hz) / 380, 0, .75) * (y < hz), 22, 45, .3); img = img * (1 - sky[..., None] * .9) + K * sky[..., None] * .9
    i, a = suburb(); q = up((i[:, 60*S:300*S], a[:, 60*S:300*S]), 1.0); sil = Piece(np.ones_like(q.rgb) * INK, q.a); paste(img, sil, BW / 2, hz - 23 * S + 6, 0); lit = (q.rgb[..., 0] > .9) & (q.rgb[..., 2] < .55) & (q.a > .5); yy, xx = np.where(lit); img[yy + hz - 46 * S + 6, xx] = K
    road = (y > hz); img[road] = INK * .62 + PAPER * .38; gr = halftone(np.clip(.25 + (y - hz) / 900, 0, .7), 17, 20, .4) * road; img = ink(img, gr, INK, strength=.55)
    h, a = hole(120, 5); big = up((h, a), 1.75); paste(img, big, 640, 690, 0)
    p = np.ones((BH, BW, 3)); fig = up(body(BODY[3], K), 1.9); bd = up(deck(5), 1.9); paste(img, bd, 770, 560, 0); paste(img, fig, 796, 388, 0)
    # road sign
    s = S * 56; d = Image.new("L", (s, s)); ImageDraw.Draw(d).polygon([(s/2, 4), (s-4, s/2), (s/2, s-4), (4, s/2)], fill=255); m = np.asarray(d.filter(ImageFilter.GaussianBlur(1))) / 255.; rgb = np.ones((s, s, 3)) * K; inner = nd.binary_erosion(m > .5, iterations=9) & ~nd.binary_erosion(m > .5, iterations=15); rgb[inner] = INK
    for t, sz, yo in (("road work", 56, -34), ("since", 44, 14), ("1987", 58, 62)):
        q = text_mask(t, face("Nimbus Sans Narrow:bold", sz)); hh, ww = q.shape; r0, c0 = int(s / 2 + yo - hh / 2), int(s / 2 - ww / 2); rgb[r0:r0+hh, c0:c0+ww] = rgb[r0:r0+hh, c0:c0+ww] * (1 - q[..., None]) + INK * q[..., None]
    img[330:780, 1216:1230] = G2; paste(img, Piece(rgb, m), 1222, 330, 0)
    paste(img, title("potholes", 236, 19, bg="paper", spot=K, turn=-3), 60 * S, 20 * S, 0); return img
def foot(pose):                                       # a canvas high-top, heel on the floor; pose 1 = toe down
    a = [-17, 0][pose]; w, h = 96, 84; T = f'transform="rotate({a} 24 72)"'
    leg = '<path d="M14 -4 L46 -4 L45 30 L15 30Z" fill="#fff"/>'; cuff = '<path d="M12 22 H48 V31 H12Z" fill="#fff"/>'
    up_ = f'<g {T}><path d="M16 26 C18 40 15 52 14 64 H84 C86 56 78 51 68 49 C58 47 52 42 47 34 L45 26Z" fill="#fff"/></g>'; sole = f'<g {T}><path d="M12 63 H86 C89 66 88 72 85 73 H14 C11 72 10.6 66 12 63Z" fill="#fff"/></g>'; stripe = f'<g {T}><path d="M12.6 68.6 H87" stroke="#fff" stroke-width="1.6"/></g>'
    cap = f'<g {T}><path d="M70 49.6 C80 51.6 86.4 56 84.6 63.4 H66 C64.6 58 66 52 70 49.6Z" fill="#fff"/></g>'; lace = f'<g {T} stroke="#fff" stroke-width="2.2" fill="none">' + "".join(f'<path d="M{44 + k * 5.2} {33 + k * 5 - (k > 2) * 1.6} l8 -4.6"/>' for k in range(4)) + '</g>'; eye = f'<g {T} fill="#fff"><circle cx="29" cy="44" r="7.4"/></g>'; star = f'<g {T}><path d="M24.4 44 q2.4 -4.6 4.6 0 t4.6 0" stroke="#fff" stroke-width="1.8" fill="none"/></g>'
    return cutout(w, h, [(leg, INK * .5 + PAPER * .5), (cuff, INK * .3 + PAPER * .7), (up_, PL), (cap, WH), (sole, WH), (stripe, INK), (lace, WH), (eye, WH), (star, INK)], 1.4)
def poster_click():
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 44, dirt=.07); c = (560, 700); ring = np.hypot(x - c[0] - 250, (y - c[1]) * 1.5)
    img = ink(img, halftone(np.clip(.62 - ring / 1500, 0, 1) * (np.sin(ring / 34) > 0), 20, 30, .3), PL, strength=.75); paste(img, up(foot(1), 1.5), 640, 480, 0)
    img[742:] = INK; paste(img, title("click", 310, 23, turn=-4), 186 * S, 28 * S, .5); return img
if __name__ == "__main__":
    def show(parts, w, h, n, z=4, bgc=INK * .8 + PAPER * .2):
        img = np.ones((h * S, w * S, 3)) * bgc; X = 2 * S
        for i, a in parts: hh, ww = a.shape; img[2*S:2*S+hh, X:X+ww] = img[2*S:2*S+hh, X:X+ww] * (1 - a[..., None]) + i * a[..., None]; X += ww + 2 * S
        reduce(img).resize((w * z, h * z), 0).save(f"{OUT}/{n}")
    show([body(p) for p in BODY], 300, 48, "y1.png"); show([deck(k) for k in range(6)] + [hydrant(), cone()], 300, 26, "y2.png"); show([hole(30, 1), hole(46, 2), cart(), snow(), rail()], 300, 30, "y3.png"); show([ledge(), foot(0), foot(1)], 300, 88, "y4.png")
    reduce(poster_potholes()).resize((600, 338), 0).save(f"{OUT}/y5.png"); reduce(poster_click()).resize((600, 338), 0).save(f"{OUT}/y6.png")
