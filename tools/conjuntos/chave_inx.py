"""Chave dos modelos .inx: o jogo recusa um .inx (e fecha) se a chave gravada nele nao bate com o nome do
arquivo (ModelKeyWordEncode/Decode em fileread.cpp). Quem copia um .inx com outro nome precisa refazer a chave.

  python3 chave_inx.py            confere todos os .inx de data/char
  python3 chave_inx.py --corrigir ARQUIVO...
"""
import os, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, 'data')
NEW, OLD = {}, {}

def soma(nome):                                     # GetSpeedSum (character.cpp)
    a = b = 0
    for i, c in enumerate(nome.upper().encode('latin1')):
        b += c * (i + 1); a += c * i * i
    return ((a << 24) | (len(nome) << 16) | b) & 0xffffffff

def texto(d, o): return d[o:o + 64].split(b'\0')[0].decode('latin1')

def chaves(nome, liga):                             # ModelKeyWordEncode: (FileTypeKeyWord, LinkFileKeyWord ou None)
    f = soma(nome)
    if not liga: return ((f & 0xff00) << 16 | (f & 0xff000000) >> 8 | (f & 0xff) << 8 | (f & 0xff0000) >> 16, None)
    l = soma(os.path.splitext(liga)[0] + '.inx')
    return ((f & 0xff0000) << 8 | (l & 0xff) << 16 | (f & 0xff) << 8 | (l & 0xff000000) >> 24,
            (f & 0xff000000) | (l & 0xff00) << 8 | (f & 0xff00) | (l & 0xff0000) >> 16)

def onde(d):                                        # onde ficam MotionCount, as duas chaves e szLinkFile
    m = {95268: 172, 67084: 120}.get(len(d))
    return m and 396 + 512 * m

def nome_no_jogo(arq):
    return os.path.relpath(arq, DATA).replace('/', '\\')

def certo(arq):
    d = open(arq, 'rb').read(); o = onde(d)
    if not o: return None
    f, l = chaves(nome_no_jogo(arq), texto(d, o + 12))
    a, b = struct.unpack_from('<II', d, o + 4)
    return a == f and (l is None or b == l)

def movimentos(d, o, de, para):                     # MotionKeyWordDecode com a chave antiga, MotionKeyWordEncode com a nova
    for i in range(10, struct.unpack_from('<I', d, o)[0]):
        p = 396 + i * ((o - 396) // 512) + 4        # MotionKeyWord_1, StartFrame, MotionKeyWord_2, EndFrame
        k1, ini, k2, fim = struct.unpack_from('<4I', d, p)
        if k1 or ini:
            assert (k1 & 0xff000000 | (k1 & 0xff00) << 8 | ini & 0xff00 | ini >> 24) == de, 'movimento %d: a chave nao e a do nome antigo' % i
            q = (ini & 0xff) << 24 | ini & 0xff0000 | (k1 & 0xff0000) >> 8 | k1 & 0xff
            struct.pack_into('<II', d, p, para & 0xff000000 | (q & 0xff00) << 8 | (para & 0xff0000) >> 8 | q & 0xff,
                             (para & 0xff) << 24 | q & 0xff0000 | para & 0xff00 | q >> 24)
        if k2 or fim:
            assert ((fim & 0xff00) << 16 | (fim & 0xff000000) >> 8 | k2 & 0xff00 | k2 >> 24) == de, 'movimento %d: a chave nao e a do nome antigo' % i
            q = (k2 & 0xff0000) << 8 | (k2 & 0xff) << 16 | (fim & 0xff0000) >> 8 | fim & 0xff
            struct.pack_into('<II', d, p + 8, (para & 0xff) << 24 | (q & 0xff000000) >> 8 | para & 0xff00 | (q & 0xff0000) >> 16,
                             (para & 0xff0000) << 8 | (q & 0xff00) << 8 | (para & 0xff000000) >> 16 | q & 0xff)

def corrigir(arq, antigo=None):                     # antigo: nome no jogo do arquivo copiado, preciso so se ele tem movimentos proprios
    d = bytearray(open(arq, 'rb').read()); o = onde(d)
    if struct.unpack_from('<I', d, o)[0] > 10:
        assert antigo, '%s tem movimentos proprios: diga o nome antigo' % arq
        movimentos(d, o, soma(antigo), soma(nome_no_jogo(arq)))
    f, l = chaves(nome_no_jogo(arq), texto(d, o + 12))
    struct.pack_into('<I', d, o + 4, f)
    if l is not None: struct.pack_into('<I', d, o + 8, l)
    open(arq, 'wb').write(d)

if __name__ == '__main__':
    if sys.argv[1:2] == ['--corrigir']:
        for a in sys.argv[2:]: corrigir(os.path.abspath(a))
    tudo = ruins = 0
    for r, _, fs in os.walk(os.path.join(DATA, 'char')):
        for x in fs:
            if x.lower().endswith('.inx'):
                c = certo(os.path.join(r, x)); tudo += c is not None
                if c is False: ruins += 1; print('CHAVE ERRADA', nome_no_jogo(os.path.join(r, x)))
    print('%d arquivos conferidos, %d com a chave errada' % (tudo, ruins))
