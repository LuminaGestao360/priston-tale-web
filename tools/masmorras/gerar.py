"""Masmorras de Laxe Lore (campos 90 a 93), niveis 145 a 200: escreve os monstros (LL_*.inf), as listas
(.spm) e os pontos de nascimento (.spp), e copia os modelos novos do pacote. Ver masmorras.md.

  python3 tools/masmorras/gerar.py                      # .inf, .spm, .spp (os .spp que ja existem ficam)
  python3 tools/masmorras/gerar.py --modelos <pasta>    # tambem char/monster do cliente PKDosCria

Os drops ficam na lista NORMAL_DROPS/BOSS_DROPS; linhas acrescentadas depois de "//CONJUNTOS" em um LL_*.inf
sao mantidas quando o script roda de novo.
"""
import math, os, shutil, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV = os.path.join(ROOT, '[project]', 'dist', 'server')
sys.path.insert(0, os.path.join(ROOT, '[project]', 'src', 'web'))
from port_old_maps import I, MATGRP_SIZE, MAT_SIZE, ST_MATGRP, ST_NF, ST_NV      # noqa: E402

RES = {'lagarto': (85, 70, 60, 85, 95), 'fera': (90, 85, 90, 90, 90), 'morto': (95, 85, 90, 60, 95), 'pedra': (92, 90, 90, 92, 95)}
M = 'char\\monster\\'
# nome, arquivo do modelo (.ini -> .inx), nivel, tamanho, raca, resistencia, som (codigo do monstro original) ou None
CAVE1 = [
    ('Laxe Scout', M + 'Lizard_Papa\\lizard papa.ini', 145, 1.2, '뮤턴트', 'lagarto', 'Lizard_Papa'),
    ('Laxe Champion', M + 'Lizard_Soldier\\Lizard_Soldier.ini', 147, 1.2, '뮤턴트', 'lagarto', 'Lizard_Soldier'),
    ('Laxe Doctor', M + 'Lizard_Doctor\\Lizard_Doctor_Blue.ini', 149, 1.2, '뮤턴트', 'lagarto', 'Lizard_Doctor'),
    ('Laxe Elder', M + 'Lizard_Elder\\Lizard_Elder.ini', 151, 1.2, '뮤턴트', 'lagarto', 'Lizard_Elder'),
    ('Laxe Bigmama', M + 'Lizard_bigmama\\Lizard_Bigmama_Green.ini', 153, 1.2, '뮤턴트', 'lagarto', 'Lizard_Bigmama'),
    ('Laxe Warlord', M + 'Lizard_Commander\\Lizard_Commander_Blue.ini', 155, 1.3, '뮤턴트', 'lagarto', 'Lizard_Commander'),
]
CAVE2 = [
    ('Dread Wolf', M + 'BadWolf\\badwolf.ini', 158, 1.2, '뮤턴트', 'fera', None),
    ('Golden Wolverine', M + 'G_Wolverin\\Wolverin_A.ini', 160, 1.2, '뮤턴트', 'fera', None),
    ('Ember Hulk', M + 'hongky\\hongky.ini', 161, 1.4, '뮤턴트', 'fera', None),
    ('Frost Sabertooth', M + 'Sabertooth\\Sabertooth.ini', 163, 1.4, '뮤턴트', 'fera', None),
    ('Blood Ratoo', M + 'RPTratu\\RPTratu.ini', 165, 1.2, '디먼', 'fera', None),
    ('Shurikar', M + 'RPTshurikar\\RPTshurikar.ini', 167, 1.2, '디먼', 'fera', None),
    ('Slicer', M + 'RPTslicer\\RPTslicer.ini', 169, 1.2, '디먼', 'fera', None),
]
DUN1 = [
    ('Forgotten Fighter', M + 'd_fi\\dfi.ini', 171, 0.5, '언데드', 'morto', 'D_Fi'),
    ('Forgotten Mecanician', M + 'd_meca\\dmeca.ini', 172, 0.5, '언데드', 'morto', 'D_MECA'),
    ('Forgotten Archer', M + 'd_ar\\dar.ini', 174, 0.5, '언데드', 'morto', 'D_AR'),
    ('Forgotten Pikeman', M + 'd_pa\\dpike.ini', 175, 0.5, '언데드', 'morto', 'D_Pa'),
    ('Forgotten Atalanta', M + 'd_atal\\datal.ini', 177, 0.5, '언데드', 'morto', 'D_ATAL'),
    ('Forgotten Knight', M + 'd_kn\\dkn.ini', 179, 0.5, '언데드', 'morto', 'D_KN'),
    ('Forgotten Magician', M + 'd_magi\\dmagi.ini', 181, 0.5, '언데드', 'morto', 'D_MAGI'),
    ('Forgotten Priestess', M + 'd_pr\\dpr.ini', 183, 0.5, '언데드', 'morto', 'D_PR'),
]
DUN2 = [
    ('Jade Guardian', M + 'Duardian\\Guardian.ini', 185, 1.2, '메카닉', 'pedra', None),
    ('Shadow Lancer', M + 'shcl\\shcl.ini', 187, 1.2, '언데드', 'pedra', None),
    ('Bronze Colossus', M + 'RPT_TheColossi\\Colossus1.ini', 189, 1, '메카닉', 'pedra', None),
    ('Iron Colossus', M + 'RPT_TheColossi\\Colossus4.ini', 191, 1, '메카닉', 'pedra', None),
    ('Venom Colossus', M + 'RPT_TheColossi\\Colossus3.ini', 193, 1, '메카닉', 'pedra', None),
    ('Blood Colossus', M + 'RPT_TheColossi\\Colossus2.ini', 195, 1, '메카닉', 'pedra', None),
    ('Scoron', M + 'scoron\\scoron.ini', 198, 1, '디먼', 'pedra', None),
]
# mapa, arquivo das listas, titulo, ponto de chegada (campo.cpp), monstros, chefe, horas do jogo
MAPAS = [
    ('LLCave1', 'Laxe Cave 1 (145-157)', (198231, 100331), CAVE1,
     ('Najan the Devourer', M + 'Najan\\Najan.ini', 157, 1.3, '뮤턴트', 'lagarto', 'Najan'), '2 8 14 20'),
    ('LLCave2', 'Laxe Cave 2 (158-170)', (200555, 137501), CAVE2,
     ('Hellbeast', M + 'RPThell\\RPThellbeast.ini', 170, 1.4, '디먼', 'fera', None), '3 9 15 21'),
    ('LLDungeon1', 'Laxe Dungeon 1 (171-184)', (203977, 46310), DUN1,
     ('Witch of Oblivion', M + 'Darkwitch_RPT\\DarkwitchRPT.ini', 184, 1.6, '언데드', 'morto', None), '4 12 20'),
    ('LLDungeon2', 'Laxe Dungeon 2 (185-200)', (203977, 79973), DUN2,
     ('Eragon', M + 'Eragon\\Eragon.ini', 200, 2, '디먼', 'pedra', None), '0 12'),
]
MODELOS = ['BadWolf', 'Darkwitch_RPT', 'Duardian', 'Eragon', 'G_Wolverin', 'hongky', 'RPThell', 'RPTratu', 'RPTshurikar',
           'RPTslicer', 'RPT_TheColossi', 'Sabertooth', 'scoron', 'shcl']

