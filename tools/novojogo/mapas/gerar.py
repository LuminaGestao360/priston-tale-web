"""Novo Jogo+: grava os 15 mapas (terreno, texturas, versao do servidor, pontos de monstro e mapa pequeno).

  python3 tools/novojogo/mapas/gerar.py [mapa ...]

As pecas (pecas.npz) sao pedacos de mapas do proprio jogo, tirados por extrair.py. Ver novojogo.md."""
import os, sys, json, struct, functools
import numpy as np
import scipy.ndimage as nd
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI)
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(AQUI)))
DATA, SRV = os.path.join(ROOT, 'data'), os.path.join(ROOT, '[project]', 'dist', 'server')
import motor, texturas      # noqa: E402
from temas import T, TEX, ORIGEM, ORDEM     # noqa: E402

PECAS = None


def pecas():
    global PECAS
    if PECAS is None:
        z = np.load(os.path.join(AQUI, 'pecas.npz')); PECAS = {}
        for k in z.files:
            i, c = k.split('_'); p = PECAS.setdefault(int(i), dict(mats={}))
            if c == 's': p['size'] = z[k]
            elif c[0] == 'm': b = z[k].tobytes(); p['mats'][int(c[1:])] = (b[:320], b[320:])
            elif c != 'o': p[c] = z[k]
    return PECAS


@functools.lru_cache(None)
def novo(n):
    if n == 'portal': return texturas.redemoinho()
    fonte, cor, sat, ganho, con, br = TEX[n]
    a = texturas.tinta(texturas.abre(texturas.acha(DATA, 'Field/' + fonte)), cor, sat, ganho, con)
    if br: a = texturas.brasa(a, *br)
    return a


def imagem(n):
    if n.startswith(motor.PRE): return Image.fromarray((novo(n[len(motor.PRE):-4]) * 255).astype('u1')).convert('RGBA')
    return texturas.peca(DATA, n)


# portal: (numero do campo de destino, portal de la) ou (cidade, None). A ordem e a de `portais` em temas.py
CAMPO = {'o_fore-3': 44, 'o_fore-2': 45, 'o_fore-1': 46, 'o_ruin-4': 48, 'o_ruin-3': 49, 'o_ruin-2': 50, 'o_ruin-1': 51, 'o_de-1': 52, 'o_de-2': 54,
         'o_de-3': 55, 'o_de-4': 56, 'o_forever-fall-04': 61, 'o_forever-fall-03': 62, 'o_forever-fall-02': 63, 'o_forever-fall-01': 64}
RICARTEN, PILLAI, NAVISKO = 3, 21, 53
LIGA = {'o_fore-1': [(RICARTEN, None), (45, 0), (44, 2)], 'o_fore-2': [(46, 1), (44, 0)], 'o_fore-3': [(45, 1), (48, 0), (46, 2)],
        'o_forever-fall-01': [(PILLAI, None), (63, 0)], 'o_forever-fall-02': [(64, 1), (62, 0), (PILLAI, None)],
        'o_forever-fall-03': [(63, 1), (61, 0), (48, 2)], 'o_forever-fall-04': [(62, 1), (50, 2)],
        'o_ruin-4': [(44, 1), (49, 0), (62, 2)], 'o_ruin-3': [(48, 1), (50, 0)], 'o_ruin-2': [(49, 1), (51, 0), (61, 1)], 'o_ruin-1': [(50, 1), (NAVISKO, 0)],
        'o_de-1': [(NAVISKO, 1), (54, 0)], 'o_de-2': [(52, 1), (55, 0)], 'o_de-3': [(54, 1), (56, 0)], 'o_de-4': [(55, 1)]}
# a vila (campo 53) continua a mesma: portal e chegada, um depois da porta leste e outro na praca, a noroeste (as antigas saidas a pe ficam fora do chao)
VILA = [(-106600, -900, 837, -106900, -900, 817, 51, 1), (-110200, -430, 784, -109900, -330, 784, 52, 0)]
PASSO = 32


