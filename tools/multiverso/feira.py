"""Feirinha de Ricarten e de Pillai (feirinha.md): barracas com toldo, balcao e mercadoria, atras de cada mercador.

  python3 tools/multiverso/feira.py

Os caixotes, barris, tinas, jarros e a bigorna sao pecas dos mapas do proprio jogo, com as pinturas delas. O toldo usa a
lona listrada da tenda de Pillai, em quatro cores gastas (mv_tenda.bmp). Sem colisao, como todo adorno daqui: ficam
encostadas na beirada, fora do caminho. Cada grupo e um modelo so, com uma peca so: some inteiro quando sai da vista.
"""
import math, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'conjuntos'))
from smd import imload
from modelo import DATA, Malha, Mapa, Mat, Objeto, grava, malha_grade

PASTA = os.path.join(DATA, 'Field', 'Ricarten')
LONA = Mat('field\\ricarten\\mv_tenda.bmp', dois=True)
MADEIRA = Mat('field\\forever-fall\\woodplan.bmp')
CORES = [None, (150, 74, 58), (164, 128, 66), (88, 104, 128)]        # None: a cor original; tijolo, palha, azul velho

# grupo: mapa, [(x, z, giro, cor da lona, mercadoria)]. giro 0 = de frente para o sul. O mercador fica 42 na frente (npc_cidades.py).
GRUPOS = {
    'mv_feira': ('Ricarten/village-2.smd', [(-375, -17340, 0, 1, 'pocao'), (-262, -17343, 3, 0, 'arco'), (62, -17342, -2, 2, 'lamina'), (180, -17340, 2, 3, 'magia')]),
    'mv_feira_l': ('Ricarten/village-2.smd', [(2130, -18462, 0, 2, 'escudo'), (2245, -18460, 2, 1, 'pocao'), (2862, -18462, -2, 0, 'martelo')]),
    'mv_pi_feira': ('forever-fall/pilai.smd', [(2100, 75030, 180, 3, 'pocao'), (2212, 75032, 178, 0, 'magia'), (2425, 75034, 182, 1, 'arco')]),      # o Refugio dos Companheiros fica logo a oeste, o Newter em 2319
}


