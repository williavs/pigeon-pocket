# /// script
# dependencies = ["numpy"]
# ///
"""Synthesises 3 drum kits x 10 sounds + bass, keys, coo at 24 kHz mono int16 -> ../src/kits.h.
Run: python3 art/kits.py (or uv run art/kits.py)"""
try:
    import numpy as np
except ImportError:
    import os, shutil, sys
    if shutil.which("uv") and not os.environ.get("KITS_UV_REEXEC"):
        os.environ["KITS_UV_REEXEC"] = "1"
        os.execvp("uv", ["uv", "run", "-q", __file__, *sys.argv[1:]])
    raise

from pathlib import Path

SR = 24000
TARGET_PEAK = 28000
MAX_BYTES = 420 * 1024
TWO_PI = 2.0 * np.pi

rng = np.random.default_rng(20261225)


def noise(n):
    return rng.standard_normal(n).astype(np.float64)


def one_pole_lp(x, fc):
    a = 1.0 - np.exp(-TWO_PI * np.clip(fc, 10.0, SR * 0.45) / SR)
    y = np.empty_like(x)
    s = 0.0
    for i in range(len(x)):
        s += a * (x[i] - s)
        y[i] = s
    return y


def one_pole_hp(x, fc):
    return x - one_pole_lp(x, fc)


def biquad_bp(x, f0, q):
    w0 = TWO_PI * np.clip(f0, 20.0, SR * 0.45) / SR
    alpha = np.sin(w0) / (2.0 * max(q, 0.2))
    b0 = alpha
    b2 = -alpha
    a0 = 1.0 + alpha
    a1 = -2.0 * np.cos(w0)
    a2 = 1.0 - alpha
    b0 /= a0; b2 /= a0; a1 /= a0; a2 /= a0
    y = np.empty_like(x)
    x1 = x2 = y1 = y2 = 0.0
    for i in range(len(x)):
        x0 = x[i]
        y0 = b0 * x0 + b2 * x2 - a1 * y1 - a2 * y2
        x2 = x1; x1 = x0
        y2 = y1; y1 = y0
        y[i] = y0
    return y


def biquad_lp(x, f0, q=0.707):
    w0 = TWO_PI * np.clip(f0, 20.0, SR * 0.45) / SR
    cw = np.cos(w0)
    alpha = np.sin(w0) / (2.0 * max(q, 0.2))
    b0 = (1.0 - cw) * 0.5
    b1 = 1.0 - cw
    b2 = b0
    a0 = 1.0 + alpha
    a1 = -2.0 * cw
    a2 = 1.0 - alpha
    b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0
    y = np.empty_like(x)
    x1 = x2 = y1 = y2 = 0.0
    for i in range(len(x)):
        x0 = x[i]
        y0 = b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2 = x1; x1 = x0
        y2 = y1; y1 = y0
        y[i] = y0
    return y


def swept_phase(freq_arr):
    return np.cumsum(TWO_PI * freq_arr / SR)


def metallic_bank(n, freqs):
    t = np.arange(n) / SR
    s = np.zeros(n)
    for f in freqs:
        s += np.sign(np.sin(TWO_PI * f * t + rng.uniform(0, TWO_PI)))
    return s / len(freqs)


def finish(x, attack_ms=0.35, fade_ms=3.0):
    """Remove DC, smooth start (no click, immediate onset), fade last 3 ms, normalise to ~28000."""
    x = np.asarray(x, dtype=np.float64)
    # Remove any DC drift with gentle HP + mean subtraction
    x = one_pole_hp(x, 22.0)
    x -= np.mean(x)

    # Smooth micro-attack from 0 so sample 0 == 0 (no click), peak still arrives < 0.5 ms
    na = max(4, int(round(attack_ms * 1e-3 * SR)))
    if na < len(x):
        ramp = 0.5 - 0.5 * np.cos(np.pi * np.arange(na) / na)
        x[:na] *= ramp

    # Fade out last 3 ms cleanly to 0
    nf = max(16, int(round(fade_ms * 1e-3 * SR)))
    if nf < len(x):
        tail = 0.5 + 0.5 * np.cos(np.pi * np.arange(1, nf + 1) / nf)
        x[-nf:] *= tail

    # Re-zero mean while keeping endpoints pinned near 0
    mean_v = np.mean(x)
    win = np.ones(len(x))
    win[:na] = np.linspace(0.0, 1.0, na)
    win[-nf:] = np.linspace(1.0, 0.0, nf)
    x -= mean_v * win * (len(x) / max(np.sum(win), 1.0))

    pk = np.max(np.abs(x))
    if pk < 1e-9:
        raise ValueError("silent sample generated")
    x = x * (TARGET_PEAK / pk)
    pcm = np.clip(np.round(x), -32767, 32767).astype(np.int16)
    pcm[0] = 0
    pcm[-1] = 0
    return pcm


