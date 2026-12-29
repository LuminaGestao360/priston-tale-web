"""Novo Jogo+: escreve os monstros (NJ_*.inf) e as listas (.spm) dos 15 mapas de caca em versao dificil,
niveis 150 a 200. Ver novojogo.md.

  python3 tools/novojogo/gerar.py && python3 tools/conjuntos/aplicar_drops.py '[project]/dist/server/GameServer/Monster' && python3 tools/drops/distribuir.py

Cada mapa tem o seu bando (BANDOS): enxame pequeno e rapido, cacador, mago, comuns, bruto, um gigante raro e o chefe.
O corpo, o som e o jeito de atacar vem de uma ficha do jogo; nome, tamanho, nivel, forca, vida e EXP sao daqui.
Os lugares de nascer (.spp) e os mapas sao de tools/novojogo/mapas.
"""
import glob, os, re, sys, unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRV = os.path.join(ROOT, '[project]', 'dist', 'server')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'curva'))
from curva import chefe as curva_chefe, comum as curva_comum      # noqa: E402
MON, FLD = os.path.join(SRV, 'GameServer', 'Monster'), os.path.join(SRV, 'GameServer', 'Field')
# papel: tamanho (vezes o da ficha), vida, forca e EXP (vezes o comum do nivel), velocidade de andar (minimo), classe de tamanho, peso no sorteio
PAPEIS = {
    'enxame':  (.62, .42, .72, .45, 5, '소형', 34), 'cacador': (.95, .80, 1.05, .90, 4, '중형', 18), 'mago': (1.05, .75, 1.15, .95, 3, '중형', 13),
    'comum':   (1.1, 1.0, 1.0, 1.0, 3, '중형', 18), 'bruto': (1.6, 1.55, 1.3, 1.6, 3, '대형', 9), 'gigante': (2.5, 2.4, 1.55, 2.6, 3, '대형', 3),
}
CHEFE_EXP = 4       # o chefe da a EXP de 4 comuns do nivel dele: mais que o gigante (2,6). Um 200 com 5 passaria do teto de 2 bilhoes por morte
# mapa: (primeiro nivel, ultimo, o do chefe), bando: (papel, nome, ficha do corpo[, tamanho no lugar do papel])
BANDOS = {
    'fore-1': (150, 154, [('enxame', 'Carvão Vivo', '117_MineGolem'), ('cacador', 'Cão das Cinzas', 'S13_HellHound'), ('comum', 'Árvore Queimada', '16_MutantTree'),
        ('mago', 'Elemental de Brasa', '60_s_FireElemental'), ('bruto', 'Couraça de Cinza', '126_LavaArmor'), ('gigante', 'Gigante Calcinado', '130_LavaGiant')],
        ('Igniculus, o Incendiário', '126_Igniculus')),
    'forever-fall-01': (150, 154, [('enxame', 'Morto Apressado', '35_I_Zombie', .8), ('cacador', 'Arqueiro sem Olhos', 'S44_SkeletonRanger'), ('comum', 'Cortador de Cabeças', 'Sb6_HeadCutter'),
        ('mago', 'Coveiro Maldito', 'GUERRA_MagodoReiMorto'), ('bruto', 'Guarda das Covas', 'MS_28_GraveKeeper'), ('gigante', 'Colosso da Estrada', 'S106_Bloodyknight')],
        ('Cavaleiro da Morte Errante', 'S_110_death_knight')),
    'fore-2': (154, 159, [('enxame', 'Aranha do Lodo', '118_Tarantulika', .5), ('cacador', 'Serpente do Brejo', 'Bsnake'), ('comum', 'Lagarto do Pântano', 'Lizard_Soldier_3'),
        ('mago', 'Olho Tóxico', 'S_94_coldeye'), ('bruto', 'Brutamontes Escamoso', 'Lizard_Papa_3'), ('gigante', 'Colosso de Veneno', 'LL_193_VenomColossus')],
        ('Górgona do Pântano', 'S112_gorgon')),
    'forever-fall-02': (154, 159, [('enxame', 'Vespa de Sangue', '85_VampiricBee', .7), ('cacador', 'Dente de Sabre Rubro', 'LL_163_FrostSabertooth'), ('comum', 'Folha Assassina', '58_EvilMaple'),
        ('mago', 'Bruxa Escarlate', '90_I_Witch'), ('bruto', 'Domina de Espinhos', '144_Domina', 1.3), ('gigante', 'Colosso de Sangue', 'LL_195_BloodColossus')],
        ('Raiz de Sangue', '115_Undead Maple1')),
    'fore-3': (159, 164, [('enxame', 'Goblin do Gelo Negro', 'S12_Icegoblin', .7), ('cacador', 'Espírito do Frio', 'S97_frost'), ('comum', 'Fera da Neve', '100_Hest'),
        ('mago', 'Olhar Congelante', '95_frozen'), ('bruto', 'Golem do Inverno', 'S_96_icegolem'), ('gigante', 'Gigante da Nevasca', '99_blizzardgiant', 2.0)],
        ('Serpente do Inverno Eterno', 'S120_IceSerpent')),
    'forever-fall-03': (159, 164, [('enxame', 'Cria do Eclipse', 'spider'), ('cacador', 'Caçador do Eclipse', 'MS_74_ShadeStalker'), ('comum', 'Sombra Viva', '82_Shadow'),
        ('mago', 'Rainha Sombria', '83_AvelinQueen'), ('bruto', 'Vazio Encarnado', 'SB_118_Nihil'), ('gigante', 'Tecelã do Eclipse', '105_kingspider1', 1.9)],
        ('Moros, Senhor do Eclipse', '143_Moros')),
    'ruin-4': (164, 169, [('enxame', 'Arraia Voraz', 'stingray'), ('cacador', 'Soldado Afogado', 'Soldier_C'), ('comum', 'Tartaruga Canhão', 'S_98_turtlecannon'),
        ('mago', 'Verme das Profundezas', '113_IceWorm'), ('bruto', 'Tartaruga Dragão', 'Turtledragon'), ('gigante', 'Colosso do Fundo', 'S_120_mokova')],
        ('Seto, o Rei Afundado', 'S107_seto')),
    'forever-fall-04': (164, 169, [('enxame', 'Alma Penada', '8_Ghost'), ('cacador', 'Lanceiro Fantasma', 'LL_187_ShadowLancer'), ('comum', 'Marionete sem Dono', '95_I_Marionette'),
        ('mago', 'Espírito do Pranto', '88_Sadness'), ('bruto', 'Abominação Noturna', 'S86_Grotesque'), ('gigante', 'Espantalho Colossal', 'PumpkinTitan', 1.6)],
        ('Materum, Mãe dos Espíritos', '142_Materum')),
    'ruin-3': (168, 173, [('enxame', 'Morcego da Peste', '85_King Bat', .55), ('cacador', 'Guarda Empestado', 'GUERRA_GuardadoReiMorto'), ('comum', 'Carniçal da Peste', '40_I_Ghoul'),
        ('mago', 'Médico da Peste', '80_MagicMaster'), ('bruto', 'Carrasco Acorrentado', '83_Chaingolem'), ('gigante', 'Colosso Apodrecido', 'S9_Hulk')],
        ('Lúcifer da Peste', 'B_104_Lucifer')),
    'ruin-2': (173, 178, [('enxame', 'Recruta Enlouquecido', 'Soldier_A', .85), ('cacador', 'Bombardeiro', '117_IBomber'), ('comum', 'Ciclope de Assalto', '97_cyclopswarrior'),
        ('mago', 'Máquina de Guerra', '84_HyperMachine'), ('bruto', 'Quimera de Cerco', 'S102_Chimera'), ('gigante', 'Colosso de Ferro', 'LL_191_IronColossus')],
        ('General Tulla', 'S130_Tulla')),
    'ruin-1': (178, 183, [('enxame', 'Abutre de Ossos', 'SB_104_devilbird'), ('cacador', 'Caçador de Dragões Morto', 'S37_SkeletonArcher'), ('comum', 'Cavaleiro de Osso', 'S54_SkeletonKnight'),
        ('mago', 'Verme Devorador', 'S_101_Fireworm'), ('bruto', 'Cão de Ossos', 'Bonehound'), ('gigante', 'Dragão Morto-Vivo', 'Mini_Draxos', 1.4)],
        ('Gorden, Carrasco dos Ossos', '100_Omicronos')),
    'De-1': (182, 187, [('enxame', 'Escorpião Rubro', '130_Korpion', .5), ('cacador', 'Espreitador da Areia', '60_I_Sandlem'), ('comum', 'Guardião Rúnico', '87_RunicGuardian'),
        ('mago', 'Múmia Blasfema', 'C67_Nightmare'), ('bruto', 'Golem Soterrado', '70_AncientGolem', 1.4), ('gigante', 'Ciclope Titânico', '33_Cyclops')],
        ('Faraó de Sangue', '70_RoyalMummy')),
    'De-2': (186, 191, [('enxame', 'Morcego de Quartzo', '129_QuartzBat'), ('cacador', 'Sauro de Quartzo', '130_QuartzSaurus'), ('comum', 'Ira de Cristal', '134_CrystalWraith'),
        ('mago', 'Gema Viva', '140_Gem'), ('bruto', 'Ametista Bruta', '129_Amesyst'), ('gigante', 'Titã de Cristal', '136_Grangium', 2.0)],
        ('Mel, Rainha de Cristal', '140_Mel')),
    'De-3': (190, 195, [('enxame', 'Chama Faminta', '131_Flamo'), ('cacador', 'Arqueiro de Lava', '127_LavaArcher'), ('comum', 'Golem de Magma', '129_LavaGolem'),
        ('mago', 'Donzela das Chamas', '132_FlameMaiden'), ('bruto', 'Besta Infernal', 'LL_170_Hellbeast'), ('gigante', 'Colosso de Magma', 'LL_161_EmberHulk')],
        ('Yagditha, a Fornalha', 'Mini_Yagditha')),
    'De-4': (194, 200, [('enxame', 'Diabrete do Abismo', '23_Mephit', .8), ('cacador', 'Escravo do Abismo', '133_UndeadSlave'), ('comum', 'Fúria do Abismo', '79_M_Fury'),
        ('mago', 'Lorde Bruxo', '123_WLord'), ('bruto', 'Horror Rastejante', '122_Shogoth2'), ('gigante', 'Arauto de Kelvezu', 'S120_Kelvezu', 1.6)],
        ('Vermun, Rei do Abismo', '145_Samsara')),
}
# a vila entre a Terra Esquecida e o Campo de Batalha: poucos monstros na beira
VILA = ['Espreitador da Areia', 'Cavaleiro de Osso']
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


