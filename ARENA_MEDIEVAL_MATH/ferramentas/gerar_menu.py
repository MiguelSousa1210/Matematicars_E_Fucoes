# -*- coding: utf-8 -*-
"""
Gera o FUNDO DO MENU (a partir de fundo_menu_original.jpg) e os BOTÕES (9 fatias, esticam sem deformar).
Uso:  python gerar_menu.py   -> grava assets/imagens/titulo_fundo.png, botao.png e botao_hover.png
Precisa de Pillow e numpy.
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(os.path.dirname(AQUI), "assets", "imagens")
os.makedirs(SAIDA, exist_ok=True)


def fundo():
    W, H = 1280, 720
    im = Image.open(os.path.join(AQUI, "fundo_menu_original.jpg")).convert("RGB").resize((W, H), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32)
    y = np.linspace(0, 1, H)[:, None, None]
    x = np.linspace(-1, 1, W)[None, :, None]
    a *= 0.92
    # escurece de baixo para cima (onde ficam botões e textos) com um tom azul-arroxeado
    t = np.clip((y - 0.34) / 0.66, 0, 1) ** 1.2 * 0.80
    a = a * (1 - t) + np.array([8, 6, 20], np.float32) * t
    # vinheta nas laterais e cantos
    v = np.clip((np.abs(x) - 0.55) / 0.45, 0, 1) ** 1.6 * 0.45 + np.clip((0.12 - y) / 0.12, 0, 1) * 0.25
    a = a * (1 - v)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")


def botao(hover):
    S = 192                       # imagem 192x192, cantos de 56 px (desenhados na metade do tamanho)
    cut = 26                      # cantos chanfrados
    def chanfro(inset, c=cut):
        i = inset
        return [(i + c, i), (S - i - c, i), (S - i, i + c), (S - i, S - i - c),
                (S - i - c, S - i), (i + c, S - i), (i, S - i - c), (i, i + c)]
    if hover:
        topo, base = (104, 68, 40), (62, 38, 26)
        ouro_a, ouro_b = (255, 226, 130), (206, 150, 52)
    else:
        topo, base = (66, 44, 32), (34, 22, 18)
        ouro_a, ouro_b = (226, 184, 86), (146, 100, 36)
    k = 4
    big = Image.new("RGBA", (S * k, S * k), (0, 0, 0, 0))
    def poly(img, pts, fill):
        m = Image.new("L", img.size, 0)
        ImageDraw.Draw(m).polygon([(px * k, py * k) for px, py in pts], fill=255)
        img.paste(fill, (0, 0), m)
        return m
    # contorno de ferro
    poly(big, chanfro(2), Image.new("RGBA", big.size, (14, 10, 10, 255)))
    # corpo: degradê vertical com um pouco de ruído (couro/madeira escura)
    h = np.linspace(0, 1, S * k)[:, None, None]
    g = np.array(topo, np.float32) * (1 - h) + np.array(base, np.float32) * h
    g = np.repeat(g, S * k, axis=1)
    rng = np.random.default_rng(5)
    g += rng.normal(0, 4.0, g.shape[:2])[:, :, None]
    corpo = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)).convert("RGBA")
    poly(big, chanfro(8), corpo)
    # faixa de luz suave no alto
    luz = Image.new("RGBA", big.size, (255, 230, 170, 26 if not hover else 44))
    m = Image.new("L", big.size, 0)
    ImageDraw.Draw(m).polygon([(px * k, py * k) for px, py in chanfro(12, 22)], fill=255)
    m2 = Image.new("L", big.size, 0)
    ImageDraw.Draw(m2).rectangle([0, 0, S * k, int(S * k * 0.47)], fill=255)
    big.paste(luz, (0, 0), Image.fromarray(np.minimum(np.asarray(m), np.asarray(m2))))
    # filete dourado (degradê) e filete interno fino
    d = ImageDraw.Draw(big)
    ouro = Image.new("RGBA", big.size)
    gh = np.linspace(0, 1, S * k)[:, None, None]
    gold = np.array(ouro_a, np.float32) * (1 - gh) + np.array(ouro_b, np.float32) * gh
    ouro = Image.fromarray(np.repeat(gold, S * k, axis=1).astype(np.uint8)).convert("RGBA")
    linha = Image.new("L", big.size, 0)
    ImageDraw.Draw(linha).line([(px * k, py * k) for px, py in chanfro(11) + [chanfro(11)[0]]], fill=255, width=3 * k, joint="curve")
    big.paste(ouro, (0, 0), linha)
    fino = Image.new("L", big.size, 0)
    ImageDraw.Draw(fino).line([(px * k, py * k) for px, py in chanfro(20, 18) + [chanfro(20, 18)[0]]], fill=120, width=k, joint="curve")
    big.paste(ouro, (0, 0), fino)
    # losangos dourados nos 4 chanfros
    for (cx, cy) in [(11 + 9, 11 + 9), (S - 20, 20), (20, S - 20), (S - 20, S - 20)]:
        r = 6
        pts = [(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)]
        d.polygon([(px * k, py * k) for px, py in pts], fill=(*ouro_a, 255), outline=(14, 10, 10, 255))
    return big.resize((S, S), Image.LANCZOS)


def preview(bt, bh):
    """imagem de teste do menu (só para conferir o visual)"""
    cena = fundo()
    logo = Image.open(os.path.join(SAIDA, "logo.png")).convert("RGBA")
    esc = 0.56
    logo = logo.resize((int(logo.width * esc), int(logo.height * esc)), Image.LANCZOS)
    cena.alpha_composite(logo, ((1280 - logo.width) // 2, 2))
    def fatia(img, x, y, w, h):
        c, C = 56, 28
        out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        S = img.width
        def pedaco(sx, sy, sw, sh, dw, dh):
            return img.crop((sx, sy, sx + sw, sy + sh)).resize((max(1, dw), max(1, dh)), Image.LANCZOS)
        out.alpha_composite(pedaco(0, 0, c, c, C, C), (0, 0))
        out.alpha_composite(pedaco(S - c, 0, c, c, C, C), (w - C, 0))
        out.alpha_composite(pedaco(0, S - c, c, c, C, C), (0, h - C))
        out.alpha_composite(pedaco(S - c, S - c, c, c, C, C), (w - C, h - C))
        out.alpha_composite(pedaco(c, 0, S - 2 * c, c, w - 2 * C, C), (C, 0))
        out.alpha_composite(pedaco(c, S - c, S - 2 * c, c, w - 2 * C, C), (C, h - C))
        out.alpha_composite(pedaco(0, c, c, S - 2 * c, C, h - 2 * C), (0, C))
        out.alpha_composite(pedaco(S - c, c, c, S - 2 * c, C, h - 2 * C), (w - C, C))
        out.alpha_composite(pedaco(c, c, S - 2 * c, S - 2 * c, w - 2 * C, h - 2 * C), (C, C))
        cena.alpha_composite(out, (int(x), int(y)))
    from PIL import ImageFont
    f = ImageFont.truetype(os.path.join(os.path.dirname(AQUI), "assets", "fontes", "DejaVuSerif-Bold.ttf"), 24)
    btns = [(520, 340, 240, 64, "Jogar", 0), (520, 410, 240, 64, "Nível: Normal", 1), (440, 480, 64, 64, "-", 0),
            (776, 480, 64, 64, "+", 0), (330, 550, 200, 64, "Como jogar", 0), (540, 550, 200, 64, "Ranking", 0), (750, 550, 200, 64, "Sair", 0)]
    for x, y, w, h, s, hv in btns:
        fatia(bh if hv else bt, x, y, w, h)
        ImageDraw.Draw(cena).text((x + w / 2, y + h / 2), s, font=f, anchor="mm", fill=(255, 240, 200, 255))
    return cena


if __name__ == "__main__":
    fundo().save(os.path.join(SAIDA, "titulo_fundo.png"), optimize=True)
    bt, bh = botao(False), botao(True)
    bt.save(os.path.join(SAIDA, "botao.png"))
    bh.save(os.path.join(SAIDA, "botao_hover.png"))
    if os.environ.get("PREVIA"):
        preview(bt, bh).convert("RGB").save(os.environ["PREVIA"])
    print("fundo e botões gerados em", SAIDA)
