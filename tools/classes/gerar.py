"""Faz a tabela das skills em percentual (Biblia, parte 6) e mede as 11 classes antes e depois.
    python3 tools/classes/gerar.py            mede e escreve [project]/src/sinbaram/ClassesTabela.h e tools/classes/medidas.json
    python3 tools/classes/gerar.py --conferir so mede com a tabela que ja esta no jogo
dados.json: por classe e nivel, a ficha de um personagem com a arma do nivel em +10 (ataque medio P, critico, velocidade);
por skill, o tempo da animacao, os golpes por uso, a recarga e quanto ela tirava antes, em % do ataque, no grau 10."""
import json, os, re, sys
AQUI = os.path.dirname(os.path.abspath(__file__))
TABELA = os.path.join(AQUI, '..', '..', '[project]', 'src', 'sinbaram', 'ClassesTabela.h')
D = json.load(open(os.path.join(AQUI, 'dados.json')))
NIVEIS = (60, 100, 150, 200)
JOB = {'Lutador': 'FIGHTER', 'Mecanico': 'MECHANICIAN', 'Arqueira': 'ARCHER', 'Pikeman': 'PIKEMAN', 'Atalanta': 'ATALANTA',
       'Cavaleiro': 'KNIGHT', 'Mago': 'MAGICIAN', 'Sacerdotisa': 'PRIESTESS', 'Assassina': 'ASSASSIN', 'Xama': 'SHAMAN', 'Artista': 'MARTIALARTIST'}
FISICAS = ('Lutador', 'Mecanico', 'Arqueira', 'Pikeman', 'Atalanta', 'Cavaleiro', 'Assassina', 'Artista')
# o que a classe tem sozinha, a partir de que nivel: os buffs de ataque dela (vale o maior) e, em % do ataque por segundo, a criatura,
# o falcao e a espada que batem sozinhos. Antes, os buffs do grau 5 somavam 58%, 120% e 150% ao dano, e so tres classes os tinham.
BUFF_ANTES = {'Mecanico': [(98, 58)], 'Pikeman': [(94, 120)], 'Mago': [(98, 150)]}
BUFF = {'Lutador': [(71, 12), (98, 18)], 'Mecanico': [(98, 18)], 'Arqueira': [(78, 10)], 'Pikeman': [(94, 20)], 'Atalanta': [(51, 10)],
        'Cavaleiro': [(74, 8)], 'Mago': [(46, 10), (98, 20)]}
CRIATURA = {'Mecanico': [(78, 46)], 'Arqueira': [(31, 24), (68, 70)], 'Mago': [(58, 20), (68, 63)], 'Xama': [(68, 46)],
            'Sacerdotisa': [(78, 25)], 'Atalanta': [(94, 46)]}
# os poucos nomes que mudam entre a skill (SKILL_) e o golpe dela (SKILL_PLAY_)
NOME = {'RAGEOF_ZECRAM': 'RAGE_OF_ZECRAM', 'BONE_SMASH': 'BONE_CRASH', 'DESTROYER': 'DETORYER', 'PIKEWIND': 'PIKE_WIND', 'ARROWOF_RAGE': 'ARROW_OF_RAGE',
        'COLUMN_OF_WATER': 'WATORNADO', 'METEO': 'M_METEO', 'MULTI_SPARK': 'MULTISPARK'}
MAGICAS = ('Mago', 'Sacerdotisa', 'Xama')
GRAU1 = .60		# o grau 1 vale isto do grau 10, e sobe em linha reta


def por_segundo(lv):		# quanto uma skill de um alvo rende por segundo, em % do ataque, pelo nivel em que se aprende
    return 150 if lv <= 26 else 200 if lv <= 50 else 270 if lv <= 70 else 380


def tempo(s, sp):		# segundos de um uso (SkillSub.cpp: a velocidade da animacao)
    v = s['v'] or 80 * (256 + 32 * max(0, min(6, sp - 6))) / 256
    fr = s['fr'] if s['L'] == 1 else s['ev'] * s['L'] * .9 + (s['fr'] - s['ev'])
    return fr * 160 / v / 70 + .05


def rende(classe, lv, pct, extras=1, T=60):		# dano por segundo em 60 s, sempre com a skill pronta que mais rende
    f = D['fichas'][classe][str(lv)]
    lista = [(s, tempo(s, f['sp']), pct(s, lv)) for s in D['skills'] if s['c'] == classe and s['lv'] <= lv - 8]
    cr = 1 + .7 * f['cr'] / 100
    t = tot = 0
    pronta = {}
    while t < T:
        o = [x for x in lista if pronta.get(x[0]['n'], 0) <= t]
        if not o:
            t += .05
            continue
        s, dt, d = max(o, key=lambda x: x[2] * x[0]['H'] / x[1])
        tot += d * s['H'] * cr
        pronta[s['n']] = t + s['cd']
        t += dt
    r = tot / t
    no = lambda q: max([v for l, v in q.get(classe, []) if lv >= l] or [0])
    r *= 1 + no(BUFF if extras else BUFF_ANTES) / 100
    if extras: r += no(CRIATURA)
    return r * f['P'] / 100


def antes(s, lv): return s['antes'][str(lv)]
def cinco(x): return max(5, int(x / 5 + .5) * 5)


