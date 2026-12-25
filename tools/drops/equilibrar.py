"""Taxa de drop do equipamento do nivel 100 ao 200, a mesma regra para todos os monstros (ver drops.md).

  python3 tools/drops/equilibrar.py '[project]/dist/server/GameServer'            escreve os Monster/*.inf
  python3 tools/drops/equilibrar.py '[project]/dist/server/GameServer' --tabela   so mostra as taxas

Rode sempre por ultimo, depois de tools/fimdejogo, tools/conjuntos, tools/novojogo e tools/masmorras. Pode rodar de novo.
Ele nao escolhe QUAL equipamento cai de cada monstro (isso e dos outros scripts), so a chance:
 - todo peso passa para a escala de 10 milhoes. O jogo divide o peso da linha pelo numero de itens com conta inteira:
   na escala antiga (48 mil) as linhas mais raras viravam zero e o conjunto 200 nao caia;
 - o que nao e equipamento, e o equipamento abaixo do nivel 100, fica com a chance que ja tinha, com uma excecao:
   em monstro comum do nivel 101 para cima ele soma no maximo TETO_VELHO;
 - a sobra vira "nao cai nada".
"""
import collections, glob, os, re, sys

sys.dont_write_bytecode = True

ENC = 'cp949'
MARK = '//TAXAS-DE-DROP'
ESCALA = 10000000
EQUIP = re.compile(r'^(w[acdhmnpstv]|d[abgs]|o[amr])\d{3}$')
SETS = 'abyss vertex lunatic amentia degney titoum ibuki anima'.split()

# nivel do conjunto -> (1 peca a cada N monstros comuns, chance do conjunto por morte de chefe)
TAXA = [(100, 150, .50), (110, 400, .30), (117, 1000, .15), (125, 1500, .12), (135, 2000, .10), (140, 2500, .08),
        (144, 3500, .07), (150, 4500, .06), (160, 6000, .05), (170, 8000, .04), (180, 11000, .03), (190, 16000, .02),
        (200, 26000, .012)]
MASMORRA_COMUM, MASMORRA_CHEFE, ERAGON_200 = 1.6, 4, .09
ACIMA, VELHO = 1 / 3, 1 / 2      # conjunto acima do nivel do monstro; conjunto mais de 12 niveis abaixo dele
TETO_VELHO = .04
PARADOS = ('GorgonTitan', 'SprinTitan')      # nao nascem em mapa nenhum: ficam como estao


def niveis(gs):
    n = {}
    for p in glob.glob(glob.escape(gs) + '/OpenItem/*.txt'):
        t = open(p, 'rb').read().decode(ENC, 'replace')
        m = re.search(r'^\*레벨\s+(\d+)', t, re.M)
        n[os.path.basename(p)[:-4].lower()] = int(m.group(1)) if m else 0
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'fimdejogo'))
    import aplicar_drops as fim
    # as pecas de um conjunto valem o nivel do conjunto, mesmo as que se pode vestir antes
    for s, nivel in zip(SETS, (117, 125, 126, 135, 136, 140, 144, 145)):
        for c in fim.SETS[s].split(): n[c] = nivel
    return n


def soltos(gs):
    """nomes dos monstros que nascem como comuns em algum mapa (fora o castelo)"""
    r = set()
    for p in glob.glob(glob.escape(gs) + '/Field/*.spm'):
        if 'castle' in p.lower(): continue
        r |= set(re.findall(r'^\*출연자[ \t]+"([^"]+)"', open(p, 'rb').read().decode(ENC, 'replace'), re.M))
    return r


