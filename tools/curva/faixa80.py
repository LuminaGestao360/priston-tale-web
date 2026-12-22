"""Curva do nivel 80 ao 119 (ver curva.md): EXP que cada nivel pede e forca/vida/EXP dos monstros desses mapas.

  python3 tools/curva/faixa80.py             escreve LevelTable.h, a soma em playsub.cpp, os Monster/*.inf e as somas de arquivos.txt
  python3 tools/curva/faixa80.py --tabela    so mostra o resultado por nivel
  python3 tools/curva/faixa80.py --voltar    devolve os numeros antigos (antes80.txt) dos monstros; a tabela volta pelo git

Nao mexe em nome, modelo nem drops. Sempre parte dos numeros de antes80.txt e pode rodar de novo.
"""
import glob, hashlib, os, re, sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import curva
from curva import CAMPOS, MON, ROOT, escreve

AQUI = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(ROOT, '[project]', 'src')
FIELD = os.path.join(os.path.dirname(MON), 'Field')
ANTES = os.path.join(AQUI, 'antes80.txt')
LISTA = os.path.join(ROOT, 'tools', 'conjuntos', 'arquivos.txt')

DE, ATE = 89, 119                   # niveis cuja EXP muda na tabela
EXP_119 = 84000000000               # o 120 pede 89 bilhoes
# mapa: (nivel de quem entra, nivel de quem ja saiu). O monstro vale pelo nivel do mapa, nao pelo numero no nome:
# na Torre ha monstros de nivel 80 com forca de 110, e nos Trilhos ha monstros de nivel 100.
MAPAS = {'dun-5': (80, 83), 'dun-6a': (81, 86), 'greedy': (80, 83), 'iron-1': (82, 87), 'iron-2': (86, 91), 'ice1': (90, 94),
         'ice_2': (91, 95), 'boss': (93, 98), 'lostisland': (96, 101), 'lost_temple': (100, 105), 'dun-7': (101, 105),
         'dun-8': (101, 106), 'dun-9': (103, 109), 'endless_4': (103, 109), 'mine-1': (108, 112), 'slab': (111, 116), 'ancientw': (109, 115)}
# nivel de entrada de cada mapa (field.cpp), so para a tabela da tela; a Mina de Gelo nao tem um escrito
ENTRA = {'dun-5': 75, 'dun-6a': 80, 'greedy': 70, 'iron-1': 80, 'iron-2': 85, 'ice1': 90, 'ice_2': 90, 'boss': 90, 'lostisland': 95,
         'lost_temple': 100, 'dun-7': 100, 'dun-8': 100, 'dun-9': 102, 'endless_4': 102, 'mine-1': 107, 'slab': 110, 'ancientw': 108,
         'seaa': 115}


def k(s):
    return s.encode('cp949')


def abates(lv):
    """Quantos monstros do mesmo nivel o nivel pede. No melhor mapa aberto sao menos, porque ele tem monstros acima do jogador."""
    return 5600 + 6300 * (lv - 80) / 39


def le_tabela():
    t = open(os.path.join(SRC, 'LevelTable.h'), encoding='utf-8-sig', newline='').read()
    return t, [int(m) for m in re.findall(r'(?m)^(\d+),', t)]


def tabela_nova(tab):
    """tab[n-1] = EXP em que o nivel n comeca. Do 89 ao 119 cada nivel pede a mesma porcentagem a mais que o anterior; do 120 em
    diante cada nivel pede o que pedia. A linha 201 (o teto) fica onde estava, para nenhum nivel 200 passar dele."""
    base = tab[88] - tab[87]        # o que o nivel 88 pede (nao muda)
    r = (EXP_119 / base) ** (1 / (ATE - DE + 1))
    novo = tab[:88]
    for lv in range(DE - 1, ATE + 1):
        novo.append(novo[-1] + (round(base * r ** (lv - DE + 1), -4 if lv >= DE else 0) if lv >= DE else base))
    novo = [int(x) for x in novo]
    corte = tab[119] - novo[119]
    novo += [x - corte for x in tab[120:200]] + [tab[200]]
    return novo