def simples(nome):
    """o nome dentro do servidor, sem acento; o nome com acento que o jogador ve vai no Nomes.txt"""
    return unicodedata.normalize('NFD', nome).encode('ascii', 'ignore').decode()


def inf(t, nome, lv, papel, tamanho):
    chefe = papel == 'chefe'
    esc, kv, kf, kx, anda, classe, _ = (1.5, 1, 1, 1, 4, '대형', 0) if chefe else PAPEIS[papel]
    d = lv - 144
    c = (curva_chefe if chefe else curva_comum)(lv, False)      # forca, vida, defesa e EXP: tools/curva/curva.py
    at, sk = (tuple(int(v * kf) for v in c[k]) for k in ('at', 'sk'))
    vida, df, ab, exp = min(30000, int(c['vida'] * kv)), c['df'], c['ab'], int(c['exp'] * kx)
    if chefe:
        exp = CHEFE_EXP * int(curva_comum(lv, False)['exp'])
        acc, sun, extra, drops = 3900 + 35 * d, 50, '*보스\n', CHEFE
    else:
        acc, sun, extra, drops = 4000 + 35 * d, 31, '', DROPS.format(g0=24000 + 400 * d, g1=28000 + 400 * d)
    copia = ''
    for k, v in COPIA:
        v = campo(t, k) or v
        if k == '크기': v = classe
        if k == '이동속도': v = str(max(anda, int(re.match(r'\d*', v)[0] or 0)))
        if k == '공격범위' and v and v.isdigit() and int(v) < 200: v = str(min(200, int(int(v) * max(1, tamanho or esc))))       # braco maior alcanca mais longe
        if k in MINIMO: v = str(max(MINIMO[k], int(re.match(r'\d*', v)[0] or 0)))
        if v: copia += '*%s\t\t%s\n' % (k, v)
    escala = float(campo(t, '모델크기') or 1) * (tamanho or esc)
    return f"""//{nome} - nivel {lv}. Novo Jogo+ (novojogo.md, tools/novojogo/gerar.py).
{extra}*속성			적
*모델크기		{escala:.2f}
*이름			"{nome}"
*Name			"{nome}"
*레벨			{lv}
*활동시간		제한없음
*조직			1 1
*품성			Evil
*시야			{450 if chefe or papel in ('cacador', 'gigante') else 350}
*생명력			{vida}
*공격력			{at[0]}	{at[1]}
*기술공격력		{sk[0]}	{sk[1]}
*흡수율			{ab}
*스턴율			{sun}
*방어력			{df}
*명중력			{acc}
{copia}*물약보유수		{c['pocoes']}
*물약보유률		100
*경험치			{exp}

{drops}"""