NORMAL_DROPS = """*아이템카운터		1
*아이템 	22973	없음
*아이템 	11000	돈 {g0}	{g1}
*아이템 	8414	ps104 ps104 ps104 pm104
*아이템 	1500	os110 os111 os112 gp144 fo112 fo113 ec105 ec106 ec107 ec105 ec106 ec107
*아이템 	1000	fo131 gp141 fo131 gp141
*아이템 	1200	os113 os114 se101 ec105 ec106 ec107
*아이템 	1000	os115 os116 os117 se101 se105 ec105 ec106 ec107 ec105 ec106 ec107 ec105 ec106 ec107
*아이템 	300		pr503 pr506 pr509 pr512 pr515 pr503 pr506 pr509 pr512 pr515 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266
*아이템  50		sp261 sp262 sp263 sp264 sp265 sp266
*아이템 	60		da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136
*아이템 	30		da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137
"""
BOSS_DROPS = """*아이템카운터		6
*아이템 	120		os111 os112 os113 os114 se101 se101 se105 se105 se105 se105 se105
*아이템 	100		os115 os116 os117 se101 se101 se101 se101 se105 se105 se105 se105 se105
*아이템 	15		os119
*아이템 	700		pr503 pr506 pr509 pr512 pr515 pr503 pr506 pr509 pr512 pr515 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266
*아이템  50		sp261 sp262 sp263 sp264 sp265 sp266 sp261 sp262 sp263 sp264 sp265 sp266
*아이템 	80		da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136
*아이템 	80		da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137
"""
MARCA = '//CONJUNTOS'


