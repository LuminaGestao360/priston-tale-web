"""Faz os conjuntos do nivel 150 a 200 cairem dos monstros.

  python3 tools/conjuntos/aplicar_drops.py <pasta GameServer/Monster>

 Aqui se escolhe SO o que cai de cada um: a chance final e do tools/drops/distribuir.py (drops.md), que roda por ultimo.
 - mapas atuais (nivel 143-145): so o conjunto 150, pouco nos comuns e melhor na Samsara;
 - masmorras de Laxe Lore (arquivos LL_*.inf): o conjunto sai do nivel do monstro;
 - mapas de UP do Novo Jogo+ (arquivos NJ_*.inf): idem, com metade da chance das masmorras por morte.
Mesma escala do tools/fimdejogo: comum soma ~48000 (60 = 0,12% por morte), chefe ~1400 (100 = 7%).
O conjunto 200 cai quase so do chefe. Rodar de novo nao repete nada (marcador CONJUNTOS-150-200).
"""
import glob, os, re, sys

ENC = 'cp949'
MARK = '//CONJUNTOS-150-200'
FAMILIAS = 'wa1 wc1 wd1 wh1 wm1 wn1 wp1 ws1 ws2 wt1 wv1 ds1 db1 dg1 oa1 oa2 or1 om1'.split()
LIMITE = 195  # o jogo guarda no maximo 200 itens por monstro


def conjunto(nivel):
    n = (nivel - 150) // 10
    return ' '.join(['da31%d' % (n + 1), 'da41%d' % (n + 1)] + [f + str(74 + n) for f in FAMILIAS])


def plano(nome, nivel, chefe):
    if nome.startswith('NJ_'):
        c = min(nivel // 10 * 10, 190)
        return [(c, 60), (c + 10, 15 if c == 190 else 25)] if chefe else [(c, 25), (c + 10, 1 if c == 190 else 3)]
    if not nome.upper().startswith('LL_'):
        return {'143_Moros': [(150, 6)], '144_Domina': [(150, 8)], '145_Samsara': [(150, 60)]}.get(nome, [])
    if nivel < 158: return [(150, 120), (160, 30)] if chefe else [(150, 60)]
    if nivel < 171: return [(160, 120), (170, 40)] if chefe else [(160, 50), (170, 6)]
    if nivel < 185: return [(170, 80), (180, 100)] if chefe else [(170, 30), (180, 30)]
    return [(190, 100), (200, 40)] if chefe else [(190, 40), (200, 2)]


def itens(t):
    return len(re.findall(r'\b[a-z]{2}\d{3}\b', ' '.join(re.findall(r'^\*아이템[ \t][^\r\n]*', t, re.M)), re.I)) + 4


def main():
    feitos = 0
    for path in sorted(glob.glob(os.path.join(glob.escape(sys.argv[1]), '*.inf'))):
        nome = os.path.basename(path)[:-4]
        if not (nome.upper().startswith(('LL_', 'NJ_')) or nome in ('143_Moros', '144_Domina', '145_Samsara')): continue
        t = open(path, 'rb').read().decode(ENC)
        if MARK in t: continue
        nivel = int(re.search(r'^\*레벨\s+(\d+)', t, re.M).group(1))
        chefe = re.search(r'^\*보스', t, re.M) is not None
        p = plano(nome, nivel, chefe)
        if not p: continue
        # sem espaco: saem primeiro as linhas do comeco da lista, que sao as de equipamento mais fraco
        while itens(t) + 20 * len(p) > LIMITE:
            novo = re.sub(r'^\*아이템[ \t]+\d+[ \t]+[^\r\n]*\b(?:da|wa)[1-4]\d\d\b[^\r\n]*\r?\n', '', t, count=1, flags=re.M | re.I)
            if novo == t: sys.exit('CHEIO: ' + nome)
            t = novo
        linhas = ['*아이템 \t%d\t\t%s' % (peso, conjunto(n)) for n, peso in p]
        # Louver (aging do topo e mix dos conjuntos 190/200): nos mapas de UP, so do chefe
        if chefe and nome.startswith('NJ_'): linhas.append('*아이템 \t25\t\tos119')
        t = t.rstrip() + '\r\n' + '\r\n'.join([MARK] + linhas) + '\r\n'
        open(path, 'wb').write(t.encode(ENC))
        feitos += 1
        print(nome, nivel, p, itens(t))
    print('monstros:', feitos)


if __name__ == '__main__':
    main()
