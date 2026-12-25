"""Set Divino: Armadura Divina (DA317) e Roupao Divino (DA417), corpo 045 das 11 classes.

  python3 -I tools/divinos/gerar.py [pasta do site]

Parte da Armadura Magica (corpo 025), que nenhum monstro solta, e pinta copias das texturas: metal em ouro,
pedras e tecidos na cor do deus que guarda a classe. O original nao muda. Os numeros do item sao os do
Eternal (DA316, DA416): a forca do set divino ainda nao foi decidida. Pode rodar de novo.
As linhas do C++ (sinItem_Divino.h, playmodel.h) sao escritas a mao.
"""
import hashlib, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.dont_write_bytecode = True
sys.path.insert(0, ROOT + '/tools/conjuntos')
import numpy as np
from PIL import Image
from chave_inx import corrigir
from smd import load, imload, render, Tex

CHAR = ROOT + '/data/char/tmABCD'; ITEMS = ROOT + '/data/image/Sinimage/Items'
OPEN = ROOT + '/[project]/dist/server/GameServer/OpenItem'
DEUS = dict(Migal=(255, 70, 50), Midranda=(80, 110, 255), Muspell=(120, 220, 255), Ramiel=(70, 235, 160))
GUARDA = dict(b='Migal', mb='Migal', e='Migal', a='Midranda', ma='Midranda', me='Midranda',
              d='Muspell', md='Muspell', f='Muspell', c='Ramiel', mc='Ramiel')
OURO = np.array([[184, 118, 28], [240, 184, 62], [255, 230, 150], [255, 252, 232]], float)
SK = dict(ma='m1', md='m3')
written = set()
def put(path, data): open(path, 'wb').write(data); written.add(os.path.relpath(path, ROOT))

def pintar(im, cor):
    alfa = im.getchannel('A') if im.mode == 'RGBA' else None
    a = np.asarray(im.convert('RGB')).astype(np.float32)
    mx = a.max(-1) / 255; mn = a.min(-1) / 255; d = mx - mn; dd = np.where(d == 0, 1, d); r, g, b = a[..., 0] / 255, a[..., 1] / 255, a[..., 2] / 255
    h = np.where(mx == r, ((g - b) / dd) % 6, np.where(mx == g, (b - r) / dd + 2, (r - g) / dd + 4)) * 60
    s = np.where(mx == 0, 0, d / np.where(mx == 0, 1, mx)); luz = a @ np.array([.3, .59, .11]) / 255
    fora = mx < .012                                                       # preto puro: recorte da textura
    pele = (h > 8) & (h < 42) & (s > .22) & (s < .75) & (mx > .38)
    lo, hi = np.percentile(luz[luz > .03], [2, 97]); t = np.clip((luz - lo) / (hi - lo + 1e-6), 0, 1) ** .92
    # a sombra do metal e esmalte na cor do deus; do meio-tom para cima, ouro
    fundo = np.array(cor, float); ouro = np.vstack([fundo * .08, fundo * .3, fundo * .52, OURO])
    metal = np.stack([np.interp(t, [0, .12, .28, .44, .68, .9, 1], ouro[:, i]) for i in range(3)], -1)
    k = np.clip(mx * 1.15, 0, 1)[..., None]; c = np.array(cor, float)
    pedra = np.where(k < .6, c * k / .6, c + (255 - c) * (k - .6) / .4)
    q = (np.clip((s - .38) / .15, 0, 1) * ~((h > 18) & (h < 66)) * (mx > .2))[..., None]
    o = metal * (1 - q) + pedra * q; o[pele | fora] = a[pele | fora]
    out = Image.fromarray(np.clip(o, 0, 255).astype(np.uint8))
    if alfa is not None: out.putalpha(alfa)
    return out

