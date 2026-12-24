#!/usr/bin/env python3
"""Gera, com o dicionario do site (traducao.md):
  [project]/dist/server/Nomes.txt   nomes de itens, monstros e NPCs (servidor)
  [project]/dist/server/Falas.txt   falas dos NPCs (servidor)
  [project]/src/NomesItens.h        nomes de itens que o programa do jogo troca so na hora de mostrar

  python3 tools/nomes/gerar.py <pasta do eternalpriston>            grava os arquivos
  python3 tools/nomes/gerar.py <pasta do eternalpriston> conferir   so confere se esta em dia

O dicionario (scripts/game-data/pt-BR.json) e um so para o site e para o servidor: nome novo entra la.
"""
import json
import os
import re
import sys
import unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SERVER = os.path.join(ROOT, '[project]', 'dist', 'server')
ITENS = os.path.join(ROOT, '[project]', 'src', 'NomesItens.h')
MAX_FALAS = 800     # FL_MAX em SrcServer/Nomes.cpp
LINHA, FALA = 36, 240   # a caixa de fala corta a cada 36 letras; a mensagem tem 256 bytes
KINDS = (('item', 'items'), ('monstro', 'monsters'), ('npc', 'npcs'))
MAX_NOMES = 3000    # NM_MAX em SrcServer/Nomes.cpp
# nomes em portugues que a VPS ja pode ter nos arquivos e que mudaram depois
CORRECOES = {
    'item': {'Anel Sangrento Rosa': 'Anel Bloody Rose', 'Anel Shy do Diabo': 'Anel Devil Shy', 'Roupão Eterno': 'Roupão Eternal'},
    'monstro': {'Rosa Sangrenta': 'Bloody Rose', 'Pike Amaldiçoado': 'Pikeman Amaldiçoado', 'Pike Revivido': 'Pikeman Revivido'},
    'npc': {'Fraude': 'Fraud'},
}
# falas que os arquivos do servidor guardam sem acento
ACENTOS = '''
A Maré levou a memória deles, não o coração. Traga o seu, que eu cuido.
Eles esqueceram os donos, mas não o caminho de casa. Escolha um e dê a ele um nome.
Uma vez por dia eu te dou uma bênção para subir de nível mais rápido.
Cada classe tem a sua Ordem. Faça o juramento e suba de posto.
Dois nomes, uma só memória. Tragam a oferenda e eu celebro a união.
O Espelho do mês desta Ordem fica aqui.
O vento me avisou de você antes dos seus passos.
Respire. O corpo lembra o que a cabeça perdeu.
Você olhou para mim. A maioria só olha para a sombra.
De pé, soldado. Aqui ninguém se ajoelha para a névoa.
Aperte a minha mão com força. Quero saber quem chegou.
Diga o seu nome devagar. Nomes são a magia mais antiga.
Escute. Ainda gira, lá embaixo. Enquanto girar, há conserto.
Fique onde a ponta da lança alcança. Dali para trás é casa.
Sente-se um pouco. Eu guardo o que você não consegue carregar.
Os antigos falaram de você a noite toda. Nem me deixaram dormir.
Cada cristal guarda uma cor que a névoa tentou levar.
Você também ouve? A terra canta quando a gente para de correr.
Volte amanhã. Se me achar, claro.
Shhh! Se a guarda souber que tem veio aqui embaixo, acabou meu negócio.
Minério bom não se compra na cidade. Se compra de quem tem a mão suja.
Na Prisão Antiga 3 tem coisa escrita na parede. Eu li. Não gostei.
Amanhã já estou em outro lugar. Pedra parada cria musgo.
Dizem na cidade que eu morri. Deixe que digam: ninguém cobra imposto de morto.
Receita de armadura boa não fica em vitrine.
Gorden só queria ouvir uma palavra. Ninguém teve coragem de dizer.
Leve a receita ao mestre da mistura. E não diga quem vendeu.
Sheltom mágico, sem pergunta e sem recibo.
O velho do saco já levou metade do meu estoque. Se o vir, bata por mim.
O Lago da Ganância devolve o que se pede com jeito. Dinheiro ele já tem.
Chegou até aqui? Então você precisa mesmo do que eu vendo: o caminho de volta.
A luz acaba, a corda acaba. A teimosia não.
De noite certas palavras pesam mais. Experimente nas ruínas.
Ela ainda espera, no fim da praia. Só quer saber que não foi esquecida.
'''.strip().split('\n')
HEAD = '''// Nomes que o jogador ve, em portugues (SrcServer/Nomes.cpp, traducao.md). UTF-8. O servidor le ao ligar.
// Nao edite: gerado por tools/nomes/gerar.py com o dicionario do site (scripts/game-data/pt-BR.json).
// tipo|nome nos arquivos do servidor|nome na tela (ate 31 letras)
'''
FALAS_HEAD = '''// Falas dos NPCs em portugues (SrcServer/Nomes.cpp, traducao.md). UTF-8. O servidor le ao ligar.
// Nao edite: gerado por tools/nomes/gerar.py com o dicionario do site (scripts/game-data/pt-BR.json).
// fala nos arquivos do servidor, sem os espacos|fala na tela (os espacos fazem a linha virar no fim de uma palavra)
'''
ITENS_HEAD = '''// NomesItens.h - nomes de itens em portugues (NomesItens.cpp, traducao.md). Em ordem, para a busca.
// Nao edite: gerado por tools/nomes/gerar.py com o dicionario do site (scripts/game-data/pt-BR.json).
'''


