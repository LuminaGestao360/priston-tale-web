"""Chefes das Grandes Cacadas: escreve os HUNT_*.inf e os poe no MonsterLoad.txt. Ver cacadas.md.

  python3 tools/cacadas/chefes.py       # mostra os niveis dos equipamentos que cada um solta

Arquivos proprios (e nao os chefes do mapa) porque o nome tem de ser fixo: o tradutor de nomes da VPS troca o dos originais.
"""
import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'masmorras'))
import faixas as f

# como em faixas.py; a vida e de um grupo, nao de um jogador (o maximo do jogo e 32000)
CHEFES = [
    ('Olho da Nevoa', 'B_33_Cyclops.inf', 28, 4500, (26, 34), None, 170, 10, 420, 9000, 1.7, {6: 4600, 7: 2500, 8: 600}, 'os103 os104', 4),
    ('Rei sem Coroa', 'B_43_MightyGoblin.inf', 32, 5500, (30, 38), None, 190, 10, 450, 11000, 1.7, {6: 4000, 7: 2800, 8: 800}, 'os103 os104', 4),
    ('Tita das Areias', 'B_53_Titan.inf', 56, 14000, (76, 96), (90, 112), 400, 16, 760, 32000, 1.7, {9: 4600, 10: 2300, 11: 600}, 'os105 os106', 4),
    ('Algoz sem Nome', 'B_66_Slaughter.inf', 62, 16000, (84, 106), (100, 124), 450, 16, 840, 42000, 1.6, {10: 4200, 11: 2000, 12: 600}, 'os106 os107', 4),
    ('Colosso de Perum', 'B_73_StoneGiant.inf', 94, 30000, (180, 230), (220, 280), 820, 24, 1450, 200000, 1.8, {14: 3000, 15: 1400, 16: 400}, 'os108 os109', 4),
    ('Olhar da Nevasca', 'Redeye.inf', 100, 31000, (200, 260), (240, 310), 880, 26, 1550, 260000, 1.4, {15: 2600, 16: 1400, 17: 400}, 'os108 os109', 4),
    # o do Encontro de Sabado: todos os niveis juntos, por isso fraco no corpo a corpo; quem manda e Cacadas_Damage e os golpes avisados
    ('Devorador de Nomes', '143_Moros.inf', 20, 32000, (20, 26), (22, 30), 10, 0, 400, 2000, 1.6, {6: 4000, 7: 2800, 8: 800}, 'os103 os104', 4),
]

# Do nivel 140 em diante: a ficha e os drops de um chefe do Novo Jogo+ da mesma faixa, com nome, nivel e forca proprios (a curva
# de tools/curva). nome, ficha de origem, nivel. Dois itens por morte e nao quatro: o chefe da cacada
# volta varias vezes por dia, o do mapa so tres
ALTOS = [
    ('Vigia do Limiar', 'NJ_154_CavaleirodaMorteErrante.inf', 146),
    ('Rainha das Cinzas', 'NJ_154_IgniculusoIncendiario.inf', 150),
    ('Juiz do Silencio', 'NJ_173_LuciferdaPeste.inf', 172),
    ('Guardiao Afogado', 'NJ_169_SetooReiAfundado.inf', 176),
]


def altos():
    files = []
    for nome, origem, lv in ALTOS:
        t = open(os.path.join(f.MON, origem), 'rb').read().decode('cp949').replace('\r\n', '\n')
        t = '\n'.join(l for l in t.split('\n') if not l.startswith(('//', '*연결파일', '*구별코드', '*보스')))
        c = f.curva_chefe(lv, False)
        for k, v in (('이름', '"%s"' % nome), ('Name', '"%s"' % nome), ('레벨', lv), ('생명력', 32000), ('공격력', '%d %d' % c['at']),
                     ('기술공격력', '%d %d' % c['sk']), ('흡수율', c['ab']), ('방어력', c['df']), ('물약보유수', 0), ('경험치', c['exp']), ('아이템카운터', 2)):
            t = f.campo(t, k, v)
        fn = 'HUNT_%d_%s.inf' % (lv, nome.replace(' ', ''))
        txt = '//%s - level %d. Grandes Cacadas (cacadas.md, tools/cacadas/chefes.py).\n*두목\n' % (nome, lv) + t.strip('\n') + '\n'
        open(os.path.join(f.MON, fn), 'w', encoding='cp949', newline='\r\n').write(txt)
        files.append(fn)
    return files


def main():
    files = altos()
    for nome, origem, lv, vida, atk, tec, df, ab, mira, exp, esc, tiers, shel, itens in CHEFES:
        t = '*두목\n' + f.comum(f.base(origem), nome, lv, vida, atk, tec, df, ab, mira, exp, esc)
        t += '*아이템카운터\t\t%d\n*아이템\t\t1500\t돈\t%d\t%d\n' % (itens, exp // 10, exp // 7)
        for k, w in tiers.items():
            t += '*아이템\t\t%d\t%s\n' % (w, ' '.join(f.tier(k)))
        t += '*아이템\t\t900\t%s\n' % shel
        lvs = sorted(f.nivel(c) for k in tiers for c in f.tier(k))
        print('%-17s nivel %d, equipamentos de %d a %d' % (nome, lv, lvs[0], lvs[-1]))
        fn = 'HUNT_%d_%s.inf' % (lv, nome.replace(' ', ''))
        if os.path.exists(os.path.join(f.MON, fn)):
            continue            # os drops dele ja foram acertados por tools/drops: apague a ficha para refazer do zero
        txt = '//%s - level %d. Grandes Cacadas (cacadas.md, tools/cacadas/chefes.py).\n' % (nome, lv) + t
        open(os.path.join(f.MON, fn), 'w', encoding='cp949', newline='\r\n').write(txt)
        files.append(fn)
    listed = os.path.join(f.SRV, 'MonsterLoad.txt')
    txt = open(listed, encoding='utf-8').read()
    have = {l.strip() for l in txt.splitlines()}
    new = [x for x in files if x not in have]
    if new:
        i = txt.index('MS_')
        open(listed, 'w', encoding='utf-8', newline='').write(txt[:i] + '\n'.join(new) + '\n' + txt[i:])


if __name__ == '__main__':
    main()
