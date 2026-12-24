"""Gera [project]/src/AparenciaMascaras.h a partir de cabecas.py e das pictures do jogo.

  python3 tools/aparencia/gerar.py [pasta da prévia]
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from texturas import le, RAIZ
from cabecas import CABELO, ROSTO

LADO = 64           # a máscara do cabelo tem 64 x 64, com 16 tons (meio byte cada)


def mascara(nome, a):
    partes, fora, modo, *sempre = CABELO[nome]
    h, w = a.shape[:2]
    m = Image.new('L', (w * 2, h * 2))
    d = ImageDraw.Draw(m)
    for ps, v in ((partes, 255), (fora, 0)):
        for p in ps:
            d.polygon([(x * w * 2, y * h * 2) for x, y in p], fill=v)
    m = np.asarray(m.resize((w, h), Image.BOX)).astype(np.float32) / 255
    if modo != 'tudo':
        f = a[:, :, :3].astype(np.float32)
        b, g, r = f[..., 0], f[..., 1], f[..., 2]
        mx, mn = f.max(2), f.min(2)
        if modo == 'cor':       # a pele tem r > g > b com folga; o cabelo destas pictures não
            pele = np.clip((r - b - .16 * mx - 4) / 14, 0, 1) * np.clip((r - g + 2) / 8, 0, 1) * np.clip((g - b + .06 * mx) / 8, 0, 1)
            m *= 1 - pele
        else:
            verm = np.clip((r - 2.05 * g + 6) / (.12 * r + 6), 0, 1)
            m *= np.maximum(verm, np.clip((46 - mx) / 14, 0, 1))
    if sempre:
        q = Image.new('L', (w, h))
        for p in sempre[0]:
            ImageDraw.Draw(q).polygon([(x * w, y * h) for x, y in p], fill=255)
        m = np.maximum(m, np.asarray(q).astype(np.float32) / 255)
    return m


def main():
    previa = sys.argv[1] if len(sys.argv) > 1 else None
    linhas, tabela, quadros = [], [], []
    for nome in sorted(set(CABELO) | set(ROSTO)):
        a = le(nome)
        h, w = a.shape[:2]
        ganho, masc = 0, 0
        if nome in CABELO:
            m = mascara(nome, a)
            f = a[:, :, :3].astype(np.float32)
            luz = f[..., 0] * .11 + f[..., 1] * .59 + f[..., 2] * .3
            vis = (m > .6) & (luz > 14) & (f.min(2) < 246)
            if a.shape[2] == 4:
                vis &= a[..., 3] > 128
            ganho = int(np.clip(np.percentile(luz[vis], 90), 40, 240))
            cheia = CABELO[nome][1] == [] and CABELO[nome][2] == 'tudo' and len(CABELO[nome][0]) == 1 and CABELO[nome][0][0] == [(0, 0), (1, 0), (1, 1), (0, 1)]
            if not cheia:
                q = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).resize((LADO, LADO), Image.BOX)).astype(int)
                q = ((q + 8) // 17).clip(0, 15)
                by = (q[:, 0::2] << 4 | q[:, 1::2]).ravel()
                linhas.append('\t{ // %s\n\t"%s" },' % (nome, ''.join('%02x' % v for v in by)))
                masc = len(linhas)
        olhos, raio, cx, boca = ROSTO.get(nome, ([], (0, 0), 0, 0))
        o = list(olhos) + [(0, 0)] * (2 - len(olhos))
        tabela.append('\t{ "%s", %d, %d, %d, { { %sf, %sf }, { %sf, %sf } }, %sf, %sf, %sf, %sf },' % (
            nome, ganho, masc, len(olhos), *(float(v) for v in (*o[0], *o[1], *raio, cx, boca))))
        if previa:
            im = a[:, :, 2::-1].astype(np.float32)
            if nome in CABELO:
                im = im * (1 - m[..., None] * .6) + np.array([0, 255, 60]) * m[..., None] * .6
            im = Image.fromarray(im.astype(np.uint8)).resize((260, 260), 3)
            d = ImageDraw.Draw(im)
            for x, y in olhos:
                d.ellipse([(x - raio[0]) * 260, (y - raio[1]) * 260, (x + raio[0]) * 260, (y + raio[1]) * 260], outline='red')
            if olhos:
                d.line([cx * 260, 0, cx * 260, 260], fill='cyan')
                d.line([0, abs(boca) * 260, 260, abs(boca) * 260], fill='cyan')
            quadros.append((nome, im))
    s = ('// Gerado por tools/aparencia/gerar.py: não editar à mão.\n#define PTLOOK_LADO %d\n'
         'static const struct { const char *szHex; } PtLookMasc[] = {\n%s\n};\n'
         'static const PTLOOKTEX PtLookTex[] = {\n%s\n};\n') % (LADO, '\n'.join(linhas), '\n'.join(tabela))
    s = s.replace('\t{ // ', '\t// ').replace('\n\t"', '\n\t{ "')
    open(os.path.join(RAIZ, '[project]', 'src', 'AparenciaMascaras.h'), 'w', encoding='utf-8', newline='\r\n').write(s)
    print(len(tabela), 'pictures,', len(linhas), 'máscaras')
    if previa:
        for k in range(0, len(quadros), 30):
            q = quadros[k:k + 30]
            S = Image.new('RGB', (6 * 264, 5 * 276))
            d = ImageDraw.Draw(S)
            for i, (n, im) in enumerate(q):
                S.paste(im, (i % 6 * 264, i // 6 * 276))
                d.text((i % 6 * 264 + 3, i // 6 * 276 + 262), n, fill='white')
            S.save(os.path.join(previa, 'mascaras%d.png' % (k // 30)))


main()
