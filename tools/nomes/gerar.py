#!/usr/bin/env python3
"""Gera [project]/dist/server/Nomes.txt (traducao.md) com o dicionario do site.

  python3 tools/nomes/gerar.py <pasta do eternalpriston>            grava o arquivo
  python3 tools/nomes/gerar.py <pasta do eternalpriston> conferir   so confere se esta em dia

O dicionario (scripts/game-data/pt-BR.json) e um so para o site e para o servidor: nome novo entra la.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, '[project]', 'dist', 'server', 'Nomes.txt')
KINDS = (('item', 'items'), ('monstro', 'monsters'), ('npc', 'npcs'))
MAX_NOMES = 3000    # NM_MAX em SrcServer/Nomes.cpp
# nomes em portugues que a VPS ja pode ter nos arquivos e que mudaram depois
CORRECOES = {
    'item': {'Anel Sangrento Rosa': 'Anel Bloody Rose', 'Anel Shy do Diabo': 'Anel Devil Shy', 'Roupão Eterno': 'Roupão Eternal'},
    'monstro': {'Rosa Sangrenta': 'Bloody Rose', 'Pike Amaldiçoado': 'Pikeman Amaldiçoado', 'Pike Revivido': 'Pikeman Revivido'},
    'npc': {'Fraude': 'Fraud'},
}
HEAD = '''// Nomes que o jogador ve, em portugues (SrcServer/Nomes.cpp, traducao.md). UTF-8. O servidor le ao ligar.
// Nao edite: gerado por tools/nomes/gerar.py com o dicionario do site (scripts/game-data/pt-BR.json).
// tipo|nome nos arquivos do servidor|nome na tela (ate 31 letras)
'''


def main():
    with open(os.path.join(sys.argv[1], 'scripts', 'game-data', 'pt-BR.json'), encoding='utf-8') as f:
        dictionary = json.load(f)
    lines = []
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
        lines += ['%s|%s|%s' % (kind, a, b) for a, b in sorted(names.items())]
    if len(lines) > MAX_NOMES:
        sys.exit('nomes demais: %d' % len(lines))
    text = HEAD + '\n'.join(lines) + '\n'
    if sys.argv[2:] == ['conferir']:
        with open(OUT, encoding='utf-8') as f:
            if f.read() != text:
                sys.exit('Nomes.txt esta atrasado: rode tools/nomes/gerar.py')
        print('Nomes.txt em dia')
        return
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    print('%d nomes em %s' % (len(lines), OUT))


if __name__ == '__main__':
    main()
