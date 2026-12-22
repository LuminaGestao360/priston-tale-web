"""Modelos, texturas e icones dos conjuntos de nivel 150 a 200 (Solaris, Rubrion, Azuron, Violeth, Nocturne, Eternal).

  python3 -I tools/conjuntos/modelos.py <pasta PKDOSCRIA3.1ClienteFULL extraida>

Fonte: pacote do RaGEZONE (letra p) ou os nossos proprios modelos (letra o), recoloridos quando a
classe nao tinha modelo da cor do conjunto. Escreve em data/image/Sinimage/Items e data/char/tmABCD.
Todas as texturas saem com nome proprio (nv...), em TGA simples.
"""
import os, re, struct, sys, colorsys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from chave_inx import corrigir
from PIL import Image
from smd import load, imload, render, Tex

ROOT = os.path.dirname(os.path.dirname(HERE)); DATA = ROOT + '/data'
PACK = sys.argv[1]
ITEMS = '/image/Sinimage/Items'
TIERS = ['174', '175', '176', '177', '178', '179']
HUE = [42, 0, 208, 272, 165, 16]                    # dourado, vermelho, azul, roxo, verde-agua, fogo
FOLDER = {'w': 'Weapon', 'd': 'Defense', 'o': 'Accessory'}

# familia -> modelo de cada nivel; "*" = recolorir com a cor do conjunto
W = {
 'wa1': 'pwa150 pwa164 pwa168 pwa166 pwa159 pwa162',
 'wc1': 'pwc150 pwc160 pwc164 pwc162 pwc156 pwc159',
 'wd1': 'owd137* owd136* owd133* owd134* pwd154 owd132*',
 'wh1': 'pwh149 pwh326 pwh152 pwh320* pwh155 pwh153',
 'wm1': 'pwm151 pwm161 pwm164 pwm163 pwm157 pwm160',
 'wn1': 'own137* own136* own133* own134* own135* own132*',
 'wp1': 'pwp150 pwp162 pwp165 pwp164 pwp158 pwp161',
 'ws1': 'pws150 pws161 pws164 pws163 pws157 pws160',
 'ws2': 'pws251 pws265 pws269 pws267 pws259 pws263',
 'wt1': 'pwt150 pwt161 pwt164 pwt163 pwt157 pwt160',
 'wv1': 'owv135* owv136* owv133* owv134* owv137* owv132*',
 'ds1': 'pds150 pds156 pds159 pds162 pds153 pds161',
 'db1': 'odb148* odb146* odb146* odb148* odb146* odb148*',
 'dg1': 'odg137* odg136* odg133* odg134* odg137* odg132*',
 'oa2': 'ooa243* ooa242* ooa239* ooa240* ooa243* ooa238*',
 'oa1': 'ooa129* ooa129* ooa129* ooa129* ooa129* ooa129*',
 'or1': 'oor129* oor129* oor129* oor129* oor129* oor129*',
 'om1': 'oom125* oom121* oom125* oom121* oom125* oom121*',
}
# corpo: classe -> modelo, para os numeros 041..044 (039 e 040 ja existiam sem uso)
KS = ['a', 'b', 'c', 'd', 'ma', 'mb', 'mc', 'md', 'e', 'me', 'f']
BODY = {
 '041': ('ptmba308 ptmbb308 ptmbc308 ptfbd308 pmmba308 pmfbb308 pmfbc308 pmmbd308 ptfbe308 pmmbe308 ptfbf116', 0),
 '042': ('ptmbaa9b ptmbbb9b ptmbcc9b ptfbdd1 pmmbaa4 pmfbbb4 pmfbc17b pmmbdd6b pass301* pshm301 ptfbf116*', 1),
 '043': ('pmechlpk plutalpk ppikelpk paslp pkinlpk patallpk pprlpk pmaglpk ptfbe308b pmmbe308b ptfbf116*', 2),
 '044': ('ptmba175 ptmbb165 ptmbc175 ptfbd175 pmmba175 pmfbb175 pmfbc195* pmago170* otfbe39* ommbe39* otfbf39*', 3),
}
ARMOR = ['041', '042', '043', '044', '039', '040']
SK = dict(a='m1', b='m1', c='m4', d='m2', ma='m1', mb='m2', mc='m5', md='m3', e='m6', me='m7', f='m8')

