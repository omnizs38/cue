"""Passa o filme de teste por cada candidato a normalizador (os mesmos filtros do FFmpeg que a
libmpv do Cue tem) e mede: quanto a explosao fica acima da fala, o sussurro, o buraco depois da
explosao, a respiracao no silencio, o estalo (o ganho mudando rapido), o pico, a espera (o quanto
de som o filtro segura antes de soltar o primeiro pedaco) e o processador.

uso: python3 -I medir.py filme.wav marcas.json [saida.json]"""
import json, sys, time
import numpy as np
import av
from fractions import Fraction
from scipy.signal import butter, sosfiltfilt, sosfilt

DOWNMIX = "pan=stereo|FL=FL+0.707*FC+0.707*BL|FR=FR+0.707*FC+0.707*BR"  # o do mpv, sem normalizar
VOZ_NA_FRENTE = "pan=stereo|FL=0.5*FL+1.0*FC+0.35*BL+0.2*LFE|FR=0.5*FR+1.0*FC+0.35*BR+0.2*LFE"

CANDIDATOS = {
    "original": DOWNMIX,
    "dynaudnorm padrao": "dynaudnorm," + DOWNMIX,
    "dynaudnorm rapido": "dynaudnorm=f=200:g=11:p=0.9:m=10," + DOWNMIX,
    "dynaudnorm rapido depois do downmix": DOWNMIX + ",dynaudnorm=f=200:g=11:p=0.9:m=10",
    "loudnorm": DOWNMIX + ",loudnorm=I=-20:LRA=7:TP=-2,aresample=48000",
    "speechnorm moderado": DOWNMIX + ",speechnorm=e=6.25:r=0.00001:l=1",
    "speechnorm forte": DOWNMIX + ",speechnorm=e=12.5:r=0.0001:l=1",
    "noturno (compressor+limitador)": DOWNMIX + ",acompressor=threshold=-30dB:ratio=4:attack=10:release=250:makeup=6dB,alimiter=limit=-1dB:attack=5:release=60:level=0",
    "voz na frente": VOZ_NA_FRENTE,
    "voz na frente + noturno": VOZ_NA_FRENTE + ",acompressor=threshold=-30dB:ratio=4:attack=10:release=250:makeup=6dB,alimiter=limit=-1dB:attack=5:release=60:level=0",
    "voz na frente + dynaudnorm rapido": VOZ_NA_FRENTE + ",dynaudnorm=f=200:g=11:p=0.9:m=10",
    "noturno suave": DOWNMIX + ",acompressor=threshold=-24dB:ratio=3:attack=20:release=400:makeup=4dB,alimiter=limit=-1dB:attack=5:release=60:level=0",
    "voz na frente + noturno suave": VOZ_NA_FRENTE + ",acompressor=threshold=-24dB:ratio=3:attack=20:release=400:makeup=4dB,alimiter=limit=-1dB:attack=5:release=60:level=0",
    "dynaudnorm curto": DOWNMIX + ",dynaudnorm=f=100:g=7:p=0.9:m=6",
    "speechnorm volta rapida": DOWNMIX + ",speechnorm=e=6.25:r=0.0005:l=1",
    "dialoguenhance (estereo)": DOWNMIX + ",dialoguenhance=original=1:enhance=2,pan=stereo|FL=0.5*FL+0.5*FC|FR=0.5*FR+0.5*FC",
}


def separa(cadeia):
    for parte in cadeia.split(","):
        nome, _, args = parte.partition("=")
        yield nome, args


