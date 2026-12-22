"""Arquivos de item (GameServer/OpenItem) e linhas da tabela do jogo dos conjuntos de nivel 150 a 200.

  python3 tools/conjuntos/itens.py

Os numeros partem do item mais forte que ja existia em cada familia (Anima 145, Verus 120, Freyja 108)
e crescem no mesmo passo dos niveis 117 a 145. Rode de novo depois de mudar as tabelas abaixo.
"""
import os, re
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OI = ROOT + '/[project]/dist/server/GameServer/OpenItem'; SIN = ROOT + '/[project]/src/sinbaram'
LEVEL = [150, 160, 170, 180, 190, 200]
SET = ['Solaris', 'Rubrion', 'Azuron', 'Violeth', 'Nocturne', 'Eternal']

ATK = [10, 26, 42, 58, 74, 92]
HIT = [10, 28, 46, 64, 82, 100]
STR = [8, 24, 40, 56, 72, 88]
TAL = [4, 13, 22, 31, 40, 50]
WEAPON = {'공격력': ATK, '명중력': HIT, '크리티컬': [0, 0, 1, 1, 2, 2], '힘': STR, '재능': TAL}
CASTER = {'공격력': ATK, '명중력': HIT, '정신력': STR, '재능': TAL}
ACC = {'정신력': [15, 25, 35, 45, 55, 65]}
RES = {k: [1, 2, 3, 4, 5, 6] for k in ('생체', '불', '냉기', '번개', '독')}
# familia: (modelo, nome da peca, somas por conjunto)
F = {
 'WA1': ('WA138', 'Axe', WEAPON), 'WC1': ('WC137', 'Talon', WEAPON), 'WD1': ('WD137', 'Dagger', WEAPON),
 'WH1': ('WH139', 'Hammer', WEAPON), 'WM1': ('WM139', 'Staff', CASTER), 'WN1': ('WN137', 'Phantom', CASTER),
 'WP1': ('WP138', 'Scythe', WEAPON), 'WS1': ('WS139', 'Bow', WEAPON), 'WS2': ('WS241', 'Sword', WEAPON),
 'WT1': ('WT138', 'Javelin', WEAPON), 'WV1': ('WV137', 'Vambrace', WEAPON),
 'DA3': ('DA310', 'Armor', dict(RES, **{'흡수력': [3, 7, 11, 15, 19, 24], '방어력': [35, 90, 145, 200, 260, 320], '힘': STR, '재능': TAL})),
 'DA4': ('DA410', 'Robe', dict(RES, **{'흡수력': [2.5, 6, 9.5, 13, 16.5, 20.5], '방어력': [30, 78, 126, 174, 225, 278], '정신력': STR, '재능': TAL})),
 'DS1': ('DS139', 'Shield', dict(RES, **{'흡수력': [1, 2.5, 4, 5.5, 7, 9], '방어력': [15, 40, 65, 90, 115, 140], '힘': [6, 16, 26, 36, 46, 56], '재능': TAL})),
 'DB1': ('DB148', 'Boots', dict(RES, **{'흡수력': [2, 4, 6, 8, 10, 12], '방어력': [24, 46, 68, 90, 112, 136], '이동속도': [.1, .2, .3, .4, .5, .6], '힘': [10, 18, 26, 34, 42, 50], '민첩성': [10, 18, 26, 34, 42, 50]})),
 'DG1': ('DG137', 'Gauntlets', dict(RES, **{'흡수력': [1, 3, 5, 7, 9, 11], '방어력': [18, 42, 66, 90, 114, 140], '힘': [5, 13, 21, 29, 37, 45], '재능': [4, 10, 16, 22, 28, 34], '민첩성': [4, 10, 16, 22, 28, 34]})),
 'OA2': ('OA243', 'Bracelet', {'명중력': [10, 30, 50, 70, 90, 110], '방어력': [10, 30, 50, 70, 90, 110], '보유공간': [5, 10, 15, 20, 25, 30], '힘': [5, 13, 21, 29, 37, 45], '민첩성': [4, 10, 16, 22, 28, 34]}),
 'OA1': ('OA129', 'Amulet', dict(ACC, **{'생명력추가': [12, 18, 24, 30, 36, 44], '기력추가': [20, 29, 38, 47, 56, 66]})),
 'OR1': ('OR129', 'Ring', dict(ACC, **{'생명력추가': [11, 16, 21, 26, 31, 38], '근력추가': [25, 36, 47, 58, 69, 82]})),
 'OM1': ('OM125', 'Orb', dict(RES, **{'흡수력': [4, 5, 6, 7, 8, 9.5], '방어력': [80, 100, 120, 140, 160, 182], '기력추가': [34, 44, 54, 64, 74, 86], '정신력': [90, 106, 122, 138, 154, 170]})),
}
def code(fam, t): return '%s1%d' % (fam, t + 1) if fam in ('DA3', 'DA4') else '%s%d' % (fam, 74 + t)
def add(m, d):
    def one(x):
        v = float(x[0]) + d
        dec = max(len(x[0].split('.')[1]) if '.' in x[0] else 0, 0 if float(d).is_integer() else 1)
        return '%.*f' % (dec, v)
    return re.sub(r'\d+(?:\.\d+)?', one, m)

