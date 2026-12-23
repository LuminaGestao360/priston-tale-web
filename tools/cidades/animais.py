"""Bichos soltos da praca de Ricarten: transforma os modelos das montarias em modelos de NPC.

  python3 -I tools/cidades/animais.py

Le data/char/mount e escreve data/char/npc/<bicho> e [project]/dist/server/char/npc/<bicho> (.smb, .smd e .inx).
A textura continua a da montaria. O que muda no esqueleto:
  - a galinha e o porco das montarias sao virados para tras (Mount.cpp desvira na hora de desenhar; o NPC nao);
  - a corrida fica mais lenta, para o pe nao escorregar no passo do NPC (98 de chao por segundo, 35 quadros).
"""
import os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, ROOT + '/tools/conjuntos')
import numpy as np
from chave_inx import chaves, soma

# nome: modelo, parado (de, ate), corrida (de, ate), quadros da corrida depois de esticada, virado para tras
BICHOS = {
    'cavalo':  ('horse/horse',     (0, 132), (134, 150), 58, False),
    'galinha': ('chicken/chicken', (0, 57),  (59, 77),   52, True),
    'porco':   ('piggy/piggy',     (17, 58), (0, 16),    29, True),
}
ROT = np.dtype([('f', '<i4'), ('q', '<f4', 4)]); POS = np.dtype([('f', '<i4'), ('p', '<f4', 3)])
STAND, WALK, EXT = 0x40, 0x50, 10

def esqueleto(d, parado, corrida, novo, virar):
    n = struct.unpack_from('<i', d, 24)[0]; assert d[:23] == b'SMD Model data Ver 0.62'
    r0, r1 = corrida; fim = max(parado[1], r1); passo = novo / (r1 - r0); sobra = novo - (r1 - r0)
    def tempo(f):                                       # em 1/160 de quadro
        q = f / 160
        return np.rint(160 * np.where(q <= r0, q, np.where(q <= r1, r0 + (q - r0) * passo, q + sobra))).astype('<i4')
    ultimo = (fim + 1 + (sobra if fim >= r1 else 0)) * 160
    tabela = lambda cnt: struct.pack('<4i', 0, ultimo, 0, cnt) + struct.pack('<4i', -1, -1, -1, 0) * 31
    cab = bytearray(d[:556]); struct.pack_into('<i', cab, 40, 1)
    cab[44:556] = struct.pack('<4i', 0, ultimo, 0, 0) + bytes(496)
    corpo, info, o0 = b'', b'', 556 + 40 * n
    for i in range(n):
        o = struct.unpack_from('<i', d, 592 + 40 * i)[0]; ob = bytearray(d[o:o + 2236])
        nv, nf, nt = struct.unpack_from('<3i', ob, 84); assert not ob[204]          # todo osso e solto (sem pai)
        rc, pc, sc = struct.unpack_from('<3i', ob, 684); assert sc == 0
        q = o + 2236 + 24 * nv + 36 * nf + 32 * nt; malha = d[o + 2236:q]           # a caixinha do osso, nunca desenhada
        rot = np.frombuffer(d, ROT, rc, q).copy(); q += 20 * rc
        pos = np.frombuffer(d, POS, pc, q).copy(); q += 16 * pc
        mat = np.frombuffer(d, '<f4', 16 * rc, q).reshape(-1, 4, 4).copy()
        k = rot['f'] <= (fim + 1) * 160; rot, mat = rot[k], mat[k]; pos = pos[pos['f'] <= (fim + 1) * 160]
        rot['f'] = tempo(rot['f']); pos['f'] = tempo(pos['f'])
        if virar:                                       # meia volta em torno de Z (para cima)
            rot['q'][:, :2] *= -1; pos['p'][:, :2] *= -1; mat[:, :, :2] *= -1
            for ofs, linha in ((240, False), (304, True), (432, False)):          # Tm, TmInvert, TmRotate
                m = np.frombuffer(bytes(ob[ofs:ofs + 64]), '<i4').reshape(4, 4).copy()
                if linha: m[:2] *= -1
                else: m[:, :2] *= -1
                ob[ofs:ofs + 64] = m.tobytes()
            x, y = struct.unpack_from('<2i', ob, 656); struct.pack_into('<2i', ob, 656, -x, -y)
        struct.pack_into('<3i', ob, 684, len(rot), len(pos), 0)
        ob[696:1208] = tabela(len(rot)); ob[1208:1720] = tabela(len(pos)); ob[1720:2232] = tabela(0)
        struct.pack_into('<i', ob, 2232, 1)
        b = bytes(ob) + malha + rot.tobytes() + pos.tobytes() + mat.tobytes()
        info += d[556 + 40 * i:588 + 40 * i] + struct.pack('<2i', len(b), o0 + len(corpo)); corpo += b
    struct.pack_into('<2i', cab, 32, o0, o0)
    r = (r0, r0 + novo); p = parado if parado[0] < r0 else (parado[0] + sobra, parado[1] + sobra)
    return bytes(cab) + info + corpo, p, r

def ficha(nome, parado, corrida):
    d = bytearray(95268); alvo = 'char\\npc\\%s\\%s' % (nome, nome)
    for o in (0, 64): d[o:o + len(alvo) + 4] = (alvo + '.ASE').encode()
    code = soma(alvo + '.inx')
    # so a primeira parte repete: ao fim da corrida o servidor decide se para, vira ou volta para o meio
    for i, (st, (a, b), rep) in enumerate(((STAND, parado, 1), (WALK, corrida, 0)), EXT):
        k1 = s = 0
        if a: k1 = code & 0xff000000 | (a & 0xff00) << 8 | (code & 0xff0000) >> 8 | a & 0xff; s = (code & 0xff) << 24 | code & 0xff00
        k2 = (code & 0xff) << 24 | code & 0xff00
        e = (code & 0xff0000) << 8 | (b & 0xff00) << 8 | (code & 0xff000000) >> 16 | b & 0xff
        struct.pack_into('<5I', d, 396 + 172 * i, st, k1, s, k2, e)
        struct.pack_into('<IiI', d, 396 + 172 * i + 160, rep, 0, 1)
    struct.pack_into('<I', d, 396 + 172 * 512, EXT + 2)
    struct.pack_into('<I', d, 396 + 172 * 512 + 4, chaves(alvo + '.inx', '')[0])
    struct.pack_into('<I', d, 396 + 172 * 512 + 12 + 192 + 172 * 30, EXT)       # TalkMotionCount: sem rosto
    return bytes(d)

if __name__ == '__main__':
    for nome, (modelo, parado, corrida, novo, virar) in BICHOS.items():
        base = ROOT + '/data/char/mount/' + modelo
        smb, p, r = esqueleto(open(base + '.smb', 'rb').read(), parado, corrida, novo, virar)
        inx = ficha(nome, p, r); smd = open(base + '.smd', 'rb').read()
        jogo = ROOT + '/data/char/npc/' + nome; serv = ROOT + '/[project]/dist/server/char/npc/' + nome
        os.makedirs(jogo, exist_ok=True); os.makedirs(serv, exist_ok=True)
        for d in (jogo, serv):
            for ext, b in (('smb', smb), ('smd', smd), ('inx', inx)): open('%s/%s.%s' % (d, nome, ext), 'wb').write(b)
        print(nome, 'parado', p, 'corrida', r, len(smb))