def roda(wav, cadeia, bloco=1024):
    """Devolve (saida estereo float64, espera em amostras, segundos de processador)."""
    entrada = av.open(wav)
    st = entrada.streams.audio[0]
    g = av.filter.Graph()
    src = g.add_abuffer(format="fltp", sample_rate=48000, layout="5.1", time_base="1/48000")
    ult = src
    for nome, args in separa(cadeia):
        f = g.add(nome, args) if args else g.add(nome)
        ult.link_to(f)
        ult = f
    fmt = g.add("aformat", "sample_fmts=flt:channel_layouts=stereo:sample_rates=48000")
    ult.link_to(fmt)
    sink = g.add("abuffersink")
    fmt.link_to(sink)
    g.configure()
    res = av.AudioResampler(format="fltp", layout="5.1", rate=48000, frame_size=bloco)
    saidas, empurrado, primeira, espera_max, puxado = [], 0, None, 0, 0
    cpu = 0.0
    pts = 0

    def puxa():
        nonlocal puxado, primeira
        while True:
            try:
                o = sink.pull()
            except (av.error.BlockingIOError, av.error.EOFError, BlockingIOError, EOFError):
                return
            a = o.to_ndarray()
            a = a.reshape(-1, 2) if a.shape[0] == 1 else a.T
            saidas.append(a.astype(np.float64))
            if primeira is None:
                primeira = empurrado
            puxado += a.shape[0]

    for pkt in entrada.demux(st):
        for fr in pkt.decode():
            for f2 in res.resample(fr):
                f2.pts = pts; f2.time_base = Fraction(1, 48000); pts += f2.samples
                t0 = time.process_time()
                src.push(f2)
                empurrado += f2.samples
                puxa()
                cpu += time.process_time() - t0
                espera_max = max(espera_max, empurrado - puxado)
    t0 = time.process_time()
    src.push(None)
    puxa()
    cpu += time.process_time() - t0
    entrada.close()
    return np.concatenate(saidas), primeira, espera_max, cpu


# ── medidas ──────────────────────────────────────────────────────────
SR = 48000
_k1 = (np.array([1.53512485958697, -2.69169618940638, 1.19839281085285]), np.array([1, -1.69065929318241, 0.73248077421585]))
_k2 = (np.array([1.0, -2.0, 1.0]), np.array([1, -1.99004745483398, 0.99007225036621]))


def kpond(x):
    from scipy.signal import lfilter
    return lfilter(*_k2, lfilter(*_k1, x, axis=0), axis=0)


def momentaneo(x, passo=0.1, janela=0.4):
    """Loudness momentanea (BS.1770, sem portao) a cada 100 ms, em LUFS."""
    k = kpond(x)
    p = (k ** 2).sum(axis=1)
    c = np.concatenate([[0], np.cumsum(p)])
    w, h = int(janela * SR), int(passo * SR)
    ini = np.arange(0, len(p) - w, h)
    m = (c[ini + w] - c[ini]) / w
    t = (ini + w / 2) / SR
    return t, -0.691 + 10 * np.log10(m + 1e-20)


def ganho_piloto(x, ref):
    """O ganho aplicado em cada instante, lido no piloto de 19 kHz (janelas de 10 ms)."""
    sos = butter(6, [18700, 19300], "band", fs=SR, output="sos")
    def env(y):
        b = sosfiltfilt(sos, y[:, 0])
        h = int(0.01 * SR)
        n = len(b) // h
        return np.sqrt((b[: n * h].reshape(n, h) ** 2).mean(axis=1))
    a, r = env(x), env(ref)
    n = min(len(a), len(r))
    return (np.arange(n) + 0.5) * 0.01, 20 * np.log10((a[:n] + 1e-12) / (r[:n] + 1e-12))


def em(t, faixas, margem=0.0):
    m = np.zeros_like(t, dtype=bool)
    for a, b in faixas:
        m |= (t >= a + margem) & (t <= b - margem)
    return m


