"""Equipamento do nivel 80 nos mapas do 80 ao 104 (ver drops.md).

  python3 tools/drops/faixa80.py '[project]/dist/server/GameServer'            escreve os Monster/*.inf
  python3 tools/drops/faixa80.py '[project]/dist/server/GameServer' --tabela   so mostra

O jogo tem cinco conjuntos que se vestem no nivel 80 (codigos 116 a 120, do Chaos ao Fury), cada um mais forte que o
anterior, e os mapas do 80 ao 104 quase nao soltavam nenhum: eram 24 horas sem trocar de peca. Cada mapa solta o seu, e quanto
mais forte, mais raro. Pode rodar de novo: as linhas entre as marcas sao trocadas.
O que ja caia desses monstros continua com a mesma chance.
"""
import glob, os, re, sys

sys.dont_write_bytecode = True
ENC = 'cp949'
MARCA, FIM, ESCALA = '//EQUIPAMENTO-80', '//FIM-EQUIPAMENTO-80', '//PESOS-VEZES-MIL'
# mapa: (conjunto, 1 peca a cada N mortes de monstro comum)
MAPAS = {'Dun-6a': (116, 150), 'iron-1': (117, 150), 'iron-2': (118, 200), 'ice1': (119, 300), 'ice_2': (120, 450)}
TIPOS = 'wa wc wh wm wn wp ws wt wv wd da ds db dg'.split()
RE_ITEM = re.compile(r'^\*아이템[ \t]+(\d+)([ \t]+)([^\r\n]*)', re.M)


def ler(p):
    return open(p, 'rb').read().decode(ENC, 'surrogateescape')


def main():
    gs = sys.argv[1]; E = glob.escape(gs)
    itens = {f[:-4].lower() for f in os.listdir(gs + '/OpenItem')}
    fichas = {}
    for f in sorted(os.listdir(gs + '/Monster')):
        if f.lower().endswith('.inf'):
            t = ler(gs + '/Monster/' + f)
            m = re.search(r'^\*이름\s+"([^"]*)"', t, re.M)
            if m: fichas[m.group(1).strip()] = f
    onde = {}
    for mapa, regra in MAPAS.items():
        spm = next(p for p in glob.glob(E + '/Field/*.spm') if os.path.basename(p).lower().startswith(mapa.lower() + '.'))
        for nome, peso in re.findall(r'^\*출연자[ \t]+"([^"]+)"[ \t]+(\d+)', ler(spm), re.M):
            f = fichas.get(nome.strip())
            # um monstro que vive em dois mapas fica com o conjunto do primeiro, o mais fraco
            if f and int(peso): onde.setdefault(f, regra)
    for f, (conj, cada) in sorted(onde.items(), key=lambda x: x[1]):
        p = gs + '/Monster/' + f; t = ler(p); antes = t
        nl = '\r\n' if '\r\n' in t else '\n'
        t = re.sub(re.escape(MARCA) + r'.*?' + re.escape(FIM) + r'[ \t]*(\r?\n|$)', '', t, flags=re.S)
        if ESCALA not in t and sum(int(w) for w, _, _ in RE_ITEM.findall(t)) < 100000:
            # pesos vezes mil, para caber "1 em 450". O que o jogo arredondava para baixo continua a nao cair
            resto = 0

            def mil(m):
                nonlocal resto
                w = int(m.group(1)); cod = m.group(3).split('//')[0].split()
                n = 1 if cod[0] in ('없음', '돈') else sum(c.lower() in itens for c in cod)
                resto += w % n if n else w
                return '*아이템\t%d%s%s' % ((w - w % n if n else 0) * 1000, m.group(2), m.group(3))
            t = RE_ITEM.sub(mil, t)
            if not t.endswith('\n'): t += nl
            t += ESCALA + nl + ('*아이템\t%d\t없음' % (resto * 1000) + nl if resto else '')
        if not t.endswith('\n'): t += nl
        soma = sum(int(w) for w, _, _ in RE_ITEM.findall(t))
        cod = [c + str(conj) for c in TIPOS if c + str(conj) in itens]
        peso = round(soma / cada / len(cod)) * len(cod)
        t += MARCA + nl + '*아이템\t' + str(peso) + '\t' + ' '.join(cod) + nl + FIM + nl
        vagas = sum(len(r.split('//')[0].split()) if r.split()[0] != '돈' else 1 for _, _, r in RE_ITEM.findall(t))
        if vagas > 200: print('%-34s fica como esta: o jogo le ate 200 itens' % f); continue
        print('%-34s conjunto %d, %d itens, 1 a cada %.0f' % (f, conj, len(cod), (soma + peso) / peso))
        if '--tabela' not in sys.argv and t != antes: open(p, 'wb').write(t.encode(ENC, 'surrogateescape'))


main()
