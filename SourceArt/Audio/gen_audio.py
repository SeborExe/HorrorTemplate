"""
Synthetic placeholder sounds for HorrorTemplate.

    python gen_audio.py [out_dir]        (default: the folder of this script)

Writes WAV files, 44.1 kHz, 16-bit PCM, into <out_dir>/<Category>/S_<Category>_<Name>.wav.
Everything is generated from code with numpy only (no samples, no recordings), with fixed seeds,
so running it again gives the same files. Loops ("_Loop" in the name) are built to repeat without a
click: their noise is shaped in the frequency domain over the whole loop (circular) and every tone has
a whole number of periods in the loop.

Footsteps (Step/) are synthetic stand-ins too (v2, physically inspired), for wood and concrete; swap them for
recordings when you have them.
Not here on purpose (need real recordings): voices, breathing, door creaks.
"""

import os
import sys
import wave

import numpy as np

SR = 44100
TAU = 2.0 * np.pi


# ----------------------------------------------------------------------------------------------- basics

def n_of(seconds):
    return int(round(seconds * SR))


def tvec(seconds):
    return np.arange(n_of(seconds)) / SR


def silence(seconds):
    return np.zeros(n_of(seconds))


def place(buf, sig, at, gain=1.0):
    """Mixes sig into buf starting at 'at' seconds (cut at the end of buf)."""
    i = n_of(at)
    if i >= len(buf):
        return buf
    m = min(len(sig), len(buf) - i)
    buf[i:i + m] += sig[:m] * gain
    return buf


def place_wrap(buf, sig, at, gain=1.0):
    """Like place, but what runs past the end continues at the start (for loops)."""
    i = n_of(at) % len(buf)
    sig = sig[:len(buf)] * gain
    m = min(len(sig), len(buf) - i)
    buf[i:i + m] += sig[:m]
    if m < len(sig):
        buf[:len(sig) - m] += sig[m:]
    return buf


def fade(sig, fin=0.002, fout=0.005):
    out = sig.copy()
    a, b = n_of(fin), n_of(fout)
    if a > 0:
        out[:a] *= np.linspace(0.0, 1.0, a)
    if b > 0:
        out[-b:] *= np.linspace(1.0, 0.0, b)
    return out


def exp_env(seconds, decay, attack=0.001):
    t = tvec(seconds)
    env = np.exp(-t / max(decay, 1e-6))
    a = n_of(attack)
    if a > 0:
        env[:a] *= np.linspace(0.0, 1.0, a)
    return env


def bell_env(seconds, peak=0.5, power=2.0):
    """Smooth rise and fall; peak = where the top is (0..1 of the length)."""
    x = np.linspace(0.0, 1.0, n_of(seconds))
    up = np.clip(x / max(peak, 1e-6), 0, 1)
    down = np.clip((1 - x) / max(1 - peak, 1e-6), 0, 1)
    return (np.sin(np.minimum(up, down) * np.pi / 2)) ** power


def sine_sweep(seconds, f0, f1, curve="exp", phase=0.0):
    n = n_of(seconds)
    if curve == "exp":
        f = f0 * (f1 / f0) ** np.linspace(0, 1, n)
    else:
        f = np.linspace(f0, f1, n)
    ph = phase + np.cumsum(f) * TAU / SR
    return np.sin(ph)


def tone(seconds, freq, partials=((1.0, 1.0),), phase=0.0):
    t = tvec(seconds)
    out = np.zeros_like(t)
    for mult, amp in partials:
        out += amp * np.sin(TAU * freq * mult * t + phase)
    return out


def white(seconds, rng):
    return rng.standard_normal(n_of(seconds))


# ------------------------------------------------------------------------------------------- filters

def biquad(x, kind, f0, q=0.707, gain_db=0.0):
    """RBJ cookbook biquad, direct form I (time domain: for one-shots)."""
    w0 = TAU * f0 / SR
    cw, sw = np.cos(w0), np.sin(w0)
    alpha = sw / (2 * q)
    A = 10 ** (gain_db / 40)
    if kind == "lp":
        b = [(1 - cw) / 2, 1 - cw, (1 - cw) / 2]
        a = [1 + alpha, -2 * cw, 1 - alpha]
    elif kind == "hp":
        b = [(1 + cw) / 2, -(1 + cw), (1 + cw) / 2]
        a = [1 + alpha, -2 * cw, 1 - alpha]
    elif kind == "bp":
        b = [alpha, 0.0, -alpha]
        a = [1 + alpha, -2 * cw, 1 - alpha]
    elif kind == "peak":
        b = [1 + alpha * A, -2 * cw, 1 - alpha * A]
        a = [1 + alpha / A, -2 * cw, 1 - alpha / A]
    else:
        raise ValueError(kind)
    b = np.array(b) / a[0]
    a = np.array(a) / a[0]
    y = np.zeros_like(x)
    x1 = x2 = y1 = y2 = 0.0
    b0, b1, b2 = b
    _, a1, a2 = a
    for i in range(len(x)):
        xi = x[i]
        yi = b0 * xi + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1 = x1, xi
        y2, y1 = y1, yi
        y[i] = yi
    return y


def sweep_bp(x, f_start, f_end, q=2.0, block=256):
    """Band-pass whose centre glides from f_start to f_end (state-variable filter, per-sample)."""
    n = len(x)
    fc = f_start * (f_end / f_start) ** np.linspace(0, 1, n)
    y = np.zeros(n)
    low = band = 0.0
    damp = 1.0 / q
    for i in range(n):
        f = 2 * np.sin(np.pi * min(fc[i], SR / 6) / SR)
        high = x[i] - low - damp * band
        band += f * high
        low += f * band
        y[i] = band
    return y


def spectral_shape(x, gain_fn):
    """Circular (FFT) filter: gain_fn(freqs) -> linear gain. Seamless for loops."""
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    return np.fft.irfft(X * gain_fn(f), n=len(x))


def lp_curve(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (f / fc) ** (2 * order))


def hp_curve(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (fc / np.maximum(f, 1e-3)) ** (2 * order))


def bp_curve(lo, hi, order=2):
    l, h = hp_curve(lo, order), lp_curve(hi, order)
    return lambda f: l(f) * h(f)


