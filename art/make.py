# /// script
# dependencies = ["numpy", "scipy", "pillow"]
# ///
"""All the printed matter: uv run make.py -> ../src/art.h and a proof sheet in $OUT"""
from pack import *; from letters import *; from boot import sheet, label; from tree import scraggly
from posters import *
from wires_art import *
from skate_art import *
from more_art import *
E = SPOT["ember"]; fast = "fast" in __import__("sys").argv
face_c("TYPE", "Nimbus Mono PS:bold", 12, extra=-.2); face_c("HEAD", "Nimbus Sans Narrow:bold", 21); face_c("BIG", "Nimbus Sans Narrow:bold", 40)
art("A_BOOT", sheet(), E)
pos, x = [], 13.0
for i, (p, t, dy, w) in enumerate(letters()):
    for k, dt in enumerate((0, 1.6, -1.5)): piece(f"A_L{i}{k}", p.turn(t + dt), E)
    pos.append((round(x + w / 2), 53 + dy)); x += w - 1.6
out.append("static const Art *const A_LETTER[7][3] = {" + ",".join("{" + ",".join(f"&A_L{i}{k}" for k in range(3)) + "}" for i in range(7)) + "};\nstatic const int16_t LETTER_AT[7][2] = {" + ",".join("{%d,%d}" % p for p in pos) + "};\n")
piece("A_ONE", label("no. 1 of 1", 66, seed=3, pad=14).turn(-3), E)
# chord names: A..G, cut from different things
CH = [("A", "Nimbus Sans Narrow:bold", "ink", "white", None), ("B", "C059:bold:italic", "paper", "both", "lines"), ("C", "Monaspace Xenon:weight=205", "white", "ink", "tab"), ("D", "URW Bookman:demibold", "spot", "ink", None),
      ("E", "Geist:weight=210", "white", "ink", None), ("F", "Monaspace Xenon:weight=205", "ink", "spot", None), ("G", "URW Bookman:demibold:italic", "paper", "paper", "board")]
for i, (c, f, bg, fg, tx) in enumerate(CH): piece(f"A_C{c}", letter(c, f, 40, 46, bg, fg, 200 + i, E, tx, .76).turn((-1) ** i * 3), E)
out.append("static const Art *const A_CHORD[7] = {" + ",".join(f"&A_C{c}" for c in "ABCDEFG") + "};\n")
def blank(seed):                                      # an unprinted sheet: copier grime at the edges, one staple
    y, x = np.mgrid[0:BH, 0:BW]; img = paper((BH, BW), seed, dirt=.06); e = np.minimum.reduce([x, y, BW - x, BH - y]); return ink(img, halftone(np.clip(.34 - e / 60, 0, 1) * (noise((BH, BW), 200, seed) > .45), 15, 45, .4), INK, strength=.8)
art("A_SHEET", blank(31), E); art("A_P_CHORDS", guitar(), E); art("A_GUTS", guts(), E); g = guts(); paste(g, title("guts", 330, 12, turn=4), 176 * S, 40 * S, .5); art("A_P_GUTS", g, E); M = SPOT["marigold"]
for k in range(5): art(f"A_BIRD{k}", bird(k)[0], M, bird(k)[1])
art("A_BIRDHOT", *(lambda b: (b[0], M, b[1]))(bird(0, True)))
for k in range(4): art(f"A_SKATE{k}", *(lambda b: (b[0], M, b[1]))(skater(k)))
art("A_STREET", *(lambda b: (b[0], M, b[1]))(suburb())); art("A_P_WIRES", poster_wires(), M)
A = lambda n, p, sp: art(n, p[0], sp, p[1])
for k, b in enumerate(BODY): A(f"A_BODY{k}", body(b, K), K)
for k in range(6): A(f"A_DECK{k}", deck(k), K)
A("A_HOLE0", hole(30, 1), K); A("A_HOLE1", hole(42, 2), K); A("A_HOLE2", hole(56, 3), K); A("A_HYDRANT", hydrant(), K); A("A_CONE", cone(), K); A("A_CART", cart(), K); A("A_SNOW", snow(), K); A("A_RAIL", rail(), K); A("A_LEDGE", ledge(), K); A("A_SFRY", sfry(), "all"); A("A_BARR", barr(), K)
A("A_MOON", moon(), K); A("A_FOOT0", foot(0), PL); A("A_FOOT1", foot(1), PL); art("A_P_HOLES", poster_potholes(), K); art("A_P_CLICK", poster_click(), PL)
for k in range(5): A(f"A_DUEL{k}", duel(k, BL), "all"); A(f"A_DUELB{k}", duel(k, PL), "all"); A(f"A_ASK{k}", oracle(k), "all")
A("A_FRY", fry(), "all"); A("A_CAP", cap(), "all"); A("A_LEAF", leaf(), "all"); art("A_P_FRY", poster_fry(), "all"); art("A_P_ASK", poster_ask(), "all"); art("A_P_BEATS", poster_beats(), M)
AB = alphabet()
for i, q in enumerate(AB): piece(f"A_Z{chr(65 + i)}", q, E)
out.append("static const Art *const A_ABC[26] = {" + ",".join(f"&A_Z{chr(65 + i)}" for i in range(26)) + "};\n")
A("A_BURST", starburst(), E); A("A_EYE", eye(), E); A("A_STRIP", strip(), E); A("A_BIT", board_bit(), E); A("A_HAND", hand(), E); art("A_P_ZINE", poster_zine(AB), "all")
t_ = scraggly(44 * S, 5); A("A_TREE", (np.ones((*t_.shape, 3)) * INK, nd.gaussian_filter(t_, 1.2)), E)
art("A_P_TUNER", poster_tuner(), BL)
art("A_P_SAMPLER", poster_sampler(), E)
art("A_P_README", poster_readme(), M)
write("../src/art.h", f"{OUT}/proof.png")
