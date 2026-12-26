"""Distribui o equipamento do nivel 1 ao 200 pelos monstros, com uma regra so (ver drops.md).

  python3 tools/drops/distribuir.py             escreve os Monster/*.inf e refaz as somas das listas da VPS
  python3 tools/drops/distribuir.py --tabela    so mostra, mapa por mapa, o que cai e o ouro antes e depois
  python3 tools/drops/distribuir.py --conferir  confere as fichas escritas: somas, limites do jogo e se toda peca tem lugar
  python3 tools/drops/distribuir.py --atlas F   escreve em F as linhas da tabela GEAR do atlas.js do site

Rode sempre por ultimo, depois dos geradores de monstros (novojogo, masmorras, fimdejogo, conjuntos). Pode rodar de novo.
 - O que manda e o nivel de quem caca no MAPA, nao o numero no nome do monstro.
 - Cada monstro solta a peca da vez (a mais forte que se veste nesse nivel), a anterior e a proxima, de todas as familias.
 - Ouro, pocoes, sheltoms, forces, cristais e o que mais nao e equipamento ficam com a chance que ja tinham.
 - Os pesos de cada ficha somam 10 milhoes. O jogo divide o peso da linha pelo numero de itens com conta inteira.
"""
import collections, glob, hashlib, json, math, os, re, sys

sys.dont_write_bytecode = True
ENC, ESCALA, MARCA = 'cp949', 10000000, '//TAXAS-DE-DROP'
RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV = os.path.join(RAIZ, '[project]', 'dist', 'server')
GS = os.path.join(SRV, 'GameServer')
EQUIP = re.compile(r'^(w[acdhmnpstv]|d[abgs]|o[amr])\d{3}$')

# nivel: 1 peca da vez (qualquer uma do conjunto) a cada N monstros comuns, chance por morte de chefe.
# Entre duas linhas abaixo do 100 o numero e interpolado; do 100 em diante vale a linha inteira.
BAIXO = [(0, 14), (10, 16), (20, 20), (30, 26), (40, 32), (50, 40), (60, 55), (70, 90), (76, 110), (80, 200), (96, 170), (100, 150)]
TAXA = [(0, None, .60), (80, None, .35), (100, 150, .35), (110, 400, .30), (117, 1000, .15), (125, 1500, .12), (135, 2000, .10),
        (140, 2500, .08), (144, 3500, .07), (150, 4500, .06), (160, 6000, .05), (170, 8000, .04), (180, 11000, .03),
        (190, 16000, .02), (200, 26000, .012)]
ANTERIOR, PROXIMA = .6, .4          # a peca anterior e a proxima, sobre a chance de cada uma
ANTERIOR_CHEFE = 1                  # chefe do 125 para cima: a anterior cai tanto quanto a da vez
PROXIMA_150 = 1 / 3                 # do 150 para cima cada conjunto dura 10 niveis: a proxima e mais rara
MASMORRA_COMUM, MASMORRA_CHEFE, ERAGON_200 = 1.6, 4, .09
TODA_HORA = .3                      # chefe que volta a cada hora do jogo (48 segundos), do 80 para cima
# pecas de 2 a 4 degraus abaixo, que servem para vender: 1 a cada N monstros
SOBRA = [(0, 9), (10, 8), (60, 9), (80, 20), (100, 25), (117, 60), (126, 200)]
SOBRA_TETO = 75                     # do 80 para cima a sobra fica ate este nivel: a de 80 vale 400 mil no NPC
SOBRA_CHEFE = .5