def colored_noise(seconds, rng, slope_db_per_oct=-6.0, lo=20.0, hi=20000.0):
    """Circular noise with a spectral slope (-3 pink, -6 brown). Loops seamlessly."""
    x = white(seconds, rng)

    def g(f):
        ff = np.maximum(f, 1.0)
        tilt = (ff / 1000.0) ** (slope_db_per_oct / 6.0206)
        return tilt * bp_curve(lo, hi, 2)(f)

    y = spectral_shape(x, g)
    return y / (np.max(np.abs(y)) + 1e-9)


def softclip(x, drive=1.0):
    return np.tanh(x * drive) / np.tanh(drive)


def normalize(x, peak_db=-1.0):
    p = np.max(np.abs(x))
    if p < 1e-9:
        return x
    return x / p * (10 ** (peak_db / 20))


def loop_freq(f, loop_seconds):
    """Rounds a frequency so it has a whole number of periods in the loop."""
    return max(1, round(f * loop_seconds)) / loop_seconds


# ------------------------------------------------------------------------------------- building blocks

def modal(seconds, modes, rng=None, strike_noise=0.0, strike_len=0.003, strike_hp=2000.0):
    """Struck object: sum of decaying sines [(freq, decay s, amp)] + an optional noise strike."""
    out = np.zeros(n_of(seconds))
    for f, d, a in modes:
        ph = rng.uniform(0, TAU) if rng is not None else 0.0
        out += a * np.sin(TAU * f * tvec(seconds) + ph) * exp_env(seconds, d, attack=0.0005)
    if strike_noise > 0 and rng is not None:
        s = white(strike_len, rng) * np.linspace(1, 0, n_of(strike_len)) ** 2
        s = biquad(s, "hp", strike_hp)
        place(out, s, 0.0, strike_noise)
    return out


def click(rng, body=2500.0, bright=6000.0, length=0.04, weight=1.0):
    """Small plastic / metal click."""
    m = modal(length, [(body, 0.006, 1.0), (body * 1.71, 0.004, 0.6), (bright, 0.002, 0.5)],
              rng, strike_noise=1.2, strike_len=0.002, strike_hp=1500)
    thump = np.sin(TAU * 140 * tvec(length)) * exp_env(length, 0.008) * 0.6 * weight
    return fade(m + thump, 0.0, 0.004)


def blip(seconds, f0, f1=None, decay=None, harm=0.15, attack=0.003):
    f1 = f0 if f1 is None else f1
    s = sine_sweep(seconds, f0, f1)
    s += harm * sine_sweep(seconds, f0 * 2, f1 * 2)
    env = exp_env(seconds, decay if decay else seconds * 0.35, attack=attack)
    return fade(s * env, 0.0, 0.004)


def swish(seconds, rng, f_start, f_end, q=1.5, peak=0.5):
    s = sweep_bp(white(seconds, rng), f_start, f_end, q=q)
    return s * bell_env(seconds, peak=peak, power=1.5)


def marimba(seconds, freq, rng=None):
    t = tvec(seconds)
    s = np.sin(TAU * freq * t) * np.exp(-t / 0.35)
    s += 0.35 * np.sin(TAU * freq * 3.93 * t) * np.exp(-t / 0.06)
    s += 0.12 * np.sin(TAU * freq * 9.2 * t) * np.exp(-t / 0.02)
    return fade(s, 0.001, 0.01)


def bell(seconds, freq, decay=0.6):
    t = tvec(seconds)
    s = np.sin(TAU * freq * t) * np.exp(-t / decay)
    s += 0.4 * np.sin(TAU * freq * 2.76 * t) * np.exp(-t / (decay * 0.35))
    s += 0.15 * np.sin(TAU * freq * 5.4 * t) * np.exp(-t / (decay * 0.15))
    return fade(s, 0.002, 0.02)


def mains_hum(seconds, base=50.0, harmonics=((1, 0.5), (2, 1.0), (3, 0.35), (4, 0.25), (6, 0.12), (8, 0.06))):
    t = tvec(seconds)
    out = np.zeros_like(t)
    for h, a in harmonics:
        out += a * np.sin(TAU * base * h * t)
    return out


def crackle(seconds, rng, density=300.0, hp=1500.0):
    """Sparse random impulses (sparks)."""
    n = n_of(seconds)
    x = np.zeros(n)
    count = int(density * seconds)
    idx = rng.integers(0, n, count)
    x[idx] = rng.uniform(-1, 1, count) * rng.uniform(0.2, 1.0, count) ** 2
    return biquad(x, "hp", hp)


def thud(seconds, f0, f1, decay):
    return sine_sweep(seconds, f0, f1) * exp_env(seconds, decay, attack=0.001)


# --------------------------------------------------------------------------------------------- sounds
# Each returns (mono or stereo float array). Stereo = shape (n, 2).

def phone_raise(rng):
    out = silence(0.4)
    place(out, swish(0.3, rng, 700, 2600, q=1.2, peak=0.6), 0.0, 0.5)
    place(out, blip(0.06, 1500, 1800, decay=0.02), 0.28, 0.12)
    return lp(out, 6000)


def phone_stow(rng):
    out = silence(0.4)
    place(out, click(rng, body=1800, bright=4000, length=0.03, weight=0.3), 0.0, 0.12)
    place(out, swish(0.3, rng, 2400, 600, q=1.2, peak=0.4), 0.04, 0.5)
    return lp(out, 6000)


def phone_navigate(rng):
    return lp(blip(0.035, 2200, 2000, decay=0.008, harm=0.05), 7000)


def phone_select(rng):
    out = silence(0.12)
    place(out, click(rng, body=2000, bright=5000, length=0.03, weight=0.2), 0.0, 0.35)
    place(out, blip(0.09, 1320, 1320, decay=0.03), 0.004, 0.5)
    return out


def phone_back(rng):
    return blip(0.1, 1100, 780, decay=0.035)


def phone_buzz(rng):
    """One vibration burst (0.4 s, matches the phone's 0.4 s on / 0.6 s off shake)."""
    d = 0.4
    t = tvec(d)
    motor = np.sign(np.sin(TAU * 165 * t)) * 0.6 + np.sin(TAU * 165 * t)
    motor = lp(motor, 900)
    rattle = biquad(white(d, rng), "bp", 2400, q=3) * (0.5 + 0.5 * np.sin(TAU * 165 * t)) ** 4
    env = bell_env(d, peak=0.1, power=0.4)
    return fade((motor + rattle * 0.5) * env, 0.01, 0.03)