def ler(t):
    """[(codigo, peso inteiro que o jogo da a cada item, resto da linha de ouro)]"""
    r = []
    for l in re.findall(r'^\*아이템[ \t]+([^\r\n]*)', t, re.M):
        w = l.split()
        if len(w) < 2: continue
        if w[1] in ('없음', '돈'): r.append((w[1], int(w[0]), w[2:])); continue
        c = [x.lower() for x in w[1:] if re.match(r'^[A-Za-z]{2}\d{3}$', x)]
        r += [(x, int(w[0]) // len(c), None) for x in c]
    return r


def escrever(peso, cs):
    """o jogo le ate 254 letras e 32 itens por linha"""
    return ['*아이템 \t%d\t%s' % (peso * len(cs[i:i + 25]), ' '.join(cs[i:i + 25])) for i in range(0, len(cs), 25)]


def faixa(nivel):
    return [x for x in TAXA if x[0] <= nivel][-1]


def chance(nome, nivel, chefe, base):
    ll = nome.upper().startswith('LL_')
    f = ACIMA if base > nivel and base < 200 else VELHO if nivel - base > 12 else 1
    _, n, c = faixa(base)
    if not chefe: return f / n * (MASMORRA_COMUM if ll else 1)
    if base == 200 and ll: return ERAGON_200
    return f * c * (MASMORRA_CHEFE if ll else 1)


def main():
    gs = sys.argv[1]; so_tabela = '--tabela' in sys.argv
    N = niveis(gs); comuns = soltos(gs); feitos = 0
    for path in sorted(glob.glob(glob.escape(gs) + '/Monster/*.[iI][nN][fF]')):
        nome = os.path.basename(path)[:-4]
        if nome in PARADOS: continue
        t = open(path, 'rb').read().decode(ENC, 'surrogateescape')
        lista = ler(t)
        alto = {c for c, _, _ in lista if EQUIP.match(c) and N.get(c, 0) >= 100}
        m = re.search(r'^\*레벨\s+(\d+)', t, re.M)
        vezes = re.search(r'^\*아이템카운터\s+(\d+)', t, re.M)
        if not alto or not m or not vezes or not int(vezes.group(1)): continue
        nivel, vezes = int(m.group(1)), int(vezes.group(1))
        nomes = set(re.findall(r'^\*(?:이름|Name)[ \t]+"([^"]+)"', t, re.M))
        chefe = re.search(r'^\*보스', t, re.M) is not None or nome.startswith('MS_1') or (vezes >= 3 and not nomes & comuns)
        total = sum(int(x) for x in re.findall(r'^\*아이템[ \t]+(\d+)', t, re.M))
        k = ESCALA // total

        fixo = sum(q for c, q, _ in lista if c != '없음' and c not in alto and not EQUIP.match(c)) * k / ESCALA
        velho = sum(q for c, q, _ in lista if EQUIP.match(c) and c not in alto) * k / ESCALA
        por_taxa = collections.defaultdict(list)
        for c in sorted(alto): por_taxa[faixa(N[c])[0]].append(c)
        # monstro que so tem metade das pecas do conjunto solta metade; dois conjuntos na mesma faixa dividem a chance
        p = {b: chance(nome, nivel, chefe, b) * min(1, len(cs) / 18) / vezes for b, cs in por_taxa.items()}
        cabe = min(1, (.999 - fixo) / sum(p.values()))      # monstro que ja solta outra coisa quase sempre
        novas, usado_alto, resumo = [], 0, []
        for base, cs in sorted(por_taxa.items()):
            peso = max(1, round(p[base] * cabe * ESCALA / len(cs)))
            novas += escrever(peso, cs); usado_alto += peso * len(cs)
            resumo.append('%d: %.4f%%' % (base, 100 * peso * len(cs) * vezes / ESCALA))

        # equipamento abaixo do nivel 100: so na primeira vez (a marca diz que ja foi feito)
        corte = 1
        if velho and MARK not in t:
            if not chefe and nivel > 100 and TETO_VELHO < velho < .5: corte = TETO_VELHO / velho
            corte = max(0, min(corte, (.9995 - fixo - usado_alto / ESCALA) / velho))

        grupos = collections.OrderedDict()   # (peso) -> codigos
        linhas, usado, soma = [], 0, collections.OrderedDict()
        for c, q, resto in lista:
            if c == '없음' or c in alto: continue
            if resto is not None:
                linhas.append('*아이템 \t%d\t돈 %s' % (q * k, ' '.join(resto))); usado += q * k; continue
            soma[c] = soma.get(c, 0) + int(q * k * (corte if EQUIP.match(c) else 1))   # item repetido vira um so
        for c, peso in soma.items(): grupos.setdefault(peso, []).append(c)
        for peso, cs in grupos.items():
            if not peso: continue            # ja nao caia
            linhas += escrever(peso, cs); usado += peso * len(cs)

        linhas += [MARK] + novas; usado += usado_alto
        assert usado < ESCALA, nome
        assert sum(len(x.split()) - 2 for x in linhas) < 198, nome
        linhas.insert(0, '*아이템 \t%d\t없음' % (ESCALA - usado))
        print(nome, nivel, 'CHEFE' if chefe else '', ' '.join(resumo))
        if so_tabela: continue

        corpo = re.sub(r'^(\*아이템[ \t][^\r\n]*|//(CONJUNTOS-150-200|FIM-DE-JOGO|TAXAS-DE-DROP))\r?\n?', '', t, flags=re.M)
        marcas = [x for x in ('//FIM-DE-JOGO', '//CONJUNTOS-150-200') if x in t]
        # as marcas ficam: sao elas que dizem aos outros scripts que o monstro ja foi feito
        corpo = corpo.rstrip() + '\r\n\r\n' + '\r\n'.join(marcas + linhas) + '\r\n'
        novo = corpo.encode(ENC, 'surrogateescape')
        open(path, 'wb').write(novo)
        feitos += 1
    print('monstros:', feitos)


if __name__ == '__main__':
    main()