# ==================== KIT 0: GARAGE (dry, real, slightly rough) ====================
def garage_kick():
    n = int(0.24 * SR)
    t = np.arange(n) / SR
    # Fast pitch sweep with strong upper harmonics (200-1500 Hz) so it punches on a 2 W speaker
    f = 66.0 + 320.0 * np.exp(-t * 48.0) + 90.0 * np.exp(-t * 14.0)
    ph = swept_phase(f)
    body = np.sin(ph) + 0.52 * np.sin(2.0 * ph + 0.3) + 0.28 * np.sin(3.0 * ph)
    body = np.tanh(body * 1.9) * np.exp(-t * 13.5)
    # Beater leather/wood knock right at 0 ms (400-2400 Hz)
    click = biquad_bp(noise(n), 1350.0, 1.1) * np.exp(-t * 180.0) * 1.25
    knock = np.sin(TWO_PI * 260.0 * t) * np.exp(-t * 65.0) * 0.55
    return finish(body + click + knock, attack_ms=0.25)


def garage_snare():
    n = int(0.21 * SR)
    t = np.arange(n) / SR
    f = 185.0 + 115.0 * np.exp(-t * 55.0)
    ph = swept_phase(f)
    shell = (np.sin(ph) + 0.42 * np.sin(ph * 1.56)) * np.exp(-t * 24.0)
    wires = biquad_bp(noise(n), 2600.0, 0.75) * np.exp(-t * 19.0) * 0.95
    snap = one_pole_hp(noise(n), 3200.0) * np.exp(-t * 95.0) * 0.85
    return finish(np.tanh((shell * 0.85 + wires + snap) * 1.35), attack_ms=0.25)


def garage_clap():
    n = int(0.21 * SR)
    t = np.arange(n) / SR
    nz = biquad_bp(noise(n), 1450.0, 0.85) + 0.45 * biquad_bp(noise(n), 2900.0, 1.0)
    # Immediate burst at 0 ms + 3 staggered palm slaps + dry room tail
    env = np.zeros(n)
    for dt_ms, amp, dec in [(0.0, 1.0, 190.0), (8.5, 0.85, 190.0), (17.0, 0.9, 175.0), (26.0, 1.0, 16.0)]:
        i0 = int(dt_ms * 1e-3 * SR)
        tt = np.arange(n - i0) / SR
        env[i0:] += amp * np.exp(-tt * dec)
    return finish(np.tanh(nz * env * 1.5), attack_ms=0.25)


def garage_rim():
    n = int(0.085 * SR)
    t = np.arange(n) / SR
    wood = (
        0.9 * np.sin(TWO_PI * 465.0 * t) * np.exp(-t * 60.0)
        + 0.75 * np.sin(TWO_PI * 1180.0 * t) * np.exp(-t * 95.0)
        + 0.50 * np.sin(TWO_PI * 2140.0 * t) * np.exp(-t * 130.0)
    )
    crack = biquad_bp(noise(n), 1900.0, 1.2) * np.exp(-t * 190.0) * 0.8
    return finish(np.tanh((wood + crack) * 1.4), attack_ms=0.2)


def garage_hat():
    n = int(0.065 * SR)
    t = np.arange(n) / SR
    m = metallic_bank(n, [315, 442, 578, 761, 934, 1280])
    s = one_pole_hp(m * 0.55 + noise(n) * 0.85, 4800.0)
    s += biquad_bp(noise(n), 8200.0, 1.1) * 0.65
    env = np.exp(-t * 62.0)
    return finish(s * env, attack_ms=0.2)


