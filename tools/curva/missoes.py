"""Quanto a aventura (missoes do dia, masmorras, cacada e contratos) pesa no up, com os arquivos deste repositorio.

  python3 tools/curva/missoes.py [horas por dia, normal 2] [outro Aventura.txt]

Primeiro mostra quantos minutos de caca valem 8% (um contrato) e o dia de missoes em cada nivel. Depois joga, dia por dia, com quem
so caca e com quem faz as missoes e caca no tempo que sobra. O tempo de cada missao e suposicao (MINUTOS), nao medida em jogo.
Selos, cartas e marcos nao entram na conta: na pratica vem um pouco mais. Sem pocao, bencao nem grupo; com o evento do beta (150%).
"""
import os, re, sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ritmo
import faixa80 as f8

MINUTOS = {'dia': 15, 'masmorra': 10, 'cacada': 10, 'achar': 3, 'levar': 3, 'duelo': 5, 'chefe': 4}
TAB = f8.le_tabela()[1]
BASE = ritmo.base()


def linhas(nome):
    return open(os.path.join(ritmo.SERVIDOR, nome), encoding='utf-8').read()


def aventura(texto):
    def n(chave):
        return [int(x) for x in re.search(r'(?m)^%s ([\d ]+)' % chave, texto)[1].split()]
    return {'dia': n('dia')[0], 'masmorra': n('masmorra')[0], 'cacada': n('cacada')[0], 'selo': n('selo'), 'topo': n('topo'),
            'peso': [(int(a), int(b)) for a, b in re.findall(r'(?m)^peso (\d+) (\d+)', texto)]}