def index(d): return {x.lower(): d + '/' + x for x in os.listdir(d)}
def ascii_(s): return re.sub(r'[^\x20-\x7e]+|\?+', '?', s.lower())
class Src:
    def __init__(s, base, other):
        s.items = index(base + ITEMS + '/DropItem'); s.char = index(base + '/char/tmABCD'); s.icons = {}
        for f in ('Weapon', 'Defense', 'Accessory', 'accessory'):
            if os.path.isdir(base + ITEMS + '/' + f): s.icons.update(index(base + ITEMS + '/' + f))
        s.other = other
    def tex(s, name, char):
        b = name.replace('\\', '/').split('/')[-1].lower()
        for src in (s, s.other):
            if not src: continue
            d = src.char if char else src.items
            stem = b.rsplit('.', 1)[0]
            for c in (b, stem + '.tga', stem + '.bmp', stem + '.png'):
                if c in d: return d[c]
            for k, v in d.items():                      # nomes com cedilha perdida
                if ascii_(k) == ascii_(b): return v
        return None
ours = Src(DATA, None); pack = Src(PACK, ours)

def hsv(rgb):
    a = rgb.astype(np.float32) / 255; mx = a.max(-1); mn = a.min(-1); d = mx - mn; dd = np.where(d == 0, 1, d)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    h = np.where(mx == r, ((g - b) / dd) % 6, np.where(mx == g, (b - r) / dd + 2, (r - g) / dd + 4)) * 60
    return np.where(d == 0, 0, h), np.where(mx == 0, 0, d / np.where(mx == 0, 1, mx)), mx
def rgb(h, s, v):
    h = (h % 360) / 60; i = np.floor(h).astype(int); f = h - i
    p, q, t = v * (1 - s), v * (1 - s * f), v * (1 - s * (1 - f))
    out = np.choose(i[..., None] % 6, [np.stack(x, -1) for x in ((v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q))])
    return np.clip(out * 255, 0, 255).astype(np.uint8)
def recolor(im, hue, body=False):
    al = im.getchannel('A') if im.mode == 'RGBA' else None
    a = np.asarray(im.convert('RGB')); h, s, v = hsv(a)
    m = s > .22
    if body == 'skin': m &= ~((h > 8) & (h < 42) & (s < .72) & (v > .3))      # deixa a pele como esta
    if body == 'cool': m &= (h > 150) & (h < 330)
    dist = (h - np.median(h[m]) + 180) % 360 - 180 if m.any() else 0
    nh = np.where(m, hue + np.clip(dist * .12, -14, 14), h)
    if body == 'skin' and hue == 0: s = np.where(m, np.clip(s * 1.7, 0, .95), s)      # o vermelho sai de um modelo rosa claro
    out = Image.fromarray(rgb(nh, s, v))
    if al: out.putalpha(al)
    return out

def norm(im, top=512):
    if im.mode == 'P': im = im.convert('RGBA' if 'transparency' in im.info else 'RGB')
    if im.mode not in ('RGB', 'RGBA'): im = im.convert('RGB')
    if im.mode == 'RGBA' and im.getchannel('A').getextrema() in ((255, 255), (0, 0)): im = im.convert('RGB')
    if max(im.size) > top: im = im.resize((min(im.width, top), min(im.height, top)), Image.LANCZOS)
    return im

def rewrite(path, src, char, dst_dir, dst_smd, prefix, fn):
    """copia o .smd trocando os caminhos das texturas; grava as texturas"""
    d = open(path, 'rb').read()
    no, nm, mp, op, _ = struct.unpack_from('<5i', d, 24)
    folder = 'char\\tmABCD\\' if char else 'Image\\sinImage\\Items\\DropItem\\'
    names = {}; o = mp + 88; out = bytearray(d[mp:o])
    def newname(t):
        k = t.lower()
        if k not in names:
            p = src.tex(t, char)
            if not p: raise SystemExit('sem textura: %s em %s' % (t, path))
            f = '%s_%d.tga' % (prefix, len(names) + 1)
            fn(norm(imload(p), 512 if char else 256)).save(dst_dir + '/' + f); names[k] = f
        return folder + names[k]
    used = set()
    for obn, L, oo in [(0, *struct.unpack_from('<2i', d, 588 + 40 * i)) for i in range(no)]:
        nf = struct.unpack_from('<i', d, oo + 88)[0]; nv = struct.unpack_from('<i', d, oo + 84)[0]
        fc = np.frombuffer(d, '<u2', 18 * nf, oo + 2236 + 24 * nv).reshape(-1, 18); used |= set(fc[:, 3].tolist())
    cnt = struct.unpack_from('<I', d, mp + 8)[0]
    for i in range(cnt):
        use, tc = struct.unpack_from('<2I', d, o); an = struct.unpack_from('<I', d, o + 304)[0]
        rec = bytearray(d[o:o + 320]); o += 320
        if not use: out += rec; continue
        L = struct.unpack_from('<i', d, o)[0]; s = d[o + 4:o + 4 + L]; o += 4 + L
        parts = [x.decode('latin1') for x in s.split(b'\0')]
        n = min(tc, 8) + min(an, 32); res = []
        for k in range(n):
            a, b = parts[2 * k], parts[2 * k + 1] if 2 * k + 1 < len(parts) else ''
            if i not in used: a, b = '', ''              # material sem nenhuma face: nao carrega textura alheia
            res += [newname(a) if a else '', newname(b) if b else '']
        if i not in used:
            struct.pack_into('<I', rec, 4, 0); struct.pack_into('<I', rec, 304, 0); res = []
        blob = b''.join(x.encode('latin1') + b'\0' for x in res)
        out += rec + struct.pack('<i', len(blob)) + blob
    delta = len(out) - (o - mp); nd = bytearray(d[:mp] + bytes(out) + d[o:])
    if op > mp: struct.pack_into('<i', nd, 36, op + delta)
    for i in range(no):
        x = struct.unpack_from('<i', d, 592 + 40 * i)[0]
        if x > mp: struct.pack_into('<i', nd, 592 + 40 * i, x + delta)
    open(dst_dir + '/' + dst_smd, 'wb').write(nd)
    return len(nd)