def copia(src, dst, pasta, cor, chave):
    """copia o .smd com as texturas pintadas; o nome novo tem o mesmo tamanho, entao nada muda de lugar"""
    d = open(src, 'rb').read()
    for t in sorted({t for m in load(src)[0] for t in m[1] if t}):
        velho = t.split('\\')[-1]; raiz, ext = velho.rsplit('.', 1)
        novo = ('dv' + hashlib.sha1((chave + velho.lower()).encode()).hexdigest())[:len(raiz)] + '.' + ext
        assert ext.lower() == 'tga' and len(raiz) >= 6, velho
        im = imload(Tex([pasta]).find(velho))
        if im.mode == 'P': im = im.convert('RGBA' if 'transparency' in im.info else 'RGB')
        if im.mode == 'RGBA' and im.getchannel('A').getextrema() in ((255, 255), (0, 0)): im = im.convert('RGB')
        p = pasta + '/' + novo; assert p not in feitos, novo
        feitos.add(p); pintar(im, cor).save(p, 'TGA'); written.add(os.path.relpath(p, ROOT))
        n = d.count(velho.encode() + b'\0'); assert n, velho
        d = d.replace(velho.encode() + b'\0', novo.encode() + b'\0')
    put(dst, d)
feitos = set()

ours = {x.lower(): CHAR + '/' + x for x in os.listdir(CHAR)}
for k, deus in GUARDA.items():
    inx = bytearray(open(ours[k + '025.inx'], 'rb').read())
    smd = inx[:64].split(b'\0')[0].decode().split('\\')[-1][:-4]
    copia(ours[smd.lower() + '.smd'], '%s/dv45%s.smd' % (CHAR, k), CHAR, DEUS[deus], k)
    inx[:64] = ('char\\tmABCD\\dv45%s.ASE' % k).encode().ljust(64, b'\0')
    p = '%s/%s045.inx' % (CHAR, k); put(p, bytes(inx)); corrigir(p, 'char\\tmABCD\\' + k + '025.inx')

for novo, base, k, en in (('DA317', 'DA316', 'ma', 'Divine Armor'), ('DA417', 'DA416', 'md', 'Divine Robe')):
    copia('%s/DropItem/it%s.smd' % (ITEMS, base), '%s/DropItem/it%s.smd' % (ITEMS, novo), ITEMS + '/DropItem', DEUS['Midranda'], novo)
    bones = {x['name']: x['tm'] for x in load(ours[SK[k] + '.smb'])[1]}
    im = render('%s/dv45%s.smd' % (CHAR, k), Tex([CHAR]), 66 * 4, 88 * 4, yaw=0, bones=bones, bg=0).resize((66, 88), Image.LANCZOS)
    p = '%s/Defense/it%s.bmp' % (ITEMS, novo); im.save(p, 'BMP'); written.add(os.path.relpath(p, ROOT))
    velho = {'DA316': 'Eternal Armor', 'DA416': 'Eternal Robe'}[base]
    for sub, ext in (('', 'txt'), ('/name', 'zhoon')):
        t = open('%s%s/%s.%s' % (OPEN, sub, base, ext), 'rb').read()
        put('%s%s/%s.%s' % (OPEN, sub, novo, ext), t.replace(base.encode(), novo.encode()).replace(velho.encode(), en.encode()))

def b2(f): return hashlib.blake2b(open(ROOT + '/' + f, 'rb').read(), digest_size=8).hexdigest()
with open(HERE + '/arquivos.txt', 'w') as o:
    for f in sorted(written): o.write('%s  %s\n' % (b2(f), f))
if len(sys.argv) > 1:
    with open(sys.argv[1] + '/src/lib/divinos-manifest.ts', 'w') as o:
        o.write('// Files of the divine set (DA317, DA417, body 045), for the file list the site serves\n'
                '// (same reason as mount-manifest.ts). Written by tools/divinos/gerar.py in the game repository.\n'
                'export const DIVINOS_MANIFEST_LINES = [\n')
        for f in sorted(written):
            name = f[5:] if f.startswith('data/') else 'server/' + f.split('/dist/server/')[1]
            o.write('  "%s\\t%d\\t%s",\n' % (name, os.path.getsize(ROOT + '/' + f), b2(f)))
        o.write('];\n')
print(len(written), 'arquivos', sum(os.path.getsize(ROOT + '/' + f) for f in written) // 1024, 'KB')