def parte(av, pc, lv):
    """ShareOf (Aventura.cpp): a parte do nivel, 1 = um nivel inteiro."""
    p, vale, fica = av['peso'], 100, 100
    if p:
        vale = p[0][1] if lv <= p[0][0] else p[-1][1]
        for (a, x), (b, y) in zip(p, p[1:]):
            if a < lv <= b:
                vale = x + int((y - x) * (lv - a) / (b - a))
    de, ate, resto = av['topo']
    if lv > de:
        fica = 100 - (100 - resto) * (min(lv, ate) - de) // (ate - de)
    return min(pc * vale // 100 * fica, 20000) / 10000


def contratos():
    r = []
    for l in re.findall(r'(?m)^contrato (.+)$', linhas('Contratos.txt')):
        f = [x.strip() for x in l.split('|')] + [''] * 6
        if not f[13].isdigit():
            continue
        r.append({'id': f[0], 'nivel': int(f[2]), 'topo': int(f[3].split('-')[1]), 'chefe': f[4] == '1', 'meta': int(f[5]),
                  'repete': int(f[6]), 'depois': f[11].split(':')[0] or '0', 'exp': int(f[13]), 'tipo': f[14].split()})
    return r


def tarefa(c, por_hora):
    """(minutos, monstros mortos) de um contrato."""
    tipo = c['tipo'][0] if c['tipo'] else ''
    if tipo == 'pista':
        n = c['meta'] * 100 / int(c['tipo'][1])
        return n / por_hora * 60 + 3, n
    if tipo == 'defender':
        return c['meta'] / 60 + 3, 10
    if tipo in ('achar', 'levar', 'duelo'):
        return MINUTOS[tipo] * (c['meta'] if tipo == 'achar' else 1), 0
    return (c['meta'] * MINUTOS['chefe'], 0) if c['chefe'] else (c['meta'] / por_hora * 60, c['meta'])


class Jogador:
    def __init__(self, texto, missoes):
        self.ritmo = int(re.search(r'(?m)^normal (\d+)', texto)[1]), [(int(a), int(b)) for a, b in re.findall(r'(?m)^comeco (\d+) (\d+)', texto)]
        self.av, self.missoes = aventura(texto), missoes
        self.lv, self.enche, self.hora, self.dia, self.feitos, self.marcas = 1, 0.0, 0.0, 0, {}, {}
        self.de_missao = {}

    def ganha(self, exp, missao=False):
        while exp > 0 and self.lv < 200:
            falta = f8.pede(TAB, self.lv) * (1 - self.enche)
            usa = min(exp, falta)
            if missao:
                self.de_missao[self.lv // 20] = self.de_missao.get(self.lv // 20, 0) + usa / f8.pede(TAB, self.lv)
            exp -= usa
            self.enche += usa / f8.pede(TAB, self.lv)
            if usa == falta:
                self.lv, self.enche = self.lv + 1, 0.0
                self.marcas[self.lv] = self.hora, self.dia

    def mata(self, monstros, minutos):
        self.hora += minutos / 60
        self.ganha(monstros * f8.pede(TAB, self.lv) / BASE[self.lv][0] * ritmo.vezes(self.ritmo, self.lv) * ritmo.BETA)

    def premio(self, pc, topo=0):
        lv = min(self.lv, topo or 200, 199)
        self.ganha(parte(self.av, pc, lv) * f8.pede(TAB, lv), True)

    def joga_dia(self, horas):
        fim, k = self.hora + horas, {}
        def tempo():
            return self.hora < fim and self.lv < 200
        if self.missoes:
            if tempo() and self.lv >= 10:		# as missoes do dia sao, na maior parte, cacar no mapa do dia
                self.mata(BASE[self.lv][1] * MINUTOS['dia'] / 60, MINUTOS['dia']); self.premio(self.av['dia'])
            for _ in range(3):
                if tempo() and self.lv >= 20:
                    self.hora += MINUTOS['masmorra'] / 60; self.premio(self.av['masmorra'])
            if tempo() and self.lv >= 10:
                self.hora += MINUTOS['cacada'] / 60; self.premio(self.av['cacada'])
        while tempo():
            c = next((c for c in CONTRATOS if self.missoes and c['nivel'] <= self.lv <= c['topo'] + 5 and (c['depois'] == '0' or c['depois'] in self.feitos)
                      and (c['id'] not in self.feitos or c['repete'] and self.feitos[c['id']] + c['repete'] <= self.dia)), None)
            if c:
                minutos, monstros = tarefa(c, BASE[self.lv][1])
                self.feitos[c['id']] = self.dia
                self.mata(monstros, minutos)
                self.premio(c['exp'], c['topo'])
            else:
                self.mata(BASE[self.lv][1] / 12, 5)
        self.dia += 1


CONTRATOS = contratos()


def main():
    horas = float(sys.argv[1]) if len(sys.argv) > 1 else 2
    textos = [linhas('Aventura.txt')] + [open(p, encoding='utf-8').read() for p in sys.argv[2:3]]
    print('nivel | minutos de caca deste nivel | um contrato de 8%: parte do nivel, minutos de caca | o dia (missoes, 3 masmorras, cacada, Owen)')
    for lv in (10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190, 199):
        linha = '%3d' % lv
        for t in textos:
            j, av = Jogador(t, 0), aventura(t)
            m = BASE[lv][0] / ritmo.vezes(j.ritmo, lv) / BASE[lv][1] * 60 / ritmo.BETA
            um = parte(av, 8, lv)
            dia = parte(av, av['dia'], lv) + 3 * parte(av, av['masmorra'], lv) + parte(av, av['cacada'], lv) + parte(av, 5, lv)
            linha += ' | %5.1f | %3.0f%% %4.0f | %3.0f%% %4.0f' % (m, um * 100, um * m, dia * 100, dia * m)
        print(linha)
    for t in textos:
        jogadores = [Jogador(t, 0), Jogador(t, 1)]
        for j in jogadores:
            while j.lv < 200:
                j.joga_dia(horas)
        print('\nate o nivel | so cacando: horas, dias | com missoes: horas, dias | parte dos 20 niveis que veio de missao (%g h por dia)' % horas)
        for lv in range(20, 201, 20):
            a, b = (j.marcas[lv] for j in jogadores)
            print('%3d | %5.1f %4d | %5.1f %4d | %3.0f%%' % (lv, a[0], a[1] + 1, b[0], b[1] + 1, jogadores[1].de_missao.get(lv // 20 - 1, 0) / (19 if lv == 20 else 20) * 100))


if __name__ == '__main__':
    main()
