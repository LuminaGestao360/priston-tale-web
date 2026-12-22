"""Cinco trajes estilo anime (CA569..CA578 armadura, CA669..CA678 robe), so visuais e permanentes.

  python3 -I tools/trajes/anime.py [pasta do site]

Sao modelos que o jogo ja tem, com a textura pintada de novo. Escreve modelos, texturas e icones em data/,
sinItem_CostumeAnime*.h, as posicoes em playmodel_costume.h, os itens do servidor (OpenItem), a lista
tools/trajes/arquivos-anime.txt e, com a pasta do site, src/lib/anime-manifest.ts. Rode depois do novos.py
(ele reescreve a tabela de modelos sem mexer nestas posicoes). Pode rodar de novo: o resultado e o mesmo.
"""
import hashlib, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, 'tools/conjuntos'))
import numpy as np
from PIL import Image
from smd import load, imload, render, Tex

CHAR = ROOT + '/data/char/tmABCD'; ICON = ROOT + '/data/image/Sinimage/Items/Defense'
SRC = ROOT + '/[project]/src'; OPEN = ROOT + '/[project]/dist/server/GameServer/OpenItem'
KIND = ['Male Armor', 'Female Armor', 'Male Robe', 'Female Robe']
ROWS = ['a', 'b', 'c', 'd', 'ma', 'mb', 'mc', 'md', 'e', 'me', 'f']      # linhas de szCostumeArmorFile
MESH = dict(a='tmba', b='tmbb', c='tmbc', d='tfbd', ma='mmba', mb='mfbb', mc='mfbc', md='mmbd', e='tfbe', me='mmbe', f='tfbf')
SKEL = dict(tmbb='m1', tfbd='m2', mmbd='m3', mfbc='m5')

# cor de origem: matiz de, ate, saturacao minima (negativa = maxima), brilho minimo
BLUE = (125, 190, 45, 0); ROSE = (208, 8, 75, 0); GOLD = (22, 48, 150, 60); GREEN = (55, 120, 40, 0)
PURPLE = (185, 222, 25, 0); WHITE = (0, 255, -45, 130); PINK = (205, 250, 25, 110)
# cor nova: matiz, saturacao (x, +), brilho (x, +)
ORANGE = (15, 1, 70, 1.15, 45); NAVY = (158, 1, 60, .8, 0); BLACK = (170, .25, 0, .38, 6); RED = (253, 1, 90, 1.0, 30)
SNOW = (150, .10, 0, 1.0, 75); GREY = (170, .2, 0, .28, 0); CREAM = (15, .5, 185, 1, 0); SCHOOL = (160, 1, 20, .75, 0)
# nome, numero do modelo novo, modelo de origem, pintura dos homens, pintura das mulheres
LOOKS = [
 ('Martial Artist', '061', '014', [(BLUE, ORANGE), (PURPLE, NAVY), (GOLD, NAVY), (WHITE, CREAM)], [(ROSE, ORANGE), (GOLD, NAVY)]),
 ('Shadow Ninja', '062', '014', [(BLUE, BLACK), (GOLD, RED), (PURPLE, RED), (WHITE, GREY)], [(ROSE, BLACK), (GOLD, RED)]),
 ('Swordsman', '063', '015', [(GREEN, RED), (BLUE, BLACK), (PURPLE, RED)], [(PINK, SNOW), (PURPLE, BLACK), (BLUE, BLACK), (ROSE, RED)]),
 ('Anime Student', '064', '036', [(ROSE, BLACK)], [(ROSE, SCHOOL)]),
 ('Pirate Captain', '065', '039', [(BLUE, RED)], [(BLUE, RED)]),
]
FIRST = 569
SIN49 = 0x4100   # sin49 em sinItem.h; de sin49 a sin79 os numeros sao seguidos
def code(i, j): return 'CA%d' % (FIRST + (0 if j < 2 else 100) + 2 * i + j % 2)

ours = {x.lower(): CHAR + '/' + x for x in os.listdir(CHAR)}
written = set()
def put(path, data):
    open(path, 'wb').write(data); written.add(os.path.relpath(path, ROOT))

