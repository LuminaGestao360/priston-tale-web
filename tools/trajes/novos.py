"""Dez visuais de traje novos (CA549..CA568 armadura, CA649..CA668 robe), so visuais e permanentes.

  python3 -I tools/trajes/novos.py <pasta PKDOSCRIA3.1ClienteFULL extraida> [pasta do site]

Sete visuais usam modelos que o jogo ja tinha sem item; tres (Marinha, Selva, Choque) vem do pacote.
Escreve: modelos, texturas e icones em data/, as tabelas C++ (sinItem_CostumeNew*.h e as posicoes em
playmodel_costume.h), os itens do servidor (OpenItem), a lista tools/trajes/arquivos-novos.txt e, com a
pasta do site, src/lib/costume-manifest.ts (o que o navegador pode pedir).
Pode rodar de novo: o resultado e sempre o mesmo.
"""
import hashlib, os, re, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools/conjuntos'))
import numpy as np
from PIL import Image
from smd import load, imload, render, Tex

PACK = sys.argv[1] + '/char/tmABCD'; PICON = sys.argv[1] + '/image/Sinimage/Items/Defense'
CHAR = ROOT + '/data/char/tmABCD'; ICON = ROOT + '/data/image/Sinimage/Items/Defense'
SRC = ROOT + '/[project]/src'; OPEN = ROOT + '/[project]/dist/server/GameServer/OpenItem'

# nome ingles, numero do modelo, icones: armadura M e F, robe M e F ("p" = do pacote)
LOOKS = [
 ('Wedding', '013', 'DA156 DA157 DA256 DA257'), ('Kung Fu', '014', 'DA158 DA159 DA258 DA259'),
 ('Kimono', '015', 'DA160 DA161 DA260 DA261'), ('Blue Hanbok', '017', 'DA164 DA165 DA264 DA265'),
 ('Green Xmas', '023', 'DA176 DA177 DA276 DA277'), ('Yellow Hanbok', '029', 'pCA113 pCA114 pCA113 pCA114'),
 ('Red Hanbok', '028', 'pCA183 pCA184 pCA183 pCA184'), ('Navy Officer', '039', 'pCA123 pCA124 pCA123 pCA124'),
 ('Jungle Soldier', '038', 'pCA121 pCA122 pCA121 pCA122'), ('Riot Squad', '055', '*tmbb *tfbd *mmbd *mfbc'),
]
KIND = ['Male Armor', 'Female Armor', 'Male Robe', 'Female Robe']
# linha de szCostumeArmorFile -> pedaco do nome do modelo (tmb = homem Tempskron, mfb = mulher Morion...)
ROWS = ['a', 'b', 'c', 'd', 'ma', 'mb', 'mc', 'md', 'e', 'me', 'f']
MESH = dict(a='tmba', b='tmbb', c='tmbc', d='tfbd', ma='mmba', mb='mfbb', mc='mfbc', md='mmbd', e='tfbe', me='mmbe', f='tfbf')
SKEL = dict(tmbb='m1', tfbd='m2', mmbd='m3', mfbc='m5')

def sign(inx, name):
    """The game refuses an .inx whose key is not of its own name (ModelKeyWordDecode, fileread.cpp)."""
    n = name.upper().encode()
    code = (sum(c * i * i for i, c in enumerate(n)) << 24 | len(n) << 16 | sum(c * (i + 1) for i, c in enumerate(n))) & 0xffffffff
    link = re.search(rb'char\\tmABCD\\\w*bip\.in', bytes(inx[192:]), re.I).start() + 192
    kind, key = struct.unpack_from('<II', inx, link - 8)
    kind = kind & 0x00ff00ff | (code & 0x00ff0000) << 8 | (code & 0xff) << 8
    key = key & 0x00ff00ff | code & 0xff00ff00
    struct.pack_into('<II', inx, link - 8, kind, key)


def index(d): return {x.lower(): d + '/' + x for x in os.listdir(d)}
ours, pack = index(CHAR), index(PACK); icons, picons = index(ICON), index(PICON)
written = set()
# o que ja era nosso antes destes trajes (gr_soldier_*, da Artista Marcial) fica como esta
had = {'gr_soldier_a.tga', 'gr_soldier_b.tga'}
def put(path, data):
    open(path, 'wb').write(data); written.add(os.path.relpath(path, ROOT))
SIN49 = 0x4100   # sin49 em sinItem.h: os numeros nao sao 1 para 1 (sin24 = 0x1800, mas sin31 = 0x2F00)
def code(i, j): return 'CA%d' % ((549 if j < 2 else 649) + 2 * i + j % 2)

def tga(im, path):
    im = im.convert('RGB') if im.mode != 'RGBA' or im.getchannel('A').getextrema()[0] == im.getchannel('A').getextrema()[1] else im
    if max(im.size) > 512: im = im.resize((min(im.width, 512), min(im.height, 512)), Image.LANCZOS)
    im.save(path, 'TGA'); written.add(os.path.relpath(path, ROOT))