def quebra(text):
    """Completa cada linha com espacos, como o wrapChat de scripts/game-data/names.mjs do site."""
    if len(text) <= LINHA:
        return text
    rows, row = [], ''
    for word in text.split():
        if row and len(row) + 1 + len(word) > LINHA:
            rows.append(row.ljust(LINHA))
            row = ''
        while len(word) > LINHA:
            rows.append(word[:LINHA])
            word = word[LINHA:]
        row = row + ' ' + word if row else word
    return ''.join(rows) + row


def sem_acento(text):
    return unicodedata.normalize('NFD', text).encode('ascii', 'ignore').decode('ascii')


def falas(chats):
    lines = {}
    for source, target in list(chats.items()) + [(sem_acento(text), text) for text in ACENTOS]:
        key, text = re.sub(r'\s', '', source), quebra(target)
        if not key or key.startswith('/') or '|' in key + text or '"' in text or len(text.encode('cp1252')) > FALA:
            sys.exit('fala que nao pode ir para a lista: "%s"' % target)
        if lines.setdefault(key, text) != text:
            sys.exit('duas traducoes para a fala "%s"' % source)
    if len(lines) > MAX_FALAS:
        sys.exit('falas demais: %d' % len(lines))
    return FALAS_HEAD + ''.join('%s|%s\n' % item for item in sorted(lines.items()))


def literal(text):
    return '"%s"' % ''.join('\\%03o' % b if b > 126 or b in b'"\\' else chr(b) for b in text.encode('cp1252'))


def itens(names):
    rows = sorted(names.items(), key=lambda item: item[0].encode('cp1252'))
    return ITENS_HEAD + ''.join('{ %s , %s },\n' % (literal(a), literal(b)) for a, b in rows)


def main():
    with open(os.path.join(sys.argv[1], 'scripts', 'game-data', 'pt-BR.json'), encoding='utf-8') as f:
        dictionary = json.load(f)
    lines, tables = [], {}
    for kind, table in KINDS:
        names = {}
        for source, target in list(dictionary[table].items()) + list(CORRECOES[kind].items()):
            source, target = source.strip(), target.strip()
            if source == target:
                continue
            if names.setdefault(source, target) != target:
                sys.exit('dois nomes para "%s": "%s" e "%s"' % (source, names[source], target))
            for name in (source, target):
                if '|' in name or not name:
                    sys.exit('nome que nao pode ir para a lista: "%s"' % name)
            if len(target.encode('cp1252')) > 31 or len(source.encode('cp1252')) > 39:
                sys.exit('nome comprido demais: "%s" -> "%s"' % (source, target))
        tables[kind] = names
        lines += ['%s|%s|%s' % (kind, a, b) for a, b in sorted(names.items())]
    if len(lines) > MAX_NOMES:
        sys.exit('nomes demais: %d' % len(lines))
    files = {
        os.path.join(SERVER, 'Nomes.txt'): HEAD + '\n'.join(lines) + '\n',
        os.path.join(SERVER, 'Falas.txt'): falas(dictionary['chats']),
        ITENS: itens(tables['item']),
    }
    for path, text in files.items():
        name = os.path.basename(path)
        if sys.argv[2:] == ['conferir']:
            with open(path, encoding='utf-8') as f:
                if f.read() != text:
                    sys.exit('%s esta atrasado: rode tools/nomes/gerar.py' % name)
            print('%s em dia' % name)
            continue
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        print('%d linhas em %s' % (text.count('\n'), name))


if __name__ == '__main__':
    main()
