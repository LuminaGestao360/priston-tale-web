"""Confere Contratos.txt e Marcos.txt antes de publicar (ver contratos.md). Nao escreve nada.

  python3 tools/contratos/conferir.py

O servidor corta em silencio um texto comprido demais e nao avisa de um mapa ou monstro que nao existe: o jogador e que
descobriria. Os tamanhos sao os de Contratos.h e Missoes.cpp, em bytes (letra com acento vale dois).
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
S = os.path.join(ROOT, '[project]', 'dist', 'server')
erros = []


def tam(s):
    return len(s.encode())


def campos(linha, n):
    f = [x.strip() for x in linha.split('|')]
    return f + [''] * (n - len(f))


def ler(nome):
    return [l.rstrip('\r\n') for l in open(os.path.join(S, nome), encoding='utf-8')]


def main():
    gs = os.path.join(S, 'GameServer')
    mapas = {re.split(r'\.', f)[0].lower() for f in os.listdir(os.path.join(gs, 'Field'))}
    itens = {f[:-4].lower() for f in os.listdir(os.path.join(gs, 'OpenItem'))}
    monstros = set()
    pasta = os.path.join(gs, 'Monster', 'name')
    ligados = {f.lower(): os.path.join(pasta, f) for f in os.listdir(pasta)}
    for f in os.listdir(os.path.join(gs, 'Monster')):
        if f.lower().endswith('.inf'):
            t = open(os.path.join(gs, 'Monster', f), 'rb').read().decode('cp949', 'replace')
            chave, nome = (re.findall(r'^\*%s[ \t]+"([^"]*)"' % c, t, re.M) for c in ('이름', 'Name'))
            # o nome de verdade vem do arquivo ligado a ficha (o Bargon esta como "Bagon" na ficha)
            liga = re.search(r'^\*연결파일[ \t]+"?name\\([^"\r\n]+)', t, re.M)
            z = ligados.get(liga.group(1).strip().lower()) if liga else None
            if z: nome = re.findall(r'^\*E_NAME[ \t]+"([^"]*)"', open(z, 'rb').read().decode('cp949', 'replace'), re.M) or nome
            monstros |= set(chave) | set(nome)
    npcs, feitos = set(), {}
    for l in ler('Contratos.txt'):
        if l.startswith('npc '):
            f = campos(l[4:], 3)
            npcs.add(f[0])
            if tam(f[1]) > 31 or tam(f[2]) > 189: erros.append('npc %s: nome ou fala comprida' % f[0])
        elif l.startswith('lugar '):
            f = campos(l[6:], 5)
            if f[0] not in npcs: erros.append('lugar %s: o npc vem antes' % f[0])
            if f[1].lower() not in mapas: erros.append('lugar %s: sem mapa %s' % (f[0], f[1]))
        elif l.startswith('fala '):
            f = campos(l[5:], 3)
            alvo, _, escolha = f[1].partition(':')
            if f[0] not in npcs or alvo not in feitos or (escolha and not feitos[alvo][16]): erros.append('fala %s %s: npc, contrato ou escolha errada' % (f[0], f[1]))
            if tam(f[2]) > 189: erros.append('fala %s %s: %d bytes' % (f[0], f[1], tam(f[2])))
        elif l.startswith('contrato '):
            f = campos(l[9:], 17)
            n = f[0]
            for nome, i, m in (('titulo', 7, 39), ('historia', 8, 199), ('premio', 9, 79), ('codigos', 10, 99), ('mapas', 12, 159), ('falas', 15, 599)):
                if tam(f[i]) > m: erros.append('%s: %s com %d bytes, cabem %d' % (n, nome, tam(f[i]), m))
            if n in feitos: erros.append(n + ': repetido')
            if f[1] not in npcs: erros.append('%s: sem npc %s' % (n, f[1]))
            for m in filter(None, f[12].lower().split(',')):
                if m.strip() not in mapas: erros.append('%s: sem mapa %s' % (n, m))
            opcoes = [x.strip() for x in f[16].split('/')] if f[16] else []
            for c in (f[10] + ' ' + (opcoes[2] if len(opcoes) == 3 else '')).split():
                c = c.split(':')[0].lower()
                if c != 'lembrancas' and c not in itens: erros.append('%s: sem item %s' % (n, c))
            if opcoes and (len(opcoes) != 3 or max(map(tam, opcoes[:2])) > 63): erros.append(n + ': escolha com o formato errado')
            antes = f[11].split(':')
            if antes[0] not in ('', '0') and (antes[0] not in feitos or (len(antes) > 1 and not feitos[antes[0]][16])): erros.append('%s: vem depois de %s, que nao veio' % (n, f[11]))
            tipo = f[14].split(' ')[0]
            if tipo not in ('', 'achar', 'pista', 'levar', 'defender', 'duelo'): erros.append('%s: tipo %s' % (n, tipo))
            falas = [x.strip() for x in f[15].split(';') if x.strip()]
            quer = {'': 0, 'achar': int(f[5]), 'pista': int(f[5]) + 1}.get(tipo, 1)
            if len(falas) != quer or any(tam(x) > 199 for x in falas): erros.append('%s: %d falas, sao %d' % (n, len(falas), quer))
            if tipo == 'levar' and f[14].split()[1] not in npcs: erros.append(n + ': entrega a ninguem')
            if tipo in ('achar', 'pista', 'defender', 'duelo') and not f[12]: erros.append(n + ': precisa de um mapa')
            if tipo == 'duelo':
                quem, _, nome = f[14][5:].partition('=')
                if quem.strip() not in monstros or not nome.strip() or tam(nome.strip()) > 31: erros.append('%s: duelo com %s' % (n, quem))
            feitos[n] = f
    marcos = {}
    for l in ler('Marcos.txt'):
        if not l.startswith('marco '): continue
        f = campos(l[6:], 4)
        if f[0] in marcos or not 1 <= int(f[0]) <= 64: erros.append('marco %s: numero' % f[0])
        if f[1].lower() not in mapas or f[1].lower() in marcos.values(): erros.append('marco %s: mapa %s' % (f[0], f[1]))
        if tam(f[2]) > 39 or tam(f[3]) > 169: erros.append('marco %s: comprido' % f[0])
        marcos[f[0]] = f[1].lower()
    for e in erros: print('ERRO', e)
    print('%d contratos, %d marcos, %d erros' % (len(feitos), len(marcos), len(erros)))
    return bool(erros)


if __name__ == '__main__':
    sys.exit(main())