def sign(inx, name):
    """The game refuses an .inx whose key is not of its own name (ModelKeyWordDecode, fileread.cpp)."""
    n = name.upper().encode()
    c = (sum(x * i * i for i, x in enumerate(n)) << 24 | len(n) << 16 | sum(x * (i + 1) for i, x in enumerate(n))) & 0xffffffff
    link = re.search(rb'char\\tmABCD\\\w*bip\.in', bytes(inx[192:]), re.I).start() + 192
    kind, key = struct.unpack_from('<II', inx, link - 8)
    struct.pack_into('<II', inx, link - 8, kind & 0x00ff00ff | (c & 0x00ff0000) << 8 | (c & 0xff) << 8, key & 0x00ff00ff | c & 0xff00ff00)

def paint(im, rules):
    a = np.asarray(im.convert('RGB')); o = np.asarray(im.convert('RGB').convert('HSV')).astype(int); h = o.copy()
    done = a.sum(-1) <= 24                       # preto puro e transparente no jogo
    clear = done.copy(); H, S, V = o[..., 0], o[..., 1], o[..., 2]
    for (lo, hi, s0, v0), (nh, sm, sa, vm, va) in rules:
        m = ((H >= lo) & (H <= hi)) if lo <= hi else ((H >= lo) | (H <= hi))
        m &= (S >= s0) if s0 >= 0 else (S <= -s0)
        m &= (V >= v0) & ~done; done |= m
        h[..., 0][m] = nh; h[..., 1][m] = np.clip(S[m] * sm + sa, 0, 255); h[..., 2][m] = np.clip(V[m] * vm + va, 0, 255)
    out = np.maximum(np.asarray(Image.fromarray(h.astype(np.uint8), 'HSV').convert('RGB')), 9)
    out = Image.fromarray(np.where(clear[..., None], a, out).astype(np.uint8))
    if im.mode == 'RGBA': out.putalpha(im.getchannel('A'))
    return out

# 1. modelos e texturas: a copia pede "ar1chinadress.tga" no lugar de "ar_chinadress.tga" (mesmo tamanho)
painted = {}
for i, (_, num, base, men, women) in enumerate(LOOKS):
    for k in ROWS:
        rules = men if MESH[k][1] == 'm' else women
        src = ours['c%s%s.smd' % (MESH[k], base[1:])]; d = open(src, 'rb').read()
        for t in sorted({t for m in load(src)[0] for t in m[1] if t}):
            old = t.split('\\')[-1]; new = old.replace('_', str(i + 1), 1); assert new != old, old
            assert painted.setdefault(new.lower(), rules) == rules, new
            d = d.replace(old.encode('latin1') + b'\0', new.encode('latin1') + b'\0')
            path = CHAR + '/' + new; im = paint(imload(Tex([CHAR]).find(old)), rules)
            if max(im.size) > 512: im = im.resize((min(im.width, 512), min(im.height, 512)), Image.LANCZOS)
            im.save(path, 'TGA'); written.add(os.path.relpath(path, ROOT))
        mesh = 'C%s%s%s' % (MESH[k][:3], MESH[k][3].upper(), num[1:]); put('%s/%s.smd' % (CHAR, mesh), d)
        left = {t.split('\\')[-1] for m in load('%s/%s.smd' % (CHAR, mesh))[0] for t in m[1] if t}
        assert all(t.lower() in painted for t in left), left
        inx = bytearray(open(ours['c%s%s.inx' % (k, base)], 'rb').read())
        inx[0:64] = ('char\\tmABCD\\%s.ASE' % mesh).encode().ljust(64, b'\0')
        name = 'C%s%s.inx' % (k, num); sign(inx, 'char\\tmABCD\\' + name); put('%s/%s' % (CHAR, name), bytes(inx))

# 2. icones, desenhados do proprio modelo
for i, (_, num, *_r) in enumerate(LOOKS):
    for j, s in enumerate(('tmbb', 'tfbd', 'mmbd', 'mfbc')):
        bones = {x['name']: x['tm'] for x in load(ours[SKEL[s] + '.smb'])[1]}
        im = render('%s/C%s%s%s.smd' % (CHAR, s[:3], s[3].upper(), num[1:]), Tex([CHAR]), 66 * 4, 88 * 4, yaw=0, bones=bones, bg=0)
        im = im.resize((66, 88), Image.LANCZOS).point(lambda x: min(255, int(x * 1.35)))
        p = '%s/it%s.bmp' % (ICON, code(i, j)); im.save(p, 'BMP'); written.add(os.path.relpath(p, ROOT))

