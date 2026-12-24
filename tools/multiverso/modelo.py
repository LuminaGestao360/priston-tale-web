"""Le pecas dos mapas (.smd de mapa) e grava modelos .smd ("SMD Model data Ver 0.62") como os v-ani de Ricarten.

Usado por multiverso.py. Coordenadas aqui: (x, altura, z), em unidades do mapa. Dentro do arquivo o modelo e (x, z, altura),
em 1/256 de unidade, e a frente de um triangulo e o lado do produto vetorial (p1-p0)x(p2-p0) nessa ordem.
Animacao: smObj3d.cpp. Uma chave a cada 160 quadros, 2000 quadros por segundo; cada giro guardado e o passo desde a
chave anterior, e a matriz ao lado e o giro somado ate ali.
"""
import io, math, os, struct
import numpy as np
from PIL import Image

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(RAIZ, 'data')
CHAVE = 160                     # quadros entre duas chaves
POR_SEGUNDO = 2000

# ---------------------------------------------------------------- ler mapas
_VT = np.dtype([('p', '<u4', 2), ('xyz', '<i4', 3), ('cor', '<i2', 4)])
_FC = np.dtype([('s', '<i4', 2), ('v', '<u2', 4), ('tl', '<u4'), ('n', '<i2', 4)])
_TL = np.dtype([('u', '<f4', 3), ('v', '<f4', 3), ('h', '<u4'), ('prox', '<u4')])