def garage_ohat():
    n = int(0.32 * SR)
    t = np.arange(n) / SR
    m = metallic_bank(n, [312, 439, 581, 754, 941, 1295])
    s = one_pole_hp(m * 0.60 + noise(n) * 0.85, 4500.0)
    s += biquad_bp(noise(n), 7800.0, 0.9) * 0.55
    sizzle = 1.0 + 0.14 * np.sin(TWO_PI * 23.0 * t)
    env = np.exp(-t * 10.5) * sizzle
    return finish(s * env, attack_ms=0.25)


def garage_ltom():
    n = int(0.26 * SR)
    t = np.arange(n) / SR
    f = 104.0 + 95.0 * np.exp(-t * 22.0)
    ph = swept_phase(f)
    body = (np.sin(ph) + 0.45 * np.sin(2.0 * ph) + 0.25 * np.sin(3.0 * ph)) * np.exp(-t * 11.5)
    stick = biquad_bp(noise(n), 1100.0, 1.2) * np.exp(-t * 140.0) * 0.65
    return finish(np.tanh((body + stick) * 1.45), attack_ms=0.25)


def garage_htom():
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    f = 168.0 + 135.0 * np.exp(-t * 26.0)
    ph = swept_phase(f)
    body = (np.sin(ph) + 0.38 * np.sin(2.0 * ph) + 0.22 * np.sin(2.6 * ph)) * np.exp(-t * 14.5)
    stick = biquad_bp(noise(n), 1600.0, 1.2) * np.exp(-t * 150.0) * 0.6
    return finish(np.tanh((body + stick) * 1.35), attack_ms=0.25)


def garage_shaker():
    n = int(0.085 * SR)
    t = np.arange(n) / SR
    s = biquad_bp(noise(n), 6400.0, 0.9) + 0.5 * biquad_bp(noise(n), 4100.0, 1.2)
    # Crisp initial grit so onset is immediate, plus natural body swell
    env = 0.55 * np.exp(-t * 85.0) + (t / 0.014) * np.exp(1.0 - t / 0.014) * 0.75
    return finish(s * env, attack_ms=0.25)


def garage_cowbell():
    n = int(0.21 * SR)
    t = np.arange(n) / SR
    bell = (
        np.sin(TWO_PI * 562.0 * t)
        + 0.85 * np.sin(TWO_PI * 845.0 * t)
        + 0.35 * np.sin(TWO_PI * 1685.0 * t) * np.exp(-t * 28.0)
    )
    bell = np.tanh(bell * 1.45) * (0.45 * np.exp(-t * 55.0) + 0.55 * np.exp(-t * 15.0))
    hit = biquad_bp(noise(n), 2400.0, 1.4) * np.exp(-t * 200.0) * 0.65
    return finish(bell + hit, attack_ms=0.2)


# ==================== KIT 1: 808 (long pitched kick, snappy clap, metallic hats, that cowbell) ====================
def k808_kick():
    n = int(0.45 * SR)
    t = np.arange(n) / SR
    # Classic long pitched 808 boom + warm saturation harmonics in 200-1500 Hz for the small speaker
    f = 62.0 + 280.0 * np.exp(-t * 52.0) + 32.0 * np.exp(-t * 7.5)
    ph = swept_phase(f)
    # Asymmetric drive + upper harmonics so the long tail reads clearly above 190 Hz
    raw = (
        0.90 * np.sin(ph)
        + 0.58 * np.sin(2.0 * ph + 0.2)
        + 0.48 * np.sin(3.0 * ph)
        + 0.36 * np.sin(4.0 * ph)
        + 0.22 * np.sin(5.0 * ph) * np.exp(-t * 5.0)
    )
    body = np.tanh((raw + 0.18) * 1.9) - np.tanh(0.18 * 1.9)
    body *= np.exp(-t * 6.0)
    click = biquad_bp(noise(n), 1800.0, 1.0) * np.exp(-t * 220.0) * 1.15
    punch = np.sin(TWO_PI * 330.0 * t) * np.exp(-t * 85.0) * 0.70
    return finish(body + click + punch, attack_ms=0.25)


def k808_snare():
    n = int(0.19 * SR)
    t = np.arange(n) / SR
    t1 = np.sin(TWO_PI * 192.0 * t) * np.exp(-t * 28.0)
    t2 = np.sin(TWO_PI * 338.0 * t) * np.exp(-t * 36.0)
    nz = one_pole_hp(noise(n), 2100.0) * np.exp(-t * 23.0) * 1.05
    return finish(np.tanh((0.85 * t1 + 0.55 * t2 + nz) * 1.3), attack_ms=0.2)