def msg_notification(rng):
    out = silence(0.9)
    place(out, bell(0.7, 880, 0.35), 0.0, 0.7)
    place(out, bell(0.75, 1318.5, 0.4), 0.11, 0.6)
    return out


def msg_received(rng):
    return blip(0.12, 600, 940, decay=0.04, harm=0.2)


def msg_sent(rng):
    out = silence(0.3)
    place(out, swish(0.22, rng, 900, 4500, q=2.0, peak=0.7), 0.0, 0.35)
    place(out, blip(0.16, 500, 1300, decay=0.06, harm=0.1), 0.03, 0.45)
    return out


def call_ring(rng):
    """One ring: an original two-bar marimba motif (~2 s). The call component repeats it every Ring Interval (3.5 s)."""
    L = 2.2
    out = silence(L)
    notes = [(0.00, 659.3), (0.16, 784.0), (0.32, 987.8), (0.48, 784.0),
             (0.80, 659.3), (0.96, 784.0), (1.12, 1174.7), (1.28, 987.8)]
    for at, f in notes:
        place(out, marimba(0.6, f), at, 0.8)
    for at, f in notes[:4]:
        place(out, marimba(0.6, f * 0.5), at, 0.25)
    out[-n_of(0.01):] *= np.linspace(1, 0, n_of(0.01))
    return out


def call_answer(rng):
    out = silence(0.25)
    place(out, blip(0.09, 660, 660, decay=0.04), 0.0, 0.6)
    place(out, blip(0.12, 990, 990, decay=0.05), 0.08, 0.6)
    return out


def call_hangup(rng):
    out = silence(0.5)
    for i, f in enumerate((880, 660, 440)):
        b = tone(0.09, f, ((1, 1), (3, 0.08)))
        place(out, fade(b, 0.004, 0.01), i * 0.13, 0.5)
    return out


def cam_shutter(rng):
    out = silence(0.25)
    for at, g, body in ((0.0, 1.0, 2600), (0.065, 0.8, 2100)):
        c = modal(0.06, [(body, 0.01, 1), (body * 1.9, 0.006, 0.6), (420, 0.015, 0.5)], rng,
                  strike_noise=2.0, strike_len=0.006, strike_hp=1200)
        place(out, c, at, g)
    place(out, biquad(white(0.07, rng), "bp", 3500, q=0.8) * bell_env(0.07, 0.3), 0.0, 0.3)
    return out


def cam_zoom(rng):
    return click(rng, body=3200, bright=7000, length=0.02, weight=0.0) * 0.5


def cam_mode(rng):
    out = silence(0.15)
    place(out, blip(0.06, 1200, 1200, decay=0.02), 0.0, 0.5)
    place(out, blip(0.08, 1600, 1600, decay=0.03), 0.05, 0.5)
    return out


def cam_error(rng):
    out = silence(0.35)
    for at in (0.0, 0.16):
        t = tvec(0.12)
        sq = np.sign(np.sin(TAU * 196 * t)) * 0.5 + np.sin(TAU * 196 * t)
        place(out, fade(lp(sq, 1800), 0.004, 0.015), at, 0.5)
    return out


def metal_box(rng, strength=1.0, low=1.0):
    modes = [(310 * low, 0.18, 1.0), (742 * low, 0.12, 0.7), (1290 * low, 0.08, 0.5),
             (2210 * low, 0.05, 0.4), (3730 * low, 0.03, 0.3)]
    return modal(0.5, modes, rng, strike_noise=1.5 * strength, strike_len=0.008, strike_hp=800)


def fuse_lid_open(rng):
    out = silence(0.7)
    place(out, click(rng, body=1900, bright=4500, length=0.04, weight=0.6), 0.0, 0.6)       # latch
    sq = sine_sweep(0.22, 1150, 1500) * (0.6 + 0.4 * np.sin(TAU * 38 * tvec(0.22)))           # hinge squeak
    place(out, lp(sq * bell_env(0.22, 0.5), 5000), 0.05, 0.12)
    place(out, metal_box(rng, 0.6), 0.25, 0.5)                                                 # swings to the stop
    return out


def fuse_lid_close(rng):
    out = silence(0.6)
    place(out, metal_box(rng, 1.2, low=0.9), 0.0, 0.9)
    place(out, thud(0.12, 120, 60, 0.04), 0.0, 0.7)
    place(out, click(rng, body=2100, bright=5000, length=0.04, weight=0.6), 0.03, 0.6)        # latch
    return out


def breaker_snap(rng, weight=1.0, pitch=1.0):
    out = silence(0.18)
    place(out, click(rng, body=1700 * pitch, bright=4200 * pitch, length=0.05, weight=weight), 0.0, 0.8)
    place(out, click(rng, body=2300 * pitch, bright=5200 * pitch, length=0.04, weight=0.4), 0.012, 0.6)
    place(out, thud(0.1, 160, 90, 0.025), 0.0, 0.5 * weight)
    return out


def relay_clunk(rng):
    out = silence(0.3)
    place(out, thud(0.2, 95, 45, 0.06), 0.0, 1.0)
    place(out, metal_box(rng, 0.8, low=0.6), 0.0, 0.5)
    place(out, breaker_snap(rng, 1.2, 0.8), 0.0, 0.8)
    return out


def fuse_power_down(rng):
    d = 2.2
    out = silence(d)
    place(out, relay_clunk(rng), 0.0, 0.9)
    # hum winding down: base 50 -> 18 Hz, harmonics follow, fading
    n = n_of(d)
    base = 50 * (18 / 50) ** np.linspace(0, 1, n) ** 0.7
    ph = np.cumsum(base) * TAU / SR
    hum = 0.5 * np.sin(ph) + 1.0 * np.sin(2 * ph) + 0.3 * np.sin(3 * ph) + 0.15 * np.sin(5 * ph)
    hum *= np.exp(-np.arange(n) / SR / 0.7)
    whine = sine_sweep(d, 3200, 180) * np.exp(-np.arange(n) / SR / 0.45) * 0.06
    place(out, (hum * 0.45 + whine), 0.02)
    return out