def pede(tab, lv):
    return tab[lv] - tab[lv - 1]


def valores(b):
    r = []
    for c in CAMPOS:
        m = re.search(rb'(?m)^\*' + k(c) + rb'[ \t]+([^\r\n/]*?)[ \t]*(?://[^\r\n]*)?\r?$', b)
        r.append(re.sub(r'\s+', ' ', m[1].decode('cp949')).strip() if m else None)
    return r


def monstros():
    """{arquivo: (nivel de referencia, mapas, frequencias)} dos monstros comuns desses mapas."""
    nomes = {}
    for p in glob.glob(os.path.join(glob.escape(MON), '*.inf')):
        b = open(p, 'rb').read()
        m = re.search(rb'(?m)^\*' + k('이름') + rb'[ \t]+"([^"]*)"', b)
        n = re.search(rb'(?m)^\*' + k('레벨') + rb'[ \t]+(\d+)', b)
        if m and n:
            nomes[m[1].strip()] = (os.path.basename(p)[:-4], int(n[1]))
    r = {}
    for p in glob.glob(os.path.join(glob.escape(FIELD), '*.spm')):
        mapa = os.path.basename(p).split('.')[0].lower()
        for m in re.finditer(rb'(?m)^\*' + k('출연자') + rb'[ \t]+"([^"]*)"[ \t]+(\d+)', open(p, 'rb').read()):
            if m[1].strip() in nomes:
                nome, lv = nomes[m[1].strip()]
                r.setdefault(nome, [lv, {}])[1][mapa] = int(m[2])
    return r


def novo_monstro(nome, lv, mapas, antes, tab):
    faixas = [MAPAS[m] for m in mapas if m in MAPAS]
    ref = min(max(lv, min(f[0] for f in faixas)), min(f[1] for f in faixas))
    vida, ab = float(antes[0]), int(antes[3])
    total = vida / (1 - ab / 100)                           # vida contando a absorcao
    alvo = 8000 + (ref - 100) * 450 if ref >= 100 else 8000     # emenda com o nivel 117 de curva.py
    v = list(antes)
    if total > alvo:
        if ref >= 100:
            ab = min(ab, round(24 + .4 * (ref - 100)))
        v[0], v[3] = str(int(round(alvo * (1 - ab / 100), -2))), str(ab)
        if antes[5] is not None:
            v[5] = '0'
        d = ref - 150                                       # ataque e defesa: nunca acima dos de curva.comum
        f = curva.faixa(450 + 3.2 * d)
        for i, c in ((1, 1), (2, 1.08)):
            if antes[i] and sum(map(int, antes[i].split())) > sum(f) * c:
                v[i] = '%d %d' % curva.faixa((450 + 3.2 * d) * c)
        v[4] = str(min(int(antes[4]), 1400 + 10 * d))
    e = ref
    v[6] = str(int(round(pede(tab, e) / abates(e), -2)))
    if ref < 92:
        v[6] = str(max(int(v[6]), int(antes[6])))           # aqui so aumenta
    return ref, v


def carrega_antes():
    r = {}
    if os.path.exists(ANTES):
        for l in open(ANTES, encoding='utf-8'):
            if l.strip() and l[0] != '#':
                n, *v = l.rstrip('\n').split('|')
                r[n] = [None if x == '-' else x for x in v]
    return r


