"""Lydene i Song Of The Soil (M41), syntetisert med numpy – ingen nedlastede filer.

Kjør:  python tools/sound/build_sounds.py   → game/assets/sound/*.wav (mono, 22 050 Hz, 16 bit)

Bakgrunnslyder (løkker som går sømløst rundt): vind (vår og høst), sommer (svak vind og fugler), vinter (kald,
sterkere vind), regn. Effekter: øks, hammer, kirkeklokke, skred (dyp rumling), varsel (to toner), klikk og skip
(en dyp horntone). Alt er deterministisk (fast frø), så filene blir like hver gang.
"""
import pathlib
import wave

import numpy as np

RATE = 22050
OUT = pathlib.Path(__file__).resolve().parents[2] / "game" / "assets" / "sound"
rng = np.random.default_rng(20261215)


def lowpass(x, cutoff):
    """Enkel én-pols lavpass (cutoff i Hz)."""
    a = np.exp(-2.0 * np.pi * cutoff / RATE)
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return y


def lowpass_fast(x, cutoff, passes=2):
    """Lavpass via FFT (rask for lange løkker; sirkulær, så løkka går rundt uten sømmer)."""
    f = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(len(x), 1.0 / RATE)
    f *= 1.0 / (1.0 + (freqs / cutoff) ** (2 * passes))
    return np.fft.irfft(f, len(x))


def bandpass_fast(x, lo, hi):
    f = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(len(x), 1.0 / RATE)
    f *= 1.0 / (1.0 + (freqs / hi) ** 4) * (1.0 - 1.0 / (1.0 + (freqs / lo) ** 4))
    return np.fft.irfft(f, len(x))


def slow_curve(n, period_s, depth, phase=0.0):
    """Sakte svingning som går et helt antall ganger rundt i løkka."""
    turns = max(1, round(n / RATE / period_s))
    t = np.arange(n) / n
    return 1.0 + depth * np.sin(2 * np.pi * turns * t + phase)


def normalize(x, peak=0.8):
    m = np.max(np.abs(x))
    return x * (peak / m) if m > 0 else x


def save(name, x):
    OUT.mkdir(parents=True, exist_ok=True)
    data = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())
    print(f"{name}.wav  {len(x) / RATE:.1f} s")


def env(n, attack, decay):
    t = np.arange(n) / RATE
    return np.minimum(1.0, t / max(attack, 1e-4)) * np.exp(-t / decay)


# ---- Bakgrunn --------------------------------------------------------------------------------
def wind(seconds, cutoff, gust_depth, gust_period):
    n = int(seconds * RATE)
    noise = rng.standard_normal(n)
    w = lowpass_fast(noise, cutoff)
    w *= slow_curve(n, gust_period, gust_depth) * slow_curve(n, gust_period * 0.37, gust_depth * 0.5, 1.3)
    return normalize(w, 0.5)


def birds(seconds):
    n = int(seconds * RATE)
    out = np.zeros(n)
    t_call = 0.3
    while t_call < seconds - 0.6:
        f0 = rng.uniform(2600, 4200)
        notes = rng.integers(2, 6)
        start = int(t_call * RATE)
        for k in range(notes):
            dur = rng.uniform(0.05, 0.12)
            m = int(dur * RATE)
            t = np.arange(m) / RATE
            sweep = f0 * (1 + rng.uniform(-0.15, 0.25) * t / dur)
            tone = np.sin(2 * np.pi * np.cumsum(sweep) / RATE) * np.sin(np.pi * t / dur) ** 2
            s = start + int(k * (dur + rng.uniform(0.02, 0.06)) * RATE)
            if s + m < n:
                out[s:s + m] += tone * rng.uniform(0.15, 0.35)
        t_call += rng.uniform(0.6, 2.2)
    return out


def rain(seconds):
    n = int(seconds * RATE)
    hiss = bandpass_fast(rng.standard_normal(n), 800, 6000) * 0.25
    drops = np.zeros(n)
    for _ in range(int(seconds * 60)):
        s = rng.integers(0, n - 400)
        m = rng.integers(60, 300)
        drops[s:s + m] += rng.standard_normal(m) * np.exp(-np.arange(m) / (m / 4)) * rng.uniform(0.1, 0.5)
    return normalize(hiss + bandpass_fast(drops, 1500, 8000), 0.45)


