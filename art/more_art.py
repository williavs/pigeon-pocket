"""fry: two pigeons, one fry. ask: the pigeon knows. beats: a page of stamps. zine: everything as stickers, and a whole alphabet cut out."""
from skate_art import *
BL = SPOT["blue"]
def cutz(w, h, layers, z, fringe=1.0): return cutout(int(w * z + .5), int(h * z + .5), [(f'<g transform="scale({z})">{b}</g>', c) for b, c in layers], fringe)
def duel(pose, neck, z=3.1):                          # 0 waiting 1 leaning in 2 pecking the ground 3 pleased with itself 4 looking at you; faces right, mirrored in code when packed
    hx, hy = [(15, 6), (17.6, 6.6), (20.4, 14.4), (13.4, 4.2), (14.6, 5.6)][pose]; w, h = 26, 21; B = G2
    L = [(f'<path d="M1 14.4 L8 8 C11 5.6 14 6 16 8.6 C17.4 12 14 16.2 9.6 15.8 L3.4 15.8Z" fill="#fff"/>', B), (f'<path d="M13 8.4 L{hx} {hy}" stroke="#fff" stroke-width="5" stroke-linecap="round"/>', neck), (f'<circle cx="{hx}" cy="{hy}" r="2.9" fill="#fff"/>', B), ('<path d="M4 13.6 C6.4 9.6 10 9 12.6 10.6 C11.4 13.8 8 14.6 4 13.6Z" fill="#fff"/>', G1), ('<path d="M6.6 12.6 L11 11 M7.4 13.8 L11.4 12.4" stroke="#fff" stroke-width=".6"/>', INK)]
    if pose == 2: L += [(f'<path d="M{hx+1} {hy+1.4} L{hx+2.6} {hy+4.6} L{hx+2.8} {hy+.6}Z" fill="#fff"/>', K)]
    elif pose == 4: L += [(f'<path d="M{hx-.9} {hy+.6} L{hx} {hy+3} L{hx+.9} {hy+.6}Z" fill="#fff"/>', K)]
    else: L += [(f'<path d="M{hx+2.3} {hy-.7} L{hx+5.4} {hy+.5} L{hx+2.2} {hy+1.2}Z" fill="#fff"/>', K)]
    eye = [(.9, -.6)] if pose != 4 else [(-1.3, -.5), (1.3, -.5)]
    for ex, ey in eye: L += [(f'<circle cx="{hx+ex}" cy="{hy+ey}" r="1.15" fill="#fff"/>', K), (f'<circle cx="{hx+ex}" cy="{hy+ey}" r=".62" fill="#fff"/>', INK)]
    if pose == 3: L += [(f'<path d="M{hx-.4} {hy-1.2} H{hx+2.2}" stroke="#fff" stroke-width=".9"/>', INK)]
    L += [('<path d="M8.6 15.6 V19.6 M11.6 15.6 V19.6 M7.6 19.6 H10.6 M10.8 19.6 H13.8" stroke="#fff" stroke-width=".9"/>', K)]
    return cutz(w, h, L, z)