def hide(d, boxes):
    """some com pecas inteiras do modelo cuja textura cai toda dentro de uma das caixas (u0, u1, v0, v1)"""
    d = bytearray(d); n = 0
    for i in range(struct.unpack_from('<i', d, 24)[0]):
        base, o = struct.unpack_from('<i', d, 592 + 40 * i)[0], struct.unpack_from('<i', d, 592 + 40 * i)[0]
        nv, nf, nt = struct.unpack_from('<3i', d, o + 84)
        if not nf: continue
        v = np.frombuffer(bytes(d), '<i4', 6 * nv, o + 2236).reshape(-1, 6)[:, :3]
        fo = o + 2236 + 24 * nv
        f = np.frombuffer(bytes(d), np.dtype([('v', '<u2', 4), ('t', '<f4', (3, 2)), ('l', '<u4')]), nf, fo)
        first = {}; rep = [first.setdefault(tuple(p), k) for k, p in enumerate(v.tolist())]
        par = list(range(nv))
        def find(a):
            while par[a] != a: a = par[a]
            return a
        for a, b, c, _ in f['v'].tolist():
            for x, y in ((a, b), (b, c)): par[find(rep[x])] = find(rep[y])
        parts = {}
        for k, q in enumerate(f['v'].tolist()): parts.setdefault(find(rep[q[0]]), []).append(k)
        uv = load_uv[i]
        for ks in parts.values():
            u, w = uv[ks][..., 0], uv[ks][..., 1]
            if any(u.min() >= x0 and u.max() <= x1 and w.min() >= y0 and w.max() <= y1 for x0, x1, y0, y1 in boxes):
                for k in ks: struct.pack_into('<3H', d, fo + 36 * k, *[f['v'][k][0]] * 3); n += 1
    return bytes(d), n

# 1. modelos e texturas
for n in ('01', '02'):              # quatro texturas estavam embaralhadas duas vezes: apareciam brancas
    for who in ('as', 'sh'):
        p = '%s/%s_hanbok%s.tga' % (CHAR, who, n); d = bytearray(open(p, 'rb').read())
        if d[:2] == b'G8' and (d[2] - 4) & 255 != 2:
            for k in range(2, 18): d[k] = (d[k] - k * k) & 255
            open(p, 'wb').write(d)
        written.add(os.path.relpath(p, ROOT))
# roupa da Tropa de Choque masculina: feita sobre a de Natal, sobram pompons, sinos, saco de presentes e fivela
XMAS = [(.86, 1, .62, .77), (.30, .61, .63, 1), (0, .19, .55, .75), (.18, .39, .59, .74)]
for num in ('038', '039', '055'):
    for k in ROWS:
        name = 'C%s%s' % (MESH[k], num[1:]); src = pack.get(name.lower() + '.smd')
        if not src: src = pack['ctfbd%s.smd' % num[1:]]      # a Artista Marcial nao tem o seu: usa o da Arqueira
        d = open(src, 'rb').read(); mats, objs = load(src)
        if num == '055' and k in ('a', 'b', 'c', 'ma', 'md', 'me'):
            load_uv = [o['uv'] for o in objs]; d, cut = hide(d, XMAS)
            assert cut > 100, (name, cut)
        put('%s/C%s%s%s.smd' % (CHAR, MESH[k][:3], MESH[k][3].upper(), num[1:]), d)
        for m in mats:
            for t in m[1]:
                if not t: continue
                b = t.split('\\')[-1]
                if b.lower() not in had and b.lower() not in {x.split('/')[-1].lower() for x in written}: tga(imload(Tex([PACK]).find(b)), '%s/%s' % (CHAR, b))
        inx = bytearray(open(pack['c%s%s.inx' % (k, '038' if num == '055' else num)], 'rb').read())
        inx[0:64] = ('char\\tmABCD\\C%s%s%s.ASE' % (MESH[k][:3], MESH[k][3].upper(), num[1:])).encode().ljust(64, b'\0')
        old = ours.get('c%s%s.inx' % (k, num)) or '%s/C%s%s.inx' % (CHAR, k, num)
        sign(inx, 'char\\tmABCD\\' + os.path.basename(old))
        put(old, bytes(inx))

# 2. icones
def plain(path):
    d = bytearray(open(path, 'rb').read()); d[:14] = b'BM' + struct.pack('<IHHI', len(d), 0, 0, 54)
    import io
    return Image.open(io.BytesIO(bytes(d))).convert('RGB')
