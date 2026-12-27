"""Aeternum, a Torre do Infinito (torre.md), no ceu a leste de Ricarten, entre os dois pieres, e o Mural dos Herois diante da pergola do leste, embaixo dela.
Vai dentro do mv_ilha_gelo.smd, que o jogo ja carrega: nao pede programa novo. Dez andares que flutuam um sobre o outro, cada um com a cor
do seu mundo, presos por uma coluna de luz fraca. Pedra gasta, cores queimadas, poucas faces. Chamado por multiverso.py.
"""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from modelo import DATA, Malha, Mat, Objeto, malha_grade

TORRE, MURAL = Mat('field\\ricarten\\mv_torre.bmp', aceso=.45), Mat('field\\ricarten\\mv_mural.bmp', aceso=.22)
LUGAR, LUGAR_MURAL = (5150, 230, -17900), (3092, 233, -17760)
# a pedra de cada andar, de baixo para cima: outono, vila, ninho, deserto, ferro, neve, mar, brasa, cristal, templo
CORES = [(150, 116, 82), (122, 126, 112), (112, 102, 118), (176, 150, 108), (122, 104, 94), (158, 168, 178), (98, 128, 128), (128, 88, 74), (134, 122, 158), (186, 176, 148)]
LINHA = 48                                                  # altura de cada andar na pintura; as ultimas 32 linhas sao da rocha de baixo


