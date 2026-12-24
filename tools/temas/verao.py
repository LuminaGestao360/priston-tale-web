"""Piscina do Verao na fonte grande de Ricarten: grava data/Field/Ricarten/verao_*.smd.

As pinturas (pool_*) ja vinham com o jogo, sem modelo 3D que as usasse. Rode de novo depois de mudar algo:
    python tools/temas/verao.py
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from smdw import Cena, Malha, boia, caixa, inflado, tubo

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SAIDA = os.path.join(RAIZ, "data", "Field", "Ricarten")

TUBO, BICHO, MADEIRA, PANO = "pool_tube01.tga", "pool_tube02_a.tga", "pool_chair02.bmp", "pool_chair03.bmp"
AGUA = 102
PAU = (0.82, 0.30, 0.89, 0.97)      # ripa clara
TABUAS = (0.02, 0.02, 0.64, 0.40)
FERRO = (0.92, 0.05, 0.98, 0.95)
CORDA = (0.02, 0.887, 0.30, 0.893)


def boia_azul(r=30):
    m = Malha()
    boia(m, TUBO, r, r * 0.33, (0.687, 0.215), 0.222)
    return m


def boia_vermelha(r=30):
    m = Malha()
    boia(m, TUBO, r, r * 0.33, (0.640, 0.655), 0.232)
    return m


def flamingo():
    m = Malha()
    boia(m, BICHO, 40, 14, None, None, voltas=22, lados=10, plano=(0.03, 0.15, 0.118, 0.30))
    # pescoco em S: sai da frente da boia, sobe e curva para a cabeca
    cam = [(-27, 0, 6), (-37, 0, 16), (-41, 0, 29), (-36, 0, 42), (-28, 0, 53), (-25, 0, 64), (-29, 0, 74), (-37, 0, 79)]
    tubo(m, BICHO, cam, [12, 11, 9.5, 8.5, 8, 8, 8, 6], (0.27, 0.42, 0.44, 0.44), lados=10, liso=2)
    cabeca = Malha()
    bico = [(0.375, 0.180), (0.360, 0.235), (0.320, 0.255), (0.290, 0.300), (0.294, 0.362), (0.235, 0.335), (0.185, 0.290),
            (0.166, 0.235), (0.172, 0.195), (0.190, 0.180), (0.222, 0.143), (0.262, 0.122), (0.310, 0.116), (0.350, 0.135)]
    inflado(cabeca, BICHO, bico, (0.272, 0.205), 150, 8, liso=3)
    m.junta(cabeca, (-41, 0, 77))
    # rabo
    rabo = Malha()
    inflado(rabo, BICHO, [(0.05 + 0.10 * a, 0.30 + 0.12 * b) for a, b in
                          ((0, 1), (0.1, .6), (.35, .3), (.7, .05), (1, 0), (.95, .4), (.75, .8), (.5, 1))], (0.105, 0.365), 220, 7, liso=4)
    m.junta(rabo, (38, 0, 18))
    return m


def pato():
    m = Malha()
    boia(m, BICHO, 34, 13, None, None, voltas=20, lados=10, plano=(0.03, 0.52, 0.12, 0.58))
    tubo(m, BICHO, [(-22, 0, 6), (-25, 0, 16), (-25, 0, 26)], [13, 11, 10], (0.03, 0.52, 0.12, 0.58), lados=10, liso=2)
    cabeca = Malha()
    rosto = [(0.215, 0.790), (0.220, 0.840), (0.200, 0.890), (0.160, 0.925), (0.100, 0.922), (0.062, 0.922), (0.018, 0.905),
             (0.003, 0.865), (0.030, 0.822), (0.062, 0.820), (0.085, 0.775), (0.130, 0.748), (0.180, 0.757)]
    inflado(cabeca, BICHO, rosto, (0.115, 0.845), 190, 13, liso=3)
    m.junta(cabeca, (-27, 0, 38))
    rabo = Malha()
    inflado(rabo, BICHO, [(0.02, 0.60), (0.03, 0.55), (0.07, 0.52), (0.12, 0.51), (0.115, 0.56), (0.08, 0.60)], (0.07, 0.56), 200, 6, liso=4)
    m.junta(rabo, (33, 0, 13))
    return m


def prancha(amarela=False):
    """Prancha em pe, fincada: 80 de altura."""
    m = Malha()
    c, hw = (0.272, 0.072) if amarela else (0.107, 0.072)
    cont = []
    for i in range(20):
        a = 2 * math.pi * i / 20
        s, k = math.sin(a), math.cos(a)
        cont.append((c + hw * math.copysign(abs(k) ** 0.75, k), 0.285 - 0.275 * s))
    inflado(m, TUBO, cont, (c, 0.285), 150, 2.2, liso=1)
    return m


def guarda_sol(alt=88, raio=44):
    m = Malha()
    tubo(m, MADEIRA, [(0, 0, 0), (0, 0, alt + 3)], [1.8, 1.4], FERRO, lados=6)
    n = 8
    for i in range(n):
        a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        P = lambda r, ang, z: (r * math.cos(ang), r * math.sin(ang), z)
        topo = ((0, 0, alt), (0.757, 0.012))
        am, bm = (P(raio * .55, a, alt - 9), (0.632, 0.315)), (P(raio * .55, b, alt - 9), (0.880, 0.315))
        ab, bb = (P(raio, a, alt - 24), (0.522, 0.600)), (P(raio, b, alt - 24), (0.992, 0.600))
        af, bf = (P(raio * 1.0, a, alt - 31), (0.522, 0.668)), (P(raio * 1.0, b, alt - 31), (0.990, 0.668))
        m.tri(BICHO, topo, am, bm)
        m.quad(BICHO, am, ab, bb, bm)
        m.quad(BICHO, ab, af, bf, bb)
    return m


def espreguicadeira():
    """Assento de 44 virado para -y, encosto em +y; 20 de largura."""
    m = Malha()
    L = 10
    for x in (-L, L - 2):
        caixa(m, MADEIRA, x, x + 2, -26, 14, 11, 14, PAU, True)
        for y in (-24, 11):
            caixa(m, MADEIRA, x, x + 2, y, y + 2.4, 0, 11, PAU)
    pano = (0.015, 0.03, 0.340, 0.75)
    for z, liso in ((14.6, 0),):
        m.quad(PANO, ((-L, -26, z), (pano[0], pano[3])), ((L, -26, z), (pano[2], pano[3])),
               ((L, 8, z), (pano[2], 0.30)), ((-L, 8, z), (pano[0], 0.30)))
        m.quad(PANO, ((-L, 8, z), (pano[0], 0.30)), ((L, 8, z), (pano[2], 0.30)),
               ((L, 24, z + 21), (pano[2], pano[1])), ((-L, 24, z + 21), (pano[0], pano[1])))
    for x in (-L - .5, L - 1.5):    # ripas do encosto
        e = Malha()
        caixa(e, MADEIRA, x, x + 2, 0, 27, -2.2, -0.2, PAU, True)
        m.junta(e, (0, 8, 14.6), inclina=52.7)
    return m


def salva_vidas():
    """Cadeira alta do salva-vidas, com a boia pendurada. Olha para -y."""
    m = Malha()
    for x in (-15, 12):
        for y in (-13, 10):
            caixa(m, MADEIRA, x, x + 3, y, y + 3, -20, 62 if y < 0 else 92, PAU)
    for z in (10, 24, 38):          # degraus
        caixa(m, MADEIRA, -12, 12, -13, -10.5, z, z + 2.5, PAU, True)
    caixa(m, MADEIRA, -17, 17, -15, 15, 52, 55, TABUAS, True)
    caixa(m, MADEIRA, -12, 12, 11, 13, 60, 90, TABUAS, True)
    for x in (-15, 12):
        caixa(m, MADEIRA, x, x + 3, -13, 10, 62, 64.5, PAU, True)
    # boia na frente, abaixo do assento
    r, y = 12, -14.6
    c, k = (0.247, 0.740), 0.232 / r
    n = 20
    for i in range(n):
        a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        P = lambda q, an, yy: ((q * math.cos(an), yy, 37 + q * math.sin(an)), (c[0] + q * math.cos(an) * k, c[1] - q * math.sin(an) * k))
        for (r0, y0), (r1, y1) in (((r, y), (r * .72, y - 3)), ((r * .72, y - 3), (r * .40, y))):
            m.quad(MADEIRA, P(r0, a, y0), P(r0, b, y0), P(r1, b, y1), P(r1, a, y1))
    return m


def deque(x0, x1, y0, y1, topo, base):
    m = Malha()
    nx, ny = max(1, round((x1 - x0) / 60)), max(1, round((y1 - y0) / 60))
    for i in range(nx):
        for j in range(ny):
            a, b = x0 + (x1 - x0) * i / nx, x0 + (x1 - x0) * (i + 1) / nx
            c, d = y0 + (y1 - y0) * j / ny, y0 + (y1 - y0) * (j + 1) / ny
            u0, v0, u1, v1 = TABUAS
            m.quad(MADEIRA, ((a, c, topo), (u0, v1)), ((b, c, topo), (u1, v1)), ((b, d, topo), (u1, v0)), ((a, d, topo), (u0, v0)))
    caixa(m, MADEIRA, x0 - 1, x1 + 1, y0 - 1, y1 + 1, base, topo - 0.4, PAU)
    return m


def bandeirinhas(a, b, barriga=14, alt=15):
    """Varal entre dois pontos; a pintura tem 12 bandeiras em 1,0 de largura."""
    m = Malha()
    dx, dy, dz = (b[i] - a[i] for i in range(3))
    comp = math.hypot(dx, dy)
    n = max(4, round(comp / 22))
    voltas = max(1, round(comp / (alt * 8)))
    for i in range(n):
        q = []
        for t in (i / n, (i + 1) / n):
            z = a[2] + dz * t - barriga * 4 * t * (1 - t)
            q.append((a[0] + dx * t, a[1] + dy * t, z, t * voltas))
        (x0, y0, z0, u0), (x1, y1, z1, u1) = q
        m.quad(TUBO, ((x0, y0, z0 - alt), (u0, 0.985)), ((x1, y1, z1 - alt), (u1, 0.985)),
               ((x1, y1, z1), (u1, 0.886)), ((x0, y0, z0), (u0, 0.886)))
    return m


def mastro(alt):
    m = Malha()
    tubo(m, MADEIRA, [(0, 0, 0), (0, 0, alt)], [2.4, 1.8], PAU, lados=6)
    return m


def solta(cena, nome, pos, malha, giro=0):
    cena.objeto(nome, pos, Malha().junta(malha, giro=giro))


def agua():
    """O que boia na piscina: cada peca sobe, desce e passeia um pouco, fora de passo com as outras."""
    c = Cena()
    for nome, x, z, giro, malha, bal in (
        ("flamingo", 2300, -16610, 60, flamingo(), (2.2, 4.0, 0.0, 5, 3)),
        ("pato", 2540, -16640, 130, pato(), (2.0, 4.0, 0.35, 4, 4)),
        ("azul1", 2415, -16580, 15, boia_azul(), (1.8, 4.0, 0.6, 6, 3)),
        ("azul2", 2620, -16570, 50, boia_azul(26), (1.8, 4.0, 0.15, 3, 5)),
        ("verm1", 2215, -16560, 30, boia_vermelha(27), (1.8, 4.0, 0.8, 4, 3)),
        ("verm2", 2335, -16740, 80, boia_vermelha(), (1.8, 4.0, 0.45, 5, 4)),
    ):
        c.objeto(nome, (x, z, AGUA + 3), Malha().junta(malha, giro=giro), bal)
    return c


def beira():
    """Os deques dos dois lados da agua, com cadeiras, guarda-sois, pranchas e o salva-vidas."""
    c = Cena()
    for lado, x0, x1 in (("o", 2006, 2136), ("l", 2712, 2842)):
        d = 172
        meio = (x0 + x1) / 2
        c.objeto("deque_" + lado, (meio, -16555, 0), deque(x0 - meio, x1 - meio, -42, 48, d, 96))
        dentro = 1 if lado == "o" else -1        # para que lado fica a agua
        for i, off in enumerate((-34, 34)):
            solta(c, "cad_%s%d" % (lado, i), (meio + off, -16556, d), espreguicadeira(), 8 * dentro * (1 if i else -1))
        solta(c, "sol_" + lado, (meio, -16534, d), guarda_sol(), 10)
        solta(c, "pr1_" + lado, (meio - 58 * dentro, -16590, d + 40), prancha(lado == "o"), 20 * dentro)
    solta(c, "pr2", (2026, -16584, 212), prancha(False), -15)
    solta(c, "salva", (2735, -16620, 122), salva_vidas(), -60)
    return c


def praca():
    """Os dois cantos da praca, encostados na mureta: fora do caminho de quem passa."""
    c = Cena()
    for lado, x, s in (("o", 2024, 1), ("l", 2828, -1)):
        solta(c, "psol_" + lado, (x, -16380, 141), guarda_sol(92, 46), 0)
        solta(c, "pcad1_" + lado, (x - 24, -16372, 141), espreguicadeira(), 180 + 12 * s)
        solta(c, "pcad2_" + lado, (x + 24, -16372, 141), espreguicadeira(), 180 - 4 * s)
        solta(c, "pboia_" + lado, (x + 52 * s, -16412, 151), boia_azul(17) if s > 0 else boia_vermelha(17))
    return c


def varais():
    """Bandeirinhas por cima da mureta e atravessando a agua."""
    c = Cena()
    pes = [(2000, -16462, 175), (2160, -16462, 175), (2318, -16462, 175), (2522, -16462, 175), (2680, -16462, 175), (2840, -16462, 175)]
    topo = 270
    for i, (x, y, z) in enumerate(pes):
        solta(c, "mastro%d" % i, (x, y, z), mastro(topo - z))
    pares = [(0, 1), (1, 2), (2, 3), (3, 4), (4, 5)]
    for i, (a, b) in enumerate(pares):
        xa, ya, _ = pes[a]
        v = bandeirinhas((0, 0, 0), (pes[b][0] - xa, pes[b][1] - ya, 0), 20 if b - a == 1 and i != 2 else 34)
        c.objeto("varal%d" % i, (xa, ya, topo - 2), v)
    return c


CENAS = {"verao_agua": agua, "verao_beira": beira, "verao_praca": praca, "verao_varais": varais}

if __name__ == "__main__":
    for nome, faz in CENAS.items():
        destino = os.path.join(SAIDA, nome + ".smd")
        cena = faz()
        cena.gravar(destino)
        print(nome, len(cena.objs), "pecas,", sum(len(o[2].t) for o in cena.objs), "triangulos,", os.path.getsize(destino), "bytes")