def k808_clap():
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    nz = biquad_bp(noise(n), 1250.0, 1.35) + 0.45 * biquad_bp(noise(n), 2350.0, 1.2)
    env = np.zeros(n)
    # Iconic TR-808 3 rapid 10 ms sawtooth spikes + reverb tail
    for dt_ms, amp, dec in [(0.0, 1.0, 210.0), (10.0, 0.95, 210.0), (20.0, 1.0, 210.0), (30.0, 0.85, 16.5)]:
        i0 = int(dt_ms * 1e-3 * SR)
        tt = np.arange(n - i0) / SR
        env[i0:] += amp * np.exp(-tt * dec)
    return finish(np.tanh(nz * env * 1.8), attack_ms=0.2)


def k808_rim():
    n = int(0.070 * SR)
    t = np.arange(n) / SR
    s = (
        np.sin(TWO_PI * 1680.0 * t) * np.exp(-t * 95.0)
        + 0.70 * np.sin(TWO_PI * 485.0 * t) * np.exp(-t * 80.0)
        + 0.45 * biquad_bp(noise(n), 2800.0, 2.0) * np.exp(-t * 180.0)
    )
    return finish(np.tanh(s * 1.5), attack_ms=0.2)


def k808_hat():
    n = int(0.055 * SR)
    t = np.arange(n) / SR
    # Classic TR-808 6-oscillator metallic Schmitt trigger bank
    m = metallic_bank(n, [205.3, 304.4, 369.6, 522.7, 540.0, 800.0])
    s = one_pole_hp(biquad_bp(m, 7600.0, 0.7) + m * 0.65, 5800.0)
    return finish(s * np.exp(-t * 78.0), attack_ms=0.2)


def k808_ohat():
    n = int(0.35 * SR)
    t = np.arange(n) / SR
    m = metallic_bank(n, [205.3, 304.4, 369.6, 522.7, 540.0, 800.0])
    s = one_pole_hp(biquad_bp(m, 7400.0, 0.7) + m * 0.65, 5600.0)
    return finish(s * np.exp(-t * 9.5), attack_ms=0.2)


def k808_ltom():
    n = int(0.28 * SR)
    t = np.arange(n) / SR
    f = 92.0 + 75.0 * np.exp(-t * 28.0)
    ph = swept_phase(f)
    s = np.tanh((np.sin(ph) + 0.42 * np.sin(2.0 * ph) + 0.2 * np.sin(3.0 * ph)) * 1.5) * np.exp(-t * 10.5)
    click = np.sin(TWO_PI * 420.0 * t) * np.exp(-t * 140.0) * 0.35
    return finish(s + click, attack_ms=0.25)


def k808_htom():
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    f = 175.0 + 110.0 * np.exp(-t * 32.0)
    ph = swept_phase(f)
    s = np.tanh((np.sin(ph) + 0.35 * np.sin(2.0 * ph) + 0.15 * np.sin(3.0 * ph)) * 1.45) * np.exp(-t * 13.5)
    click = np.sin(TWO_PI * 680.0 * t) * np.exp(-t * 160.0) * 0.35
    return finish(s + click, attack_ms=0.25)


def k808_shaker():
    n = int(0.075 * SR)
    t = np.arange(n) / SR
    s = one_pole_hp(noise(n), 5500.0)
    env = np.exp(-t * 58.0)
    return finish(s * env, attack_ms=0.2)


def k808_cowbell():
    n = int(0.25 * SR)
    t = np.arange(n) / SR
    # Iconic TR-808 cowbell: 540 Hz + 800 Hz square waves through resonant bandpass
    sq = np.sign(np.sin(TWO_PI * 540.0 * t)) + np.sign(np.sin(TWO_PI * 800.0 * t))
    bp = biquad_bp(sq, 950.0, 1.35) + 0.45 * biquad_bp(sq, 1650.0, 1.8)
    env = 0.65 * np.exp(-t * 48.0) + 0.55 * np.exp(-t * 11.5)
    return finish(bp * env, attack_ms=0.2)