def main():
    texto, atual = le_tabela()
    original = os.path.join(AQUI, 'tabela-antes80.txt')
    if not os.path.exists(original):
        open(original, 'w').write('\n'.join(map(str, atual)) + '\n')
    velha = [int(x) for x in open(original)]
    tab = tabela_nova(velha)
    antes = carrega_antes()
    if '--voltar' in sys.argv:
        for n, v in antes.items():
            escreve(os.path.join(MON, n + '.inf'), [x.replace(' ', '\t') if x else x for x in v])
        somas(antes)
        return print(len(antes), 'monstros de volta')
    todos = monstros()
    # os de curva.py (117 para cima) e os que tambem vivem em mapas de nivel menor ficam como estao
    meus = {n: x for n, x in todos.items() if set(x[1]) & set(MAPAS) and not set(x[1]) - set(MAPAS)
            and n not in curva.CAMINHO and n not in curva.PRAIA}
    for n in sorted(meus):
        if n not in antes:
            antes[n] = valores(open(os.path.join(MON, n + '.inf'), 'rb').read())
    novos = {n: novo_monstro(n, x[0], x[1], antes[n], tab) for n, x in meus.items()}
    if '--tabela' in sys.argv:
        return mostra(tab, velha, todos, antes, novos)
    with open(ANTES, 'w', encoding='utf-8') as o:
        o.write('# Numeros de antes da curva do 80 ao 119 (2026-12-22): vida|ataque|ataque de tecnica|absorcao|defesa|pocoes|EXP. Para --voltar.\n')
        for n in sorted(antes):
            o.write('|'.join([n] + ['-' if v is None else v for v in antes[n]]) + '\n')
    for n, (_, v) in novos.items():
        escreve(os.path.join(MON, n + '.inf'), [x.replace(' ', '\t') if x else x for x in v])
    i = iter(tab)
    texto = re.sub(r'(?m)^\d+,', lambda m: '%d,' % next(i), texto)
    open(os.path.join(SRC, 'LevelTable.h'), 'w', encoding='utf-8-sig', newline='').write(texto)
    p = os.path.join(SRC, 'playsub.cpp')
    b = open(p, 'rb').read()
    b, n = re.subn(rb'(?m)^INT64 LevelTableSum = \d+;', b'INT64 LevelTableSum = %d;' % sum(x * (j + 1) for j, x in enumerate(tab)), b)
    assert n == 1
    open(p, 'wb').write(b)
    somas(novos)
    print(len(novos), 'monstros')


def somas(nomes):
    """O atualizador da VPS so baixa e confere o que esta na lista."""
    linhas = [l.rstrip('\n').split('  ', 1) for l in open(LISTA)]
    d = {f: h for h, f in linhas}
    for n in sorted(nomes):
        f = '[project]/dist/server/GameServer/Monster/%s.inf' % n
        d[f] = hashlib.blake2b(open(os.path.join(ROOT, f), 'rb').read(), digest_size=8).hexdigest()
    with open(LISTA, 'w') as o:
        for f, h in d.items():
            o.write(h + '  ' + f + '\n')


def mostra(tab, velha, todos, antes, novos):
    def media(mapa, novo):
        s = e = t = 0
        for n, (lv, ms) in todos.items():
            if mapa in ms:
                v = novos[n][1] if novo and n in novos else antes.get(n) or valores(open(os.path.join(MON, n + '.inf'), 'rb').read())
                w = ms[mapa]; s += w; e += w * int(v[6]); t += w * float(v[0]) / (1 - int(v[3] or 0) / 100)
        return e / s, t / s
    for lv in range(80, 120):
        abertos = [m for m in ENTRA if ENTRA[m] <= lv <= MAPAS.get(m, (0, 125))[1] + 4]
        linha = '%d' % lv
        for novo, tb in ((0, velha), (1, tab)):
            op = [(media(m, novo), m) for m in abertos]
            (e, t), m = max(op, key=lambda x: x[0][0] / (x[0][1] if lv >= 100 else 1))
            linha += ' | %-10s %6.0f abates, %6.0f de vida' % (m, pede(tb, lv) / e, t)
            if lv >= 100:
                g = t / (curva.golpe(lv) * curva.MIRA)
                linha += ', %3.0f golpes, %5.1f h' % (g, pede(tb, lv) / e * g / 11000)
        print(linha)


if __name__ == '__main__':
    main()