def flip(p): return p[0][:, ::-1], p[1][:, ::-1]
def fry(): return cutz(8, 22, [('<path d="M2 2 L5.6 1.4 L6.4 20 L2.6 20.6Z" fill="#fff"/>', M), ('<path d="M2 2 L3.4 1.8 L4 20.4 L2.6 20.6Z" fill="#fff"/>', WH)], 1.35)
def cap(): return cutz(18, 9, [('<path d="M1.4 7.4 L3 2 H15 L16.6 7.4Z" fill="#fff"/>', G2), ('<path d="M4.4 7.4 V3 M7.4 7.4 V3 M10.4 7.4 V3 M13.4 7.4 V3" stroke="#fff" stroke-width=".9"/>', INK)], 1.2)
def leaf(): return cutz(18, 16, [('<path d="M9 1 L11 5 L15 3.6 L13.6 8 L17 10 L11 11.4 L9 15 L7 11.4 L1 10 L4.4 8 L3 3.6 L7 5Z" fill="#fff"/>', PL), ('<path d="M9 3 V15" stroke="#fff" stroke-width=".8"/>', INK)], 1.2)
def oracle(pose):                                     # the front of a pigeon, very close. 0 plain 1 head left 2 head right 3 eyes shut 4 speaking
    a = [0, -17, 17, 0, 0][pose]; w, h = 100, 104; H = f'transform="rotate({a} 50 50)"'
    L = [('<path d="M22 104 C16 74 28 52 50 50 C72 52 84 74 78 104Z" fill="#fff"/>', G2), ('<path d="M24 92 C20 74 26 62 34 58 C34 76 32 90 28 104 H22Z M76 92 C80 74 74 62 66 58 C66 76 68 90 72 104 H78Z" fill="#fff"/>', G1), ('<path d="M36 52 C38 66 62 66 64 52 C62 44 38 44 36 52Z" fill="#fff"/>', BL), (f'<g {H}><path d="M30 32 C30 14 70 14 70 32 C70 46 64 56 50 56 C36 56 30 46 30 32Z" fill="#fff"/></g>', G2)]
    if pose == 3: L += [(f'<g {H}><path d="M30.6 32 q6 5 11.6 0 M57.8 32 q6 5 11.6 0" stroke="#fff" stroke-width="2.6" fill="none"/></g>', INK)]
    else: L += [(f'<g {H}><circle cx="36.4" cy="31" r="7.4" fill="#fff"/><circle cx="63.6" cy="31" r="7.4" fill="#fff"/></g>', K), (f'<g {H}><circle cx="36.4" cy="31" r="4" fill="#fff"/><circle cx="63.6" cy="31" r="4" fill="#fff"/></g>', INK), (f'<g {H}><circle cx="37.8" cy="29.4" r="1.3" fill="#fff"/><circle cx="65" cy="29.4" r="1.3" fill="#fff"/></g>', WH)]
    L += [(f'<g {H}><path d="M44 35 C46 31 54 31 56 35 C54 38 46 38 44 35Z" fill="#fff"/></g>', WH)]
    L += [(f'<g {H}><path d="M45 37 L50 {44 if pose == 4 else 50} L55 37Z" fill="#fff"/></g>', INK)] + ([(f'<g {H}><path d="M46.4 46 L50 53 L53.6 46Z" fill="#fff"/></g>', INK)] if pose == 4 else [])
    return cutout(w, h, L, 1.4)
