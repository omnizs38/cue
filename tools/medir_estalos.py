#!/usr/bin/env python3
# (1.5, 7/12, Biel: "uns pop-ins no áudio com o volume equilibrado ligado") How much a loud sound
# "pops in" with "volume equilibrado": its first 30 ms against how it goes on, after the chain.
# A compressor that hears a sound only as it plays lets its first moments out at full level; the
# chain in src/core/audio_mode.h listens ahead. Makes its own test sound (a film's quiet talk with a
# door, an explosion and beats; a song from a soft verse to a loud chorus), runs ffmpeg with the
# chains as the header writes them, and prints, per event, the gain before it, in its first 30 ms
# and once it settled. Needs ffmpeg, numpy and scipy.
#   python3 tools/medir_estalos.py [folder]
import os, re, subprocess, sys
import numpy as np
import scipy.io.wavfile as wav
import scipy.signal as sg

SR = 48000
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def chain(name):
    h = open(os.path.join(ROOT, 'src/core/audio_mode.h'), encoding='utf-8').read()
    body = re.search(r'inline const char\* ' + name + r'\(\) \{\s*return (.*?);\s*\}', h, re.S).group(1)
    s = ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', body))
    return s[s.index('[') + 1:-1]  # the graph inside "@cueeven:lavfi=[...]"


def make(folder):
    rng = np.random.default_rng(7)

    def pink(n):
        b, a = [0.049922035, -0.095993537, 0.050612699, -0.004408786], [1, -2.494956002, 2.017265875, -0.522189400]
        x = sg.lfilter(b, a, rng.standard_normal(n))
        return x / np.sqrt(np.mean(x ** 2))

    def db(v): return 10 ** (v / 20)

    def talk(sec, level):
        n = int(sec * SR); t = np.arange(n) / SR
        env = (0.5 + 0.5 * np.sin(2 * np.pi * 4 * t + rng.uniform(0, 6))) ** 2 * rng.uniform(0.6, 1, n // 4800 + 1).repeat(4800)[:n]
        x = sg.lfilter(*sg.butter(2, [200, 3500], 'band', fs=SR), pink(n)) * env
        return x / np.sqrt(np.mean(x ** 2)) * db(level)

    def burst(sec, level, decay):
        n = int(sec * SR); return pink(n) * np.exp(-np.arange(n) / SR / decay) * db(level)

    def kick(level):
        n = int(0.25 * SR); t = np.arange(n) / SR
        return np.sin(2 * np.pi * np.cumsum(50 + 120 * np.exp(-t / 0.03)) / SR) * np.exp(-t / 0.12) * db(level)

    def put(dst, at, src):
        i = int(at * SR); dst[i:i + len(src)] += src[:max(0, len(dst) - i)]

    film = talk(14, -32)
    put(film, 3.0, burst(0.6, -8, 0.25)); put(film, 6.0, burst(2.5, -4, 0.9))
    for k in range(8): put(film, 9.5 + k * 0.5, kick(-6))
    song = np.zeros(int(16 * SR))
    for k in range(32):
        loud = k * 0.5 >= 8
        put(song, k * 0.5, kick(-4 if loud else -20)); put(song, k * 0.5 + 0.25, burst(0.2, -10 if loud else -26, 0.05))
    pad = sg.lfilter(*sg.butter(2, 800, 'low', fs=SR), pink(len(song)))
    song += pad / np.sqrt(np.mean(pad ** 2)) * np.where(np.arange(len(song)) / SR >= 8, db(-14), db(-30))
    for name, x in (('film', film), ('song', song)):
        x = np.clip(np.stack([x, x * 0.98], 1), -1, 1)
        wav.write(os.path.join(folder, name + '.wav'), SR, (x * 32767).astype(np.int16))


def load(p):
    sr, x = wav.read(p); x = x.astype(np.float64)
    if np.abs(x).max() > 2: x /= 32768
    return x.mean(1)


def env_db(x, ms=5):
    n = int(SR * ms / 1000); return 10 * np.log10(np.convolve(x ** 2, np.ones(n) / n, 'same') + 1e-12)


def pops(src, out, events):
    a, b = load(src), load(out)
    m = min(len(a), len(b)); a, b = a[:m], b[:m]
    seg = slice(int(2.5 * SR), int(8 * SR)); best, lag = -1, 0
    for L in range(0, int(0.06 * SR), 24):  # (the output lined up with the input)
        c = np.dot(a[seg], b[seg.start + L: seg.stop + L])
        if c > best: best, lag = c, L
    b = b[lag:]; a = a[:len(b)]
    g = env_db(b) - env_db(a)
    for t, name in events:
        i = int(t * SR)
        before = np.median(g[i - int(0.3 * SR): i - int(0.02 * SR)])
        first = np.max(g[i: i + int(0.03 * SR)])
        settled = np.median(g[i + int(0.15 * SR): i + int(0.30 * SR)])
        print(f'  {name:10s} antes {before:+5.1f} dB, nos primeiros 30 ms {first:+5.1f} dB, depois {settled:+5.1f} dB: entra {first - settled:4.1f} dB mais alto')


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else '/tmp/estalos'
    os.makedirs(folder, exist_ok=True)
    make(folder)
    runs = [('film', 'even_volume_af', [(3.0, 'porta'), (6.0, 'explosão')]),
            ('song', 'even_volume_music_af', [(8.0, 'refrão')])]
    for src, fn, events in runs:
        out = os.path.join(folder, src + '-equilibrado.wav')
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', os.path.join(folder, src + '.wav'), '-af', chain(fn), '-c:a', 'pcm_f32le', out], check=True)
        print(f'{src} ({fn}):')
        pops(os.path.join(folder, src + '.wav'), out, events)


if __name__ == '__main__':
    main()
