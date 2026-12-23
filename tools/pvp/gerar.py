"""Zona de Guerra: escreve os monstros e os dois chefes (GUERRA_*.inf), as listas e os pontos dos dois mapas (.spm, .spp),
tira os NPCs velhos da Ricarten antiga (.spc) e poe os monstros no MonsterLoad.txt. Ver pvp.md.

  python3 tools/pvp/gerar.py <pasta com o_castle.pkl e o_village-2f.pkl>     (chao de cada mapa: {(x/48, z/48): altura})

Sem a pasta, so os monstros e as listas sao refeitos; os pontos ficam como estao.
"""
import os, pickle, re, struct, sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
for d in ('masmorras', 'curva'):
    sys.path.insert(0, os.path.join(ROOT, 'tools', d))
from curva import chefe as curva_chefe                  # noqa: E402
from faixas import GS, MON, SRV, base, campo, comum, tier   # noqa: E402
from gerar import points                                # noqa: E402  (tools/masmorras/gerar.py)

# nome novo, monstro de origem (forca, EXP e drops ficam os dele), peso na lista do mapa
VILA = [('Morador Esquecido', '64_Mummy.inf', 28), ('Soldado Esquecido', '65_DarkKnight.inf', 28),
        ('Cavaleiro Perdido', '67_IllusionKnight.inf', 24), ('Vigia da Ruina', '69_DoomGuard.inf', 20)]
CASTELO = [('Guarda do Rei Morto', '103_Darkguard.inf', 30), ('Mago do Rei Morto', '104_Darkmage.inf', 25),
           ('Lanceiro do Rei Morto', '105_Darkphalanx.inf', 25), ('Escudeiro do Rei Morto', '110_templeguard.inf', 20)]
REI = curva_chefe(125, False)
# nome (o mesmo de Zone[] em Pvp.cpp), origem, nivel, vida, ataque, tecnica, defesa, absorcao, mira, exp, tamanho, tiers, sheltoms, itens
CHEFES = [
    ('Carrasco Sombrio', '90_DarkStalker.inf', 75, 12000, (120, 145), (180, 210), 700, 30, 1200, 90000, 2.2, {12: 4000, 13: 1800, 14: 450}, 'os107 os108', 4),
    ('Rei Sem Nome', '110_death_knight.inf', 125, REI['vida'], REI['at'], REI['sk'], REI['df'], REI['ab'], 2700, REI['exp'], 1.6, {20: 1500, 21: 700, 22: 200}, 'os110 os111', 5),
]
# arquivo do mapa, monstros ao mesmo tempo, pontos, chegada, lista
MAPAS = [('o_village-2f', 45, 60, (-128020, -17355), VILA), ('o_castle', 120, 140, (-93992, -30427), CASTELO)]


def grava(nome, txt):
    fn = 'GUERRA_%s.inf' % nome.replace(' ', '')
    txt = '//%s. Zona de Guerra (pvp.md, tools/pvp/gerar.py).\n' % nome + txt
    open(os.path.join(MON, fn), 'w', encoding='cp949', newline='\r\n').write(txt)
    return fn


def main():
    files = []
    for nome, origem, _ in VILA + CASTELO:
        t = open(os.path.join(MON, origem), 'rb').read().decode('cp949').replace('\r\n', '\n')
        drops = [l for l in t.split('\n') if re.match(r'\*(아이템|추가아이템)', l)]
        t = campo(campo(base(origem), '이름', '"%s"' % nome), 'Name', '"%s"' % nome)
        files.append(grava(nome, t + '\n'.join(drops) + '\n'))
    for nome, origem, lv, vida, atk, tec, df, ab, mira, exp, esc, tiers, shel, itens in CHEFES:
        t = '*두목\n' + comum(base(origem), nome, lv, vida, atk, tec, df, ab, mira, exp, esc)
        if lv >= 117:
            t = campo(t, '물약보유수', REI['pocoes'])
        gold = exp // 10 if lv < 100 else 40000
        t += '*아이템카운터\t\t%d\n*아이템\t\t1500\t돈\t%d\t%d\n' % (itens, gold, gold * 7 // 5)
        for k, w in tiers.items():
            t += '*아이템\t\t%d\t%s\n' % (w, ' '.join(tier(k)))
        files.append(grava(nome, t + '*아이템\t\t900\t%s\n' % shel))
    for mapa, juntos, quantos, chegada, lista in MAPAS:
        f = os.path.join(GS, 'Field', mapa + '.ase')
        txt = '//Zona de Guerra - pvp.md (tools/pvp/gerar.py). O chefe quem chama e o Pvp.cpp.\n\n'
        txt += '*최대동시출현수\t\t%d\n*출현간격\t\t5\t5\n*출현수\t\t\t2\n\n' % juntos
        txt += ''.join('*출연자\t\t"%s"\t\t%d\n' % (n, p) for n, _, p in lista)
        open(f + '.spm', 'w', encoding='cp949', newline='\r\n').write(txt)
        if len(sys.argv) > 1:
            cells, step = pickle.load(open(os.path.join(sys.argv[1], mapa + '.pkl'), 'rb')), 48
            if isinstance(cells, tuple):
                cells, step = cells
            pts = points(cells, step, chegada, quantos, 200)
            b = b''.join(struct.pack('<3i', 1, x + step // 2, z + step // 2) for x, z in pts)
            open(f + '.spp', 'wb').write(b.ljust(200 * 12, b'\0'))
            print(mapa, len(pts), 'pontos')
    open(os.path.join(GS, 'Field', 'o_village-2f.ase.spc'), 'wb').write(bytes(50400))
    listed = os.path.join(SRV, 'MonsterLoad.txt')
    txt = open(listed, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in txt else '\n'
    have = {l.strip() for l in txt.splitlines()}
    new = [f for f in files if f not in have]
    if new:
        i = txt.index('LL_')
        open(listed, 'w', encoding='utf-8', newline='').write(txt[:i] + nl.join(new) + nl + txt[i:])
    print(len(files), 'monstros')


if __name__ == '__main__':
    main()