# ---- Effekter ----------------------------------------------------------------------------------
def axe():
    n = int(0.35 * RATE)
    t = np.arange(n) / RATE
    thud = np.sin(2 * np.pi * 140 * t) * np.exp(-t / 0.05)
    crack = bandpass_fast(rng.standard_normal(n), 900, 5000) * np.exp(-t / 0.02)
    wood = np.sin(2 * np.pi * 520 * t) * np.exp(-t / 0.04) * 0.3
    return normalize(thud * 0.8 + crack + wood, 0.7)


def hammer():
    n = int(0.3 * RATE)
    t = np.arange(n) / RATE
    knock = np.sin(2 * np.pi * 320 * t) * np.exp(-t / 0.03) + np.sin(2 * np.pi * 780 * t) * np.exp(-t / 0.015) * 0.5
    click = bandpass_fast(rng.standard_normal(n), 2000, 7000) * np.exp(-t / 0.006)
    return normalize(knock + click * 0.6, 0.6)


def bell():
    n = int(4.5 * RATE)
    t = np.arange(n) / RATE
    f = 392.0
    partials = [(0.5, 1.0, 2.5), (1.0, 0.8, 2.0), (1.19, 0.5, 1.4), (1.5, 0.35, 1.2), (2.0, 0.3, 0.9), (2.74, 0.15, 0.6)]
    x = sum(a * np.sin(2 * np.pi * f * r * t) * np.exp(-t / d) for r, a, d in partials)
    return normalize(x * np.minimum(1.0, t / 0.004), 0.6)


def slide():
    n = int(3.5 * RATE)
    t = np.arange(n) / RATE
    rumble = lowpass_fast(rng.standard_normal(n), 90) * np.minimum(1.0, t / 0.4) * np.exp(-np.maximum(0, t - 1.2) / 0.9)
    stones = bandpass_fast(rng.standard_normal(n), 300, 2500) * (rng.random(n) < 0.004) * 6
    stones = lowpass_fast(stones, 2500) * np.exp(-t / 1.5)
    return normalize(rumble * 3 + stones, 0.8)


def alert():
    out = []
    for f, d in [(660, 0.16), (880, 0.28)]:
        m = int(d * RATE)
        t = np.arange(m) / RATE
        out.append((np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * 2 * f * t)) * env(m, 0.005, d / 2.5))
    return normalize(np.concatenate(out), 0.45)


def click():
    m = int(0.04 * RATE)
    t = np.arange(m) / RATE
    return normalize(np.sin(2 * np.pi * 1800 * t) * np.exp(-t / 0.006), 0.3)


def ship_horn():
    m = int(2.2 * RATE)
    t = np.arange(m) / RATE
    f = 110 * (1 + 0.004 * np.sin(2 * np.pi * 5 * t))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    x = sum(np.sin(k * phase) / k for k in range(1, 7))
    x *= np.minimum(1.0, t / 0.25) * np.minimum(1.0, (2.2 - t) / 0.5)
    return normalize(lowpass_fast(x, 900), 0.5)


def goal_horn():
    """M46: et mål er nådd – tre stigende toner på et bukkehorn (lys, litt hes)."""
    out = []
    for f, d in [(392, 0.22), (494, 0.22), (587, 0.7)]:
        m = int(d * RATE)
        t = np.arange(m) / RATE
        ff = f * (1 + 0.006 * np.sin(2 * np.pi * 5.5 * t))
        phase = 2 * np.pi * np.cumsum(ff) / RATE
        x = sum(np.sin(k * phase) * (0.7 ** k) for k in range(1, 6))
        out.append(x * np.minimum(1.0, t / 0.03) * np.minimum(1.0, (d - t) / 0.12))
    return normalize(lowpass_fast(np.concatenate(out), 2200), 0.45)


def main():
    save("vind", wind(16, 380, 0.45, 4.0))
    save("vinter", wind(16, 650, 0.6, 3.0) * 1.0 + wind(16, 160, 0.3, 7.0) * 0.6)
    summer = wind(16, 260, 0.3, 5.0) * 0.6 + birds(16)
    save("sommer", normalize(summer, 0.5))
    save("regn", rain(12))
    save("oks", axe())
    save("hammer", hammer())
    save("klokke", bell())
    save("skred", slide())
    save("varsel", alert())
    save("klikk", click())
    save("skip", ship_horn())
    save("maal", goal_horn())   # M46 (uten tilfeldighet: de andre filene blir like)


if __name__ == "__main__":
    main()
