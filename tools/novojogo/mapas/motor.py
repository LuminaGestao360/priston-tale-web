"""Motor dos mapas do Novo Jogo+ (novojogo.md): faz um terreno do zero a partir de um tema (temas.py) e grava o
.smd do cliente e o do servidor. O terreno e uma grade de 64 unidades; a forma jogavel vem de um campo de
distancia (d<0 dentro, d>0 fora), e fora dela sobem montanhas ou descem lava, agua ou abismo, onde nao se anda.

Cada face do chao tem ate duas texturas; a segunda entra pela transparencia do vertice (operacao 17 no
ptgfx_device.cpp), e por isso o caminho, a pedra e as manchas se misturam sem emenda.
"""
import struct
import numpy as np
from scipy import ndimage as nd

CEL = 64.0
V_T = np.dtype([('p', '<u4', 2), ('xyz', '<i4', 3), ('cor', '<i2', 4)])
F_T = np.dtype([('s', '<u4', 2), ('v', '<u4', 4), ('tl', '<u4'), ('n', '<i2', 4)])
L_T = np.dtype([('u', '<f4', 3), ('v', '<f4', 3), ('h', '<u4'), ('prox', '<u4')])
SOLIDO, INVISIVEL, MISTURA = 1, 0x400, 17
PRE = 'field\\old\\novo\\'


def suave(x, a=0.0, b=1.0):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Ruido:
    """ruido de valor em varias oitavas, por coordenada do mundo"""
    def __init__(s, semente): s.g = np.random.default_rng(semente).random((256, 256))

    def um(s, x, z):
        xi, zi = np.floor(x).astype(int), np.floor(z).astype(int)
        fx, fz = x - xi, z - zi
        fx, fz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
        g = lambda a, b: s.g[(xi + a) & 255, (zi + b) & 255]
        return (g(0, 0) * (1 - fx) + g(1, 0) * fx) * (1 - fz) + (g(0, 1) * (1 - fx) + g(1, 1) * fx) * fz

    def fbm(s, x, z, esc, oit=4):
        r = np.zeros(np.shape(x)); a, t = 1.0, 0.0
        for o in range(oit):
            r = r + a * s.um(x / esc + 17.3 * o, z / esc + 9.1 * o); t += a; a *= .5; esc = esc / 2.03
        return r / t

    def crista(s, x, z, esc, oit=4):
        r = np.zeros(np.shape(x)); a, t = 1.0, 0.0
        for o in range(oit):
            r = r + a * (1 - np.abs(2 * s.um(x / esc + 5.7 * o, z / esc + 31.1 * o) - 1)) ** 2; t += a; a *= .5; esc = esc / 2.1
        return r / t


def dist_seg(x, z, pts):
    d = np.full(np.shape(x), 1e9)
    for (ax, az), (bx, bz) in zip(pts[:-1], pts[1:]):
        vx, vz = bx - ax, bz - az
        t = np.clip(((x - ax) * vx + (z - az) * vz) / max(vx * vx + vz * vz, 1), 0, 1)
        d = np.minimum(d, np.hypot(x - ax - t * vx, z - az - t * vz))
    return d


