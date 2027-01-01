"""Neon de Ricarten e Pillai (multiverso.md): contorno dos telhados, fios de luz nos varais e letreiros.

Tudo e luz somada: de noite acende forte e de dia quase some na claridade. Nada aqui colide nem muda o servidor.
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from modelo import Mat, Malha, Objeto, Mapa, malha_grade, DATA
import vida

PASTA = os.path.join(DATA, 'Field', 'Ricarten')
CIANO, ROSA = 0, 1
CORES = ((40, 215, 255), (255, 50, 185), (255, 150, 44), (44, 236, 168))
NEON = Mat('field\\ricarten\\mv_neon.bmp', dois=True, soma=True, aceso=True)
NEON_PI = Mat('field\\ricarten\\mv_neon_pi.bmp', dois=True, soma=True, aceso=True)      # Pillai: ambar e verde-agua
LETRA = Mat('field\\ricarten\\mv_letreiros.bmp', soma=True, aceso=True)
FUNDO = Mat('field\\ricarten\\mv_fundo.bmp', dois=True, aceso=True, vazado=True)
NOMES = [('RICARTEN', 0), ('ARMAZÉM', 1), ('POÇÕES', 0), ('FORJA', 1), ('ALQUIMIA', 0), ('MONTARIAS', 1), ('REFÚGIO', 0), ('PILLAI', 2)]


def textura():
    # fio: uma faixa por cor, com o miolo quase branco e a borda sumindo
    v = np.abs(np.linspace(-1, 1, 64))[:, None, None]
    for nome, cores in (('mv_neon', CORES[:2]), ('mv_neon_pi', CORES[2:])):
        a = np.zeros((64, 64, 3))
        for i, c in enumerate(cores):
            brilho = np.exp(-(v / .45) ** 2) * np.array(c) * .75 + np.exp(-(v / .13) ** 2) * 190
            a[:, i * 32:i * 32 + 32] = brilho
        Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(os.path.join(PASTA, nome + '.bmp'))
    fonte = next(f for f in ('/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf', '/usr/share/fonts/truetype/liberation/LiberationSerif-Bold.ttf') if os.path.exists(f))
    f = ImageFont.truetype(fonte, 42)
    atlas = Image.new('RGB', (512, 512))
    for i, (nome, c) in enumerate(NOMES):
        m = Image.new('L', (512, 64)); d = ImageDraw.Draw(m)
        d.text((256, 33), nome, font=f, fill=255, anchor='mm')
        for x, s in ((6, 1), (505, -1)):
            d.line([(x + s * 40, 5), (x, 5), (x, 58), (x + s * 40, 58)], fill=255, width=4)
        halo = m.filter(ImageFilter.GaussianBlur(5))
        linha = Image.composite(Image.new('RGB', m.size, (225, 245, 255)), Image.merge('RGB', [halo.point(lambda p, k=k: min(255, int(p * k / 160))) for k in CORES[c]]), m)
        atlas.paste(linha, (0, i * 64))
    atlas.save(os.path.join(PASTA, 'mv_letreiros.bmp'))
    Image.new('RGB', (16, 16), (6, 8, 30)).save(os.path.join(PASTA, 'mv_fundo.bmp'))


def fio(a, b, cor, larg, mat=NEON):
    """Dois planos cruzados ao longo do trecho a-b."""
    a, b = np.array(a, float), np.array(b, float)
    t = (b - a) / np.linalg.norm(b - a)
    u = np.cross(t, (0, 1, 0))
    u = np.array((1., 0, 0)) if np.linalg.norm(u) < 1e-3 else u / np.linalg.norm(u)
    o = Malha()
    x = .25 + .5 * cor
    for s in (u, np.cross(t, u)):
        s = s * larg / 2
        o.soma(malha_grade([[a - s, a + s], [b - s, b + s]], [[[x, 0], [x, 1]], [[x, 0], [x, 1]]], mat))
    return o


def arestas(m, texturas, minimo, quantas):
    """As beiradas mais compridas das faces com essas texturas: onde o telhado acaba."""
    quer = [i for i, mat in enumerate(m.mat) if mat[0] and mat[0].lower().split('\\')[-1] in texturas]
    tri = m.p[np.isin(m.m, quer)]
    vistas = {}
    for t in tri:
        for k in range(3):
            p, q = t[k], t[(k + 1) % 3]
            chave = tuple(sorted((tuple(np.round(p / 3).astype(int)), tuple(np.round(q / 3).astype(int)))))
            vistas.setdefault(chave, []).append((p, q))
    bordas = []
    for v in vistas.values():
        p, q = v[0]
        d = np.linalg.norm(q - p)
        if len(v) == 1 and d >= minimo and abs(q[1] - p[1]) < .8 * d:
            bordas.append((d, p, q))
    bordas.sort(key=lambda b: -b[0])
    return [(p, q) for _, p, q in bordas[:quantas]]


def letreiro(nome, x, y, z, larg, giro=None):
    """Placa com o nome, legivel dos dois lados."""
    i = [n for n, _ in NOMES].index(nome)
    v0, v1 = i / 8 + .002, (i + 1) / 8 - .002
    a, h = larg / 2, larg / 16
    o = Malha()
    for lado in (1, -1):        # lado = para onde a face olha, em z
        g = [[[s * a * lado, h, lado], [s * a * lado, -h, lado]] for s in (1, -1)]
        uv = [[[u, v0], [u, v1]] for u in (0, 1)]
        o.soma(malha_grade(g, uv, LETRA, (0, 0, -30 * lado)))
    fundo = [[[s * a, h * 1.15, 0], [s * a, -h * 1.15, 0]] for s in (-1, 1)]
    o.soma(malha_grade(fundo, [[[0, 0], [0, 1]], [[1, 0], [1, 1]]], FUNDO))
    return [Objeto(o, (x, y, z), giro, (3, 4, x % 1000 / 1000))]


def _lotes(fios, bairro=700, mat=NEON):
    """Junta os fios por bairro, cada parte com o centro no meio dos seus fios. O jogo corta peca por peca pela
    distancia do centro ate a camera (TestRotate, smObj3d.cpp): com um centro so para a cidade toda, o neon inteiro
    sumia longe dele, e no grafico leve quase nunca aparecia."""
    grupos = {}
    for f in fios:
        m = (np.array(f[0], float) + np.array(f[1], float)) / 2
        grupos.setdefault((int(m[0] // bairro), int(m[2] // bairro)), []).append(f)
    saida = []
    for _, g in sorted(grupos.items()):
        for k in range(0, len(g), 150):         # abaixo do limite de pontos do jogo
            parte = g[k:k + 150]
            pontos = np.array([p for f in parte for p in f[:2]], float)
            base = np.round((pontos.min(0) + pontos.max(0)) / 2)
            o = Malha()
            for a, b, cor, larg in parte:
                o.soma(fio(a - base, b - base, cor, larg, mat))
            saida.append(Objeto(o, tuple(base)))
    return saida


def _curva(a, b, cai, n=14):
    a, b = np.array(a, float), np.array(b, float)
    return [a + (b - a) * t - (0, cai * 4 * t * (1 - t), 0) for t in np.linspace(0, 1, n + 1)]


def luzes(fios, letreiros, pontos=()):
    """A luz que os fios, os letreiros e as lanternas jogam na cidade (NoiteNeon.h do jogo): uma por trecho de uns 260 passos."""
    grupos = {}
    for a, b, cor, _ in fios:
        a, b = np.array(a, float), np.array(b, float)
        m = (a + b) / 2
        grupos.setdefault((int(m[0] // 260), int(m[2] // 260), cor), []).append((m, np.linalg.norm(b - a)))
    linhas = []
    for (_, _, cor), g in sorted(grupos.items()):
        peso = np.array([p for _, p in g])
        x, y, z = (np.array([m for m, _ in g]) * peso[:, None]).sum(0) / peso.sum()
        linhas.append((x, y - 60, z, 400, cor, min(70, 22 + peso.sum() / 9)))
    for x, y, z, larg, cor in letreiros:
        linhas.append((x, y - 50, z, 260 + larg / 2, cor, 75))
    linhas += pontos
    return linhas


def grava_luzes(ricarten, pillai, navisko):
    with open(os.path.join(DATA, '..', '[project]', 'src', 'NoiteNeonLuzes.h'), 'w', newline='\n') as f:
        f.write('// made by tools/multiverso/multiverso.py: the light of the roof tubes, strings, lanterns and signs of the three cities\n')
        for nome, l in (('', ricarten), ('Pi', pillai), ('Na', navisko)):
            f.write('static const NeonLuz s_NeonLuzes%s[] = {\n' % nome)
            for v in l:
                f.write('\t{ %s },\n' % ', '.join(str(int(round(x))) for x in v))
            f.write('};\n')


def ricarten():
    m = Mapa('Ricarten/village-2.smd')
    fios = []
    bordas = arestas(m, {'roof_topline.bmp', 'roof_line02.bmp', 'roof_line.bmp', 'tem_roof_w_b.bmp', 'tem_roof_w.bmp'}, 45, 260)
    for i, (p, q) in enumerate(bordas):
        fios.append((p + (0, 3, 0), q + (0, 3, 0), int(p[0] // 400 + p[2] // 400) % 2, 9))
    # os varais de tools/multiverso/vida.py ganham um fio de luz por cima
    for i, (a, b, y, cai) in enumerate((((2393, -18162), (2815, -18162), 352, 34), ((2457, -18566), (2751, -18566), 446, 26),
                                        ((1637, -19080), (1898, -19080), 343, 22), ((-477, -16936), (-477, -17346), 321, 32),
                                        ((2290, -15697), (2548, -15697), 272, 20))):
        c = _curva((a[0], y + 3, a[1]), (b[0], y + 3, b[1]), cai)
        fios += [(c[k], c[k + 1], i % 2, 8) for k in range(len(c) - 1)]
        for k, p in enumerate((c[0], c[-1])):       # tubo nos postes
            fios.append((p, p - (0, 90, 0), (i + k) % 2, 10))
    o = _lotes(fios)
    placas = []
    # letreiros em cima de quem atende (lugares do village-2.ase.spc e de tools/cidades/npc_cidades.py)
    for nome, x, z, chao, larg in (('ARMAZÉM', -102, -17155, 205, 120), ('POÇÕES', -301, -18058, 152, 110), ('FORJA', 2332, -17740, 211, 100),
                                   ('FORJA', -995, -17348, 179, 100), ('ALQUIMIA', -736, -16552, 219, 120), ('MONTARIAS', 445, -17020, 206, 130),
                                   ('REFÚGIO', 835, -19290, 208, 120)):
        o += letreiro(nome, x, chao + 115, z, larg * .7)
        placas.append((x, chao + 115, z, larg * .7, dict(NOMES)[nome]))
    o += letreiro('RICARTEN', 734, 960, -20760, 520)      # em cima do portal do altar
    placas.append((734, 960, -20760, 520, 0))
    return o, luzes(fios, placas)


def pillai():
    m = Mapa('forever-fall/pilai.smd')
    fios = []
    bordas = arestas(m, {'blue_roof_1.bmp', 'blue_roof.bmp', 'rooftile.bmp', 'rooftile_green.bmp', 'roof_s.bmp', 'tileroof.bmp', 'chimney_roof.bmp'}, 45, 260)
    for p, q in bordas:
        fios.append((p + (0, 3, 0), q + (0, 3, 0), int(p[0] // 400 + p[2] // 400) % 2, 9))
    # Pillai tem pouco telhado na praca: uma roda de postes de luz com varais em volta da coluna central
    cantos = []
    for k in range(8):
        a = np.pi / 8 + k * np.pi / 4
        x, z = 2149 + 520 * np.cos(a), 75713 + 520 * np.sin(a)
        chao = float(m.chao(x, z))
        topo = np.array((x, chao + 135, z))
        fios.append((np.array((x, chao + 3, z)), topo, k % 2, 11))
        cantos.append(topo)
    for k in range(8):
        c = _curva(cantos[k], cantos[(k + 1) % 8], 30, 10)
        fios += [(c[i], c[i + 1], k % 2, 9) for i in range(len(c) - 1)]
    o = _lotes(fios, mat=NEON_PI)
    alto = float(m.chao(2149, 75200)) + 230
    o += letreiro('PILLAI', 2149, alto - 30, 76200, 260)     # sobre o varal, na entrada da praca
    # em Pillai a cor 0 da cidade e ambar e a 2 e verde-agua (CidadeMagica.h): os fios sao 0 e 1
    l = [(x, y, z, r, 2 if c else 0, f) for x, y, z, r, c, f in luzes(fios, [(2149, alto - 30, 76200, 260, 0)])]
    return o, l
