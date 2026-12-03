# -*- coding: utf-8 -*-
"""
Gera TODAS as imagens do jogo ARENA DOS NÚMEROS (estilo medieval) usando Pillow.
Uso:  python gerar_imagens.py     -> as imagens vão para assets/imagens
Dá para mexer nas cores/formas aqui e rodar de novo para mudar o visual.
"""
import os, math, random
from functools import lru_cache
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

random.seed(11)
np.random.seed(11)
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAIDA = os.path.join(RAIZ, "assets", "imagens")
FONTE = os.path.join(RAIZ, "assets", "fontes", "DejaVuSerif-Bold.ttf")
os.makedirs(SAIDA, exist_ok=True)

SS = 3                               # supersampling: bordas suaves
CT = (28, 20, 16, 255)               # contorno escuro
OURO = (226, 180, 70, 255)
OURO2 = (150, 100, 26, 255)
AC, AC2, AC3 = (172, 180, 194, 255), (118, 126, 142, 255), (220, 228, 240, 255)   # aço


@lru_cache(None)
def fonte(t):
    return ImageFont.truetype(FONTE, int(t))


def salvar(img, nome):
    img.save(os.path.join(SAIDA, nome))
    print("ok", nome)


# ---------------------------------------------------------------- utilitários
def grad(w, h, c1, c2):
    t = np.linspace(0, 1, h)[:, None, None]
    a = np.array(c1, float)[None, None, :]
    b = np.array(c2, float)[None, None, :]
    return Image.fromarray(((a * (1 - t) + b * t) * np.ones((h, w, 1))).astype("uint8"), "RGBA")


def ruido(img, forca=12):
    arr = np.array(img).astype(int)
    arr[:, :, :3] = np.clip(arr[:, :, :3] + np.random.randint(-forca, forca + 1, arr.shape[:2] + (1,)), 0, 255)
    return Image.fromarray(arr.astype("uint8"), "RGBA")


def manchas(img, forca=14, passo=24):
    w, h = img.size
    pq = np.random.rand(h // passo + 2, w // passo + 2)
    m = np.array(Image.fromarray((pq * 255).astype("uint8")).resize((w, h), Image.BICUBIC)).astype(float) / 255 - 0.5
    arr = np.array(img).astype(float)
    arr[:, :, :3] = np.clip(arr[:, :, :3] + (m * forca * 2)[:, :, None], 0, 255)
    return Image.fromarray(arr.astype("uint8"), "RGBA")


def brilho(img, cx, cy, raio, cor, forca=1.0):
    w, h = img.size
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.clip(1 - np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / raio, 0, 1) ** 2 * forca
    cam = np.zeros((h, w, 4))
    cam[..., 0], cam[..., 1], cam[..., 2], cam[..., 3] = cor[0], cor[1], cor[2], a * 255
    img.alpha_composite(Image.fromarray(cam.astype("uint8"), "RGBA"))


def vinheta(img, forca=0.55):
    w, h = img.size
    yy, xx = np.mgrid[0:h, 0:w]
    d = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    k = 1 - forca * np.clip(d - 0.55, 0, 1) ** 1.5
    arr = np.array(img).astype(float)
    arr[:, :, :3] *= k[:, :, None]
    return Image.fromarray(arr.astype("uint8"), "RGBA")


def colar(dst, src, x, y):
    """alpha_composite que aceita posições negativas / fora da imagem"""
    x, y = int(round(x)), int(round(y))
    w, h = src.size
    x0, y0 = max(0, -x), max(0, -y)
    x1, y1 = min(w, dst.width - x), min(h, dst.height - y)
    if x1 > x0 and y1 > y0:
        dst.alpha_composite(src.crop((x0, y0, x1, y1)), (x + x0, y + y0))


class Tela:
    """Folha de desenho com supersampling (desenha grande, entrega pequeno e suave)."""

    def __init__(s, w, h, fundo=(0, 0, 0, 0)):
        s.w, s.h = w, h
        s.img = Image.new("RGBA", (w * SS, h * SS), fundo)
        s.d = ImageDraw.Draw(s.img)

    def _p(s, pts):
        return [(x * SS, y * SS) for x, y in pts]

    def poly(s, pts, fill, borda=CT, lw=2):
        if fill is not None:
            s.d.polygon(s._p(pts), fill=fill)
        if borda:
            s.d.line(s._p(list(pts) + [pts[0]]), fill=borda, width=max(1, int(lw * SS)), joint="curve")

    def ell(s, box, fill, borda=CT, lw=2):
        x0, y0, x1, y1 = box
        s.d.ellipse([x0 * SS, y0 * SS, x1 * SS, y1 * SS], fill=fill, outline=borda, width=int(lw * SS) if borda else 0)

    def rect(s, box, fill, borda=CT, lw=2, r=0):
        x0, y0, x1, y1 = box
        s.d.rounded_rectangle([x0 * SS, y0 * SS, x1 * SS, y1 * SS], radius=r * SS, fill=fill,
                              outline=borda, width=int(lw * SS) if borda else 0)

    def line(s, pts, cor, lw=2):
        s.d.line(s._p(pts), fill=cor, width=max(1, int(lw * SS)), joint="curve")
        r = lw * SS / 2
        for (x, y) in s._p([pts[0], pts[-1]]):
            s.d.ellipse([x - r, y - r, x + r, y + r], fill=cor)

    def membro(s, pts, cor, larg, borda=CT):
        s.line(pts, borda, larg + 5)
        s.line(pts, cor, larg)

    def texto(s, xy, txt, tam, cor, borda=None, bw=0):
        s.d.text((xy[0] * SS, xy[1] * SS), txt, font=fonte(tam * SS), fill=cor, anchor="mm",
                 stroke_width=int(bw * SS), stroke_fill=borda)

    def sprite(s, spr, px, py, ang, x, y, esc=1.0):
        """cola 'spr' girado 'ang' graus (anti-horário) em torno do pivô (px,py), pivô vai para (x,y)"""
        big = spr.resize((int(spr.width * SS * esc), int(spr.height * SS * esc)), Image.LANCZOS)
        px, py = px * SS * esc, py * SS * esc
        L = int(max(px, big.width - px, py, big.height - py)) + 2
        pad = Image.new("RGBA", (2 * L, 2 * L), (0, 0, 0, 0))
        pad.alpha_composite(big, (L - int(px), L - int(py)))
        colar(s.img, pad.rotate(ang, resample=Image.BICUBIC), x * SS - L, y * SS - L)

    def saida(s):
        return s.img.resize((s.w, s.h), Image.LANCZOS)


def estrela(t, x, y, r, cor=(255, 244, 190, 255)):
    k = r * 0.3
    t.poly([(x, y - r), (x + k, y - k), (x + r, y), (x + k, y + k), (x, y + r), (x - k, y + k), (x - r, y), (x - k, y - k)], cor, None)


N_ESC = 14


def forma_escudo(cx, top, w, h):
    hw = w / 2
    pts = [(cx - hw, top), (cx + hw, top)]
    for i in range(N_ESC + 1):
        u = i / N_ESC
        pts.append((cx + hw * math.cos(u * math.pi / 2), top + h * 0.40 + u * h * 0.60))
    for i in range(N_ESC, -1, -1):
        u = i / N_ESC
        pts.append((cx - hw * math.cos(u * math.pi / 2), top + h * 0.40 + u * h * 0.60))
    return pts


def espada_spr(lamina=(208, 216, 228, 255), luz=(242, 248, 255, 255), veio=(150, 162, 180, 255), guarda=OURO):
    """espada na horizontal, ponta para a direita; pivô na empunhadura = (158,31)"""
    t = Tela(340, 60)
    t.poly([(184, 22), (300, 22), (330, 30), (300, 38), (184, 38)], lamina, CT, 3)
    t.poly([(186, 24), (300, 24), (326, 30), (190, 30)], luz, None)
    t.line([(194, 31), (296, 31)], veio, 2)
    t.rect((176, 6, 190, 54), guarda, CT, 3, 5)
    t.rect((138, 25, 178, 36), (112, 68, 34, 255), CT, 3, 4)
    for x in (146, 156, 166):
        t.line([(x, 26), (x, 35)], (66, 40, 20, 255), 2)
    t.ell((122, 22, 142, 40), guarda, CT, 3)
    return t.saida()


# ------------------------------------------------------------ pergaminho/UI
def pergaminho(w, h, c1=(238, 222, 178), c2=(210, 184, 134)):
    img = grad(w, h, c1 + (255,), c2 + (255,))
    return vinheta(ruido(manchas(img, 14, 22), 7), 0.35)


def painel(w, h):
    base = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    base.paste(pergaminho(w - 24, h - 24), (12, 12))
    t = Tela(w, h)
    t.rect((1, 1, w - 1, h - 1), (96, 58, 30, 255), CT, 3, 18)
    t.rect((5, 5, w - 5, h - 5), (128, 82, 42, 255), None, 0, 14)
    t.rect((8, 8, w - 8, h - 8), None, OURO, 2, 11)
    t.rect((11, 11, w - 11, h - 11), (0, 0, 0, 0), CT, 2, 8)
    for (x, y) in [(15, 15), (w - 15, 15), (15, h - 15), (w - 15, h - 15)]:
        t.ell((x - 8, y - 8, x + 8, y + 8), OURO, CT, 2)
        t.ell((x - 4, y - 5, x + 1, y), (255, 240, 170, 255), None, 0)
    base.alpha_composite(t.saida())
    return base


def botao(w, h, claro):
    c1, c2 = ((184, 118, 60), (126, 74, 34)) if claro else ((134, 82, 42), (86, 50, 24))
    base = ruido(grad(w, h, c1 + (255,), c2 + (255,)), 6)
    m = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * SS - 1, h * SS - 1], radius=14 * SS, fill=255)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste(base, (0, 0), m.resize((w, h), Image.LANCZOS))
    t = Tela(w, h)
    t.rect((1, 1, w - 1, h - 1), None, CT, 3, 14)
    t.rect((5, 5, w - 5, h - 5), None, OURO if claro else OURO2, 2, 10)
    for (x, y) in [(13, 13), (w - 13, 13), (13, h - 13), (w - 13, h - 13)]:
        t.ell((x - 3, y - 3, x + 3, y + 3), OURO, CT, 1)
    out.alpha_composite(t.saida())
    return out


