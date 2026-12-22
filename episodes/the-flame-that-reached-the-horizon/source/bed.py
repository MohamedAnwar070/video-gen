"""Sound edit for the film. Everything except the voice is synthesised here.
Usage: bed.py OUT.wav  (film.py adds the voice and lowers this under it)"""
import sys
import numpy as np, soundfile as sf
from scipy.signal import butter, sosfilt, fftconvolve

SR, DUR = 48000, 45.0
N = int(SR * DUR)
t = np.arange(N) / SR
rng = np.random.default_rng(1823)
LOCKS = [21.9, 23.7, 25.6, 27.5, 29.3, 30.95]  # must match LOCK in film.cpp


def ramp(a, b, x=t):
    u = np.clip((x - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)


def filt(x, f, kind, order=2):
    return sosfilt(butter(order, f, kind, fs=SR, output="sos"), x)


def noise():
    return rng.standard_normal(N)


def add(track, at, x, pan=0.0):
    i = int(at * SR)
    x = x[: max(0, N - i)]
    track[i:i + len(x), 0] += x * np.cos((pan + 1) * np.pi / 4)
    track[i:i + len(x), 1] += x * np.sin((pan + 1) * np.pi / 4)


# Where the camera is: 1 outside at sea, 0 in the lamp room.
sea = ramp(3.9, 4.15) - ramp(9.85, 10.15) + ramp(32.4, 32.6) - ramp(40.85, 41.2)
turn = ramp(37.6, 38.4) - ramp(40.6, 41.4)  # near silence as the boat turns

amb = np.zeros((N, 2))
for ch in range(2):
    gust = 0.62 + 0.38 * np.sin(2 * np.pi * 0.11 * t + ch) * np.sin(2 * np.pi * 0.047 * t + 1.3)
    wind = filt(filt(noise(), 520, "low"), 110, "high") * gust * 0.10
    swell = np.clip(0.45 + 0.55 * np.sin(2 * np.pi * 0.17 * t + 0.7 * ch), 0, 1) ** 1.6
    wave = filt(filt(noise(), 1500, "low"), 160, "high") * swell * 0.085 + filt(noise(), [1800, 5200], "band") * swell**2 * 0.016
    amb[:, ch] = wind * (0.28 + 0.72 * sea) * (1 - 0.8 * turn) + wave * (0.10 + 0.9 * sea) * (1 - 0.72 * turn)

fx = np.zeros((N, 2))
# Flame: a faint irregular flutter, only heard in the lamp room.
flut = filt(noise(), [90, 700], "band") * np.clip(filt(noise(), 9, "low") * 40, 0, 1.4)
add(fx, 0, flut * 0.05 * (1 - sea))
# Each glass ring: short whoosh, soft contact, then a small inharmonic ring.
for k, at in enumerate(LOCKS):
    n = int(1.1 * SR); x = np.arange(n) / SR
    air = filt(rng.standard_normal(n), [500, 2600], "band") * np.sin(np.pi * np.clip(x / 1.1, 0, 1)) ** 3 * 0.022
    add(fx, at - 1.2, air, 0.35)
    n = int(1.6 * SR); x = np.arange(n) / SR
    base = 1150 * 2 ** ([0, 2, 4, 7, 9, 12][k] / 12)
    ping = sum(a * np.sin(2 * np.pi * base * r * x + p) * np.exp(-x * d)
               for r, a, d, p in [(1, .55, 5.5, 0), (2.76, .26, 9, 1), (5.4, .09, 16, 2)])
    tap = filt(rng.standard_normal(n), 2400, "low") * np.exp(-x * 170) * 0.55 + np.sin(2 * np.pi * 190 * x) * np.exp(-x * 60) * 0.35
    add(fx, at, (ping * np.clip(x / .002, 0, 1) + tap) * (0.10 + 0.012 * k), 0.12)
# Hull turning in the water, close to the listener.
n = int(3.0 * SR); x = np.arange(n) / SR
wash = filt(rng.standard_normal(n), [350, 2300], "band") * np.sin(np.pi * x / 3.0) ** 2 * (0.7 + 0.3 * np.sin(2 * np.pi * 1.7 * x))
add(fx, 38.0, wash * 0.035, 0.3)

# Score: low D drone, one tone added per ring, then the open chord with the beam.
mus = np.zeros((N, 2))


def tone(f, env, g, pan=0.0):
    v = sum(np.sin(2 * np.pi * f * h * (1 + c) * t + h) / h**1.7 for h in (1, 2, 3, 4) for c in (-.0016, .0013))
    add(mus, 0, v * env * g, pan)


tone(73.42, 0.55 * ramp(0, 2.5) * (1 - 0.35 * ramp(10, 12)) * (1 - ramp(43.2, 45)), 0.045)
tone(110.0, ramp(4, 7) * (1 - ramp(9.5, 12)), 0.022, -.3)
tone(116.54, ramp(5, 9) * (1 - ramp(9.4, 11)), 0.017, .3)  # unease before the rocks
for f, at, p in zip([146.83, 220.0, 293.66, 329.63, 440.0, 587.33], LOCKS, [-.3, .3, -.5, .5, -.2, .2]):
    tone(f, ramp(at, at + 1.6) * (1 - ramp(36.4, 38.6)), 0.0125, p)
rise = ramp(30.7, 32.0) * (1 - ramp(35.2, 38.4))
for f, g, p in [(36.71, .06, 0), (73.42, .05, 0), (146.83, .03, -.4), (185.0, .024, .4), (220, .024, -.2), (369.99, .012, .5)]:
    tone(f, rise, g, p)
for f, g, p in [(146.83, .022, -.3), (185.0, .017, .3), (220.0, .015, 0), (293.66, .009, .4)]:
    tone(f, ramp(39.4, 41.5) * (1 - ramp(43.4, 45)), g, p)
n = int(1.4 * SR); x = np.arange(n) / SR
add(fx, 30.98, (np.sin(2 * np.pi * (44 + 30 * np.exp(-x * 9)) * x) * np.exp(-x * 3.4)) * 0.20)

# One small stone room for effects and music.
n = int(1.8 * SR); x = np.arange(n) / SR
for tr, wet in ((fx, .28), (mus, .22)):
    for ch in range(2):
        ir = filt(rng.standard_normal(n), 4200, "low") * np.exp(-x * 3.6); ir /= np.sqrt(np.sum(ir**2))
        tr[:, ch] += wet * fftconvolve(tr[:, ch], ir)[:N]

sf.write(sys.argv[1], amb + fx + mus * 1.15, SR, subtype="FLOAT")
