"""The chords as players know them: open shapes first, then the movable E, A and D forms up the neck. Every shape is checked note by
note against the chord's formula. Writes ../src/chordbook.h. Run: python3 chords.py"""
O = [40, 45, 50, 55, 59, 64]; ROOTS = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
KINDS = [("", "major", (0,4,7), ()), ("m", "minor", (0,3,7), ()), ("7", "seventh", (0,4,7,10), (7,)), ("m7", "minor 7", (0,3,7,10), (7,)), ("maj7", "major 7", (0,4,7,11), (7,)), ("5", "power", (0,7), ()),
         ("sus2", "sus 2", (0,2,7), ()), ("sus4", "sus 4", (0,5,7), ()), ("add9", "add 9", (0,2,4,7), (7,)), ("6", "sixth", (0,4,7,9), (7,)), ("9", "ninth", (0,2,4,7,10), (7,)), ("m9", "minor 9", (0,2,3,7,10), (7,)), ("dim", "diminished", (0,3,6), ()), ("aug", "augmented", (0,4,8), ())]
def fingers(f):                                      # -> list of finger per string (0 = none) or None if a hand cannot do it
    held = [(x, s) for s, x in enumerate(f) if x > 0]
    if not held: return [0] * 6
    lo = min(held)[0]; low = [s for x, s in held if x == lo]; out = [0] * 6; n = 0; rest = held
    if len(low) > 1 and all(f[s] != 0 for s in range(low[0], 6)) and (len(held) > 4 or low[-1] - low[0] > 2 or f[low[0]:].count(lo) > 2 and lo > 2 or len(held) == 4 and low[-1] == 5 and lo != 0 and low[0] <= 1):
        for s in low: out[s] = 1
        n = 1; rest = [h for h in held if h[0] != lo]
    many = n + len(rest) > 4; prev = None                # too many notes for the hand: one finger lies flat over neighbours on the same fret
    for x, s in sorted(rest):
        if not (many and prev and prev == (x, s - 1)): n += 1
        out[s] = n; prev = (x, s)
    return out if n <= 4 else None
N = None
# forms: frets relative to the root fret on string 6 / 5 / 4; N = not played
E_ = {"": (0,2,2,1,0,0), "m": (0,2,2,0,0,0), "7": (0,2,0,1,0,0), "m7": (0,2,0,0,0,0), "maj7": (0,N,1,1,0,N), "5": (0,2,2,N,N,N), "sus4": (0,2,2,2,0,0), "9": (0,2,0,1,0,2), "m9": (0,2,0,0,0,2)}
A_ = {"": (N,0,2,2,2,0), "m": (N,0,2,2,1,0), "7": (N,0,2,0,2,0), "m7": (N,0,2,0,1,0), "maj7": (N,0,2,1,2,0), "5": (N,0,2,2,N,N), "sus2": (N,0,2,2,0,0), "sus4": (N,0,2,2,3,0), "6": (N,0,2,2,2,2), "9": (N,0,-1,0,0,0), "m9": (N,0,-2,0,0,N), "dim": (N,0,1,2,1,N), "aug": (N,0,-1,-2,-2,N), "add9": (N,0,-1,-3,0,N)}
D_ = {"": (N,N,0,2,3,2), "m": (N,N,0,2,3,1), "7": (N,N,0,2,1,2), "m7": (N,N,0,2,1,1), "maj7": (N,N,0,2,2,2), "5": (N,N,0,2,3,N), "sus2": (N,N,0,2,3,0), "sus4": (N,N,0,2,3,3), "6": (N,N,0,2,0,2), "dim": (N,N,0,1,3,1), "aug": (N,N,0,3,3,2), "add9": (N,N,0,-1,-2,0)}
OPEN = {"C":"x32010","D":"xx0232","E":"022100","F":"133211","G":"320003","A":"x02220","B":"x24442","Dm":"xx0231","Em":"022000","Am":"x02210","Fm":"133111","C7":"x32310","D7":"xx0212","E7":"020100","G7":"320001","A7":"x02020","B7":"x21202",
 "Dm7":"xx0211","Em7":"022030","Am7":"x02010","Bm7":"x20202","Cmaj7":"x32000","Dmaj7":"xx0222","Emaj7":"021100","Fmaj7":"xx3210","Gmaj7":"320002","Amaj7":"x02120","E5":"022xxx","A5":"x022xx","D5":"xx023x","G5":"355xxx","C5":"x355xx",
 "Csus2":"x30033","Dsus2":"xx0230","Esus2":"024400","Fsus2":"xx3013","Gsus2":"300033","Asus2":"x02200","Csus4":"x33011","Dsus4":"xx0233","Esus4":"022200","Fsus4":"133311","Gsus4":"330013","Asus4":"x02230",
 "Cadd9":"x32030","Eadd9":"024100","Fadd9":"xx3213","Gadd9":"320203","Aadd9":"x02420","C6":"x32210","D6":"xx0202","E6":"022120","G6":"320000","A6":"x02222","E9":"020102","G9":"3x0201","A9":"x02423","B9":"x21222","C9":"x32333","D9":"x54555",
 "Em9":"020002","Am9":"x02413","Bm9":"x20222","Caug":"x32110","Daug":"xx0332","Eaug":"032110","Gaug":"321003","Aaug":"x03221","Ddim":"xx0131","Edim":"0120xx","Adim":"x0121x","Bdim":"x2343x"}
