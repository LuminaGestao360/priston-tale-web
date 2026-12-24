"""Grava enfeites de cidade como modelos do jogo (.smd, "SMD Model data Ver 0.62").

O jogo desenha cada arquivo como desenha os v-ani de Ricarten (smSTAGE_OBJECT): sem colisao, com a luz do mapa.
Eixos: x = leste, y = z do mapa (norte), z = altura. Medidas em unidades do mapa (um personagem tem uns 50).

    c = Cena()
    c.objeto("boia", (2300, -16600, 102), malha, balanco=(4, 3.0, 0.2))   # sobe e desce 4, a cada 3 s
    c.gravar("saida.smd")
"""
import math
import struct

import numpy as np

TICKS = 2000            # quadros por segundo (smStgObj.cpp soma 2 por milissegundo)
INICIO = 160            # o jogo volta para o quadro 160 quando a animacao acaba


class Malha:
    """Triangulos com textura. Cada triangulo tem os seus vertices; `liso` junta as normais dos que coincidem."""

    def __init__(self):
        self.t = []     # (textura, [(p, uv) x 3], liso)

    def tri(self, tex, a, b, c, liso=0):
        self.t.append((tex, [(np.array(p, float), (float(u[0]), float(u[1]))) for p, u in (a, b, c)], liso))

    def quad(self, tex, a, b, c, d, liso=0):
        self.tri(tex, a, b, c, liso)
        self.tri(tex, a, c, d, liso)

    def junta(self, outra, mover=(0, 0, 0), giro=0.0, inclina=0.0, escala=1.0):
        """Copia outra malha: inclina em volta do eixo x, gira em volta da altura e move (graus)."""
        g, i = math.radians(giro), math.radians(inclina)
        rx = np.array([[1, 0, 0], [0, math.cos(i), -math.sin(i)], [0, math.sin(i), math.cos(i)]])
        rz = np.array([[math.cos(g), -math.sin(g), 0], [math.sin(g), math.cos(g), 0], [0, 0, 1]])
        m = rz @ rx * escala
        for tex, v, liso in outra.t:
            self.t.append((tex, [(m @ p + np.array(mover, float), u) for p, u in v], liso))
        return self


def caixa(m, tex, x0, x1, y0, y1, z0, z1, uv, fundo=False):
    """Caixa reta; `uv` = (u0, v0, u1, v1) usado em cada lado."""
    u0, v0, u1, v1 = uv
    P = lambda x, y, z: (x, y, z)
    lados = [
        (P(x0, y0, z1), P(x1, y0, z1), P(x1, y1, z1), P(x0, y1, z1)),
        (P(x0, y0, z0), P(x1, y0, z0), P(x1, y0, z1), P(x0, y0, z1)),
        (P(x1, y1, z0), P(x0, y1, z0), P(x0, y1, z1), P(x1, y1, z1)),
        (P(x1, y0, z0), P(x1, y1, z0), P(x1, y1, z1), P(x1, y0, z1)),
        (P(x0, y1, z0), P(x0, y0, z0), P(x0, y0, z1), P(x0, y1, z1)),
    ]
    if fundo:
        lados.append((P(x0, y1, z0), P(x1, y1, z0), P(x1, y0, z0), P(x0, y0, z0)))
    for a, b, c, d in lados:
        # o lado mais comprido da madeira acompanha o v da pintura
        if np.linalg.norm(np.subtract(b, a)) > np.linalg.norm(np.subtract(d, a)):
            q = ((u0, v0), (u0, v1), (u1, v1), (u1, v0))
        else:
            q = ((u0, v1), (u1, v1), (u1, v0), (u0, v0))
        m.quad(tex, (a, q[0]), (b, q[1]), (c, q[2]), (d, q[3]))


def tubo(m, tex, caminho, raios, uv, lados=8, liso=1):
    """Tubo por uma lista de pontos; `uv` = (u0, v0, u1, v1): u em volta (ida e volta), v ao longo."""
    pts = [np.array(p, float) for p in caminho]
    aneis = []
    ref = np.array([1.0, 0, 0])
    for i, p in enumerate(pts):
        d = pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]
        d /= np.linalg.norm(d)
        s = ref - d * ref.dot(d)
        s /= np.linalg.norm(s)
        t = np.cross(d, s)
        an = []
        for k in range(lados + 1):
            a = 2 * math.pi * k / lados
            q = p + raios[i] * (s * math.cos(a) + t * math.sin(a))
            volta = 1 - abs(1 - 2 * k / lados)
            an.append((q, (uv[0] + (uv[2] - uv[0]) * volta, uv[1] + (uv[3] - uv[1]) * i / (len(pts) - 1))))
        aneis.append(an)
    for i in range(len(aneis) - 1):
        for k in range(lados):
            m.quad(tex, aneis[i][k], aneis[i][k + 1], aneis[i + 1][k + 1], aneis[i + 1][k], liso)