def dado(n):
    t = Tela(96, 96)
    t.rect((6, 8, 91, 93), (30, 20, 10, 110), None, 0, 16)
    t.rect((4, 4, 90, 90), (244, 236, 214, 255), CT, 3, 16)
    t.rect((9, 9, 85, 85), None, (214, 202, 172, 255), 2, 12)
    pos = {1: [(48, 48)], 2: [(28, 28), (68, 68)], 3: [(28, 28), (48, 48), (68, 68)],
           4: [(28, 28), (68, 28), (28, 68), (68, 68)], 5: [(28, 28), (68, 28), (48, 48), (28, 68), (68, 68)],
           6: [(30, 26), (66, 26), (30, 48), (66, 48), (30, 70), (66, 70)]}
    for (x, y) in pos.get(n, []):
        t.ell((x - 8, y - 8, x + 8, y + 8), (140, 22, 26, 255), CT, 1.5)
        t.ell((x - 4, y - 5, x - 1, y - 2), (232, 124, 112, 255), None, 0)
    if n == 0:
        t.texto((48, 50), "?", 60, (130, 30, 30, 255))
    return t.saida()


def faixa(c1, c2):
    W, H = 780, 150
    t = Tela(W, H)
    t.poly([(8, 46), (110, 46), (110, 134), (8, 134), (40, 90)], c2, CT, 3)
    t.poly([(W - 8, 46), (W - 110, 46), (W - 110, 134), (W - 8, 134), (W - 40, 90)], c2, CT, 3)
    sombra = tuple(max(0, v - 45) for v in c2[:3]) + (255,)
    t.poly([(70, 110), (110, 110), (110, 134)], sombra, CT, 2)
    t.poly([(W - 70, 110), (W - 110, 110), (W - 110, 134)], sombra, CT, 2)
    t.rect((70, 10, W - 70, 110), c1, CT, 3, 6)
    t.rect((80, 20, W - 80, 100), None, OURO, 2, 4)
    return ruido(t.saida(), 5)


def icones():
    t = Tela(32, 32)
    t.poly(forma_escudo(16, 3, 24, 26), (70, 112, 200, 255), CT, 2)
    t.rect((14, 7, 18, 24), OURO, CT, 1, 1)
    t.rect((8, 11, 24, 15), OURO, CT, 1, 1)
    salvar(t.saida(), "ic_escudo.png")
    t = Tela(32, 32)
    t.poly([(27, 3), (30, 6), (14, 22), (10, 18)], (214, 222, 234, 255), CT, 2)
    t.line([(6, 17), (16, 27)], OURO, 4)
    t.line([(10, 23), (4, 29)], (112, 68, 34, 255), 4)
    salvar(t.saida(), "ic_espada.png")
    for nome, cheia in (("gema.png", True), ("gema_vazia.png", False)):
        t = Tela(28, 28)
        if cheia:
            t.poly([(14, 2), (25, 11), (14, 26), (3, 11)], (64, 148, 255, 255), CT, 2)
            t.poly([(14, 3), (24, 11), (14, 14), (4, 11)], (150, 206, 255, 255), None)
            t.line([(14, 14), (14, 25)], (40, 96, 200, 255), 1.5)
        else:
            t.poly([(14, 2), (25, 11), (14, 26), (3, 11)], (58, 58, 70, 255), CT, 2)
        salvar(t.saida(), nome)


# --------------------------------------------------------------------- cartas
def cena(c1, c2, luz):
    img = grad(152, 82, c1 + (255,), c2 + (255,))
    brilho(img, 76, 41, 74, luz, 0.85)
    return img


def arte_espadas():
    img = cena((120, 24, 30), (38, 8, 12), (255, 120, 60))
    t = Tela(152, 82)
    t.ell((48, 14, 104, 70), (92, 14, 22, 255), OURO, 3)
    s = espada_spr()
    t.sprite(s, 158, 31, 45, 76, 44, 0.36)
    t.sprite(s, 158, 31, 135, 76, 44, 0.36)
    t.ell((67, 35, 85, 53), OURO, CT, 2)
    for (x, y) in [(28, 18), (124, 22), (24, 62), (128, 62)]:
        estrela(t, x, y, 6)
    img.alpha_composite(t.saida())
    return img


def arte_escudo():
    img = cena((30, 58, 140), (8, 14, 52), (110, 170, 255))
    t = Tela(152, 82)
    pts = forma_escudo(76, 8, 58, 68)
    t.poly(pts, (74, 118, 210, 255), CT, 3)
    t.poly([(76, 8)] + pts[1:3 + N_ESC], (46, 82, 168, 255), None)
    t.poly(pts, None, CT, 3)
    t.rect((72, 14, 80, 64), OURO, CT, 1.5, 1)
    t.rect((55, 28, 97, 36), OURO, CT, 1.5, 1)
    t.ell((68, 24, 84, 40), OURO, CT, 2)
    t.ell((72, 28, 78, 34), (255, 244, 190, 255), None, 0)
    for (x, y) in [(26, 20), (126, 24), (30, 62), (122, 60)]:
        estrela(t, x, y, 6, (200, 230, 255, 255))
    img.alpha_composite(t.saida())
    return img