def gerar():
    alvo = {}
    for l in NIVEIS:		# a forca do jogo nao muda: todas vao para a media de hoje das 8 classes fisicas
        alvo[l] = sum(rende(c, l, antes, 0) for c in FISICAS) / len(FISICAS)
    base = {}
    for s in D['skills']:
        t = tempo(s, 8)
        b = por_segundo(s['lv']) * t * (1 + .045 * s['cd']) * (.8 if s['k'] == 'R' else 1) / s['H']
        if s['c'] not in MAGICAS and s['antes']['150'] > 100:		# guarda um pouco do jeito que a skill ja tinha
            b = b ** .7 * s['antes']['150'] ** .3
        base[s['c'], s['n']] = b
    fator = {c: 1.0 for c in JOB}
    for _ in range(12):
        for c in JOB:
            m = 1.0
            for l in NIVEIS: m *= alvo[l] / rende(c, l, lambda s, lv: base[c, s['n']] * fator[c])
            fator[c] *= m ** .25
    pct = {k: cinco(v * fator[k[0]]) for k, v in base.items()}
    curva = {c: [int(100 * alvo[l] / rende(c, l, lambda s, lv: pct[c, s['n']]) + .5) for l in NIVEIS] for c in JOB}
    return alvo, pct, curva


def escreve(pct, curva):
    out = ['// Feita por tools/classes/gerar.py: nao mude aqui. As skills de ataque em % do ataque (fisico, ou Poder Magico dos cajados).',
           '// { skill, golpe, classe, { graus 1 a 10 } }, na ordem das classes. O servidor bate com ela (Classes.cpp) e o jogo a mostra (sinSkill.cpp).',
           '#pragma once', '', 'struct sCLASSES_SKILL { unsigned int code; unsigned char play; unsigned char job; short pct[10]; };', '',
           'static const sCLASSES_SKILL ClassesTabela[] = {']
    for s in D['skills']:
        p = pct[s['c'], s['n']]
        g = [cinco(p * (GRAU1 + (1 - GRAU1) * i / 9)) for i in range(10)]
        out.append('\t{ SKILL_%s , SKILL_PLAY_%s , JOBCODE_%s , { %s } },' % (NOME.get(s['n'], s['n']), s['n'], JOB[s['c']], ','.join(map(str, g))))
    out += ['};', '#define CLASSES_TABELA\t(int)(sizeof(ClassesTabela)/sizeof(ClassesTabela[0]))', '',
            '// O ajuste fino de cada classe contra monstros, em %, nos niveis 60, 100, 150 e 200 (entre eles, em linha reta). JOBCODE 1 a 11.',
            'static const short ClassesCurva[12][4] = {', '\t{ 100,100,100,100 },']
    ordem = ['Lutador', 'Mecanico', 'Arqueira', 'Pikeman', 'Atalanta', 'Cavaleiro', 'Mago', 'Sacerdotisa', 'Assassina', 'Xama', 'Artista']
    for c in ordem: out.append('\t{ %s },\t\t// %s' % (','.join(map(str, curva[c])), c))
    out += ['};', '']
    open(TABELA, 'w', newline='\n').write('\n'.join(out))


def le():
    t = open(TABELA).read()
    pct = {}
    for s in D['skills']:
        m = re.search(r'SKILL_PLAY_%s , JOBCODE_%s , \{ ([\d,]+) \}' % (s['n'], JOB[s['c']]), t)
        pct[s['c'], s['n']] = int(m[1].split(',')[9])
    curva = {{'Artista': 'Artista'}.get(m[2], m[2]): [int(x) for x in m[1].split(',')] for m in re.finditer(r'\{ ([\d,]+) \},\t\t// (\w+)', t)}
    return pct, curva


if __name__ == '__main__':
    if '--conferir' not in sys.argv:
        alvo, pct, curva = gerar()
        escreve(pct, curva)
    pct, curva = le()
    med = {c: {'antes': [round(rende(c, l, antes, 0)) for l in NIVEIS],
               'depois': [round(rende(c, l, lambda s, lv: pct[c, s['n']]) * curva[c][i] / 100) for i, l in enumerate(NIVEIS)]} for c in JOB}
    print('%-12s %32s | %32s | ajuste' % ('dano/segundo', 'antes 60/100/150/200', 'depois'))
    for c in JOB: print('%-12s %8d%8d%8d%8d | %8d%8d%8d%8d |' % (c, *med[c]['antes'], *med[c]['depois']), curva[c])
    pior = 0
    for i, l in enumerate(NIVEIS):
        a = [med[c]['antes'][i] for c in JOB]; d = [med[c]['depois'][i] for c in JOB]
        dif = 100 * (max(d) / min(d) - 1)
        pior = max(pior, dif)
        print('nivel %d: a mais forte matava em %.1fx menos tempo que a mais fraca; agora a diferenca e de %.1f%%' % (l, max(a) / min(a), dif))
    json.dump(med, open(os.path.join(AQUI, 'medidas.json'), 'w'), indent=1)
    if '-v' in sys.argv:
        for s in D['skills']: print(s['c'], s['n'], s['lv'], 'antes', s['antes']['150'], 'agora', pct[s['c'], s['n']], 'x%d' % s['H'], 'rende', round(pct[s['c'], s['n']] * s['H'] / tempo(s, 9)))
    sys.exit(pior > 10)