def fuse_power_up(rng):
    d = 2.0
    out = silence(d)
    place(out, relay_clunk(rng), 0.0, 0.9)
    n = n_of(d - 0.05)
    t = np.arange(n) / SR
    swell = 1 - np.exp(-t / 0.35)
    hum = mains_hum(d - 0.05) * swell * (0.35 + 0.65 * np.exp(-t / 0.8))
    buzz = crackle(d - 0.05, rng, density=900, hp=2500) * np.exp(-t / 0.25) * 2.5
    place(out, hum * 0.35 + buzz, 0.05)
    out[-n_of(0.2):] *= np.linspace(1, 0, n_of(0.2))
    return out


def fuse_switch_flip(rng):
    return breaker_snap(rng, 1.0, 1.0)


def fuse_mistake(rng):
    d = 0.9
    out = silence(d)
    t = tvec(0.55)
    buzz = np.sign(np.sin(TAU * 100 * t)) + 0.5 * np.sin(TAU * 300 * t)
    buzz = softclip(buzz * (1 + 0.5 * rng.standard_normal(len(t))), 2.5)
    buzz = lp(buzz, 3500) * bell_env(0.55, 0.08, 0.6)
    place(out, buzz, 0.0, 0.5)
    place(out, crackle(0.6, rng, density=2500, hp=1800) * bell_env(0.6, 0.05, 0.5), 0.0, 2.0)
    place(out, thud(0.15, 200, 60, 0.04), 0.0, 0.8)                                          # pop
    place(out, breaker_snap(rng, 1.0, 0.85), 0.42, 0.7)                                      # breaker trips
    return out


def fuse_switch_reset(rng):
    out = silence(0.75)
    for i in range(5):
        place(out, breaker_snap(rng, 0.7, rng.uniform(0.9, 1.1)), i * 0.11 + rng.uniform(0, 0.015), 0.6)
    return out


def fuse_solved(rng):
    out = silence(1.6)
    place(out, relay_clunk(rng), 0.0, 1.0)
    place(out, relay_clunk(rng), 0.09, 0.7)
    n = n_of(1.4)
    t = np.arange(n) / SR
    hum = mains_hum(1.4) * (1 - np.exp(-t / 0.15)) * np.exp(-t / 0.6)
    place(out, hum * 0.3, 0.12)
    return out


def light_switch_click(rng):
    out = silence(0.08)
    place(out, click(rng, body=2600, bright=5800, length=0.05, weight=0.7), 0.0, 0.9)
    place(out, click(rng, body=3400, bright=7000, length=0.03, weight=0.2), 0.006, 0.4)
    return out


def lamp_flicker(rng):
    d = 1.2
    n = n_of(d)
    t = np.arange(n) / SR
    hum = mains_hum(d, harmonics=((2, 1.0), (4, 0.4), (6, 0.3), (10, 0.15)))
    gate = np.zeros(n)
    i = 0
    while i < n:                                 # random on / off bursts
        on = int(rng.uniform(0.01, 0.09) * SR)
        off = int(rng.uniform(0.005, 0.07) * SR)
        gate[i:i + on] = rng.uniform(0.4, 1.0)
        i += on + off
    gate = lp(gate, 200)
    sparks = crackle(d, rng, density=500, hp=2500)
    out = (hum * 0.3 + sparks * 1.5) * gate
    out *= np.exp(-t / 0.9)
    return fade(out, 0.002, 0.05)


def lamp_hum_loop(rng):
    """Quiet 50 Hz transformer / bulb hum, 4 s loop."""
    L = 4.0
    hum = mains_hum(L, harmonics=((1, 0.25), (2, 1.0), (3, 0.2), (4, 0.35), (6, 0.15), (8, 0.08), (12, 0.04)))
    hiss = colored_noise(L, rng, -3.0, lo=3000, hi=9000) * 0.05
    wob = 1 + 0.08 * np.sin(TAU * loop_freq(0.5, L) * tvec(L))
    return hum * wob * 0.4 + hiss


def flashlight_on(rng):
    out = silence(0.08)
    place(out, click(rng, body=2900, bright=6500, length=0.04, weight=0.5), 0.0, 0.9)
    return out


def flashlight_off(rng):
    out = silence(0.08)
    place(out, click(rng, body=2300, bright=5200, length=0.04, weight=0.6), 0.0, 0.9)
    return out


def item_pickup(rng):
    out = silence(0.25)
    place(out, swish(0.18, rng, 600, 1800, q=1.0, peak=0.35), 0.0, 0.5)
    place(out, thud(0.05, 260, 160, 0.012), 0.06, 0.3)
    return lp(out, 5000)


def ui_hover(rng):
    return lp(blip(0.05, 900, 880, decay=0.012, harm=0.05), 4000) * 0.6


def ui_click(rng):
    out = silence(0.25)
    place(out, thud(0.2, 180, 90, 0.05), 0.0, 0.7)
    place(out, click(rng, body=1500, bright=3500, length=0.03, weight=0.2), 0.0, 0.3)
    return lp(out, 5000)


def ui_back(rng):
    out = silence(0.25)
    place(out, thud(0.2, 140, 65, 0.05), 0.0, 0.7)
    place(out, blip(0.12, 600, 420, decay=0.04, harm=0.05), 0.0, 0.25)
    return lp(out, 4000)


def heartbeat_loop(rng):
    """4 beats at 75 bpm (3.2 s loop): 'lub' then a softer 'dub'."""
    L = 3.2
    out = silence(L)
    beat = 60.0 / 75.0
    for k in range(4):
        at = k * beat
        place(out, thud(0.18, 72, 42, 0.05), at, 1.0)
        place_wrap(out, thud(0.15, 80, 50, 0.04), at + 0.27, 0.6)
    out = spectral_shape(out, lp_curve(180))
    return out


def amb_room_tone_loop(rng):
    """30 s stereo room tone: low rumble + faint air, slow breathing level."""
    L = 30.0
    t = tvec(L)
    ch = []
    for c in range(2):
        rumble = colored_noise(L, rng, -6.0, lo=25, hi=400)
        air = colored_noise(L, rng, -3.0, lo=400, hi=6000) * 0.08
        mod = 1 + 0.15 * np.sin(TAU * loop_freq(0.05, L) * t + c) + 0.07 * np.sin(TAU * loop_freq(0.13, L) * t)
        ch.append((rumble + air) * mod)
    return np.stack(ch, axis=1)


