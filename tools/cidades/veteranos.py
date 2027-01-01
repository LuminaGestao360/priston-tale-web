#!/usr/bin/env python3
r"""Veteranos lendarios de Ricarten (npc-cidades.md): modelos de NPC feitos com o corpo dos jogadores.

  python3 -I tools/cidades/veteranos.py

Escreve data/char/npc/<veterano> e [project]/dist/server/char/npc/<veterano>:
  <veterano>.inx   corpo: a armadura do jogador (char\tmABCD), a cabeca e so um movimento, parado
  cabeca.inx       a cabeca do jogador, com o mesmo esqueleto do corpo (sem isso o jogo nao a desenha)
  <veterano>.smb   o esqueleto da classe so com a pose parada de quem segura aquela arma

O esqueleto completo da classe tem de 14 a 34 MB; assim o celular baixa uns 300 KB. A arma, o brilho e as asas
nao ficam aqui: quem poe e o programa do jogador ([project]/src/Veteranos.cpp), pelo nome do modelo.
"""
import os, shutil, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, ROOT + '/tools/conjuntos')
import numpy as np
from chave_inx import chaves, soma

# nome: esqueleto, parte (as "동작모음" do MnBip.in, em ordem), parado (de, ate), corpo, cabeca
VETERANOS = {
    'veterano-cavaleiro': ('m1', 3, (130, 160), 'ma042', 'Mmh-A03d'),       # 160 Rubrion, espada de duas maos
    'veterana-assassina': ('m6', 3, (618, 658), 'e043', 'tfh-e02d'),        # 170 Azuron, adagas
    'veterano-mago':      ('m3', 3, (160, 190), 'md039', 'Mmh-D03d'),       # 190 Nocturne, cajado
    'veterano-lanceiro':  ('m4', 3, (173, 203), 'c041', 'Tmh-c03d'),        # 150 Solaris, foice
    'veterana-atalanta':  ('m2', 3, (216, 246), 'mb044', 'Mfh-B03d'),       # 180 Violeth, dardo
    'veterano-lutador':   ('m1', 3, (130, 160), 'a040', 'Tmh-A03d'),        # 200 Eternal, machado
}
ROT = np.dtype([('f', '<i4'), ('q', '<f4', 4)]); POS = np.dtype([('f', '<i4'), ('p', '<f4', 3)])
STAND, EXT = 0x40, 10
CHAR = ROOT + '/data/char/tmABCD/'


def esqueleto(d, parte, parado):
    """So os quadros parado (de, ate) da parte; o primeiro passa a ser o quadro 0."""
    assert d[:23] == b'SMD Model data Ver 0.62'
    n, base = struct.unpack_from('<i', d, 24)[0], struct.unpack_from('<i', d, 44 + 16 * parte)[0]
    de, ate = base + parado[0] * 160, base + parado[1] * 160
    fim = ate - de + 160

    def trecho(dados, ob, tab, campo):
        ini, _, num, cnt = struct.unpack_from('<4i', ob, tab + 16 * parte)
        if cnt <= 0:                                    # osso sem movimento nesta parte: o jogo usa a pose fixa dele
            return dados[:0], slice(0, 0)
        f = dados['f'][num:num + cnt]
        a = max(int(np.searchsorted(f, de, 'right')) - 1, 0); b = min(int(np.searchsorted(f, ate, 'left')), cnt - 1)
        k = slice(num + a, num + b + 1); r = dados[k].copy(); r['f'] -= de
        return r, k

    def tabela(cnt):
        return struct.pack('<4i', 0, fim, 0 if cnt else -1, cnt) + bytes(16 * 31)

    cab = bytearray(d[:556]); struct.pack_into('<i', cab, 40, 1)
    cab[44:556] = struct.pack('<4i', 0, fim, 0, 0) + bytes(496)
    corpo, info, o0 = b'', b'', 556 + 40 * n
    for i in range(n):
        o = struct.unpack_from('<i', d, 592 + 40 * i)[0]; ob = bytearray(d[o:o + 2236])
        nv, nf, nt = struct.unpack_from('<3i', ob, 84); rc, pc, sc = struct.unpack_from('<3i', ob, 684)
        q = o + 2236 + 24 * nv + 36 * nf + 32 * nt; malha = d[o + 2236:q]
        rot = np.frombuffer(d, ROT, rc, q); q += 20 * rc
        pos = np.frombuffer(d, POS, pc, q); q += 16 * pc
        esc = np.frombuffer(d, np.dtype([('f', '<i4'), ('s', '<i4', 3)]), sc, q); q += 16 * sc
        mat = np.frombuffer(d, '<f4', 16 * rc, q).reshape(-1, 16)
        rot, k = trecho(rot, ob, 696, 'q'); mat = mat[k]
        pos, _ = trecho(pos, ob, 1208, 'p'); esc, _ = trecho(esc, ob, 1720, 's')
        struct.pack_into('<3i', ob, 684, len(rot), len(pos), len(esc))
        ob[696:1208] = tabela(len(rot)); ob[1208:1720] = tabela(len(pos)); ob[1720:2232] = tabela(len(esc))
        struct.pack_into('<i', ob, 2232, 1)
        b = bytes(ob) + malha + rot.tobytes() + pos.tobytes() + esc.tobytes() + mat.tobytes()
        info += d[556 + 40 * i:588 + 40 * i] + struct.pack('<2i', len(b), o0 + len(corpo)); corpo += b
    struct.pack_into('<2i', cab, 32, o0, o0)
    return bytes(cab) + info + corpo