# o nivel de um conjunto vale para todas as pecas dele, mesmo as que se pode vestir antes
CONJUNTOS = {
    125: 'da303 da403 db129 dg129 ds128 oa229 wa131 wc130 wd130 wh132 wm132 wn130 wp131 ws132 ws234 wt131 wv130',
    130: 'da304 da404 db144 dg131 ds129 oa230 wa132 wc131 wd131 wh133 wm133 wn131 wp132 ws133 ws235 wt132 wv131',
    132: 'da305 da405 db145 dg132 ds130 oa238 wa133 wc132 wd132 wh134 wm134 wn132 wp133 ws134 ws236 wt133 wv132',
    135: 'da306 da406 db146 dg133 ds131 oa239 wa134 wc133 wd133 wh135 wm135 wn133 wp134 ws135 ws237 wt134 wv133',
    137: 'da307 da407 dg134 oa240 wa135 wc134 wd134 wh136 wm136 wn134 wp135 ws136 ws238 wt135 wv134',
    140: 'da308 da408 db148 dg135 oa241 wa136 wc135 wd135 wh137 wm137 wn135 wp136 ws137 ws239 wt136 wv135',
    144: 'da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136',
    146: 'da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137',
}
# pecas de chefe: nunca entram na conta das outras
UNICAS = set('db130 db150 dg130 dg150 oa130 oa144 oa251 oa252'.split())
# fora da escada: trajes, itens de evento, de tempo e os que tem caminho proprio (Itens Divinos, Armadura Magica)
FORA = set('da126 da226 da317 da417 db180 dg180 ds180 oa280 om180 or180'.split()) | {'w%s180' % x for x in 'acdhmnpstv'} | {'ws280'}
FORA |= {'da%d' % n for a, b in ((131, 165), (171, 177), (182, 184), (231, 265), (271, 277), (282, 284)) for n in range(a, b + 1)}
FORA |= {'db131', 'db132', 'db134', 'oa131', 'oa132', 'oa133', 'oa136', 'oa151', 'oa153', 'oa160', 'oa161', 'oa231', 'oa232', 'oa234'}
FORA |= {'w%s%d' % (f, n) for f in 'achmnpdtv' for n in range(151, 158)} | {'ws%d' % n for n in (151, 152, 153, 252, 253, 254)}

# mapa: nivel de quem caca nele. Os que faltam valem pelo nivel de cada monstro (do 119 para cima).
NIVEIS = {
    'fore-1': (1, 8), 'forever-fall-01': (1, 8), 'pilai': (1, 8), 'fore-2': (6, 16), 'forever-fall-02': (7, 16), 'forever-fall-03': (8, 17),
    'fore-3': (8, 30), 'forever-fall-04': (14, 28), 'office': (15, 28), 'quest_iv': (15, 28), 'ruin-4': (12, 26), 'ruin-3': (18, 28),
    'ruin-2': (22, 33), 'ruin-1': (28, 40), 'village-1': (25, 40), 'village-2': (20, 40), 'de-1': (34, 42), 'de-2': (42, 56), 'de-3': (46, 58),
    'de-4': (55, 70), 'dun-1': (34, 52), 'dun-2': (46, 64), 'dun-3': (56, 70), 'tcave': (46, 60), 'mcave': (46, 60), 'dcave': (58, 74),
    'dun-4': (62, 77), 'greedy': (74, 82), 'dun-5': (78, 83), 'dun-6a': (81, 86), 'iron-1': (82, 87), 'iron-2': (86, 91), 'ice1': (90, 94),
    'ice_2': (91, 95), 'boss': (93, 98), 'lostisland': (97, 101), 'lost_temple': (100, 105), 'dun-7': (101, 105), 'dun-8': (101, 106),
    'dun-9': (104, 109), 'endless_4': (104, 109), 'mine-1': (108, 113), 'ancientw': (110, 116), 'slab': (112, 117), 'seaa': (117, 122),
}
# cada mapa puxa para um lado: a familia dele cai o dobro, sem mudar o total
ARMAS, DEFESA, JOIAS = 'armas', 'armaduras e escudos', 'joias e orbes'
VOCACAO = {}
for lado, mapas in (
        (ARMAS, 'fore-2 forever-fall-03 ruin-4 ruin-1 de-1 de-3 dun-2 tcave dun-4 dun-5 iron-1 ice1 dun-7 lostisland dun-9 slab '
                'heartoffire landofnurwn o_fore-1 o_fore-2 o_fore-3 o_ruin-4 o_ruin-2 o_de-1 o_de-3 llcave1 lldungeon1'),
        (DEFESA, 'fore-1 forever-fall-02 fore-3 ruin-3 dun-1 de-2 mcave de-4 dcave greedy iron-2 ice_2 dun-8 lost_temple endless_4 mine-1 '
                 'stemple crystalnest o_forever-fall-01 o_forever-fall-02 o_ruin-3 o_ruin-1 o_de-2 o_de-4 llcave2 lldungeon2'),
        (JOIAS, 'forever-fall-01 forever-fall-04 ruin-2 dun-3 dun-6a boss ancientw seaa oblivion o_forever-fall-03 o_forever-fall-04')):
    for m in mapas.split(): VOCACAO[m] = lado