# ==================== KIT 2: STREET (wheels-on-concrete, board snap, cart rattle, bottle cap, spray can, cone, rail) ====================
def street_kick():
    # Wheels-on-concrete landing thump (ollie stomp on pavement)
    n = int(0.24 * SR)
    t = np.arange(n) / SR
    f = 78.0 + 195.0 * np.exp(-t * 36.0)
    ph = swept_phase(f)
    thump = np.tanh((np.sin(ph) + 0.55 * np.sin(2.0 * ph) + 0.35 * np.sin(3.0 * ph)) * 1.8) * np.exp(-t * 15.0)
    # Urethane-on-grit impact scrape
    grit = biquad_bp(noise(n), 680.0, 0.85) * np.exp(-t * 42.0) * 1.15
    clap_wheel = biquad_bp(noise(n), 1900.0, 1.3) * np.exp(-t * 120.0) * 0.75
    return finish(thump + grit + clap_wheel, attack_ms=0.25)


def street_snare():
    # Skateboard tail pop / board snap on concrete
    n = int(0.19 * SR)
    t = np.arange(n) / SR
    ply = (
        np.sin(TWO_PI * 315.0 * t) * np.exp(-t * 38.0)
        + 0.75 * np.sin(TWO_PI * 560.0 * t) * np.exp(-t * 52.0)
        + 0.50 * np.sin(TWO_PI * 980.0 * t) * np.exp(-t * 75.0)
    )
    snap = biquad_bp(noise(n), 2400.0, 0.9) * np.exp(-t * 36.0) * 1.25
    crisp = one_pole_hp(noise(n), 3600.0) * np.exp(-t * 75.0) * 0.85
    return finish(np.tanh((ply * 0.9 + snap + crisp) * 1.5), attack_ms=0.2)


def street_clap():
    # Shopping-cart wire-basket rattle / double clank
    n = int(0.20 * SR)
    t = np.arange(n) / SR
    clank = (
        np.sin(TWO_PI * 1120.0 * t)
        + 0.8 * np.sin(TWO_PI * 1890.0 * t)
        + 0.7 * np.sin(TWO_PI * 2760.0 * t)
        + 0.5 * np.sin(TWO_PI * 3920.0 * t)
    )
    nz = biquad_bp(noise(n), 2500.0, 0.9)
    env = np.zeros(n)
    for dt_ms, amp, dec in [(0.0, 1.0, 95.0), (14.0, 0.85, 85.0), (31.0, 0.70, 55.0), (52.0, 0.45, 30.0)]:
        i0 = int(dt_ms * 1e-3 * SR)
        tt = np.arange(n - i0) / SR
        env[i0:] += amp * np.exp(-tt * dec)
    return finish((clank * 0.55 + nz * 0.9) * env, attack_ms=0.2)


def street_rim():
    # Bottle cap flicked on asphalt (tinny metallic ping + tiny micro-bounce)
    n = int(0.11 * SR)
    t = np.arange(n) / SR
    ping = (
        np.sin(TWO_PI * 2380.0 * t)
        + 0.8 * np.sin(TWO_PI * 3840.0 * t)
        + 0.6 * np.sin(TWO_PI * 5620.0 * t)
    )
    env = np.exp(-t * 68.0)
    b1 = int(0.032 * SR)
    env[b1:] += 0.45 * np.exp(-(t[b1:] - 0.032) * 85.0)
    click = biquad_bp(noise(n), 4200.0, 1.5) * np.exp(-t * 220.0) * 0.6
    return finish(ping * env + click, attack_ms=0.2)


def street_hat():
    # Spray-can short psst (aerosol nozzle)
    n = int(0.075 * SR)
    t = np.arange(n) / SR
    hiss = biquad_bp(noise(n), 6800.0, 0.75) + 0.6 * one_pole_hp(noise(n), 4200.0)
    # Crisp valve click + short pressurized burst
    valve = biquad_bp(noise(n), 2900.0, 2.2) * np.exp(-t * 240.0) * 0.7
    env = np.exp(-t * 48.0)
    return finish(hiss * env + valve, attack_ms=0.25)


def street_ohat():
    # Spray-can longer pssssht
    n = int(0.28 * SR)
    t = np.arange(n) / SR
    hiss = biquad_bp(noise(n), 6400.0, 0.70) + 0.6 * one_pole_hp(noise(n), 3900.0)
    valve = biquad_bp(noise(n), 2800.0, 2.0) * np.exp(-t * 220.0) * 0.55
    env = np.exp(-t * 8.5) * (0.88 + 0.12 * np.sin(TWO_PI * 14.0 * t))
    return finish(hiss * env + valve, attack_ms=0.3)