class Chao:
    """onde da para andar de verdade: o terreno firme menos troncos e pedras, so o pedaco ligado ao inicio"""
    def __init__(s, m):
        s.m = m; s.nx, s.nz = m.nx * 2, m.nz * 2
        X, Z = np.meshgrid(m.x0 + np.arange(s.nx) * PASSO, m.z0 + np.arange(s.nz) * PASSO, indexing='ij'); s.X, s.Z = X, Z
        ok = m.em(nd.binary_erosion(m.andavel), X, Z)
        for x, z, r, *_ in m.colisores: ok &= np.hypot(X - x, Z - z) > r + 14
        lab, k = nd.label(ok); c = np.bincount(lab.ravel()); c[0] = 0; s.ok = lab == c.argmax()
        s.fundo = nd.distance_transform_edt(s.ok) * PASSO

    def perto(s, x, z, folga):
        """o ponto livre mais perto de (x, z), com `folga` de espaco em volta"""
        q = np.hypot(s.X - x, s.Z - z) + np.where(s.fundo >= folga, 0, 1e9); i = np.unravel_index(q.argmin(), q.shape)
        assert q[i] < 1e8; return float(s.X[i]), float(s.Z[i])


def portal(m, x, z, dx, dz, cor):
    """anel de pedra em pe com o redemoinho de luz dentro, virado para quem chega"""
    y = float(m.alt(x, z)) + 92; ux, uz = dz, -dx; G = []
    p = lambda a, r, f: (x + ux * np.cos(a) * r + dx * f, y + np.sin(a) * r * 1.18, z + uz * np.cos(a) * r + dz * f)
    N, K = 20, 6; T, U = [], []
    q = lambda i, k: p(i * 2 * np.pi / N, 104 + 20 * np.cos(k * 2 * np.pi / K) + (9 if i % 2 else 0), 24 * np.sin(k * 2 * np.pi / K))
    for i in range(N):
        for k in range(K):
            a, b, c, d = q(i, k), q(i + 1, k), q(i, k + 1), q(i + 1, k + 1); T += [[a, b, c], [d, c, b]]; e = .5
            U += [[(i * e, k / K), (i * e + e, k / K), (i * e, (k + 1) / K)], [(i * e + e, (k + 1) / K), (i * e, (k + 1) / K), (i * e + e, k / K)]]
    T = np.array(T); lz = (.55 + .45 * (T[..., 1:2] - y + 120) / 240) * np.ones(3) * .75 + np.array(cor) * .35
    G.append((dict(tex=[m.t['tex']['pedra']], dois=True), T, np.array(U), None, lz, np.ones(T.shape[:2])))
    D, V = [], []; M = 24
    for f, g in ((-3, 0), (3, .13)):
        for i in range(M):
            a, b = i * 2 * np.pi / M, (i + 1) * 2 * np.pi / M; D.append([(x, y, z), p(a, 100, f), p(b, 100, f)])
            V.append([(.5, .5), (.5 + .5 * np.cos(a + g), .5 + .5 * np.sin(a + g)), (.5 + .5 * np.cos(b + g), .5 + .5 * np.sin(b + g))])
    D = np.array(D); c = np.minimum(np.array(cor) * 1.3 + .25, 1.3) * np.ones(D.shape)
    G.append((dict(tex=['portal.bmp'], dois=True, transp=.02, mistura=4), D, np.array(V), None, c, np.ones(D.shape[:2]))); return G


def monta(nome):
    t = dict(T[nome]); t['tex'] = {k: v and v + '.bmp' for k, v in t['tex'].items()}
    m = motor.Mapa(t, pecas()); m.ocupa += [(x, z, 260) for x, z in t['portais']] + [(*t['inicio'], 200)]; fixo = len(m.ocupa)
    t['decora'](m); m.chao = c = Chao(m)
    cor = np.array(t['clima']['ar'][1]); m.portais = []; extra = []
    for x, z in t['portais']:
        x, z = c.perto(x, z, 60); ax, az = c.perto(x + (t['inicio'][0] * .0 - x) * 300 / np.hypot(x, z), z - z * 300 / np.hypot(x, z), 60)
        d = np.array([ax - x, az - z]); d /= np.linalg.norm(d); m.portais.append((x, z, float(m.alt(x, z)), ax, az, float(m.alt(ax, az))))
        m.clarao(x, z, cor * .5, 260); extra += portal(m, x, z, d[0], d[1], cor)
    m.inicio = c.perto(*t['inicio'], 60)
    return m, m.malha() + extra


def pontos(m, n, rnd, longe):
    """n lugares espalhados pelo mapa, por igual"""
    c = m.chao; ok = c.fundo >= 70
    for x, z, r in longe: ok &= np.hypot(c.X - x, c.Z - z) > r
    I = np.argwhere(ok); I = I[rnd.permutation(len(I))[:4000]]; P = np.stack([c.X[I[:, 0], I[:, 1]], c.Z[I[:, 0], I[:, 1]]], 1)
    q = [0]; d = np.hypot(*(P - P[0]).T)
    while len(q) < n: k = int(d.argmax()); q.append(k); d = np.minimum(d, np.hypot(*(P - P[k]).T))
    return P[rnd.permutation(q)]