def arte_pocao():
    img = cena((20, 92, 52), (6, 30, 20), (120, 255, 150))
    t = Tela(152, 82)
    t.rect((68, 14, 84, 36), (178, 226, 214, 255), CT, 2, 3)
    t.rect((65, 12, 87, 19), (196, 238, 226, 255), CT, 2, 3)
    t.rect((69, 4, 83, 13), (120, 78, 40, 255), CT, 2, 3)
    t.ell((50, 30, 102, 78), (70, 200, 100, 255), CT, 3)
    t.ell((54, 50, 98, 76), (46, 160, 78, 255), None, 0)
    t.ell((58, 36, 70, 50), (210, 255, 220, 255), None, 0)
    for (x, y, r) in [(80, 56, 4), (70, 64, 3), (88, 46, 3), (76, 26, 2)]:
        t.ell((x - r, y - r, x + r, y + r), (210, 255, 220, 255), (30, 110, 56, 255), 1)
    for (x, y) in [(28, 22), (124, 26), (30, 62), (122, 62)]:
        estrela(t, x, y, 6, (210, 255, 200, 255))
    img.alpha_composite(t.saida())
    return img


def carta(cor_a, cor_b, faixa_cor, arte):
    W, H = 180, 250
    base = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    base.paste(pergaminho(W - 14, H - 14), (7, 7))
    t = Tela(W, H)
    t.rect((1, 1, W - 1, H - 1), cor_b + (255,), CT, 3, 14)
    t.rect((4, 4, W - 4, H - 4), cor_a + (255,), None, 0, 11)
    t.rect((7, 7, W - 7, H - 7), (0, 0, 0, 0), CT, 2, 8)
    t.rect((10, 10, W - 10, H - 10), None, OURO, 1.5, 6)
    t.rect((14, 12, 166, 51), faixa_cor + (255,), CT, 2, 8)
    t.rect((17, 15, 163, 48), None, OURO, 1.5, 6)
    t.rect((14, 142, 166, 204), (250, 240, 212, 255), (120, 84, 46, 255), 2, 8)
    t.rect((14, 210, 166, 238), faixa_cor + (255,), CT, 2, 8)
    t.rect((17, 213, 163, 235), None, OURO, 1.5, 5)
    for (x, y) in [(11, 11), (169, 11), (11, 239), (169, 239)]:
        t.ell((x - 4, y - 4, x + 4, y + 4), OURO, CT, 1.5)
    base.alpha_composite(t.saida())
    base.alpha_composite(arte(), (14, 55))
    d = ImageDraw.Draw(base)
    d.rectangle([14, 55, 165, 136], outline=CT, width=2)
    d.rectangle([16, 57, 163, 134], outline=OURO, width=1)
    return base


# -------------------------------------------------------------- personagens
def heroi():
    t = Tela(260, 310)
    t.poly([(86, 96), (176, 96), (214, 250), (188, 298), (130, 272), (74, 298), (46, 250)], (150, 28, 40, 255), CT, 3)
    t.poly([(130, 110), (176, 96), (214, 250), (188, 298), (130, 272)], (116, 20, 32, 255), None)
    for x in (96, 136):
        t.rect((x, 196, x + 28, 280), AC2, CT, 3, 6)
        t.poly([(x - 6, 272), (x + 30, 272), (x + 40, 298), (x - 12, 298)], (86, 52, 28, 255), CT, 3)
    t.rect((88, 98, 172, 212), AC, CT, 3, 14)
    t.rect((96, 106, 124, 196), AC3, None, 0, 10)
    t.poly([(100, 104), (160, 104), (156, 204), (130, 214), (104, 204)], (46, 78, 170, 255), CT, 3)
    t.poly([(130, 104), (160, 104), (156, 204), (130, 214)], (36, 62, 140, 255), None)
    t.texto((130, 152), "π", 56, OURO, CT, 2)
    t.rect((88, 190, 172, 204), (96, 60, 30, 255), CT, 3, 4)
    t.rect((120, 188, 140, 206), OURO, CT, 2, 3)
    t.membro([(84, 118), (66, 176)], AC, 14)
    t.membro([(176, 118), (206, 152)], AC, 14)
    t.ell((70, 94, 108, 130), AC, CT, 3)
    t.ell((152, 94, 190, 130), AC, CT, 3)
    t.ell((76, 98, 92, 112), AC3, None, 0)
    t.ell((158, 98, 174, 112), AC3, None, 0)
    pts = forma_escudo(46, 130, 62, 92)
    t.poly(pts, (60, 100, 190, 255), CT, 4)
    t.poly([(46, 130)] + pts[1:3 + N_ESC], (40, 72, 150, 255), None)
    t.poly(pts, None, CT, 4)
    t.rect((42, 138, 50, 208), OURO, CT, 1.5, 1)
    t.rect((22, 158, 70, 166), OURO, CT, 1.5, 1)
    t.sprite(espada_spr(), 158, 31, 64, 206, 152, 0.62)
    t.ell((197, 142, 216, 162), AC, CT, 3)
    t.rect((114, 88, 146, 106), AC2, CT, 3, 4)
    t.poly([(132, 46), (104, 24), (68, 30), (58, 58), (92, 50), (118, 64)], (190, 36, 46, 255), CT, 3)
    t.poly([(132, 46), (104, 24), (86, 28), (110, 48)], (228, 84, 88, 255), None)
    t.ell((102, 40, 162, 106), AC, CT, 3)
    t.ell((108, 46, 130, 82), AC3, None, 0)
    t.rect((108, 66, 156, 79), (22, 18, 24, 255), CT, 2, 3)
    t.ell((120, 70, 127, 76), (255, 250, 220, 255), None, 0)
    t.ell((139, 70, 146, 76), (255, 250, 220, 255), None, 0)
    t.line([(132, 44), (132, 66)], AC2, 3)
    return t.saida()


def goblin():
    t = Tela(320, 310)
    V, V2, V3 = (104, 170, 62, 255), (74, 128, 44, 255), (150, 208, 98, 255)
    for x in (134, 182):
        t.rect((x, 236, x + 26, 284), V, CT, 3, 8)
        t.ell((x - 12, 272, x + 38, 302), V2, CT, 3)
    t.membro([(214, 192), (240, 240)], V, 14)
    t.ell((112, 168, 232, 264), (126, 82, 42, 255), CT, 3)
    t.ell((126, 176, 172, 232), (160, 110, 62, 255), None, 0)
    t.rect((120, 216, 224, 232), (70, 44, 22, 255), CT, 2, 3)
    clava = Tela(200, 70)
    clava.rect((10, 30, 140, 42), (116, 72, 36, 255), CT, 3, 5)
    clava.ell((112, 8, 196, 62), (104, 64, 32, 255), CT, 3)
    for (x, y) in [(150, 8), (176, 14), (150, 62), (178, 56)]:
        clava.poly([(x - 6, y), (x + 6, y), (x, y - 12 if y < 36 else y + 12)], (190, 192, 200, 255), CT, 2)
    t.membro([(126, 190), (98, 168)], V, 14)
    t.sprite(clava.saida(), 40, 36, 128, 98, 168, 1.0)
    t.ell((88, 158, 110, 180), V, CT, 3)
    t.poly([(104, 92), (22, 58), (46, 104), (100, 130)], V, CT, 3)
    t.poly([(98, 98), (50, 76), (62, 104), (98, 118)], (228, 152, 142, 255), None)
    t.poly([(224, 92), (304, 56), (284, 102), (228, 130)], V, CT, 3)
    t.poly([(230, 98), (278, 74), (266, 104), (230, 118)], (228, 152, 142, 255), None)
    t.ell((100, 54, 232, 178), V, CT, 3)
    t.ell((114, 62, 164, 112), V3, None, 0)
    for x in (126, 176):
        t.ell((x, 96, x + 30, 120), (255, 226, 60, 255), CT, 2)
        t.rect((x + 13, 98, x + 17, 118), CT, None, 0, 1)
    t.line([(122, 86), (154, 98)], CT, 4)
    t.line([(210, 86), (178, 98)], CT, 4)
    t.poly([(158, 118), (176, 118), (167, 140)], V2, CT, 2)
    t.poly([(124, 142), (210, 142), (196, 166), (138, 166)], (60, 20, 24, 255), CT, 3)
    for x in range(140, 196, 14):
        t.poly([(x, 143), (x + 9, 143), (x + 4, 156)], (250, 246, 230, 255), CT, 1)
    return t.saida()