def _ruido(g, a, l):
    s = np.zeros((a, l))
    for k in (4, 8, 16, 32, 64):
        r = Image.fromarray((g.random((max(2, a * k // 256), max(2, l * k // 256))) * 255).astype('u1')).resize((l, a), Image.BICUBIC); s += np.array(r) / 255. * 4 / k ** .6
    return (s - s.min()) / (s.max() - s.min())


def texturas(pasta):
    g = np.random.default_rng(23); k = 4; im = np.zeros((512, 256, 3))
    for i, cor in enumerate(CORES):
        d0 = Image.new('L', (256 * k, LINHA * k), 150); d = ImageDraw.Draw(d0); luz = Image.new('L', d0.size, 0); e = ImageDraw.Draw(luz)
        for f in range(6):                                  # fiadas de pedra desencontradas
            y = 8 + f * 7; x = -int(g.integers(0, 20))
            while x < 256:
                w = int(g.integers(11, 24)); d.rectangle([x * k, y * k, (x + w) * k - 3, (y + 7) * k - 3], int(150 + g.normal() * 16)); x += w
                d.line([(x * k - 2, y * k), (x * k - 2, (y + 7) * k)], 92, 3)
            d.line([(0, (y + 7) * k - 2), (256 * k, (y + 7) * k - 2)], 88, 3)
        d.rectangle([0, 0, 256 * k, 8 * k], 176); d.line([(0, 8 * k), (256 * k, 8 * k)], 66, 6)      # beiral
        for x in range(0, 256, 8): d.line([(x * k, 1 * k), (x * k, 7 * k)], 116, 4)
        for j in range(8):                                  # arcos: um em cada tres com uma luz la dentro
            x = 16 + j * 32
            for q, c in ((8, 198), (6, 40)): d.pieslice([(x - q) * k, (24 - q) * k, (x + q) * k, (24 + q) * k], 180, 360, c); d.rectangle([(x - q) * k, 24 * k, (x + q) * k, 44 * k], c)
            d.rectangle([(x + 14) * k, 9 * k, (x + 18) * k, 47 * k], 178); d.line([((x + 18) * k, 9 * k), ((x + 18) * k, 47 * k)], 90, 5)
            if (j * 5 + i) % 3 == 0: e.pieslice([(x - 5) * k, 20 * k, (x + 5) * k, 30 * k], 180, 360, 255); e.rectangle([(x - 5) * k, 25 * k, (x + 5) * k, 43 * k], 235)
        v = np.array(d0.resize((256, LINHA), Image.LANCZOS)) / 150.; r = _ruido(g, LINHA, 256); q = np.array(luz.filter(ImageFilter.GaussianBlur(5)).resize((256, LINHA), Image.LANCZOS)) / 255.
        y = np.linspace(0, 1, LINHA)[:, None]; v = v * (.62 + .5 * r) * (1.06 - .22 * y)              # mais escura embaixo, manchada pela chuva
        im[i * LINHA:(i + 1) * LINHA] = v[..., None] * cor * (1 - .8 * q[..., None]) + q[..., None] * np.array([214, 158, 84])
    r = _ruido(g, 32, 256); im[480:] = (.5 + .65 * r)[..., None] * np.array([104, 94, 86])
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(os.path.join(pasta, 'mv_torre.bmp'))
    # o mural: titulo e dez linhas gravadas na pedra, com numeros romanos (os nomes de verdade estao na janela do jogo)
    l, a = 512, 256; d0 = Image.new('L', (l * 2, a * 2), 0); d = ImageDraw.Draw(d0); fonte = lambda t: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf', t)
    d.rectangle([14, 14, l * 2 - 14, a * 2 - 14], outline=255, width=5); d.rectangle([26, 26, l * 2 - 26, a * 2 - 26], outline=190, width=2)
    d.text((l, 70), 'A E T E R N U M', 255, fonte(62), 'mm'); d.line([(l - 330, 116), (l + 330, 116)], 220, 4)
    for i, n in enumerate(('I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X')):
        x, y = 60 + (i // 5) * 480, 156 + (i % 5) * 66; d.text((x + 46, y + 14), n, 235, fonte(34), 'mm'); d.line([(x + 100, y - 14), (x + 100, y + 42)], 190, 3); u = x + 122
        while u < x + 400:                                  # nomes gastos: riscos que lembram letras
            w = int(g.integers(34, 78)); d.line([(u, y + 12), (u + w, y + 12)], 130, 13); [d.line([(u + s, y + 3), (u + s, y + 22)], 0, 3) for s in range(8, w, 11)]; u += w + 16
    s = np.array(d0.resize((l, a), Image.LANCZOS)) / 255.; r = _ruido(g, a, l); luzes = np.roll(s, (1, 1), (0, 1)) * (1 - s)
    im = (.72 + .42 * r)[..., None] * np.array([158, 148, 128]) * (1 - .8 * s[..., None]) + luzes[..., None] * 46 + s[..., None] * np.array([84, 58, 20])   # letra funda, com resto de ouro velho
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(os.path.join(pasta, 'mv_mural.bmp'))


def volta(perfil, linha, lados, giros, y0=0.):
    """Gira um perfil [(raio, altura, v de 0 a 1 dentro da linha)]."""
    a = np.linspace(0, math.tau, lados + 1); o = Malha(); v = lambda t: (linha * LINHA + 1 + t * (LINHA - 2 if linha < 10 else 30)) / 512
    for p, q in zip(perfil, perfil[1:]):                    # aneis separados: quina viva entre um e outro
        g = [[[r * math.cos(t), y0 + h, r * math.sin(t)] for r, h, _ in (p, q)] for t in a]
        w = [[[giros * t / math.tau, v(u)] for _, _, u in (p, q)] for t in a]; m = malha_grade(g, w, TORRE)
        x = m.partes[0][0]; f = (np.cross(x[:, 1] - x[:, 0], x[:, 2] - x[:, 0])); c = x.mean(1); d = q[1] - p[1], p[0] - q[0]   # para fora, com o perfil de baixo para cima
        fora = np.stack([c[:, 0], np.zeros(len(c)), c[:, 2]], 1); fora = fora / (np.linalg.norm(fora, axis=1, keepdims=True) + 1e-9) * d[0]; fora[:, 1] = d[1]
        k = (f * fora).sum(1) > 0; u = m.partes[0][1]; x[k] = x[k][:, ::-1]; u[k] = u[k][:, ::-1]                  # aqui a altura fica no meio: o sinal e o contrario
        o.junta(x, u, TORRE, abs(d[1]) < abs(d[0]))
    return o


def torre(ilha, cristal, halo, anel, luz, ouro):
    o = Malha(); y = 0.; aros = []
    o.soma(ilha)
    for i in range(10):
        r = 285 * (1 - .072 * i); h = 118 - 4 * i; n = 20 if i < 5 else 16; g = 3 if i < 4 else 2
        if i: o.soma(volta([(0, -r * .30, 1), (r * .55, -r * .13, .5), (r * .97, 0, 0)], 10, n, 3, y))                      # rocha arrancada, por baixo
        o.soma(volta([(r, 0, 1), (r * .95, h * .76, .18), (r * 1.06, h * .80, .16), (r * 1.06, h * .94, 0), (r * .97, h, .1), (r * .4, h + 5, .3)], i, n, g, y))
        if i in (0, 3, 6):                                  # torreoes na beirada
            for k in range(5):
                t = math.tau * k / 5 + i; q = r * 1.0; z = r * .13
                o.soma(volta([(z * .5, h * .1, 1), (z, h * .45, .6), (z, h * 1.22, .2), (z * 1.35, h * 1.26, .1), (0, h * 1.9, 0)], i, 6, 1), (q * math.cos(t), y, q * math.sin(t)))
        if i in (2, 5, 8): aros.append((r * 1.32, y + h * .4))
        y += h + r * .12 + 8
    centro = (LUGAR[0], LUGAR[1] + 40, LUGAR[2])
    nucleo = Malha().soma(volta([(62, -10, 0), (34, y, 0)], 9, 8, 1))
    p, uv, _, _ = nucleo.partes[0]; u = uv.copy(); u[..., 0] = .76; u[..., 1] = .5             # so a parte fraca do brilho
    brilho = Malha().junta(p, u, luz)
    pecas = [Objeto(o, centro), Objeto(cristal, (centro[0], centro[1] + y + 30, centro[2]), ((0, 1, 0), 2), (10, 4, 0)), Objeto(halo, (centro[0], centro[1] + y + 105, centro[2]), None, (10, 4, 0)), Objeto(brilho, centro)]
    for k, (r, h) in enumerate(aros):
        t = .16 * (-1) ** k; pecas.append(Objeto(anel(r).vira([[math.cos(t), math.sin(t), 0], [-math.sin(t), math.cos(t), 0], [0, 0, 1]]), (centro[0], centro[1] + h, centro[2]), ((0, 1, 0), (-1) ** k)))
    return pecas


def mural():      # u vai ao contrario na laje: quem le esta do lado da praca
    """Laje de pedra virada para a cidade (x menor), com base e cimalha."""
    l, a, e = 270., 140., 24.; o = Malha()
    def caixa(x0, x1, y0, y1, z0, z1, uv):
        c = (np.array([x0, y0, z0]) + [x1, y1, z1]) / 2
        for i, j, k, f in ((2, 1, 0, x0), (2, 1, 0, x1), (0, 1, 2, z0), (0, 1, 2, z1), (0, 2, 1, y1), (0, 2, 1, y0)):
            lim = [(x0, x1), (y0, y1), (z0, z1)]; g = np.zeros((2, 2, 3)); w = np.zeros((2, 2, 2))
            for s in (0, 1):
                for t in (0, 1): g[s, t, i], g[s, t, j], g[s, t, k] = lim[i][s], lim[j][t], f; w[s, t] = (uv[0] + (uv[2] - uv[0]) * s, uv[3] + (uv[1] - uv[3]) * t)
            o.soma(malha_grade(g, w, MURAL, c))
    caixa(-e / 2, e / 2, 14, a, -l / 2, l / 2, (1, 0, 0, 1)); liso = (.03, .10, .06, .9)
    caixa(-e, e, 0, 16, -l / 2 - 16, l / 2 + 16, liso); caixa(-e * .85, e * .85, a, a + 13, -l / 2 - 10, l / 2 + 10, liso)
    for s in (-1, 1): caixa(-e * .8, e * .8, 0, a + 30, s * (l / 2 + 8) - 15, s * (l / 2 + 8) + 15, liso)
    return [Objeto(o, LUGAR_MURAL)]