def mapinha(m, G, caminho):
    """mapa pequeno visto de cima, transparente fora do vale"""
    import ver
    c = ver.Cena(G); P = np.concatenate([g[1].reshape(-1, 3) for g in G]); a, b = P.min(0), P.max(0); N = 1024
    M = np.zeros((4, 4)); M[0, 0] = 2 / (b[0] - a[0]); M[0, 3] = -(a[0] + b[0]) / (b[0] - a[0]); M[1, 2] = 2 / (b[2] - a[2]); M[1, 3] = -(a[2] + b[2]) / (b[2] - a[2])
    M[2, 1] = -2 / (b[1] - a[1] + 200); M[2, 3] = (a[1] + b[1]) / (b[1] - a[1] + 200); M[3, 3] = 1
    im = np.asarray(c.foto(M, (0, 0, 0), N, N)).astype(float)
    X, Z = np.meshgrid(a[0] + (np.arange(N) + .5) / N * (b[0] - a[0]), b[2] - (np.arange(N) + .5) / N * (b[2] - a[2])); d = m.em(m.d, X, Z)
    alfa = np.clip((170 - d) / 120, 0, 1); firme = np.clip((40 - d) / 80, 0, 1); im = np.clip(im * (.55 + .75 * firme)[..., None] + 12, 0, 255)
    im = Image.fromarray(np.dstack([im, alfa * 255]).astype('u1'), 'RGBA'); k = 1
    for p, n in ((caminho + '_hd.tga', N), (caminho + '.tga', 256)):
        x = np.asarray(im.resize((n, n), Image.LANCZOS))[::-1][..., [2, 1, 0, 3]]
        open(p, 'wb').write(struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, n, n, 32, 8) + x.tobytes())


def acha(pasta, nome): return os.path.join(pasta, next(f for f in os.listdir(pasta) if f.lower() == nome.lower()))


def npcs(m, nome, org):
    """os moradores que ja viviam no mapa vao para perto da chegada (os bichos gigantes do mapa velho saem)"""
    try: p = acha(os.path.join(SRV, 'GameServer', 'Field'), nome + '.ase.spc')
    except StopIteration: return
    b = bytearray(open(p, 'rb').read()); k = 0; a0 = 2.2
    for i in range(100):
        o = i * 504
        if not struct.unpack_from('<I', b, o)[0]: continue
        if b'monster' in bytes(b[o:o + 504]).lower(): b[o:o + 504] = bytes(504); continue
        x, z = m.chao.perto(m.inicio[0] + 150 * np.cos(a0 + k), m.inicio[1] + 150 * np.sin(a0 + k), 30); k += 1
        struct.pack_into('<3i', b, o + 476, int(x + org[0]) * 256, int(m.alt(x, z)) * 256, int(z + org[2]) * 256)
    open(p, 'wb').write(b)


