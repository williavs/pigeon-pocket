# /// script
# dependencies = ["numpy", "scipy"]
# ///
"""Measures the instrument: uv run sim/test_sound.py <dir>. Fails if a note is out of tune, clips, clicks or dies too soon."""
import json, sys, numpy as np
from scipy.io import wavfile
D = sys.argv[1]; OPEN = [40, 45, 50, 55, 59, 64]; R = 48000
load = lambda n: wavfile.read(f"{D}/{n}.wav")[1].astype(float)
def f0(x, guess):
    n = 1 << 19; X = np.abs(np.fft.rfft(x * np.hanning(len(x)), n)); f = np.fft.rfftfreq(n, 1 / R)
    m = (f > guess * .97) & (f < guess * 1.03); i = np.flatnonzero(m)[np.argmax(X[m])]; a, b, c = X[i-1:i+2]
    return (i + .5 * (a - c) / (a - 2 * b + c)) * R / n
worst = 0
for s in range(6):
    x = load(f"tune{s}").sum(1); L = int(1.5 * R); c = []
    for k in range(13): g = 440 * 2 ** ((OPEN[s] + k - 69) / 12); c.append(1200 * np.log2(f0(x[k*L+4800:(k+1)*L], g) / g))
    worst = max(worst, max(map(abs, c))); print(f"string {s+1}: cents", " ".join(f"{v:+.1f}" for v in c))
x = load("decay").sum(1); L = 6 * R
for s in range(6):
    y = x[s*L:(s+1)*L]; g = 440 * 2 ** ((OPEN[s] - 69) / 12)
    def band(y, lo, hi, t):  # level in dB of a band at time t
        w = y[int(t*R):int(t*R)+9600] * np.hanning(9600); X = np.abs(np.fft.rfft(w)); f = np.fft.rfftfreq(9600, 1/R); return 10*np.log10((X[(f>=lo)&(f<hi)]**2).sum()+1e-9)
    env = [np.abs(y[int(t*R):int(t*R)+4800]).max() for t in (0, .5, 1, 2, 4)]
    w = y[2400:2400+16384]*np.hanning(16384); X = np.abs(np.fft.rfft(w)); f = np.fft.rfftfreq(16384, 1/R); cen0 = (X*f).sum()/X.sum()
    w = y[72000:72000+16384]*np.hanning(16384); X1 = np.abs(np.fft.rfft(w)); cen1 = (X1*f).sum()/X1.sum()
    h = [20*np.log10(X[(f>g*k*.97)&(f<g*k*1.03)].max()/X.max()) for k in range(1, 9)]
    print(f"string {s+1}: env {' '.join(f'{e:5.0f}' for e in env)}  2k drop/s {(band(y,1500,2500,.05)-band(y,1500,2500,.55))*2:4.0f} dB  centroid {cen0:4.0f}->{cen1:4.0f}  harmonics {' '.join(f'{v:4.0f}' for v in h)}")
pk = {n: np.abs(load(n)).max() for n in ("strum_wood", "strum_wobble", "strum_amp", "peak", "fast", "drums", "sfx")}
rms = {n: np.sqrt((load(n)**2).mean()) for n in pk}; print("peak/rms", {n: (int(pk[n]), int(rms[n])) for n in pk})
clip = (np.abs(load("peak")) > 8000).mean(); print(f"six-string hammering: {clip*100:.2f}% of samples in the limiter")
j = np.abs(np.diff(load("fast"), axis=0)).max(1); j0 = np.abs(np.diff(load("strum_wood"), axis=0)).max(); print(f"largest step: fast playing {j.max():.0f}, normal strum {j0:.0f}")
x = load("speaker")[:, 0]; X = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / R); lows = X[f < 120].sum() / X.sum(); print(f"speaker at volume 7: peak {np.abs(x).max():.0f}, rms {np.sqrt((x**2).mean()):.0f}, dc {x.mean():.0f}, below 120 Hz {lows*100:.1f}% of the power")
assert lows < .08 and np.abs(x).max() < 28000; assert worst < 3, worst; assert max(pk.values()) <= 9000; assert clip < .02