def amb_drone_loop(rng):
    """40 s stereo dark drone: detuned low partials (A, Bb, E) + filtered wind, all loop-locked."""
    L = 40.0
    t = tvec(L)
    roots = [55.0, 58.27, 82.41, 110.0, 116.54, 164.81]
    amps = [1.0, 0.5, 0.6, 0.35, 0.25, 0.2]
    ch = []
    for c in range(2):
        s = np.zeros_like(t)
        for f, a in zip(roots, amps):
            for det in (-0.6, 0.0, 0.7):
                ff = loop_freq(f + det + (0.15 if c else -0.15), L)
                ph = rng.uniform(0, TAU)
                lfo = 0.6 + 0.4 * np.sin(TAU * loop_freq(rng.uniform(0.03, 0.09), L) * t + rng.uniform(0, TAU))
                s += a * lfo * (np.sin(TAU * ff * t + ph) + 0.3 * np.sin(TAU * 2 * ff * t + ph))
        wind = colored_noise(L, rng, -3.0, lo=150, hi=1200)
        wlfo = 0.5 + 0.5 * np.sin(TAU * loop_freq(0.07, L) * t + c * 1.3)
        s = s / np.max(np.abs(s)) + wind * wlfo * 0.35
        ch.append(s)
    return np.stack(ch, axis=1)


def music_tension_loop(rng):
    """24 s stereo tension bed: sub pulse at 60 bpm, dissonant high cluster with tremolo, drone."""
    L = 24.0
    t = tvec(L)
    ch = []
    for c in range(2):
        s = np.zeros_like(t)
        # drone
        for f, a in ((41.2, 1.0), (43.65, 0.5), (82.4, 0.4)):
            s += a * np.sin(TAU * loop_freq(f + (0.1 if c else 0), L) * t)
        # cluster (E6, F6, A#5) with slow swells + tremolo
        for f, a in ((1318.5, 0.35), (1396.9, 0.3), (932.3, 0.3), (987.8, 0.2), (466.2, 0.25), (493.9, 0.2)):
            ff = loop_freq(f, L)
            swell = 0.5 + 0.5 * np.sin(TAU * loop_freq(1 / 12, L) * t + rng.uniform(0, TAU))
            trem = 0.7 + 0.3 * np.sin(TAU * loop_freq(5.5, L) * t)
            vib = 2.0 * np.sin(TAU * loop_freq(4.8, L) * t)
            s += a * swell * trem * np.sin(TAU * ff * t + vib)
        # pulse
        for k in range(int(L)):
            place_wrap(s, thud(0.5, 60, 35, 0.15), k, 0.9 if k % 4 == 0 else 0.55)
        ch.append(s)
    return np.stack(ch, axis=1)


def music_chase_loop(rng):
    """8 s stereo chase bed at 120 bpm: drums on a broken pattern, distorted bass ostinato, screech."""
    L = 8.0
    t = tvec(L)
    beat = 0.5
    ch = []
    kick_pattern = [0, 0.75, 1.5, 2, 2.5, 3.25, 3.5]
    for c in range(2):
        s = np.zeros_like(t)
        for bar in range(4):
            for p in kick_pattern:
                at = bar * 2.0 + p * beat
                place_wrap(s, thud(0.3, 110, 40, 0.08), at, 1.0)
                place_wrap(s, biquad(white(0.06, rng), "bp", 900, q=0.7) * exp_env(0.06, 0.015), at, 0.4)
        # bass ostinato: 16th notes on E1 / F1
        bass_notes = [82.4, 82.4, 87.3, 82.4, 82.4, 98.0, 87.3, 82.4]
        for k in range(32):
            f = bass_notes[k % len(bass_notes)]
            seg = tone(0.24, f, ((1, 1.0), (2, 0.7), (3, 0.5), (4, 0.35), (5, 0.2)))
            seg = softclip(seg * exp_env(0.24, 0.12), 3.0)
            place_wrap(s, fade(seg, 0.003, 0.02), k * 0.25, 0.7)
        # screech
        ff = loop_freq(1760 + (5 if c else 0), L)
        vib = 6 * np.sin(TAU * loop_freq(7, L) * t)
        scr = np.sin(TAU * ff * t + vib) + 0.5 * np.sin(TAU * loop_freq(1864.7, L) * t)
        s += scr * 0.2 * (0.5 + 0.5 * np.sin(TAU * loop_freq(0.25, L) * t))
        ch.append(spectral_shape(s, lp_curve(7000)))
    return np.stack(ch, axis=1)


def sting_chase(rng):
    d = 3.0
    t = tvec(d)
    s = np.zeros_like(t)
    place(s, thud(1.2, 70, 28, 0.4), 0.0, 1.2)
    place(s, biquad(white(0.4, rng), "lp", 2500) * exp_env(0.4, 0.08), 0.0, 0.6)
    for f in (233.1, 246.9, 349.2, 370.0, 523.3):          # brass-like dissonant cluster
        saw = 2 * ((f * t + rng.uniform(0, 1)) % 1.0) - 1
        s += saw * 0.12 * exp_env(d, 0.9, attack=0.02)
    s += sine_sweep(d, 900, 2600) * 0.12 * bell_env(d, 0.35, 1.0)  # rising screech
    return fade(lp(softclip(s, 1.4), 6000), 0.001, 0.2)


def jumpscare(rng):
    d = 2.2
    t = tvec(d)
    s = np.zeros_like(t)
    place(s, thud(1.0, 90, 30, 0.3), 0.0, 1.3)
    place(s, white(0.8, rng) * exp_env(0.8, 0.18, attack=0.002), 0.0, 0.7)
    for f in (1480, 1568, 2093, 2217, 2960):              # screech
        vib = 10 * np.sin(TAU * rng.uniform(9, 14) * t)
        s += np.sin(TAU * f * t + vib) * 0.4 * exp_env(d, 0.7, attack=0.003)
    return fade(softclip(lp(s, 9000), 2.0), 0.0005, 0.25)


def lp(x, fc):
    if x.ndim == 2:
        return np.stack([lp(x[:, i], fc) for i in range(x.shape[1])], axis=1)
    return biquad(x, "lp", fc)


# ------------------------------------------------------------------------------------------- catalogue
# (category, name, function, peak dBFS, is loop)

