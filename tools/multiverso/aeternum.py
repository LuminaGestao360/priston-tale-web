"""Aeternum, a Torre do Infinito (torre.md), no ceu a leste de Ricarten, entre os dois pieres, e o pedestal do Mural dos Herois diante da pergola do leste, embaixo dela.
Vai dentro do mv_ilha_gelo.smd, que o jogo ja carrega. Uma torre so, inteira: rocha arrancada do chao, portao com escada, dez andares de oito
lados que se afinam, tres terracos com ameias e torreoes, arcobotantes, e no alto uma coroa com o cristal. As janelas sao acesas e mudam de cor de
andar em andar, do ambar ao violeta. Chamado por multiverso.py.
"""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from modelo import DATA, Malha, Mat, Objeto, malha_grade

TX = 'field\\ricarten\\mv_torre.bmp'
TORRE, JANELA, MURAL = Mat(TX, aceso=.4), Mat(TX, aceso=True), Mat('field\\ricarten\\mv_mural.bmp')
LUGAR, LUGAR_MURAL = (5150, 230, -17900), (3092, 233, -17680)
# a pintura tem 512 x 512: faixas (de, ate) de cima para baixo
MURO, FRISO, TELHA, ROCHA, VITRAL = (0, 192), (192, 256), (256, 352), (352, 416), (416, 512)
# a luz das janelas de cada andar, de baixo para cima
LUZES = [(255, 186, 92), (255, 164, 84), (255, 140, 92), (255, 208, 120), (255, 118, 70), (150, 214, 255), (92, 206, 220), (255, 96, 74), (206, 140, 255), (240, 226, 255)]