class Mapa:
    """As faces de um mapa, separadas em pecas (faces que se tocam)."""

    def __init__(self, arquivo):
        d = open(os.path.join(DATA, 'Field', arquivo), 'rb').read()
        assert d[:23] == b'SMD Stage data Ver 0.72', arquivo
        nv, nf, nt = struct.unpack_from('<3i', d, 0x40260)
        q = 0x402A0; nm = struct.unpack_from('<I', d, q + 8)[0]; q += 88
        self.mat = []
        for _ in range(nm):
            m = d[q:q + 320]; q += 320; nome = None
            if struct.unpack_from('<I', m, 0)[0]:
                n = struct.unpack_from('<i', d, q)[0]
                if struct.unpack_from('<I', m, 4)[0]:
                    nome = d[q + 4:q + 4 + n].split(b'\0')[0].decode('latin1')
                q += 4 + n
            self.mat.append((nome, bool(struct.unpack_from('<I', m, 108)[0]), bool(struct.unpack_from('<I', m, 124)[0]),
                             struct.unpack_from('<I', m, 168)[0]))
        v = np.frombuffer(d, _VT, nv, q); q += 28 * nv
        f = np.frombuffer(d, _FC, nf, q); q += 28 * nf
        t = np.frombuffer(d, _TL, nt, q)
        base = struct.unpack_from('<I', d, 0x22c + 262176)[0]
        i = (f['tl'].astype('i8') - base) // 32; ok = (i >= 0) & (i < nt)
        self.p = (v['xyz'] / 256.)[f['v'][:, :3].astype(int)]
        self.uv = np.zeros((nf, 3, 2)); self.uv[ok] = np.stack([t['u'], t['v']], -1)[i[ok]]
        self.m = f['v'][:, 3].astype(int)
        self._pecas = None

    def chao(self, x, z):
        """Altura do ponto mais baixo em que se pisa ali."""
        t = self.p[np.array([m[3] & 1 for m in self.mat], bool)[self.m]]; a, b, c = t[:, 0], t[:, 1], t[:, 2]
        d = (b[:, 2] - c[:, 2]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 2] - c[:, 2]); k = np.abs(d) > 1; a, b, c, d = a[k], b[k], c[k], d[k]
        u = ((b[:, 2] - c[:, 2]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (z - c[:, 2])) / d
        v = ((c[:, 2] - a[:, 2]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (z - c[:, 2])) / d; k = (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1.0001)
        return (u * a[:, 1] + v * b[:, 1] + (1 - u - v) * c[:, 1])[k].min()

    def pecas(self):
        if self._pecas is None:
            q = np.round(self.p.reshape(-1, 3) / 2).astype(int)
            _, w = np.unique(q, axis=0, return_inverse=True); g = w.reshape(-1, 3)
            r = np.arange(g.max() + 1)
            while True:                                     # cada vertice fica com o menor numero da sua peca
                m = r[g].min(1); n = r.copy()
                for k in range(3): np.minimum.at(n, g[:, k], m)
                n = n[n]
                if (n == r).all(): break
                r = n
            l = r[g[:, 0]]; u, l = np.unique(l, return_inverse=True)
            a = np.full((len(u), 3), 1e9); b = -a
            np.minimum.at(a, l, self.p.min(1)); np.maximum.at(b, l, self.p.max(1))
            self._pecas = l, (a + b) / 2, a
        return self._pecas

    def peca(self, x, y, z):
        """A peca de centro (x, y, z), com o pe no meio em (0, 0, 0)."""
        l, c, a = self.pecas(); k = np.abs(c - [x, y, z]).max(1).argmin()
        assert np.abs(c[k] - [x, y, z]).max() < 3, (x, y, z, c[k])
        s = l == k; o = Malha()
        for m in np.unique(self.m[s]):
            nome, op, dois, _ = self.mat[m]; t = s & (self.m == m)
            if nome: o.junta(self.p[t] - [c[k][0], a[k][1], c[k][2]], self.uv[t], Mat(nome, op, dois))
        return o


# ---------------------------------------------------------------- malhas
class Mat(tuple):
    """tex, recorte (alfa da tga), dois lados, soma (luz), aceso (de 0 a 1: nao escurece), corre (textura andando), vazado."""
    def __new__(cls, tex, recorte=False, dois=False, soma=False, aceso=False, corre=0, vazado=False):
        return tuple.__new__(cls, (tex, recorte, dois, soma, aceso, corre, vazado))


class Malha:
    def __init__(self): self.partes = []                    # (pontos [n,3,3], uv [n,3,2], Mat, liso)

    def junta(self, p, uv, mat, liso=True):
        self.partes.append((np.asarray(p, float), np.asarray(uv, float), mat, liso)); return self

    def soma(self, o, em=(0, 0, 0), escala=1., giro=0.):
        for p, uv, m, l in o.move(em, escala, giro).partes: self.partes.append((p, uv, m, l))
        return self

    def move(self, em=(0, 0, 0), escala=1., giro=0.):
        c, s = math.cos(math.radians(giro)), math.sin(math.radians(giro))
        r = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]); o = Malha()
        o.partes = [(p * escala @ r.T + em, uv, m, l) for p, uv, m, l in self.partes]; return o

    def vira(self, r):
        """Multiplica por uma matriz 3x3 (linhas = x, altura, z novos)."""
        o = Malha(); o.partes = [(p @ np.asarray(r, float).T, uv, m, l) for p, uv, m, l in self.partes]; return o

    def faces(self): return sum(len(p) for p, *_ in self.partes)


def para_fora(p, centro):
    """Vira cada triangulo para o lado de fora de centro (na ordem do arquivo)."""
    p = np.array(p, float); q = p[:, :, [0, 2, 1]]
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); d = (p.mean(1) - centro)[:, [0, 2, 1]]
    return (n * d).sum(1) < 0


def malha_grade(g, uv, mat, centro=None, liso=True):
    """Grade [a, b, 3] de pontos em triangulos; centro diz qual e o lado de fora."""
    g, uv = np.asarray(g, float), np.asarray(uv, float)
    def tri(k):
        a, b, c, d = k[:-1, :-1], k[1:, :-1], k[1:, 1:], k[:-1, 1:]; n = k.shape[-1]
        return np.concatenate([np.stack([a, b, c], 2).reshape(-1, 3, n), np.stack([a, c, d], 2).reshape(-1, 3, n)])
    p, t = tri(g), tri(uv)
    q = p[:, :, [0, 2, 1]]; k = np.linalg.norm(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), axis=1) > 1e-3; p, t = p[k], t[k]
    if centro is not None:
        f = para_fora(p, np.asarray(centro, float)); p[f] = p[f][:, ::-1]; t[f] = t[f][:, ::-1]
    return Malha().junta(p, t, mat, liso)


