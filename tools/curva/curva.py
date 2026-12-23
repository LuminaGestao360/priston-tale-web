"""Forca, vida, defesa e EXP dos monstros do nivel 92 ao 200 (ver curva.md).

  python3 tools/curva/curva.py             escreve os Monster/*.inf (LL_, NJ_ e os mapas do 92 ao 145)
  python3 tools/curva/curva.py --tabela    so mostra os numeros de cada nivel
  python3 tools/curva/curva.py --voltar 117 138    devolve os numeros antigos (antes.txt) desses niveis

So troca as linhas de combate e a EXP: nome, modelo e drops ficam como estao. Pode rodar de novo.
Os geradores das masmorras e do Novo Jogo+ usam as mesmas contas (comum e chefe).
"""
import glob, os, re, sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MON = os.path.join(ROOT, '[project]', 'dist', 'server', 'GameServer', 'Monster')
# os da Praia do Esquecimento (Oblivion) e o Deius, com a EXP que tinham antes da curva
PRAIA = {'139_Bydream': 7668986, '139_Perma': 7668986, '140_Gem': 8129125, '140_Mel': 8129125, '141_Verdom': 8616872,
         '142_Materum': 9133885, '143_Moros': 9681918, '144_Domina': 10262833}
PRAIA_CHEFE = {'140_Deius': 40000000, '145_Samsara': 32000000}      # a EXP deles ja e a final

# monstros comuns que nascem nos mapas do 117 ao 138: a EXP antiga vezes 2,5
CAMINHO = '''117_IBomber 117_MineGolem 117_TElite 117_Xetan 118_LGuardian 118_Nihil 118_Tarantulika 119_Acero 119_Dey 119_Dey2
119_Gurkob 119_Gurkob2 120_IElite 120_IceSerpent 120_Koon 120_Koon2 121_Chalybs 121_Faugn 121_Faugn2 122_InjuredDey 122_InjuredKoon
122_Shogoth 122_Shogoth2 123_Arhdyra 123_Arhdyra2 123_InsaneCrios 124_BrokenArhdyra 124_Sathla 124_Sathla2 125_InjuredSathla
126_Igniculus 126_InsaneFaugn 126_LavaArmor 127_InsaneWitchLord 127_LavaArcher 128_Insec 129_Amesyst 129_LavaGolem 129_QuartzBat
130_Korpion 130_LavaGiant 130_QuartzSaurus 131_Flamo 132_Amonk 133_UndeadSlave 134_CrystalWraith 134_Tees 134_Toos 135_Raeda
136_Grangium 137_Roblanko 138_Oblanko'''.split()
CAMINHO_CHEFE = '120_Devil Shy,130_Draxos,130_Greedy,130_Midranda,130_Tulla,130_Yagditha,132_FlameMaiden,135_Aragonian'.split(',')
# do 92 ao 116. Ficam como estavam: Hest e Ratoo (nivel 100 no meio de mapas do 80), os chefes, castelo e eventos
MEIO = '''92_Mystic,93_icegoblin,94_coldeye,95_frozen,96_Incubussummer,96_icegolem,97_cyclopswarrior,97_frost,98_turtlecannon,
99_blizzardgiant,100_chaoscara,86_Grotesque,88_Ironfist,101_Fireworm,102_Chimera,102_Hellhound,103_Darkguard,
104_Darkmage,104_devilbird,105_Darkphalanx,105_kingspider,106_Bloodyknight,107_d_ar,107_d_atal,107_d_fi,107_d_kn,
107_d_magi,107_d_meca,107_d_pa,107_d_pr,107_seto,109_Ruca,110_Naz Senior,110_hobogolem,110_templeguard,111_Igolation,
111_Kakoa,111_UndeadMiner,112_SealCrasher,112_Sprin,112_UndeadManager,112_gorgon,113_ITechnician,113_IceWorm,
113_LTechnician,114_LEngineer,115_ISoldier,115_Minebat,115_TSoldier,115_TTechnician,115_Undead Maple,116_TBomber'''.replace('\n', '').split(',')
MEIO_NIVEL = {'86_Grotesque': 92, '88_Ironfist': 92}    # nivel 100 no arquivo, mas os vizinhos de mapa sao mais fracos
MEIO_CHEFE = {'Morgonia': 103, 'BlueMountain': 105, 'Redeye': 107, 'Turtledragon': 109, 'Bonehound': 110, 'B_104_Babel': 104,
              'B_104_Babel2': 104}      # so a EXP: davam menos que um monstro comum