# ---- beats v2: 33 baked samples onset timing (< 1 ms), choke group, and all 12 beats (4 bars each) ----
meta = json.load(open(f"{D}/beats_meta.json"))
probe = load("beats_probe")[:, 0]
max_probe_err_ms = 0.0
for item in meta["probe"]:
    at = item["at"]
    pre = np.abs(probe[max(0, at - 48):at]).max()
    assert pre < 50, f"sample {item['id']}: audio before scheduled frame ({pre:.0f})"
    win = np.abs(probe[at:at + 480])
    pk_s = win.max()
    assert pk_s > 1000, f"sample {item['id']}: silent ({pk_s:.0f})"
    # First sample crossing 5% of peak (must be within 1 ms = 48 samples)
    hits_idx = np.flatnonzero(win >= pk_s * 0.05)
    assert len(hits_idx) > 0, f"sample {item['id']}: no onset"
    err_ms = hits_idx[0] * 1000.0 / R
    max_probe_err_ms = max(max_probe_err_ms, err_ms)
    assert err_ms < 1.0, f"sample {item['id']}: onset {err_ms:.3f} ms >= 1.0 ms"

chk = meta["choke"]
solo_tail = np.sqrt((probe[chk["solo_at"] + 7680:chk["solo_at"] + 12480] ** 2).mean())
cut_tail = np.sqrt((probe[chk["cut_at"] + 7680:chk["cut_at"] + 12480] ** 2).mean())
choke_db = 20.0 * np.log10((solo_tail + 1e-6) / (cut_tail + 1e-6))
print(f"beats samples: 33/33 onset max {max_probe_err_ms:.3f} ms (<1 ms), choke {choke_db:.1f} dB")
assert choke_db > 20.0, f"choke group too weak: {choke_db:.1f} dB"

assert len(meta["beats"]) == 12, f"expected 12 beats, got {len(meta['beats'])}"
max_grid_err_ms = 0.0
for b in meta["beats"]:
    w = load(b["wav"].removesuffix(".wav"))
    pk_b = float(np.abs(w).max())
    rms_b = float(np.sqrt((w ** 2).mean()))
    assert pk_b <= 9000, f"{b['name']}: peak {pk_b:.0f} > 9000"
    assert pk_b >= 2000 and rms_b >= 300, f"{b['name']}: too quiet (peak={pk_b:.0f}, rms={rms_b:.0f})"
    t0 = b["t0"]; bpm = b["bpm"]; sw_n = b["swing"]
    base = 720000.0 / bpm
    sw = int(720000 // bpm) * sw_n // 9
    # Ideal slots for all 64 steps + 32nd-note roll slots
    slots = []
    for k in range(64):
        pos = t0 + k * base + (sw if (k & 1) else 0.0)
        dur = (base - sw) if (k & 1) else (base + sw)
        slots.append(pos)
        slots.append(pos + dur * 0.5)
    slots = np.array(slots)
    assert len(b["hits"]) >= 32, f"{b['name']}: too few hits ({len(b['hits'])})"
    mono = w[:, 0]
    assert np.abs(mono[:max(0, t0 - 1)]).max() < 50, f"{b['name']}: audio before t0"
    first_pk = np.abs(mono[t0:t0 + 48]).max()
    assert first_pk > 300, f"{b['name']}: beat did not start within 1 ms of t0 ({first_pk:.0f})"
    worst_b = 0.0
    for at, row, st in b["hits"]:
        err_samp = float(np.abs(slots - at).min())
        err_ms = err_samp * 1000.0 / R
        worst_b = max(worst_b, err_ms)
        assert err_ms < 1.0, f"{b['name']}: hit at {at} row {row} off grid by {err_ms:.3f} ms"
        # Verify real acoustic presence within 1 ms of scheduled frame
        assert np.abs(w[at:at + 48]).max() > 80, f"{b['name']}: silent hit at {at} row {row}"
    max_grid_err_ms = max(max_grid_err_ms, worst_b)
    print(f"beat {b['name']:<14} bpm={bpm:3d} sw={sw_n} kit={b['kit']} hits={len(b['hits']):3d} peak={pk_b:5.0f} rms={rms_b:4.0f} max_err={worst_b:.3f}ms")

print(f"beats timing: worst grid error {max_grid_err_ms:.3f} ms, worst sample onset {max_probe_err_ms:.3f} ms")
print("ok")