def inf(row, boss):
    name, model, lv, scale, race, res, sound = row
    d = lv - 144                                    # continua de Domina (144) e Samsara (145), com subida mais suave
    if boss:
        at, sk = (2200 + 18 * d, 2500 + 18 * d), (2400 + 18 * d, 2700 + 18 * d)
        df, ab, acc, blk = 2800 + 25 * d, 97, 3900 + 35 * d, 44
        exp = int(15860845 * 1.06 ** (lv - 145))
        size, drops, speed, extra = '대형', BOSS_DROPS, 5, '*보스\n'
        skill, rng, sun, sp, mag = '*기술공격률\t\t50\n*기술공격거리\t\t70\n*기술공격범위\t\t400\n', 300, 25, 50, 50
        pot = '*물약보유수\t\t18\n*물약보유률\t\t100\n'
    else:
        at, sk = (1520 + 15 * d, 1620 + 15 * d), (1570 + 15 * d, 1670 + 15 * d)
        df, ab, acc, blk = 3200 + 25 * d, 95, 4000 + 35 * d, 46
        exp = int(3200000 * 1.06 ** (lv - 124))     # a tabela de niveis sobe 6% por nivel: o numero de abates fica igual
        size, drops, speed, extra = '중대형', NORMAL_DROPS.format(g0=30000 + 500 * d, g1=35000 + 500 * d), 4, ''
        skill, rng, sun, sp, mag = '*기술공격률\t\t45\n*기술공격거리\t\t350\n*기술공격범위\t\t200\n', 150, 31, 45, 5
        pot = '*물약보유수\t3\n*물약보유률\t\t100\n'
    r = RES[res]
    snd = '*효과음\t\t\t%s\n' % sound if sound else ''
    return f"""//{name} - level {lv}. Masmorras de Laxe Lore (masmorras.md, tools/masmorras/gerar.py).
*모델크기		{scale}
{extra}*속성			적
*모양파일		"{model}"

*이름			"{name}"
*Name			"{name}"

*레벨			{lv}
*활동시간		제한없음
*조직			1 1
*지능			9
*품성			Evil
*시야			450

*생명력			30000

{skill}*기술공격력		{sk[0]}	{sk[1]}
*공격력			{at[0]}	{at[1]}

*흡수율			{ab}
*블럭율			{blk}
*스턴율			{sun}
*방어력			{df}
*공격속도		9
*명중력			{acc}
*특수공격률		{sp}

*크기			{size}
*공격범위		{rng}

*생체			{r[0]}
*번개			{r[1]}
*얼음			{r[2]}
*불			{r[3]}
*독			{r[4]}
*매직			{mag}

*몬스터종족		{race}
*이동속도		{speed}
*이동타입		0
{snd}
{pot}
*경험치			{exp}

{drops}"""


def spm(title, mons, boss, hours):
    n = len(mons)
    s = '//몬스터 출현 비율\n//%s - masmorras.md\n\n*최대동시출현수\t\t200\n*출현간격\t\t5\t5\n*출현수\t\t\t2\n\n' % title
    for k, m in enumerate(mons):
        s += '*출연자\t\t"%s"\t\t%d\n' % (m[0], 10 + (n - k))
    return s + '\n*출연자두목\t"%s"\t\t"%s"\t\t2\t\t%s\n' % (boss[0], mons[-1][0], hours)


def floor(stage, start, step=48):
    """Chao alcancavel a pe a partir do ponto de chegada: {(x, z): altura}. O teto da caverna fica de fora."""
    b = open(stage, 'rb').read()
    assert b.startswith(b'SMD Stage data Ver 0.80')
    off, walk = ST_MATGRP + MATGRP_SIZE, []
    for _ in range(I(b, ST_MATGRP + 8)):
        walk.append(I(b, off + 42 * 4) & 1)
        used = I(b, off)
        off += MAT_SIZE
        if used:
            off += 4 + I(b, off)
    nv, nf = I(b, ST_NV), I(b, ST_NF)
    vs = [struct.unpack_from('<3i', b, off + k * 28 + 8) for k in range(nv)]
    fo, ground = off + nv * 28, {}
    for k in range(nf):
        v = struct.unpack_from('<4I', b, fo + k * 36 + 8)
        if not walk[v[3]]:
            continue
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = [[c / 256 for c in vs[i]] for i in v[:3]]
        n = ((by - ay) * (cz - az) - (bz - az) * (cy - ay), (bz - az) * (cx - ax) - (bx - ax) * (cz - az),
             (bx - ax) * (cy - ay) - (by - ay) * (cx - ax))
        ln = math.sqrt(sum(c * c for c in n))
        det = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz)
        if ln < 1e-6 or abs(det) < 1e-6 or -n[1] / ln < 0.6:       # so o que da para pisar
            continue
        for gx in range(math.ceil(min(ax, bx, cx) / step), math.floor(max(ax, bx, cx) / step) + 1):
            for gz in range(math.ceil(min(az, bz, cz) / step), math.floor(max(az, bz, cz) / step) + 1):
                x, z = gx * step, gz * step
                w0 = ((bz - cz) * (x - cx) + (cx - bx) * (z - cz)) / det
                w1 = ((cz - az) * (x - cx) + (ax - cx) * (z - cz)) / det
                if min(w0, w1, 1 - w0 - w1) >= -1e-6:
                    ground.setdefault((gx, gz), []).append(w0 * ay + w1 * by + (1 - w0 - w1) * cy)
    s = min(ground, key=lambda p: (p[0] * step - start[0]) ** 2 + (p[1] * step - start[1]) ** 2)
    h0 = max(ground[s])
    seen, out, todo = {(s, round(h0))}, {s: h0}, [(s, h0)]
    while todo:
        (x, z), h = todo.pop()
        for q in ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1)):
            for h2 in ground.get(q, ()):
                if abs(h2 - h) <= 40 and (q, round(h2)) not in seen:
                    seen.add((q, round(h2)))
                    out[q] = max(h2, out.get(q, h2))
                    todo.append((q, h2))
    return out, step


