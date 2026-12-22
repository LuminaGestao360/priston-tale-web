"""Traduz para o portugues as telas de carregamento (data/StartImage/login/Loading).

  python3 tools/telas-pt/gerar.py <originais> <fontes> <saida> [previa]

<originais>  pasta com os .bmp em ingles (git show f4bb6a42:data/StartImage/login/Loading/<nome>)
<fontes>     pasta com young-serif-latin-400-normal.ttf, uncial-antiqua-latin-400-normal.ttf e
             texgyrechorus-mediumitalic.otf
<saida>      onde gravar os .bmp prontos (o cabecalho embaralhado do jogo e mantido)
[previa]     pasta para PNGs de conferencia

Depois, atualize o data_manifest.txt com [project]/src/web/manifest_add.py.
"""
import os
import struct
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from historias import HISTORIAS
from mapa import MAPA

TAMANHO = (1920, 1280)
SERIFA = "young-serif-latin-400-normal.ttf"
CURSIVA = "texgyrechorus-mediumitalic.otf"


def le(caminho):
    """BMP de 24 bits do jogo: "A8" no lugar de "BM" e i*i somado a cada byte do cabecalho."""
    dados = open(caminho, "rb").read()
    cab = bytearray(dados[:54])
    if cab[:2] == b"A8":
        for i in range(2, 14):
            cab[i] = (cab[i] - i * i) & 255
    inicio, (larg, alt) = struct.unpack_from("<I", cab, 10)[0], struct.unpack_from("<ii", cab, 18)
    assert struct.unpack_from("<H", cab, 28)[0] == 24 and alt > 0, caminho
    passo = (larg * 3 + 3) & ~3
    pix = np.frombuffer(dados, np.uint8, passo * alt, inicio).reshape(alt, passo)
    return dados, inicio, pix[::-1, :larg * 3].reshape(alt, larg, 3).copy()


def grava(caminho, dados, inicio, img):
    """Troca so os pixels: tamanho, cabecalho e sobra do fim continuam os do original."""
    alt, larg = img.shape[:2]
    passo = (larg * 3 + 3) & ~3
    linhas = np.zeros((alt, passo), np.uint8)
    linhas[:, :larg * 3] = img[::-1].reshape(alt, larg * 3)
    pixels = linhas.tobytes()
    with open(caminho, "wb") as f:
        f.write(dados[:inicio] + pixels + dados[inicio + len(pixels):])


def acha_letras(img, caixa, claro=True, folga=7, traco=11, limite=60, corte=165, canal=np.min):
    """Mascara (do tamanho da imagem) dos tracos finos das letras dentro da caixa, com folga em volta."""
    x0, y0, x1, y1 = caixa
    m = 24
    X0, Y0, X1, Y1 = max(0, x0 - m), max(0, y0 - m), min(img.shape[1], x1 + m), min(img.shape[0], y1 + m)
    parte = img[Y0:Y1, X0:X1]
    cinza = canal(parte, axis=2) if claro else parte.max(axis=2)
    nucleo = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (traco, traco))
    fino = cv2.morphologyEx(cinza, cv2.MORPH_TOPHAT if claro else cv2.MORPH_BLACKHAT, nucleo)
    letras = ((fino > limite) & ((cinza > corte) if claro else (cinza < 150))).astype(np.uint8)
    letras = cv2.dilate(letras, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * folga + 1,) * 2))
    masc = np.zeros(img.shape[:2], np.uint8)
    masc[y0:y1, x0:x1] = letras[y0 - Y0:y1 - Y0, x0 - X0:x1 - X0]
    return masc


def refaz(img, masc):
    """Refaz o fundo onde a mascara marca, a partir do desenho em volta."""
    x, y, larg, alt = cv2.boundingRect(masc)
    r = np.s_[max(0, y - 12):y + alt + 12, max(0, x - 12):x + larg + 12]
    img[r] = cv2.inpaint(img[r].copy(), masc[r], 5, cv2.INPAINT_TELEA)


def escreve(img, x, y, texto, fonte, cor, alinha="m", contorno=None, larg_contorno=0, sombra=0, inclina=False,
            espaco=0):
    """Texto com o meio da linha em y; cor e contorno em RGB; sombra = raio do brilho escuro."""
    camada = Image.new("L", img.shape[1::-1])
    borda = Image.new("L", img.shape[1::-1])
    base = y + round(fonte.size * 0.34)
    d, db = ImageDraw.Draw(camada), ImageDraw.Draw(borda)
    if alinha == "m":
        x -= (fonte.getlength(texto) + espaco * (len(texto) - 1)) / 2
    for i, letra in enumerate(texto):
        ponto = (x + fonte.getlength(texto[:i + 1]) - fonte.getlength(letra) + espaco * i, base)
        d.text(ponto, letra, 255, fonte, "ls")
        db.text(ponto, letra, 255, fonte, "ls", stroke_width=larg_contorno, stroke_fill=255)
    if inclina:
        m = (1, 0.2, -0.2 * base, 0, 1, 0)
        camada, borda = (c.transform(c.size, Image.AFFINE, m, Image.BICUBIC) for c in (camada, borda))
    cx = borda.getbbox()
    f = 3 * sombra + 2
    x0, y0, x1, y1 = max(0, cx[0] - f), max(0, cx[1] - f), min(img.shape[1], cx[2] + f), min(img.shape[0], cx[3] + f)
    letra, volta = (np.asarray(c.crop((x0, y0, x1, y1)), np.float32) / 255 for c in (camada, borda))
    alvo = img[y0:y1, x0:x1].astype(np.float32)

    def pinta(alvo, alfa, rgb):
        return alvo + (np.float32(rgb[::-1]) - alvo) * alfa[..., None]

    if contorno is not None:
        if sombra:
            alvo = pinta(alvo, np.clip(cv2.GaussianBlur(volta, (0, 0), sombra) * 1.25, 0, 1) * 0.85, contorno)
        alvo = pinta(alvo, volta, contorno)
    img[y0:y1, x0:x1] = np.clip(pinta(alvo, letra, cor) + 0.5, 0, 255).astype(np.uint8)