ABATES = 14000                              # monstros do proprio nivel para passar de nivel
EXP_TETO = 7250000                          # a do 120. Do 115 ao 119 a tabela pede mais que no 120, e o monstro 120 nao pode render menos
ANTES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'antes.txt')      # arquivo e os 7 valores de antes da curva
CAMPOS = ('생명력', '공격력', '기술공격력', '흡수율', '방어력', '물약보유수', '경험치')

GOLPES_MAPA, GOLPES_MASMORRA = 10, 13       # golpes de um personagem com o conjunto do nivel em +10
GOLPES_CHEFE_MAPA, GOLPES_CHEFE_MASMORRA = 100, 180
MIRA = .85                                  # acerto desse personagem contra a defesa abaixo


def golpe(lv):
    """Dano medio de um golpe de habilidade (arqueira, cavaleiro, lutador; conjunto do nivel em +10), antes da absorcao."""
    if lv < 117:                            # ate o 116 a arma cresce mais devagar
        return 1000 + (50 if lv > 100 else 18) * (lv - 100)
    return 4056 + 67 * (lv - 150)


def exp(base, lv):
    """A EXP sobe 2,5 vezes no nivel 140 e 2 vezes no 200: cada nivel demora um pouco mais que o anterior."""
    return int(base * (2.5 - .5 * max(0, lv - 140) / 60))


def faixa(x):
    return round(x * .95), round(x * 1.05)


def comum(lv, masmorra):
    d = lv - 150
    forca = 520 + 4 * d if masmorra else 450 + 3.2 * d
    ab = round(44 + .4 * d)
    vida = (GOLPES_MASMORRA if masmorra else GOLPES_MAPA) * golpe(lv) * MIRA * (100 - ab) / 100
    return dict(vida=min(30000, round(vida, -2)), at=faixa(forca), sk=faixa(forca * 1.08), ab=ab, df=1400 + 10 * d, pocoes=0,
                exp=exp((3200000 if masmorra else 2560000) * 1.06 ** (lv - 124), lv))


def pede(lv):
    """EXP que falta do nivel lv ao seguinte."""
    t = open(os.path.join(ROOT, '[project]', 'src', 'LevelTable.h'), encoding='latin-1').read()
    x = [int(v) for v in re.findall(r'\d+', re.sub(r'//.*', '', t))]
    return x[lv] - x[lv - 1]


