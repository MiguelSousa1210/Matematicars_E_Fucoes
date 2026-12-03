# -*- coding: utf-8 -*-
"""
Prepara os 7 CENÁRIOS do Mundo 1 (um por inimigo) a partir de ferramentas/cenarios/cenario_N.jpg.
Cada cenário é ajustado para 1280x720 e deslocado na vertical para que o CHÃO fique na altura dos pés
dos personagens (linha y=372 da tela). A parte de baixo (onde ficam as cartas) é escurecida.

  PE = linha do chão no cenário (em pixels, na imagem 1280x720) onde os personagens devem pisar
  CORTE_TOPO = quantos pixels (na imagem já redimensionada) cortar do alto antes de ajustar (só imagens mais "altas")

Uso:  python gerar_cenarios.py        -> grava assets/imagens/cenario_1.png ... cenario_7.png
      PREVIA=pasta python gerar_cenarios.py   -> também grava uma prévia com os personagens
"""
import os
import numpy as np
from PIL import Image, ImageDraw

AQUI = os.path.dirname(os.path.abspath(__file__))
IMG = os.path.join(os.path.dirname(AQUI), "assets", "imagens")
PE_TELA = 372   # altura dos pés dos personagens na tela (igual ao main.c)

# PE = onde o chão fica na imagem (o resto é calculado)
CEN = {
    1: dict(PE=470),   # floresta       - Goblin
    2: dict(PE=500),   # cemitério      - Esqueleto
    3: dict(PE=520),   # campo da lua   - Orc
    4: dict(PE=560),   # caverna        - Troll de Pedra
    5: dict(PE=570),   # salão vermelho - Cavaleiro Negro
    6: dict(PE=555),   # laboratório    - Mago Sombrio
    7: dict(PE=575),   # salão do trono - Dragão
}
ARQ_INIM = ["goblin", "esqueleto", "orc", "troll", "cavaleiro", "mago", "dragao"]


def prepara(n):
    p = CEN[n]
    im = Image.open(os.path.join(AQUI, "cenarios", "cenario_%d.jpg" % n)).convert("RGB")
    # ajusta a 1280 de largura mantendo a proporção; se ficar mais alto que 720, corta o ALTO (o chão fica)
    h = round(im.height * 1280 / im.width)
    im = im.resize((1280, h), Image.LANCZOS)
    pe = p["PE"]
    if h > 720:
        corta = h - 720
        im = im.crop((0, corta, 1280, h))
    elif h < 720:
        im = im.resize((1280, 720), Image.LANCZOS)
    # monta a imagem final linha por linha:
    #  - acima dos pés (y < 372): sem zoom, só desloca para a linha do chão "pe" cair em y = 372
    #  - abaixo dos pés: a imagem vai esticando aos poucos (perto dos pés quase igual, embaixo bem esticada),
    #    assim o cenário preenche a tela sem emendas; essa parte fica quase toda atrás das cartas
    src = np.asarray(im).astype(np.float32)
    ys = np.arange(720, dtype=np.float32)
    L = 720.0 - pe
    t = np.maximum(ys - PE_TELA, 0)
    c = max(0.0, (720 - PE_TELA - L) / (L * L))
    d = t if c <= 1e-9 else (-1 + np.sqrt(1 + 4 * c * t)) / (2 * c)
    sy = np.where(ys < PE_TELA, pe - PE_TELA + ys, pe + d)
    sy = np.clip(sy, 0, 719.001)
    i0 = np.floor(sy).astype(int)
    i1 = np.minimum(i0 + 1, 719)
    f = (sy - i0)[:, None, None]
    canvas = Image.fromarray(np.clip(src[i0] * (1 - f) + src[i1] * f, 0, 255).astype(np.uint8))
    a = np.asarray(canvas).astype(np.float32)
    y = np.linspace(0, 1, 720)[:, None, None]
    x = np.linspace(-1, 1, 1280)[None, :, None]
    # escurece a área das cartas (embaixo) e a vinheta das bordas, para a interface ler bem
    t = np.clip((y - 0.55) / 0.45, 0, 1) ** 1.3 * 0.62
    a = a * (1 - t) + np.array([6, 5, 12], np.float32) * t
    v = np.clip((np.abs(x) - 0.65) / 0.35, 0, 1) ** 1.6 * 0.30
    a = a * (1 - v)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def previa(n, im):
    out = im.convert("RGBA")
    heroi = Image.open(os.path.join(IMG, "heroi.png")).convert("RGBA")
    ini = Image.open(os.path.join(IMG, "inimigo_%s.png" % ARQ_INIM[n - 1])).convert("RGBA")
    d = ImageDraw.Draw(out, "RGBA")
    d.ellipse([200 - 105, 372 - 14, 200 + 105, 372 + 14], fill=(0, 0, 0, 115))
    d.ellipse([1090 - 125, 372 - 14, 1090 + 125, 372 + 14], fill=(0, 0, 0, 115))
    out.alpha_composite(heroi, (70, 62))
    out.alpha_composite(ini, (930, 62))
    d.rectangle([380, 150, 900, 400], outline=(255, 0, 255, 160))      # painel
    d.rectangle([70, 462, 1040, 712], outline=(255, 255, 0, 120))      # cartas
    return out


if __name__ == "__main__":
    pasta = os.environ.get("PREVIA")
    for n in CEN:
        im = prepara(n)
        im.save(os.path.join(IMG, "cenario_%d.png" % n), optimize=True)
        if pasta:
            previa(n, im).convert("RGB").resize((640, 360)).save(os.path.join(pasta, "prev_%d.png" % n))
    print("cenários gerados em", IMG)