def esqueleto():
    t = Tela(320, 310)
    O, O2 = (238, 232, 214, 255), (176, 168, 146, 255)
    for x, dx in ((150, -4), (190, 4)):
        t.membro([(x, 232), (x + dx, 292)], O, 12)
    t.ell((124, 286, 172, 306), O, CT, 3)
    t.ell((172, 286, 222, 306), O, CT, 3)
    t.ell((136, 206, 206, 246), O, CT, 3)
    t.ell((160, 218, 182, 238), (30, 24, 24, 255), None, 0)
    t.membro([(171, 128), (171, 214)], O2, 7)
    for i in range(4):
        y = 140 + i * 17
        t.membro([(171, y), (144, y + 8), (138, y + 22)], O, 5, CT)
        t.membro([(171, y), (198, y + 8), (204, y + 22)], O, 5, CT)
    t.membro([(140, 140), (112, 178), (100, 206)], O, 9)
    t.membro([(202, 140), (224, 182), (216, 208)], O, 9)
    t.ell((196, 174, 262, 240), (122, 80, 42, 255), CT, 3)
    t.ell((220, 198, 238, 216), (174, 174, 182, 255), CT, 2)
    esp = espada_spr()
    t.sprite(esp, 158, 31, 112, 100, 204, 0.55)
    t.ell((90, 196, 112, 216), O, CT, 3)
    t.rect((130, 104, 212, 130), O2, CT, 3, 6)
    t.ell((126, 28, 216, 114), O, CT, 3)
    t.rect((140, 98, 202, 130), O, CT, 3, 8)
    for x in range(148, 200, 10):
        t.line([(x, 108), (x, 126)], CT, 2)
    for x in (140, 176):
        t.ell((x, 62, x + 26, 88), (24, 18, 20, 255), CT, 2)
        t.ell((x + 9, 70, x + 17, 80), (255, 70, 50, 255), None, 0)
    t.poly([(165, 90), (178, 90), (171, 102)], (24, 18, 20, 255), None)
    t.poly([(120, 66), (222, 66), (214, 36), (172, 18), (130, 36)], (118, 120, 130, 255), CT, 3)
    t.rect((166, 52, 176, 100), (118, 120, 130, 255), CT, 2, 2)
    return t.saida()


def orc():
    t = Tela(320, 310)
    G, G2, G3 = (94, 130, 72, 255), (64, 96, 50, 255), (132, 170, 102, 255)
    for x in (124, 180):
        t.rect((x, 232, x + 42, 292), (98, 66, 38, 255), CT, 3, 8)
        t.poly([(x - 8, 286), (x + 46, 286), (x + 54, 306), (x - 14, 306)], (52, 36, 24, 255), CT, 3)
    t.ell((92, 100, 252, 258), G, CT, 4)
    t.ell((110, 112, 172, 192), G3, None, 0)
    t.poly([(110, 122), (140, 112), (232, 214), (202, 228)], (100, 62, 32, 255), CT, 3)
    t.rect((104, 214, 242, 238), (70, 46, 26, 255), CT, 3, 4)
    t.ell((160, 212, 186, 240), OURO, CT, 2)
    t.ell((198, 98, 266, 152), (122, 126, 136, 255), CT, 3)
    for (x, y) in [(214, 100), (236, 96), (256, 110)]:
        t.poly([(x - 7, y + 6), (x + 7, y + 6), (x + 1, y - 18)], (200, 202, 210, 255), CT, 2)
    t.line([(48, 296), (74, 64)], CT, 12)
    t.line([(48, 296), (74, 64)], (116, 74, 38, 255), 7)
    t.poly([(74, 50), (36, 30), (22, 70), (44, 112), (74, 94)], (170, 176, 188, 255), CT, 3)
    t.poly([(70, 56), (40, 40), (32, 70), (50, 100), (70, 88)], (222, 228, 238, 255), None)
    t.membro([(116, 142), (80, 188), (64, 210)], G, 26)
    t.ell((50, 198, 82, 228), G, CT, 3)
    t.ell((136, 42, 216, 126), G2, CT, 3)
    t.poly([(166, 44), (190, 44), (178, 22)], (24, 20, 20, 255), CT, 2)
    t.poly([(138, 70), (126, 54), (150, 62)], G2, CT, 2)
    t.poly([(214, 70), (226, 54), (202, 62)], G2, CT, 2)
    t.ell((146, 88, 208, 134), G2, CT, 3)
    for x in (152, 186):
        t.ell((x, 70, x + 16, 82), (255, 70, 50, 255), CT, 2)
    t.line([(148, 62), (170, 74)], CT, 5)
    t.line([(206, 62), (184, 74)], CT, 5)
    t.ell((168, 90, 186, 100), (30, 40, 26, 255), None, 0)
    t.poly([(156, 108), (150, 78), (168, 106)], (250, 246, 226, 255), CT, 2)
    t.poly([(196, 108), (202, 78), (184, 106)], (250, 246, 226, 255), CT, 2)
    return t.saida()


def mago():
    t = Tela(320, 310)
    R1, R2 = (86, 42, 134, 255), (54, 22, 90, 255)
    t.poly([(140, 120), (206, 120), (254, 298), (92, 298)], R1, CT, 3)
    t.poly([(180, 120), (206, 120), (254, 298), (172, 298)], R2, None)
    for (x0, x1) in [(150, 128), (172, 170), (194, 212)]:
        t.line([(x0, 160), (x1, 292)], (62, 28, 100, 255), 2)
    t.poly([(96, 282), (250, 282), (254, 298), (92, 298)], OURO, CT, 2)
    t.rect((142, 190, 206, 204), (40, 20, 60, 255), CT, 2, 3)
    t.ell((166, 188, 182, 206), OURO, CT, 2)
    t.membro([(200, 132), (234, 170), (250, 162)], R1, 22)
    t.ell((240, 152, 262, 174), (214, 176, 146, 255), CT, 3)
    t.line([(104, 302), (112, 56)], CT, 11)
    t.line([(104, 302), (112, 56)], (122, 80, 42, 255), 7)
    t.membro([(150, 132), (122, 172), (110, 190)], R1, 22)
    t.ell((98, 180, 122, 204), (214, 176, 146, 255), CT, 3)
    t.poly([(128, 86), (222, 86), (208, 54), (196, 32), (206, 12), (182, 16), (166, 42), (148, 62)], R1, CT, 3)
    t.poly([(166, 42), (182, 16), (206, 12), (196, 32), (190, 44)], R2, None)
    t.ell((104, 76, 248, 104), R2, CT, 3)
    estrela(t, 168, 68, 9, OURO)
    t.ell((142, 88, 208, 142), (24, 14, 34, 255), CT, 3)
    for x in (156, 182):
        t.ell((x, 108, x + 13, 117), (130, 255, 255, 255), None, 0)
    t.poly([(146, 130), (204, 130), (192, 174), (175, 194), (158, 174)], (228, 228, 238, 255), CT, 3)
    t.ell((98, 34, 126, 62), (170, 70, 255, 255), CT, 3)
    img = t.saida()
    brilho(img, 112, 48, 62, (200, 100, 255), 0.95)
    return img