def meio(lv):
    """Do 92 ao 116: liga os mapas do 90, que ja estavam bons, ao comeco da curva no 117."""
    d, ab = lv - 92, round(22 + .36 * (lv - 92))
    forca = 169 + 7 * d
    return dict(vida=round(GOLPES_MAPA * golpe(lv) * MIRA * (100 - ab) / 100, -2), at=faixa(forca),
                sk=faixa(forca * 1.1), ab=ab, df=round(830 + 9.6 * d), pocoes=0, exp=min(EXP_TETO, pede(lv) // ABATES))


def chefe(lv, masmorra):
    """Cada pocao do monstro devolve metade da vida."""
    d = lv - 150
    forca, pocoes = (750 + 6 * d, 3) if masmorra else (620 + 5 * d, 1)
    golpes = GOLPES_CHEFE_MASMORRA if masmorra else GOLPES_CHEFE_MAPA
    passa = 30000 * (1 + pocoes / 2) / (golpes * golpe(lv) * MIRA)
    return dict(vida=30000, at=faixa(forca), sk=faixa(forca * 1.1), ab=round(100 - 100 * passa), df=1500 + 10 * d, pocoes=pocoes,
                exp=exp((15860845 if masmorra else 12700000) * 1.06 ** (lv - 145), lv))


def escreve(path, valores):
    """None em pocoes = o arquivo nao tinha a linha."""
    b = open(path, 'rb').read()
    for k, v in zip(CAMPOS, valores):
        linha = rb'(?m)^(\*' + k.encode('cp949') + rb'[ \t]+)[^\r\n/]*?([ \t]*(?://[^\r\n]*)?\r?)$'
        n = len(re.findall(linha, b))
        if n == 0 and k == '물약보유수':
            if v not in (0, None):
                raise SystemExit('%s: sem linha de pocoes' % path)
            continue
        if n != 1:
            raise SystemExit('%s: %s aparece %d vezes' % (path, k, n))
        b = re.sub(linha, lambda m: m[1] + str(v).encode() + m[2], b)
    open(path, 'wb').write(b)


def aplicar(path, c):
    escreve(path, (int(c['vida']), '%d\t%d' % c['at'], '%d\t%d' % c['sk'], c['ab'], c['df'], c['pocoes'], c['exp']))


def main():
    if '--tabela' in sys.argv:
        for lv in range(140, 201, 10):
            for nome, f in (('comum', comum), ('chefe', chefe)):
                for m in (False, True):
                    print(lv, nome, 'masmorra' if m else 'mapa', f(lv, m))
        return
    antes = {}
    for l in open(ANTES, encoding='utf-8'):
        if l.strip() and not l.startswith('#'):
            nome, *v = l.rstrip('\n').split('|')
            antes[nome] = [x.replace(' ', '\t') if x != '-' else None for x in v]
    if '--voltar' in sys.argv:
        de, ate = map(int, sys.argv[sys.argv.index('--voltar') + 1:][:2])
        volta = [k for k in antes if de <= int(re.search(r'\d+', k)[0]) <= ate]
        for k in volta:
            escreve(os.path.join(MON, k + '.inf'), antes[k])
        print(len(volta), 'monstros de volta aos numeros antigos')
        return
    n = 0
    for p in sorted(glob.glob(os.path.join(glob.escape(MON), '*.inf'))):
        nome = os.path.basename(p)[:-4]
        if nome[:3] in ('LL_', 'NJ_'):
            lv, b = int(nome.split('_')[1]), open(p, 'rb').read()
            c = (chefe if re.search(rb'(?m)^\*' + '보스'.encode('cp949'), b) else comum)(lv, nome[:3] == 'LL_')
        elif nome in PRAIA:
            lv = int(nome[:3])
            c = dict(comum(lv, False), exp=exp(PRAIA[nome], lv))
        elif nome in PRAIA_CHEFE:
            c = dict(chefe(int(nome[:3]), True), exp=PRAIA_CHEFE[nome])
        elif nome in CAMINHO:
            lv = int(nome[:3])
            c = dict(comum(lv, False), exp=exp(int(antes[nome][-1]), lv))
            if lv <= 121:
                c['exp'] = max(c['exp'], EXP_TETO)
        elif nome in MEIO:
            c = meio(MEIO_NIVEL.get(nome) or int(re.match(r'\d+', nome)[0]))
            for k, velho in (('at', antes[nome][1]), ('sk', antes[nome][2])):
                if velho.split() == ['0', '0']:     # quem so bate de longe, ou so de perto, continua assim
                    c[k] = (0, 0)
        elif nome in MEIO_CHEFE:
            v = list(antes[nome])
            v[-1] = max(int(v[-1]), min(EXP_TETO, 5 * meio(MEIO_CHEFE[nome])['exp']))
            escreve(p, v)
            n += 1
            continue
        elif nome in CAMINHO_CHEFE:         # os de EXP alta ficam com a que tinham
            c = chefe(int(nome[:3]), False)
            c['exp'] = max(c['exp'], int(antes[nome][-1]))
        elif nome == 'MS_126_ElderTulla':
            c = chefe(126, True)
        else:
            continue
        aplicar(p, c)
        n += 1
    print(n, 'monstros')


if __name__ == '__main__':
    main()
