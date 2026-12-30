#!/usr/bin/env python3
"""Aeternum, a Torre do Infinito (torre.md): escreve os 10 chefes (TA_*.inf), o Torre.txt e o fim do MonsterLoad.txt.

  python3 tools/torre/gerar.py

Andar novo: mais uma entrada em ANDARES (os lugares das salas saem de tools/masmorras/salas.py). Mude aqui, nao na saida.
"""
import math, os, re, sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'tools', p) for p in ('masmorras', 'curva')]
from curva import chefe as curva_chefe, comum as curva_comum, faixa                                 # noqa: E402
from faixas import CHEFES, MON, SRV, base, campo, comum, nivel, tier    # noqa: E402

# Os chefes de desafio das masmorras dao a forca ate o nivel 109; do 117 em diante vale a curva (curva.md).
PONTOS = [(c[2], c[3], *c[4], *(c[5] or [round(v * 1.15) for v in c[4]]), c[6], c[7], c[8], c[9]) for c in CHEFES if c[2] < 117]

# nome do andar, mapa, mapa dos monstros, nivel, (niveis dos monstros), salas (tipo, x, z, quantos), vidas, minutos,
# chefe: (nome, modelo de origem, nivel, tamanho), barras de vida, guardas por barra, furia % por barra,
# drops do chefe: {tier: peso} ou arquivo de onde vem, sheltoms, historia, memoria
ANDARES = [
    dict(nome='Portão dos Andarilhos', campo=17, monstros=17, min=20, niveis='14-28', vidas=4, minutos=15,
         salas=[('onda', -3643, 33406, 12), ('horda', -3547, 35614, 12), ('guardiao', -541, 36285, 10), ('chefe', -2971, 37630, 1)],
         chefe=('Brontar, o Porteiro', '33_Cyclops.inf', 27, 1.35), barras=2, guardas=2, furia=8,
         drops={6: 4600, 7: 2500, 8: 600}, shel='os103 os104', bau='PL102 PL102 PM102 PM102',
         texto='O outono nunca termina no primeiro andar. Brontar deixa todos entrarem. Ninguém contou a ele que também se pode sair.',
         memoria='"A torre apareceu numa noite sem lua. De manhã, já havia nomes gravados na pedra. Nenhum era nosso."'),
    dict(nome='Vila dos Sinos Mudos', campo=7, monstros=8, min=35, niveis='32-40', vidas=4, minutos=15,
         salas=[('horda', 11649, 14602, 12), ('resistir', 12225, 16138, 50), ('guardiao', 14625, 13642, 10), ('chefe', 14817, 11722, 1)],
         chefe=('Vorgan, Rei da Cripta', 'NJ_179_CavaleirodeOsso.inf', 42, 1.7), barras=2, guardas=2, furia=10,
         drops={8: 4600, 9: 2300, 10: 550}, shel='os104 os105', bau='PL102 PM102 PM102',
         texto='Uma vila inteira subiu com a torre e nunca percebeu. Vorgan governa quem já morreu, e cobra imposto de quem ainda não.',
         memoria='"Os sinos não tocam porque alguém os escondeu. Quem ouve um sino aqui lembra que tem para onde voltar."'),
    dict(nome='Ninho da Devoradora', campo=25, monstros=25, min=50, niveis='44-65', vidas=3, minutos=16,
         salas=[('onda', 120814, 35206, 15), ('tempo', 122734, 36742, 10), ('horda', 122446, 35782, 14), ('chefe', 123790, 35398, 1)],
         chefe=('Arakna, a Devoradora', '105_kingspider1.inf', 57, 1.1), barras=3, guardas=2, furia=8,
         drops={10: 4300, 11: 2000, 12: 500}, shel='os106 os107', bau='PL103 PM103',
         texto='Cada fio da teia segura um andarilho que desistiu de subir. Arakna não caça. Ela só espera você cansar.',
         memoria='"Um dos casulos ainda respirava. Pediu que contássemos quantos andares faltavam. Mentimos."'),
    dict(nome='Deserto do Rei Sepultado', campo=12, monstros=12, min=65, niveis='38-73', vidas=3, minutos=17,
         salas=[('onda', 34329, 11652, 16), ('guardiao', 35673, 10212, 12), ('resistir', 32313, 9252, 70), ('horda', 36633, 10212, 16), ('chefe', 37497, 12804, 1)],
         chefe=('Amenkar, o Rei Sepultado', 'NJ_187_FaraodeSangue.inf', 72, 1.4), barras=3, guardas=3, furia=8,
         drops={12: 4000, 13: 1800, 14: 450}, shel='os107 os108', bau='PL103 PL103 PM103',
         texto='Amenkar mandou construir um túmulo que tocasse o céu. A Aeternum ouviu o pedido e o colocou no quarto andar.',
         memoria='"No túmulo do rei não havia ouro. Só uma escada, e ela descia."'),
    dict(nome='Forja do Colosso', campo=28, monstros=27, min=80, niveis='81-86', vidas=3, minutos=18,
         salas=[('horda', 37653, 23364, 14), ('onda', 38997, 24900, 18), ('tempo', 40341, 23940, 12), ('guardiao', 41589, 23940, 12), ('chefe', 41205, 24900, 1)],
         chefe=('Titanus, Colosso de Ferro', '70_s_Metalgolem.inf', 87, 1.7), barras=3, guardas=3, furia=10,
         drops={14: 3000, 15: 1200, 16: 350}, shel='os108 os109', bau='PL103 PM103 PM103',
         texto='As máquinas daqui constroem os degraus da torre, sem parar e sem dono. Titanus é o único que elas obedecem.',
         memoria='"Medimos a torre de novo hoje. Ela está mais alta do que ontem."'),
    dict(nome='Pico da Nevasca Eterna', campo=35, monstros=35, min=95, niveis='96-104', vidas=3, minutos=18,
         salas=[('onda', 35522, 42859, 18), ('resistir', 36578, 39787, 80), ('horda', 37058, 40651, 16), ('guardiao', 38210, 38635, 12), ('chefe', 38786, 44491, 1)],
         chefe=('Skadrun, o Inverno Vivo', 'NJ_163_GigantedaNevasca.inf', 102, 1.4), barras=4, guardas=3, furia=8,
         drops={17: 2300, 18: 900, 19: 250}, shel='os109 os110', bau='PL104 PM104',
         texto='No meio da torre o ar congela. Skadrun guarda os que pararam para descansar, todos de pé, todos de olhos abertos.',
         memoria='"Não sente. Não durma. Se ouvir alguém chamar da neve, responda andando."'),
    dict(nome='Santuário Afundado', campo=81, monstros=76, min=115, niveis='119-124', vidas=3, minutos=20,
         salas=[('horda', -37480, 23390, 16), ('tempo', -37000, 24254, 14), ('onda', -37480, 25694, 20), ('guardiao', -36712, 27422, 14), ('chefe', -35848, 26942, 1)],
         chefe=('Thalassar, o Rei Afundado', 'NJ_169_SetooReiAfundado.inf', 122, 1.4), barras=4, guardas=3, furia=10,
         drops={21: 900, 22: 300, 23: 80}, shel='os110 os111', bau='PL104 PM104',
         texto='Existe um mar inteiro no sétimo andar, e nenhuma gota cai no sexto. Thalassar sabe por quê e não perdoa a pergunta.',
         memoria='"O rei perguntou meu nome. Respondi. Agora ele também sabe, e eu já não tenho certeza."'),
    dict(nome='Coração da Montanha', campo=77, monstros=77, min=128, niveis='126-131', vidas=3, minutos=20,
         salas=[('onda', 24879, -73662, 20), ('horda', 25359, -72798, 18), ('resistir', 25743, -76734, 90), ('guardiao', 26031, -72126, 14), ('chefe', 23535, -73470, 1)],
         chefe=('Ignarok, Senhor das Chamas', '130_LavaGiant.inf', 134, 1.3), barras=5, guardas=3, furia=8,
         drops='132_FlameMaiden.inf', shel='', bau='PL104 PL104 PM104',
         texto='A Aeternum tem um coração, e ele queima. Ignarok bate nele com um martelo para que nunca pare.',
         memoria='"Uma batida a cada andar conquistado. Hoje contei oito. Alguém lá em cima também está contando."'),
    dict(nome='Jardim de Prisma', campo=54, monstros=80, min=142, niveis='139-144', vidas=3, minutos=22,
         salas=[('onda', -142198, 140495, 20), ('tempo', -141550, 138839, 14), ('guardiao', -139342, 141527, 14), ('resistir', -137230, 139415, 90), ('horda', -137230, 138071, 18), ('chefe', -135598, 137207, 1)],
         chefe=('Prisma, Alma dos Cristais', 'NJ_187_IradeCristal.inf', 152, 1.2), barras=5, guardas=4, furia=8,
         drops='LL_157_NajantheDevourer.inf', shel='', bau='PL104 PL104 PM104 PM104',
         texto='Prisma mostra em cada cristal uma vida que você poderia ter tido. Muitos escolheram ficar olhando.',
         memoria='"Num dos cristais eu nunca tinha subido. Eu parecia feliz. Quebrei esse primeiro."'),
    dict(nome='Salão do Infinito', campo=62, monstros=62, min=160, niveis='159-163', vidas=3, minutos=25,
         salas=[('horda', -183140, 120676, 20), ('resistir', -177184, 120388, 100), ('guardiao', -178936, 115947, 16), ('tempo', -177016, 120459, 14), ('onda', -180184, 118059, 21), ('chefe', -180856, 119115, 1)],
         chefe=('Aeternus, o Infinito', '140_Deius.inf', 172, 1.3), barras=6, guardas=4, furia=10,
         drops='LL_170_Hellbeast.inf', shel='', bau='PL104 PL104 PL104 PM104 PM104',
         texto='No topo não há tesouro nem trono. Só Aeternus, que sonha a torre inteira, e que acorda toda vez que alguém chega.',
         memoria='"Ele não caiu. Sorriu, apontou para cima, e o teto se abriu em mais degraus."'),
]
# o rigor de cada andar: vida % e ataque % sobre a forca do nivel, e o que o chefe faz (1 protegido pelos guardas, 2 se cura com guardas
# vivos, 4 furia que cresce com o tempo, 8 chama guardas sem parar; somam)
RIGOR = [(100, 100, 1), (105, 103, 8), (110, 106, 2), (115, 109, 4), (120, 112, 9), (125, 115, 5), (130, 118, 10), (135, 121, 12), (145, 125, 7), (160, 130, 15)]
# monstro comum de cada nivel ate o 110: vida, ataque, defesa, absorcao, mira (mediana dos monstros dos mapas, alisada). Do 117 em diante, curva.py
COMUM = {10: (130, 10, 70, 4, 350), 20: (240, 15, 90, 6, 420), 30: (400, 26, 150, 8, 550), 40: (560, 36, 250, 9, 700), 50: (800, 50, 340, 10, 780),
         60: (1200, 68, 470, 12, 880), 70: (2000, 86, 590, 14, 1080), 80: (3500, 120, 640, 17, 1250), 90: (5800, 160, 820, 21, 1420),
         100: (6900, 232, 860, 24, 1480), 110: (9500, 319, 1020, 29, 1700)}