def boia(m, tex, raio, grosso, centro, ruv, voltas=20, lados=8, liso=1, plano=None):
    """Boia redonda. A pintura e vista de cima: `centro` e `ruv` = meio e raio dela na textura.
    `plano` = (u0, v0, u1, v1): em vez disso, cor quase lisa daquele pedaco."""
    def ponto(i, k):
        a, b = 2 * math.pi * i / voltas, 2 * math.pi * k / lados
        r = raio - grosso + grosso * math.cos(b)
        p = (r * math.cos(a), r * math.sin(a), grosso * math.sin(b))
        if plano:
            f, g = 1 - abs(1 - 2 * i / voltas), 1 - abs(1 - 2 * k / lados)
            return p, (plano[0] + (plano[2] - plano[0]) * f, plano[1] + (plano[3] - plano[1]) * g)
        e = ruv * 0.97 / raio
        return p, (centro[0] + p[0] * e, centro[1] - p[1] * e)
    for i in range(voltas):
        for k in range(lados):
            m.quad(tex, ponto(i, k), ponto(i + 1, k), ponto(i + 1, k + 1), ponto(i, k + 1), liso)


def inflado(m, tex, contorno, meio, escala, grosso, liso=1, tampa=None):
    """Boneco inflavel a partir de um desenho de lado: contorno e meio em uv; cheio no meio, fino na borda.
    Fica em pe no plano x (esquerda do desenho = -x) e z; `escala` = unidades por 1,0 de textura."""
    aneis = [1.0, 0.9, 0.7, 0.4]
    n = len(contorno)
    for lado in (-1, 1):
        def ponto(t, i):
            u = meio[0] + (contorno[i % n][0] - meio[0]) * t
            v = meio[1] + (contorno[i % n][1] - meio[1]) * t
            uv = (meio[0] + (u - meio[0]) * 0.96, meio[1] + (v - meio[1]) * 0.96)
            return ((u - meio[0]) * escala, lado * grosso * math.sqrt(1 - t * t), (meio[1] - v) * escala), uv
        centro = ((0, lado * grosso, 0), tuple(meio))
        for i in range(n):
            for a, b in zip(aneis, aneis[1:]):
                q = (ponto(a, i), ponto(a, i + 1), ponto(b, i + 1), ponto(b, i))
                m.quad(tex, *(q if lado > 0 else q[::-1]), liso)
            q = (ponto(aneis[-1], i), ponto(aneis[-1], i + 1), centro)
            m.tri(tex, *(q if lado > 0 else q[::-1]), liso)


