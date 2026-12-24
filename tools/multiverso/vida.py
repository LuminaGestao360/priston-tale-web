"""Vida em Ricarten e Pillai: flores e capim nos canteiros, varais de lanternas e bandeirinhas entre os postes, borboletas, passaros,
petalas e folhas ao vento. Vai dentro de modelos que o jogo ja carrega (circulos de runas, fonte e portais mv_*), entao nao pede programa
novo. Tudo usa uma pintura so (mv_vida.tga) e poucas pecas, para nao pesar no celular. Chamado por multiverso.py.
O dono pediu para nao ficar com cara artificial: cores queimadas, flores miudas em grupos da mesma especie, tamanhos variados.
"""
import math, os
import numpy as np
from PIL import Image, ImageDraw
from modelo import DATA, Malha, Mapa, Mat, Objeto

TEX = 'field\\ricarten\\mv_vida.tga'
FOLHA = Mat(TEX, recorte=True, dois=True, aceso=.35)        # flores, borboletas, petalas
LUZ = Mat(TEX, recorte=True, dois=True, aceso=1.)           # lanternas acesas


def textura():
    """Pintura 256x256 em quadros de 64: linhas 0 e 1 = 6 flores e 2 capins, linha 2 = 4 borboletas, linha 3 = lanternas, bandeirinhas, petala e folha."""
    k = 4; g = np.random.default_rng(11); im = Image.new('RGBA', (256 * k, 256 * k), (58, 78, 34, 0)); d = ImageDraw.Draw(im); q = 64 * k
    # petala, miolo, quantas, tamanho, altura do talo (0 = espalhada, 1 = so em cima), petalas
    especies = [((196, 84, 96), (206, 172, 92), 9, .040, .7, 5), ((222, 216, 200), (204, 160, 66), 13, .036, .6, 7), ((132, 104, 172), (190, 170, 110), 16, .028, .5, 5), ((206, 150, 74), (112, 66, 36), 10, .038, .7, 6),
                None, ((122, 138, 186), (214, 206, 170), 14, .030, .5, 5), ((210, 186, 96), (150, 108, 44), 14, .032, .7, 5), None]
    for i, e in enumerate(especies):
        ox, oy = i % 4 * q, i // 4 * q; n = 46 if e else 74
        for j in range(n):                                  # folhas finas e curvas
            f = j / n; x = ox + q * (.5 + g.normal() * (.13 if e else .17)); x = min(max(x, ox + q * .14), ox + q * .86); a = -math.pi / 2 + (x - ox - q / 2) / q * 1.6 + g.normal() * .22; t = q * (.2 + (.34 if e else .62) * g.random()); w = q * (.009 + .008 * g.random())
            c = np.array([44, 66, 26]) * (1 - f) + np.array([112, 122, 58] if i != 7 else [150, 132, 72]) * f; c = tuple(int(v) for v in c * (.85 + .3 * g.random())); y = oy + q * .985; p = [(x, y)]
            for u in (.35, .7, 1.): p.append((x + t * u * math.cos(a + (a + math.pi / 2) * u * .7), y + t * u * math.sin(a + (a + math.pi / 2) * u * .7)))
            p = [(min(max(u, ox + 5), ox + q - 5), max(v, oy + 5)) for u, v in p]; d.polygon([(p[0][0] - w, y), *[(u - w * h, v) for (u, v), h in zip(p[1:], (.9, .6, .1))], *[(u + w * h, v) for (u, v), h in zip(p[:0:-1], (.1, .6, .9))], (p[0][0] + w, y)], (*c, 255))
        if not e: continue
        c, m, n, tam, alto, pet = e
        for j in range(n):
            x = ox + q * min(max(.5 + g.normal() * .2, .12), .88); y = oy + q * (.12 + (1 - alto * .5) * .6 * g.random() + .5 * abs(x - ox - q / 2) / q); r = q * tam * 1.45 * (.8 + .5 * g.random())
            d.line([(x, y), ((x + ox + q / 2) / 2 + q * .02 * g.normal(), (y + oy + q) / 2), (ox + q * .5 + (x - ox - q / 2) * .3, oy + q * .97)], (72, 96, 42, 255), int(k * 1.1))
            v = .78 + .3 * g.random(); a0 = g.random() * 6; achata = .55 + .4 * g.random()
            for s_, e_ in ((1., .7), (.74, 1.)):
                cc = tuple(int(min(255, u * v * e_ + 8 * g.normal())) for u in c)
                for b in range(pet): a = a0 + b * 2 * math.pi / pet; px, py, pr = x + r * .8 * math.cos(a), y + r * .8 * achata * math.sin(a), r * .56 * s_; d.ellipse([px - pr, py - pr * achata, px + pr, py + pr * achata], (*cc, 255))
            d.ellipse([x - r * .3, y - r * .3 * achata, x + r * .3, y + r * .3 * achata], (*m, 255))
    for i, (c, m) in enumerate([((198, 116, 48), (52, 28, 18)), ((92, 124, 168), (30, 34, 52)), ((214, 204, 150), (92, 80, 52)), ((222, 218, 206), (70, 62, 58))]):
        ox, oy = i * q, 2 * q                               # uma asa: a raiz fica na esquerda
        for asa in ([(0, .4), (.2, .16), (.62, .03), (.93, .06), (.95, .26), (.74, .46), (.3, .54)], [(0, .44), (.34, .5), (.7, .54), (.74, .74), (.52, .93), (.26, .86), (.05, .62)]):
            z = np.array(asa); o = z.mean(0)
            for e_, cor in ((1, m), (.84, c), (.45, tuple(int(v) for v in np.array(c) * .8 + 50))): d.polygon([(ox + q * u, oy + q * v) for u, v in o + (z - o) * e_], (*cor, 255))
            for u, v in asa[2:6]: d.line([(ox + q * .03, oy + q * .45), (ox + q * (u * .92), oy + q * v)], (*m, 255), k)
        d.rectangle([ox, oy + q * .26, ox + q * .05, oy + q * .7], (40, 30, 24, 255))
    y0 = 3 * q; w = q // 2; y, x = np.mgrid[:w, :w] / w; pano = (nd_ruido(g, w) * 9)[..., None]
    for i, (c, e) in enumerate([((250, 214, 138), (190, 104, 44)), ((240, 222, 178), (168, 120, 72))]):       # lanternas de papel, as duas de luz quente
        f = np.clip(1 - np.abs(y - .55) * 1.6, 0, 1)[..., None] ** .8; a = np.array(e) * (1 - f) + np.array(c) * f; a = a * (.86 + .14 * np.abs(np.sin(x * math.pi * 4)))[..., None] + pano; a[(y < .1) | (y > .9)] = (74, 50, 32)
        im.paste(Image.fromarray(np.clip(a, 0, 255).astype('u1')), (i * w, y0))
    for i, c in enumerate([(148, 62, 52), (184, 142, 76), (74, 110, 104), (196, 184, 156)]):                  # bandeirinhas de pano desbotado
        a = np.array(c) * (.82 + .22 * (1 - y) + .07 * np.sin(x * 9 + y * 3))[..., None] + pano; al = np.zeros((w, w, 1)); dentro = np.abs(x - .5) < .46 * (1 - y) + .03 * np.sin(y * 9); al[dentro] = 255; a[y < .09] = (92, 74, 54)
        im.paste(Image.fromarray(np.concatenate([np.clip(a, 0, 255), al], 2).astype('u1'), 'RGBA'), (q + i * w, y0))
    d.rectangle([0, y0 + w, w - 1, y0 + q - 1], (58, 48, 38, 255))                                             # fio
    x = w; d.ellipse([x + w * .15, y0 + w * 1.28, x + w * .85, y0 + w * 1.72], (214, 172, 178, 255)); d.ellipse([x + w * .15, y0 + w * 1.4, x + w * .5, y0 + w * 1.6], (228, 204, 204, 255))
    x = q; d.polygon([(x, y0 + w * 1.3), (x + w, y0 + w * 1.05), (x + w * .55, y0 + w * 1.6), (x, y0 + w * 1.7)], (206, 206, 204, 255))      # asa de passaro
    x = q + w; c = x + w / 2; d.pieslice([x + w * .06, y0 + w * 1.06, x + w * .94, y0 + w * 1.94], 200, 340, (190, 142, 44, 255)); d.line([(c, y0 + w * 1.5), (c, y0 + w * 1.95)], (140, 104, 44, 255), k)      # folha de ginkgo
    im.resize((256, 256), Image.LANCZOS).save(os.path.join(DATA, 'Field', 'Ricarten', 'mv_vida.tga'))


