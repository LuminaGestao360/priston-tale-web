"""Navisko, o oasis mistico (multiverso.md): varais de lanternas, panos coloridos atravessados nas ruas e o cristal do jardim.

Tudo fica acima da cabeca ou no meio do canteiro: nao colide e nao muda o servidor. Uma pintura so (mv_na_pano.bmp) e poucas faces.
Cada peca tem o centro no meio dela, porque o jogo corta peca por peca pela distancia (ver neon._lotes).
"""
import math, os
import numpy as np
from PIL import Image
from modelo import DATA, Malha, Mat, Objeto, malha_grade, para_fora
from neon import _curva

CHAO = 783                                                  # altura do chao da cidade
TEX = 'field\\ricarten\\mv_na_pano.bmp'
LATERNA, PANO, CORDA = Mat(TEX, aceso=1.), Mat(TEX, dois=True, aceso=.45), Mat(TEX, dois=True, aceso=.25)
AMBAR, TURQUESA = 0, 1                                      # as cores das lampadas em s_Cidades (CidadeMagica.h)


def textura():
    """256x64: duas lanternas, tres panos e a corda, em colunas de 32 a 64 pontos."""
    a = np.zeros((64, 256, 3)); y = np.linspace(-1, 1, 64)[:, None]; g = np.random.default_rng(4)
    for i, c in enumerate(((255, 170, 66), (70, 216, 206))):
        x = (np.arange(32) % 11 < 2)[None]; a[:, i * 32:i * 32 + 32] = (np.array(c) * (1.05 - .4 * np.abs(y))[..., None] + 80 * np.exp(-(y / .4) ** 2)[..., None]) * (1 - .5 * x[..., None])
    v = np.arange(64)
    for i, (c, e) in enumerate((((146, 40, 56), (214, 164, 90)), ((34, 104, 114), (216, 192, 136)), ((90, 52, 120), (214, 164, 98)))):
        t = np.ones((64, 48, 3)) * c; h = np.arange(48); t[:, (h < 4) | (h > 43)] = e; t[v % 32 < 3] = np.array(c) * .6 + np.array(e) * .4; t[(v % 32 > 5) & (v % 32 < 7)] = np.array(c) * .75 + np.array(e) * .25
        t *= (.86 + .14 * np.sin(v / 64 * 6.28 * 3))[:, None, None] * (.94 + .12 * g.random((64, 48, 1))); a[:, 64 + i * 48:112 + i * 48] = t
    a[:, 208:] = np.array((92, 66, 40)) * (.7 + .5 * g.random((64, 48, 1)))
    Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(os.path.join(DATA, 'Field', 'Ricarten', 'mv_na_pano.bmp'))


def _peca(m, centro):
    c = np.round(np.array(centro, float)); return Objeto(Malha().soma(m, -c), tuple(c))


def lanterna(p, cor, t=8.):
    a = np.linspace(0, math.tau, 5); h = (t * 1.1, t * .75, -t * .75, -t * 1.2); r = (t * .3, t * .8, t * .8, t * .3)
    g = [[[p[0] + q * math.cos(u), p[1] + y, p[2] + q * math.sin(u)] for y, q in zip(h, r)] for u in a]
    o = malha_grade(g, [[[(cor * 32 + 1 + 30 * i / 4) / 256, .02 + .96 * j / 3] for j in range(4)] for i in range(5)], LATERNA)
    for q, uv, *_ in o.partes:                              # so o lado de fora: metade das faces
        v = para_fora(q, np.array(p)); q[v] = q[v][:, ::-1]; uv[v] = uv[v][:, ::-1]
    return o


def varal(a, b, alto, cai, n, s, luzes):
    """Corda entre dois postes finos, com lanternas ambar e uma turquesa a cada quatro."""
    a, b = np.array([a[0], CHAO + alto, a[1]], float), np.array([b[0], CHAO + alto, b[1]], float); c = _curva(a, b, cai, n + 1); o = Malha(); d = np.array([0, 1.2, 0])
    fio = lambda p, q, e: o.soma(malha_grade([[p - e, p + e], [q - e, q + e]], [[[.83, 0], [.83, 1]], [[.99, 0], [.99, 1]]], CORDA))
    for k in range(len(c) - 1):
        fio(c[k], c[k + 1], d)
        if k: cor = int((k + s) % 4 == 0); p = c[k] - (0, 10, 0); o.soma(lanterna(p, cor)); luzes.append((*p, cor))
    for p in (a, b):
        for e in ((2.6, 0, 0), (0, 0, 2.6)): fio(p - (0, alto, 0), p + (0, 4, 0), np.array(e))
    return _peca(o, (a + b) / 2)


def pano(a, b, larg, alto, cor, cai):
    """Tecido atravessado na rua, com a barriga do peso e a beirada ondulada."""
    a, b = np.array([a[0], CHAO + alto, a[1]], float), np.array([b[0], CHAO + alto, b[1]], float); c = _curva(a, b, cai, 10); t = (b - a) / np.linalg.norm(b - a); l = np.cross(t, (0, 1, 0)) * larg / 2
    g = [[q - l + (0, 3 * math.sin(i * 1.4), 0), q, q + l + (0, 3 * math.cos(i * 1.7), 0)] for i, q in enumerate(c)]; u = 65 + cor * 48
    return _peca(malha_grade(g, [[[(u + 23 * j) / 256, i / 2] for j in range(3)] for i in range(11)], PANO), (a + b) / 2)


def navisko(cristal, halo, anel, disco, luz, OURO):
    """Os dois modelos (as ruas e o jardim) e a luz de cada lampada, para NoiteNeonLuzes.h."""
    ruas, jardim, luzes = [], [], []
    for i, z in enumerate((-640, -1160)):
        for j, x in enumerate((22240, 21560, 21180, 22620, 23000)): ruas.append(varal((x, z), (x + (330 if x == 21560 else 300), z), 165, 28, 6, i + j, luzes))
    for i, x in enumerate((22760, 21320, 20900, 23120)): ruas.append(pano((x, -420), (x, -1240), 64, 290, i % 3, 44))
    for i, (x, z) in enumerate(((22500, -560), (21350, -560), (21350, -1250), (22500, -1250))):
        cor = 'fogo' if i % 2 else 'gelo'; ruas.append(Objeto(cristal(17, 70, cor).soma(halo(70, cor, 35)), (x, CHAO + 150, z), ((0, 1, 0), 3), (9, 6, i / 4))); luzes.append((x, CHAO + 150, z, 0 if i % 2 else 1))
    c = (21860, CHAO + 150, -1960)                          # o coracao do oasis, no meio do jardim
    jardim += [Objeto(cristal(46, 190, 'gelo').soma(anel(92, 7, 9, OURO, 32, 8), (0, 95, 0)), c, ((0, 1, 0), 2), (12, 7, 0)), Objeto(halo(130, 'gelo', 95), c, None, (12, 7, 0))]
    luzes.append((c[0], c[1] + 60, c[2], 1))
    for i, z in enumerate((-1480, -2280, -2700)): jardim.append(varal((21450, z), (22350, z), 215, 50, 11, i, luzes))
    for i, x in enumerate((21480, 22280)): jardim.append(varal((x, -1560), (x, -2240), 190, 40, 8, i, luzes))
    for i, z in enumerate((-1390, -2480)): jardim.append(pano((21420, z), (22420, z), 60, 300, (i * 2) % 3, 46))
    return ruas, jardim, luzes