def put_icon(im, path):
    im.convert('RGB').save(path, 'BMP')

def main():
    di = DATA + ITEMS + '/DropItem'; ch = DATA + '/char/tmABCD'
    for fam, spec in W.items():
        for t, m in enumerate(spec.split()):
            star = m.endswith('*'); m = m.rstrip('*'); src = pack if m[0] == 'p' else ours; base = m[1:]
            code = fam[:2] + (fam[2] if fam[2] != '1' else '1') + TIERS[t][1:]
            fn = (lambda im, h=HUE[t]: recolor(im, h)) if star else (lambda im: im)
            rewrite(src.items['it%s.smd' % base], src, False, di, 'it%s.smd' % code.upper(), 'nv' + code, fn)
            ic = imload(src.icons['it%s.bmp' % base]).convert('RGB')
            put_icon(fn(ic), '%s%s/%s/it%s.bmp' % (DATA, ITEMS, FOLDER[fam[0]], code.upper()))
    for num, (spec, t) in BODY.items():
        for k, m in zip(KS, spec.split()):
            star = m.endswith('*'); m = m.rstrip('*'); src = pack if m[0] == 'p' else ours
            mode = 'cool' if m[0] == 'o' else 'skin'
            fn = (lambda im, h=HUE[t], md=mode: recolor(im, h, md)) if star else (lambda im: im)
            name = 'nv%s%s' % (num[1:], k)
            rewrite(src.char[m[1:] + '.smd'], src, True, ch, name + '.smd', name, fn)
            d = bytearray(open(ours.char[k + '038.inx'], 'rb').read())
            d[0:64] = ('char\\tmABCD\\%s.ASE' % name).encode().ljust(64, b'\0')
            d[192:192 + 68 * 3] = bytes(68 * 3)          # sem nomes de malha: desenha todas
            open('%s/%s%s.inx' % (ch, k, num), 'wb').write(d)
            corrigir('%s/%s%s.inx' % (ch, k, num))          # a chave depende do nome do arquivo
    # o icone do pacote destes dois nao mostra o modelo que vai na mao: desenha do modelo
    for code, size in (('WC176', (44, 66)), ('WD178', (44, 88))):
        im = render('%s/it%s.smd' % (di, code), Tex([di]), size[0] * 4, size[1] * 4, yaw=0, bg=0)
        if code == 'WC176': im = render('%s/it%s.smd' % (di, code), Tex([di]), size[1] * 4, size[0] * 4, yaw=0, bg=0).rotate(90, expand=True)
        put_icon(im.resize(size, Image.LANCZOS), '%s%s/Weapon/it%s.bmp' % (DATA, ITEMS, code))
    # icone das armaduras: a do cavaleiro e o robe do mago, desenhados do proprio modelo
    for t, num in enumerate(ARMOR):
        for fam, k in (('DA31', 'ma'), ('DA41', 'md')):
            inx = open(index(ch)['%s%s.inx' % (k, num)], 'rb').read(64).split(b'\0')[0].decode().split('\\')[-1][:-4]
            bones = {x['name']: x['tm'] for x in load(ours.char[SK[k] + '.smb'])[1]}
            im = render(index(ch)[inx.lower() + '.smd'], Tex([ch]), 66 * 4, 88 * 4, bones=bones, bg=0)
            im = im.resize((66, 88), Image.LANCZOS)
            put_icon(im, '%s%s/Defense/it%s%d.bmp' % (DATA, ITEMS, fam, t + 1))
            rewrite(ours.items['itda%s10.smd' % fam[2]], ours, False, di, 'it%s%d.smd' % (fam, t + 1), 'nv%s%d' % (fam.lower(), t + 1), lambda i, h=HUE[t]: recolor(i, h))
main()
