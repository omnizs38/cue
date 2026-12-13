"""Um "filme" 5.1 de teste, 48 kHz, com as partes que incomodam: fala baixa no canal central,
musica nos lados, explosoes que sobem do nada, sussurro, e um piloto de 19 kHz constante em todos
os canais que nao muda nunca (o quanto ele sai alterado e o ganho que o filtro aplicou ali).

Gera filme.wav (6 canais: FL FR FC LFE BL BR) e marcas.json com o que acontece quando."""
import json, subprocess, sys, tempfile, os
import numpy as np
from scipy.signal import butter, sosfilt, resample_poly

SR = 48000
DUR = 150.0
rng = np.random.default_rng(7)

def db(x):
    return 10 ** (x / 20)

def fala(texto, voz):
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, "f.wav")
        subprocess.run(["espeak-ng", "-v", voz, "-s", "165", "-w", p, texto], check=True)
        import wave
        with wave.open(p) as w:
            sr = w.getframerate()
            x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float64) / 32768
    x = resample_poly(x, SR, sr)
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-12)  # RMS 1

frases = [
    ("pt-br", "Eu nao sei o que voce viu naquela noite, mas ninguem vai acreditar."),
    ("en", "We have to leave before the bridge goes down, do you hear me?"),
    ("pt-br", "Fica calmo. A gente sai pela porta dos fundos e ninguem percebe."),
    ("en", "I told you this was a terrible idea from the very beginning."),
    ("pt-br", "Olha so pra isso. Faz anos que ninguem entra aqui."),
    ("en", "Listen to me carefully, because I am only going to say this once."),
]
falas = [fala(t, v) for v, t in frases]

n = int(SR * DUR)
FL, FR, FC, LFE, BL, BR = (np.zeros(n) for _ in range(6))
marcas = {"fala": [], "sussurro": [], "explosao": [], "musica_alta": [], "silencio": []}

def poe_fala(t0, nivel_db, rotulo="fala"):
    i = int(t0 * SR)
    k = len(marcas["fala"]) + len(marcas["sussurro"])
    x = falas[k % len(falas)] * db(nivel_db)
    e = min(n, i + len(x))
    FC[i:e] += x[: e - i]
    marcas[rotulo].append([t0, t0 + (e - i) / SR])

def musica(t0, t1, nivel_db):
    i, e = int(t0 * SR), int(t1 * SR)
    t = np.arange(e - i) / SR
    acordes = [(220, 277.2, 329.6), (196, 246.9, 293.7), (174.6, 220, 261.6), (196, 246.9, 311.1)]
    y = np.zeros(e - i)
    for j, ac in enumerate(acordes * 20):
        a, b = int(j * 2.0 * SR), int((j + 1) * 2.0 * SR)
        if a >= len(y):
            break
        b = min(b, len(y))
        tt = t[a:b]
        env = np.minimum(1, (tt - tt[0]) / 0.05) * np.minimum(1, (tt[-1] - tt + 1e-3) / 0.3)
        for f in ac:
            y[a:b] += env * (np.sin(2 * np.pi * f * tt) + 0.3 * np.sin(2 * np.pi * 2 * f * tt))
    y = y / np.sqrt(np.mean(y ** 2)) * db(nivel_db)
    FL[i:e] += y; FR[i:e] += y * 0.95
    BL[i:e] += y * 0.4; BR[i:e] += y * 0.4

def explosao(t0, pico_db):
    dur = 3.0
    i = int(t0 * SR); m = int(dur * SR)
    t = np.arange(m) / SR
    env = np.minimum(1, t / 0.004) * np.exp(-t / 0.7)
    ruido = rng.standard_normal(m)
    grave = sosfilt(butter(4, 120, "low", fs=SR, output="sos"), ruido) * 6
    medio = sosfilt(butter(2, [200, 4000], "band", fs=SR, output="sos"), ruido)
    x = env * (grave + medio)
    x = x / np.max(np.abs(x)) * db(pico_db)
    for c, g in ((FL, 1), (FR, 1), (FC, 0.7), (BL, 0.8), (BR, 0.8)):
        c[i:i + m] += x * g
    LFE[i:i + m] += env * grave / np.max(np.abs(grave)) * db(pico_db)
    marcas["explosao"].append([t0, t0 + dur])

# fundo de sala bem baixo o filme inteiro (como todo filme tem)
sala = sosfilt(butter(2, [80, 2000], "band", fs=SR, output="sos"), rng.standard_normal(n)) * db(-62)
for c in (FL, FR, BL, BR):
    c += sala

# 0 a 30 s: dialogo normal, sala quieta (a referencia)
for t0 in (1, 6.5, 12, 17.5, 23):
    poe_fala(t0, -30)
# 30 s: explosao, e a fala logo depois (o "buraco" que o normalizador cava)
explosao(30, -1)
for t0 in (33.2, 38.5, 44):
    poe_fala(t0, -30)
# 50 a 75 s: musica alta por baixo da fala
musica(50, 75, -24)
marcas["musica_alta"].append([50, 75])
for t0 in (52, 58, 64, 70):
    poe_fala(t0, -30)
# 78 s: duas explosoes seguidas (acao)
explosao(78, -1)
explosao(81.5, -2)
for t0 in (85.5,):
    poe_fala(t0, -30)
# 92 a 110 s: sussurro (10 dB abaixo)
for t0 in (92, 97.5, 103):
    poe_fala(t0, -40, "sussurro")
# 110 a 118: silencio quase total (a respiracao do normalizador aparece aqui)
marcas["silencio"].append([110, 118])
# 118 a 150: dialogo normal de novo
for t0 in (118, 124, 130, 136, 142):
    poe_fala(t0, -30)

# piloto: 19 kHz, -46 dBFS, constante, igual em todos os canais
t = np.arange(n) / SR
piloto = np.sin(2 * np.pi * 19000 * t) * db(-46)
canais = [FL, FR, FC, LFE, BL, BR]
for c in canais:
    c += piloto
LFE -= piloto  # (o LFE nao leva piloto: o downmix padrao joga fora ou soma diferente)

x = np.stack(canais, axis=1)
pico = np.max(np.abs(x))
print("pico", 20 * np.log10(pico), "dBFS")
assert pico < 1.0
import wave
with wave.open(sys.argv[1] if len(sys.argv) > 1 else "filme.wav", "wb") as w:
    w.setnchannels(6); w.setsampwidth(3); w.setframerate(SR)
    i24 = np.clip(np.round(x * 8388607), -8388608, 8388607).astype(np.int32)
    b = np.ascontiguousarray(i24.astype("<i4")).view(np.uint8).reshape(-1, 4)[:, :3]
    w.writeframes(b.tobytes())
json.dump({"sr": SR, "dur": DUR, "piloto_hz": 19000, "piloto_db": -46, **marcas},
          open("marcas.json", "w"), indent=1)