def troll():
    t = Tela(320, 310)
    P, P2, P3 = (124, 128, 134, 255), (84, 88, 96, 255), (170, 174, 180, 255)          # pedra
    MU, MU2 = (92, 140, 70, 255), (122, 172, 92, 255)                                    # musgo
    for x in (122, 186):
        t.rect((x, 226, x + 50, 292), P2, CT, 3, 10)
        t.poly([(x - 10, 284), (x + 60, 284), (x + 68, 306), (x - 16, 306)], P, CT, 3)
        t.line([(x + 14, 238), (x + 24, 262), (x + 16, 282)], CT, 3)
    t.ell((86, 92, 258, 264), P, CT, 4)
    t.ell((108, 108, 182, 202), P3, None, 0)
    for (x0, y0, x1, y1) in [(122, 150, 152, 170), (198, 132, 228, 148), (170, 198, 202, 216)]:
        t.ell((x0, y0, x1, y1), P2, CT, 2)
    t.line([(130, 118), (150, 148), (140, 176), (160, 202)], CT, 3)
    t.line([(214, 152), (200, 178), (216, 206)], CT, 3)
    t.ell((190, 96, 262, 138), MU, CT, 3)
    for (x, y) in [(202, 108), (224, 100), (248, 112), (216, 126)]:
        t.ell((x - 9, y - 7, x + 9, y + 7), MU2, None, 0)
    t.rect((96, 214, 250, 242), (84, 62, 40, 255), CT, 3, 6)
    clava = Tela(220, 90)
    clava.rect((6, 36, 124, 54), (112, 74, 42, 255), CT, 3, 6)
    clava.poly([(112, 20), (170, 6), (212, 30), (214, 62), (172, 84), (114, 70)], P, CT, 3)
    clava.line([(140, 24), (162, 46), (150, 70)], CT, 2)
    t.membro([(112, 138), (78, 188), (66, 208)], P2, 30)
    t.sprite(clava.saida(), 36, 45, 100, 66, 206, 1.0)
    t.ell((50, 194, 84, 228), P, CT, 3)
    t.membro([(236, 140), (262, 196), (254, 232)], P2, 30)
    t.ell((238, 220, 272, 254), P, CT, 3)
    t.ell((132, 40, 214, 122), P2, CT, 3)
    t.ell((142, 46, 172, 76), P3, None, 0)
    t.ell((138, 30, 208, 58), MU, CT, 2)
    t.poly([(140, 72), (210, 72), (204, 82), (146, 82)], CT, None, 0)
    for x in (152, 186):
        t.ell((x, 82, x + 16, 94), (255, 220, 70, 255), CT, 2)
    t.ell((144, 98, 208, 134), P, CT, 3)
    t.poly([(156, 106), (150, 80), (168, 104)], (242, 238, 222, 255), CT, 2)
    t.poly([(198, 106), (204, 80), (186, 104)], (242, 238, 222, 255), CT, 2)
    return t.saida()


def cavaleiro():
    t = Tela(320, 310)
    N1, N2, N3 = (46, 46, 60, 255), (26, 26, 36, 255), (88, 88, 108, 255)
    V = (206, 32, 44, 255)
    t.poly([(110, 100), (230, 100), (270, 250), (240, 302), (170, 270), (100, 302), (70, 250)], (74, 14, 26, 255), CT, 3)
    t.poly([(170, 112), (230, 100), (270, 250), (240, 302), (170, 270)], (48, 8, 16, 255), None)
    for x in (132, 176):
        t.rect((x, 206, x + 32, 284), N1, CT, 3, 6)
        t.line([(x + 7, 220), (x + 7, 276)], N3, 3)
        t.poly([(x - 8, 276), (x + 38, 276), (x + 46, 302), (x - 14, 302)], N2, CT, 3)
    t.rect((112, 100, 232, 220), N1, CT, 3, 16)
    t.rect((122, 108, 150, 208), N3, None, 0, 10)
    t.line([(172, 110), (172, 212)], V, 3)
    t.texto((172, 158), "√", 60, V, CT, 2)
    t.rect((112, 192, 232, 208), N2, CT, 3, 4)
    t.ell((160, 190, 184, 210), V, CT, 2)
    for x0 in (88, 208):
        t.ell((x0, 92, x0 + 50, 136), N1, CT, 3)
        t.poly([(x0 + 14, 98), (x0 + 36, 98), (x0 + 25, 70)], N3, CT, 2)
    t.membro([(118, 124), (96, 176)], N1, 18)
    t.membro([(224, 124), (246, 170), (240, 196)], N1, 18)
    pts = forma_escudo(250, 150, 64, 96)
    t.poly(pts, N2, CT, 4)
    t.poly([(250, 150)] + pts[1:3 + N_ESC], (16, 16, 24, 255), None)
    t.poly(pts, None, CT, 4)
    t.ell((236, 176, 264, 204), V, CT, 3)
    t.ell((244, 184, 256, 196), N2, None, 0)
    t.sprite(espada_spr((58, 58, 74, 255), (118, 118, 148, 255), (30, 30, 40, 255), (150, 30, 40, 255)), 158, 31, 112, 96, 176, 0.7)
    t.ell((86, 166, 108, 188), N1, CT, 3)
    t.rect((152, 88, 192, 108), N2, CT, 3, 4)
    t.poly([(138, 62), (112, 30), (104, 66)], N3, CT, 3)
    t.poly([(206, 62), (232, 30), (240, 66)], N3, CT, 3)
    t.poly([(172, 44), (150, 14), (174, 2), (206, 16), (190, 44)], V, CT, 3)
    t.ell((136, 40, 208, 108), N1, CT, 3)
    t.ell((142, 46, 160, 80), N3, None, 0)
    t.rect((146, 68, 198, 82), N2, CT, 2, 3)
    t.rect((150, 72, 194, 78), V, None, 0, 2)
    t.line([(172, 44), (172, 104)], N3, 3)
    img = t.saida()
    brilho(img, 172, 75, 40, (255, 60, 60), 0.5)
    return img


def dragao():
    """corpo do dragão (a asa é outra imagem para poder bater no jogo)"""
    t = Tela(320, 310)
    V1, V2, V3, V4 = (178, 38, 38, 255), (128, 24, 30, 255), (240, 200, 124, 255), (216, 76, 58, 255)
    t.membro([(246, 232), (292, 234), (312, 198), (300, 152)], V1, 22)
    t.poly([(300, 154), (284, 132), (300, 112), (318, 134)], V2, CT, 3)
    for (x, y) in [(268, 226), (296, 224), (308, 196)]:
        t.poly([(x - 6, y + 4), (x + 6, y + 4), (x, y - 14)], V3, CT, 2)
    t.ell((212, 206, 276, 280), V1, CT, 3)
    t.ell((222, 274, 284, 302), V1, CT, 3)
    for x in (236, 254, 272):
        t.poly([(x - 5, 298), (x + 5, 298), (x, 308)], V3, CT, 1.5)
    t.ell((110, 126, 266, 268), V1, CT, 4)
    t.ell((122, 134, 250, 196), V4, None, 0)
    t.ell((112, 150, 192, 264), V3, None, 0)
    for y in range(160, 262, 14):
        t.line([(116, y), (186, y)], (200, 150, 84, 255), 2)
    t.ell((128, 226, 262, 268), V2, None, 0)
    for row in range(150, 256, 16):
        for col in range(196, 262, 16):
            if ((col - 188) / 78) ** 2 + ((row - 197) / 71) ** 2 < 0.7:
                t.line([(col - 6, row), (col, row + 5), (col + 6, row)], V2, 1.5)
    t.ell((124, 236, 166, 286), V1, CT, 3)
    t.ell((112, 278, 172, 304), V1, CT, 3)
    for x in (118, 134, 150):
        t.poly([(x - 5, 300), (x + 5, 300), (x, 309)], V3, CT, 1.5)
    for x in range(150, 256, 17):
        yt = 197 - 71 * math.sqrt(max(0.0, 1 - ((x - 188) / 78) ** 2))
        t.poly([(x - 8, yt + 4), (x + 8, yt + 4), (x + 1, yt - 20)], V3, CT, 2)
    t.membro([(150, 172), (128, 122), (112, 96)], V1, 34)
    t.membro([(142, 162), (128, 124), (118, 104)], V3, 9, V3)
    t.poly([(44, 92), (150, 100), (130, 112), (62, 112)], (60, 10, 14, 255), None)
    t.poly([(56, 104), (146, 104), (130, 128), (82, 128), (58, 116)], V2, CT, 3)
    t.poly([(36, 84), (60, 64), (100, 52), (140, 56), (156, 84), (148, 102), (100, 104), (48, 98)], V1, CT, 3)
    for x in range(62, 138, 15):
        t.poly([(x, 99), (x + 8, 100), (x + 4, 110)], (250, 246, 230, 255), CT, 1)
        t.poly([(x + 8, 106), (x + 16, 106), (x + 12, 97)], (250, 246, 230, 255), CT, 1)
    t.ell((112, 64, 134, 80), (255, 224, 60, 255), CT, 2)
    t.ell((118, 66, 125, 78), CT, None, 0)
    t.poly([(102, 62), (138, 56), (134, 68), (106, 72)], V2, CT, 2)
    t.ell((52, 78, 60, 86), (40, 8, 10, 255), None, 0)
    t.poly([(128, 58), (158, 14), (168, 26), (148, 62)], V3, CT, 2)
    t.poly([(106, 54), (118, 6), (132, 16), (124, 58)], V3, CT, 2)
    t.poly([(40, 98), (12, 78), (18, 98), (2, 106), (22, 110), (10, 128), (42, 114)], (255, 130, 30, 255), CT, 2)
    t.poly([(40, 100), (22, 90), (26, 102), (14, 108), (30, 110), (40, 108)], (255, 226, 90, 255), None)
    img = t.saida()
    brilho(img, 24, 104, 56, (255, 150, 40), 0.8)
    brilho(img, 123, 72, 22, (255, 220, 80), 0.6)
    return img


