"""Vida na praca de Ricarten: flores nos canteiros, varais de lanternas e bandeirinhas entre os postes, borboletas, passaros
e petalas ao vento. Vai junto do circulo de runas da praca (mv_runas_l.smd), entao nao pede programa novo. Tudo usa uma pintura so
(mv_vida.tga) e poucas pecas, para nao pesar no celular. Chamado por multiverso.py.
"""
import math, os
import numpy as np
from PIL import Image, ImageDraw
from modelo import DATA, Malha, Mapa, Mat, Objeto

TEX = 'field\\ricarten\\mv_vida.tga'
FOLHA = Mat(TEX, recorte=True, dois=True, aceso=.25)        # flores, borboletas, petalas
LUZ = Mat(TEX, recorte=True, dois=True, aceso=1.)           # lanternas acesas
CENTRO = (2532, 224, -17900)


def textura():
    """Pintura 256x256 em quadros de 64: linhas 0 e 1 = 8 moitas de flor, linha 2 = 4 borboletas, linha 3 = lanternas, bandeirinhas e petala."""
    k = 4; g = np.random.default_rng(11); im = Image.new('RGBA', (256 * k, 256 * k), (60, 90, 30, 0)); d = ImageDraw.Draw(im); q = 64 * k
    flores = [((226, 92, 118), (240, 204, 100)), ((240, 232, 222), (232, 180, 70)), ((158, 116, 214), (240, 220, 140)), ((234, 164, 62), (130, 60, 30)),
              ((104, 144, 220), (240, 236, 210)), ((224, 128, 184), (240, 226, 170)), ((204, 62, 54), (60, 30, 30)), ((236, 208, 92), (170, 106, 36))]
    for i, (c, m) in enumerate(flores):
        ox, oy = i % 4 * q, i // 4 * q
        for _ in range(34):                                 # folhas
            x = ox + q * (.5 + (g.random() - .5) * .5); a = -math.pi / 2 + (g.random() - .5) * 1.7; t = q * (.28 + .36 * g.random()); w = q * .022
            b = np.array([46, 84, 26]) + g.random() * np.array([56, 74, 26]); y = oy + q * .985
            d.polygon([(x - w, y), (x + w, y), (x + t * math.cos(a) * .7, y + t * math.sin(a))], (*b.astype(int), 255))
        for j in range(13):                                 # flores
            l = j // 5; x = ox + q * (.5 + ((j % 5) / 4 - .5) * (.62 + .08 * l) + (g.random() - .5) * .1); y = oy + q * (.13 + .19 * l + .1 * abs(j % 5 - 2) / 2 + g.random() * .08); r = q * (.05 + .024 * g.random())
            d.line([(x, y), ((x * 2 + ox + q / 2) / 3, oy + q * .95)], (70, 118, 38, 255), int(k * 1.6))
            v = .82 + .18 * g.random(); a0 = g.random() * 6
            for s, e in ((1., .74), (.8, 1.)):
                cc = tuple(int(u * v * e) for u in c)
                for b in range(5): a = a0 + b * 2 * math.pi / 5; px, py, pr = x + r * .72 * math.cos(a), y + r * .72 * math.sin(a), r * .62 * s; d.ellipse([px - pr, py - pr, px + pr, py + pr], (*cc, 255))
            d.ellipse([x - r * .34, y - r * .34, x + r * .34, y + r * .34], (*m, 255))
    for i, (c, m) in enumerate([((255, 150, 30), (90, 30, 10)), ((70, 170, 255), (16, 30, 90)), ((250, 240, 120), (120, 90, 20)), ((236, 120, 255), (80, 20, 110))]):
        ox, oy = i * q, 2 * q                               # uma asa: a raiz fica na esquerda
        for cx, cy, rx, ry in ((.44, .32, .42, .28), (.36, .7, .32, .24)):
            for s, cor in ((1, m), (.8, c), (.36, tuple((np.array(c) + 255) // 2))): d.ellipse([ox + q * (cx - rx * s), oy + q * (cy - ry * s), ox + q * (cx + rx * s), oy + q * (cy + ry * s)], (*cor, 255))
        d.rectangle([ox, oy + q * .2, ox + q * .06, oy + q * .82], (40, 26, 20, 255))
    y0 = 3 * q
    for i, (c, e) in enumerate([((255, 226, 130), (232, 120, 30)), ((190, 240, 255), (50, 130, 225))]):       # lanternas de papel
        x0 = i * q // 2; y, x = np.mgrid[:q // 2, :q // 2] / (q / 2); f = np.clip(1 - np.abs(y - .5) * 1.7, 0, 1)[..., None] ** .8
        a = np.array(e) * (1 - f) + np.array(c) * f; a *= (.84 + .16 * np.abs(np.sin(x * math.pi * 3)))[..., None]; a[(y < .1) | (y > .9)] = (96, 58, 26)
        im.paste(Image.fromarray(a.astype('u1')), (x0, y0))
    for i, c in enumerate([(224, 62, 70), (250, 190, 60), (60, 170, 170), (150, 90, 220)]):                    # bandeirinhas
        x, w = q + i * q // 2, q // 2; d.polygon([(x + 2, y0), (x + w - 2, y0), (x + w / 2, y0 + w)], (*c, 255)); d.rectangle([x + 2, y0, x + w - 2, y0 + w * .1], (255, 244, 220, 255))
    d.rectangle([0, y0 + q // 2, q // 2 - 1, y0 + q - 1], (52, 40, 32, 255))                                   # fio
    x, w = q // 2, q // 2; d.ellipse([x + w * .1, y0 + w * 1.25, x + w * .9, y0 + w * 1.75], (255, 178, 208, 255)); d.ellipse([x + w * .1, y0 + w * 1.38, x + w * .5, y0 + w * 1.62], (255, 226, 236, 255))
    x = q; d.polygon([(x, y0 + w * 1.3), (x + w, y0 + w * 1.05), (x + w * .55, y0 + w * 1.6), (x, y0 + w * 1.7)], (238, 242, 248, 255))      # asa de passaro
    im.resize((256, 256), Image.LANCZOS).save(os.path.join(DATA, 'Field', 'Ricarten', 'mv_vida.tga'))


def quad(a, b, c, d, u, mat):
    """Quatro cantos (em volta) e o quadro u = (x0, y0, x1, y1) da pintura, em pontos."""
    p = np.array([a, b, c, d], float); x0, y0, x1, y1 = (np.array(u, float) + (.5, .5, -.5, -.5)) / 256; t = np.array([[x0, y0], [x1, y0], [x1, y1], [x0, y1]])
    return Malha().junta(p[[[0, 1, 2], [0, 2, 3]]], t[[[0, 1, 2], [0, 2, 3]]], mat, False)


def flores(m, x0, z0, x1, z1, cada=1500., semente=5):
    """Moitas sorteadas na grama dos canteiros, longe da beirada e de tudo o que esteja em cima."""
    g = np.random.default_rng(semente); o = Malha(); P = m.p; c = P.mean(1); perto = (c[:, 0] > x0 - 300) & (c[:, 0] < x1 + 300) & (c[:, 2] > z0 - 300) & (c[:, 2] < z1 + 300)
    grama = np.array([bool(t[0]) and t[0].lower().endswith('fg_1_04.bmp') for t in m.mat])[m.m]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); a = np.linalg.norm(n, axis=1); plano = np.abs(n[:, 1]) > .8 * a
    def alturas(T, x, z):
        A, B, C = T[:, 0], T[:, 1], T[:, 2]; d = (B[:, 2] - C[:, 2]) * (A[:, 0] - C[:, 0]) + (C[:, 0] - B[:, 0]) * (A[:, 2] - C[:, 2]); d = np.where(np.abs(d) < 1, np.inf, d)
        u = ((B[:, 2] - C[:, 2]) * (x - C[:, 0]) + (C[:, 0] - B[:, 0]) * (z - C[:, 2])) / d; v = ((C[:, 2] - A[:, 2]) * (x - C[:, 0]) + (A[:, 0] - C[:, 0]) * (z - C[:, 2])) / d
        k = (u >= 0) & (v >= 0) & (u + v <= 1) & np.isfinite(d); return (u * A[:, 1] + v * B[:, 1] + (1 - u - v) * C[:, 1])[k]
    T = P[perto]; G = P[perto & grama & plano]; feitas = []
    for f in np.where(perto & grama & plano & (c[:, 0] > x0) & (c[:, 0] < x1) & (c[:, 2] > z0) & (c[:, 2] < z1))[0]:
        for _ in range(g.poisson(a[f] / 2 / cada * 1.6)):
            r = g.random(2); r = 1 - r if r.sum() > 1 else r; x, y, z = P[f, 0] + r[0] * (P[f, 1] - P[f, 0]) + r[1] * (P[f, 2] - P[f, 0])
            if any(math.hypot(x - i, z - j) < 25 for i, j in feitas): continue
            if not all(len(alturas(G, x + i, z + j)) for i, j in ((10, 0), (-10, 0), (0, 10), (0, -10))): continue
            h = alturas(T, x, z)
            if ((h > y + 4) & (h < y + 130)).any(): continue
            feitas.append((x, z)); w, t, i, w0 = 11 + 4 * g.random(), 17 + 8 * g.random(), int(g.integers(8)), g.random() * math.pi
            for b in (w0, w0 + math.pi / 2):
                s, k = w * math.sin(b), w * math.cos(b); q = (i % 4 * 64, i // 4 * 64, i % 4 * 64 + 64, i // 4 * 64 + 64)
                o.soma(quad((x - k, y + t, z - s), (x + k, y + t, z + s), (x + k, y - 1, z + s), (x - k, y - 1, z - s), q, FOLHA))
    return o


def varal(a, b, cai, semente, halo):
    """Fio entre dois postes, com lanternas de papel e bandeirinhas alternadas."""
    a, b = np.array(a, float), np.array(b, float); n = max(6, int(round(np.linalg.norm(b - a) / 26))); o = Malha(); l = (b - a) / np.linalg.norm(b - a); lado = np.array([-l[2], 0, l[0]])
    p = np.array([a + (b - a) * t - [0, cai * 4 * t * (1 - t), 0] for t in np.linspace(0, 1, n + 1)])
    for i in range(n):
        u, v = p[i], p[i + 1]; o.soma(quad(u, v, v - [0, 1.1, 0], u - [0, 1.1, 0], (4, 228, 28, 252), FOLHA))
        if i % 4 == 1:
            c = v - [0, 9, 0]; r = 6.; k = (i // 4 + semente) % 2; A = [c + r * (math.cos(w) * l + math.sin(w) * lado) for w in np.arange(4) * math.pi / 2 + .4]
            for j in range(4):
                e, f = A[j], A[(j + 1) % 4]; o.soma(quad(e + [0, 7, 0], f + [0, 7, 0], f - [0, 7, 0], e - [0, 7, 0], (k * 32, 192, k * 32 + 32, 224), LUZ))
            o.soma(halo(17, 'fogo' if k == 0 else 'gelo'), c)
        elif i % 4 != 0 or i == 0:
            m = (u + v) / 2; k = (i + semente) % 4; w = l * 7.5
            o.soma(quad(m - w, m + w, m + w - [0, 15, 0] + lado * 2, m - w - [0, 15, 0] + lado * 2, (64 + k * 32, 192, 96 + k * 32, 224), FOLHA))
    return o


def borboleta(k, t, onde, giro):
    """Duas asas abertas em V."""
    o = Malha(); q = (k * 64, 128, k * 64 + 64, 192)
    for s in (-1, 1): o.soma(quad((0, 0, -t), (s * t * .85, t * .62, -t), (s * t * .85, t * .62, t), (0, 0, t), (q[0], q[1], q[2], q[3]), FOLHA))
    return o.move(onde, 1., giro)


def praca(halo):
    """Tudo num modelo so. Os canteiros sao os da praca de baixo e os da escadaria do castelo."""
    m = Mapa('Ricarten/village-2.smd'); c = np.array(CENTRO, float); g = np.random.default_rng(3); fixo = Malha()
    for r in (flores(m, 1880, -18440, 3400, -17000), flores(m, 2290, -19070, 2910, -18600, 1100., 6)): fixo.soma(r, -c)
    for i, (a, b, cai) in enumerate((((2393, 352, -18162), (2815, 352, -18162), 34), ((2457, 446, -18566), (2751, 446, -18566), 26),
                                     ((3606, 297, -18402), (3606, 297, -18142), 22), ((3606, 297, -17595), (3606, 297, -17345), 22))): fixo.soma(varal(a, b, cai, i, halo), -c)
    r = [Objeto(fixo, CENTRO)]
    for i, (x, y, z, raio, v) in enumerate(((2160, 330, -18330, 60, 5), (2440, 285, -18235, 55, -4), (2130, 262, -17560, 80, 4), (2420, 262, -17760, 70, -5), (2830, 375, -18400, 60, 4), (2380, 382, -18760, 50, -5), (2820, 382, -18760, 50, 5))):
        o = Malha()
        for j in range(2): w = 180 * j + 40 * i; o.soma(borboleta((i + j * 2) % 4, 6.5, (0, 0, 0), 0 if v > 0 else 180).move((raio * (1 - .3 * j), 14 * j, 0)), giro=w)
        r.append(Objeto(o, (x, y, z), ((0, 1, 0), v), (9, 6, i * .27)))
    for i in range(2):                                      # petalas carregadas pelo vento
        o = Malha()
        for _ in range(26):
            a, d, h, s = g.random() * 6.3, 60 + 380 * math.sqrt(g.random()), g.random() * 150, 3.4; e, f = g.normal(size=(2, 3)); e /= np.linalg.norm(e); f -= e * (e @ f); f /= np.linalg.norm(f)
            p = np.array([d * math.cos(a), h, d * math.sin(a)]); o.soma(quad(p - e * s - f * s, p + e * s - f * s, p + e * s + f * s, p - e * s + f * s, (32, 224, 64, 256), FOLHA))
        r.append(Objeto(o, (2560, 270, -17960), ((0, 1, 0), 1 + i), (26, 2 + i, i * .5)))
    o = Malha()
    for i, (x, z) in enumerate(((0, 0), (-34, 26), (-36, -28), (-70, 52), (-74, -50))):                         # bando de passaros
        for s in (-1, 1): o.soma(quad((8, 0, 0), (-1, 7, s * 24), (-7, 7, s * 24), (-7, 0, 0), (64, 226, 96, 246), FOLHA), (x, (i % 3) * 5, z))
    r.append(Objeto(o.move(giro=90).move((620, 0, 0)), (2560, 640, -17900), ((0, 1, 0), 1), (20, 2, 0)))
    return r