def ficha(origem, alvo, esq, quadros, cabeca):
    """O .inx do jogador com o esqueleto e o movimento do veterano no lugar do MnBip.in."""
    d = bytearray(open(CHAR + origem + '.inx', 'rb').read())
    assert len(d) == 95268
    d[64:192] = (esq + '.ASE').encode().ljust(64, b'\0') + cabeca.encode().ljust(64, b'\0')
    code = soma(alvo + '.inx'); m = 396 + 172 * EXT
    d[m:396 + 172 * 512] = bytes(172 * (512 - EXT))
    struct.pack_into('<5I', d, m, STAND, 0, 0, (code & 0xff) << 24 | code & 0xff00,
                     (code & 0xff0000) << 8 | (quadros & 0xff00) << 8 | (code & 0xff000000) >> 16 | quadros & 0xff)
    struct.pack_into('<IiI', d, m + 160, 1, 0, 1)
    p = 396 + 172 * 512
    struct.pack_into('<3I', d, p, EXT + 1, chaves(alvo + '.inx', '')[0], 0)
    d[p + 12:p + 12 + 64] = bytes(64)                                       # sem szLinkFile
    struct.pack_into('<I', d, p + 12 + 192 + 172 * 30, EXT)                 # TalkMotionCount: sem rosto
    return bytes(d)


def main():
    serv = ROOT + '/[project]/dist/server/char/'
    for nome, (bip, parte, parado, corpo, cabeca) in VETERANOS.items():
        alvo = 'char\\npc\\%s\\' % nome
        smb = esqueleto(open(CHAR + bip + '.smb', 'rb').read(), parte, parado)
        q = parado[1] - parado[0]
        arqs = {nome + '.smb': smb,
                nome + '.inx': ficha(corpo, alvo + nome, alvo + nome, q, alvo + 'cabeca.inx'),
                'cabeca.inx': ficha(cabeca, alvo + 'cabeca', alvo + nome, q, '')}
        for d in (ROOT + '/data/char/npc/' + nome, serv + 'npc/' + nome):
            os.makedirs(d, exist_ok=True)
            for a, b in arqs.items():
                open(d + '/' + a, 'wb').write(b)
        # o servidor tambem abre as malhas do corpo e da cabeca
        tem = {x.lower(): x for x in os.listdir(CHAR)}
        for a in (corpo, cabeca):
            smd = open(CHAR + a + '.inx', 'rb').read(64).split(b'\0')[0].decode().split('\\')[-1][:-4].lower() + '.smd'
            la = {x.lower() for x in os.listdir(serv + 'tmABCD')}
            if smd not in la:
                shutil.copy2(CHAR + tem[smd], serv + 'tmABCD/' + tem[smd])
            print(nome, a, tem[smd], 'ja estava no servidor' if smd in la else 'copiado para o servidor')
        print(nome, '.smb', len(smb))


if __name__ == '__main__':
    main()