class Mapa:
    def __init__(s, t, pecas):
        s.t, s.pecas = t, pecas
        s.r = Ruido(t['semente'])
        s.rnd = np.random.default_rng(t['semente'] + 1000)
        s.terreno(); s.luz()
        s.objs = []; s.ocupa = []; s.colisores = []; s.brilhos = []

    # ---- forma e altura ----
    def sdf(s, x, z):
        t = s.t
        wx = (s.r.fbm(x + 900, z, 1100, 3) - .5) * t.get('torto', 700)
        wz = (s.r.fbm(x, z + 700, 1100, 3) - .5) * t.get('torto', 700)
        X, Z = x + wx, z + wz
        d = np.full(np.shape(x), 1e9); k = 260.0
        for p in t['forma']:
            q = np.hypot(X - p[1], Z - p[2]) - p[3] if p[0] == 'c' else dist_seg(X, Z, p[1]) - p[2]
            h = np.clip(.5 + .5 * (q - d) / k, 0, 1); d = q * (1 - h) + d * h - k * h * (1 - h)
        for p in t.get('buracos', []):
            q = p[3] - np.hypot(X - p[1], Z - p[2]) if p[0] == 'c' else p[2] - dist_seg(X, Z, p[1])
            d = np.maximum(d, q)
        if t.get('ilha'): d = np.minimum(d, np.hypot(X, Z) - t['ilha'])
        for p in t.get('pontes', []): d = np.minimum(d, dist_seg(x, z, p[0]) - p[1])
        return d

    def terreno(s):
        t = s.t; m = 1000.0
        xs, zs = [], []
        for p in t['forma']:
            if p[0] == 'c': xs += [p[1] - p[3], p[1] + p[3]]; zs += [p[2] - p[3], p[2] + p[3]]
            else:
                xs += [a[0] + e for a in p[1] for e in (-p[2], p[2])]; zs += [a[1] + e for a in p[1] for e in (-p[2], p[2])]
        s.x0 = np.floor((min(xs) - m) / CEL) * CEL; s.z0 = np.floor((min(zs) - m) / CEL) * CEL
        s.nx = int((max(xs) + m - s.x0) / CEL) + 1; s.nz = int((max(zs) + m - s.z0) / CEL) + 1
        x = s.x0 + np.arange(s.nx) * CEL; z = s.z0 + np.arange(s.nz) * CEL
        s.X, s.Z = np.meshgrid(x, z, indexing='ij')
        X, Z = s.X, s.Z
        d = s.d = s.sdf(X, Z)
        dentro = suave(-d, 0, 500)
        h = (s.r.fbm(X, Z, 1500, 3) - .5) * 2 * t.get('ondas', 120) + (s.r.fbm(X + 3000, Z, 420, 2) - .5) * t.get('miudo', 24)
        for (px, pz, pr, ph) in t.get('morros', []):
            q = np.hypot(X - px, Z - pz) + (s.r.fbm(X, Z, 600, 2) - .5) * pr * .3
            h = h + ph * (1 - suave(q, pr * .45, pr))
        for (px, pz, pr, py) in t.get('plano', []):
            w = 1 - suave(np.hypot(X - px, Z - pz), pr * .6, pr); h = h * (1 - w) + py * w
        if 'rampa' in t:        # o mapa inteiro sobe: direcao (dx, dz), de a ate b, altura em cada ponta
            rx, rz, ra, rb, ha, hb = t['rampa']; h = h + ha + (hb - ha) * suave(X * rx + Z * rz, ra, rb)
        s.caminho = np.min([dist_seg(X, Z, c) for c in t['caminhos']], axis=0) if t.get('caminhos') else None
        fora = np.maximum(d, 0)
        # mistura dos lados: montanha (M) onde o ruido grande passa do corte, senao o liquido ou o abismo
        n = s.r.fbm(X + 5000, Z + 5000, 2600, 2)
        corte = t.get('corte', .5); s.mont = suave(n, corte - .05, corte + .05) if 0 < corte < 1 else np.full(X.shape, 1.0 if corte <= 0 else 0.0)
        for (px, pz, pr) in t.get('sem_montanha', []): s.mont = s.mont * suave(np.hypot(X - px, Z - pz), pr * .7, pr)
        up = t.get('montanha', 900) * suave(fora, 0, 520) * (.35 + .95 * s.r.crista(X, Z, 900, 4))
        s.nivel = t.get('nivel', -140.0); s.fundo = t.get('fundo', 260)
        dn = suave(fora, -10, t.get('beira', 240))
        baixo = h * (1 - dn) + (s.nivel - s.fundo) * dn
        s.H = (h + up) * s.mont + baixo * (1 - s.mont)
        # degraus de pedra nas encostas
        gx, gz = np.gradient(s.H, CEL); s.incl = np.hypot(gx, gz)
        s.andavel = (d < -30) & (s.incl < .95)
        lab, k = nd.label(s.andavel)
        if k > 1:
            c = np.bincount(lab.ravel()); c[0] = 0; s.andavel = lab == c.argmax()
        s.dist_andavel = nd.distance_transform_edt(~s.andavel) * CEL
        s.dentro = nd.distance_transform_edt(s.andavel) * CEL

    def alt(s, x, z):
        fx, fz = (np.asarray(x, float) - s.x0) / CEL, (np.asarray(z, float) - s.z0) / CEL
        i, j = np.clip(fx.astype(int), 0, s.nx - 2), np.clip(fz.astype(int), 0, s.nz - 2)
        fx, fz = fx - i, fz - j; H = s.H
        a, b, c, e = H[i, j], H[i + 1, j], H[i, j + 1], H[i + 1, j + 1]
        return np.where(fx + fz < 1, a + (b - a) * fx + (c - a) * fz, e + (c - e) * (1 - fx) + (b - e) * (1 - fz))

    def eixo(s, x):
        c = np.array(s.t['caminhos'][0], float); return float(np.interp(x, c[:, 0], c[:, 1]))

    def torto_z(s, z):
        c = np.array(s.t['caminhos'][0], float); o = np.argsort(c[:, 1]); return float(np.interp(z, c[o, 1], c[o, 0]))

    def em(s, C, x, z):
        i = np.clip(np.round((np.asarray(x) - s.x0) / CEL).astype(int), 0, s.nx - 1)
        j = np.clip(np.round((np.asarray(z) - s.z0) / CEL).astype(int), 0, s.nz - 1)
        return C[i, j]

    # ---- luz assada nos vertices ----
    def luz(s):
        t = s.t; L = t['luz']
        gx, gz = np.gradient(s.H, CEL)
        n = np.stack([-gx, np.ones_like(gx), -gz], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
        sol = np.array(L.get('dir', (.5, .75, .35))); sol = sol / np.linalg.norm(sol); s.sol = sol
        ndl = np.clip(n @ sol, 0, 1)
        oc = np.clip((nd.gaussian_filter(s.H, 4) - s.H) / 160, -.35, 1)
        ao = 1 - .5 * oc
        amb, dif = np.array(L['amb']), np.array(L['dif'])
        c = (amb + dif * ndl[..., None]) * ao[..., None]
        c = c * (.86 + .28 * s.r.fbm(s.X, s.Z, 520, 3))[..., None]
        if L.get('brilho') is not None:         # o clarao do liquido sobe pelas margens
            liq = (s.H < s.nivel + 4)
            if liq.any():
                e = nd.distance_transform_edt(~liq) * CEL
                c = c + np.array(L['brilho']) * (np.exp(-e / L.get('alcance', 260)) * np.exp(-np.maximum(s.H - s.nivel, 0) / 420))[..., None]
        s.cor = c

    def clarao(s, x, z, cor, raio):
        q = np.hypot(s.X - x, s.Z - z)
        s.cor = s.cor + np.array(cor) * (np.exp(-(q / raio) ** 2))[..., None]
        s.brilhos.append((x, s.alt(x, z), z, cor, raio))

    # ---- pecas ----
    def poe(s, i, x, z, esc=1.0, giro=None, afunda=0.0, cor=(1, 1, 1), y=None, raio=None, folga=0.0, chapa=None):
        p = s.pecas[i]; P = p['P'] * esc
        a = s.rnd.uniform(0, 2 * np.pi) if giro is None else giro
        co, se = np.cos(a), np.sin(a)
        R = np.array([[co, 0, se], [0, 1, 0], [-se, 0, co]]); P = P @ R.T
        sx, sz = np.abs(P[..., 0]).max(), np.abs(P[..., 2]).max()
        if y is None:
            f = .35; g = [(0, 0), (-f, -f), (f, -f), (-f, f), (f, f)]
            y = min(float(s.alt(x + u * sx, z + v * sz)) for u, v in g)
        y -= afunda * p['size'][1] * esc
        s.objs.append((i, P + np.array([x, y, z], 'f4'), cor, R))
        rr = raio if raio is not None else 0
        if rr > 0: s.colisores.append((x, z, rr, y - 60, y + 260))
        s.ocupa.append((x, z, max(rr, .35 * max(sx, sz)) + folga))
        return y

    def livre(s, x, z, r):
        return all((x - a) ** 2 + (z - b) ** 2 > (r + c) ** 2 for a, b, c in s.ocupa)

    def espalha(s, ids, n, zona, esc=(.8, 1.2), afunda=.04, cor=(1, 1, 1), raio=0.0, junto=0.0, mancha=None, brilho=None, folga=40):
        """zona: (min, max) da distancia ate a borda, negativa dentro. raio: do colisor, por escala 1"""
        lo, hi = zona; feito = 0
        for _ in range(n * 40):
            if feito >= n: break
            x = s.rnd.uniform(s.x0 + 100, s.x0 + s.nx * CEL - 100); z = s.rnd.uniform(s.z0 + 100, s.z0 + s.nz * CEL - 100)
            d = float(s.em(s.d, x, z))
            if not lo < d < hi: continue
            if s.em(s.H, x, z) < s.nivel + 6 and not s.t.get('no_liquido'): continue
            if s.em(s.incl, x, z) > (1.6 if d > 0 else .7): continue
            if mancha is not None and s.r.fbm(np.array([x + 777.]), np.array([z]), 900, 2)[0] < mancha: continue
            i = ids[s.rnd.integers(len(ids))]; e = s.rnd.uniform(*esc)
            r = .3 * max(s.pecas[i]['size'][0], s.pecas[i]['size'][2]) * e
            if d < 0 and s.caminho is not None and s.em(s.caminho, x, z) < 110 + raio * e: continue
            if not s.livre(x, z, r * (.5 if junto else 1) + folga): continue
            s.poe(i, x, z, e, None, afunda, cor, raio=raio * e if raio else None)
            if brilho: s.clarao(x, z, *brilho)
            feito += 1
        return feito

    # ---- malha ----
    def malha(s):
        t = s.t; nx, nz = s.nx, s.nz
        ii, jj = np.meshgrid(np.arange(nx - 1), np.arange(nz - 1), indexing='ij'); ii, jj = ii.ravel(), jj.ravel()
        q = lambda a, b: (ii + a) * nz + jj + b
        # diagonal pela menor diferenca de altura
        H = s.H.ravel(); A, B, C, D = q(0, 0), q(1, 0), q(0, 1), q(1, 1)
        tri = np.concatenate([np.stack([A, B, C], 1), np.stack([D, C, B], 1)])     # mesma diagonal que alt()
        d = s.d.ravel()
        keep = d[tri].min(1) < t.get('ate', 900)
        keep &= ~((H[tri].max(1) < s.nivel - 60))
        tri = tri[keep]
        P = np.stack([s.X.ravel(), H, s.Z.ravel()], 1)
        # pesos das camadas por vertice
        inc = s.incl.ravel(); f = s.r.fbm(s.X, s.Z, 300, 3).ravel()
        rocha = np.maximum(suave(inc, .55, .95), suave(d, -70, 60) * t.get('pedra_na_borda', 1.0))
        cam = np.zeros(len(H))
        if s.caminho is not None:
            cam = 1 - suave(s.caminho.ravel() + (f - .5) * 170, t.get('larg', 95), t.get('larg', 95) + 90)
        man = suave(s.r.fbm(s.X + 777, s.Z, 900, 2).ravel() + (f - .5) * .25, t.get('mancha', .55), t.get('mancha', .55) + .1)
        perto = lambda w: nd.maximum_filter((w > .004).reshape(nx, nz), 3).ravel()
        rocha[rocha < .02] = 0
        cam = np.where(perto(rocha), 0, cam); cam[cam < .02] = 0       # nenhuma face fica com duas camadas: sem emenda
        if 'gelo' in t:
            gx, gz, gr = t['gelo']; g = 1 - suave(np.hypot(s.X - gx, s.Z - gz).ravel() + (f - .5) * 260, gr, gr + 160); man = np.maximum(man * (1 - g), g); cam = cam * (1 - g)
        man = np.where(perto(rocha) | perto(cam), 0, man)
        W = np.stack([rocha, cam, man], 1)
        Wf = W[tri].sum(1); k = Wf.argmax(1); k[Wf.max(1) < .001] = 3        # 3: so a base
        solido = s.andavel.ravel()[tri].all(1)
        cor = s.cor.reshape(-1, 3)
        T = t['tex']; esc = t.get('ladrilho', 256.0)
        G = []          # grupos: (material, P, UV0, UV1|None, cor, alfa)
        pt = P[tri]; ct = cor[tri]
        N = np.cross(pt[:, 1] - pt[:, 0], pt[:, 2] - pt[:, 0]); ax = np.abs(N).argmax(1); ax[np.abs(N[:, 1]) > .55 * np.linalg.norm(N, axis=1)] = 1
        def uv(sel, e, tri_eixo):
            p = pt[sel]; u = np.stack([p[..., 0], p[..., 2]], -1)
            if tri_eixo:
                a = ax[sel]
                u = np.where((a == 0)[:, None, None], np.stack([p[..., 2], -p[..., 1]], -1), u)
                u = np.where((a == 2)[:, None, None], np.stack([p[..., 0], -p[..., 1]], -1), u)
            c = np.floor(u.mean(1, keepdims=True) / e) * e
            return (u - c) / e
        for kk, nome in ((0, 'pedra'), (1, 'caminho'), (2, 'mancha'), (3, None)):
            for sol in (True, False):
                sel = np.nonzero((k == kk) & (solido == sol))[0]
                if not len(sel): continue
                a = np.ones((len(sel), 3)) if kk == 3 else W[tri[sel], kk]
                so2 = kk == 0
                if so2:         # pedra inteira: uma textura so
                    cheia = a.min(1) > .985
                    if cheia.any():
                        c = sel[cheia]; G.append((dict(tex=[T['pedra']], solido=sol), pt[c], uv(c, esc * 1.5, True), None, ct[c], np.ones((len(c), 3))))
                    sel, a = sel[~cheia], a[~cheia]
                    if not len(sel): continue
                if kk == 3: G.append((dict(tex=[T['base']], solido=sol), pt[sel], uv(sel, esc, False), None, ct[sel], a))
                else: G.append((dict(tex=[T['base'], T[nome]], solido=sol), pt[sel], uv(sel, esc, False), uv(sel, esc * (1.5 if kk == 0 else 1), kk == 0), ct[sel], a))
        # liquido: placa grande com a textura correndo
        lq = t.get('liquido')
        if lq:
            c4 = 4; lx, lz = np.arange(0, nx - 1, c4), np.arange(0, nz - 1, c4); q4 = []
            for a in lx:
                for b in lz:
                    a1, b1 = min(a + c4, nx - 1), min(b + c4, nz - 1)
                    if s.H[a:a1 + 1, b:b1 + 1].min() < s.nivel + 2 and s.d[a:a1 + 1, b:b1 + 1].min() < 1500:
                        X0, X1, Z0, Z1 = s.X[a, b], s.X[a1, b], s.Z[a, b], s.Z[a, b1]; y = s.nivel
                        q4 += [[(X0, y, Z0), (X1, y, Z0), (X0, y, Z1)], [(X1, y, Z1), (X0, y, Z1), (X1, y, Z0)]]
            if q4:
                p = np.array(q4); e = lq.get('ladrilho', 512.0); u = np.stack([p[..., 0], p[..., 2]], -1); u = (u - np.floor(u.mean(1, keepdims=True) / e) * e) / e
                cl = np.ones(p.shape) * np.array(lq.get('cor', (1, 1, 1))) * (.8 + .4 * s.r.fbm(p[..., 0], p[..., 2], 700, 2))[..., None]
                G.append((dict(tex=[T['liquido']], solido=False, transp=lq.get('transp', 0), corre=lq.get('corre', 15), dois=False), p, u, None, cl, np.full(p.shape[:2], 1 - lq.get('transp', 0))))
        # pecas
        amb, dif = np.array(t['luz']['amb']), np.array(t['luz']['dif'])
        for (i, P_, cr, R) in s.objs:
            pc = s.pecas[i]
            N = np.cross(P_[:, 1] - P_[:, 0], P_[:, 2] - P_[:, 0]); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
            # normal suave por posicao
            q = np.round(P_.reshape(-1, 3)).astype(int); _, w = np.unique(q, axis=0, return_inverse=True); w = w.ravel()
            nv = np.zeros((w.max() + 1, 3)); np.add.at(nv, w, np.repeat(-N, 3, 0)); nv /= np.linalg.norm(nv, axis=1, keepdims=True) + 1e-9
            nl = np.clip(.35 + .65 * (nv[w] @ s.sol), 0, 1).reshape(-1, 3)
            y0, y1 = P_[..., 1].min(), P_[..., 1].max(); ch = (P_[..., 1] - y0) / max(y1 - y0, 1)
            c = (amb + dif * nl[..., None]) * (.72 + .38 * ch[..., None])
            for (bx, by, bz, bc, br) in s.brilhos:
                dd = np.linalg.norm(P_ - np.array([bx, by + 60, bz]), axis=-1)
                if dd.min() < br * 2: c = c + np.array(bc) * np.exp(-(dd / br) ** 2)[..., None]
            if t['luz'].get('brilho') is not None:
                mx, mz = float(P_[..., 0].mean()), float(P_[..., 2].mean())
                if s.em(s.H, mx, mz) < s.nivel + 200:
                    c = c + np.array(t['luz']['brilho']) * .8 * np.exp(-np.maximum(P_[..., 1] - s.nivel, 0) / 260)[..., None]
            c = c * np.array(cr)
            for m in np.unique(pc['M']):
                sel = pc['M'] == m
                G.append((dict(cru=pc['mats'][int(m)]), P_[sel], pc['UV'][sel], None, c[sel], np.ones((sel.sum(), 3))))
        return G

    def paredes(s):
        """colisores: prismas de 8 lados sem tampa, invisiveis, dos troncos e pedras"""
        T = []
        for (x, z, r, y0, y1) in s.colisores:
            a = np.arange(8) * np.pi / 4 + .2; X, Z = x + r * np.cos(a), z + r * np.sin(a)
            for k in range(8):
                j = (k + 1) % 8
                T += [[(X[k], y0, Z[k]), (X[k], y1, Z[k]), (X[j], y0, Z[j])], [(X[j], y1, Z[j]), (X[j], y0, Z[j]), (X[k], y1, Z[k])]]
        return np.array(T, float).reshape(-1, 3, 3)


def material(m):
    if 'cru' in m:
        b = bytearray(m['cru'][0]); nomes = m['cru'][1]; struct.pack_into('<I', b, 168, struct.unpack_from('<I', b, 168)[0] & ~1)
        n = struct.unpack_from('<I', b, 4)[0]
        if n > 1 and not struct.unpack_from('<I', b, 112)[0]:       # as pecas so guardam a primeira textura
            struct.pack_into('<I', b, 4, 1); nomes = b'\0'.join(nomes.split(b'\0')[:2]) + b'\0'
            for o in (12, 44, 76): struct.pack_into('<I', b, o, 0)
        return bytes(b), nomes
    b = bytearray(320); tx = m.get('tex') or []
    struct.pack_into('<II', b, 0, 1, len(tx))
    for k in range(len(tx)): struct.pack_into('<I', b, 8 + 4 * k, 0x70000000)
    if len(tx) > 1: struct.pack_into('<I', b, 44, MISTURA)
    if m.get('corre'): struct.pack_into('<I', b, 72, m['corre'])
    struct.pack_into('<II', b, 116, m.get('mistura', 1 if m.get('transp') else 0), 1)
    struct.pack_into('<I', b, 124, 1 if m.get('dois') else 0)
    struct.pack_into('<3f', b, 132, .588, .588, .588); struct.pack_into('<f', b, 144, m.get('transp', 0))
    struct.pack_into('<II', b, 164, 0 if tx else INVISIVEL, SOLIDO if m.get('solido') else 0)
    return bytes(b), b''.join(PRE.encode() + n.encode() + b'\0\0' for n in tx)


def grava(caminho, modelo, G, origem, servidor=False):
    """G: grupos (material, P[n,3,3], UV0, UV1, cor, alfa). servidor: so o que e solido, sem textura"""
    if servidor: G = [(dict(solido=True), P, None, None, None, None) for m, P, *_ in G if m.get('solido')]
    mats, chave = [], {}
    P, U0, U1, C, M = [], [], [], [], []; tem2 = []
    for m, p, u0, u1, c, a in G:
        k = material(m)
        if k not in chave: chave[k] = len(mats); mats.append(k)
        n = len(p); P.append(p); M.append(np.full(n, chave[k]))
        U0.append(np.zeros((n, 3, 2)) if u0 is None else u0); U1.append(np.zeros((n, 3, 2)) if u1 is None else u1)
        tem2.append(np.full(n, (u0 is not None) + (u1 is not None)))
        cc = np.full((n, 3, 4), 255.0)
        if c is not None: cc[..., 0], cc[..., 1], cc[..., 2] = c[..., 2] * 255, c[..., 1] * 255, c[..., 0] * 255; cc[..., 3] = a * 255
        C.append(np.clip(cc, 0, 340))
    P, U0, U1, C, M, T2 = map(np.concatenate, (P, U0, U1, C, M, tem2)); C[..., 3] = np.minimum(C[..., 3], 255)
    P = P + np.array(origem, float)
    o = np.argsort(M, kind='stable'); P, U0, U1, C, M, T2 = P[o], U0[o], U1[o], C[o], M[o], T2[o]
    N = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); ln = np.linalg.norm(N, axis=1); ok = ln > .01
    P, U0, U1, C, M, T2, N, ln = (v[ok] for v in (P, U0, U1, C, M, T2, N, ln))
    q = np.concatenate([np.round(P.reshape(-1, 3) * 256), np.round(C.reshape(-1, 4))], 1).astype('<i4')
    uq, inv = np.unique(np.ascontiguousarray(q).view(np.dtype((np.void, 28))), return_inverse=True)
    uq = uq.view('<i4').reshape(-1, 7); fv = inv.reshape(-1, 3)
    nv, nf = len(uq), len(fv)
    V = np.zeros(nv, V_T); V['xyz'] = uq[:, :3]; V['cor'] = uq[:, 3:]
    TL = 0x10000000; F = np.zeros(nf, F_T); F['v'][:, :3] = fv; F['v'][:, 3] = M
    i1 = np.cumsum(T2 > 0) - 1; n1 = int((T2 > 0).sum()); i2 = np.cumsum(T2 > 1) - 1; n2 = int((T2 > 1).sum())
    F['tl'] = np.where(T2 > 0, TL + 32 * i1, 0); F['n'][:, :3] = np.trunc(N / ln[:, None] * 32767)
    L = np.zeros(n1 + n2, L_T); a = T2 > 0; L['u'][:n1] = U0[a][..., 0]; L['v'][:n1] = U0[a][..., 1]
    L['prox'][:n1] = np.where(T2[a] > 1, TL + 32 * (n1 + i2[a]), 0); b = T2 > 1; L['u'][n1:] = U1[b][..., 0]; L['v'][n1:] = U1[b][..., 1]
    # listas por celula de 64
    # quem anda so consulta a celula dele e a de tras: o chao solido entra 32 antes, senao o passo para a celula seguinte
    # nao acha chao e o personagem trava na linha
    cx = np.floor(P[..., 0]).astype(int); cz = np.floor(P[..., 2]).astype(int)
    antes = 32 * np.array([struct.unpack_from('<I', b_, 168)[0] & SOLIDO for b_, _ in mats])[M]
    x0, x1, z0, z1 = cx.min(1) - antes >> 6, cx.max(1) >> 6, cz.min(1) - antes >> 6, cz.max(1) >> 6; w, h = np.minimum(x1 - x0 + 1, 256), np.minimum(z1 - z0 + 1, 256)
    r = np.repeat(np.arange(nf), w * h); k = np.arange(len(r)) - np.repeat(np.cumsum(w * h) - w * h, w * h)
    cel = ((z0[r] + k // w[r]) & 255) * 256 + ((x0[r] + k % w[r]) & 255); o = np.argsort(cel, kind='stable'); cel, r = cel[o], r[o]
    uc, ini, qt = np.unique(cel, return_index=True, return_counts=True)
    partes = []
    for i, n in zip(ini, qt): partes += [np.array([n + 1, n], '<u4'), r[i:i + n].astype('<u4')]
    lista = np.concatenate(partes)
    tb = open(modelo, 'rb').read(0x402A0); head = bytearray(tb); H = b'SMD Stage data Ver 0.80'
    head[0:24] = H + b'\0' * (24 - len(H)); struct.pack_into('<ii', head, 24, 0, len(mats)); struct.pack_into('<I', head, 0x22C, 0)
    g = np.zeros(65536, '<u4'); g[(uc % 256) * 256 + uc // 256] = 1; head[0x230:0x230 + 0x40000] = g.tobytes()
    vals = [0, 0, 0, 0, 0, 0x20000000, 0x30000000, TL, 0, 0x40000000, 0, 0x50000000, nv, nf, n1 + n2, 0, 0]
    struct.pack_into('<17I', head, 0x40230, *vals)
    struct.pack_into('<II', head, 0x40288, 0x60000000, len(lista) - len(uc))
    struct.pack_into('<4i', head, 0x40290, int(V['xyz'][:, 0].min()), int(V['xyz'][:, 2].min()), int(V['xyz'][:, 0].max()), int(V['xyz'][:, 2].max()))
    out = [bytes(head), struct.pack('<IIIiii', 0, 0x50000000, len(mats), 0, len(mats), 0) + bytes(64)]
    for b_, bl in mats: out += [b_, struct.pack('<i', len(bl)), bl]
    out += [V.tobytes(), F.tobytes(), L.tobytes(), lista.tobytes()]
    open(caminho, 'wb').write(b''.join(out))
    return nv, nf, len(mats)