SOUNDS = [
    ("Phone", "Raise", phone_raise, -8, False),
    ("Phone", "Stow", phone_stow, -8, False),
    ("Phone", "Navigate", phone_navigate, -16, False),
    ("Phone", "Select", phone_select, -12, False),
    ("Phone", "Back", phone_back, -13, False),
    ("Phone", "Buzz", phone_buzz, -8, False),
    ("Msg", "Notification", msg_notification, -8, False),
    ("Msg", "Received", msg_received, -12, False),
    ("Msg", "Sent", msg_sent, -12, False),
    ("Call", "Ring", call_ring, -6, False),
    ("Call", "Answer", call_answer, -10, False),
    ("Call", "HangUp", call_hangup, -10, False),
    ("Cam", "Shutter", cam_shutter, -6, False),
    ("Cam", "Zoom", cam_zoom, -18, False),
    ("Cam", "Mode", cam_mode, -14, False),
    ("Cam", "Error", cam_error, -12, False),
    ("Fuse", "LidOpen", fuse_lid_open, -4, False),
    ("Fuse", "LidClose", fuse_lid_close, -3, False),
    ("Fuse", "PowerDown", fuse_power_down, -3, False),
    ("Fuse", "PowerUp", fuse_power_up, -3, False),
    ("Fuse", "SwitchFlip", fuse_switch_flip, -4, False),
    ("Fuse", "Mistake", fuse_mistake, -2, False),
    ("Fuse", "SwitchReset", fuse_switch_reset, -5, False),
    ("Fuse", "Solved", fuse_solved, -3, False),
    ("Light", "SwitchClick", light_switch_click, -5, False),
    ("Light", "Flicker", lamp_flicker, -6, False),
    ("Light", "Hum_Loop", lamp_hum_loop, -12, True),
    ("Light", "FlashlightOn", flashlight_on, -8, False),
    ("Light", "FlashlightOff", flashlight_off, -8, False),
    ("Item", "Pickup", item_pickup, -10, False),
    ("UI", "Hover", ui_hover, -20, False),
    ("UI", "Click", ui_click, -10, False),
    ("UI", "Back", ui_back, -11, False),
    ("Player", "Heartbeat_Loop", heartbeat_loop, -3, True),
    ("Amb", "RoomTone_Loop", amb_room_tone_loop, -20, True),
    ("Amb", "Drone_Loop", amb_drone_loop, -14, True),
    ("Music", "Tension_Loop", music_tension_loop, -6, True),
    ("Music", "Chase_Loop", music_chase_loop, -4, True),
    ("Music", "ChaseSting", sting_chase, -2, False),
    ("Stalker", "Jumpscare", jumpscare, -1, False),
]



# ------------------------------------------------------------------------------------------- footsteps
# Synthetic stand-ins, v2 (physically inspired). One step = the sole's contact force (sharp rise at the heel edge,
# then the weight spreading) convolved with the floor's impulse response (board modes + decaying noise bands,
# radiating poorly in the lows), a hard heel click, a grainy sole scuff, sometimes a board creak (stick-slip pulse
# train through board resonances), and finally a small room (early reflections + decaying tail). Heel, then toe.
# Each file gets its own spot on the same floor. Still placeholders: swap for recorded steps when you have them.

def fft_conv(a, b):
    n = len(a) + len(b) - 1
    m = 1 << (n - 1).bit_length()
    return np.fft.irfft(np.fft.rfft(a, m) * np.fft.rfft(b, m), m)[:n]


def fft_filter(x, gain_fn):
    """Linear (zero-padded) FFT filter, zero phase. gain_fn(freqs) -> gain."""
    n = len(x)
    m = 1 << (2 * n - 1).bit_length()
    f = np.fft.rfftfreq(m, 1.0 / SR)
    y = np.fft.irfft(np.fft.rfft(x, m) * gain_fn(f), m)[:n]
    return y


def band(lo, hi, order=2):
    def g(f):
        ff = np.maximum(f, 1e-3)
        return 1.0 / np.sqrt(1 + (lo / ff) ** (2 * order)) / np.sqrt(1 + (ff / hi) ** (2 * order))
    return g


def t60_env(seconds, t60):
    return np.exp(-6.91 * tvec(seconds) / max(t60, 1e-4))


def decaying_noise(rng, seconds, bands):
    """Sum of noise bands [(lo, hi, gain, t60)], each with its own exponential decay. Classic IR model."""
    out = np.zeros(n_of(seconds))
    for lo, hi, g, t60 in bands:
        x = fft_filter(rng.standard_normal(n_of(seconds)), band(lo, hi, 2))
        x /= np.sqrt(np.mean(x ** 2)) + 1e-12
        out += g * x * t60_env(seconds, t60)
    return out


def modes_ir(rng, seconds, modes):
    t = tvec(seconds)
    out = np.zeros_like(t)
    for f, t60, a in modes:
        out += a * np.sin(TAU * f * t + rng.uniform(0, TAU)) * np.exp(-6.91 * t / t60)
    return out


# ----------------------------------------------------------------------------------------------- floors

def radiation(fc):
    """A floor patch radiates poorly below ~fc (efficiency falls ~f^2): second-order high-pass."""
    return lambda f: 1.0 / (1.0 + (fc / np.maximum(f, 1e-3)) ** 2)


