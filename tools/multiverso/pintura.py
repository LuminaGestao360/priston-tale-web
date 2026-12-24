"""Renova as pinturas de Ricarten e de Pillai quase sem mudar o peso: mesmo nome e mesmo tamanho (so as gramas de 64 pontos
passam para 128). O dono nao quer cara artificial: pedra gasta, tons proximos, nada de cor viva nem de desenho que se repete. Parte sempre da pintura original, guardada no git, entao pode rodar de novo.

    python3 tools/multiverso/pintura.py             (precisa de numpy, pillow e scipy)
"""
import io, os, subprocess, sys
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as nd
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'conjuntos'))
import smd as conj
from modelo import RAIZ

ORIGEM = '9fdb6fa6'                                         # commit com as pinturas de antes
PASTAS = {'r': 'data/Field/Ricarten/', 'p': 'data/Field/forever-fall/'}
P = PASTAS['r']


def original(nome, P=P):
    d = subprocess.run(['git', 'show', '%s:%s%s' % (ORIGEM, P, nome)], cwd=RAIZ, capture_output=True, check=True).stdout
    t = '/tmp/mv_orig_' + nome; open(t, 'wb').write(d); return np.array(conj.imload(t).convert('RGB'), float)


def salva(nome, a, P=P): Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(os.path.join(RAIZ, P, nome), 'BMP')
def lum(a): return a @ [.3, .59, .11]
def borra(a, s): return nd.gaussian_filter(a, s if a.ndim == 2 else (s, s, 0), mode='wrap')


def cor(a, sat=1.2, contraste=1.1, tom=(1, 1, 1), ganho=1.):
    l = lum(a)[..., None]; a = l + (a - l) * sat; m = a.mean(); return ((a - m) * contraste + m) * ganho * np.array(tom)


def nitido(a, s=1.2, k=.7): return a + (a - borra(a, s)) * k


def ruido(g, n, s):
    a = borra(g.random((n, n)), s); return (a - a.mean()) / a.std()


def torta(r, g, forca=2.2, s=5):
    """Entorta as beiradas das pedras, para nenhuma linha ficar reta."""
    n = r.shape[0]; y, x = np.mgrid[:n, :n]; dy, dx = [ruido(g, n, s) * forca * .6 + ruido(g, n, 1.6) * forca * .3 for _ in range(2)]
    return r[np.round(y + dy).astype(int) % n, np.round(x + dx).astype(int) % n]


