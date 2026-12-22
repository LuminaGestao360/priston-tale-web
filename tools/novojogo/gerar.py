"""Novo Jogo+: escreve os monstros (NJ_*.inf) e as listas (.spm) dos 15 mapas de caca em versao dificil,
niveis 150 a 200. Ver novojogo.md.

  python3 tools/novojogo/gerar.py && python3 tools/conjuntos/aplicar_drops.py '[project]/dist/server/GameServer/Monster'

Cada monstro e uma copia mais forte do que ja vive no mapa normal (mesmo modelo, som e jeito de atacar): so
mudam nome, nivel, forca, EXP e drops. Os pontos de nascimento (.spp) dos mapas ja existiam.
"""
import glob, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV = os.path.join(ROOT, '[project]', 'dist', 'server')
MON, FLD = os.path.join(SRV, 'GameServer', 'Monster'), os.path.join(SRV, 'GameServer', 'Field')
# mapa, primeiro nivel, ultimo nivel (o do chefe), nome dos monstros. Nivel para entrar: NovoJogo em field.cpp
MAPAS = [
    ('fore-1', 150, 154, 'Eco'), ('forever-fall-01', 150, 154, 'Eco'),
    ('fore-2', 154, 159, 'Eco'), ('forever-fall-02', 154, 159, 'Eco'),
    ('fore-3', 159, 164, 'Eco'), ('forever-fall-03', 159, 164, 'Eco'),
    ('ruin-4', 164, 169, 'Sombra'), ('forever-fall-04', 164, 169, 'Sombra'),
    ('ruin-3', 168, 173, 'Sombra'), ('ruin-2', 173, 178, 'Sombra'), ('ruin-1', 178, 183, 'Sombra'),
    ('De-1', 182, 187, 'Furia'), ('De-2', 186, 191, 'Furia'), ('De-3', 190, 195, 'Furia'), ('De-4', 194, 200, 'Furia'),
]
# o que vem do monstro original, com o valor quando ele nao diz
COPIA = [('구별코드', None), ('모양파일', None), ('지능', '9'), ('기술공격률', None), ('기술공격거리', None), ('기술공격범위', None),
         ('블럭율', '10'), ('공격속도', '8'), ('특수공격률', '30'), ('크기', '중형'), ('공격범위', '60'), ('생체', '60'),
         ('번개', '60'), ('얼음', '60'), ('불', '60'), ('독', '60'), ('매직', '5'), ('몬스터종족', None), ('이동속도', '3'),
         ('이동타입', '0'), ('효과음', None)]
MINIMO = {'블럭율': 10, '특수공격률': 20, '생체': 40, '번개': 40, '얼음': 40, '불': 40, '독': 40, '매직': 0}
DROPS = """*아이템카운터		1
*아이템 	22973	없음
*아이템 	11000	돈 {g0}	{g1}
*아이템 	8414	ps104 ps104 ps104 pm104
*아이템 	1500	os110 os111 os112 gp144 fo112 fo113 ec105 ec106 ec107 ec105 ec106 ec107
*아이템 	1000	fo131 gp141 fo131 gp141
*아이템 	1200	os113 os114 se101 ec105 ec106 ec107
*아이템 	500	os115 os116 os117 se101 se105 ec105 ec106 ec107 ec105 ec106 ec107 ec105 ec106 ec107
*아이템 	300		pr503 pr506 pr509 pr512 pr515 pr503 pr506 pr509 pr512 pr515 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266
*아이템 	60		da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136
*아이템 	30		da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137
"""
CHEFE = """*아이템카운터		4
*아이템 	120		os111 os112 os113 os114 se101 se101 se105 se105 se105 se105 se105
*아이템 	60		os115 os116 os117 se101 se101 se101 se101 se105 se105 se105 se105 se105
*아이템 	700		pr503 pr506 pr509 pr512 pr515 pr503 pr506 pr509 pr512 pr515 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266 sp266
*아이템 	80		da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136
*아이템 	80		da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137
"""


def campo(t, nome):
    m = re.search(r'^\*' + nome + r'[ \t]+([^\r\n]*?)[ \t]*(?://[^\r\n]*)?\r?$', t, re.M)
    return m.group(1) if m and m.group(1) else None