# 3. tabelas do jogo e itens do servidor (copia do CA547, sem nenhum atributo)
items, fit = [], []
for j in range(4):
    for i, look in enumerate(LOOKS):
        c = code(i, j); fam = 'sinCA5' if j < 2 else 'sinCA6'; hx = '0x%04X' % (SIN49 + (int(c[2:]) % 100 - 49) * 0x100)
        full = '%s (%s)' % (look[0], KIND[j]); assert len(full) < 31, full
        items.append('\t\t{%s|%s ,"%s"\t,"%s",  ITEMSIZE*3, ITEMSIZE*4,"Defense",ITEM_CLASS_COSTUME,"%s" ,INVENTORY_POS_COSTUME,SIN_SOUND_ARMOR},' % (fam, hx, full, c, c.lower()))
        fit.append('\t{ %s|%s , %d , %d },\t// %s' % (fam, hx, j % 2 + 1, j // 2, c))
        for sub, ext in (('', 'txt'), ('/name', 'zhoon')):
            t = open('%s%s/CA547.%s' % (OPEN, sub, ext), 'rb').read()
            t = t.replace(b'CA547', c.encode()).replace(b'ca547', c.lower().encode())
            t = re.sub(rb'"Hopy (Costume|Armor)\(1Day\)"', b'"' + full.encode() + b'"', t)
            t = re.sub(rb'"[^"\r\n]*\(1[^"\r\n]*\)"', b'"' + full.encode() + b'"', t)
            put('%s%s/%s.%s' % (OPEN, sub, c, ext), t)
HEAD = '// Gerado por tools/trajes/anime.py: cinco trajes estilo anime, permanentes. Nao edite: rode de novo.\n'
for f, rows in (('sinItem_CostumeAnime.h', items), ('sinItem_CostumeAnimeFit.h', fit)):
    open(SRC + '/sinbaram/' + f, 'w', newline='').write((HEAD + '\n'.join(rows) + '\n').replace('\n', '\r\n'))
p = SRC + '/playmodel_costume.h'; s = open(p, encoding='latin-1', newline='').read(); r = 0
def row(m):
    global r
    v = re.findall(r'"[^"]*"', m.group(0))
    if len(v) != 197: return m.group(0)
    for i, look in enumerate(LOOKS):
        for j in (0, 1): v[97 + FIRST - 501 + 2 * i + j] = '"C%s%s.ini"' % (ROWS[r], look[1])
    r += 1
    return '{ ' + ', '.join(v) + ' }'
s = re.sub(r'\{ "[^{}]*\}', row, s); assert r == 11
open(p, 'w', encoding='latin-1', newline='').write(s)
# nenhum numero de item pode se repetir (o jogo entregaria o item errado)
nums = [m for f in ('sinItem_Costume.h', 'sinItem_CostumeNew.h', 'sinItem_CostumeAnime.h')
        for m in re.findall(r'^\s*\{\s*(sinCA\d\s*\|\s*\w+)', open(SRC + '/sinbaram/' + f, encoding='latin-1').read(), re.M)]
assert len(nums) == len(set(nums)), 'numero de item repetido'

# 4. lista para a VPS (formato do b2sum) e para o site
def b2(f): return hashlib.blake2b(open(ROOT + '/' + f, 'rb').read(), digest_size=8).hexdigest()
with open(HERE + '/arquivos-anime.txt', 'w') as o:
    for f in sorted(written): o.write('%s  %s\n' % (b2(f), f))
if len(sys.argv) > 1:
    with open(sys.argv[1] + '/src/lib/anime-manifest.ts', 'w') as o:
        o.write('// Files of the five anime-style costumes CA569..CA578 / CA669..CA678, for the file list the site serves\n'
                '// (same reason as mount-manifest.ts). Written by tools/trajes/anime.py in the game repository.\n'
                'export const ANIME_MANIFEST_LINES = [\n')
        for f in sorted(written):
            name = f[5:] if f.startswith('data/') else 'server/' + f.split('/dist/server/')[1]
            o.write('  "%s\\t%d\\t%s",\n' % (name, os.path.getsize(ROOT + '/' + f), b2(f)))
        o.write('];\n')
print(len(written), 'arquivos', sum(os.path.getsize(ROOT + '/' + f) for f in written) // 1048576, 'MB')
