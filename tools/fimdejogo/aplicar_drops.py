"""Liga o equipamento de fim de jogo (conjuntos 117-145) aos monstros dos mapas novos.

  python tools/fimdejogo/aplicar_drops.py <pasta GameServer\\Monster>

Acrescenta linhas "*아이템" ao fim de cada .inf (so quando ainda nao existem, marcador FIM-DE-JOGO).
Os pesos usam a mesma escala das linhas que ja existem (monstro comum soma ~48000, chefe ~1400):
 comum 60 = 0,12% por morte para o conjunto todo; chefe 100 = 7% por morte.
Depois dele rode sempre tools/drops/equilibrar.py, que poe a chance final (drops.md).
Cada linha reparte o peso igualmente entre as pecas do conjunto.
"""
import os, sys, re

ENC = 'cp949'
MARK = '//FIM-DE-JOGO'

SETS = {
    'abyss':   'da303 da403 db129 dg129 ds128 oa229 wa131 wc130 wd130 wh132 wm132 wn130 wp131 ws132 ws234 wt131 wv130',
    'vertex':  'da304 da404 db144 dg131 ds129 oa230 wa132 wc131 wd131 wh133 wm133 wn131 wp132 ws133 ws235 wt132 wv131',
    'lunatic': 'da305 da405 db145 dg132 ds130 oa238 wa133 wc132 wd132 wh134 wm134 wn132 wp133 ws134 ws236 wt133 wv132',
    'amentia': 'da306 da406 db146 dg133 ds131 oa239 wa134 wc133 wd133 wh135 wm135 wn133 wp134 ws135 ws237 wt134 wv133',
    'degney':  'da307 da407 dg134 oa240 wa135 wc134 wd134 wh136 wm136 wn134 wp135 ws136 ws238 wt135 wv134',
    'titoum':  'da308 da408 db148 dg135 oa241 wa136 wc135 wd135 wh137 wm137 wn135 wp136 ws137 ws239 wt136 wv135',
    'ibuki':   'da309 da409 dg136 ds138 oa242 wa137 wc136 wd136 wh138 wm138 wn136 wp137 ws138 ws240 wt137 wv136',
    'anima':   'da310 da410 dg137 ds139 oa243 wa138 wc137 wd137 wh139 wm139 wn137 wp138 ws139 ws241 wt138 wv137',
}

# monstros comuns de cada mapa: arquivos .inf  ->  [(conjunto, peso)]
def comuns(files, plan):
    return {f: plan for f in files}

PLAN = {}
PLAN.update(comuns(['126_Igniculus', '126_LavaArmor', '127_LavaArcher', '128_Insec', '129_LavaGolem', '130_LavaGiant', '131_Flamo'],
                   [('abyss', 60), ('vertex', 6)]))
PLAN.update(comuns(['129_Amesyst', '129_QuartzBat', '130_QuartzSaurus', '130_Korpion', '132_Amonk', '133_UndeadSlave', '134_CrystalWraith'],
                   [('abyss', 20), ('vertex', 60), ('lunatic', 8)]))
PLAN.update(comuns(['134_Toos', '134_Tees', '135_Raeda', '136_Grangium', '137_Roblanko', '138_Oblanko', '139_Sylers'],
                   [('lunatic', 20), ('amentia', 60), ('degney', 8)]))
PLAN.update(comuns(['139_Perma', '139_Bydream', '140_Mel', '140_Gem', '141_Verdom', '142_Materum', '143_Moros', '144_Domina'],
                   [('degney', 20), ('titoum', 60), ('ibuki', 4), ('anima', 4)]))
PLAN.update(comuns(['122_InjuredDey', '122_InjuredKoon', '123_InsaneCrios', '124_BrokenArhdyra', '125_InjuredSathla', '126_InsaneFaugn', '127_InsaneWitchLord'],
                   [('abyss', 40)]))
# chefes
PLAN['132_FlameMaiden'] = [('abyss', 150), ('vertex', 100), ('+', 'oa252', 150)]
PLAN['135_Aragonian'] = [('vertex', 120), ('lunatic', 100), ('+', 'or249', 150)]
PLAN['140_Deius'] = [('lunatic', 100), ('amentia', 120), ('degney', 60), ('titoum', 10)]
PLAN['145_Samsara'] = [('degney', 60), ('titoum', 120), ('ibuki', 60), ('anima', 60)]
PLAN['130_Midranda'] = [('abyss', 100), ('+', 'dg150', 150)]
PLAN['130_Yagditha'] = [('abyss', 100), ('vertex', 40), ('+', 'oa251', 150)]


def lines(plan):
    out = [MARK]
    for p in plan:
        if p[0] == '+':
            out.append('*아이템 \t%d\t\t%s' % (p[2], p[1]))
        else:
            out.append('*아이템 \t%d\t\t%s' % (p[1], SETS[p[0]]))
    return out


def main():
    d = sys.argv[1]
    done = 0
    for name, plan in PLAN.items():
        path = os.path.join(d, name + '.inf')
        if not os.path.exists(path):
            print('NAO ACHEI', name); continue
        t = open(path, 'rb').read().decode(ENC)
        if MARK in t:
            continue
        n_new = sum(len(SETS[p[0]].split()) if p[0] != '+' else 1 for p in plan)
        count = lambda x: len(re.findall(r'\b[a-z]{2}\d{3}\b', ' '.join(re.findall(r'^\*아이템[^\r\n]*', x, re.M)), re.I)) + 4
        if count(t) + n_new >= 200:
            # a tabela do jogo guarda no maximo 200 itens por monstro: tira as linhas de equipamento
            # nivel 100-116 (da228, da229 e da301), que nao servem mais a um monstro de nivel 139+
            t = re.sub(r'^\*아이템\s+(200|100|20|10)\s+da(22[89]|301)[^\r\n]*\r?\n', '', t, flags=re.M)
        if count(t) + n_new >= 200:  # FALLITEM_MAX = 200: nao mexe, avisa
            print('CHEIO, pulei', name, count(t), n_new); continue
        t = t.rstrip() + '\r\n' + '\r\n'.join(lines(plan)) + '\r\n'
        open(path, 'wb').write(t.encode(ENC))
        done += 1
    print('monstros alterados: %d' % done)


if __name__ == '__main__':
    main()