def street_ltom():
    # Traffic cone thud (hollow rubber/plastic resonance)
    n = int(0.23 * SR)
    t = np.arange(n) / SR
    f = 122.0 + 90.0 * np.exp(-t * 32.0)
    ph = swept_phase(f)
    hollow = (np.sin(ph) + 0.60 * np.sin(ph * 1.48) + 0.35 * np.sin(ph * 2.25)) * np.exp(-t * 15.0)
    slap = biquad_bp(noise(n), 820.0, 1.3) * np.exp(-t * 95.0) * 0.85
    return finish(np.tanh((hollow + slap) * 1.4), attack_ms=0.25)


def street_htom():
    # Smaller hollow plastic cone / curb slap
    n = int(0.19 * SR)
    t = np.arange(n) / SR
    f = 215.0 + 110.0 * np.exp(-t * 35.0)
    ph = swept_phase(f)
    hollow = (np.sin(ph) + 0.55 * np.sin(ph * 1.52) + 0.30 * np.sin(ph * 2.38)) * np.exp(-t * 18.0)
    slap = biquad_bp(noise(n), 1350.0, 1.4) * np.exp(-t * 110.0) * 0.75
    return finish(np.tanh((hollow + slap) * 1.35), attack_ms=0.25)


def street_shaker():
    # Spray-can mixing ball bearing rattle
    n = int(0.13 * SR)
    t = np.arange(n) / SR
    ball = np.sin(TWO_PI * 3150.0 * t) + 0.7 * np.sin(TWO_PI * 4820.0 * t) + 0.5 * biquad_bp(noise(n), 5400.0, 1.5)
    env = np.zeros(n)
    for dt_ms, amp in [(0.0, 1.0), (26.0, 0.85), (54.0, 0.65), (82.0, 0.45)]:
        i0 = int(dt_ms * 1e-3 * SR)
        tt = np.arange(n - i0) / SR
        env[i0:] += amp * np.exp(-tt * 145.0)
    return finish(ball * env, attack_ms=0.2)


def street_cowbell():
    # Metal skate rail ping (steel pipe struck by trucks)
    n = int(0.28 * SR)
    t = np.arange(n) / SR
    modes = [(628.0, 1.0, 11.0), (1345.0, 0.75, 14.5), (2190.0, 0.55, 19.0), (3410.0, 0.35, 28.0)]
    s = np.zeros(n)
    for f, a, d in modes:
        s += a * np.sin(TWO_PI * f * t) * np.exp(-t * d)
    strike = biquad_bp(noise(n), 3100.0, 1.2) * np.exp(-t * 190.0) * 0.8
    return finish(np.tanh((s + strike) * 1.25), attack_ms=0.2)


# ==================== PITCHED & SPECIAL ONE-SHOTS ====================
def smp_bass():
    # Plucky synth bass at exact C2 = 65.40639 Hz (MIDI 36), rich harmonics in 200-1500 Hz for the 2 W speaker
    n = int(0.48 * SR)
    t = np.arange(n) / SR
    f0 = 65.406391325
    # Additive bandlimited saw + square hybrid with strong 3rd..12th harmonics (196..785 Hz) + pluck filter decay
    sig = np.zeros(n)
    for h in range(1, 24):
        fh = f0 * h
        if fh > SR * 0.42:
            break
        if h <= 2:
            amp = 0.65 / (h ** 0.5)
            dec = 4.6
        elif h <= 8:
            amp = 1.65 / ((h - 1.5) ** 0.65)
            dec = 4.8 + 0.55 * (h - 2)
        else:
            amp = 1.35 / ((h - 1.5) ** 0.85)
            dec = 6.5 + 1.15 * (h - 7)
        sig += amp * np.sin(TWO_PI * fh * t + (0.3 * h if h % 2 == 0 else 0.0)) * np.exp(-t * dec)
    # Soft analog drive + pluck transient
    sig = np.tanh(sig * 1.55) * np.exp(-t * 1.5)
    pluck_click = biquad_bp(noise(n), 1050.0, 1.1) * np.exp(-t * 170.0) * 0.35
    return finish(sig + pluck_click, attack_ms=0.4)