def historia(img, blocos, fontes):
    masc = np.zeros(img.shape[:2], np.uint8)
    for b in blocos:
        caixas = [b["apaga"]] if "apaga" in b else [
            (x0, round(b["y"] + i * b["passo"]) - 17, x1, round(b["y"] + i * b["passo"]) + 19)
            for i, (x0, x1) in enumerate(b["linhas"])]
        for caixa in caixas:
            masc |= acha_letras(img, caixa)
    refaz(img, masc)
    for b in blocos:
        fonte = ImageFont.truetype(os.path.join(fontes, SERIFA), b.get("corpo", 30))
        for i, linha in enumerate(b["texto"].split("\n")):
            if linha:
                escreve(img, b["x"], round(b["y"] + i * b["passo"]), linha, fonte, (255, 250, 240),
                        b.get("alinha", "m"), b.get("brilho", (12, 8, 6)), 2, 4, b.get("inclina", False), b.get("espaco", 1.2))


def titulo_prisao(img, fontes):
    """O letreiro "Ancient Prison", verde-azulado com brilho no meio, acima do texto da prisao."""
    x0, y0, x1, y1 = 1222, 856, 1624, 909
    parte = img[y0:y1, x0:x1]
    azul = (parte[..., 0].astype(int) - parte[..., 2] > 22).astype(np.uint8)
    img[y0:y1, x0:x1] = cv2.inpaint(parte.copy(), cv2.dilate(azul, np.ones((5, 5), np.uint8)), 5, cv2.INPAINT_TELEA)
    fonte = ImageFont.truetype(os.path.join(fontes, CURSIVA), 60)
    camada = Image.new("L", img.shape[1::-1])
    ImageDraw.Draw(camada).text((1424, 904), "Prisão Antiga", 255, fonte, "ms")
    y = np.arange(img.shape[0], dtype=np.float32)[:, None, None]
    luz = np.clip(1 - np.abs(y - 885) / 12, 0, 1)
    cor = np.float32((112, 110, 38)) + luz * np.float32((95, 50, 25))
    alfa = np.asarray(camada, np.float32)[..., None] / 255
    img[:] = np.clip(img + (cor - img) * alfa + 0.5, 0, 255).astype(np.uint8)


def mapa(img, itens, fontes):
    masc = np.zeros(img.shape[:2], np.uint8)
    for t in itens:
        for caixa in t["apaga"]:
            masc |= acha_letras(img, caixa, t.get("claro", False), t.get("folga", 2), t.get("traco", 13),
                                t.get("limite", 30), 120, np.max)
    refaz(img, masc)
    for t in itens:
        linhas = t["texto"].split("\n")
        corpo = t["corpo"]
        while True:
            fonte = ImageFont.truetype(os.path.join(fontes, t.get("fonte", CURSIVA)), corpo)
            if max(map(fonte.getlength, linhas)) <= t.get("larg", 999):
                break
            corpo -= 1
        for i, linha in enumerate(linhas):
            y = round(t["y"] + (i - (len(linhas) - 1) / 2) * t.get("passo", t["corpo"] * 0.86))
            escreve(img, t["x"], y, linha, fonte, t.get("cor", (24, 18, 10)), t.get("alinha", "m"),
                    t.get("contorno"), t.get("larg_contorno", 0))


def main():
    originais, fontes, saida = sys.argv[1:4]
    previa = sys.argv[4] if len(sys.argv) > 4 else None
    for nome in ["Map", *HISTORIAS]:
        dados, inicio, img = le(os.path.join(originais, nome + ".bmp"))
        assert img.shape[1::-1] == TAMANHO, nome
        if nome == "Map":
            mapa(img, MAPA, fontes)
        else:
            historia(img, HISTORIAS[nome], fontes)
        if nome == "map-ch-knight":
            titulo_prisao(img, fontes)
        grava(os.path.join(saida, nome + ".bmp"), dados, inicio, img)
        if previa:
            cv2.imwrite(os.path.join(previa, nome + ".png"), img)
        print(nome)


if __name__ == "__main__":
    main()