def linha(k, lv, vida, at, sk, df, ab, mira):
    return '%s %d | %d | %d %d | %d %d | %d | %d | %d\n' % (k, lv, vida, *at, *sk, df, ab, mira)


def tabela():
    """Forca por nivel: um monstro da torre aguenta 1,35 vez o do mapa e bate 1,25; uma barra de um chefe vale 5 monstros e ele bate 1,6."""
    t = ''
    for lv, (vida, at, df, ab, mira) in COMUM.items():
        t += linha('forca', lv, vida * 1.35, faixa(at * 1.25), faixa(at * 1.35), df, ab, mira)
    for lv in range(120, 201, 10):
        c = curva_comum(lv, True)
        t += linha('forca', lv, c['vida'], c['at'], c['sk'], c['df'], c['ab'], forca(lv)[5])
    for lv, (vida, at, df, ab, mira) in COMUM.items():
        t += linha('fchefe', lv, vida * 5, faixa(at * 1.6), faixa(at * 1.8), df * 1.1, ab, mira * 1.05)
    for lv in range(120, 201, 10):
        v = forca(lv)
        t += linha('fchefe', lv, v[0], v[1], v[2], v[3], v[4], v[5])
    return t


# a arma do Golpe Final da conquista, por classe, na ordem do JOB_CODE: prefixo do item
ARMAS = ['wa1', 'wc1', 'ws1', 'wp1', 'wt1', 'ws2', 'wm1', 'wm1', 'wd1', 'wn1', 'wv1']