# ficha do chefe: (peca so dele, chance por morte)
DO_CHEFE = {
    'B_44_SkeletonRanger': ('or214', .30), 'B_47_CyclopsKnight': ('or215', .30), 'B_53_Titan': ('or216', .30),
    'B_54_SkeletonKnight': ('or217', .30), 'Sb6_HeadCutter': ('or218', .30), 'B_59_HeadCutter 4': ('or219', .30),
    'B_66_Slaughter': ('or220', .30), 'B_67_IllusionKnight': ('or221', .30), 'Sb7_Figon': ('or222', .30), 'B_73_StoneGiant': ('or223', .30),
    'B_89_StygianLord': ('or224', .15), 'B_107_RatooLord': ('or225', .15), 'B_104_Babel3': ('or231', .15), '120_Fury4': ('or232', .15),
    '130_Yagditha': ('oa251', .004),
}
# nao soltavam nada: o ouro, as pocoes e os sheltoms vem de um vizinho do mesmo nivel. Nos seis chefes a ficha tinha a linha de ouro
# sem a palavra que diz que e ouro, e o jogo a jogava fora.
VAZIOS = {'120_Fury4': '100_Fury', 'S120_IceSerpent': '120_IceSerpent', 'S115_Minebat': '115_Minebat', 'S118_LGuardian': '118_LGuardian',
          'S120_IElite': '120_IElite', '118_Fury2': '100_Fury', '119_Fury3': '100_Fury',
          '45_HellPlant': 'B_28_PlantLord', '50_Slayer': 'B_23_Mephit', '70_AncientGolem': 'B_53_Titan', '70_RoyalMummy': 'B_54_SkeletonKnight',
          '90_DarkStalker': 'B_73_StoneGiant', '100_Omicronos': 'B_107_RatooLord'}
# chefes que soltavam uma coisa so por morte (ouro, item de missao ou o anel): agora sao tres sorteios, com a mesma chance do que ja caia
TRES = {'Morgonia', 'BlueMountain', 'Redeye', 'Turtledragon', 'Bonehound'}
# nao nascem em mapa de caca, mas dao premio: chefes dos Desafios e das Grandes Cacadas
AVULSOS = re.compile(r'^(MS_\d+_(GraveKeeper|PrisonWarden|ShadeStalker|FallenCaptain|FrozenDragon|ElderTulla)|HUNT_\d+_\w+)$')
EVENTO = re.compile(r'santa|spooky', re.I)
IGNORA = ('castle', 'sod-', 'fall_game', 'swamp')


def ler(p):
    return open(p, 'rb').read().decode(ENC, 'surrogateescape')


def campo(t, nome):
    m = re.search(r'^\*' + nome + r'[ \t]+"?([^"\r\n]*)', t, re.M)
    return m.group(1).strip() if m else ''


def inteiro(s):
    m = re.match(r'\d+', s)
    return int(m.group()) if m else 0


def entre(tab, nivel):
    """valor da tabela, em escala de porcentagem entre uma linha e outra"""
    if nivel >= tab[-1][0]: return tab[-1][1]
    for (a, x), (b, y) in zip(tab, tab[1:]):
        if a <= nivel < b: return math.exp(math.log(x) + (math.log(y) - math.log(x)) * (nivel - a) / (b - a))


def itens():
    r = {}
    for p in glob.glob(glob.escape(GS) + '/OpenItem/*.[tT][xX][tT]'):
        t = ler(p)
        r[os.path.basename(p)[:-4].lower()] = (inteiro(campo(t, '레벨')), inteiro(campo(t, '가격')))
    return r


def lado(f):
    return ARMAS if f[0] == 'w' else JOIAS if f in ('oa1', 'or1', 'om1') else DEFESA