def inf(t, nome, lv, chefe):
    d = lv - 144
    if chefe:       # um pouco abaixo dos chefes das masmorras
        at, sk = (1950 + 16 * d, 2200 + 16 * d), (2100 + 16 * d, 2400 + 16 * d)
        vida, df, ab, acc, sun = 30000, 2800 + 25 * d, 96, 3900 + 35 * d, 50
        exp, extra, drops = int(12700000 * 1.06 ** (lv - 145)), '*보스\n', CHEFE
    else:           # 4/5 da forca, da vida e da EXP dos monstros das masmorras: mapa de UP e para matar muitos
        at, sk = (1230 + 12 * d, 1310 + 12 * d), (1270 + 12 * d, 1350 + 12 * d)
        vida, df, ab, acc, sun = 24000, 3200 + 25 * d, 95, 4000 + 35 * d, 31
        exp, extra, drops = int(2560000 * 1.06 ** (lv - 124)), '', DROPS.format(g0=24000 + 400 * d, g1=28000 + 400 * d)
    copia = ''
    for k, v in COPIA:
        v = campo(t, k) or v
        if k in MINIMO: v = str(max(MINIMO[k], int(v)))
        if v: copia += '*%s\t\t%s\n' % (k, v)
    escala = float(campo(t, '모델크기') or 1) * (1.15 if chefe else 1.2)
    return f"""//{nome} - nivel {lv}. Novo Jogo+ (novojogo.md, tools/novojogo/gerar.py).
{extra}*속성			적
*모델크기		{escala:.2f}
*이름			"{nome}"
*Name			"{nome}"
*레벨			{lv}
*활동시간		제한없음
*조직			1 1
*품성			Evil
*시야			{450 if chefe else 350}
*생명력			{vida}
*공격력			{at[0]}	{at[1]}
*기술공격력		{sk[0]}	{sk[1]}
*흡수율			{ab}
*스턴율			{sun}
*방어력			{df}
*명중력			{acc}
{copia}*물약보유수		3
*물약보유률		100
*경험치			{exp}

{drops}"""


def main():
    fonte = {}
    for f in sorted(glob.glob(os.path.join(glob.escape(MON), '*.inf'))):
        if os.path.basename(f).startswith('NJ_'):
            os.remove(f)
            continue
        t = open(f, 'rb').read().decode('cp949', 'replace')
        if campo(t, '이름'):
            fonte.setdefault(campo(t, '이름').strip('"').strip(), t)
    usados, arquivos = set(), []

    def escreve(orig, lv, prefixo, chefe=False):
        base = re.sub(r'[^A-Za-z -]', '', campo(fonte[orig], 'Name').strip('"')).strip().title()
        for p in (prefixo, prefixo + ' Maior', prefixo + ' Antiga' if prefixo != 'Eco' else 'Eco Antigo', prefixo + ' Final'):
            nome = '%s de %s' % (p, base)
            if nome not in usados: break
        else: raise SystemExit('nome repetido: ' + nome)
        assert len(nome) < 32, nome
        usados.add(nome)
        fn = 'NJ_%d_%s.inf' % (lv, nome.replace(' ', ''))
        assert len(fn) < 48, fn
        open(os.path.join(MON, fn), 'w', encoding='cp949', newline='\r\n').write(inf(fonte[orig], nome, lv, chefe))
        arquivos.append(fn)
        return nome

    for i, (mapa, lo, hi, prefixo) in enumerate(MAPAS):
        acha = lambda nome: os.path.join(FLD, next(f for f in os.listdir(FLD) if f.lower() == (nome + '.ase.spm').lower()))
        velho = open(acha(mapa), 'rb').read().decode('cp949', 'replace')
        ok = lambda n: n in fonte and campo(fonte[n], 'Name')
        gente = [(n.strip(), int(w)) for n, w in re.findall(r'^\*출연자[ \t]+"([^"]*)"[ \t]+(\d+)', velho, re.M) if ok(n.strip())]
        gente.sort(key=lambda g: int(campo(fonte[g[0]], '레벨')))
        chefes = [n.strip() for n in re.findall(r'^\*출연자두목[ \t]+"([^"]*)"', velho, re.M) if ok(n.strip())]
        nomes = [(escreve(n, lo + k * (hi - 1 - lo) // max(1, len(gente) - 1), prefixo), w) for k, (n, w) in enumerate(gente)]
        # o chefe mais forte do mapa; nos mapas sem chefe, o monstro mais forte volta como chefe
        c = max(chefes, key=lambda n: int(campo(fonte[n], '레벨'))) if chefes else gente[-1][0]
        chefe = escreve(c, hi, 'Senhor' if not chefes else prefixo, True)
        maximo = int(re.search(r'^\*최대동시출현수[ \t]+(\d+)', velho, re.M).group(1))
        s = '//%s - Novo Jogo+ (novojogo.md)\n\n*최대동시출현수\t\t%d\n*출현간격\t\t5\t8\n*출현수\t\t\t1\n\n' % (mapa, max(maximo, 110))
        s += ''.join('*출연자\t\t"%s"\t\t%d\n' % n for n in nomes)
        s += '\n*출연자두목\t"%s"\t\t"%s"\t\t3\t\t%s\n' % (chefe, nomes[-1][0], ' '.join(str((i + h) % 24) for h in (0, 8, 16)))
        open(acha('o_' + mapa), 'w', encoding='cp949', newline='\r\n').write(s)
        print(mapa, lo, hi, [n for n, _ in nomes], '| chefe', chefe)
    listed = os.path.join(SRV, 'MonsterLoad.txt')
    linhas = [l for l in open(listed, encoding='utf-8').read().splitlines() if l and not l.startswith('NJ_')]
    open(listed, 'w', encoding='utf-8', newline='').write('\n'.join(linhas + arquivos) + '\n')
    print(len(arquivos), 'monstros')


main()