def voicings(r, name, kind):
    out = []; put = lambda f: f not in out and out.append(f)
    if name in OPEN: put(tuple(-1 if c == "x" else int(c) for c in OPEN[name]))
    moved = []
    for form, st in ((E_, 0), (A_, 1), (D_, 2)):
        if kind not in form: continue
        base = (r - O[st]) % 12
        for n in (base, base + 12):
            f = tuple(-1 if x is None else n + x for x in form[kind])
            if n + min(x for x in form[kind] if x is not None) < 0 or max(f) > 14: continue
            if base == 0 and n == 0 and name in OPEN: continue
            moved.append((min(x for x in f if x > 0) if any(x > 0 for x in f) else 0, f)); break
    for _, f in sorted(moved): put(f)
    return [f for f in out if fingers(f)][:4]
if __name__ == "__main__":
    book = {(r, k[0]): voicings(r, ROOTS[r] + k[0], k[0]) for r in range(12) for k in KINDS}
    for (r, k), v in book.items():
        tones = next(q for q in KINDS if q[0] == k); want = {(r + t) % 12 for t in tones[2]}; need = want - {(r + t) % 12 for t in tones[3]}
        for f in v:
            pc = {(O[i] + x) % 12 for i, x in enumerate(f) if x >= 0}; low = next(O[i] + x for i, x in enumerate(f) if x >= 0) % 12; held = [x for x in f if x > 0]
            assert need <= pc <= want, (ROOTS[r] + k, f, pc, want); assert low == r, (ROOTS[r] + k, f, "bass"); assert not held or max(held) - min(held) <= 3, (ROOTS[r] + k, f, "stretch")
        assert v, ROOTS[r] + k
    n = sum(map(len, book.values())); print(len(book), "chords,", n, "shapes, every note checked; fewest per chord", min(map(len, book.values())), [ROOTS[r] + k for (r, k), v in book.items() if len(v) < 2][:20])
    with open("../src/chordbook.h", "w") as o:
        o.write("// Made by art/chords.py. frets low E to high E, -1 = not played; fingers 1..4\n#pragma once\n#include <stdint.h>\nstruct Shape { int8_t fret[6]; uint8_t finger[6]; };\nstruct Entry { uint16_t at; uint8_t n; };\n")
        o.write("static const char *const ROOT[12] = {" + ",".join(f'"{r}"' for r in ROOTS) + "};\nstatic const int KINDS = %d;\nstatic const char *const KIND[KINDS] = {%s}, *const KIND_SAY[KINDS] = {%s};\n" % (len(KINDS), ",".join(f'"{k[0]}"' for k in KINDS), ",".join(f'"{k[1]}"' for k in KINDS)))
        shapes, ent = [], []
        for r in range(12):
            for k in KINDS: v = book[(r, k[0])]; ent.append((len(shapes), len(v))); shapes += v
        def fg(f): q = fingers(f); return q or [0] * 6
        o.write("static const Shape SHAPE[] = {" + ",".join("{{%s},{%s}}" % (",".join(map(str, f)), ",".join(map(str, fg(f)))) for f in shapes) + "};\nstatic const Entry BOOK[12][KINDS] = {" + ",".join("{" + ",".join("{%d,%d}" % ent[r * len(KINDS) + k] for k in range(len(KINDS))) + "}" for r in range(12)) + "};\n")
    for n in ("G", "Em", "Bb", "F#m", "Ab"): r = max((x for x in ROOTS if n.startswith(x)), key=len); print(n, [("".join("x" if x < 0 else format(x, "x") for x in q), fg(q)) for q in book[(ROOTS.index(r), n[len(r):])]])
    for r, k in ((0, "9"), (4, "m9"), (11, "dim"), (2, "6"), (7, "aug"), (8, "maj7")): print(ROOTS[r] + k, ["".join("x" if x < 0 else format(x, "x") for x in q) for q in book[(r, k)]])
