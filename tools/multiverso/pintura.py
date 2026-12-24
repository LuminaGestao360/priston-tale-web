"""Renova as pinturas de chao, grama, escada, parede e telhado de Ricarten sem mudar o peso: mesmo nome e mesmo tamanho
(so a grama passa de 64 para 128 pontos). Parte sempre da pintura original, guardada no git, entao pode rodar de novo.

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
P = 'data/Field/Ricarten/'


def original(nome):
    d = subprocess.run(['git', 'show', '%s:%s%s' % (ORIGEM, P, nome)], cwd=RAIZ, capture_output=True, check=True).stdout
    t = '/tmp/mv_orig_' + nome; open(t, 'wb').write(d); return np.array(conj.imload(t).convert('RGB'), float)


def salva(nome, a): Image.fromarray(np.clip(a, 0, 255).astype('u1')).save(os.path.join(RAIZ, P, nome), 'BMP')
def lum(a): return a @ [.3, .59, .11]
def borra(a, s): return nd.gaussian_filter(a, s if a.ndim == 2 else (s, s, 0), mode='wrap')


def cor(a, sat=1.2, contraste=1.1, tom=(1, 1, 1), ganho=1.):
    l = lum(a)[..., None]; a = l + (a - l) * sat; m = a.mean(); return ((a - m) * contraste + m) * ganho * np.array(tom)


def nitido(a, s=1.2, k=.7): return a + (a - borra(a, s)) * k


def ruido(g, n, s):
    a = borra(g.random((n, n)), s); return (a - a.mean()) / a.std()


def pavimento(r, tons, junta=2.0, relevo=20, grao=5, musgo=(92, 104, 58), semente=1):
    """r = numero da pedra em cada ponto. Cada pedra ganha tom proprio, quina clara em cima e escura embaixo; a junta e fina, com musgo leve."""
    g = np.random.default_rng(semente); n = r.shape[0]; k = r.max() + 1
    b = (r != np.roll(r, 1, 0)) | (r != np.roll(r, 1, 1)); d = nd.distance_transform_edt(~np.tile(b, (3, 3)))[n:2 * n, n:2 * n] + ruido(g, n, 2) * .35
    cores = np.array(tons, float)[g.integers(0, len(tons), k)] * (1 + .07 * (g.random((k, 1)) * 2 - 1))
    o = cores[r] + (ruido(g, n, .7) * grao + ruido(g, n, 3) * grao * .9 + ruido(g, n, 14) * grao * .8)[..., None]
    h = borra(np.clip((d - junta * .5) / 3.5, 0, 1), .7); gy, gx = np.roll(h, -1, 0) - np.roll(h, 1, 0), np.roll(h, -1, 1) - np.roll(h, 1, 1)
    o += ((gy + gx) * relevo)[..., None]
    q = borra(np.clip(1.3 - d / junta, 0, 1), .5)[..., None]; v = np.clip(.5 + ruido(g, n, 7) * .5, 0, 1)[..., None]
    j = np.array(musgo) * v + np.array([98, 90, 76]) * (1 - v) + (ruido(g, n, .8) * 7)[..., None]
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


def grama(n=128, semente=3):
    """Grama com folhas e poucas flores miudas."""
    g = np.random.default_rng(semente); k = 4; im = Image.new('RGB', (n * k, n * k), (38, 62, 18))
    from PIL import ImageDraw
    d = ImageDraw.Draw(im); N = n * k
    for i in range(5200):
        f = i / 5200; x, y = g.random(2) * N; t = 16 + 26 * g.random(); a = -np.pi / 2 + (g.random() - .5) * 2.0
        c = np.array([40, 68, 22]) * (1 - f) + np.array([100, 136, 50]) * f; c = c * (.8 + .4 * g.random()) + np.array([14, 6, 0]) * g.random()
        for sx in (-N, 0, N):
            for sy in (-N, 0, N):
                if -50 < x + sx < N + 50 and -50 < y + sy < N + 50:
                    p = (x + sx, y + sy); d.polygon([(p[0] - 3, p[1]), (p[0] + 3, p[1]), (p[0] + t * np.cos(a), p[1] + t * np.sin(a))], tuple(int(v) for v in c))
    for i in range(9):
        x, y = 30 + g.random(2) * (N - 60); c = [(250, 246, 235), (255, 214, 92), (206, 160, 255)][i % 3]
        for b in range(5): u = b * 2 * np.pi / 5; d.ellipse([x + 7 * np.cos(u) - 5, y + 7 * np.sin(u) - 5, x + 7 * np.cos(u) + 5, y + 7 * np.sin(u) + 5], c)
        d.ellipse([x - 4, y - 4, x + 4, y + 4], (240, 170, 40))
    return np.array(im.resize((n, n), Image.LANCZOS), float)


CLARAS = [(181, 173, 155), (190, 181, 162), (172, 169, 161), (186, 172, 150), (168, 168, 168)]


def tudo():
    o = {}
    o['riy-f027.bmp'] = pavimento(lajes(), CLARAS)
    o['riy-w028.bmp'] = pavimento(irregulares(), CLARAS, semente=2)
    o['riy-f029.bmp'] = pavimento(irregulares(128, 4, 5), [(150, 142, 128), (140, 136, 130), (158, 146, 126)], semente=4)
    o['fg_1_04.bmp'] = grama()
    for n in ('riy-w044.bmp', 'riy-f028.bmp', 'wall_st.BMP', 'wall_st05.bmp', 'eye_bgline01.BMP', 'roof_topline.BMP', 'arch_bg.BMP', 'riy-w013.bmp', 'old_w.BMP', 'riy-f016.bmp'):
        o[n] = nitido(cor(original(n), 1.22, 1.12, (1.05, 1.0, .94), 1.06), 1.2, .55)
    for n in ('tem_roof_w_b.BMP', 'tem_roof_w.BMP'):
        o[n] = nitido(cor(original(n), 1.35, 1.15, (.96, 1.03, 1.05), 1.06), 1.0, .5)
    return o


if __name__ == '__main__':
    for n, a in tudo().items():
        salva(n, a); print(n, a.shape[:2])
        for i in (1, 2):                                    # as versoes menores que o jogo usa de longe
            m = n[:-4] + '_mm%d.bmp' % i
            if os.path.exists(os.path.join(RAIZ, P, m)):
                t = original(m).shape; salva(m, np.array(Image.fromarray(np.clip(a, 0, 255).astype('u1')).resize((t[1], t[0]), Image.BOX), float))
