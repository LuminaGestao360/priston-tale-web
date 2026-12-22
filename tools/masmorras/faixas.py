"""Masmorras dos niveis 20 a 139 (mapas antigos): escreve os 6 chefes de desafio e os 8 herois caidos do Templo Maldito 2
(MS_*.inf) e poe os herois na lista de monstros dele. Ver masmorras.md.

  python3 tools/masmorras/faixas.py       # mostra tambem os niveis dos equipamentos que cada chefe solta
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV = os.path.join(ROOT, '[project]', 'dist', 'server')
GS = os.path.join(SRV, 'GameServer')
MON = os.path.join(GS, 'Monster')

sys.path.insert(0, os.path.join(ROOT, 'tools', 'curva'))
from curva import chefe as curva_chefe      # noqa: E402
TULLA = curva_chefe(126, True)      # do nivel 117 para cima vale a curva (curva.md)

# nome, modelo de origem, nivel, vida, ataque, ataque da tecnica, defesa, absorcao, mira, exp, tamanho,
# (tier: peso) dos equipamentos (tier = os dois ultimos digitos do codigo, 1xx), sheltoms, itens por morte
CHEFES = [
    ('Grave Keeper', 'B_32_Ghoul.inf', 28, 1100, (28, 34), None, 190, 12, 430, 6500, 1.5, {6: 4600, 7: 2500, 8: 600}, 'os103 os104', 3),
    ('Prison Warden', 'B_59_HeadCutter 2.inf', 52, 2300, (72, 90), (82, 100), 400, 16, 640, 20000, 1.5, {9: 4600, 10: 2100, 11: 500}, 'os105 os106', 3),
    ('Shade Stalker', '90_DarkStalker.inf', 74, 5500, (100, 120), (170, 200), 650, 20, 1050, 60000, 1.8, {12: 4000, 13: 1800, 14: 450}, 'os107 os108', 3),
    ('Fallen Captain', 'M_c_guard.inf', 92, 11000, (170, 220), (210, 270), 820, 28, 1450, 180000, 0.8, {14: 3000, 15: 1200, 16: 350}, 'os108 os109', 3),
    ('Frozen Dragon', 'Turtledragon.inf', 109, 29000, (340, 450), (370, 480), 1200, 70, 1800, 700000, 1.4, {18: 2000, 20: 600, 21: 120}, 'os109 os110', 3),
    ('Elder Tulla', '130_Tulla.inf', 126, TULLA['vida'], TULLA['at'], TULLA['sk'], TULLA['df'], TULLA['ab'], 2800, TULLA['exp'], 1.3, {21: 900, 22: 300, 23: 80}, 'os110 os111', 4),
]
# os oito que tentaram deter a Mare antes de todos: um de cada classe
HEROIS = [('Fallen Fighter', 'fi', 82), ('Fallen Mecanician', 'meca', 83), ('Fallen Archer', 'ar', 84), ('Fallen Pikeman', 'pa', 85),
          ('Fallen Atalanta', 'atal', 86), ('Fallen Knight', 'kn', 87), ('Fallen Magician', 'magi', 88), ('Fallen Priestess', 'pr', 89)]
PESO = 6        # de cada heroi na lista de Dun-5, que soma 100 sem eles


def nivel(code):
    p = os.path.join(GS, 'OpenItem', code.upper() + '.txt')
    if not os.path.exists(p):
        p = os.path.join(GS, 'OpenItem', code + '.txt')
    if not os.path.exists(p):
        return None
    m = re.search(r'^\*레벨\s+(\d+)', open(p, 'rb').read().decode('cp949', 'ignore'), re.M)
    return int(m[1]) if m else None


def tier(t):
    """Os equipamentos de um tier, de todas as classes, com a mesma folga entre codigos dos chefes originais."""
    c = [p + '%02d' % (t + o) for p, o in (('da1', 1), ('da2', 1), ('wa1', 0), ('wc1', 0), ('wh1', 1), ('wm1', 1), ('wp1', 1), ('ws1', 2), ('ws2', 2),
         ('wt1', 1), ('wd1', 1), ('wv1', 1), ('wn1', 1), ('om1', 1), ('db1', 0), ('ds1', 0), ('dg1', 0), ('oa2', 0), ('or1', 1), ('oa1', 1))]
    return [x for x in c if nivel(x)]


def campo(txt, key, value):
    new, n = re.subn(r'(?m)^\*' + key + r'[ \t].*$', lambda m: '*%s\t\t%s' % (key, value), txt, count=1)
    return new if n else txt + '*%s\t\t%s\n' % (key, value)


def base(origem):
    t = open(os.path.join(MON, origem), 'rb').read().decode('cp949').replace('\r\n', '\n')
    t = '\n'.join(l for l in t.split('\n') if l.startswith('*'))         # so os campos
    for k in ('아이템카운터', '아이템모두', '아이템', '추가아이템', '이벤트아이템', '연결파일', '구별코드', '보스', '두목'):
        t = re.sub(r'(?m)^\*' + k + r'(?:[ \t].*)?\n?', '', t)
    return t.rstrip('\n') + '\n'


def comum(t, nome, lv, vida, atk, tec, defesa, absorve, mira, exp, escala):
    for k, v in (('이름', '"%s"' % nome), ('Name', '"%s"' % nome), ('레벨', lv), ('생명력', vida), ('공격력', '%d %d' % atk), ('방어력', defesa),
                 ('흡수율', absorve), ('명중력', mira), ('경험치', exp), ('모델크기', escala)):
        t = campo(t, k, v)
    return campo(t, '기술공격력', '%d %d' % tec) if tec else t


def grava(nome, lv, txt):
    fn = 'MS_%d_%s.inf' % (lv, nome.replace(' ', ''))
    txt = '//%s - level %d. Masmorras (masmorras.md, tools/masmorras/faixas.py).\n' % (nome, lv) + txt
    open(os.path.join(MON, fn), 'w', encoding='cp949', newline='\r\n').write(txt)
    return fn


def main():
    files = []
    for nome, origem, lv, vida, atk, tec, df, ab, mira, exp, esc, tiers, shel, itens in CHEFES:
        t = '*두목\n' + comum(base(origem), nome, lv, vida, atk, tec, df, ab, mira, exp, esc)
        if lv >= 117:
            t = campo(t, '물약보유수', TULLA['pocoes'])
        drops = '*아이템카운터\t\t%d\n*아이템\t\t1500\t돈\t%d\t%d\n' % (itens, exp // 10 if lv < 100 else 40000, exp // 7 if lv < 100 else 55000)
        for k, w in tiers.items():
            drops += '*아이템\t\t%d\t%s\n' % (w, ' '.join(tier(k)))
        drops += '*아이템\t\t900\t%s\n' % shel
        lvs = sorted(nivel(c) for k in tiers for c in tier(k))
        print('%-15s nivel %d, equipamentos de %d a %d' % (nome, lv, lvs[0], lvs[-1]))
        files.append(grava(nome, lv, t + drops))
    # mesma forca, EXP e drops dos vizinhos de mapa (Incubus 82), nao os numeros do castelo que os originais tinham
    drops = [l for l in open(os.path.join(MON, '82_Incubus.inf'), 'rb').read().decode('cp949').replace('\r\n', '\n').split('\n')
             if re.match(r'\*(아이템|추가아이템)', l)]
    for nome, m, lv in HEROIS:
        d = lv - 82
        t = comum(base('M_c_%s.inf' % m), nome, lv, 2800 + 150 * d, (100 + 4 * d, 130 + 4 * d), (120 + 4 * d, 155 + 4 * d), 540 + 12 * d, 14, 1250 + 15 * d,
                  44000 + 2600 * d, 0.5)
        files.append(grava(nome, lv, t + '\n'.join(drops) + '\n'))
    p = os.path.join(GS, 'Field', 'Dun-5.ase.spm')
    t = open(p, 'rb').read().decode('cp949').replace('\r\n', '\n')
    t = re.sub(r'(?m)^\*출연자\t+"Fallen .*\n', '', t)
    i = t.index('*출연자두목')
    j = t.rindex('*출연자\t', 0, i)
    j = t.index('\n', j) + 1
    t = t[:j] + ''.join('*출연자\t\t"%s"\t\t%d\n' % (h[0], PESO) for h in HEROIS) + t[j:]
    open(p, 'w', encoding='cp949', newline='\r\n').write(t)
    listed = os.path.join(SRV, 'MonsterLoad.txt')
    txt = open(listed, encoding='utf-8').read()
    have = {l.strip() for l in txt.splitlines()}
    new = [f for f in files if f not in have]
    if new:
        i = txt.index('LL_')            # antes das de Laxe Lore
        open(listed, 'w', encoding='utf-8', newline='').write(txt[:i] + '\n'.join(new) + '\n' + txt[i:])
    print(len(files), 'monstros')


if __name__ == '__main__':
    main()