class Floor:
    def __init__(self, kind, seed, rad_hz=None, low_gain=None):
        r = np.random.default_rng(seed)
        self.kind = kind
        self.rad_hz = rad_hz if rad_hz is not None else (200.0 if kind == "wood" else 400.0)
        self.low_gain = low_gain if low_gain is not None else (0.04 if kind == "wood" else 0.03)
        # the sole's edge makes the floor 'tock': lift above fc, capped (a soft sole would not reach this)
        fc, cap = (900.0, 5.0) if kind == "wood" else (400.0, 14.0)
        self.presence = lambda f: np.minimum(np.sqrt(1 + (f / fc) ** 2), cap) / np.sqrt(1 + (f / 9000.0) ** 4)
        if kind == "wood":
            # a few hollow low modes of the board over joists, then a dense mid band
            self.low = [(r.uniform(95, 130), r.uniform(0.07, 0.11), 1.0),
                        (r.uniform(165, 230), r.uniform(0.05, 0.08), 0.8),
                        (r.uniform(270, 340), r.uniform(0.04, 0.06), 0.55)]
            self.mid_f = np.sort(r.uniform(380, 3200, 34))
            self.mid_a = r.lognormal(0, 0.45, 34)
        else:
            self.low = [(r.uniform(70, 90), r.uniform(0.02, 0.03), 0.6)]
            self.mid_f = np.sort(r.uniform(600, 5000, 20))
            self.mid_a = r.lognormal(0, 0.5, 20)

    def ir(self, rng, var=0.06):
        """Floor impulse response for one step: same floor, slightly different board / spot each time."""
        d = 0.35
        k = rng.uniform(1 - var, 1 + var)
        if self.kind == "wood":
            low = [(f * k * rng.uniform(0.97, 1.03), t, a * rng.uniform(0.6, 1.2)) for f, t, a in self.low]
            mids = []
            for f, a in zip(self.mid_f, self.mid_a):
                f = f * k * rng.uniform(0.985, 1.015)
                t60 = 0.16 * (400.0 / f) ** 0.75
                mids.append((f, t60, 0.35 * a * (400.0 / f) ** 0.55 * rng.uniform(0.5, 1.3)))
            out = modes_ir(rng, d, mids)
            out += decaying_noise(rng, d, [(150, 600, 0.25, 0.06), (600, 2000, 0.22, 0.035),
                                           (2000, 6000, 0.2, 0.015), (6000, 14000, 0.07, 0.006)])
            out = fft_filter(out, radiation(self.rad_hz)) + self.low_gain * modes_ir(rng, d, low)
        else:
            low = [(f * k, t, a) for f, t, a in self.low]
            mids = []
            for f, a in zip(self.mid_f, self.mid_a):
                f = f * k * rng.uniform(0.98, 1.02)
                mids.append((f, 0.03 * (800.0 / f) ** 0.4, 0.12 * a))
            out = modes_ir(rng, d, mids)
            out += decaying_noise(rng, d, [(120, 500, 0.15, 0.02), (500, 2500, 0.4, 0.02),
                                           (2500, 8000, 0.35, 0.012), (8000, 16000, 0.15, 0.005)])
            out = fft_filter(out, radiation(self.rad_hz)) + self.low_gain * modes_ir(rng, d, low)
        return out


# ------------------------------------------------------------------------------------------ excitation

def contact(rng, ms, rise_ms=0.5):
    """Force of a sole hitting the floor: a sharp rise (heel edge) then the weight spreading over 'ms'.
    The fast rise is what carries the knock; a smooth pulse would only give a dull thump."""
    n = n_of((ms * 3) / 1000.0) + n_of(0.004)
    t = tvec(n / SR) * 1000.0
    r = max(rise_ms, 0.05)
    out = np.where(t < r, t / r, np.exp(-(t - r) / max(ms / 2.5, 0.2)))
    for _ in range(rng.integers(1, 4)):                   # heel edge / sole flattening: tiny sub-hits
        i = rng.integers(0, max(1, n_of(ms / 1000.0)))
        w = max(3, n_of(rng.uniform(0.0003, 0.001)))
        seg = out[i:i + w]
        seg += rng.uniform(0.2, 0.6) * np.hanning(w)[: len(seg)]
    return out


def heel_click(rng, bright=1.0):
    """Hard heel edge: very short bright transient."""
    d = 0.012
    x = rng.standard_normal(n_of(d)) * np.exp(-tvec(d) / rng.uniform(0.0012, 0.002))
    return fft_filter(x, band(1800 * bright, 9000, 2))


def scuff(rng, seconds, lo=900, hi=5500, grit=0.0):
    """Sole friction: band noise with a soft swell, optional grit (sand on concrete)."""
    n = n_of(seconds)
    x = fft_filter(rng.standard_normal(n), band(lo, hi, 2))
    x /= np.sqrt(np.mean(x ** 2)) + 1e-12
    env = np.sin(np.linspace(0, np.pi, n)) ** 1.5
    # friction is grainy, not smooth hiss: amplitude-modulate with a random rough envelope
    rough = np.abs(fft_filter(rng.standard_normal(n), band(30, 400, 1)))
    rough /= rough.max() + 1e-12
    out = x * env * (0.35 + 0.65 * rough)
    if grit > 0:
        g = np.zeros(n)
        c = int(seconds * 900)
        idx = rng.integers(0, n, c)
        g[idx] = rng.uniform(-1, 1, c) * rng.uniform(0.1, 1, c) ** 3
        g = fft_filter(g, band(2500, 12000, 2)) * env
        out += grit * g / (np.max(np.abs(g)) + 1e-12) * 3.0
    return out


def creak(rng, seconds):
    """Stick-slip of a floor board under weight: gliding, jittery pulse train rung through board resonances."""
    n = n_of(seconds)
    rate0, rate1 = rng.uniform(70, 130), rng.uniform(45, 95)
    rate = rate0 * (rate1 / rate0) ** np.linspace(0, 1, n)
    rate *= 1 + 0.08 * fft_filter(rng.standard_normal(n), band(1, 25, 1)) * 8
    phase = np.cumsum(rate / SR)
    x = np.zeros(n)
    ticks = np.nonzero(np.diff(np.floor(phase)) > 0)[0]
    x[ticks] = rng.uniform(0.4, 1.0, len(ticks))
    res = [(rng.uniform(450, 700), 0.05, 1.0), (rng.uniform(900, 1300), 0.035, 0.7),
           (rng.uniform(1600, 2300), 0.02, 0.4), (rng.uniform(2600, 3400), 0.012, 0.2)]
    y = fft_conv(x, modes_ir(rng, 0.12, res))[:n]
    env = np.sin(np.linspace(0, np.pi, n)) ** 0.8 * np.linspace(0.6, 1, n)
    return y * env


# ----------------------------------------------------------------------------------------------- room

class Room:
    def __init__(self, kind, seed):
        r = np.random.default_rng(seed)
        d = 0.7
        if kind == "wood":       # small furnished room
            bands = [(60, 300, 1.0, 0.45), (300, 1200, 0.9, 0.42), (1200, 4000, 0.55, 0.3), (4000, 12000, 0.25, 0.16)]
            taps = [(r.uniform(0.003, 0.014), r.uniform(0.25, 0.5)) for _ in range(7)]
        else:                    # bare concrete: longer, brighter
            bands = [(60, 300, 1.0, 0.7), (300, 1200, 1.0, 0.75), (1200, 4000, 0.8, 0.6), (4000, 12000, 0.45, 0.35)]
            taps = [(r.uniform(0.003, 0.02), r.uniform(0.35, 0.6)) for _ in range(9)]
        tail = decaying_noise(r, d, bands)
        tail *= np.clip(tvec(d) / 0.015, 0, 1) ** 2             # diffuse field builds up after ~15 ms
        er = np.zeros(n_of(d))
        for at, g in taps:
            er[n_of(at)] += g * r.choice([-1, 1])
        er = fft_filter(er, band(80, 6000, 1))
        tail /= np.max(np.abs(tail))
        self.ir = er + 0.35 * tail
        self.ir[0] = 0.0

    def apply(self, dry, wet):
        y = fft_conv(dry, self.ir)
        y = y / (np.max(np.abs(y)) + 1e-12) * np.max(np.abs(dry))
        out = np.zeros(len(y))
        out[: len(dry)] += dry
        return out + wet * y