rows, codes, table = [], [], {}
tab = open(SIN + '/sinItem_NewGear.h', encoding='latin-1').read() + open(SIN + '/sinItem.cpp', encoding='latin-1').read()
FAMC = {'DA3': 'DA1', 'DA4': 'DA2'}
for fam, (tpl, noun, inc) in F.items():
    path = next(OI + '/' + f for f in os.listdir(OI) if f.upper() == tpl + '.TXT')
    src = open(path, 'rb').read().decode('cp949')
    row = re.search(r'\{sin\w+\s*\|\s*\w+\s*,\s*"[^"]*"\s*,\s*"%s"\s*(,[^{}]*)\}' % tpl, tab)
    assert row, tpl
    for t in range(6):
        c = code(fam, t); s = src; name = '%s %s' % (SET[t], noun)
        def put(key, val, star='*'):
            global s
            n = re.subn(r'(?m)^(%s%s[ \t]+)[^\r\n]*' % (re.escape(star), key), lambda m: m[1] + val, s, count=1)
            assert n[1] == 1, (tpl, key); s = n[0]
        put('이름', '"%s"' % name); 
        if not re.search(r'(?m)^\*Name[ \t]', s): s = re.sub(r'(?m)^(\*이름[^\r\n]*)', r'\1\r\n*Name\t\t"x"', s, count=1)
        put('Name', '"%s"' % name); put('코드', '"%s"' % c)
        put('연결파일', '"name\\%s.zhoon"' % c); put('레벨', str(LEVEL[t]))
        for k, d in inc.items():
            m = re.search(r'(?m)^\*%s[ \t]+([^\r\n/]*)' % k, s)
            assert m and re.search(r'\d', m[1]), (tpl, k)
            put(k, add(m[1], d[t]))
        price = int(re.search(r'(?m)^\*가격[ \t]+(\d+)', s)[1]); put('가격', str(int(round(price * (1.1 + .12 * t), -4))))
        open('%s/%s.txt' % (OI, c), 'wb').write(s.encode('cp949'))
        open('%s/name/%s.zhoon' % (OI, c), 'wb').write(('//%s.txt\r\n\r\n*E_NAME\t\t\t"%s"\r\n' % (c, name)).encode())
        byte = 74 + t; f = 'sin' + FAMC.get(fam, fam)
        tail = re.sub(r'"%s"' % tpl, '"%s"' % c, row[1], flags=re.I)
        if '"%s"' % c not in tail: raise SystemExit('modelo de %s: %s' % (tpl, tail))
        rows.append('\t\t{%s|0x%02X00 ,"%s"\t,"%s"%s},' % (f, byte, name, c, tail)); codes.append('\t%s|0x%02X00,\t// %s %s' % (f, byte, c, name))
        table.setdefault(t, []).append(c)
H = '// Gerado por tools/conjuntos/itens.py: conjuntos de nivel 150 a 200. Nao edite: rode de novo.\n'
open(SIN + '/sinItem_Set200.h', 'w', newline='\r\n').write(H + '\n'.join(rows) + '\n')
open(SIN + '/sinItem_Set200Codes.h', 'w', newline='\r\n').write(H + '// (incluido dentro de DeckNewGearCodes, sinItem_NewGearCodes.h)\n' + '\n'.join(codes) + '\n')
for t in table: print(SET[t], ' '.join(table[t]))
