"""Forca, vida, defesa e EXP dos monstros do nivel 139 ao 200 (ver curva.md).

  python3 tools/curva/curva.py             escreve os Monster/*.inf (LL_, NJ_ e a Praia do Esquecimento)
  python3 tools/curva/curva.py --tabela    so mostra os numeros de cada nivel

So troca as linhas de combate e a EXP: nome, modelo e drops ficam como estao. Pode rodar de novo.
Os geradores das masmorras e do Novo Jogo+ usam as mesmas contas (comum e chefe).
"""
import glob, os, re, sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MON = os.path.join(ROOT, '[project]', 'dist', 'server', 'GameServer', 'Monster')
# os da Praia do Esquecimento (Oblivion) e o Deius, com a EXP que tinham antes da curva
PRAIA = {'139_Bydream': 7668986, '139_Perma': 7668986, '140_Gem': 8129125, '140_Mel': 8129125, '141_Verdom': 8616872,
         '142_Materum': 9133885, '143_Moros': 9681918, '144_Domina': 10262833}
PRAIA_CHEFE = {'140_Deius': 40000000, '145_Samsara': 32000000}      # a EXP deles ja e a final

GOLPES_MAPA, GOLPES_MASMORRA = 10, 13       # golpes de um personagem com o conjunto do nivel em +10
GOLPES_CHEFE_MAPA, GOLPES_CHEFE_MASMORRA = 100, 180
MIRA = .85                                  # acerto desse personagem contra a defesa abaixo


def golpe(lv):
    """Dano medio de um golpe de habilidade (arqueira, cavaleiro, lutador; conjunto do nivel em +10), antes da absorcao."""
    return 4056 + 67 * (lv - 150)


def exp(base, lv):
    """A EXP sobe 2,5 vezes no nivel 140 e 2 vezes no 200: cada nivel demora um pouco mais que o anterior."""
    return int(base * (2.5 - .5 * max(0, lv - 140) / 60))


def faixa(x):
    return round(x * .95), round(x * 1.05)


def comum(lv, masmorra):
    d = lv - 150
    forca = 520 + 4 * d if masmorra else 450 + 3.2 * d
    ab = round(44 + .4 * d)
    vida = (GOLPES_MASMORRA if masmorra else GOLPES_MAPA) * golpe(lv) * MIRA * (100 - ab) / 100
    return dict(vida=min(30000, round(vida, -2)), at=faixa(forca), sk=faixa(forca * 1.08), ab=ab, df=1400 + 10 * d, pocoes=0,
                exp=exp((3200000 if masmorra else 2560000) * 1.06 ** (lv - 124), lv))


def chefe(lv, masmorra):
    """Cada pocao do monstro devolve metade da vida."""
    d = lv - 150
    forca, pocoes = (750 + 6 * d, 3) if masmorra else (620 + 5 * d, 1)
    golpes = GOLPES_CHEFE_MASMORRA if masmorra else GOLPES_CHEFE_MAPA
    passa = 30000 * (1 + pocoes / 2) / (golpes * golpe(lv) * MIRA)
    return dict(vida=30000, at=faixa(forca), sk=faixa(forca * 1.1), ab=round(100 - 100 * passa), df=1500 + 10 * d, pocoes=pocoes,
                exp=exp((15860845 if masmorra else 12700000) * 1.06 ** (lv - 145), lv))


def aplicar(path, c):
    b = open(path, 'rb').read()
    for k, v in (('생명력', int(c['vida'])), ('공격력', '%d\t%d' % c['at']), ('기술공격력', '%d\t%d' % c['sk']), ('흡수율', c['ab']),
                 ('방어력', c['df']), ('물약보유수', c['pocoes']), ('경험치', c['exp'])):
        b, n = re.subn(rb'(?m)^(\*' + k.encode('cp949') + rb'[ \t]+)[^\r\n]*?([ \t]*(?://[^\r\n]*)?\r?)$',
                       lambda m: m[1] + str(v).encode() + m[2], b)
        if n != 1:
            raise SystemExit('%s: %s aparece %d vezes' % (path, k, n))
    open(path, 'wb').write(b)


def main():
    if '--tabela' in sys.argv:
        for lv in range(140, 201, 10):
            for nome, f in (('comum', comum), ('chefe', chefe)):
                for m in (False, True):
                    print(lv, nome, 'masmorra' if m else 'mapa', f(lv, m))
        return
    n = 0
    for p in sorted(glob.glob(os.path.join(glob.escape(MON), '*.inf'))):
        nome = os.path.basename(p)[:-4]
        if nome[:3] in ('LL_', 'NJ_'):
            lv, b = int(nome.split('_')[1]), open(p, 'rb').read()
            c = (chefe if re.search(rb'(?m)^\*' + '보스'.encode('cp949'), b) else comum)(lv, nome[:3] == 'LL_')
        elif nome in PRAIA:
            lv = int(nome[:3])
            c = dict(comum(lv, False), exp=exp(PRAIA[nome], lv))
        elif nome in PRAIA_CHEFE:
            c = dict(chefe(int(nome[:3]), True), exp=PRAIA_CHEFE[nome])
        else:
            continue
        aplicar(p, c)
        n += 1
    print(n, 'monstros')


if __name__ == '__main__':
    main()