def nd_ruido(g, n):
    a = np.array(Image.fromarray((g.random((n // 8, n // 8)) * 255).astype('u1')).resize((n, n), Image.BICUBIC), float); return (a - a.mean()) / a.std()


def quad(a, b, c, d, u, mat):
    """Quatro cantos (em volta) e o quadro u = (x0, y0, x1, y1) da pintura, em pontos."""
    p = np.array([a, b, c, d], float); x0, y0, x1, y1 = (np.array(u, float) + (.5, .5, -.5, -.5)) / 256; t = np.array([[x0, y0], [x1, y0], [x1, y1], [x0, y1]])
    return Malha().junta(p[[[0, 1, 2], [0, 2, 3]]], t[[[0, 1, 2], [0, 2, 3]]], mat, False)


def flores(m, x0, z0, x1, z1, cada=3000., semente=5, gramas=('fg_1_04.bmp',), perto_de=None, especies=(0, 1, 2, 3, 5, 6), alt=1.):
    """Moitas sorteadas na grama, longe da beirada e de tudo o que esteja em cima. Cada canto tem uma ou duas especies, e metade e so capim.
    perto_de = (pintura, distancia): so perto desse chao. Devolve a malha e os lugares."""
    g = np.random.default_rng(semente); o = Malha(); P = m.p; c = P.mean(1); perto = (c[:, 0] > x0 - 300) & (c[:, 0] < x1 + 300) & (c[:, 2] > z0 - 300) & (c[:, 2] < z1 + 300)
    nome = [(t[0] or '').lower().replace('/', '\\').split('\\')[-1] for t in m.mat]
    grama = np.array([n in gramas for n in nome])[m.m]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); a = np.linalg.norm(n, axis=1); plano = np.abs(n[:, 1]) > .8 * a
    def alturas(T, x, z):
        T = T[(T[:, :, 0].min(1) <= x) & (T[:, :, 0].max(1) >= x) & (T[:, :, 2].min(1) <= z) & (T[:, :, 2].max(1) >= z)]
        A, B, C = T[:, 0], T[:, 1], T[:, 2]; d = (B[:, 2] - C[:, 2]) * (A[:, 0] - C[:, 0]) + (C[:, 0] - B[:, 0]) * (A[:, 2] - C[:, 2]); d = np.where(np.abs(d) < 1, np.inf, d)
        u = ((B[:, 2] - C[:, 2]) * (x - C[:, 0]) + (C[:, 0] - B[:, 0]) * (z - C[:, 2])) / d; v = ((C[:, 2] - A[:, 2]) * (x - C[:, 0]) + (A[:, 0] - C[:, 0]) * (z - C[:, 2])) / d
        k = (u >= 0) & (v >= 0) & (u + v <= 1) & np.isfinite(d); return (u * A[:, 1] + v * B[:, 1] + (1 - u - v) * C[:, 1])[k]
    T = P[perto]; G = P[perto & grama & plano]; feitas = []; canto = {}
    trilha = P[perto & np.array([n == perto_de[0] for n in nome])[m.m]] if perto_de else None
    for f in np.where(perto & grama & plano)[0]:
        for _ in range(g.poisson(a[f] / 2 / cada)):
            r = g.random(2); r = 1 - r if r.sum() > 1 else r; x, y, z = P[f, 0] + r[0] * (P[f, 1] - P[f, 0]) + r[1] * (P[f, 2] - P[f, 0])
            if not (x0 < x < x1 and z0 < z < z1): continue
            if trilha is not None and not any(len(alturas(trilha, x + perto_de[1] * math.cos(w), z + perto_de[1] * math.sin(w))) for w in np.arange(8) * math.pi / 4): continue
            for j in range(1 + int(g.poisson(1.3))):        # um grupinho em volta do ponto
                xx, zz = (x, z) if j == 0 else (x, z) + g.normal(size=2) * 20
                if any(math.hypot(xx - i, zz - l) < 13 for i, _, l in feitas): continue
                if not all(len(alturas(G, xx + i, zz + l)) for i, l in ((9, 0), (-9, 0), (0, 9), (0, -9))): continue
                h = alturas(G, xx, zz)
                if not len(h): continue
                y = h.max(); h = alturas(T, xx, zz)
                if ((h > y + 3) & (h < y + 130)).any(): continue
                feitas.append((xx, y, zz)); e = canto.setdefault((int(xx // 170), int(zz // 170)), g.choice(especies, 2)); i = int(g.choice((4, 7))) if g.random() < .34 else int(e[int(g.random() < .25)])
                t = (16 + 10 * g.random()) * alt; w, w0 = t * (.42 + .16 * g.random()), g.random() * math.pi
                for b in (w0, w0 + math.pi / 2 + g.normal() * .2):
                    s, k = w * math.sin(b), w * math.cos(b); q = (i % 4 * 64, i // 4 * 64, i % 4 * 64 + 64, i // 4 * 64 + 64); i_ = g.normal(size=2) * t * .08
                    o.soma(quad((xx - k + i_[0], y + t, zz - s + i_[1]), (xx + k + i_[0], y + t, zz + s + i_[1]), (xx + k, y - 2, zz + s), (xx - k, y - 2, zz - s), q, FOLHA))
    return o, feitas


def varal(a, b, cai, semente, halo):
    """Fio entre dois postes, com lanternas de papel e bandeirinhas alternadas."""
    a, b = np.array(a, float), np.array(b, float); n = max(6, int(round(np.linalg.norm(b - a) / 26))); o = Malha(); l = (b - a) / np.linalg.norm(b - a); lado = np.array([-l[2], 0, l[0]])
    p = np.array([a + (b - a) * t - [0, cai * 4 * t * (1 - t), 0] for t in np.linspace(0, 1, n + 1)])
    for i in range(n):
        u, v = p[i], p[i + 1]; o.soma(quad(u, v, v - [0, 1.1, 0], u - [0, 1.1, 0], (4, 228, 28, 252), FOLHA))
        if i % 4 == 1:
            c = v - [0, 9, 0]; r = 5.; k = (i // 4 + semente) % 2; A = [c + r * (math.cos(w) * l + math.sin(w) * lado) for w in np.arange(4) * math.pi / 2 + .4]
            for j in range(4):
                e, f = A[j], A[(j + 1) % 4]; o.soma(quad(e + [0, 7, 0], f + [0, 7, 0], f - [0, 7, 0], e - [0, 7, 0], (k * 32, 192, k * 32 + 32, 224), LUZ))
            o.soma(halo(15, 'fogo'), c)
        elif i % 4 != 0 or i == 0:
            m = (u + v) / 2; k = (i + semente) % 4; w = l * 6.
            o.soma(quad(m - w, m + w, m + w - [0, 13, 0] + lado * 3, m - w - [0, 13, 0] + lado * 1, (64 + k * 32, 192, 96 + k * 32, 224), FOLHA))
    return o


def borboleta(k, t, onde, giro):
    """Duas asas abertas em V."""
    o = Malha(); q = (k * 64, 128, k * 64 + 64, 192)
    for s in (-1, 1): o.soma(quad((0, 0, -t), (s * t * .85, t * .62, -t), (s * t * .85, t * .62, t), (0, 0, t), (q[0], q[1], q[2], q[3]), FOLHA))
    return o.move(onde, 1., giro)


def bichos(feitas, quantos, semente):
    """Borboletas aos pares, dando voltas em cima das flores."""
    g = np.random.default_rng(semente); f = np.array(feitas); p = [f[g.integers(len(f))]]; r = []
    while len(p) < quantos: d = np.min([np.hypot(*(f - i)[:, [0, 2]].T) for i in p], 0); p.append(f[g.choice(np.argsort(-d)[:max(1, len(f) // 6)])])      # longe umas das outras
    for i, c in enumerate(p):
        o = Malha(); raio = 28 + 34 * g.random(); v = int(g.integers(3, 6)) * (1 if i % 2 else -1)
        for j in range(2): o.soma(borboleta((i + j * 2) % 4, 3.6 + .9 * g.random(), (0, 0, 0), 0 if v > 0 else 180).move((raio * (1 - .4 * j), 11 * j, 0)), giro=170 * j + 40 * i)
        r.append(Objeto(o, (c[0], c[1] + 34, c[2]), ((0, 1, 0), v), (8, 6, i * .27)))
    return r


def vento(onde, raio, alto, quantas, semente, folha=False, voltas=1):
    """Petalas (ou folhas de ginkgo) carregadas pelo vento."""
    g = np.random.default_rng(semente); o = Malha()
    for _ in range(quantas):
        a, d, h, s = g.random() * 6.3, raio * math.sqrt(.03 + g.random()), g.random() * alto, (3.4 if folha else 2.) * (.8 + .5 * g.random()); e, f = g.normal(size=(2, 3)); e /= np.linalg.norm(e); f -= e * (e @ f); f /= np.linalg.norm(f)
        p = np.array([d * math.cos(a), h, d * math.sin(a)]); o.soma(quad(p - e * s - f * s, p + e * s - f * s, p + e * s + f * s, p - e * s + f * s, (96, 224, 128, 256) if folha else (32, 224, 64, 256), FOLHA))
    return Objeto(o, onde, ((0, 1, 0), voltas), (24, 2, semente * .37 % 1))


def passaros(onde, raio):
    o = Malha()
    for i, (x, z) in enumerate(((0, 0), (-31, 22), (-40, -30), (-78, 47), (-69, -58))):
        for s in (-1, 1): o.soma(quad((8, 0, 0), (-1, 6, s * 22), (-7, 6, s * 22), (-7, 0, 0), (64, 226, 96, 246), FOLHA), (x, i * 7 % 13, z))
    return Objeto(o.move(giro=90).move((raio, 0, 0)), onde, ((0, 1, 0), 1), (20, 2, 0))


def _monta(centro, partes):
    c = np.array(centro, float); fixo = Malha()
    for p in partes: fixo.soma(p, -c)
    return Objeto(fixo, centro)


PETALA = [(2560, 262, -17960), (-305, 240, -17413)]


def ricarten(halo):
    """O que entra em cada modelo de Ricarten: leste (praca de chegada e castelo), oeste, fonte e altar."""
    m = Mapa('Ricarten/village-2.smd'); v = lambda x, z, x2, z2, y, cai, i: varal((x, y, z), (x2, y, z2), cai, i, halo)
    a, fa = flores(m, 1200, -18440, 3420, -17000, 1300.); b, fb = flores(m, 1200, -19400, 3500, -18440, 1100., 6)
    w, fw = flores(m, -1750, -18760, 1200, -16100, 1700., 7); n, fn = flores(m, 1700, -17000, 3300, -14900, 2000., 8); s, fs = flores(m, -300, -21600, 1200, -18760, 2000., 9)
    leste = [_monta((2532, 224, -17900), [a, b, v(2393, -18162, 2815, -18162, 352, 34, 0), v(2457, -18566, 2751, -18566, 446, 26, 1), v(1637, -19080, 1898, -19080, 343, 22, 2)]),
             *bichos(fa + fb, 6, 3), vento(PETALA[0], 420, 130, 22, 1), passaros((2560, 640, -17900), 620)]
    oeste = [_monta((-305, 208, -17413), [w, v(-477, -16936, -477, -17346, 321, 32, 3)]), *bichos(fw, 5, 4), vento(PETALA[1], 420, 130, 20, 2)]
    fonte = [_monta((2468, 225, -16664), [n, v(2290, -15697, 2548, -15697, 272, 20, 4)]), *bichos(fn, 4, 5)]
    altar = [_monta((734, 590, -20760), [s]), *bichos(fs, 3, 6)]
    return leste, oeste, fonte, altar


def pillai():
    """Pillai: flores do campo na beira das trilhas e folhas de ginkgo caindo. Sul (z < 75000) e resto."""
    m = Mapa('forever-fall/pilai.smd'); k = dict(gramas=('la_1_02.bmp', 'la_1_04.bmp', 'la_1_05.bmp', 'la_1_03.bmp', 'mo_g_043.bmp', 'li003.bmp'), perto_de=('ma_1_01.bmp', 105), especies=(1, 3, 6, 2), alt=1.25)
    a, fa = flores(m, 200, 75000, 4900, 78300, 2600., 21, **k); b, fb = flores(m, 200, 73200, 4900, 75000, 2600., 22, **k)
    y = lambda x, z: float(m.chao(x, z)); print('moitas de pillai', len(fa), len(fb))
    return ([_monta((2149, 800, 75713), [a]), *bichos(fa, 6, 7), *[vento((x, y(2149 if i == 3 else x, 75713 if i == 3 else z) + 30, z), r, 150, q, 30 + i, True) for i, (x, z, r, q) in enumerate(((3870, 75960, 330, 24), (1088, 76792, 330, 20), (380, 75544, 300, 16), (2300, 75400, 480, 16)))], passaros((2149, 1250, 75713), 800)],
            [_monta((2254, 715, 74610), [b]), *bichos(fb, 4, 8)])