def escadas(I):
    """familia -> [(nivel do degrau, [codigos])], do mais fraco ao mais forte"""
    do_set = {c: n for n, cs in CONJUNTOS.items() for c in cs.split()}
    fam = collections.defaultdict(list)
    for c in sorted(I):
        if not EQUIP.match(c) or c in FORA or c in UNICAS or c.startswith('or2'): continue
        n = int(c[2:])
        f = c[:2] + ('2' if n >= 200 and c[:2] in ('oa', 'ws') else '1' if c[:2] != 'da' else
                     'A' if n < 200 or 300 <= n < 400 else 'R')
        fam[f].append((do_set.get(c, I[c][0]), c))
    r = {}
    for f, cs in fam.items():
        grupos = collections.OrderedDict()
        for n, c in sorted(cs): grupos.setdefault(n, []).append(c)
        degraus = []
        for n, g in grupos.items():
            # os do comeco nao pedem nivel e os cinco do 80 pedem todos o mesmo: cada um ganha o seu degrau
            if n == 0: degraus += [(3 * i, [c]) for i, c in enumerate(g)]
            elif n == 80: degraus += [(80 + 4 * i, [c]) for i, c in enumerate(g)]
            else: degraus.append((n, g))
        degraus.sort(key=lambda d: d[0])
        r[f] = degraus
    return r


def linha(nivel):
    return [x for x in TAXA if x[0] <= nivel][-1]


def chance(degrau, chefe, masmorra, toda_hora):
    """por morte, do conjunto inteiro desse degrau"""
    _, n, c = linha(degrau)
    if not chefe: return 1 / (n or entre(BAIXO, degrau)) * (MASMORRA_COMUM if masmorra else 1)
    if degrau == 200 and masmorra: return ERAGON_200
    return c * (MASMORRA_CHEFE if masmorra else 1) * (TODA_HORA if toda_hora and degrau >= 76 else 1)


def pecas(E, nivel, voc, chefe, masmorra, toda_hora):
    """codigo -> chance por morte"""
    r = collections.defaultdict(float)
    peso = {f: 2 if lado(f) == voc else 1 for f in E}
    soma = sum(peso.values())
    for f, d in E.items():
        k = max([i for i, x in enumerate(d) if x[0] <= nivel] or [0])
        quota = peso[f] / soma
        proxima = PROXIMA_150 if d[k][0] >= 150 else PROXIMA
        topo = chefe and nivel >= 125
        degraus = [(k, 1), (k - 1, ANTERIOR_CHEFE if topo else ANTERIOR), (k + 1, proxima)] + ([(k - 2, ANTERIOR)] if topo else [])
        for i, vezes in degraus:
            if not 0 <= i < len(d) or (i > k and d[i][0] > nivel + 15): continue
            # o conjunto 200 ja e raro de nascenca
            v = 1 if d[i][0] == 200 else vezes
            p = chance(d[i][0], chefe, masmorra, toda_hora) * v * quota
            for c in d[i][1]: r[c] += p / len(d[i][1])
        if chefe and nivel >= 80 or nivel >= 140: continue
        velhos = [x for x in d[:max(0, k - 1)] if nivel < 80 or x[0] <= SOBRA_TETO][-3:]
        if not velhos: continue
        p = (SOBRA_CHEFE if chefe else 1 / entre(SOBRA, nivel)) * quota / len(velhos)
        for _, cs in velhos:
            for c in cs: r[c] += p / len(cs)
    return r


def mundo():
    """fichas, e onde cada uma vive"""
    fichas = {}
    for f in sorted(os.listdir(GS + '/Monster')):
        if f.lower().endswith('.inf'):
            t = ler(GS + '/Monster/' + f)
            # duas fichas com o mesmo nome: o jogo usa a ultima que carregar, entao as duas recebem o mesmo
            if campo(t, '이름'): fichas.setdefault(campo(t, '이름'), []).append(f[:-4])
    mapas = {}
    for p in sorted(glob.glob(glob.escape(GS) + '/Field/*.[sS][pP][mM]')):
        m = os.path.basename(p).lower().split('.')[0]
        if any(x in m for x in IGNORA) or m in ('o_seaa', 'o_dun-1', 'o_dun-2', 'o_dun-3', 'o_office', 'o_pilai', 'o_village-2'): continue
        t = ler(p)
        comuns = [(a.strip(), int(b)) for a, b in re.findall(r'^\*출연자[ \t]+"([^"]+)"[ \t]+(\d+)', t, re.M) if int(b)]
        chefes = [(a.strip(), len(re.findall(r'\b\d+\b', h))) for a, h in re.findall(r'^\*출연자두목[ \t]+"([^"]+)"(?:[ \t]+"[^"]*"[ \t]+\d+)?([^\r\n]*)', t, re.M)]
        mapas[m] = ([x for x in comuns if x[0] in fichas], [x for x in chefes if x[0] in fichas])
    return fichas, mapas