def dragao_asa():
    """asa do dragão: a raiz fica em (22,172); no jogo ela gira em torno desse ponto (bate as asas)"""
    t = Tela(210, 190)
    M1, M2, OSSO, GARRA = (150, 28, 44, 255), (104, 18, 32, 255), (92, 14, 26, 255), (240, 200, 124, 255)
    dedos = [(34, 14), (104, 6), (172, 40), (204, 112)]
    pulso = (62, 80)
    pts = [(22, 172), dedos[0]]
    for a, b in zip(dedos, dedos[1:]):
        pts += [((a[0] + b[0]) / 2 - 6, (a[1] + b[1]) / 2 + 26), b]
    pts += [(120, 150)]
    t.poly(pts, M1, CT, 3)
    t.poly([(22, 172), pulso, (120, 150)], M2, None)
    t.line([(22, 172), pulso], OSSO, 7)
    t.line([(22, 172), pulso], (150, 44, 58, 255), 3)
    for d_ in dedos:
        t.line([pulso, d_], OSSO, 6)
        t.line([pulso, d_], (158, 50, 64, 255), 2.5)
    t.poly([(pulso[0] - 8, pulso[1] + 4), (pulso[0] + 4, pulso[1] - 14), (pulso[0] + 12, pulso[1] + 8)], GARRA, CT, 2)
    return t.saida()


# --------------------------------------------------------------- cenários
def banner(cor, simbolo):
    t = Tela(120, 190)
    t.rect((0, 0, 120, 14), (92, 56, 30, 255), CT, 3, 4)
    t.poly([(8, 14), (112, 14), (112, 140), (60, 172), (8, 140)], cor, CT, 3)
    t.poly([(16, 22), (104, 22), (104, 134), (60, 160), (16, 134)], None, OURO, 2)
    t.texto((60, 80), simbolo, 72, OURO, CT, 2)
    return t.saida()