def pavimento(r, velha, tons, junta=1.7, relevo=17, musgo=(82, 90, 54), semente=1, torto=1.):
    """r = numero da pedra em cada ponto; velha = a pintura de antes, que empresta o grao e as manchas da pedra de verdade.
    Cada pedra tem tom proprio, quina gasta (clara em cima, escura embaixo) e a junta tem terra e musgo falhado."""
    g = np.random.default_rng(semente); r = torta(r, g, torto); n = r.shape[0]; k = r.max() + 1
    b = (r != np.roll(r, 1, 0)) | (r != np.roll(r, 1, 1)); d = nd.distance_transform_edt(~np.tile(b, (3, 3)))[n:2 * n, n:2 * n] + ruido(g, n, 2) * .55
    cores = np.array(tons, float)[g.integers(0, len(tons), k)] * (1 + .06 * (g.random((k, 1)) * 2 - 1))
    v = lum(velha); grao = np.clip(v - borra(v, 6), -15, 15); mancha = np.roll(borra(v, 5) - borra(v, 40), n // 3, 1)
    # as juntas velhas sumiriam no grao: onde ele e muito escuro, vale menos
    grao = np.where(grao < 0, grao * .45, grao * .9)
    o = cores[r] + (grao + mancha * .7 + ruido(g, n, 1) * 3 + ruido(g, n, 12) * 5)[..., None]
    gasto = np.clip(.75 + ruido(g, n, 9) * .3, .3, 1.1)
    h = borra(np.clip((d - junta * .5) / 3., 0, 1), .8); gy, gx = np.roll(h, -1, 0) - np.roll(h, 1, 0), np.roll(h, -1, 1) - np.roll(h, 1, 1)
    o += ((gy + gx) * relevo * gasto)[..., None]
    q = (borra(np.clip(1.25 - d / junta, 0, 1), .6) * np.clip(.82 + ruido(g, n, 6) * .16, .45, 1))[..., None]; v = np.clip(.45 + ruido(g, n, 9) * .5, 0, 1)[..., None]
    j = np.array(musgo) * v + np.array([92, 85, 72]) * (1 - v) + (ruido(g, n, .8) * 8)[..., None]
    return o * (1 - q) + j * q


def lajes(n=256, u=32, semente=1):
    """Lajes retangulares de tamanhos variados, encaixadas e com a emenda certa nas bordas."""
    g = np.random.default_rng(semente); m = n // u; c = -np.ones((m, m), int); k = 0
    for y in range(m):
        for x in range(m):
            if c[y, x] >= 0: continue
            for h, w in [[(2, 2), (1, 2), (2, 1), (1, 3), (1, 1)][i] for i in g.permutation(4)] + [(1, 1)]:
                ys, xs = (y + np.arange(h)) % m, (x + np.arange(w)) % m
                if (c[np.ix_(ys, xs)] < 0).all(): c[np.ix_(ys, xs)] = k; k += 1; break
    return np.kron(c, np.ones((u, u), int))


def irregulares(n=256, q=7, semente=2):
    """Pedras irregulares (cada ponto pertence ao centro mais proximo), com a emenda certa nas bordas."""
    g = np.random.default_rng(semente); i = np.arange(q * q); p = np.stack([i // q, i % q], 1) + .5 + (g.random((q * q, 2)) - .5) * .72; p *= n / q
    y, x = np.mgrid[:n, :n]; d = np.stack([np.abs(y[..., None] - p[:, 0]), np.abs(x[..., None] - p[:, 1])]); d = np.minimum(d, n - d)
    return np.argmin(d[0] ** 2 + d[1] ** 2, -1)


def folhas(velha, claro, escuro, n=128, quantas=4200, semente=3, tam=(12, 20)):
    """Relva desenhada folha por folha, com as manchas de cor da pintura velha por baixo."""
    from PIL import ImageDraw
    g = np.random.default_rng(semente); k = 4; N = n * k
    fundo = np.array(Image.fromarray(np.clip(velha, 0, 255).astype('u1')).resize((n, n), Image.BICUBIC), float); fundo = borra(fundo, 3)
    im = Image.new('RGB', (N, N), tuple(int(c * .8) for c in escuro)); d = ImageDraw.Draw(im); m1 = ruido(g, n, 9)
    for i in range(quantas):
        f = i / quantas; x, y = g.random(2) * N; t = tam[0] + tam[1] * g.random(); a = -np.pi / 2 + g.normal() * .65; w = 1.6 + 1.2 * g.random()
        c = np.array(escuro) * (1 - f) + np.array(claro) * f; c = c * (.86 + .2 * g.random() + .1 * m1[int(y) // k, int(x) // k]) + np.array([16, 4, 0]) * max(0, g.normal())
        for sx in (-N, 0, N):
            for sy in (-N, 0, N):
                if -50 < x + sx < N + 50 and -50 < y + sy < N + 50:
                    p = (x + sx, y + sy); d.polygon([(p[0] - w, p[1]), (p[0] + w, p[1]), (p[0] + t * np.cos(a), p[1] + t * np.sin(a))], tuple(int(max(0, min(255, v))) for v in c))
    f = np.array(im.resize((n, n), Image.LANCZOS), float); return f + (fundo - fundo.mean((0, 1))) * .8


def detalha(a, semente, fibra=6):
    """Pintura de 64 pontos para 128: mesma cor e mesmas manchas (o mapa emenda umas nas outras), com fibra fina em vez de borrao."""
    g = np.random.default_rng(semente); n = 128; b = np.stack([nd.zoom(np.pad(a[..., c], 4, 'wrap'), 2, order=3)[8:8 + n, 8:8 + n] for c in range(3)], -1)
    b = nitido(b, 1.6, .35); f = nd.gaussian_filter(g.random((n, n)), (1.5, .5), mode='wrap'); f = (f - f.mean()) / f.std()
    t = ruido(g, n, .6); return b + (f * fibra + t * 4)[..., None] * np.array([1.05, 1, .8])


CLARAS = [(184, 176, 160), (192, 183, 166), (177, 172, 162), (188, 177, 158), (174, 171, 166), (186, 180, 168)]


def ricarten():
    o = {}; v = original
    o['riy-f027.bmp'] = pavimento(lajes(), v('riy-f027.bmp'), CLARAS)
    o['riy-w028.bmp'] = pavimento(irregulares(), v('riy-w028.bmp'), CLARAS, semente=2, torto=1.8)
    o['riy-f029.bmp'] = pavimento(irregulares(128, 4, 5), v('riy-f029.bmp'), [(150, 142, 128), (144, 138, 129), (154, 144, 127)], semente=4, torto=1.2)
    o['eye_ground01.BMP'] = pavimento(lajes(128, 16, 6), v('eye_ground01.BMP'), [(148, 143, 131), (142, 139, 131), (153, 146, 131)], semente=6, junta=1.2, torto=.6)
    o['fg_1_04.bmp'] = folhas(v('fg_1_04.bmp'), (118, 136, 58), (48, 68, 27))
    for n in ('riy-w044.bmp', 'riy-f028.bmp', 'wall_st.BMP', 'wall_st05.bmp', 'eye_bgline01.BMP', 'roof_topline.BMP', 'arch_bg.BMP', 'riy-w013.bmp', 'riy-f016.bmp',
              'old_w.BMP', 'riy-f001.bmp', 'riy-w029.bmp', 'riy-w058.bmp', 'riy-w059.bmp', 'riy-w071.bmp', 'riy-w055.bmp', 'riy-w056.bmp', 'riy-f024.bmp', 'pillar01.BMP', 'tu_wall.bmp'):
        o[n] = nitido(cor(v(n), 1.12, 1.07, (1.03, 1.0, .96), 1.06), 1.2, .4)
    for n in ('tem_roof_w_b.BMP', 'tem_roof_w.BMP'): o[n] = nitido(cor(v(n), 1.12, 1.1, (.98, 1.01, 1.01), 1.04), 1.0, .4)
    return o


def pillai():
    v = lambda n: original(n, PASTAS['p']); o = {}
    for i, n in enumerate(('la_1_02', 'la_1_03', 'la_1_04', 'la_1_05', 'lb_1_03', 'lb_1_05', 'lb_2_03', 'li003', 'mo_g_046')): o[n + '.bmp'] = detalha(v(n + '.bmp'), 20 + i, 6 if n[1] in 'ai' else 4)
    o['mo_g_043.bmp'] = nitido(cor(v('mo_g_043.bmp'), 1.04, 1.06, ganho=1.03), 1., .4)
    # pedras maiores e mais calmas: a de antes, vista de longe, virava um chuvisco
    o['ma_1_01.bmp'] = pavimento(irregulares(256, 5, 8), v('ma_1_01.bmp'), [(178, 164, 138), (188, 173, 146), (168, 157, 136), (182, 160, 128), (172, 166, 148), (184, 172, 150)], musgo=(128, 104, 52), semente=8, torto=2.2)
    for n in ('www.BMP', 'www_2.BMP', 'www_m.BMP', 'mo_g_051.bmp', 'mo_te1.BMP', 'mo_g_040.bmp', 'na01_06.bmp', *('ff%s.bmp' % i for i in ('04', '05', '07', '08', '10', '11', '12'))):
        o[n] = nitido(cor(v(n), 1.06, 1.07), 1.1, .4)
    return o


if __name__ == '__main__':
    lista = []                                              # dados.sh leva estes nomes para a VPS
    for k, feitas in (('r', ricarten()), ('p', pillai())):
        for n, a in feitas.items():
            P = PASTAS[k]; salva(n, a, P); print(P + n, a.shape[:2]); lista.append(P[5:] + n)
            for i in (1, 2):                                # as versoes menores que o jogo usa de longe
                m = n[:-4] + '_mm%d.bmp' % i
                if os.path.exists(os.path.join(RAIZ, P, m)):
                    t = original(m, P).shape; salva(m, np.array(Image.fromarray(np.clip(a, 0, 255).astype('u1')).resize((t[1], t[0]), Image.BOX), float), P); lista.append(P[5:] + m)
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pinturas.txt'), 'w').write('\n'.join(sorted(lista)) + '\n')