# ---------------------------------------------------------------- gravar
def _quat(eixo, ang):
    e = np.asarray(eixo, float); e = e / np.linalg.norm(e); s = math.sin(ang / 2); return (*(e * s), math.cos(ang / 2))


def _matriz(x, y, z, w):        # smFMatrixFromQuaternion
    m = np.eye(4)
    m[0, :3] = 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)
    m[1, :3] = 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)
    m[2, :3] = 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)
    return m


class Objeto:
    """Uma parte do modelo. pivo: onde ela fica; malha: em volta do pivo.
    gira: (eixo x/altura/z, voltas por ciclo); flutua: (amplitude, vezes por ciclo, fase de 0 a 1)."""
    def __init__(self, malha, pivo, gira=None, flutua=None): self.malha, self.pivo, self.gira, self.flutua = malha, pivo, gira, flutua


def _objeto(nome, o, mats, chaves, raio_min):
    vs, ns, fs, tl = [], [], [], []
    for p, uv, mat, liso in o.malha.partes:
        q = np.round(p[:, :, [0, 2, 1]] * 256).astype(int)
        n = np.cross((q[:, 1] - q[:, 0]).astype(float), (q[:, 2] - q[:, 0]).astype(float)); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
        r = q.reshape(-1, 3); nn = np.repeat(n, 3, 0)
        if not liso: r = np.concatenate([r, np.round(nn * 50).astype(int)], 1)
        u, i = np.unique(r, axis=0, return_inverse=True); i = i.ravel()
        soma = np.zeros((len(u), 3)); np.add.at(soma, i, nn); soma /= np.linalg.norm(soma, axis=1, keepdims=True) + 1e-9
        b = sum(len(x) for x in vs); vs.append(u[:, :3]); ns.append(soma)
        for t, k in enumerate(i.reshape(-1, 3) + b): fs.append((*k, mats.index(mat), uv[t]))
    v = np.concatenate(vs); n = np.concatenate(ns); assert len(v) < 65536 and len(v) < 10000, (nome, len(v))
    corpo = np.concatenate([v, np.round(v + n * 32767).astype(int)], 1).astype('<i4').tobytes()
    T0 = 0x10000000
    for k, (a, b, c, m, uv) in enumerate(fs): corpo += struct.pack('<4H6fI', a, b, c, m, *uv.reshape(-1), T0 + 32 * k)
    for a, b, c, m, uv in fs: corpo += struct.pack('<6f2I', *uv[:, 0], *uv[:, 1], 0, 0)
    x, y, z = o.pivo; pos = (x, z, y); rot = tms = b''; nr = npos = 0
    if o.gira:
        e, voltas = o.gira; e = (e[0], e[2], e[1]); passo = 2 * math.pi * voltas / (chaves - 1); nr = chaves
        rot = b''.join(struct.pack('<i4f', CHAVE * (k + 1), *(_quat(e, passo) if k else (0, 0, 0, 1))) for k in range(chaves))
        tms = b''.join(_matriz(*_quat(e, passo * k)).astype('<f4').tobytes() for k in range(chaves))
    if o.flutua:
        amp, vezes, fase = o.flutua; ks = list(range(0, chaves - 1, 4)) + [chaves - 1]; npos = len(ks)
        ps = b''.join(struct.pack('<i3f', CHAVE * (k + 1), x, z, y + amp * math.sin(2 * math.pi * (vezes * k / (chaves - 1) + fase))) for k in ks)
    else: ps = b''
    raio = int(max(raio_min, np.linalg.norm(v, axis=1).max() / 256) + 2)
    tm = np.eye(4); tm[3, :3] = pos; inv = np.eye(4); inv[3, :3] = [-c for c in pos]
    fixo = lambda m: np.round(m * 256).astype('<i4').tobytes()
    lo, hi = v.min(0), v.max(0)
    h = bytearray(2236)
    struct.pack_into('<5I', h, 0, 0xC1424344, 1, 1, T0, 0)
    struct.pack_into('<8i', h, 44, hi[2], lo[2], hi[1], lo[1], hi[0], lo[0], min(raio * raio, 0x7fffffff), raio)
    struct.pack_into('<5i', h, 76, len(v), len(fs), len(v), len(fs), len(fs))
    struct.pack_into('<2I', h, 96, 1, 63)
    h[172:204] = nome.encode().ljust(32, b'\0')
    h[240:304] = fixo(tm); h[304:368] = fixo(inv); h[368:432] = np.eye(4).astype('<f4').tobytes()
    for k in (432, 496, 560): h[k:k + 64] = fixo(np.eye(4))
    struct.pack_into('<4f3i3i', h, 628, 0, 0, 0, 1, 256, 256, 256, *(int(round(c * 256)) for c in pos))
    struct.pack_into('<4I3i', h, 668, 1, 1, 1, 1, nr, npos, 0)
    return bytes(h) + corpo + rot + ps + tms


