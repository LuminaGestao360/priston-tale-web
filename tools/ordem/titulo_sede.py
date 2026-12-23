#!/usr/bin/env python3
"""Desenha o nome da Sede das Ordens no minimapa (data/Field/Title/o_village-2t.tga: 128 x 16, 32 bits).

O de antes estava em coreano. O cabecalho embaralhado dos .tga do jogo vem do letreiro de Ricarten.
Precisa do Pillow e de uma fonte serifada em negrito.
"""
import os
from PIL import Image, ImageDraw, ImageFont

PASTA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "Field", "Title")
FONTE = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
TEXTO, W, H = "Sede das Ordens", 128, 16


def main():
    # a moldura e a do letreiro de Ricarten, com o nome apagado
    with open(os.path.join(PASTA, "village-2t.tga"), "rb") as f:
        base = f.read()
    img = Image.frombytes("RGBA", (W, H), base[18:18 + W * H * 4], "raw", "BGRA").transpose(Image.FLIP_TOP_BOTTOM)
    d = ImageDraw.Draw(img)
    d.rectangle((12, 3, 115, H - 1), fill=img.getpixel((10, 8)))
    font = ImageFont.truetype(FONTE, 10)
    d.text((W / 2, 9), TEXTO, font=font, fill=(255, 250, 235, 255), anchor="mm", stroke_width=1, stroke_fill=(40, 26, 10, 255))
    r, g, b, a = img.transpose(Image.FLIP_TOP_BOTTOM).split()
    data = Image.merge("RGBA", (b, g, r, a)).tobytes()
    with open(os.path.join(PASTA, "o_village-2t.tga"), "wb") as f:
        f.write(base[:18] + data + base[18 + len(data):])    # mesmo tamanho: a lista de arquivos do site nao muda


if __name__ == "__main__":
    main()