def alphabet():                                       # 26 small cut-outs, no two neighbours alike
    FN = ["Nimbus Sans Narrow:bold", "C059:bold:italic", "Monaspace Xenon:weight=205", "URW Bookman:demibold", "Geist:weight=210", "C059:bold"]; ST = [("ink", "white", None), ("white", "ink", None), ("spot", "ink", None), ("paper", "ink", "lines"), ("white", "ink", "tab"), ("ink", "spot", None), ("paper", "ink", None)]; out = []
    for i in range(26):
        c = chr(65 + i); low = i in (0, 4, 6, 17, 13, 24, 1, 10); bg, fg, tx = ST[(i * 3 + i // 7) % 7]; wide = c in "MW"
        out.append(letter(c.lower() if low else c, FN[(i * 5 + i // 6) % 6], 27 if wide else 15 if c == "I" else 21, 24 if low and c.lower() in "aenr" else 28, bg, fg, 400 + i, E, tx, .74).turn((-1) ** i * (2 + i % 4)))
    return out
def starburst(): return cutout(44, 44, [('<path d="' + "M" + " L".join(f"{22 + (20 if k % 2 else 12.5) * np.cos(k * np.pi / 13):.1f} {22 + (20 if k % 2 else 12.5) * np.sin(k * np.pi / 13):.1f}" for k in range(26)) + 'Z" fill="#fff"/>', K)], .6)
def eye(): return cutout(46, 28, [('<path d="M2 14 C12 1 34 1 44 14 C34 27 12 27 2 14Z" fill="#fff"/>', WH), ('<circle cx="23" cy="14" r="9" fill="#fff"/>', K), ('<circle cx="23" cy="14" r="4.6" fill="#fff"/>', INK), ('<circle cx="25" cy="11.6" r="1.6" fill="#fff"/>', WH)])
def strip(): 
    a = torn(13 * S, 60 * S, 77, 16); g = halftone(np.tile(np.linspace(.15, .8, 60 * S), (13 * S, 1)), 17, 45, .35); return ink(np.ones((13 * S, 60 * S, 3)) * WH, g, K), a
def board_bit(): g = photo(BOARD, (880, 860, 1500, 1280), (56 * S, 38 * S), .8); a, M_ = cut(56 * S, 38 * S, 9); rgb = np.ones((*a.shape, 3)) * PAPER; f = np.zeros(a.shape); f[M_:M_+38*S, M_:M_+56*S] = halftone(g * 1.05, 12, 45, .6) * .5 + g * .5; return ink(rgb, toner(f, 4, .02, 8), INK), a
def hand(): return cutout(46, 26, [('<path d="M44 8 H30 C28 4 20 2 16 5 L3 7.6 C0 8.6 .6 12.4 4 12 L16 11 C15 13 16 15 18 15.4 C17 17.4 18 19.4 20 19.6 C20 21.6 21.6 23 24 23 H44Z" fill="#fff"/>', WH), ('<path d="M18 15.4 H25 M20 19.6 H26 M16 11 H25" stroke="#fff" stroke-width="1.4"/>', INK), ('<path d="M40 5 H46 V26 H40Z" fill="#fff"/>', K)])
def zinebg(): return paper((BH, BW), 8)
def poster_fry():
    y, x = np.mgrid[0:BH, 0:BW]; img = np.ones((BH, BW, 3)) * PAPER; r = halftone(np.clip(.7 - np.hypot(x - 720, y - 430) / 900, 0, 1), 24, 30, .3); img = ink(img, np.ones((BH, BW)) * (x < 720), INK); img = np.where(((x < 720) & (r > .5))[..., None], K, img); img = np.where(((x >= 720) & (r > .5))[..., None], K, img); img[700:] = INK * .7 + PAPER * .3
    paste(img, up(duel(1, BL), 1.6), 330, 510, 0); paste(img, up(flip(duel(1, PL)), 1.6), 1110, 510, 0); q = up(fry(), 2.0).turn(-14); paste(img, q, 720, 300, 0); paste(img, title("fry", 330, 41, bg="paper", spot=K, turn=-4), 48 * S, 26 * S, .4); return img
def poster_ask():
    y, x = np.mgrid[0:BH, 0:BW]; img = np.ones((BH, BW, 3)) * INK; an = np.arctan2(y - 420, x - 860); ray = (np.sin(an * 14) > 0) * np.clip(np.hypot(x - 860, y - 420) / 900, .2, 1); g = halftone(ray * .8, 22, 45, .3); img = img * (1 - g[..., None]) + BL * g[..., None]
    paste(img, up(oracle(0), 1.35), 880, 470, 0); paste(img, title("ask", 340, 43, bg="paper", spot=BL, turn=-5), 52 * S, 28 * S, .4); return img
def poster_beats():
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 51, dirt=.06); r = np.random.default_rng(6); pat = ["x...x...x...x...", "....x.......x..x", "x.x.x.x.x.x.x.x.", "..x..x.x..x..x.."]
    for j, p in enumerate(pat):
        for i, c in enumerate(p):
            cx, cy = 60 + i * 88, 400 + j * 104
            if c == "x": m = np.clip((36 - np.hypot(x - cx - r.uniform(-4, 4), (y - cy) * r.uniform(.94, 1.06))) / 3, 0, 1); m = toner(m, i + j * 9, .10); img = ink(img, m, M, 7, 5) if (i + j) % 3 == 0 else img; img = ink(img, m, INK)
            else: m = np.clip((7 - np.hypot(x - cx, y - cy)) / 3, 0, 1); img = ink(img, m * .6, INK)
    paste(img, title("beats", 330, 47, turn=3), 66 * S, 27 * S, .5); return img
def poster_zine(ab):
    img = paper((BH, BW), 61, dirt=.08); s = 1
    for p, xx, yy, z in ((Piece(*board_bit()), 1090, 560, 1.7), (Piece(*starburst()), 1160, 210, 1.7), (Piece(*eye()), 1150, 212, 1.3), (Piece(*strip()), 300, 660, 2.2), (up(cone(), 1.5), 860, 620, 1), (Piece(*hand()), 620, 610, 1.8), (up(duel(4, PL), .9), 900, 330, 1)):
        if z != 1: p = up((p.rgb, p.a), z)
        paste(img, p.turn(int(rng.integers(-14, 14))), xx, yy, .4)
    X = 60
    for c, sd in zip("zine", (3, 1, 2, 4)): p = ab[ord(c) - 97]; p = up((p.rgb, p.a), 1.75).turn(int((-1) ** sd * 4)); X += p.a.shape[1] / 2 - 22; paste(img, p, X, 190 + (-1) ** sd * 12, .5); X += p.a.shape[1] / 2 - 22
    return img
def poster_tuner():                                   # the head of a guitar, one peg being turned
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 71, dirt=.07); img = ink(img, halftone(np.clip(.6 - np.hypot(x - 980, y - 380) / 900, 0, 1), 24, 25, .35), BL, strength=.8)
    T = 'transform="translate(156 66) rotate(-78) scale(1.25)"'; hd = svg(f'<g {T}><path d="M-9 120 L-10 38 C-16 32 -18 24 -16 14 L-19 -34 C-14 -44 -6 -38 0 -44 C6 -38 14 -44 19 -34 L16 14 C18 24 16 32 10 38 L9 120Z" fill="#fff"/></g>')
    sh = nd.shift(hd, (24, 16), order=1); img = ink(img, halftone(sh * .7, 17, 45, .4) * (1 - hd), INK); img = img * (1 - hd[..., None]) + INK * hd[..., None]
    def g(b): return svg(f'<g {T}>{b}</g>')
    P = [(-1, -26), (-1, -10), (-1, 6), (1, -26), (1, -10), (1, 6)]
    for i, (sd, py) in enumerate(P):
        col = BL if i == 4 else G2; k = 1.35 if i == 4 else 1; m = g(f'<path d="M{sd*14} {py-1.4} H{sd*25} V{py+1.4} H{sd*14}Z" fill="#fff"/><ellipse cx="{sd*29}" cy="{py}" rx="{5.4*k}" ry="{4.4*k}" fill="#fff"/>'); e = np.clip(nd.gaussian_filter(nd.binary_dilation(m > .5, iterations=6).astype(float), 1), 0, 1); img = img * (1 - e[..., None]) + INK * e[..., None]; img = img * (1 - m[..., None]) + col * m[..., None]
        q = g(f'<circle cx="{sd*8.6}" cy="{py}" r="3.4" fill="#fff"/>'); img = img * (1 - q[..., None]) + WH * q[..., None]; q = g(f'<circle cx="{sd*8.6}" cy="{py}" r="1.3" fill="#fff"/>'); img = img * (1 - q[..., None]) + INK * q[..., None]
    st = g("".join(f'<path d="M{sd*8.6} {py} L{(-5 + 2*j)} 37 L{(-5 + 2*j)} 120" stroke="#fff" stroke-width=".9" fill="none"/>' for j, (sd, py) in enumerate([P[2], P[1], P[0], P[3], P[4], P[5]]))); img = img * (1 - st[..., None]) + WH * st[..., None]
    nut = g('<rect x="-9.6" y="36" width="19.2" height="3" fill="#fff"/>'); img = img * (1 - nut[..., None]) + WH * nut[..., None]; a = g('<path d="M38 -22 C48 -16 48 -4 38 2 M38 2 L44.5 1 M38 2 L40.6 -4.6" stroke="#fff" stroke-width="2.6" fill="none" stroke-linecap="round"/>'); img = ink(img, a, INK)
    paste(img, title("tuner", 320, 53, turn=4), 60 * S, 28 * S, .5); return img
def poster_sampler():                                 # cut-paper waveform taped down + red-ink rec dot
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 79, dirt=.07); r = np.random.default_rng(19)
    img = ink(img, halftone(np.clip(.55 - np.hypot(x - 1020, y - 540) / 860, 0, 1), 24, 30, .35), E, strength=.6)
    # dark halftone strip behind waveform
    strip_m = ((y > 395) & (y < 715) & (x > 55) & (x < 1385)).astype(float)
    strip_m *= torn(BH, BW, 83, 18)
    img = ink(img, halftone(strip_m * .85, 16, 45, .4), INK, strength=.9)
    # cut-paper waveform silhouette across the strip
    xs = np.arange(BW)
    env = np.exp(-((xs - 340) / 140) ** 2) * 115 + np.exp(-((xs - 680) / 190) ** 2) * 130 + np.exp(-((xs - 1060) / 150) ** 2) * 105 + 14
    jag = np.abs(np.sin(xs * .045) * .55 + np.sin(xs * .113 + 1.1) * .35 + np.sin(xs * .23 + .4) * .20)
    hh = np.clip(env * (.32 + .68 * jag), 6, 138)
    wf = ((np.abs(y - 555) < hh[None, :]) & (x > 95) & (x < 1345)).astype(float)
    wf_sh = nd.shift(wf, (14, 16), order=1)
    img = ink(img, wf_sh, E, strength=.95)
    img = img * (1 - wf[..., None]) + WHITE_ * wf[..., None]
    wf_e = np.clip(nd.binary_dilation(wf > .5, iterations=6).astype(float) - wf, 0, 1)
    img = ink(img, wf_e, INK)
    # red-ink rec badge in top right
    rec_d = np.clip((48 - np.hypot(x - 1235, y - 185)) / 4, 0, 1)
    img = ink(img, toner(rec_d, 11, .06), E, 6, 4)
    paste(img, title("sampler", 280, 61, turn=-3), 88 * S, 26 * S, .5); return img
def poster_readme():                                  # a hand that means it
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), 91, dirt=.07); an = np.arctan2(y - 560, x - 360); img = ink(img, halftone(np.clip(.62 - np.hypot(x - 360, y - 560) / 1700, 0, 1) * (np.sin(an * 18) > 0), 22, 30, .35), M, strength=.9)
    paste(img, up(hand(), 3.0), 1010, 560, .4); paste(img, title("read me", 330, 67, turn=-3), 100 * S, 30 * S, .5); return img
if __name__ == "__main__":
    def show(parts, w, h, n, z=4, bgc=INK * .7 + PAPER * .3):
        img = np.ones((h * S, w * S, 3)) * bgc; X = Y = 2 * S; rh = 0
        for i, a in parts:
            hh, ww = a.shape
            if X + ww > w * S: X, Y, rh = 2 * S, Y + rh + S, 0
            img[Y:Y+hh, X:X+ww] = img[Y:Y+hh, X:X+ww] * (1 - a[..., None]) + i * a[..., None]; X += ww + 2 * S; rh = max(rh, hh)
        reduce(img).resize((w * z, h * z), 0).save(f"{OUT}/{n}")
    ab = alphabet(); show([duel(k, BL if k % 2 else PL) for k in range(5)] + [fry(), cap(), leaf()], 520, 76, "q1.png", 3); show([oracle(k) for k in range(5)][:4], 520, 110, "q2.png", 3); show([(p.rgb, p.a) for p in ab], 520, 160, "q3.png", 3); show([starburst(), eye(), strip(), board_bit(), hand()], 520, 62, "q4.png", 3)
    for n, f in (("q5", poster_fry), ("q6", poster_ask), ("q7", poster_beats), ("q8", lambda: poster_zine(ab))): reduce(f()).resize((780, 439), 0).save(f"{OUT}/{n}.png")