def main(quais):
    saida = os.path.join(AQUI, 'postos.json'); D = json.load(open(saida)) if os.path.exists(saida) else {}
    modelo = os.path.join(DATA, 'Field/HeartOfFire/HeartOfFire.smd'); novas = os.path.join(DATA, 'Field/old/novo')
    texturas.grava(os.path.join(novas, 'portal.bmp'), texturas.redemoinho())
    for nome in quais:
        i = ORDEM.index(nome); org = (-180224 + 20480 * (i % 5), 0, 98304 + 20480 * (i // 5)); m, G = monta(nome); rnd = np.random.default_rng(i)
        for t in set(m.t['tex'].values()) - {None}: texturas.grava(os.path.join(novas, t), novo(t[:-4]))
        G.append((dict(solido=True), m.paredes(), None, None, None, None))
        sub = 'forever-fall' if 'fall' in nome else 'forest' if 'fore' in nome else 'Ruin' if 'ruin' in nome else 'desert'
        cli = acha(os.path.join(DATA, 'Field/old', sub), nome + '.smd'); srv = acha(os.path.join(SRV, 'Field/old', sub), nome + '.smd')
        nv, nf, nm = motor.grava(cli, modelo, G, org); _, ns, _ = motor.grava(srv, modelo, G, org, True)
        mapinha(m, G[:-1], os.path.join(DATA, 'Field/map', os.path.basename(cli)[:-4]))
        P = pontos(m, 200, rnd, [(*m.inicio, 420)] + [(p[0], p[1], 300) for p in m.portais])
        open(acha(os.path.join(SRV, 'GameServer', 'Field'), nome + '.ase.spp'), 'wb').write(b''.join(struct.pack('<3i', 1, int(x + org[0]), int(z + org[2])) for x, z in P))
        npcs(m, nome, org); c = m.chao
        S = [m.inicio] + [c.perto(m.inicio[0] + 130 * np.cos(k), m.inicio[1] + 130 * np.sin(k), 40) for k in range(0, 7)]
        D[nome] = dict(inicio=[(int(x + org[0]), int(z + org[2])) for x, z in S], portais=[[int(v + o) for v, o in zip(p, (org[0], org[2], 0, org[0], org[2], 0))] for p in m.portais])
        print(nome, 'faces', nf, 'servidor', ns, 'materiais', nm, 'MB %.1f' % (os.path.getsize(cli) / 1e6), 'livre %.2f' % (c.ok.sum() / max(m.andavel.sum() * 4, 1)), flush=True)
    json.dump(D, open(saida, 'w'), indent=0)
    if len(D) == 15: cabecalho(D)


def cabecalho(D):
    f = lambda *v: ', '.join('%.6gf' % x if '.' in '%.6g' % x or 'e' in '%.6g' % x else '%.6g.0f' % x for x in v); L = []
    L.append('// Gerado por tools/novojogo/mapas/gerar.py: nao mude aqui. Lugares, portais e clima dos mapas do Novo Jogo+ (novojogo.md)')
    L.append('struct NovoPortal { int X, Z, Y; int Campo; int CX, CZ, CY; };		// onde fica, para onde leva, onde chega (CX 0: inicio da cidade)')
    L.append('struct NovoMapa { int Campo; int Inicio[8][2]; int nPortais; NovoPortal P[3]; };')
    L.append('static const NovoMapa s_NovoMapas[] = {'); vila = {(NAVISKO, k): v for k, v in enumerate(VILA)}
    por = {CAMPO[n]: D[n]['portais'] for n in D}
    for n in ORDEM:
        P = []
        for (x, z, y, *_), (campo, k) in zip(D[n]['portais'], LIGA[n]):
            c = (0, 0, 0) if k is None else vila[campo, k][3:6] if campo == NAVISKO else por[campo][k][3:]
            P.append('{ %d,%d,%d, %d, %d,%d,%d }' % (x, z, y, campo, *c))
        L.append('	{ %d, { %s }, %d, { %s } },	// %s' % (CAMPO[n], ', '.join('{%d,%d}' % tuple(p) for p in D[n]['inicio']), len(P), ', '.join(P), T[n]['nome']))
    P = ['{ %d,%d,%d, %d, %d,%d,%d }' % (x, z, y, campo, *por[campo][k][3:]) for x, z, y, _, _, _, campo, k in VILA]
    L.append('	{ 53, { {-108858,-1182} }, 2, { %s } },	// a vila de Navisko: chega na praca\n};' % ', '.join(P))
    L.append('// clima: tinta, nevoa (cor e densidade), bancos, nevoa do chao, chuva, raio, sol, nuvens, vento, escuro (DarkLevel), e o que flutua no ar: quantidade, cor, alfa, queda (negativa sobe), tamanho')
    L.append('struct NovoClima { int Campo; float Tinta[3], Nevoa[3], Dens, Banco, Chao, Chuva, Raio, Sol, Ceu, Vento; int Escuro; float Ar, ArCor[3], ArAlfa, ArQueda, ArTam; };')
    L.append('static const NovoClima s_NovoClimas[] = {')
    for n in ORDEM:
        k = T[n]['clima']; a = k['ar']
        L.append('	{ %d, { %s }, { %s }, %s, %d, %s, { %s }, %s },' % (CAMPO[n], f(*k['tinta']), f(*k['nevoa']), f(k['dens'], k.get('banco', 0), k.get('chao', 0), k.get('chuva', 0), k.get('raio', 0), k['sol'], k['ceu'], k['vento']), k['escuro'] * .5, f(a[0]), f(*a[1]), f(*a[2:])))
    L.append('};')
    open(os.path.join(ROOT, '[project]', 'src', 'NovoMapas.h'), 'w', newline='\r\n').write('\n'.join(L) + '\n')


if __name__ == '__main__': main(sys.argv[1:] or ORDEM)