def _ruido(g, a, l):
    s = np.zeros((a, l))
    for k in (4, 8, 16, 32, 64):
        r = Image.fromarray((g.random((max(2, a * k // 256), max(2, l * k // 256))) * 255).astype('u1')).resize((l, a), Image.BICUBIC); s += np.array(r) / 255. * 4 / k ** .6
    return (s - s.min()) / (s.max() - s.min())


def texturas(pasta):
    g = np.random.default_rng(23); k = 3; im = np.zeros((512, 512, 3)); l = 512
    def pinta(faixa, desenha, cor, forca=.5):
        a = faixa[1] - faixa[0]; q = Image.new('L', (l * k, a * k), 150); desenha(ImageDraw.Draw(q), a)
        v = np.array(q.resize((l, a), Image.LANCZOS)) / 150.; r = _ruido(g, a, l); im[faixa[0]:faixa[1]] = (v * (1 - forca / 2 + forca * r))[..., None] * cor
    def blocos(d, a, alto=16, de=20, ate=44):                # fiadas de pedra desencontradas, com luz em cima e sombra embaixo
        for y in range(0, a, alto):
            x = -int(g.integers(0, de)); prim = x
            while x < l:
                w = int(g.integers(de, ate)); c = int(150 + g.normal() * 13)
                d.rectangle([x * k, y * k, (x + w) * k, (y + alto) * k], c); d.line([(x * k, y * k + 2), ((x + w) * k, y * k + 2)], c + 26, 3)
                d.line([(x * k, y * k), (x * k, (y + alto) * k)], 84, 4); x += w
            d.line([(0, (y + alto) * k - 2), (l * k, (y + alto) * k - 2)], 80, 5)
    pinta(MURO, blocos, (156, 150, 146), .55)
    y = np.linspace(0, 1, 192)[:, None]; im[0:192] *= (1.08 - .3 * y)[..., None]                  # mais escuro no pe de cada andar
    def friso(d, a):
        d.rectangle([0, 0, l * k, 12 * k], 196); d.line([(0, 13 * k), (l * k, 13 * k)], 70, 8); d.rectangle([0, 50 * k, l * k, 64 * k], 178); d.line([(0, 49 * k), (l * k, 49 * k)], 78, 7)
        for x in range(0, l, 32):                           # arcos cegos em fila
            d.pieslice([(x + 4) * k, 18 * k, (x + 28) * k, 46 * k], 180, 360, 74); d.rectangle([(x + 4) * k, 32 * k, (x + 28) * k, 48 * k], 74); d.ellipse([(x + 11) * k, 27 * k, (x + 21) * k, 37 * k], 186)
    pinta(FRISO, friso, (172, 160, 140), .4)
    def telhas(d, a):
        for n, y in enumerate(range(0, a, 12)):
            for x in range(-8, l, 16):
                x0 = x + 8 * (n % 2); c = int(140 + g.normal() * 20); d.rectangle([x0 * k, y * k, (x0 + 16) * k, (y + 12) * k], c); d.line([(x0 * k, y * k), (x0 * k, (y + 12) * k)], 84, 3)
            d.line([(0, (y + 12) * k - 2), (l * k, (y + 12) * k - 2)], 66, 6)
    pinta(TELHA, telhas, (72, 88, 122), .5)
    pinta(ROCHA, lambda d, a: None, (112, 100, 92), 1.1)
    for i, luz in enumerate(LUZES):                         # um vitral por andar: chumbo escuro, vidro claro no meio
        q = Image.new('L', (51 * k, 96 * k), 235); d = ImageDraw.Draw(q); c = 25.5 * k
        for x in (12, 25.5, 39): d.line([(x * k, 0), (x * k, 96 * k)], 45, 5)
        for y in range(26, 96, 17): d.line([(0, y * k), (51 * k, y * k)], 45, 5)
        d.ellipse([c - 11 * k, 10 * k, c + 11 * k, 32 * k], 255, 45, 6); d.rectangle([0, 0, 51 * k, 96 * k], None, 40, 8)
        v = np.array(q.resize((51, 96), Image.LANCZOS)) / 255.; yy, xx = np.mgrid[:96, :51]; b = np.exp(-(((xx - 25) / 26.) ** 2 + ((yy - 52) / 46.) ** 2))
        im[416:512, i * 51:i * 51 + 51] = v[..., None] * (np.array(luz) * (.42 + .5 * b)[..., None] + 70 * (b ** 3)[..., None])
    im[416:512, 510:] = 20
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(os.path.join(pasta, 'mv_torre.bmp'))
    if os.path.exists(os.path.join(pasta, 'mv_mural.bmp')): return
    # o pedestal do Mural: pedra gasta com uma faixa gravada em volta (os nomes estao na janela do jogo, ao tocar no cristal)
    l, a = 256, 128; d0 = Image.new('L', (l * 4, a * 4), 0); d = ImageDraw.Draw(d0); fonte = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf', 66)
    for y in (6, 116): d.line([(0, y), (l * 4, y)], 210, 5)
    for x in (256, 768): d.text((x, 62), 'AETERNUM', 255, fonte, 'mm'); d.ellipse([x - 262, 56, x - 250, 68], 230)
    s = np.array(d0.resize((l, a), Image.LANCZOS)) / 255.; r = _ruido(g, a, l); luzes = np.roll(s, (1, 1), (0, 1)) * (1 - s)
    im = (.62 + .5 * r)[..., None] * np.array([104, 98, 84]) * (1 - .75 * s[..., None]) + luzes[..., None] * 40 + s[..., None] * np.array([92, 66, 28])   # letra funda, com resto de ouro velho
    Image.fromarray(np.clip(im, 0, 255).astype('u1')).save(os.path.join(pasta, 'mv_mural.bmp'))


def volta(perfil, linha, lados, giros, y0=0., mat=MURAL):
    """Gira um perfil [(raio, altura, v de 0 a 1 dentro da linha)]."""
    a = np.linspace(0, math.tau, lados + 1); o = Malha(); v = lambda t: t
    for p, q in zip(perfil, perfil[1:]):                    # aneis separados: quina viva entre um e outro
        g = [[[r * math.cos(t), y0 + h, r * math.sin(t)] for r, h, _ in (p, q)] for t in a]
        w = [[[giros * t / math.tau, v(u)] for _, _, u in (p, q)] for t in a]; m = malha_grade(g, w, mat)
        x = m.partes[0][0]; f = (np.cross(x[:, 1] - x[:, 0], x[:, 2] - x[:, 0])); c = x.mean(1); d = q[1] - p[1], p[0] - q[0]   # para fora, com o perfil de baixo para cima
        fora = np.stack([c[:, 0], np.zeros(len(c)), c[:, 2]], 1); fora = fora / (np.linalg.norm(fora, axis=1, keepdims=True) + 1e-9) * d[0]; fora[:, 1] = d[1]
        k = (f * fora).sum(1) > 0; u = m.partes[0][1]; x[k] = x[k][:, ::-1]; u[k] = u[k][:, ::-1]                  # aqui a altura fica no meio: o sinal e o contrario
        o.junta(x, u, mat, abs(d[1]) < abs(d[0]))
    return o


def torno(perfil, lados, faixa=None, giros=1., y0=0., fase=0., liso=False):
    """Gira um perfil [(raio, altura, v de 0 a 1 dentro da faixa[, faixa])], de baixo para cima; cada lado chapado."""
    a = np.linspace(0, math.tau, lados + 1) + fase; o = Malha()
    for p, q in zip(perfil, perfil[1:]):
        f = q[3] if len(q) > 3 else faixa; v = lambda t: (f[0] + 1 + t * (f[1] - f[0] - 2)) / 512
        g = np.array([[[r * math.cos(t), y0 + h, r * math.sin(t)] for r, h in (p[:2], q[:2])] for t in a]); d = q[1] - p[1], p[0] - q[0]
        m = malha_grade(g, [[[giros * i / lados, v(u)] for u in (p[2] if len(p) < 4 or p[3] is f else 1. - q[2], q[2])] for i in range(lados + 1)], TORRE)
        x, u, _, _ = m.partes[0]; n = np.cross(x[:, 1] - x[:, 0], x[:, 2] - x[:, 0]); c = x.mean(1); fora = np.stack([c[:, 0], np.zeros(len(c)), c[:, 2]], 1)
        fora = fora / (np.linalg.norm(fora, axis=1, keepdims=True) + 1e-9) * d[0]; fora[:, 1] = d[1]
        b = (n * fora).sum(1) > 0; x[b] = x[b][:, ::-1]; u[b] = u[b][:, ::-1]; o.junta(x, u, TORRE, liso)
    return o


def caixa(x0, x1, y0, y1, z0, z1, faixa=MURO, topo=0., v=(0., 1.)):
    """Caixa reta; topo > 0 poe uma ponta de piramide com essa altura em cima."""
    o = Malha(); c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2); a, b = [(faixa[0] + 1 + t * (faixa[1] - faixa[0] - 2)) / 512 for t in v]
    q = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    for (ax, az), (bx, bz) in zip(q, q[1:] + q[:1]):
        w = max(.02, math.hypot(bx - ax, bz - az) / 256)
        o.soma(malha_grade([[[ax, y0, az], [ax, y1, az]], [[bx, y0, bz], [bx, y1, bz]]], [[[0, b], [0, a]], [[w, b], [w, a]]], TORRE, c, False))
        if topo: o.junta(*_fora([[[ax, y1, az], [bx, y1, bz], [c[0], y1 + topo, c[2]]]], [[[0, .68], [w, .68], [w / 2, .51]]], c), TORRE, False)
    if not topo: o.soma(malha_grade([[[x0, y1, z0], [x0, y1, z1]], [[x1, y1, z0], [x1, y1, z1]]], [[[0, a], [0, a + .03]], [[.1, a], [.1, a + .03]]], TORRE, c, False))
    return o


def _fora(p, uv, centro):
    from modelo import para_fora
    p, uv = np.array(p, float), np.array(uv, float); k = para_fora(p, np.asarray(centro, float)); p[k] = p[k][:, ::-1]; uv[k] = uv[k][:, ::-1]; return p, uv


def arco(x, y, w, h, andar, para=1.):
    """Janela em ogiva virada para +z, com moldura de pedra: (malha da luz, malha da moldura). O pe no meio em (x, y, 0)."""
    f = np.array([(-.5, 0), (.5, 0), (.5, .62), (.3, .85), (0, 1), (-.3, .85), (-.5, .62)]); luz, pedra = Malha(), Malha()
    u0 = andar * 51 / 512; uv = np.stack([u0 + (.06 + .88 * (f[:, 0] + .5)) * 51 / 512, (510 - f[:, 1] * 92) / 512], 1)
    P = lambda s, z: np.stack([x + f[:, 0] * w * s, y + (f[:, 1] - .45) * h * (1 + (s - 1) * w / h) + .45 * h, np.full(7, z)], 1)
    d = P(1, 1.2); t = [(0, i, i + 1) for i in range(1, 6)]; luz.junta(*_fora([[d[i] for i in q] for q in t], [[uv[i] for i in q] for q in t], (x, y + h / 2, -99)), JANELA, False)
    a, b = P(1., 3.2), P(1.34, 3.2); c = P(1.4, -1)
    for i in range(7):
        j = (i + 1) % 7
        for p, q in ((a, b),) if i == 0 or andar > 2 else ((a, b), (b, c)): pedra.junta(*_fora([[p[i], q[i], q[j]], [p[i], q[j], p[j]]], [[[0, .376], [0, .398], [.05, .398]], [[0, .376], [.05, .398], [.05, .376]]], (x, y + h / 2, -99)), TORRE, False)
    return luz, pedra


def torreao(r, h, andar, lados=6):
    """Torreao fino: fuste, colar, telhado de duas quedas e uma ponta."""
    o = torno([(0, -r * 2.4, 1), (r * .8, -r * .5, .7), (r, 0, .6)], lados, MURO, 1.)
    o.soma(torno([(r, 0, 1), (r * .92, h, .1)], lados, MURO, 1.)).soma(torno([(r * .92, h, 1), (r * 1.3, h + r * .4, .6), (r * 1.3, h + r * .9, 0)], lados, FRISO, 1.))
    return o.soma(torno([(r * 1.42, h + r * .9, 1), (r * .62, h + r * 2.6, .45), (0, h + r * 5.6, 0)], lados, TELHA, 1.))


def terraco(r, y, dentro):
    """Plataforma saliente com misulas embaixo e ameias na beirada."""
    n = 16; o = torno([(dentro, y - 46, 1, ROCHA), (r * .97, y - 12, .2, FRISO), (r, y - 12, 1, FRISO), (r, y + 8, 0, FRISO), (r * .5, y + 9, .2, MURO)], n, FRISO, 4., fase=math.pi / n)
    for k in range(n):                                      # ameias
        t = math.tau * (k + .5) / n; q = r * .965; o.soma(caixa(-5, 5, 6, 27, -r * .11, r * .11, MURO, 0, (.1, .3)), (q * math.cos(t), y, q * math.sin(t)), giro=-math.degrees(t))
    return o


def botante(r0, y0, r1, y1, larg=9.):
    """Arcobotante no plano x-altura: arco que sobe do torreao (r0) ate a parede (r1)."""
    s = np.linspace(0, 1, 7); x = r0 + (r1 - r0) * s; cima = y0 + (y1 - y0) * np.sin(s * math.pi / 2) ** .9; baixo = cima - 14 - 34 * (2 * s - 1) ** 2; o = Malha()
    for k in range(6):
        for lado in (-larg, larg):
            g = [[[x[k + a], (baixo, cima)[b][k + a], lado] for b in (0, 1)] for a in (0, 1)]
            o.soma(malha_grade(g, [[[(k + a) * .06, .3 - .2 * b] for b in (0, 1)] for a in (0, 1)], TORRE, ((x[k] + x[k + 1]) / 2, cima[k] - 20, 0), False))
        for q, y in ((cima, 1), (baixo, -1)):
            g = [[[x[k + a], q[k + a], lado] for lado in (-larg, larg)] for a in (0, 1)]
            o.soma(malha_grade(g, [[[(k + a) * .06, .38 + .06 * b] for b in (0, 1)] for a in (0, 1)], TORRE, ((x[k] + x[k + 1]) / 2, cima[k] - 20, 0), False))
    return o


def rocha(r, fundo, semente, lados=18):
    """A raiz de pedra que a torre trouxe do chao: quinas vivas, tres pontas."""
    g = np.random.default_rng(semente); a = np.linspace(0, math.tau, lados + 1); niv = [(1, 0), (1.05, -.05), (.97, -.16), (.8, -.3), (.66, -.46), (.42, -.66), (.2, -.86), (.02, -1)]; pts = []
    for k, (q, h) in enumerate(niv):
        j = 1 + (.3 if k > 1 else .08) * (g.random(lados) - .5); d = (.1 if 0 < k < 7 else 0) * (g.random(lados) - .5); j, d = np.r_[j, j[0]], np.r_[d, d[0]]
        w = 1 + .2 * np.cos(3 * a + .6) * min(1, -h * 2.2); pts.append([[r * q * j[i] * w[i] * math.cos(t), fundo * (h * (1 + .18 * math.cos(3 * t + .6)) + d[i]), r * q * j[i] * w[i] * math.sin(t)] for i, t in enumerate(a)])
    v = lambda k: (352 + 2 + 60 * (k % 2)) / 512
    o = Malha()
    for k in range(len(niv) - 1): o.soma(malha_grade(pts[k:k + 2], [[[6. * i / lados, v(k + b)] for i in range(lados + 1)] for b in (0, 1)], TORRE, (0, -fundo * .35, 0), False))
    return o


ALTURAS = [150, 124, 118, 128, 112, 108, 118, 102, 96, 92]
RAIOS = [236, 206, 192, 178, 158, 147, 136, 116, 106, 96]


def torre(chao, cristal, halo, anel, luz, ouro):
    """chao: o gramado da ilha; o resto e desta pagina. A torre olha para oeste, para a cidade."""
    corpo, cima, vidro = Malha(), Malha(), Malha(); R = 430; y = 26.; oito = math.pi / 8; tetos = []
    corpo.soma(rocha(R, 640, 5)).soma(chao)
    corpo.soma(torno([(R * .78, -8, 1, FRISO), (R * .76, 12, .5, FRISO), (R * .68, 13, .4, FRISO), (R * .67, 26, 0, FRISO), (R * .3, 26, .2, FRISO)], 16, FRISO, 6., fase=math.pi / 16))
    for i, (h, r) in enumerate(zip(ALTURAS, RAIOS)):
        o = corpo if i < 5 else cima; r2 = r * .955; fr = 16 if i < 6 else 12
        o.soma(torno([(r * 1.05, y, 1), (r * 1.05, y + 10, .9), (r, y + 16, .86), (r2, y + h - fr, .04)], 8, MURO, 4. if i < 5 else 2., fase=oito))
        o.soma(torno([(r2, y + h - fr, 1), (r2 * 1.07, y + h - fr * .6, .75), (r2 * 1.07, y + h, 0), (r2 * .6, y + h + 2, .1)], 8, FRISO, 4., fase=oito))
        meio = r * math.cos(oito); inclina = (r - r2) * math.cos(oito) / (h - fr - 16); lado = 2 * r * math.sin(oito); n = 2 if i < 7 else 1
        for k in range(8):
            giro = 45. * k; t = math.radians(giro)
            for j in range(n):                              # janelas: +z da peca vira para fora
                if i == 0 and k == 6: continue              # ali fica o portao
                w = lado * (.17 if n == 2 else .3); a = h * (.56 if n == 2 else .6); l, m = arco((j - (n - 1) / 2) * lado * .42, 0, w, a, i); c = (0, y + h * .23, meio - inclina * (h * .23 + a * .5 - 16))
                vidro.soma(Malha().soma(l, c), giro=giro); o.soma(Malha().soma(m, c), giro=giro)
            t2 = t + oito; q = r * 1.0                       # contraforte em cada quina, com pinaculo
            o.soma(caixa(-r * .05 - 3, r * .05 + 3, y, y + h * .93, -r * .045 - 3, r * .045 + 3, MURO, h * .2 + 12, (.05, .95)), (q * math.cos(t2), 0, q * math.sin(t2)), giro=-math.degrees(t2))
        y += h
        if i in (0, 3, 6):                                  # terracos, com torreoes em volta
            fora = {0: 312, 3: 232, 6: 176}[i]; o.soma(terraco(fora, y, r2)); m = {0: 8, 3: 8, 6: 4}[i]; z = {0: 25, 3: 18, 6: 14}[i]
            for k in range(m):
                t = math.tau * (k + .5) / m; g = {0: 132, 3: 104, 6: 84}[i]; o.soma(torreao(z, g, i), (fora * .93 * math.cos(t), y, fora * .93 * math.sin(t)))
                if i < 6: o.soma(botante(fora * .93 - z * .6, y + g * .6, RAIOS[i + 2] * .98, y + ALTURAS[i + 1] + ALTURAS[i + 2] * .5, 7 if i else 9), giro=-math.degrees(t))
            y += 8
    # coroa: lanterna de oito colunas, telhado agudo e quatro garras em volta do cristal
    r = RAIOS[-1] * .8; cima.soma(torno([(r, y, 1), (r * .96, y + 16, 0), (r * .3, y + 17, .2)], 8, FRISO, 3., fase=oito))
    for k in range(8):
        t = math.tau * k / 8 + oito; cima.soma(caixa(-5, 5, y + 14, y + 92, -5, 5, MURO), (r * .84 * math.cos(t), 0, r * .84 * math.sin(t)), giro=-math.degrees(t))
    vidro.soma(_nucleo(r * .42, y + 17, y + 92))
    cima.soma(torno([(r * .5, y + 91, 1, FRISO), (r * 1.08, y + 92, .8, FRISO), (r * 1.08, y + 106, 0, FRISO)], 8, FRISO, 3., fase=oito)).soma(torno([(r * 1.14, y + 106, 1), (r * .5, y + 166, .5), (r * .2, y + 232, .1), (0, y + 236, 0)], 8, TELHA, 2., fase=oito))
    for k in range(4): cima.soma(_garra(r, y + 100), giro=90 * k + 45)
    alto = y + 262
    # portao a oeste, com escada que desce ate a beirada e um resto de ponte
    l, m = arco(0, 0, 92, 124, 0); g = (0, 26, RAIOS[0] * math.cos(oito) * 1.05 + 6); porta = Malha().soma(m, g); vidro.soma(Malha().soma(l, g), giro=-90)
    for x in (-66, 66): porta.soma(caixa(x - 13, x + 13, 0, 168, 208, 262, MURO, 58))
    for k in range(7): porta.soma(caixa(-54, 54, -10, 26 - 4 * k, 240 + 24 * k, 264 + 24 * k, FRISO, 0, (0., .3)))
    for k in range(5): porta.soma(caixa(-40 + 3 * k, 40 - 4 * k, -26, -4, 408 + 42 * k + (0 if k < 3 else 9 * k), 448 + 42 * k + (0 if k < 3 else 9 * k), MURO, 0, (.2, .5)))
    corpo.soma(porta, giro=-90)
    c = (LUGAR[0], LUGAR[1] + 40, LUGAR[2]); em = lambda d: (c[0], c[1] + d, c[2])
    pecas = [Objeto(p, c) for m in (corpo, cima, vidro) for p in _reparte(m)] + [ Objeto(cristal, em(alto), ((0, 1, 0), 2), (10, 4, 0)), Objeto(halo, em(alto + 75), None, (10, 4, 0))]
    for k, (q, h) in enumerate(((322, 560), (250, 985))):
        t = .13 * (-1) ** k; pecas.append(Objeto(anel(q).vira([[math.cos(t), math.sin(t), 0], [-math.sin(t), math.cos(t), 0], [0, 0, 1]]), em(h), ((0, 1, 0), (-1) ** k)))
    for k in range(7):                                      # lascas da rocha que ficaram flutuando em volta
        t = k * 2.4 + .5; q = 520 + 70 * (k % 3); s = 26 + 13 * (k % 4); pecas.append(Objeto(rocha(s, s * 2.2, 40 + k, 8).soma(torno([(s * 1.02, 0, .5), (0, 5, .5)], 8, ROCHA)), (c[0] + q * math.cos(t), c[1] - 60 + 95 * k * (.4 if k % 2 else 1), c[2] + q * math.sin(t)), None, (12, 3, k / 7)))
    return pecas


def _reparte(m, limite=2800):
    """Divide em objetos menores: um so guarda no maximo 10000 pontos."""
    out = [Malha()]
    for p in m.partes:
        if out[-1].faces() + len(p[0]) > limite: out.append(Malha())
        out[-1].partes.append(p)
    return out


def _nucleo(r, y0, y1):
    """Luz dentro da lanterna do alto."""
    a = np.linspace(0, math.tau, 7); u = (8 * 51 + 28) / 512
    return malha_grade([[[r * math.cos(t), y, r * math.sin(t)] for y in (y0, y1)] for t in a], [[[u, .92], [u, .9]] for _ in a], JANELA, (0, (y0 + y1) / 2, 0), False)


def _garra(r, y):
    """Uma das quatro garras curvas que seguram o cristal."""
    s = np.linspace(0, 1, 7); x = r * (1.0 + 1.05 * np.sin(s * math.pi * .78)); h = y + 250 * s; e = 15 * (1 - s) ** .7 + .5; o = Malha()
    for k in range(6):
        q = [[(x[k + a] + u * e[k + a], h[k + a] - u * e[k + a] * .3, w * e[k + a] * .7) for u, w in ((1, 0), (0, 1), (-1, 0), (0, -1), (1, 0))] for a in (0, 1)]
        o.soma(malha_grade(q, [[[.08 * j, .378 + .1 * a] for j in range(5)] for a in (0, 1)], TORRE, ((x[k] + x[k + 1]) / 2, (h[k] + h[k + 1]) / 2, 0), False))
    return o


def mural():
    """Pedestal baixo, de oito lados, para o cristal do Mural (o NPC mural-torre), que abre os nomes. Menor que uma pessoa: nao tapa a paisagem."""
    p = [(30, 0, .99), (30, 5, .93), (24, 5, .9), (24, 10, .85), (15, 12, .8), (14, 15, .245), (14, 25, .01), (15, 27, .3), (19, 29, .34), (19, 33, .4), (0, 34, .6)]
    return [Objeto(volta(p, 0, 8, 1, mat=MURAL), LUGAR_MURAL)]