def main():
    fonte = {}
    for f in sorted(glob.glob(os.path.join(glob.escape(MON), '*'))):
        b = os.path.basename(f)
        if b.startswith('NJ_'): os.remove(f)
        elif b.lower().endswith('.inf'): fonte[b[:-4]] = f
    usados, arquivos = {}, []

    def escreve(nome, corpo, lv, papel, tamanho=None):
        n = simples(nome)
        assert n not in usados and len(n) < 32 and len(nome) < 32, nome
        usados[n] = nome
        fn = 'NJ_%d_%s.inf' % (lv, re.sub('[^A-Za-z]', '', n))
        assert len(fn) < 48, fn
        t = open(fonte[corpo], 'rb').read().decode('cp949', 'replace')
        open(os.path.join(MON, fn), 'w', encoding='cp949', newline='\r\n').write(inf(t, n, lv, papel, tamanho))
        arquivos.append(fn)
        return n

    acha = lambda nome: os.path.join(FLD, next(f for f in os.listdir(FLD) if f.lower() == ('o_' + nome + '.ase.spm').lower()))
    for i, (mapa, (lo, hi, bando, chefe)) in enumerate(BANDOS.items()):
        nomes = [(escreve(b[1], b[2], lo + k * (hi - 1 - lo) // (len(bando) - 1), b[0], *b[3:]), PAPEIS[b[0]][6]) for k, b in enumerate(bando)]
        c = escreve(chefe[0], chefe[1], hi, 'chefe')
        s = '//%s - Novo Jogo+ (novojogo.md)\n\n*최대동시출현수\t\t150\n*출현간격\t\t5\t8\n*출현수\t\t\t2\n\n' % mapa
        s += ''.join('*출연자\t\t"%s"\t\t%d\n' % n for n in nomes)
        s += '\n*출연자두목\t"%s"\t\t"%s"\t\t3\t\t%s\n' % (c, nomes[4][0], ' '.join(str((i + h) % 24) for h in (0, 8, 16)))
        open(acha(mapa), 'w', encoding='cp949', newline='\r\n').write(s)
    vila = open(acha('village-1'), 'rb').read().decode('cp949'); v = iter(VILA)
    vila = re.sub(r'(?m)^(\*출연자[ \t]+")[^"]*', lambda m: m[1] + simples(next(v)), vila)
    open(acha('village-1'), 'wb').write(vila.encode('cp949'))
    listed = os.path.join(SRV, 'MonsterLoad.txt')
    linhas = [l for l in open(listed, encoding='utf-8').read().splitlines() if l and not l.startswith('NJ_')]
    open(listed, 'w', encoding='utf-8', newline='').write('\n'.join(linhas + arquivos) + '\n')
    # o nome que o jogador ve
    p = os.path.join(SRV, 'Nomes.txt'); b = open(p, encoding='utf-8', newline='').read(); fim = '\r\n' if '\r\n' in b else '\n'
    L = [l for l in b.split(fim) if not re.match(r'monstro\|((Eco|Sombra|Furia|Senhor)( Maior| Antig[oa]| Final)? de )', l) and not (l.startswith('monstro|') and l.split('|')[1] in usados)]
    k = max(i for i, l in enumerate(L) if l.startswith('monstro|')) + 1
    L[k:k] = ['monstro|%s|%s' % (n, usados[n]) for n in sorted(usados) if usados[n] != n]
    open(p, 'w', encoding='utf-8', newline='').write(fim.join(L))
    print(len(arquivos), 'monstros')


main()