def mede(x, ref, marcas, falando):
    t, lm = momentaneo(x)
    fala = em(t, marcas["fala"]) & falando
    sus = em(t, marcas["sussurro"]) & falando
    exp = em(t, marcas["explosao"])
    fala_db = float(np.median(lm[fala]))
    r = {
        "fala_LUFS": round(fala_db, 1),
        "explosao_acima_da_fala_dB": round(float(np.max(lm[exp]) - fala_db), 1),
        "sussurro_abaixo_da_fala_dB": round(float(np.median(lm[sus]) - fala_db), 1),
        "pico_dBFS": round(float(20 * np.log10(np.max(np.abs(x)) + 1e-12)), 2),
    }
    tg, gd = ganho_piloto(x, ref)
    calmo = em(tg, [[0.5, 29.5]])
    g0 = float(np.median(gd[calmo]))
    # depois de cada explosao: o buraco (o quanto o ganho ficou abaixo do normal entre 0,3 e 3 s
    # depois do fim do estrondo) e quanto tempo levou para voltar a 1 dB do normal
    buracos, voltas = [], []
    for a, b in marcas["explosao"]:
        fim = b  # (o fim do estrondo: dali em diante so a fala, que nao devia ficar mais baixa)
        if any(fim < x < fim + 3.5 for x, _ in marcas["explosao"]):
            continue  # (outra explosao logo em seguida: conta a depois da ultima)
        jan = (tg >= fim + 0.3) & (tg <= fim + 3)
        buracos.append(float(np.min(gd[jan]) - g0))
        # a volta: a partir de quando o ganho fica a 1 dB do normal por 1 s seguido
        ok = np.abs(gd - g0) <= 1.0
        idx = np.where(tg >= fim)[0]
        volta = 99.0
        for i in idx:
            j = i + 100
            if j <= len(ok) and ok[i:j].all():
                volta = float(tg[i] - fim)
                break
        voltas.append(volta)
    r["buraco_depois_da_explosao_dB"] = round(min(buracos), 1)
    antes = []
    for a, b in marcas["explosao"]:
        jan = (tg >= a - 2.5) & (tg <= a - 0.2)
        if a - 2.5 > 0 and not em(np.array([a - 1.0]), [[x, y] for x, y in marcas["explosao"] if y <= a])[0]:
            antes.append(float(np.min(gd[jan]) - g0))
    r["fala_cai_antes_da_explosao_dB"] = round(min(antes), 1)
    r["volta_depois_da_explosao_s"] = round(max(voltas), 2)
    sil = em(tg, marcas["silencio"], 1.0)
    r["silencio_sobe_dB"] = round(float(np.median(gd[sil]) - g0), 1)
    r["respiracao_no_silencio_dB"] = round(float(np.ptp(gd[sil])), 1)
    ini = (tg >= 0.05) & (tg <= 1.0)
    r["comeco_diferente_dB"] = round(float(np.max(np.abs(gd[ini] - g0))), 1)
    # estalo: o ganho mudando de uma janela de 10 ms para a seguinte (fora das explosoes,
    # onde a mudanca rapida e o proprio filtro segurando o estrondo)
    dg = np.abs(np.diff(gd))
    fora = ~em(tg[1:], [[a - 0.2, a + 0.6] for a, _ in marcas["explosao"]])
    r["maior_salto_de_ganho_dB_por_10ms"] = round(float(np.max(dg[fora])), 2)
    r["salto_na_explosao_dB_por_10ms"] = round(float(np.max(dg[~fora])), 2)
    return r


def main():
    wav, mfile = sys.argv[1], sys.argv[2]
    saida = sys.argv[3] if len(sys.argv) > 3 else "resultado.json"
    marcas = json.load(open(mfile))
    resultados = {}
    ref, *_ = roda(wav, CANDIDATOS["original"])
    # onde ha fala de verdade (a fala sozinha, momentanea acima de -50 LUFS): para a mediana nao
    # pegar as pausas entre palavras
    t, lm = momentaneo(ref)
    falando = lm > (np.median(lm[em(t, marcas["fala"])]) - 12)
    dur = len(ref) / SR
    for nome, cadeia in CANDIDATOS.items():
        x, primeira, espera, cpu = roda(wav, cadeia)
        n = min(len(x), len(ref))
        r = mede(x[:n], ref[:n], marcas, falando)
        np.save(f"saida-{list(CANDIDATOS).index(nome):02d}.npy", x[:n].astype(np.float32))
        r["espera_ms"] = round(primeira / SR * 1000) if primeira is not None else None
        r["segura_ms"] = round(espera / SR * 1000)
        r["processador_ms_por_minuto"] = round(cpu / dur * 60 * 1000)
        resultados[nome] = r
        print(f"{nome:40s} " + " ".join(f"{k}={v}" for k, v in r.items()), flush=True)
    json.dump({"cadeias": CANDIDATOS, "resultados": resultados}, open(saida, "w"), indent=1)


if __name__ == "__main__":
    main()