def smp_keys():
    # Soft electric-piano / toy-organ at exact C4 = 261.625565 Hz (MIDI 60)
    n = int(0.50 * SR)
    t = np.arange(n) / SR
    f0 = 261.6255653
    sig = (
        1.00 * np.sin(TWO_PI * f0 * t) * np.exp(-t * 4.2)
        + 0.48 * np.sin(TWO_PI * 2.0 * f0 * t + 0.2) * np.exp(-t * 6.5)
        + 0.28 * np.sin(TWO_PI * 3.0 * f0 * t) * np.exp(-t * 10.0)
        + 0.16 * np.sin(TWO_PI * 4.0 * f0 * t) * np.exp(-t * 15.0)
        # Bell/tine attack shimmer (Rhodes/toy-organ character)
        + 0.26 * np.sin(TWO_PI * 5.0 * f0 * t) * np.exp(-t * 28.0)
        + 0.18 * np.sin(TWO_PI * 7.0 * f0 * t) * np.exp(-t * 42.0)
    )
    # Gentle warm tremolo
    sig *= 1.0 + 0.06 * np.sin(TWO_PI * 5.5 * t)
    key_thump = biquad_bp(noise(n), 1400.0, 1.4) * np.exp(-t * 220.0) * 0.18
    return finish(sig + key_thump, attack_ms=0.45)


def smp_coo():
    # Rock pigeon two-note coo: short rising "coo" + brief breath + longer falling "coooo"
    n = int(0.52 * SR)
    t = np.arange(n) / SR
    # Pitch contour: starts immediately at 0 ms so onset timing is crisp
    f = np.empty(n)
    env = np.zeros(n)
    # Syllable 1: 0.00..0.14 s, rises 490 -> 575 Hz
    m1 = t < 0.145
    u1 = t[m1] / 0.145
    f[m1] = 490.0 + 85.0 * np.sin(0.5 * np.pi * u1)
    # Fast initial rise (within 0.6 ms) then rounded pigeon envelope
    env[m1] = np.minimum(1.0, t[m1] / 0.0006) * (0.35 + 0.65 * np.sin(np.pi * np.clip(u1, 0.0, 1.0)) ** 0.75) * 0.88

    # Pause: 0.145..0.195 s
    m2 = (t >= 0.145) & (t < 0.195)
    f[m2] = 560.0

    # Syllable 2: 0.195..0.52 s, peaks around 585 Hz then drops softly to 445 Hz
    m3 = t >= 0.195
    u3 = (t[m3] - 0.195) / (0.52 - 0.195)
    f[m3] = 585.0 - 140.0 * (u3 ** 1.15)
    env[m3] = (np.sin(np.pi * np.clip(u3, 0.0, 1.0)) ** 0.8) * (1.0 - 0.15 * u3)

    # Pigeon throat warble (~27 Hz gentle AM + subtle FM)
    f_wob = f + 9.0 * np.sin(TWO_PI * 27.0 * t)
    ph = swept_phase(f_wob)
    warble = 0.82 + 0.18 * np.sin(TWO_PI * 27.0 * t)
    voice = (np.sin(ph) + 0.28 * np.sin(2.0 * ph + 0.4) + 0.09 * np.sin(3.0 * ph)) * env * warble
    breath = biquad_bp(noise(n), 950.0, 1.6) * env * 0.08
    return finish(voice + breath, attack_ms=0.35)