def grava(caminho, objetos, ciclo=32.):
    """Grava o modelo. O primeiro objeto e a ancora: o jogo so desenha o modelo quando ela esta no campo de visao."""
    chaves = int(round(ciclo * POR_SEGUNDO / CHAVE)) + 1
    mats = []
    for o in objetos:
        for _, _, m, _ in o.malha.partes:
            if m not in mats: mats.append(m)
    mats.sort(key=lambda m: (m[3], m[6]))                   # luz e vazado por ultimo
    g = bytearray(88); struct.pack_into('<4I', g, 0, 0, 1, len(mats), 1 if any(m[5] for m in mats) else 0); struct.pack_into('<I', g, 16, len(mats))
    bm = bytes(g)
    for tex, recorte, dois, soma, aceso, corre, vazado in mats:
        m = bytearray(320); struct.pack_into('<2I', m, 0, 1, 1)
        struct.pack_into('<I', m, 72, corre); struct.pack_into('<i', m, 104, 1 << corre if corre else 0)
        struct.pack_into('<5I', m, 108, int(recorte), 0, 4 if soma else 1, 1, int(dois))
        struct.pack_into('<3f2f', m, 132, .588, .588, .588, .3 if soma or vazado else 0., float(aceso))
        struct.pack_into('<I', m, 168, 0x2000 if soma or vazado else 0)      # desenha depois dos outros
        n = tex.encode() + b'\0' + (tex.encode() if recorte else b'') + b'\0'
        bm += bytes(m) + struct.pack('<i', len(n)) + n
    a = np.array(objetos[0].pivo, float)
    longe = max(np.linalg.norm(p.reshape(-1, 3) + o.pivo - a, axis=1).max() for o in objetos for p, *_ in o.malha.partes)
    corpos = [_objeto('mv%02d' % i, o, mats, chaves, longe if i == 0 else 0) for i, o in enumerate(objetos)]
    ini = 556 + 40 * len(objetos); pos = ini + len(bm)
    cab = struct.pack('<24s5i', b'SMD Model data Ver 0.62', len(objetos), len(mats), ini, pos, 0) + bytes(512)
    info = b''
    for i, c in enumerate(corpos): info += struct.pack('<32s2i', b'mv%02d' % i, len(c), pos); pos += len(c)
    d = cab + info + bm + b''.join(corpos)
    open(caminho, 'wb').write(d)
    return len(d), sum(o.malha.faces() for o in objetos)
