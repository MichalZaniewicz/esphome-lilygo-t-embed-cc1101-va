# Calm synthesized background music (numpy only, no samples, no licence issues).
#   python music.py out.wav <seconds>
import sys, wave
import numpy as np

SR = 44100
out_path, dur = sys.argv[1], float(sys.argv[2])
n_all = int(SR * dur)
out = np.zeros((n_all, 2))
rng = np.random.default_rng(11)


def n2f(n):
    return 440 * 2 ** ((n - 69) / 12)


# Dmaj7 - Bm7 - Gmaj7 - A6sus : warm, unobtrusive
chords = [[50, 57, 61, 66], [47, 54, 57, 62], [43, 50, 54, 59], [45, 52, 54, 59]]
bar = 4.0


def pad(f, length):
    t = np.arange(int(length * SR)) / SR
    w = sum(np.sin(2 * np.pi * f * k * t + rng.uniform(0, 6)) / k ** 1.8 for k in (1, 2, 3))
    w += 0.45 * np.sin(2 * np.pi * f * 1.004 * t)
    env = np.minimum(1, t / 1.4) * np.minimum(1, (length - t) / 1.4)
    return w * env


def pluck(f, length=1.8):
    t = np.arange(int(length * SR)) / SR
    w = np.sin(2 * np.pi * f * t) + 0.25 * np.sin(2 * np.pi * 2 * f * t)
    return w * np.exp(-t * 3.0) * np.minimum(1, t / 0.008)


def add(sig, start, pan):
    e = min(n_all, start + len(sig))
    if e <= start:
        return
    out[start:e, 0] += sig[: e - start] * (1 - pan)
    out[start:e, 1] += sig[: e - start] * pan


i, s = 0, 0.0
while s < dur:
    ch = chords[i % 4]
    start = int(s * SR)
    for n in ch:
        add(pad(n2f(n), bar + 1.4) * 0.055, start, rng.uniform(0.3, 0.7))
    add(pad(n2f(ch[0] - 12), bar + 1.4) * 0.075, start, 0.5)
    arp = [ch[1] + 12, ch[2] + 12, ch[3] + 12, ch[2] + 12, ch[1] + 24, ch[3] + 12, ch[2] + 12, ch[3] + 12]
    for k, n in enumerate(arp):
        add(pluck(n2f(n)) * 0.028, start + int(k * bar / 8 * SR), 0.35 if k % 2 else 0.65)
    s += bar
    i += 1

d = int(0.31 * SR)
out[d:] += out[:-d] * 0.25
fade_in, fade_out = int(2 * SR), int(4 * SR)
env = np.ones(n_all)
env[:fade_in] = np.linspace(0, 1, fade_in)
env[-fade_out:] = np.linspace(1, 0, fade_out)
out *= env[:, None]
out /= np.abs(out).max() * 1.12
with wave.open(out_path, "wb") as w:
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(SR)
    w.writeframes((out * 32767).astype("<i2").tobytes())