SOUNDS = [
    # Kit 0: garage (0..9)
    ("garage_kick",    garage_kick,    0),
    ("garage_snare",   garage_snare,   0),
    ("garage_clap",    garage_clap,    0),
    ("garage_rim",     garage_rim,     0),
    ("garage_hat",     garage_hat,     1),
    ("garage_ohat",    garage_ohat,    1),
    ("garage_ltom",    garage_ltom,    0),
    ("garage_htom",    garage_htom,    0),
    ("garage_shaker",  garage_shaker,  0),
    ("garage_cowbell", garage_cowbell, 0),
    # Kit 1: 808 (10..19)
    ("808_kick",       k808_kick,      0),
    ("808_snare",      k808_snare,     0),
    ("808_clap",       k808_clap,      0),
    ("808_rim",        k808_rim,       0),
    ("808_hat",        k808_hat,       1),
    ("808_ohat",       k808_ohat,      1),
    ("808_ltom",       k808_ltom,      0),
    ("808_htom",       k808_htom,      0),
    ("808_shaker",     k808_shaker,    0),
    ("808_cowbell",    k808_cowbell,   0),
    # Kit 2: street (20..29)
    ("street_kick",    street_kick,    0),
    ("street_snare",   street_snare,   0),
    ("street_clap",    street_clap,    0),
    ("street_rim",     street_rim,     0),
    ("street_hat",     street_hat,     1),
    ("street_ohat",    street_ohat,    1),
    ("street_ltom",    street_ltom,    0),
    ("street_htom",    street_htom,    0),
    ("street_shaker",  street_shaker,  0),
    ("street_cowbell", street_cowbell, 0),
    # Pitched + special (30..32)
    ("bass",           smp_bass,       0),
    ("keys",           smp_keys,       0),
    ("coo",            smp_coo,        0),
]


def main():
    out_path = Path(__file__).resolve().parent.parent / "kits.h"
    all_pcm = []
    meta = []
    off = 0

    print(f"{'id':>2}  {'name':<15} {'samples':>7} {'bytes':>7} {'ms':>5} {'peak':>6} {'dc':>6} {'onset<1ms':>9}")
    print("-" * 68)
    for idx, (name, fn, choke) in enumerate(SOUNDS):
        pcm = fn()
        n = len(pcm)
        b = n * 2
        pk = int(np.max(np.abs(pcm)))
        dc = float(np.mean(pcm))
        # Check onset energy within first 0.8 ms (19 samples at 24 kHz)
        early_pk = int(np.max(np.abs(pcm[:20])))
        assert early_pk > 1000, f"{name}: weak onset in first 0.8 ms ({early_pk})"
        assert abs(dc) < 40.0, f"{name}: excessive DC ({dc:.1f})"
        assert abs(int(pcm[0])) == 0 and abs(int(pcm[-1])) == 0, f"{name}: nonzero endpoint"
        assert 25000 <= pk <= 29500, f"{name}: peak out of target range ({pk})"

        meta.append((name, off, n, choke))
        all_pcm.append(pcm)
        off += n
        print(f"{idx:2d}  {name:<15} {n:7d} {b:7d} {n*1000/SR:5.0f} {pk:6d} {dc:+6.1f} {early_pk:9d}")

    flat = np.concatenate(all_pcm)
    total_bytes = flat.size * 2
    print("-" * 68)
    print(f"TOTAL: {len(SOUNDS)} sounds, {flat.size} samples, {total_bytes} bytes ({total_bytes / 1024:.1f} KB / {MAX_BYTES / 1024:.0f} KB limit)")
    assert total_bytes < MAX_BYTES, f"exceeded 420 KB budget: {total_bytes} bytes"

    lines = [
        "// Generated by art/kits.py. 24 kHz mono int16 one-shots (3 kits x 10 + bass, keys, coo). Do not hand-edit.",
        "#pragma once",
        "#include <stdint.h>",
        "",
        f"static constexpr int SMP_RATE = {SR};",
        "static constexpr int KIT_COUNT = 3, KIT_SOUNDS = 10;",
        "enum { KIT_GARAGE = 0, KIT_808 = 1, KIT_STREET = 2 };",
        "enum { SMP_BASS = 30, SMP_KEYS = 31, SMP_COO = 32, SMP_COUNT = 33 };",
        "struct SmpInfo { uint32_t off; uint16_t len; uint8_t choke; };",
        "",
        "static const SmpInfo SMP_INFO[SMP_COUNT] = {",
    ]
    for name, o, n, ch in meta:
        lines.append(f"  {{ {o}u, {n}u, {ch}u }}, // {name}")
    lines.append("};")
    lines.append("")
    lines.append(f"static const int16_t KIT_PCM[{flat.size}] = {{")

    chunk = 20
    vals = flat.tolist()
    for i in range(0, len(vals), chunk):
        row = ",".join(str(v) for v in vals[i : i + chunk])
        lines.append(row + ("," if i + chunk < len(vals) else ""))
    lines.append("};")
    lines.append("")

    out_path.write_text("\n".join(lines), encoding="ascii")
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