def points(cells, step, start, want, clear=600):
    """Pontos espalhados: sempre o mais longe dos ja escolhidos, longe das paredes e da chegada."""
    inner = [p for p in cells if all((p[0] + a, p[1] + c) in cells for a in (-1, 0, 1) for c in (-1, 0, 1))
             and (p[0] * step - start[0]) ** 2 + (p[1] * step - start[1]) ** 2 > clear ** 2]
    s = (start[0] / step, start[1] / step)
    dist = {p: (p[0] - s[0]) ** 2 + (p[1] - s[1]) ** 2 for p in inner}
    out = []
    while len(out) < want and dist:
        p = max(sorted(dist), key=dist.get)
        if out and dist[p] * step * step < 330 ** 2:
            break
        out.append((p[0] * step, p[1] * step))
        for q in dist:
            dist[q] = min(dist[q], (q[0] - p[0]) ** 2 + (q[1] - p[1]) ** 2)
    return out


def texture(b, name):
    """Texturas com cabecalho embaralhado que o jogo nao le ("AN...") viram BMP comum; o resto passa igual."""
    if name.lower().endswith('.bmp') and b[:2] == b'AN':
        for w, h in ((256, 256), (128, 128), (128, 64)):
            if 0 <= len(b) - 54 - w * h * 3 <= 4:
                n = w * h * 3
                return struct.pack('<2sIHHIIiiHHIIiiII', b'BM', 54 + n, 0, 0, 54, 40, w, h, 1, 24, 0, n, 2834, 2834, 0, 0) + b[54:54 + n]
        raise SystemExit('tamanho de textura desconhecido: ' + name)
    return b


def main():
    if '--modelos' in sys.argv:
        src = sys.argv[sys.argv.index('--modelos') + 1]
        for m in MODELOS:
            for out in (os.path.join(ROOT, 'data'), SRV):
                dst = os.path.join(out, 'char', 'monster', m)
                os.makedirs(dst, exist_ok=True)
                for f in sorted(os.listdir(os.path.join(src, m))):
                    if f.lower().rsplit('.', 1)[-1] in ('inx', 'smd', 'smb', 'bmp', 'tga'):
                        b = open(os.path.join(src, m, f), 'rb').read()
                        open(os.path.join(dst, f), 'wb').write(texture(b, f))
    mdir, fdir = os.path.join(SRV, 'GameServer', 'Monster'), os.path.join(SRV, 'GameServer', 'Field')
    files = []
    for stage, title, start, mons, boss, hours in MAPAS:
        for row in mons + [boss]:
            fn = 'LL_%d_%s.inf' % (row[2], row[0].replace(' ', ''))
            path, tail = os.path.join(mdir, fn), ''
            if os.path.exists(path):
                old = open(path, encoding='cp949', newline='').read().replace('\r\n', '\n')
                tail = old[old.index(MARCA):] if MARCA in old else ''
            open(path, 'w', encoding='cp949', newline='\r\n').write(inf(row, row is boss) + tail)
            files.append(fn)
        open(os.path.join(fdir, stage + '.ase.spm'), 'w', encoding='cp949', newline='\r\n').write(spm(title, mons, boss, hours))
        spp = os.path.join(fdir, stage + '.ase.spp')
        if not os.path.exists(spp):
            cells, step = floor(os.path.join(SRV, 'Field', 'LL', stage, stage + '.smd'), start)
            pts = points(cells, step, start, 90)
            buf = bytearray(200 * 12)
            for k, (x, z) in enumerate(pts):
                struct.pack_into('<3i', buf, k * 12, 1, x, z)
            open(spp, 'wb').write(buf)
            print(stage, len(cells), 'celulas de chao,', len(pts), 'pontos')
    listed = os.path.join(SRV, 'MonsterLoad.txt')       # carregados primeiro
    txt = open(listed, encoding='utf-8').read()
    have = {l.strip() for l in txt.splitlines()}
    new = [f for f in files if f not in have]
    if new:
        open(listed, 'w', encoding='utf-8', newline='').write(txt.rstrip('\n') + '\n' + '\n'.join(new) + '\n')
    print(len(files), 'monstros')


if __name__ == '__main__':
    main()