for i, (_, num, ic) in enumerate(LOOKS):
    for j, s in enumerate(ic.split()):
        if s[0] == '*':
            bones = {x['name']: x['tm'] for x in load(ours[SKEL[s[1:]] + '.smb'])[1]}
            im = render('%s/C%s%s%s.smd' % (CHAR, s[1:4], s[4].upper(), num[1:]), Tex([CHAR]), 66 * 4, 132 * 4, yaw=0, bones=bones, bg=0)
            im = im.crop((0, 0, 66 * 4, 88 * 4)).resize((66, 88), Image.LANCZOS).point(lambda x: min(255, int(x * 1.5)))
        else: im = plain(picons['it%s.bmp' % s[1:].lower()] if s[0] == 'p' else icons['it%s.bmp' % s.lower()])
        p = '%s/it%s.bmp' % (ICON, code(i, j)); im.save(p, 'BMP'); written.add(os.path.relpath(p, ROOT))

# 3. tabelas do jogo
items, fit = [], []
for j in range(4):
    for i, (n, _, _) in enumerate(LOOKS):
        c = code(i, j); fam = 'sinCA5' if j < 2 else 'sinCA6'; hx = '0x%04X' % (SIN49 + (int(c[2:]) % 100 - 49) * 0x100)
        full = '%s (%s)' % (n, KIND[j]); assert len(full) < 31, full
        items.append('\t\t{%s|%s ,"%s"\t,"%s",  ITEMSIZE*3, ITEMSIZE*4,"Defense",ITEM_CLASS_COSTUME,"%s" ,INVENTORY_POS_COSTUME,SIN_SOUND_ARMOR},' % (fam, hx, full, c, c.lower()))
        fit.append('\t{ %s|%s , %d , %d },\t// %s' % (fam, hx, j % 2 + 1, j // 2, c))
        # itens do servidor: copia do CA547 (sem nenhum atributo)
        for sub, ext in (('', 'txt'), ('/name', 'zhoon')):
            t = open('%s%s/CA547.%s' % (OPEN, sub, ext), 'rb').read()
            t = t.replace(b'CA547', c.encode()).replace(b'ca547', c.lower().encode())
            t = re.sub(rb'"Hopy (Costume|Armor)\(1Day\)"', b'"' + full.encode() + b'"', t)
            t = re.sub(rb'"[^"\r\n]*\(1[^"\r\n]*\)"', b'"' + full.encode() + b'"', t)      # o nome em coreano
            put('%s%s/%s.%s' % (OPEN, sub, c, ext), t)
HEAD = '// Gerado por tools/trajes/novos.py: dez visuais de traje novos, permanentes. Nao edite: rode de novo.\n'
for f, rows in (('sinItem_CostumeNew.h', items), ('sinItem_CostumeNewFit.h', fit)):
    open(SRC + '/sinbaram/' + f, 'w', newline='').write((HEAD + '\n'.join(rows) + '\n').replace('\n', '\r\n'))
p = SRC + '/playmodel_costume.h'; s = open(p, encoding='latin-1', newline='').read(); r = 0
def row(m):
    global r
    v = re.findall(r'"[^"]*"', m.group(0))
    if len(v) != 197: return m.group(0)
    for i, (_, num, _) in enumerate(LOOKS):
        for j in (0, 1): v[97 + 549 - 501 + 2 * i + j] = '"C%s%s.ini"' % (ROWS[r], num)
    r += 1
    return '{ ' + ', '.join(v) + ' }'
s = re.sub(r'\{ "[^{}]*\}', row, s); assert r == 11
open(p, 'w', encoding='latin-1', newline='').write(s)

# nenhum numero de item pode se repetir em toda a tabela de trajes (o jogo entregaria o item errado)
nums = [m for f in ('sinItem_Costume.h', 'sinItem_CostumeNew.h')
        for m in re.findall(r'^\s*\{\s*(sinCA\d\s*\|\s*\w+)', open(SRC + '/sinbaram/' + f, encoding='latin-1').read(), re.M)]
assert len(nums) == len(set(nums)), 'numero de item repetido'

# 4. lista para a VPS (formato do b2sum)
for num in ('013', '014', '015', '017', '023', '028', '029'):
    for k in ROWS:
        assert 'c%s%s.inx' % (k, num) in ours, (k, num)
with open(HERE + '/arquivos-novos.txt', 'w') as o:
    for f in sorted(written):
        o.write('%s  %s\n' % (hashlib.blake2b(open(ROOT + '/' + f, 'rb').read(), digest_size=8).hexdigest(), f))
if len(sys.argv) > 2:
    with open(sys.argv[2] + '/src/lib/costume-manifest.ts', 'w') as o:
        o.write('// Files of the ten costume looks CA549..CA568 / CA649..CA668, for the file list the site serves (same\n'
                '// reason as mount-manifest.ts). Four of them replace older lines: their textures were unreadable.\n'
                '// Written by tools/trajes/novos.py in the game repository.\n'
                'export const COSTUME_MANIFEST_LINES = [\n')
        for f in sorted(written):
            b = open(ROOT + '/' + f, 'rb').read(); name = f[5:] if f.startswith('data/') else 'server/' + f.split('/dist/server/')[1]
            o.write('  "%s\\t%d\\t%s",\n' % (name, len(b), hashlib.blake2b(b, digest_size=8).hexdigest()))
        o.write('];\n')
print(len(written), 'arquivos')