def armas(lv):
    """A melhor arma que cada classe veste no nivel do chefe."""
    out = []
    for p in ARMAS:
        c = [(nivel(p + '%02d' % k) or 0, p + '%02d' % k) for k in (*range(1, 50), *range(74, 81))]      # 74 a 80: os conjuntos do 150 ao 200
        out.append(max(x for x in c if 0 < x[0] <= lv)[1].upper())
    return out


def forca(lv):
    if lv >= 117:
        c = curva_chefe(lv, True)
        return int(c['vida']), c['at'], c['sk'], c['df'], c['ab'], round(2800 + (lv - 126) * (1100 / 19 if lv < 145 else 35 + 750 / (lv - 126))), c['exp']
    a = max([p for p in PONTOS if p[0] <= lv] or PONTOS[:1])
    b = min([p for p in PONTOS if p[0] > lv] or PONTOS[-1:])
    t = max(-.1, (lv - a[0]) / max(1, b[0] - a[0]))
    v = [round(math.exp(math.log(x) * (1 - t) + math.log(y) * t)) for x, y in zip(a[1:], b[1:])]
    return v[0], (v[1], v[2]), (v[3], v[4]), v[5], v[6], v[7], v[8]


def drops(a, lv, exp):
    if isinstance(a['drops'], str):
        t = open(os.path.join(MON, a['drops']), 'rb').read().decode('cp949').replace('\r\n', '\n')
        return '\n'.join(l for l in t.split('\n') if re.match(r'\*(아이템|추가아이템)', l)) + '\n'
    ouro = (exp // 10, exp // 7) if lv < 100 else (40000, 55000)
    o = '*아이템카운터\t\t%d\n*아이템\t\t1500\t돈\t%d\t%d\n' % (3 if lv < 100 else 4, *ouro)
    for k, w in a['drops'].items():
        o += '*아이템\t\t%d\t%s\n' % (w, ' '.join(tier(k)))
    return o + '*아이템\t\t900\t%s\n' % a['shel']


def main():
    files, t = [], '''// Aeternum, a Torre do Infinito (Torre.cpp, Masmorras.cpp, torre.md). UTF-8, relido a cada 5 minutos. Gerado por tools/torre/gerar.py.
// As linhas sao as do Masmorras.txt (masmorra, desafio, drops, memoria, etapa, regra, bau); o andar N tem o ID 200+N. E mais:
//   torre ID | BARRAS DE VIDA DO CHEFE (grupo de 3 a 4: +1, de 5 a 6: +2) | GUARDAS A CADA BARRA | FURIA (% de ataque a mais por barra)
//   golpe ID | AGING | ARMA DE CADA CLASSE (ordem do jogo) para quem deu o Golpe Final na conquista do andar
//   final ID | ITENS, um deles sorteado para o Golpe Final nas outras vitorias com premio
// premios N: vitorias com premio por dia, por conta. primeira A B: Lembrancas da primeira vitoria de cada andar = A + B x andar. depois N: das outras
// plumas A B C: Plumas para a asa. Primeira vitoria de cada andar = A + B x andar; as outras com premio = C + andar
premios 2
primeira 20 10
depois 10
plumas 10 3 3
''' + '''// forca NIVEL (um monstro) e fchefe NIVEL (uma barra de um chefe) | VIDA | ATAQUE | ATAQUE DA TECNICA | DEFESA | ABSORCAO | MIRA
// rigor ID | NIVEL DO ANDAR | VIDA % | ATAQUE % | O QUE O CHEFE FAZ (soma de 1 protegido pelos guardas, 2 se cura, 4 furia, 8 chama guardas)
// Os monstros usam a forca do nivel do andar; com um grupo acima dele, sobem 60% da diferenca ate a media do grupo (Masmorras.cpp, ForceLevel)
''' + tabela()
    for i, a in enumerate(ANDARES):
        nome, origem, lv, esc = a['chefe']
        assert len(nome) < 31 and all(len(a[k].encode()) < 198 for k in ('texto', 'memoria')) and len(a['salas']) <= 6, nome
        vida, at, sk, df, ab, mira, exp = forca(lv)
        x = '*두목\n' + comum(base(origem), nome, lv, vida, at, sk, df, ab, mira, exp, esc)
        x = campo(x, '물약보유수', 0)           # as barras de vida ficam no lugar das pocoes
        x = campo(x, '활동시간', '제한없음')
        fn = 'TA_%02d_%s.inf' % (i + 1, re.sub('[^A-Za-z]', '', nome.split(',')[0]))
        x = '//%s - level %d. Aeternum, a Torre do Infinito (torre.md, tools/torre/gerar.py).\n' % (nome, lv) + x + drops(a, lv, exp)
        open(os.path.join(MON, fn), 'w', encoding='cp949', newline='\r\n').write(x)
        files.append(fn)
        n, s = 201 + i, a['salas']
        arma = armas(lv)
        aging = 15 if i == 9 else 10
        d = 'No chefe: equipamentos do nível do andar e sheltoms. Baú com poções. Golpe Final: um sheltom, e na conquista a arma da sua classe +%d' % aging
        t += f"\nmasmorra {n} | {a['campo']} | {a['min']} | {a['niveis']} | {s[0][1]} | {s[0][2]} | {a['nome']} | {nome} | 0 | {a['texto']}\n"
        t += f"desafio {n} | {sum(q for k, _, _, q in s if k != 'resistir')} | 0 | {nome}\n"
        t += f"drops {n} | {d}\nmemoria {n} | {a['memoria']}\n"
        t += ''.join(f"etapa {n} | {k} | {px} | {pz} | {q}\n" for k, px, pz, q in s)
        t += f"regra {n} | {a['monstros']} | {a['vidas']} | {a['minutos'] + 5}\nbau {n} | {a['bau']}\n"
        t += f"rigor {n} | {lv} | {' | '.join(map(str, RIGOR[i]))}\n"
        t += f"torre {n} | {a['barras']} | {a['guardas']} | {a['furia']}\ngolpe {n} | {aging} | {' '.join(arma)}\n"
        t += f"final {n} | {(a['shel'] or 'os112 os113 os114').upper()}\n"
        print('%2d %-28s nivel %3d vida %5d x%d ataque %d-%d defesa %d absorve %d mira %d  %s' % (i + 1, nome, lv, vida, a['barras'], *at, df, ab, mira, ' '.join(arma)))
    open(os.path.join(SRV, 'Torre.txt'), 'w', encoding='utf-8', newline='\n').write(t)
    listed = os.path.join(SRV, 'MonsterLoad.txt')
    b = open(listed, encoding='utf-8', newline='').read()
    fim = '\r\n' if '\r\n' in b else '\n'
    linhas = [l for l in b.splitlines() if l and not l.startswith('TA_')] + files
    open(listed, 'w', encoding='utf-8', newline='').write(fim.join(linhas) + fim)


if __name__ == '__main__':
    main()