def textura():
    pasta = os.path.join(DATA, 'Field', 'forever-fall')
    nome = next(n for n in os.listdir(pasta) if n.lower() == 'tent1.tga')
    t = np.asarray(imload(os.path.join(pasta, nome)).convert('RGB').resize((128, 128), Image.LANCZOS)).astype(float)
    claro = t.mean(2); listra = np.clip((t[..., 1] - t[..., 0] + 5) / 50, 0, 1)[..., None]     # onde a lona e verde
    im = np.zeros((256, 256, 3))
    for i, c in enumerate(CORES):
        a = t if c is None else np.clip(claro[..., None] / 190, 0, 1.15) * (listra * np.array(c) + (1 - listra) * np.array([206, 192, 160]))
        im[i // 2 * 128:i // 2 * 128 + 128, i % 2 * 128:i % 2 * 128 + 128] = a
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(os.path.join(PASTA, 'mv_tenda.bmp'))


def caixa(a, b, mat, k=48.):
    """Caixa entre os cantos a e b, com a pintura no tamanho certo em cada lado."""
    a, b = np.array(a, float), np.array(b, float); o = Malha()
    for e in range(3):
        u, v = [i for i in range(3) if i != e]
        if u == 1: u, v = v, u
        for lado in (a, b):
            g = np.zeros((2, 2, 3)); g[..., e] = lado[e]
            for i in (0, 1):
                g[i, :, u] = (a, b)[i][u]; g[:, i, v] = (a, b)[i][v]
            o.soma(malha_grade(g, np.stack([g[..., u], g[..., v]], -1) / k, mat, (a + b) / 2, False))
    return o


def toldo(cor, r):
    """Lona inclinada para a frente, com barriga, e a franja de bicos."""
    q = np.array([(cor % 2) * .5, (cor // 2) * .5]); uv = lambda s, t: q + .015 + np.array([s, t]) * .47
    s, t = np.linspace(0, 1, 7), np.linspace(0, 1, 5)
    g = np.array([[[-47 + 94 * a, 73 - 17 * b - 5 * math.sin(math.pi * b) - 2.5 * math.sin(math.pi * a * 2) ** 2 + r.normal() * .5, 27 - 62 * b] for b in t] for a in s])
    o = malha_grade(g, [[uv(a, b * .85) for b in t] for a in s], LONA)
    p, w = [], []; n = 8
    for i in range(n):                                       # bicos
        a, b = i / n, (i + 1) / n; m = (a + b) / 2
        P = lambda x, d: [-47 + 94 * x, np.interp(x, s, g[:, -1, 1]) - d, -35 - d * .12]
        p += [[P(a, 0), P(a, 5), P(b, 0)], [P(b, 0), P(a, 5), P(b, 5)], [P(a, 5), P(m, 11), P(b, 5)]]
        w += [[uv(a, .86), uv(a, .92), uv(b, .86)], [uv(b, .86), uv(a, .92), uv(b, .92)], [uv(a, .92), uv(m, 1), uv(b, .92)]]
    return o.junta(p, w, LONA, False)


class Pecas:
    def __init__(self):
        p, r = Mapa('forever-fall/pilai.smd'), Mapa('Ricarten/village-2.smd')
        self.tina, self.cocho = p.peca(3506, 572, 73507), p.peca(3306, 550, 74316)
        self.jarro, self.toco = p.peca(3441, 563, 73390), p.peca(3253, 647, 76707)
        self.pano = p.peca(3393, 605, 74195)
        self.caixote, self.bigorna, self.barril = r.peca(58, 187, -16827), r.peca(2323, 219, -17754), r.peca(2757, 166, -17339)


def haste(x, z, h, ang, mat=MADEIRA, w=1.1, y=0.):
    c, s = math.cos(ang), math.sin(ang)
    return caixa((-w, 0, -w), (w, h, w), mat, 30.).vira([[c, s, 0], [-s, c, 0], [0, 0, 1]]).move((x, y, z))


def barraca(P, cor, tipo, r):
    o = Malha().soma(toldo(cor, r))
    for x in (-43, 43):
        o.soma(caixa((x - 1.8, -14, -32), (x + 1.8, 55, -28.4), MADEIRA)).soma(caixa((x - 1.8, -14, 21), (x + 1.8, 71, 24.6), MADEIRA))
    o.soma(caixa((-36, 17, -14), (36, 20, 8), MADEIRA))                      # balcao
    for x in (-26, 26): o.soma(P.caixote, (x, 0, -3), 1.05, r.uniform(-8, 8))
    o.soma(P.barril, (54, 0, 16), .8, r.uniform(0, 90))
    y = 20
    if tipo == 'pocao':
        for x, z, e in ((-28, -4, .5), (-17, 0, .42), (-7, -6, .5), (5, -1, .38), (16, -5, .5), (28, 0, .44)): o.soma(P.jarro, (x, y, z), e, r.uniform(0, 90))
        o.soma(P.jarro, (-54, 0, 8), .95).soma(P.jarro, (-56, 0, -14), .7, 40)
    elif tipo == 'arco':
        o.soma(P.cocho, (-14, y, -3), .5, 90).soma(P.tina, (22, y, -3), .28)
        o.soma(P.tina, (-56, 0, 0), .42)                                     # tina com dardos
        for a, b, c in ((-3, 2, .10), (3, -3, -.08), (0, 4, .03), (5, 3, -.13), (-5, -3, .14)): o.soma(haste(-56 + a, b, 48, c, w=.8))
    elif tipo == 'lamina':
        o.soma(P.bigorna, (-56, 0, -4), 1.).soma(P.caixote, (-16, y, -3), .55, 12).soma(P.cocho, (18, y, -3), .45, 88)
    elif tipo == 'magia':
        o.soma(P.pano, (-60, 0, 8), .85, 180)
        for x, e in ((-26, .42), (-14, .5), (20, .4)): o.soma(P.jarro, (x, y, -4), e, 30 * e)
        o.soma(P.caixote, (4, y, -2), .5, 20)
    elif tipo == 'escudo':
        o.soma(P.caixote, (-54, 0, 4), 1.1, 14).soma(P.caixote, (-53, 17, 5), .8, -20).soma(P.tina, (0, y, -3), .3).soma(P.caixote, (-22, y, -2), .5, 9)
    else:
        o.soma(P.bigorna, (-58, 0, -4), 1.1).soma(P.toco, (20, y, -3), .4).soma(P.tina, (-18, y, -3), .3)
    return o


def junta(o):
    """Uma parte por pintura: menos trocas na placa de video."""
    d = {}
    for p, uv, m, l in o.partes: d.setdefault((m, l), []).append((p, uv))
    s = Malha()
    for (m, l), k in d.items(): s.junta(np.concatenate([p for p, _ in k]), np.concatenate([u for _, u in k]), m, l)
    return s


def main():
    textura(); P = Pecas(); mapas = {}; r = np.random.default_rng(29)
    for nome, (mapa, lugares) in GRUPOS.items():
        m = mapas.setdefault(mapa, Mapa(mapa)); o = Malha(); x0, z0 = np.mean([l[:2] for l in lugares], 0); y0 = None
        for x, z, giro, cor, tipo in lugares:
            y = m.chao(x, z); y0 = y if y0 is None else y0
            o.soma(barraca(P, cor, tipo, r), (x - x0, y - y0, z - z0), 1., giro)
            t = math.radians(giro); fx, fz = x - 42 * math.sin(t), z - 42 * math.cos(t)
            print('  %s %-8s mercador em (%d, %d, %.1f)' % (nome, tipo, fx, fz, m.chao(fx, fz)))
        print(nome, *grava(os.path.join(PASTA, nome + '.smd'), [Objeto(junta(o), (x0, y0, z0))]))


if __name__ == '__main__': main()