# ---------------------------------------------------------------------------------------------- steps

SHOE = dict(heel_ms=5.5, toe_ms=10.0, click=0.35)        # one pair of shoes for the whole game


def strike(rng, floor, strength, ms, click, rise=0.4):
    f = contact(rng, ms * rng.uniform(0.85, 1.15), rise)
    y = fft_conv(f, floor.ir(rng))
    y = fft_filter(y, floor.presence)
    y /= np.max(np.abs(y)) + 1e-12
    y *= strength
    if click > 0:
        place(y, heel_click(rng, bright=1.3 if floor.kind == "concrete" else 1.0), 0.0005,
              strength * click * rng.uniform(0.6, 1.3))
    return y


def step(rng, floor, room, run=False, land=False):
    d = 0.9 if land else 0.6
    dry = silence(d)
    s = rng.uniform(0.85, 1.0)
    conc = floor.kind == "concrete"
    if land:
        lag = rng.uniform(0.012, 0.03)                    # two feet, almost together, heavier and longer contact
        place(dry, strike(rng, floor, 1.0, 13.0, 0.15, 0.8), 0.004)
        place(dry, strike(rng, floor, 0.85, 12.0, 0.12, 1.0), 0.004 + lag)
        place(dry, strike(rng, floor, 0.35, 9.0, 0.0, 2.5), 0.004 + lag + rng.uniform(0.05, 0.08))   # weight settles
        place(dry, scuff(rng, 0.12, 700, 4500, grit=0.5 if conc else 0.0), 0.01, 0.05)
        if not conc:
            place(dry, creak(rng, rng.uniform(0.25, 0.4)), rng.uniform(0.06, 0.12), 0.05)
    else:
        heel_ms = SHOE["heel_ms"] * (0.8 if run else 1.0)
        gap = rng.uniform(0.03, 0.05) if run else rng.uniform(0.06, 0.11)
        place(dry, strike(rng, floor, s * (1.0 if run else 0.9), heel_ms, SHOE["click"]), 0.004)
        place(dry, strike(rng, floor, s * rng.uniform(0.3, 0.5), SHOE["toe_ms"], 0.05, 1.5), 0.004 + gap)
        sc_len = rng.uniform(0.05, 0.09) if run else rng.uniform(0.07, 0.13)
        sc_gain = (rng.uniform(0.05, 0.09) if run else rng.uniform(0.012, 0.03)) * (1.6 if conc else 1.0)
        place(dry, scuff(rng, sc_len, grit=1.0 if conc else 0.0), 0.004 + gap * rng.uniform(0.3, 0.9), sc_gain)
        if not conc and not run and rng.uniform() < 0.3:
            place(dry, creak(rng, rng.uniform(0.18, 0.35)), 0.004 + gap + rng.uniform(0.0, 0.06),
                  rng.uniform(0.025, 0.05))
    out = room.apply(dry, 0.22)
    out = fft_filter(out, lambda f: 1.0 / np.sqrt(1 + (75.0 / np.maximum(f, 1e-3)) ** 4))   # mic / game low cut
    out = out[: n_of(d)]
    return fade(out, 0.0, 0.05)


WOOD_FLOOR, WOOD_ROOM = Floor("wood", 11), Room("wood", 12)
CONCRETE_FLOOR, CONCRETE_ROOM = Floor("concrete", 21), Room("concrete", 22)
FLOORS = {"wood": (WOOD_FLOOR, WOOD_ROOM), "concrete": (CONCRETE_FLOOR, CONCRETE_ROOM)}


def _steps(surface, run, count):
    fl, rm = FLOORS[surface]
    return [(f"{surface.capitalize()}_{'Run' if run else 'Walk'}_{i + 1:02d}",
             (lambda rng, fl=fl, rm=rm, r=run: step(rng, fl, rm, run=r))) for i in range(count)]


FOOTSTEPS = (
    [("Step", name, fn, -4, False) for name, fn in _steps("wood", False, 8)] +
    [("Step", name, fn, -3, False) for name, fn in _steps("wood", True, 6)] +
    [("Step", "Wood_Land", lambda rng: step(rng, WOOD_FLOOR, WOOD_ROOM, land=True), -2, False)] +
    [("Step", name, fn, -4, False) for name, fn in _steps("concrete", False, 6)] +
    [("Step", name, fn, -3, False) for name, fn in _steps("concrete", True, 4)] +
    [("Step", "Concrete_Land", lambda rng: step(rng, CONCRETE_FLOOR, CONCRETE_ROOM, land=True), -2, False)]
)


def write_wav(path, data):
    data = np.asarray(data, dtype=np.float64)
    channels = 1 if data.ndim == 1 else data.shape[1]
    pcm = np.clip(np.round(data * 32767.0), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    only = set(sys.argv[2:])
    for i, (cat, name, fn, peak, is_loop) in enumerate(SOUNDS + FOOTSTEPS):
        asset = f"S_{cat}_{name}"
        if only and asset not in only:
            continue
        rng = np.random.default_rng(1000 + i)
        data = fn(rng)
        data = data - np.mean(data, axis=0)            # no DC offset
        if not is_loop:
            data = fade(data, 0.0005, 0.01) if data.ndim == 1 else np.stack(
                [fade(data[:, c], 0.0005, 0.01) for c in range(data.shape[1])], axis=1)
        data = normalize(data, peak)
        folder = os.path.join(out_dir, cat)
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, asset + ".wav")
        write_wav(path, data)
        dur = (len(data)) / SR
        print(f"{asset:28s} {dur:6.2f} s  {'stereo' if np.ndim(data) == 2 else 'mono  '}  {'loop' if is_loop else ''}")


if __name__ == "__main__":
    main()