class Cena:
    def __init__(self, pasta="field\\ricarten\\"):
        self.pasta = pasta
        self.objs = []

    def objeto(self, nome, pos, malha, balanco=None):
        """balanco = (altura, segundos, fase 0 a 1[, passeio em x, em y])."""
        self.objs.append((nome, pos, malha, balanco))

    def texturas(self):
        return sorted({t[0] for o in self.objs for t in o[2].t})

    @staticmethod
    def _material(tex, serie):
        alfa = tex.lower().endswith(".tga")
        b = bytearray(320)
        w = lambda o, f, *v: struct.pack_into("<" + f, b, o, *v)
        w(0, "2I", 1, 1)                 # em uso, uma textura
        w(108, "i", 1 if alfa else 0)    # MapOpacity
        w(116, "2I", 1, 1)               # mistura por alfa, com sombra
        w(124, "2I", 1, serie)           # dois lados
        w(132, "3f", 0.588, 0.588, 0.588)
        w(164, "2i", 0, 1)
        return bytes(b)

    def gravar(self, destino):
        tex = self.texturas()
        mats = b""
        for i, t in enumerate(tex):
            nome = (self.pasta + t).encode("latin1") + b"\0"
            nome += nome if t.lower().endswith(".tga") else b"\0"      # .tga: a transparencia vem dele mesmo
            mats += self._material(t, 1000 + i) + struct.pack("<i", len(nome)) + nome
        grupo = bytearray(88)
        struct.pack_into("<I", grupo, 8, len(tex))
        struct.pack_into("<i", grupo, 16, len(tex))
        mats = bytes(grupo) + mats
        n = len(self.objs)
        assert 0 < n <= 128
        ini_mat = 556 + 40 * n
        ofs = ini_mat + len(mats)
        info, corpo = b"", b""
        for nome, pos, malha, bal in self.objs:
            d = self._objeto(nome, pos, malha, bal, tex)
            info += nome.encode("latin1")[:31].ljust(32, b"\0") + struct.pack("<2i", len(d), ofs + len(corpo))
            corpo += d
        cab = b"SMD Model data Ver 0.62\0" + struct.pack("<5i", n, len(tex), ini_mat, ofs, 0) + bytes(512)
        with open(destino, "wb") as f:
            f.write(cab + info + mats + corpo)

    @staticmethod
    def _objeto(nome, pos, malha, bal, tex):
        # vertices iguais (lugar e suavidade) viram um so; quina viva guarda a normal da propria face
        vs, chave, faces = [], {}, []
        for k, (t, v, liso) in enumerate(malha.t):
            p = [x[0] for x in v]
            nn = np.cross(p[1] - p[0], p[2] - p[0])
            tam = np.linalg.norm(nn)
            if tam < 1e-6:
                continue
            idx = []
            for q in p:
                c = (tuple(np.round(q, 2)), ("l", liso) if liso else tuple(np.round(nn / tam, 2)))
                if c not in chave:
                    chave[c] = len(vs)
                    vs.append([q, np.zeros(3)])
                vs[chave[c]][1] += nn
                idx.append(chave[c])
            faces.append((idx, tex.index(t), [x[1] for x in v]))
        assert len(vs) < 65536
        nv, nf = len(vs), len(faces)
        raio = max(np.linalg.norm(v[0]) for v in vs)
        b = bytearray(2236)
        w = lambda o, f, *v: struct.pack_into("<" + f, b, o, *v)
        fx = lambda x: int(round(x * 256))
        w(0, "I", 0xC1424344)
        BASE = 0x01000000                # "endereco" da lista de textura; o jogo refaz a conta ao ler
        w(4, "3I", 0x02000000, 0x03000000, BASE)
        w(68, "2i", min(int((raio * 256) ** 2), 0x7FFFFFFF), fx(raio))
        w(76, "5i", nv, nf, nv, nf, nf)
        w(96, "2i", 1, 63)
        b[172:204] = nome.encode("latin1")[:31].ljust(32, b"\0")
        ident = [256, 0, 0, 0, 0, 256, 0, 0, 0, 0, 256, 0]
        P = [fx(c) for c in pos]
        w(240, "16i", *ident, *P, 256)
        w(304, "16i", *ident, *[-c for c in P], 256)
        w(432, "16i", *ident, 0, 0, 0, 256)
        w(496, "16i", *ident, *P, 256)
        w(560, "16i", *ident, 0, 0, 0, 256)
        w(628, "4f", 0, 0, 0, 1)
        w(644, "3i", 256, 256, 256)
        w(656, "3i", *P)
        quadros = b""
        if bal:
            alt, seg, fase = bal[:3]
            dx, dy = bal[3:5] if len(bal) > 3 else (0, 0)
            passos, dur = 16, int(seg * TICKS)
            chaves = []
            for i in range(-1, passos + 1):
                a = 2 * math.pi * (i / passos + fase)
                f = 0 if i < 0 else INICIO + dur * i // passos
                chaves.append((f, pos[0] + dx * math.sin(a / 1), pos[1] + dy * math.cos(a), pos[2] + alt * math.sin(a)))
            quadros = b"".join(struct.pack("<i3f", *c) for c in chaves)
            w(688, "i", len(chaves))
        vb = b"".join(struct.pack("<6i", *[fx(c) for c in p], *[int(c) for c in nn / (np.linalg.norm(nn) + 1e-9) * 32000]) for p, nn in vs)
        fb, tb = b"", b""
        for i, (idx, mt, uv) in enumerate(faces):
            fb += struct.pack("<4H6fI", *idx, mt, *[c for u in uv for c in u], BASE + 32 * i)
            tb += struct.pack("<6f2I", *[u[0] for u in uv], *[u[1] for u in uv], 0, 0)
        return bytes(b) + vb + fb + tb + quadros