def fundo_arena():
    W, H, HZ = 1280, 720, 372
    img = Image.new("RGBA", (W, H), (46, 42, 52, 255))
    d = ImageDraw.Draw(img)
    bh, bw = 56, 112
    for r in range(HZ // bh + 2):
        for c in range(-1, W // bw + 2):
            x, y = c * bw + (r % 2) * bw // 2, r * bh
            v = random.randint(-14, 14)
            cor = (92 + v, 86 + v, 96 + v, 255)
            d.rectangle([x + 3, y + 3, x + bw - 3, y + bh - 3], fill=cor)
            d.line([x + 3, y + 3, x + bw - 3, y + 3], fill=(cor[0] + 24, cor[1] + 24, cor[2] + 26, 255), width=3)
            d.line([x + 3, y + bh - 4, x + bw - 3, y + bh - 4], fill=(cor[0] - 28, cor[1] - 28, cor[2] - 26, 255), width=3)
    img.paste(grad(W, H - HZ, (72, 56, 50, 255), (24, 18, 20, 255)), (0, HZ))
    d = ImageDraw.Draw(img)
    VY = 200
    for xb in range(-600, W + 700, 150):
        xt = W / 2 + (xb - W / 2) * (HZ - VY) / (H - VY)
        d.line([(xt, HZ), (xb, H)], fill=(36, 28, 30, 255), width=3)
    for k in range(1, 9):
        y = HZ + (H - HZ) * (k / 8) ** 1.8
        d.line([(0, y), (W, y)], fill=(36, 28, 30, 255), width=3)
    d.rectangle([0, HZ - 8, W, HZ + 5], fill=(28, 22, 26, 255))
    img = ruido(img, 8)
    for x, cor, simb in [(330, (40, 70, 150, 255), "+"), (640, (150, 28, 40, 255), "π"), (950, (34, 110, 62, 255), "×")]:
        colar(img, banner(cor, simb), x - 60, 0)
    for x in (44, 1236):
        t = Tela(80, 150)
        t.rect((34, 70, 46, 150), (70, 54, 40, 255), CT, 2, 2)
        t.poly([(14, 52), (66, 52), (56, 80), (24, 80)], (50, 40, 36, 255), CT, 3)
        t.poly([(40, 4), (62, 36), (56, 56), (24, 56), (18, 36)], (255, 150, 30, 255), CT, 2)
        t.poly([(40, 20), (52, 40), (48, 54), (30, 54), (28, 40)], (255, 226, 90, 255), None)
        colar(img, t.saida(), x - 40, 90)
        brilho(img, x, 150, 300, (255, 150, 50), 0.55)
    img = vinheta(img, 0.6)
    a = np.zeros((H, W, 4), np.uint8)
    a[..., 3] = (np.clip((np.arange(H) - 400) / 320, 0, 1) * 150)[:, None]
    img.alpha_composite(Image.fromarray(a, "RGBA"))
    return img


def lobo():
    t = Tela(320, 310)
    P1, P2, P3 = (176, 206, 236, 255), (132, 164, 204, 255), (226, 240, 252, 255)
    CR = (150, 230, 250, 255)
    t.poly([(256, 176), (292, 150), (314, 104), (300, 98), (286, 130), (262, 150)], P1, CT, 3)
    t.poly([(292, 150), (314, 104), (304, 102), (290, 126)], P3, None)
    for x in (238, 262):
        t.poly([(x - 16, 214), (x + 18, 214), (x + 22, 290), (x - 4, 290)], P2, CT, 3)
        t.ell((x - 18, 280, x + 28, 304), P1, CT, 3)
    for x in (128, 158):
        t.poly([(x - 14, 214), (x + 18, 214), (x + 14, 290), (x - 10, 290)], P1, CT, 3)
        t.ell((x - 20, 280, x + 24, 304), P3, CT, 3)
    t.ell((108, 140, 276, 252), P1, CT, 4)
    t.ell((126, 214, 266, 250), P3, None, 0)
    t.ell((120, 150, 200, 190), P3, None, 0)
    for (x, y, h) in [(170, 146, 40), (206, 140, 52), (242, 146, 44)]:
        t.poly([(x - 10, y + 6), (x + 10, y + 6), (x + 3, y - h)], CR, CT, 2)
    t.poly([(96, 130), (150, 120), (170, 190), (120, 200)], P2, CT, 3)
    for (x, y) in [(110, 126), (130, 118), (150, 120), (160, 136)]:
        t.poly([(x - 12, y + 10), (x + 10, y + 6), (x + 2, y - 16)], P3, CT, 2)
    t.ell((40, 96, 142, 176), P1, CT, 3)
    t.poly([(46, 124), (6, 148), (14, 164), (60, 166)], P1, CT, 3)
    t.poly([(12, 150), (58, 160), (52, 170), (22, 166)], (60, 20, 30, 255), CT, 2)
    for x in (20, 32, 44):
        t.poly([(x, 154), (x + 6, 156), (x + 2, 166)], (250, 250, 250, 255), CT, 1)
    t.ell((8, 138, 22, 150), (30, 30, 50, 255), None, 0)
    t.poly([(92, 104), (100, 64), (118, 100)], P2, CT, 3)
    t.poly([(110, 100), (130, 62), (140, 104)], P2, CT, 3)
    t.ell((70, 118, 92, 134), (140, 240, 255, 255), CT, 2)
    t.ell((78, 122, 86, 132), (20, 60, 100, 255), None, 0)
    t.poly([(64, 110), (96, 116), (92, 122), (66, 120)], CT, None, 0)
    img = t.saida()
    brilho(img, 80, 126, 28, (150, 240, 255), 0.7)
    return img


def golem():
    t = Tela(320, 310)
    C1, C2, C3 = (70, 190, 210, 255), (40, 130, 170, 255), (170, 245, 255, 255)
    R = (96, 108, 126, 255)
    for x in (126, 188):
        t.poly([(x, 226), (x + 54, 226), (x + 62, 290), (x - 6, 290)], C2, CT, 3)
        t.poly([(x + 8, 232), (x + 30, 232), (x + 26, 284), (x + 2, 284)], C3, None)
        t.poly([(x - 14, 290), (x + 70, 290), (x + 78, 306), (x - 22, 306)], R, CT, 3)
    t.poly([(110, 120), (200, 96), (270, 130), (262, 214), (172, 240), (100, 210)], C1, CT, 4)
    t.poly([(110, 120), (200, 96), (190, 160), (120, 176)], C3, None)
    t.poly([(200, 96), (270, 130), (262, 214), (190, 160)], C2, None)
    t.line([(190, 160), (172, 240)], CT, 3)
    t.line([(120, 176), (190, 160), (262, 214)], CT, 3)
    t.ell((166, 150, 206, 190), (255, 255, 255, 255), CT, 3)
    for (x, y, h, w) in [(96, 118, 60, 22), (116, 100, 46, 18), (224, 104, 56, 20), (246, 120, 48, 18)]:
        t.poly([(x - w, y + 20), (x + w, y + 20), (x + 4, y - h)], C3, CT, 3)
    t.membro([(112, 150), (78, 196), (74, 228)], C2, 32)
    t.poly([(54, 226), (100, 226), (104, 262), (50, 264)], C1, CT, 3)
    t.membro([(262, 150), (292, 196), (284, 226)], C2, 32)
    t.poly([(262, 224), (308, 224), (312, 262), (258, 262)], C1, CT, 3)
    t.poly([(150, 40), (206, 40), (222, 84), (178, 112), (134, 84)], C3, CT, 3)
    t.poly([(178, 112), (222, 84), (206, 40), (178, 60)], C1, None)
    t.rect((152, 68, 170, 78), (255, 255, 255, 255), CT, 2, 2)
    t.rect((186, 68, 204, 78), (255, 255, 255, 255), CT, 2, 2)
    img = t.saida()
    brilho(img, 186, 170, 90, (120, 240, 255), 0.55)
    brilho(img, 161, 73, 22, (255, 255, 255), 0.6)
    brilho(img, 195, 73, 22, (255, 255, 255), 0.6)
    return img


def lich():
    t = Tela(320, 310)
    R1, R2 = (36, 60, 104, 255), (20, 36, 70, 255)
    OSSO, AZ = (232, 236, 228, 255), (120, 230, 255, 255)
    t.poly([(126, 116), (214, 116), (262, 290), (236, 270), (212, 304), (186, 276), (160, 306), (134, 274), (104, 300), (90, 270)], R1, CT, 3)
    t.poly([(180, 118), (214, 116), (262, 290), (236, 270), (212, 304), (186, 276)], R2, None)
    t.line([(160, 130), (150, 280)], OURO, 4)
    t.line([(194, 130), (206, 280)], OURO, 4)
    t.membro([(138, 134), (108, 176), (96, 196)], R1, 20)
    t.membro([(206, 134), (240, 168), (254, 160)], R1, 20)
    t.ell((88, 188, 110, 208), OSSO, CT, 2)
    t.ell((246, 150, 268, 172), OSSO, CT, 2)
    t.line([(100, 300), (100, 70)], CT, 11)
    t.line([(100, 300), (100, 70)], (110, 100, 130, 255), 7)
    t.ell((82, 36, 118, 76), OSSO, CT, 3)
    t.ell((90, 50, 98, 60), CT, None, 0)
    t.ell((104, 50, 112, 60), CT, None, 0)
    t.poly([(92, 40), (100, 6), (108, 40)], AZ, CT, 2)
    t.poly([(120, 112), (150, 96), (170, 116), (190, 96), (222, 112), (214, 134), (126, 134)], R2, CT, 3)
    t.ell((142, 46, 202, 112), OSSO, CT, 3)
    t.rect((152, 96, 192, 122), OSSO, CT, 3, 6)
    for x in range(158, 190, 8):
        t.line([(x, 104), (x, 118)], CT, 2)
    t.ell((152, 66, 170, 86), CT, None, 0)
    t.ell((176, 66, 194, 86), CT, None, 0)
    t.ell((157, 71, 165, 81), AZ, None, 0)
    t.ell((181, 71, 189, 81), AZ, None, 0)
    t.poly([(168, 90), (178, 90), (173, 100)], CT, None, 0)
    t.poly([(140, 56), (146, 20), (158, 40), (172, 12), (186, 40), (198, 20), (204, 56)], OURO, CT, 3)
    for (x, y) in [(172, 34), (150, 46), (194, 46)]:
        t.ell((x - 5, y - 5, x + 5, y + 5), AZ, CT, 2)
    img = t.saida()
    brilho(img, 100, 30, 50, (120, 220, 255), 0.9)
    brilho(img, 161, 76, 20, AZ, 0.6)
    brilho(img, 185, 76, 20, AZ, 0.6)
    brilho(img, 160, 180, 140, (80, 140, 255), 0.25)
    return img


def fundo_gelo():
    """cenário do Mundo 2: caverna de gelo"""
    W, H, HZ = 1280, 720, 372
    rnd = random.Random(5)
    img = Image.new("RGBA", (W, H), (34, 44, 66, 255))
    d = ImageDraw.Draw(img)
    bh, bw = 56, 112
    for r in range(HZ // bh + 2):
        for c in range(-1, W // bw + 2):
            x, y = c * bw + (r % 2) * bw // 2, r * bh
            v = rnd.randint(-12, 12)
            cor = (70 + v, 94 + v, 128 + v, 255)
            d.rectangle([x + 3, y + 3, x + bw - 3, y + bh - 3], fill=cor)
            d.line([x + 3, y + 3, x + bw - 3, y + 3], fill=(cor[0] + 40, cor[1] + 40, cor[2] + 34, 255), width=3)
            d.line([x + 3, y + bh - 4, x + bw - 3, y + bh - 4], fill=(cor[0] - 26, cor[1] - 26, cor[2] - 24, 255), width=3)
    img.paste(grad(W, H - HZ, (104, 136, 176, 255), (14, 22, 42, 255)), (0, HZ))
    d = ImageDraw.Draw(img)
    for xb in range(-600, W + 700, 150):
        d.line([(W / 2 + (xb - W / 2) * (HZ - 200) / (H - 200), HZ), (xb, H)], fill=(40, 62, 98, 255), width=3)
    for k in range(1, 9):
        y = HZ + (H - HZ) * (k / 8) ** 1.8
        d.line([(0, y), (W, y)], fill=(40, 62, 98, 255), width=3)
    d.rectangle([0, HZ - 8, W, HZ + 5], fill=(24, 34, 58, 255))
    img = ruido(img, 8)
    for x, cor, simb in [(330, (40, 110, 150, 255), "÷"), (640, (36, 60, 130, 255), "π"), (950, (90, 150, 200, 255), "%")]:
        colar(img, banner(cor, simb), x - 60, 0)
    for x in (44, 1236):
        t = Tela(80, 150)
        t.rect((34, 70, 46, 150), (60, 70, 90, 255), CT, 2, 2)
        t.poly([(14, 52), (66, 52), (56, 80), (24, 80)], (44, 56, 80, 255), CT, 3)
        t.poly([(40, 4), (62, 36), (56, 56), (24, 56), (18, 36)], (90, 190, 255, 255), CT, 2)
        t.poly([(40, 20), (52, 40), (48, 54), (30, 54), (28, 40)], (210, 245, 255, 255), None)
        colar(img, t.saida(), x - 40, 90)
        brilho(img, x, 150, 300, (110, 190, 255), 0.55)
    for _ in range(26):                                   # estalactites de gelo no teto
        x, h, w = rnd.randint(0, W), rnd.randint(26, 90), rnd.randint(10, 22)
        ice = Tela(w * 2, h + 4)
        ice.poly([(2, 0), (w * 2 - 2, 0), (w, h)], (196, 230, 255, 255), CT, 2)
        ice.poly([(w, 0), (w * 2 - 2, 0), (w, h)], (140, 190, 235, 255), None)
        colar(img, ice.saida(), x - w, 0)
    for _ in range(12):                                   # cristais no chão
        x, h = rnd.randint(0, W), rnd.randint(20, 54)
        cr = Tela(40, h + 6)
        cr.poly([(4, h + 4), (20, 2), (36, h + 4)], (150, 230, 250, 255), CT, 2)
        cr.poly([(20, 2), (36, h + 4), (20, h + 4)], (90, 180, 220, 255), None)
        colar(img, cr.saida(), x, HZ + rnd.randint(-4, 40))
    img = vinheta(img, 0.6)
    a = np.zeros((H, W, 4), np.uint8)
    a[..., 3] = (np.clip((np.arange(H) - 400) / 320, 0, 1) * 150)[:, None]
    img.alpha_composite(Image.fromarray(a, "RGBA"))
    return img


def castelo():
    W, H, o = 640, 470, 70
    t = Tela(W, H)
    P, T = (14, 12, 30, 255), (24, 14, 46, 255)
    t.rect((20, 250 + o, 620, 470), P, None, 0)
    for x in range(20, 620, 28):
        t.rect((x, 238 + o, x + 16, 254 + o), P, None, 0)
    for (x0, x1, top) in [(60, 150, 160), (490, 580, 160)]:
        t.rect((x0, top + o, x1, 470), P, None, 0)
        for x in range(x0, x1, 22):
            t.rect((x, top - 14 + o, x + 12, top + 2 + o), P, None, 0)
        t.poly([(x0 - 8, top - 12 + o), (x1 + 8, top - 12 + o), ((x0 + x1) / 2, top - 96 + o)], T, None, 0)
    t.rect((250, 70 + o, 390, 470), P, None, 0)
    for x in range(250, 390, 24):
        t.rect((x, 56 + o, x + 14, 74 + o), P, None, 0)
    t.poly([(240, 62 + o), (400, 62 + o), (320, -30 + o)], T, None, 0)
    t.line([(320, -30 + o), (320, -64 + o)], P, 3)
    t.poly([(320, -64 + o), (352, -54 + o), (320, -44 + o)], (190, 36, 46, 255), None, 0)
    luz = (255, 208, 96, 255)
    for (x, y) in [(300, 120), (340, 120), (320, 190), (95, 230), (535, 230), (105, 300), (525, 300), (290, 260), (350, 260)]:
        t.rect((x - 6, y - 12 + o, x + 6, y + 8 + o), luz, None, 0, 5)
    t.poly([(298, 470), (298, 392 + o), (320, 372 + o), (342, 392 + o), (342, 470)], (90, 56, 24, 255), None, 0)
    return t.saida()


def fundo_titulo():
    W, H = 1280, 720
    img = grad(W, H, (10, 12, 42, 255), (118, 64, 100, 255))
    d = ImageDraw.Draw(img)
    for _ in range(300):
        x, y, r, b = random.randint(0, W), random.randint(0, int(H * .62)), random.choice([1, 1, 1, 2]), random.randint(160, 255)
        d.ellipse([x - r, y - r, x + r, y + r], fill=(b, b, min(255, b + 20), 255))
    brilho(img, 1000, 160, 320, (255, 238, 190), 0.8)
    d = ImageDraw.Draw(img)
    d.ellipse([950, 110, 1050, 210], fill=(250, 244, 224, 255))
    for cx, cy, r in [(975, 140, 12), (1018, 180, 9), (990, 188, 6), (1020, 130, 5)]:
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(228, 220, 194, 255))

    def serra(base, amp, cor, passo, sem):
        rnd = random.Random(sem)
        pts = [(0, H)] + [(x, base - rnd.randint(0, amp)) for x in range(0, W + passo, passo)] + [(W, H)]
        d.polygon(pts, fill=cor)

    serra(470, 130, (46, 38, 82, 255), 110, 3)
    serra(540, 90, (30, 24, 60, 255), 80, 5)
    colar(img, castelo(), 330, 205)
    serra(650, 40, (10, 8, 22, 255), 140, 7)
    d.rectangle([0, 690, W, H], fill=(10, 8, 22, 255))
    return vinheta(img, 0.5)


def logo():
    W, H = 920, 330
    base = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    def dourado(txt, tam, cy, traco):
        f = fonte(tam)
        m = Image.new("L", (W, H), 0)
        ImageDraw.Draw(m).text((W // 2, cy), txt, font=f, anchor="mm", fill=255)
        b = Image.new("L", (W, H), 0)
        ImageDraw.Draw(b).text((W // 2, cy), txt, font=f, anchor="mm", fill=255, stroke_width=traco, stroke_fill=255)
        base.paste((0, 0, 0, 170), (6, 8), b.filter(ImageFilter.GaussianBlur(5)))
        base.paste((40, 20, 8, 255), (0, 0), b)
        base.paste(grad(W, H, (255, 240, 160, 255), (178, 112, 26, 255)), (0, 0), m)

    dourado("ARENA DOS", 74, 76, 7)
    dourado("NÚMEROS", 132, 188, 10)
    ImageDraw.Draw(base).text((W // 2, 292), "— Duelo de Expressões —", font=fonte(36), anchor="mm",
                              fill=(244, 226, 180, 255), stroke_width=4, stroke_fill=(30, 16, 8, 255))
    return base


# ------------------------------------------------------------------- principal
if __name__ == "__main__":
    # titulo_fundo.png, botao.png e botao_hover.png agora vêm de gerar_menu.py (fundo novo + botões em 9 fatias)
    salvar(fundo_arena(), "bg_arena.png")
    salvar(logo(), "logo.png")
    salvar(painel(520, 250), "painel.png")
    salvar(painel(1040, 600), "painel_grande.png")
    for n in range(7):
        salvar(dado(n), "dado_%d.png" % n)
    salvar(faixa((176, 34, 42, 255), (112, 20, 28, 255)), "faixa_vitoria.png")
    salvar(faixa((70, 70, 90, 255), (42, 42, 58, 255)), "faixa_derrota.png")
    icones()
    salvar(carta((170, 38, 42), (96, 16, 20), (128, 24, 30), arte_espadas), "carta_ataque.png")
    salvar(carta((52, 96, 192), (24, 46, 108), (30, 60, 140), arte_escudo), "carta_escudo.png")
    salvar(carta((52, 156, 80), (24, 84, 44), (28, 108, 54), arte_pocao), "carta_cura.png")
    # Herói e os 7 inimigos do Mundo 1 NÃO são mais desenhados por aqui: são PNGs prontos (pixel art) em assets/imagens
    # (heroi.png, inimigo_goblin.png, inimigo_esqueleto.png, inimigo_orc.png, inimigo_troll.png, inimigo_cavaleiro.png,
    #  inimigo_mago.png, inimigo_dragao.png). Para trocar, é só substituir o PNG, sem Python.
    salvar(dragao_asa(), "dragao_asa.png")
    salvar(lobo(), "inimigo_lobo.png")
    salvar(golem(), "inimigo_golem.png")
    salvar(lich(), "inimigo_lich.png")
    salvar(fundo_gelo(), "bg_arena2.png")
    print("Pronto! Imagens em:", SAIDA)
