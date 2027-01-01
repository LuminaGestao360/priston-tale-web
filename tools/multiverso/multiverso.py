"""Encruzilhada dos Mundos: os adornos de multiverso de Ricarten, de Pillai e de Navisko (data/Field/Ricarten/mv_*).

    python3 tools/multiverso/multiverso.py          (precisa de numpy e pillow)

Faz as texturas mv_*.bmp e os modelos mv_*.smd. O jogo os carrega em field.cpp (AddStageObject, junto dos v-ani), entao
aparecem em qualquer mapa das duas cidades, o normal e o de festa. Os mv_pi_ sao de Pillai e os mv_na_ de Navisko. As ilhas sao montadas com pecas dos proprios mapas do jogo.
Os lugares foram escolhidos para ninguem esbarrar: ceu, acima da cabeca, atras da beirada ou desenho no chao.
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from modelo import DATA, Malha, Mapa, Mat, Objeto, grava, malha_grade
import aeternum
import navisko
import neon
import vida

PASTA = os.path.join(DATA, 'Field', 'Ricarten')
T = 'field\\ricarten\\mv_%s.bmp'
OURO, PEDRA, PLANETA, CRISTAL = Mat(T % 'ouro'), Mat(T % 'pedra'), Mat(T % 'planetas', aceso=True), Mat(T % 'cristal', aceso=True)
ESPACO = Mat(T % 'espaco', dois=True, aceso=True)
luz = lambda n, corre=0: Mat(T % n, dois=True, soma=True, aceso=True, corre=corre)
CORES = {'roxo': ((40, 8, 90), (150, 60, 255), (245, 215, 255)), 'gelo': ((4, 30, 90), (40, 160, 255), (225, 250, 255)),
         'fogo': ((90, 12, 0), (255, 110, 15), (255, 245, 190)), 'verde': ((0, 60, 40), (30, 215, 120), (225, 255, 225))}
CR = ('gelo', 'roxo', 'fogo', 'verde')                      # colunas da textura de cristal
rnd = np.random.default_rng(7)


# ---------------------------------------------------------------- texturas
def ruido(n, celulas, oitavas=4):
    """Ruido que emenda nas bordas, de 0 a 1."""
    s = np.zeros((n, n)); a = 1.
    for o in range(oitavas):
        c = celulas << o; g = rnd.random((c, c)); g = np.pad(g, (0, 1), 'wrap')
        x = np.arange(n) * c / n; i = x.astype(int); f = x - i; f = f * f * (3 - 2 * f)
        l = g[i][:, :] * (1 - f)[:, None] + g[i + 1] * f[:, None]
        s += a * (l[:, i] * (1 - f) + l[:, i + 1] * f); a /= 2
    return (s - s.min()) / (s.max() - s.min())


def rampa(v, cores):
    v = np.clip(v, 0, 1) * (len(cores) - 1); i = np.minimum(v.astype(int), len(cores) - 2); f = (v - i)[..., None]
    c = np.array(cores, float); return c[i] * (1 - f) + c[i + 1] * f


def salva(nome, a): Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(os.path.join(PASTA, 'mv_%s.bmp' % nome))


def polar(n):
    y, x = np.mgrid[:n, :n]; x = (x + .5) / n * 2 - 1; y = (y + .5) / n * 2 - 1; return np.hypot(x, y), np.arctan2(y, x)


def glifo(d, x, y, t, cor, w=2):
    """Uma runa inventada: tracos entre os pontos de uma grade 3x4."""
    p = [(x + (i % 3 - 1) * t * .3, y + (i // 3 - 1.5) * t * .3) for i in range(12)]
    d.line([p[int(rnd.integers(0, 3))], p[int(rnd.integers(9, 12))]], cor, w)
    for _ in range(3): d.line([p[int(rnd.integers(0, 12))], p[int(rnd.integers(0, 12))]], cor, w)


def texturas():
    n = 256; k = ruido(n, 4)
    y = np.linspace(-1, 1, 64, endpoint=False)[:, None]                              # ouro: faixa com frisos e gravado
    v = .42 + .33 * np.cos(y * 2.6) + .16 * (np.abs(np.abs(y) - .72) < .07) - .3 * (np.abs(np.abs(y) - .84) < .05) + .12 * (k[:64] - .5)
    im = Image.new('L', (n, 64)); d = ImageDraw.Draw(im)
    for i in range(8): glifo(d, 16 + 32 * i, 32, 26, 255, 3)
    g = np.array(im) / 255.; v = v - .4 * g + .3 * np.roll(g, (1, 1), (0, 1)) * (1 - g)
    salva('ouro', rampa(v, [(46, 22, 6), (150, 88, 22), (232, 170, 62), (255, 238, 170)]))
    v = .3 + .4 * k; im = Image.new('L', (n, n)); d = ImageDraw.Draw(im)             # pedra: blocos com runas acesas
    for i in range(4):
        x = i * 64; v[:, x:x + 3] *= .35; v[:, x + 3:x + 5] += .16
        for j in range(4): glifo(d, x + 33, j * 64 + 32, 44, 255, 4)
    for j in range(0, n, 64): v[j:j + 3] *= .5
    g = np.array(im) / 255.; h = np.array(im.filter(ImageFilter.GaussianBlur(5))) / 255.
    salva('pedra', rampa(v, [(20, 16, 34), (74, 66, 104), (150, 142, 184)]) * (1 - g[..., None]) + np.array([90, 70, 255]) * h[..., None] * .8 + np.array([190, 170, 255]) * g[..., None])
    r, a = polar(n)                                                                    # portais: tres bracos em espiral
    for nome, c in CORES.items():
        q = ruido(n, 6)
        e = np.sin(3 * a + 11 * np.sqrt(r) + 2.2 * q) * .5 + .5
        v = (.1 + .5 * e ** 3 * (.35 + .65 * q) + .5 * np.exp(-(r * 5) ** 2)) * np.clip((1 - r) * 7, 0, 1)
        salva('vortice_' + nome, rampa(v, [(0, 0, 0), *c]))
        r2, _ = polar(64); salva('brilho_' + nome, np.clip(1 - r2, 0, 1)[..., None] ** 3 * np.array(c[1]))
    q = ruido(n, 3); f = rampa(q * q * 1.5, [(3, 2, 14), (20, 12, 56), (70, 34, 110)]); e = rnd.random((n, n))   # ceu do outro lado
    salva('espaco', f + 220 * (e > .9975)[..., None] + 90 * (e < .006)[..., None])
    im = Image.new('L', (512, 512)); d = ImageDraw.Draw(im); m = 256                   # circulo de runas do chao
    for q, w in ((246, 5), (232, 2), (176, 2), (166, 4), (62, 3)): d.ellipse([m - q, m - q, m + q, m + q], outline=255, width=w)
    for s in (0, 1):
        p = [(m + 166 * math.cos(math.tau * i / 3 + s * math.pi / 3), m + 166 * math.sin(math.tau * i / 3 + s * math.pi / 3)) for i in range(3)]
        d.polygon(p, outline=255, width=4)
    for i in range(6):
        x, y = m + 166 * math.cos(math.tau * i / 6), m + 166 * math.sin(math.tau * i / 6)
        d.ellipse([x - 20, y - 20, x + 20, y + 20], fill=0, outline=255, width=4); d.ellipse([x - 7, y - 7, x + 7, y + 7], fill=255)
    for i in range(16):
        s = Image.new('L', (52, 52)); glifo(ImageDraw.Draw(s), 26, 26, 40, 255, 4); t = 360 * i / 16
        s = s.rotate(-t - 90, Image.BICUBIC); x, y = m + 204 * math.cos(math.radians(t)), m + 204 * math.sin(math.radians(t)); im.paste(s, (int(x) - 26, int(y) - 26), s)
    g = np.array(im) / 255.; h = np.array(im.filter(ImageFilter.GaussianBlur(9))) / 255.
    r, a = polar(512); tom = np.stack([90 + 80 * np.cos(a), 130 + 60 * np.cos(a - 2.1), np.full_like(a, 255)], -1)
    x = (g[..., None] * .75 + h[..., None] * .9) * tom * .55; salva('runas', np.array(Image.fromarray(np.clip(x, 0, 255).astype('u1')).resize((256, 256), Image.LANCZOS)))
    p = np.zeros((256, 256, 3)); f = ruido(256, 4, 5); u = np.linspace(-1, 1, 64)[:, None]  # planetas: terra, fogo, gelo, gas
    p[:64] = np.where(f[:64, :, None] > .52, rampa(f[:64], [(20, 80, 20), (60, 150, 50), (220, 210, 150)]), rampa(f[:64] * 1.6, [(5, 20, 80), (30, 110, 220)]))
    p[64:128] = rampa(np.abs(f[64:128] - .5) * 5, [(255, 230, 110), (240, 80, 10), (70, 15, 10), (40, 12, 14)])
    p[128:192] = rampa(f[128:192], [(60, 120, 190), (150, 215, 245), (255, 255, 255)])
    p[192:] = rampa(.5 + .5 * np.sin(u * 11 + 3 * f[192:]), [(110, 40, 140), (210, 120, 200), (255, 220, 200)])
    salva('planetas', p)
    c = np.zeros((128, 128, 3)); v = np.linspace(0, 1, 128)[:, None] * np.ones(32)      # cristais: uma coluna por mundo
    x = np.linspace(-1, 1, 32)[None]; v = .25 + .55 * v + .22 * (np.abs(x - .25) < .12) + .16 * (ruido(128, 4)[:, :32] - .5)
    for i, t in enumerate([CORES[k] for k in CR]): c[:, 32 * i:32 * i + 32] = rampa(v, t)
    salva('cristal', c)
    v = ruido(128, 4); v = np.clip((v[:, :64] - .35) * 1.6, 0, 1) * np.sin(np.linspace(0, np.pi, 64))  # cachoeira: corre no u
    salva('cachoeira', np.transpose(rampa(np.array(Image.fromarray((v * 255).astype('u1')).resize((64, 256), Image.BICUBIC).resize((64, 128))) / 255., [(0, 0, 0), (50, 130, 210), (225, 245, 255)]), (1, 0, 2)))


# ---------------------------------------------------------------- formas
def anel(r, larg, alt, mat, n=40, volta=12):
    """Aro deitado (eixo = altura) de secao oitavada: larg no raio, alt na altura."""
    a = np.linspace(0, math.tau, n + 1); s = np.linspace(0, math.tau, 9) + math.pi / 8
    c, h = np.cos(s) * larg / 2 / .924, np.sin(s) * alt / 2 / .924; o = Malha()
    for lado in range(8):                                   # cada lado chapado, com a textura inteira na largura
        g = np.array([[[(r + c[j]) * math.cos(t), h[j], (r + c[j]) * math.sin(t)] for j in (lado, lado + 1)] for t in a])
        uv = np.array([[[volta * t / math.tau, j] for j in ((.02, .98) if lado % 2 else (.0, .12))] for t in a])
        m = malha_grade(g, uv, mat); p, w, *_ = m.partes[0]
        eixo = p.mean(1) * [1, 0, 1]; eixo *= r / np.linalg.norm(eixo, axis=1, keepdims=True)
        q = p[:, :, [0, 2, 1]]; k = (np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) * (p.mean(1) - eixo)[:, [0, 2, 1]]).sum(1) < 0
        p[k] = p[k][:, ::-1]; w[k] = w[k][:, ::-1]; o.junta(p, w, mat)
    return o


EM_PE = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]])        # poe em pe o que estava deitado


def disco(r, mat, dy=0., n=1):
    g = np.array([[[-r, dy, -r], [-r, dy, r]], [[r, dy, -r], [r, dy, r]]]); return malha_grade(g, [[[0, 0], [0, 1]], [[1, 0], [1, 1]]], mat, (0, dy - 9, 0))


def roda(r, mat, n=32):
    """Disco redondo, visto dos dois lados."""
    a = np.linspace(0, math.tau, n + 1); g = np.array([[[q * math.cos(t), 0, q * math.sin(t)] for q in (0, r)] for t in a])
    return malha_grade(g, g[:, :, [0, 2]] / r / 2 + .5, mat, (0, -9, 0))


def esfera(r, mat, v0=0., v1=1., n=14, m=9, giros=1):
    a = np.linspace(0, math.tau, n + 1); b = np.linspace(0, math.pi, m)
    g = [[[r * math.sin(q) * math.cos(t), r * math.cos(q), r * math.sin(q) * math.sin(t)] for q in b] for t in a]
    return malha_grade(g, [[[giros * t / math.tau, v0 + (v1 - v0) * q / math.pi] for q in b] for t in a], mat, (0, 0, 0))


def cristal(r, h, cor, lados=6, baixo=.62):
    """Cristal de duas pontas, facetado."""
    c = CR.index(cor); a = np.linspace(0, math.tau, lados + 1) + .3; hs = [0, h * baixo * .45, h * (baixo + .13), h]; rs = [0, r, r * .82, 0]
    o = Malha()
    for i in range(lados):
        g = [[[q * math.cos(t), y, q * math.sin(t)] for q, y in zip(rs, hs)] for t in a[i:i + 2]]
        o.soma(malha_grade(g, [[[(c + u) / 4, 1 - y / h * .98 - .01] for y in hs] for u in (.04 + .1 * (i % 3), .7 + .08 * (i % 3))], CRISTAL, (0, h / 2, 0), liso=False))
    return o


def halo(r, cor, y=0.):
    """Brilho em cruz, visto de qualquer lado."""
    d = disco(r, luz('brilho_' + cor)).vira(EM_PE); return Malha().soma(d, (0, y, 0)).soma(d, (0, y, 0), giro=90)


def ilha(r, fundo, topo, lado, semente, borda=10, rep=4., alto=0.):
    """Pedaco de mundo arrancado do chao: topo ondulado e raiz de pedra em ponta."""
    g = np.random.default_rng(semente); n = 22; a = np.linspace(0, math.tau, n + 1)
    f = 1 + .16 * np.sin(2 * a + g.random() * 6) + .1 * np.sin(5 * a + g.random() * 6)
    niv = [(1, 0), (1.03, -.05), (.93, -.18), (.72, -.38), (.45, -.62), (.2, -.85), (0, -1)]
    pts = []
    for k, (q, h) in enumerate(niv):
        j = 1 + (.22 if 1 < k < 6 else 0) * (g.random(n) - .5); j = np.r_[j, j[0]]; d = (.13 if 1 < k < 6 else 0) * (g.random(n) - .5); d = np.r_[d, d[0]]
        pts.append([[r * q * f[i] * j[i] * math.cos(t), fundo * (h + d[i]), r * q * f[i] * j[i] * math.sin(t)] for i, t in enumerate(a)])
    uv = [[[rep * i / n, -h * fundo / r * rep / 5] for i in range(n + 1)] for _, h in niv]
    o = malha_grade(pts, uv, lado, (0, -fundo * .3, 0))
    m = np.array([0, 1, 1, 1, 1]) * borda
    pts = [[[r * q * f[i] * math.cos(t), alto * (1 - q * q) + (0 if q == 1 else borda * .3 * math.sin(3 * t + 7 * q)) * (q > 0), r * q * f[i] * math.sin(t)] for i, t in enumerate(a)] for q in (1, .7, .35, 0)]
    pts = np.array(pts); return o.soma(malha_grade(pts, pts[:, :, [0, 2]] / r * rep / 4, topo, (0, -999, 0)))


def arvore(alt, copa, folha, casca, semente):
    g = np.random.default_rng(semente); a = np.linspace(0, math.tau, 7); o = Malha()
    pts = [[[alt * .07 * q * math.cos(t) + dx, y * alt, alt * .07 * q * math.sin(t)] for t in a] for q, y, dx in ((1.7, -.05, 0), (1, .1, 0), (.75, .4, alt * .04), (.4, .8, 0))]
    o.soma(malha_grade(pts, [[[2 * i / 6, 2 * y] for i in range(7)] for y in (0, .1, .4, .8)], casca, (0, alt * .4, 0)))
    for i in range(9):
        t = i * 2.4; q = copa * (.62 if i else 0) * (.5 + .5 * g.random()); s = copa * (.62 + .25 * g.random())
        d = disco(s, folha).vira(EM_PE if i % 3 else np.eye(3)); o.soma(d, (q * math.cos(t), alt * (.78 + .32 * g.random()), q * math.sin(t)), giro=t * 57)
    return o


# ---------------------------------------------------------------- pecas
PONTE = [(x, z) for x in (620, 850, 1080) for z in (-17590, -17370)]


def portal(centro, r, cor, giro, gema):
    """Aro de pedra com runas e pedras preciosas; dentro, dois redemoinhos de luz em sentidos contrarios. giro=0 olha para z maior."""
    a = math.radians(giro); eixo = (math.sin(a), 0, math.cos(a)); vira = lambda m: m.vira(EM_PE).move(giro=giro)
    o = anel(r, r * .2, r * .26, PEDRA, 40, 10).soma(anel(r * 1.1, r * .05, r * .3, OURO, 40, 16)).soma(anel(r * .9, r * .04, r * .3, OURO, 40, 14))
    for i in range(8):
        t = math.tau * i / 8; g = 1.5 if i % 2 == 0 else 1.
        b = cristal(r * .06 * g, r * .3 * g, gema, 5).vira([[0, 1, 0], [1, 0, 0], [0, 0, 1]])       # ponta para fora
        o.soma(b, (r * 1.08 * math.cos(t), 0, r * 1.08 * math.sin(t)), giro=-math.degrees(t))
    v = 'vortice_' + cor
    dois = lambda q, d: Malha().soma(disco(q, luz(v), d)).soma(disco(q, luz(v), -d))
    o.soma(roda(r * .93, ESPACO))                           # fundo escuro: sem ele a luz some no ceu claro
    return [Objeto(vira(o), centro), Objeto(vira(dois(r * .9, r * .03)), centro, (eixo, 4)),
            Objeto(vira(dois(r * .74, r * .07)), centro, (eixo, -7)), Objeto(vira(disco(r * 1.75, luz('brilho_' + cor), -r * .16)), centro)]


def astrolabio(c):
    o = [Objeto(anel(200, 16, 34, OURO, 48, 14).vira([[1, 0, 0], [0, .94, .34], [0, -.34, .94]]), c, ((0, 1, 0), 1)),
         Objeto(anel(172, 12, 26, OURO, 44, 12).vira(EM_PE), c, ((1, .35, 0), 2)), Objeto(anel(146, 10, 22, OURO, 40, 10), c, ((0, .3, 1), -2)),
         Objeto(esfera(46, PLANETA, .752, .998, 18, 11), c, ((0, 1, 0), 3)), Objeto(halo(150, 'roxo'), c, ((0, 1, 0), 1))]
    for r, t, f, v0, w, k in ((92, 13, 0, .002, 4, .15), (118, 17, 2, .252, -3, -.3), (270, 24, 1, .502, 1, .1), (300, 15, 4, .002, -2, -.12)):
        m = esfera(t, PLANETA, v0, v0 + .246, 12, 8)
        if r == 270: m.soma(anel(t * 1.7, t * .5, 2, OURO, 24, 6).vira([[1, 0, 0], [0, .9, .43], [0, -.43, .9]]))
        i = math.hypot(1, k); e = (k / i, 1 / i, 0); u = np.array([math.cos(f), -math.cos(f) * k, math.sin(f)]); u *= r / np.linalg.norm(u)
        o.append(Objeto(m.move(u), c, (e, w)))
    return o


def cristais():
    o = []
    for i, (x, z) in enumerate(PONTE):
        cor = CR[(i * 3 + i // 2) % 3]; p = (x, 345, z)
        o += [Objeto(cristal(15, 78, cor).soma(anel(30, 3, 5, OURO, 20, 4), (0, 36, 0)), p, ((0, 1, 0), 5 if i % 2 else -5), (9, 8, i / 6)), Objeto(halo(62, cor, 39), p, None, (9, 8, i / 6))]
    o.sort(key=lambda q: abs(q.pivo[0] - 850) + (q.malha.partes[0][2] != CRISTAL)); return o


def feixe(c):
    """Aros e planetas em volta da coluna de luz da praca de Pillai (raio 52 no alto)."""
    x, y, z = c; o = []
    for dy, r, t, w in ((0, 215, .22, 1), (95, 165, -.3, -2), (175, 120, .2, 3)):
        a, b = math.cos(t), math.sin(t)
        o.append(Objeto(anel(r, 15, 30, OURO if dy != 95 else PEDRA, 44, 12).vira([[a, b, 0], [-b, a, 0], [0, 0, 1]]), (x, y + dy, z), ((0, 1, 0), w)))
    for r, dy, t, f, v0, w in ((280, 20, 26, 0, .252, 2), (250, 120, 19, 2.2, .502, -3), (190, 215, 15, 4, .002, 4), (320, 70, 34, 4.4, .752, 1)):
        m = esfera(t, PLANETA, v0, v0 + .246, 12, 8)
        if v0 > .7: m.soma(anel(t * 1.7, t * .5, 2, OURO, 24, 6).vira([[1, 0, 0], [0, .9, .43], [0, -.43, .9]]))
        o.append(Objeto(m.move((r * math.cos(f), 0, r * math.sin(f))), (x, y + dy, z), ((0, 1, 0), w)))
    return o


def cristais_pillai():
    o = []
    for i, (x, y, z, h, cor) in enumerate(((2805, 740, 75713, 92, 'gelo'), (2764, 740, 75356, 92, 'fogo'), (4397, 1260, 75570, 170, 'roxo'))):
        o += [Objeto(cristal(h * .2, h, cor).soma(anel(h * .4, h * .04, h * .07, OURO, 20, 4), (0, h * .46, 0)), (x, y, z), ((0, 1, 0), 4 if i % 2 else -4), (9, 8, i / 3)),
              Objeto(halo(h * .8, cor, h / 2), (x, y, z), None, (9, 8, i / 3))]
    return o


def fonte(x, y, z):
    """Quatro cristais, um de cada mundo, rodando em volta da maquina que ja gira na fonte (raio 160), e runas na agua."""
    o = [Objeto(disco(270, luz('runas')), (x, y - 118, z), ((0, 1, 0), -1))]
    for i, cor in enumerate(CR):
        t = math.tau * i / 4; c = Malha().soma(cristal(20, 100, cor)).soma(anel(36, 4, 7, OURO, 20, 4), (0, 46, 0)).soma(halo(75, cor, 50))
        o.append(Objeto(c.move((245 * math.cos(t), 0, 245 * math.sin(t))), (x, y, z), ((0, 1, 0), 2), (12, 4, i / 4)))
    return o


def runas_no_chao(m, x, z, r):
    """Circulo de runas moldado no chao inclinado; por isso nao gira."""
    e = np.linspace(-1, 1, 21); g = np.array([[[a * r, m.chao(x + a * r, z + b * r) + 3, b * r] for b in e] for a in e]); y = g[10, 10, 1]
    g[:, :, 1] -= y; return [Objeto(malha_grade(g, [[[(a + 1) / 2, (b + 1) / 2] for b in e] for a in e], luz('runas'), (0, -999, 0)), (x, y, z))]


def runas(x, y, z, r): return [Objeto(disco(r, luz('runas')), (x, y, z), ((0, 1, 0), 1)), Objeto(disco(r * .55, luz('runas')), (x, y + 1, z), ((0, 1, 0), -2))]


def ilhas():
    f = Mapa('HeartOfFire/HeartOfFire.smd'); g = Mapa('CrystalNest/CrystalNest.smd'); n = Mapa('forever-fall/forever-fall-01.smd'); s = Mapa('SeaA/SeaA.smd'); i1 = Mapa('Ice/ice1.smd')
    M = lambda t, **k: Mat('field\\' + t, **k)
    neve, gelo = M('crystalnest\\crystalnest_bottom.bmp'), M('crystalnest\\crystalnest_icestalagmite_01.bmp')
    grama, terra = M('forever-fall\\la_1_01.bmp'), M('forever-fall\\na01_06.bmp')
    a = ilha(330, 430, neve, gelo, 1)
    a.soma(i1.peca(29441, 1016, 38325), (-60, -20, 20), 1.5).soma(i1.peca(35545, 863, 32544), (120, -8, 90), 1.6).soma(i1.peca(35545, 863, 32544), (90, -8, -150), 1.9, 80)
    for x, z, h, c in ((-190, -90, 150, 'gelo'), (-160, 130, 110, 'roxo'), (170, -30, 130, 'gelo'), (20, 190, 95, 'gelo')): a.soma(cristal(h * .2, h, c, 6, .4), (x, -h * .14, z))
    b = ilha(340, 440, M('heartoffire\\heartoffire_lc_02.bmp'), M('heartoffire\\heartoffire_stona.bmp'), 2)
    b.soma(f.peca(22045, 1705, -76097), (20, -14, 0), .72, 40).soma(halo(150, 'fogo', 350), (20, 0, 0))
    for x, z, e, w in ((-210, 120, .22, 0), (-190, -140, .28, 130), (190, 170, .2, 250)): b.soma(f.peca(24062, 1448, -72345), (x, -16, z), e, w)
    c = ilha(360, 420, grama, terra, 3, 16, 8, 26)
    c.soma(n.peca(420, 818, 64940), (-90, 2, -40), 1.05, 20).soma(n.peca(-355, 622, 65741), (150, 4, 60), .85, 200)
    casca = M('ricarten\\oumston008.bmp') if False else terra
    for x, z, h, t, k in ((60, -170, 210, 'maple.tga', 4), (-220, 110, 180, 'ginkgo-02.tga', 5), (10, 200, 150, 'l-p-w.tga', 6), (250, -90, 160, 'maple04.tga', 7)):
        c.soma(arvore(h, h * .42, M('forever-fall\\' + t, recorte=True, dois=True), casca, k), (x, 0, z))
    w = np.linspace(0, 1, 9); q = np.array([[[x, 6 - 620 * t * t, 338 + 90 * math.sqrt(t)] for x in (-48, 48)] for t in w])
    c.soma(malha_grade(q, [[[-2.4 * t, u] for u in (0, 1)] for t in w], luz('cachoeira', 7)), giro=-20)
    e = Mat('field\\seaa\\ocean_obston_04.bmp'); d = ilha(330, 420, Mat('field\\seaa\\ocean_obston_05.bmp'), e, 4)
    d.soma(s.peca(-23918, 590, 2842), (-90, -16, 30), .5).soma(s.peca(-18785, 675, -3614), (120, -10, 20), .42, 60).soma(cristal(26, 130, 'roxo', 6, .4), (40, -16, 170)).soma(cristal(20, 100, 'verde', 6, .4), (-200, -14, -110))
    return dict(gelo=a, fogo=b, outono=c, mar=d)


def tudo():
    i = ilhas(); pi = Mapa('forever-fall/pilai.smd'); leste, oeste, da_fonte, altar = vida.ricarten(halo); pillai, pillai_sul = vida.pillai()
    flutua = lambda nome, p, fase, giro=0, escala=1.: [Objeto(i[nome].move(giro=giro, escala=escala), p, None, (16, 3, fase))]
    base = ilha(424, 420, Mat('field\\forever-fall\\la_1_01.bmp'), Mat('field\\forever-fall\\na01_06.bmp'), 9, 6, 8); base.partes = [p for p in base.partes if p[2][0].endswith('la_1_01.bmp')]   # so o gramado: a rocha e da torre
    fios_r, luz_r = neon.ricarten(); fios_p, luz_p = neon.pillai()
    na_ruas, na_jardim, luz_n = navisko.navisko(cristal, halo, anel, disco, luz, OURO)
    neon.grava_luzes(luz_r, luz_p, [(x, y - 40, z, 330, c, 62) for x, y, z, c in luz_n])
    aet = aeternum.torre(base, cristal(38, 170, 'roxo'), halo(230, 'roxo'), lambda r: anel(r, 10, 18, PEDRA, 32, 14), luz('brilho_roxo'), OURO)
    return {
        'mv_astrolabio': astrolabio((1760, 720, -19700)),
        'mv_portal_roxo': altar + portal((734, 590, -20760), 250, 'roxo', 0, 'roxo') + [Objeto(disco(110, luz('runas')), (835, 212, -19300))],
        'mv_portal_gelo': portal((4075, 330, -17470), 180, 'gelo', -90, 'gelo'),
        'mv_portal_fogo': portal((4075, 330, -18272), 180, 'fogo', -90, 'fogo') + flutua('fogo', (4720, 300, -18800), .3),
        'mv_cristais': cristais() + fios_r,
        'mv_runas_o': oeste, 'mv_runas_l': leste + runas(2532, 224, -17900, 120),
        'mv_ilha_gelo': aet + flutua('gelo', (4720, 330, -16980), 0), 
        'mv_ilha_fogo': aeternum.mural(),       # o jogo so desenha um modelo com a primeira peca dele a vista: o Mural precisa de um so para ele, e a ilha foi para o portal
        'mv_ilha_outono': flutua('outono', (180, 330, -15700), .6, 180), 'mv_ilha_mar': flutua('mar', (1420, 430, -21080), .8),
        'mv_fonte': da_fonte + fonte(2468, 225, -16664),
        'mv_pi_feixe': feixe((2149, 800, 75713)), 'mv_pi_runas': pillai + runas_no_chao(pi, 2149, 75713, 330),
        'mv_pi_poco': pillai_sul + portal((2254, 715, 74610), 195, 'roxo', 0, 'gelo'), 'mv_pi_portal': portal((2245, 1090, 78760), 260, 'verde', 0, 'fogo'),
        'mv_pi_cristais': cristais_pillai() + fios_p,
        'mv_pi_ilha_gelo': flutua('gelo', (4850, 720, 74500), .1, 150), 'mv_pi_ilha_fogo': flutua('fogo', (4800, 760, 76900), .4, 90),
        'mv_pi_ilha_mar': flutua('mar', (3600, 800, 78300), .7, 180),
        'mv_na_ruas': na_ruas, 'mv_na_jardim': na_jardim,
    }


if __name__ == '__main__':
    texturas(); vida.textura(); aeternum.texturas(PASTA); neon.textura(); navisko.textura(); p = tudo()
    for nome, o in p.items(): print('%-16s %7d bytes %6d faces %2d partes' % (nome, *grava(os.path.join(PASTA, nome + '.smd'), o), len(o)))
