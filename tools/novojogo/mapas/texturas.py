"""Texturas do chao dos mapas do Novo Jogo+: tintas novas sobre chaos do proprio jogo, mais as rachaduras de brasa
e de sangue feitas aqui. Grava em data/Field/old/novo/."""
import io, os
import numpy as np
from PIL import Image, ImageFile
from scipy import ndimage as nd

ImageFile.LOAD_TRUNCATED_IMAGES = True


def acha(raiz, rel):
    cur = raiz
    for p in rel.replace('\\', '/').split('/'):
        e = next((e for e in os.listdir(cur) if e.lower() == p.lower()), None)
        if e is None: raise FileNotFoundError(rel)
        cur = os.path.join(cur, e)
    return cur


def abre(cam):
    b = bytearray(open(cam, 'rb').read()); m = bytes(b[:2])
    if m == b'A8':
        for x in range(2, 14): b[x] = (b[x] - x * x) & 255
        b[:2] = b'BM'
    elif m == b'G8':
        for x in range(18): b[x] = (b[x] - x * x) & 255
        b[0] = b[1] = 0
    return Image.open(io.BytesIO(bytes(b)), formats=['BMP'] if b[:2] == b'BM' else ['TGA']).convert('RGB')


def tinta(im, cor, sat=0.0, ganho=1.0, contraste=1.0, lado=256):
    """im em cinza (guardando 'sat' da cor propria), com contraste, vezes a cor"""
    a = np.asarray(im.resize((lado, lado), Image.LANCZOS), float) / 255
    g = (a @ [.3, .59, .11])[..., None]; a = g + (a - g) * sat; m = a.mean()
    a = np.clip((a - m) * (1 + (contraste - 1) * .45) + m, 0, 1); a = a / max(a.mean(), 1e-3) * .42
    return np.clip(a * np.array(cor) * ganho, 0, 1)


def rachaduras(lado, celulas, semente, larg):
    """celulas de voronoi que se repetem nas bordas; devolve 0..1, 1 na rachadura"""
    r = np.random.default_rng(semente); p = r.random((celulas, 2)) * lado
    p = np.concatenate([p + [i * lado, j * lado] for i in (-1, 0, 1) for j in (-1, 0, 1)])
    y, x = np.mgrid[0:lado, 0:lado]
    q = nd.gaussian_filter(r.random((2, lado, lado)), (0, 6, 6), mode='wrap'); q = (q - .5) * 160
    from scipy.spatial import cKDTree
    d, _ = cKDTree(p).query(np.stack([(x + q[0]).ravel(), (y + q[1]).ravel()], 1), k=2)
    e = (d[:, 1] - d[:, 0]).reshape(lado, lado)
    return np.clip(1 - e / larg, 0, 1)


def brasa(base, cor, celulas=16, semente=1, larg=5.0, halo=.35):
    k = rachaduras(base.shape[0], celulas, semente, larg)
    h = nd.gaussian_filter(k, 7, mode='wrap'); h = h / h.max()
    cor = np.array(cor)
    return np.clip(base * (1 - k[..., None] * .8) + cor * (k ** 1.3)[..., None] + cor * .55 * halo * h[..., None], 0, 1)


def redemoinho(lado=256):
    """luz do portal: bracos em espiral sobre preto (soma na tela)"""
    y, x = np.mgrid[0:lado, 0:lado] / (lado - 1.0) * 2 - 1; r = np.hypot(x, y); a = np.arctan2(y, x)
    v = (.5 + .5 * np.sin(a * 5 + r * 13)) ** 1.6 * .6 + (.5 + .5 * np.sin(a * 3 - r * 21 + 1)) ** 3 * .35 + np.exp(-(r * 3.2) ** 2) * .9
    v = np.clip(v * np.clip((1 - r) * 5, 0, 1) + np.exp(-((r - .93) * 16) ** 2) * .5, 0, 1) * (r < 1)
    return np.repeat(v[..., None], 3, 2)


def grava(cam, a):
    os.makedirs(os.path.dirname(cam), exist_ok=True)
    Image.fromarray((a * 255).astype('u1')).save(cam, 'BMP')


def peca(raiz, rel, maximo=256):
    """textura original de uma peca, com a transparencia (so para as fotos e o mapa pequeno)"""
    try: b = bytearray(open(acha(raiz, rel), 'rb').read())
    except (FileNotFoundError, IsADirectoryError): return None
    m = bytes(b[:2])
    if m == b'A8':
        for x in range(2, 14): b[x] = (b[x] - x * x) & 255
        b[:2] = b'BM'
    elif m == b'G8':
        for x in range(18): b[x] = (b[x] - x * x) & 255
        b[0] = b[1] = 0
    try: im = Image.open(io.BytesIO(bytes(b)), formats=['BMP'] if b[:2] == b'BM' else ['TGA']).convert('RGBA')
    except Exception: return None
    im.thumbnail((maximo, maximo)); return im
