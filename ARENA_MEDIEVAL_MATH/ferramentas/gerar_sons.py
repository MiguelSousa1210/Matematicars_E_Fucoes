# -*- coding: utf-8 -*-
"""
Gera os efeitos sonoros e a música medieval do jogo (arquivos .wav) só com Python + numpy.
Uso:  python gerar_sons.py     -> os sons vão para assets/sons
"""
import os
import wave
import numpy as np

SR = 22050
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAIDA = os.path.join(RAIZ, "assets", "sons")
os.makedirs(SAIDA, exist_ok=True)
rng = np.random.default_rng(7)


def tempo(d):
    return np.arange(int(SR * d)) / SR


def salvar(nome, x, vol=0.8):
    x = np.asarray(x, float)
    x = x / (np.max(np.abs(x)) + 1e-9) * vol
    n = min(len(x), int(SR * 0.02))
    x[-n:] *= np.linspace(1, 0, n)
    with wave.open(os.path.join(SAIDA, nome), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print("ok", nome)


def mix(destino, x, inicio):
    i = int(inicio * SR)
    if i < len(destino):
        destino[i:i + len(x)] += x[:len(destino) - i]


def midi(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def dedilhada(freq, dur=0.9):
    """nota de alaúde: harmônicos que morrem em velocidades diferentes"""
    t = tempo(dur)
    x = sum((1 / k) * np.exp(-t * (2.2 + 1.3 * k)) * np.sin(2 * np.pi * freq * k * t) for k in range(1, 8))
    return x * np.minimum(1, t / 0.004)


def sino(freq, dur=0.5, queda=6.0):
    t = tempo(dur)
    return (np.sin(2 * np.pi * freq * t) + 0.3 * np.sin(2 * np.pi * 2 * freq * t)) * np.exp(-t * queda) * np.minimum(1, t / 0.003)


def metal(freq, dur=0.5):
    """som de trompete: harmônicos com ataque suave"""
    t = tempo(dur)
    x = sum((1 / k) * np.sin(2 * np.pi * freq * k * t) for k in range(1, 7))
    return x * np.minimum(1, t / 0.03) * np.minimum(1, (dur - t) / 0.08) * 0.8


def tambor(dur=0.3, f0=115, f1=55):
    t = tempo(dur)
    freq = f1 + (f0 - f1) * np.exp(-t * 18)
    return np.sin(2 * np.pi * np.cumsum(freq) / SR) * np.exp(-t * 11) + 0.12 * rng.standard_normal(len(t)) * np.exp(-t * 70)


def chocalho(dur=0.08):
    t = tempo(dur)
    return np.diff(rng.standard_normal(len(t)), prepend=0) * np.exp(-t * 45)


# ------------------------------------------------------------------ música
def musica():
    bpm = 108
    b = 60 / bpm
    compassos = 16
    total = compassos * 4 * b
    n_total = int(SR * total)
    extra = int(SR * 2.0)
    x = np.zeros(n_total + extra)
    A = [(62, 1), (65, 1), (69, 1), (67, .5), (65, .5),
         (64, 1), (62, 1), (65, 2),
         (67, 1), (69, 1), (72, 1), (71, .5), (69, .5),
         (69, 3), (None, 1),
         (74, 1), (72, 1), (69, 1), (67, 1),
         (65, 1), (67, 1), (69, 2),
         (71, 1), (69, 1), (67, 1), (65, .5), (64, .5),
         (62, 3), (None, 1)]
    pos = 0.0
    for (m, d) in A + A:
        if m:
            mix(x, dedilhada(midi(m), d * b + 0.6) * 0.55, pos * b)
        pos += d
    raizes = [50, 50, 55, 57, 50, 53, 55, 50] * 2
    for i, r in enumerate(raizes):
        mix(x, dedilhada(midi(r), 1.6) * 0.65, (i * 4) * b)
        mix(x, dedilhada(midi(r + 7), 1.0) * 0.35, (i * 4 + 2) * b)
    for beat in range(compassos * 4):
        if beat % 4 == 0:
            mix(x, tambor() * 0.75, beat * b)
        elif beat % 4 == 2:
            mix(x, tambor(f0=95, f1=60) * 0.45, beat * b)
        mix(x, chocalho() * 0.10, (beat + 0.5) * b)
    # bordão (drone) com ciclos inteiros para o loop não dar "estalo"
    t = np.arange(n_total) / SR
    for f, v in ((73.4, 0.10), (110.0, 0.06)):
        k = round(f * total)
        x[:n_total] += v * np.sin(2 * np.pi * k * t / total)
    x[:extra] += x[n_total:n_total + extra]       # cauda das notas volta pro começo (loop suave)
    return x[:n_total]


# ----------------------------------------------------------------- efeitos
def fx_dado():
    x = np.zeros(int(SR * 1.0))
    t = 0.0
    while t < 0.9:
        n = int(SR * 0.012)
        k = np.arange(n) / SR
        click = rng.standard_normal(n) * np.exp(-k * 400) + np.sin(2 * np.pi * rng.uniform(900, 1800) * k) * np.exp(-k * 500)
        mix(x, click * rng.uniform(0.5, 1.0), t)
        t += 0.045 * (1 + 0.6 * t) * rng.uniform(0.7, 1.3)
    return x


def fx_acerto():
    x = np.zeros(int(SR * 0.8))
    for i, f in enumerate((523, 659, 784, 1047)):
        mix(x, sino(f, 0.45), i * 0.09)
    return x


def fx_erro():
    x = np.zeros(int(SR * 0.55))
    for i, f in enumerate((150, 105)):
        t = tempo(0.24)
        onda = np.sign(np.sin(2 * np.pi * f * t)) * 0.6 + np.sin(2 * np.pi * f * 2 * t) * 0.2
        mix(x, onda * np.minimum(1, (0.24 - t) / 0.05), i * 0.24)
    return x


def fx_golpe():
    t = tempo(0.4)
    freq = 40 + 160 * np.exp(-t * 14)
    return np.sin(2 * np.pi * np.cumsum(freq) / SR) * np.exp(-t * 9) + rng.standard_normal(len(t)) * np.exp(-t * 28) * 0.6


def fx_escudo():
    t = tempo(0.7)
    x = np.zeros(len(t))
    for f, v, q in ((620, 1, 7), (1480, .7, 9), (2360, .5, 11), (3300, .3, 14)):
        x += v * np.sin(2 * np.pi * f * t) * np.exp(-t * q)
    return x + rng.standard_normal(len(t)) * np.exp(-t * 80) * 0.5


def fx_cura():
    x = np.zeros(int(SR * 1.1))
    for i, f in enumerate((659, 784, 988, 1319, 1568)):
        t = tempo(0.55)
        mix(x, np.sin(2 * np.pi * f * t + 0.6 * np.sin(2 * np.pi * 6 * t)) * np.exp(-t * 4) * np.minimum(1, t / 0.01), i * 0.08)
    return x


def fx_inimigo():
    t = tempo(0.55)
    freq = 30 + 70 * np.exp(-t * 8)
    ruido = np.convolve(rng.standard_normal(len(t)), np.ones(12) / 12, mode="same")
    grunhido = np.sign(np.sin(2 * np.pi * 62 * t)) * 0.35
    return (np.sin(2 * np.pi * np.cumsum(freq) / SR) + ruido * 1.2 + grunhido) * np.exp(-t * 6)


def fx_vitoria():
    x = np.zeros(int(SR * 2.6))
    for ini, m, d in ((0, 60, .16), (.18, 60, .16), (.36, 60, .16), (.54, 64, .36), (.92, 67, .36), (1.3, 72, 1.1)):
        mix(x, metal(midi(m), d + 0.1), ini)
        mix(x, metal(midi(m - 12), d + 0.1) * 0.5, ini)
    return x


def fx_derrota():
    x = np.zeros(int(SR * 3.0))
    for i, m in enumerate((57, 53, 50)):
        mix(x, dedilhada(midi(m), 1.6) + 0.6 * dedilhada(midi(m - 12), 1.6), i * 0.55)
    return x


def fx_clique():
    t = tempo(0.06)
    return np.sin(2 * np.pi * 880 * t) * np.exp(-t * 70) + rng.standard_normal(len(t)) * np.exp(-t * 200) * 0.3


def fx_carta():
    n = int(SR * 0.22)
    t = np.arange(n) / SR
    env = np.sin(np.pi * np.clip(t / 0.22, 0, 1)) ** 2
    return np.diff(rng.standard_normal(n), prepend=0) * env


def musica_chefe():
    """música mais rápida e tensa (modo frígio) para as batalhas de chefe"""
    bpm = 132
    b = 60 / bpm
    compassos = 16
    total = compassos * 4 * b
    n_total = int(SR * total)
    extra = int(SR * 2.0)
    x = np.zeros(n_total + extra)
    P = [(62, .5), (62, .5), (65, .5), (62, .5), (67, .5), (65, .5), (63, 1),
         (62, .5), (62, .5), (69, .5), (67, .5), (65, .5), (63, .5), (62, 1),
         (70, .5), (69, .5), (67, .5), (65, .5), (67, .5), (69, .5), (70, 1),
         (69, 1.5), (67, .5), (65, 1), (63, 1)]
    pos = 0.0
    for rep in range(4):
        for (m, d) in P:
            mix(x, dedilhada(midi(m + 12 if rep == 2 else m), d * b + 0.4) * 0.6, pos * b)
            pos += d
    for i, r in enumerate([38, 38, 43, 41] * 4):
        for k in range(8):
            mix(x, dedilhada(midi(r), 0.3) * (0.7 if k % 2 == 0 else 0.45), (i * 4 + k * 0.5) * b)
    for beat in range(compassos * 4):
        mix(x, tambor(f0=125 if beat % 2 == 0 else 100, f1=50) * (0.95 if beat % 4 == 0 else 0.6), beat * b)
        mix(x, chocalho() * 0.14, (beat + 0.5) * b)
    t = np.arange(n_total) / SR
    for f, v in ((73.4, 0.12), (77.8, 0.08)):
        k = round(f * total)
        x[:n_total] += v * np.sin(2 * np.pi * k * t / total)
    x[:extra] += x[n_total:n_total + extra]
    return x[:n_total]


def fx_bonus():
    x = np.zeros(int(SR * 1.3))
    for i, f in enumerate((523, 659, 784, 1047, 1319)):
        mix(x, sino(f, 0.6, 4.0), i * 0.1)
        mix(x, sino(f * 2, 0.4, 7.0) * 0.3, i * 0.1)
    return x


def flauta(freq, dur):
    t = tempo(dur)
    vib = 1 + 0.004 * np.sin(2 * np.pi * 5.5 * t)
    x = np.sin(2 * np.pi * freq * t * vib) + 0.25 * np.sin(2 * np.pi * 2 * freq * t * vib)
    return x * np.minimum(1, t / 0.08) * np.minimum(1, (dur - t) / 0.15)


def musica_menu():
    """música calma do menu: arpejos de alaúde (lá menor) e flauta"""
    bpm = 84
    b = 60 / bpm
    compassos = 16
    total = compassos * 4 * b
    n_total = int(SR * total)
    extra = int(SR * 3.0)
    x = np.zeros(n_total + extra)
    acordes = [(57, 60, 64, 69), (53, 57, 60, 65), (48, 52, 55, 60), (55, 59, 62, 67)]   # Am F C G
    padrao = [0, 1, 2, 3, 2, 1, 2, 1]
    melodia = [(76, 72), (77, 72), (76, 79), (74, 71)]
    for comp in range(compassos):
        ac = acordes[comp % 4]
        for k in range(8):
            mix(x, dedilhada(midi(ac[padrao[k]]), 1.4) * (0.55 if k % 2 == 0 else 0.4), (comp * 4 + k * 0.5) * b)
        mix(x, dedilhada(midi(ac[0] - 12), 3.0) * 0.5, comp * 4 * b)
        if comp >= 8:
            n1, n2 = melodia[comp % 4]
            mix(x, flauta(midi(n1), 2 * b) * 0.35, comp * 4 * b)
            mix(x, flauta(midi(n2), 2 * b) * 0.35, (comp * 4 + 2) * b)
    x[:extra] += x[n_total:n_total + extra]
    return x[:n_total]


def musica_final():
    """música épica do chefe final: metais, baixo rápido e tambores"""
    bpm = 150
    b = 60 / bpm
    compassos = 16
    total = compassos * 4 * b
    n_total = int(SR * total)
    extra = int(SR * 2.0)
    x = np.zeros(n_total + extra)
    P = [(62, .5), (62, .5), (69, 1), (67, .5), (65, .5), (64, 1),
         (62, .5), (62, .5), (73, 1), (69, .5), (67, .5), (65, 1),
         (70, .5), (69, .5), (67, .5), (65, .5), (64, 1), (65, .5), (67, .5),
         (69, 1), (74, 1), (73, 1), (69, 1)]
    pos = 0.0
    for rep in range(4):
        for (m, d) in P:
            mix(x, metal(midi(m + 12 if rep == 2 else m), d * b + 0.15) * 0.35, pos * b)
            pos += d
    triades = [(50, 53, 57), (50, 53, 57), (46, 50, 53), (45, 49, 52)] * 4
    for i, tr in enumerate(triades):
        for nota in tr:
            mix(x, metal(midi(nota), 3 * b) * 0.16, i * 4 * b)
        for k in range(16):
            mix(x, dedilhada(midi(tr[0] - 12), 0.2) * (0.7 if k % 4 == 0 else 0.4), (i * 4 + k * 0.25) * b)
    for beat in range(compassos * 4):
        mix(x, tambor(f0=130, f1=48) * (1.0 if beat % 4 == 0 else 0.7), beat * b)
        if beat % 2 == 1:
            mix(x, chocalho(0.12) * 0.5, beat * b)
        mix(x, chocalho() * 0.12, (beat + 0.5) * b)
    x[:extra] += x[n_total:n_total + extra]
    return x[:n_total]


def fx_tick():
    t = tempo(0.09)
    return np.sin(2 * np.pi * 1500 * t) * np.exp(-t * 90) + 0.5 * np.sin(2 * np.pi * 620 * t) * np.exp(-t * 60)


def fx_gongo():
    t = tempo(1.6)
    x = np.zeros(len(t))
    for f, v, q in ((110, 1.0, 2.0), (165, .7, 2.6), (247, .5, 3.4), (352, .35, 4.4), (521, .2, 6.0)):
        x += v * np.sin(2 * np.pi * f * t) * np.exp(-t * q)
    return x * np.minimum(1, t / 0.004)


def fx_recorde():
    x = np.zeros(int(SR * 2.2))
    for ini, m, d in ((0, 72, .14), (.15, 76, .14), (.30, 79, .14), (.45, 84, .5), (.98, 79, .14), (1.12, 84, .9)):
        mix(x, sino(midi(m), d + 0.6, 3.5), ini)
        mix(x, metal(midi(m - 12), d + 0.1) * 0.3, ini)
    return x


def fx_fogo():
    n = int(SR * 1.1)
    t = np.arange(n) / SR
    ruido = np.convolve(rng.standard_normal(n), np.ones(5) / 5, mode="same")
    env = np.minimum(1, t / 0.12) * np.exp(-((t - 0.4) / 0.35) ** 2)
    rugido = np.sin(2 * np.pi * (55 + 25 * np.sin(2 * np.pi * 4 * t)) * t)
    return (ruido * 1.3 + rugido * 0.5) * env


def fx_magia():
    t = tempo(0.9)
    f = 380 + 900 * t
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) + 0.4 * np.sin(2 * np.pi * np.cumsum(f * 1.5) / SR)
    return x * np.sin(np.pi * np.clip(t / 0.9, 0, 1)) ** 1.5 * (1 + 0.3 * np.sin(2 * np.pi * 14 * t))


def fx_espada():
    n = int(SR * 0.6)
    t = np.arange(n) / SR
    sopro = np.diff(rng.standard_normal(n), prepend=0) * np.sin(np.pi * np.clip(t / 0.2, 0, 1)) ** 2 * (t < 0.2)
    tc = np.clip(t - 0.14, 0, None)
    clang = sum(np.sin(2 * np.pi * f * tc) * np.exp(-tc * q) for f, q in ((1800, 11), (2700, 14), (950, 8))) * (t >= 0.14)
    return sopro * 0.8 + clang * 0.7


def fx_pedra():
    t = tempo(0.8)
    grave = np.sin(2 * np.pi * (32 + 70 * np.exp(-t * 9)) * t) * np.exp(-t * 4.5)
    areia = np.convolve(rng.standard_normal(len(t)), np.ones(25) / 25, mode="same") * np.exp(-t * 7) * 2.2
    return grave + areia


def fx_passo():
    t = tempo(0.14)
    grave = np.sin(2 * np.pi * (70 + 60 * np.exp(-t * 40)) * t) * np.exp(-t * 28)
    areia = np.convolve(rng.standard_normal(len(t)), np.ones(8) / 8, mode="same") * np.exp(-t * 50) * 0.8
    return grave + areia


def fx_conquista():
    x = np.zeros(int(SR * 1.5))
    for i, m in enumerate((72, 76, 79, 84, 88)):
        mix(x, sino(midi(m), 0.7, 3.5), i * 0.09)
        mix(x, sino(midi(m + 12), 0.5, 7.0) * 0.25, i * 0.09)
    return x


if __name__ == "__main__":
    salvar("musica.wav", musica(), 0.6)
    salvar("dado.wav", fx_dado(), 0.7)
    salvar("acerto.wav", fx_acerto(), 0.7)
    salvar("erro.wav", fx_erro(), 0.6)
    salvar("golpe.wav", fx_golpe(), 0.9)
    salvar("escudo.wav", fx_escudo(), 0.7)
    salvar("cura.wav", fx_cura(), 0.6)
    salvar("inimigo.wav", fx_inimigo(), 0.9)
    salvar("vitoria.wav", fx_vitoria(), 0.7)
    salvar("derrota.wav", fx_derrota(), 0.7)
    salvar("clique.wav", fx_clique(), 0.6)
    salvar("carta.wav", fx_carta(), 0.5)
    salvar("musica_chefe.wav", musica_chefe(), 0.6)
    salvar("bonus.wav", fx_bonus(), 0.7)
    salvar("musica_menu.wav", musica_menu(), 0.6)
    salvar("musica_final.wav", musica_final(), 0.6)
    salvar("tick.wav", fx_tick(), 0.6)
    salvar("gongo.wav", fx_gongo(), 0.7)
    salvar("recorde.wav", fx_recorde(), 0.7)
    salvar("fogo.wav", fx_fogo(), 0.8)
    salvar("magia.wav", fx_magia(), 0.6)
    salvar("espada.wav", fx_espada(), 0.8)
    salvar("pedra.wav", fx_pedra(), 0.9)
    salvar("passo.wav", fx_passo(), 0.7)
    salvar("conquista.wav", fx_conquista(), 0.7)
    print("Pronto! Sons em:", SAIDA)