def lista(t, I):
    """[(codigo, peso inteiro que o jogo da a cada item, resto da linha de ouro)]"""
    r = []
    for l in re.findall(r'^\*아이템[ \t]+([^\r\n]*)', t, re.M):
        w = l.split('//')[0].split()
        if len(w) < 2: continue
        if w[1] in ('없음', '돈'): r.append((w[1], int(w[0]), w[2:])); continue
        cs = [x.lower() for x in w[1:] if x.lower() in I]
        r += [(x, int(w[0]) // len(cs), None) for x in cs]
    return r


def lista_util(t, I):
    return inteiro(campo(t, '아이템카운터')) and any(q for c, q, _ in lista(t, I) if c != '없음')


def escrever(peso, cs):
    """o jogo le ate 254 letras e 32 itens por linha"""
    return ['*아이템 \t%d\t%s' % (peso * len(cs[i:i + 25]), ' '.join(cs[i:i + 25])) for i in range(0, len(cs), 25)]


def valor(t, I):
    """(ouro no chao, venda do equipamento no NPC), em media por morte"""
    l, n = lista(t, I), inteiro(campo(t, '아이템카운터'))
    total = sum(int(x) for x in re.findall(r'^\*아이템[ \t]+(\d+)', t, re.M)) or 1
    ouro = sum(q * (int(r[0]) + int(r[1])) / 2 for c, q, r in l if c == '돈')
    venda = sum(q * I[c][1] / 5 for c, q, _ in l if EQUIP.match(c))
    return ouro * n / total, venda * n / total


def refaz(nome, t, I, E, nivel, voc, chefe, toda_hora, fonte):
    base = fonte[VAZIOS[nome]] if nome in VAZIOS and not lista_util(t, I) else t
    vezes = antes = inteiro(campo(base, '아이템카운터'))
    if nome in TRES and vezes == 1: vezes = 3
    if not vezes: return None
    total = sum(int(x) for x in re.findall(r'^\*아이템[ \t]+(\d+)', base, re.M))
    if not total: return None
    k = lambda q: q * ESCALA * antes // (total * vezes)
    linhas, soma, ouro = [], collections.OrderedDict(), 0
    proprio = DO_CHEFE.get(nome)
    for c, q, resto in lista(base, I):
        if c == '없음': continue
        if resto is not None: linhas.append('*아이템 \t%d\t돈 %s' % (k(q), ' '.join(resto))); ouro += k(q); continue
        if EQUIP.match(c) and c not in UNICAS and not c.startswith('or2'): continue
        if (proprio and c == proprio[0]) or not k(q): continue
        soma[c] = soma.get(c, 0) + k(q)
    fixo = ouro + sum(soma.values())
    anel = round(proprio[1] * ESCALA / vezes) if proprio else 0
    if fixo + anel > ESCALA * .95:  # a ficha ja soltava outra coisa sempre: abre lugar para o equipamento
        f = (ESCALA * .9 - anel) / fixo
        soma = collections.OrderedDict((c, int(q * f)) for c, q in soma.items() if int(q * f))
        linhas = [re.sub(r'\d+', lambda m: str(int(int(m.group()) * f)), l, count=1) for l in linhas]
        fixo = sum(inteiro(l.split()[1]) for l in linhas) + sum(soma.values())
    if anel: soma[proprio[0]] = anel; fixo += anel
    p = pecas(E, nivel, voc, chefe, nome.upper().startswith('LL_'), toda_hora)
    peso = {c: max(1, round(x * ESCALA / vezes)) for c, x in p.items()}
    # monstro que ja solta outra coisa quase sempre: cabe o que couber
    sobra = int(ESCALA * .9995) - fixo
    if sum(peso.values()) > sobra:
        f = sobra / sum(peso.values())
        peso = {c: max(1, int(x * f)) for c, x in peso.items()}
    grupos = collections.OrderedDict()
    for c, q in soma.items(): grupos.setdefault(q, []).append(c)
    for q, cs in grupos.items(): linhas += escrever(q, cs)
    linhas.append(MARCA)
    novos = collections.OrderedDict()
    for c, q in sorted(peso.items(), key=lambda x: (-x[1], x[0])): novos.setdefault(q, []).append(c)
    for q, cs in novos.items(): linhas += escrever(q, cs)
    usado = fixo + sum(peso.values())
    assert usado < ESCALA, nome
    assert len(soma) + len(peso) + 4 < 198, nome
    linhas.insert(0, '*아이템 \t%d\t없음' % (ESCALA - usado))
    corpo = re.sub(r'^(\*아이템[ \t][^\r\n]*|//(CONJUNTOS-150-200|FIM-DE-JOGO|TAXAS-DE-DROP|EQUIPAMENTO-80|FIM-EQUIPAMENTO-80|PESOS-VEZES-MIL)[ \t]*)(\r?\n|$)',
                   '', t, flags=re.M)
    if vezes != inteiro(campo(t, '아이템카운터')):
        corpo = re.sub(r'^\*아이템카운터[^\r\n]*(\r?\n|$)', '', corpo, flags=re.M).rstrip() + '\r\n\r\n*아이템카운터\t\t%d' % vezes
    # as marcas ficam: sao elas que dizem aos outros programas que o monstro ja foi feito
    marcas = [x for x in ('//FIM-DE-JOGO', '//CONJUNTOS-150-200') if x in t]
    return corpo.rstrip() + '\r\n\r\n' + '\r\n'.join(marcas + linhas) + '\r\n'


def somas(mudou):
    """as listas que os atualizadores da VPS conferem; a daqui tem todas as fichas"""
    with open(RAIZ + '/tools/drops/arquivos.txt', 'w', encoding='utf-8', newline='') as g:
        for n, b in sorted(mudou.items()): g.write('%s  GameServer/Monster/%s\n' % (hashlib.blake2b(b, digest_size=8).hexdigest(), n))
    for p in glob.glob(RAIZ + '/tools/*/arquivos*.txt'):
        t = open(p, encoding='utf-8', newline='').read()

        def troca(m):
            b = mudou.get(m.group(3).split('/')[-1]) if '/Monster/' in m.group(3) and '/name/' not in m.group(3) else None
            return m.group() if b is None else hashlib.blake2b(b, digest_size=8).hexdigest() + m.group(2) + m.group(3)
        n = re.sub(r'(?m)^([0-9a-f]{16})([ \t]+)([^\r\n]+)', troca, t)
        if n != t: open(p, 'w', encoding='utf-8', newline='').write(n)


def conferir(fonte, novas, casa, E, I):
    erros = []
    escada = {c: f for f, d in E.items() for _, cs in d for c in cs}
    caem = collections.defaultdict(set)
    for f, (lv, m, chefe, _) in casa.items():
        t = fonte[f]
        if novas.get(f) != t: erros.append(f + ': a ficha nao esta como este programa a escreve')
        ls = re.findall(r'^\*아이템[ \t][^\r\n]*', t, re.M)
        if sum(inteiro(l.split()[1]) for l in ls) != ESCALA: erros.append(f + ': os pesos nao somam 10 milhoes')
        for l in ls:
            if len(l.encode(ENC)) > 254 or len(l.split()) > 34: erros.append(f + ': linha grande demais')
            if not {'돈', '없음'} & set(l.split()[2:3]) and any(c not in I for c in l.lower().split()[2:]): erros.append(f + ': item que nao existe: ' + l)
        d = lista(t, I)
        if len(d) > 200: erros.append(f + ': mais de 200 itens')
        if any(q == 0 for _, q, _ in d): erros.append(f + ': item com chance zero')
        g = [c for c, q, _ in d if c in escada]
        if not g: erros.append(f + ': nao solta equipamento')
        for c in g: caem[c].add(f)
    erros += ['%s (nivel %d): nao cai de ninguem' % (c, I[c][0]) for c in sorted(set(escada) - set(caem))]
    erros += ['%s: a peca do chefe nao cai' % c for f, (c, _) in DO_CHEFE.items() if c not in [x for x, _, _ in lista(fonte[f], I)]]
    print('\n'.join(erros) or 'TUDO CERTO: %d fichas, %d pecas, todas com lugar para cair' % (len(casa), len(escada)))
    sys.exit(1 if erros else 0)


def main():
    I = itens(); E = escadas(I); fichas, mapas = mundo()
    arq = {f[:-4]: f for f in os.listdir(GS + '/Monster') if f.lower().endswith('.inf')}
    fonte = {f: ler(GS + '/Monster/' + arq[f]) for f in arq}
    comuns = {n for c, _ in mapas.values() for n, _ in c}
    casa = {}                       # ficha -> (nivel, mapa, chefe, toda hora)
    for m, (cs, bs) in mapas.items():
        for n, horas in [(n, 0) for n, _ in cs] + bs:
            f = fichas[n][-1]
            if EVENTO.search(f): continue
            chefe = n not in comuns
            lv = inteiro(campo(fonte[f], '레벨'))
            if m in NIVEIS:
                a, b = NIVEIS[m]
                if b > 77 and not chefe:    # nos mapas do 78 ao 122 o numero no nome engana: vale o lugar dele na fila do mapa
                    fila = sorted({inteiro(campo(fonte[fichas[x][-1]], '레벨')) for x, _ in cs})
                    lv = a + (b - a) * fila.index(lv) / max(1, len(fila) - 1)
                lv = b + 1 if chefe else max(a, min(b, lv))
            for f in fichas[n]:
                if f not in casa or lv < casa[f][0]: casa[f] = (lv, m, chefe, horas >= 20)
    for f in list(fonte):
        if AVULSOS.match(f): casa[f] = (inteiro(campo(fonte[f], '레벨')), '', True, False)
    novas = {}
    for f, (lv, m, chefe, toda) in sorted(casa.items()):
        t = refaz(f, fonte[f], I, E, lv, VOCACAO.get(m), chefe, toda, fonte)
        if t: novas[f] = t
        else: print('sem drop:', f)

    if '--conferir' in sys.argv: return conferir(fonte, novas, casa, E, I)
    if '--tabela' in sys.argv:
        for m, (cs, bs) in mapas.items():
            w = sum(p for _, p in cs) or 1
            a = [sum(valor(fonte[fichas[n][-1]], I)[i] * p for n, p in cs) / w for i in (0, 1)]
            d = [sum(valor(novas.get(fichas[n][-1], fonte[fichas[n][-1]]), I)[i] * p for n, p in cs) / w for i in (0, 1)]
            ch = collections.Counter()
            for n, p in cs:
                t = novas.get(fichas[n][-1])
                if not t: continue
                for c, q, _ in lista(t, I):
                    if EQUIP.match(c): ch[next((x for fam in E.values() for x, g in fam if c in g), 0)] += q * inteiro(campo(t, '아이템카운터')) * p / w / ESCALA
            print('%-18s ouro %6.0f venda %6.0f -> %6.0f | %s' % (m, a[0], a[1], d[1], ' '.join('%d:1/%.0f' % (x, 1 / y) for x, y in sorted(ch.items()))))
            for n, _ in bs:
                f = fichas[n][-1]
                if f in novas: print('      chefe %-26s nivel %3.0f venda %8.0f -> %8.0f' % (f, casa[f][0], valor(fonte[f], I)[1], valor(novas[f], I)[1]))
        return
    if '--atlas' in sys.argv:
        r = {}
        for m, (cs, bs) in mapas.items():
            ns = sorted((casa[fichas[n][-1]][0], p) for n, p in cs if fichas[n][-1] in casa)
            if not ns or m not in VOCACAO: continue
            # os poucos monstros bem mais fracos, que o mapa divide com outro, nao entram na faixa que a tela mostra
            conta, quarto = 0, sum(p for _, p in ns) / 4
            for menor, p in ns:
                conta += p
                if conta >= quarto: break
            degraus = sorted({x for d in E.values() for x, _ in d})
            pede = lambda n: 80 if 80 <= n < 100 else n
            de, ate = ([x for x in degraus if x <= n][-1] for n in (menor, ns[-1][0]))
            r[m] = [pede(de), pede(ate), VOCACAO[m]]
        with open(sys.argv[sys.argv.index('--atlas') + 1], 'w', encoding='utf-8') as g:
            for m, x in sorted(r.items()): g.write('    %s: %s,\n' % (json.dumps(m.lower()), json.dumps(x, ensure_ascii=False)))
        return
    mudou = {}
    for f, t in novas.items():
        b = t.encode(ENC, 'surrogateescape')
        if t != fonte[f]: open(GS + '/Monster/' + arq[f], 'wb').write(b)
        mudou[arq[f]] = b
    somas(mudou)
    print('fichas:', len(novas))


if __name__ == '__main__':
    main()
