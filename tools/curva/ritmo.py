"""Quanto tempo leva cada nivel, sozinho, com o Aventura.txt deste repositorio (ver aventura.md).

  python3 tools/curva/ritmo.py [outro Aventura.txt]     com um segundo arquivo, mostra os dois lado a lado

Monstros: tabela de EXP, monstros e mapas do jogo, sempre no melhor mapa aberto para o nivel. Horas: suposicao de 500 a 1.000
monstros por hora ate o 100 e 11 mil golpes por hora dali em diante (curva.md). Nao e medida em jogo.
"""
import os, re, sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import curva
import faixa80 as f8

SERVIDOR = os.path.join(f8.ROOT, '[project]', 'dist', 'server')
# nivel de entrada dos mapas (field.cpp); os outros abrem no nivel do monstro mais fraco
ENTRA = dict(f8.ENTRA, **{'de-3': 55, 'de-4': 55, 'dun-1': 40, 'dun-2': 50, 'dun-3': 60, 'dun-4': 70, 'tcave': 55, 'mcave': 55, 'dcave': 65})
BETA = 1.5


def num(x):
    m = re.match(r'[\d.]+', x or '')
    return float(m[0]) if m else 0


def distancia(d):
    """srGetTotalExp (OnSever.cpp): monstro longe do nivel do jogador rende menos."""
    d = abs(d)
    return 1 if d <= 10 else .85 if d <= 20 else .7 if d <= 30 else .55


def mapas():
    """{mapa: [(frequencia, nivel, EXP, vida contando a absorcao)]} dos mapas da Jornada."""
    jornada = open(os.path.join(SERVIDOR, 'Jornada.txt'), encoding='utf-8').read()
    chaves = {m[1].lower() for m in re.finditer(r'(?m)^mapa ([^ ,|]+)', jornada)}
    r = {}
    for nome, (lv, onde) in f8.monstros().items():
        v = f8.valores(open(os.path.join(f8.MON, nome + '.inf'), 'rb').read())
        for m, peso in onde.items():
            if m in chaves:
                r.setdefault(m, []).append((peso, lv, num(v[6]), num(v[0]) / (1 - num(v[3]) / 100)))
    return r


def base():
    """{nivel: (monstros sem nenhum extra, monstros por hora)}"""
    tab, todos, r = f8.le_tabela()[1], mapas(), {}
    for lv in range(1, 200):
        op = []
        for m, l in todos.items():
            if ENTRA.get(m, min(x[1] for x in l)) > max(lv, 4):
                continue
            s = sum(x[0] for x in l)
            exp = sum(p * e * distancia(n - lv) for p, n, e, _ in l) / s
            golpes = max(10, sum(p * v for p, _, _, v in l) / s / (curva.golpe(lv) * curva.MIRA)) if lv >= 100 else 1
            op.append((exp / golpes, exp, golpes))
        _, exp, golpes = max(op)
        r[lv] = f8.pede(tab, lv) / exp, 11000 / golpes if lv >= 100 else 500 + 5 * lv
    return r


def le(path):
    t = open(path, encoding='utf-8').read()
    return int(re.search(r'(?m)^normal (\d+)', t)[1]), [(int(a), int(b)) for a, b in re.findall(r'(?m)^comeco (\d+) (\d+)', t)]


def vezes(ritmo, lv):
    """A mesma conta de Aventura_StartExp (Aventura.cpp)."""
    normal, pontos = ritmo
    extra = pontos[0][1] if pontos and lv <= pontos[0][0] else 0
    for (a, x), (b, y) in zip(pontos, pontos[1:]):
        if a < lv <= b:
            extra = x + int((y - x) * (lv - a) / (b - a))
    return normal / 100 * (100 + extra) / 100


def main():
    ritmos = [le(p) for p in [os.path.join(SERVIDOR, 'Aventura.txt')] + sys.argv[1:2]]
    tudo, soma = base(), [[0, 0] for _ in ritmos]
    print('ate o nivel | vezes, monstros, horas, horas com o beta | horas deste nivel')
    for lv in range(1, 200):
        k, por_hora = tudo[lv]
        linha = '%3d' % (lv + 1)
        for s, r in zip(soma, ritmos):
            n = k / vezes(r, lv)
            s[0] += n
            s[1] += n / por_hora
            linha += ' | %5.2f %7.0f %6.1f %6.1f | %4.2f' % (vezes(r, lv), s[0], s[1], s[1] / BETA, n / por_hora)
        if (lv + 1) % 10 == 0:
            print(linha)


if __name__ == '__main__':
    main()
