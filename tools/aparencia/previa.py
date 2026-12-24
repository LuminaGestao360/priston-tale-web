"""Desenha as aparências com o código do próprio jogo (AparenciaPintura.cpp), para conferir a olho.

  python3 tools/aparencia/previa.py <pasta>     rostos.png (olhos e marcas), cabelos.png (cores),
                                              olhos.png (os olhos desenhados) e marcas.png (as marcas no rosto);
                                              marcas.webp são as marcas para os botões do site
"""
import ctypes, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
from texturas import le, RAIZ
from cabecas import CABELO, ROSTO

pasta = sys.argv[1]
fonte = os.path.join(RAIZ, '[project]', 'src', 'AparenciaPintura.cpp')
so = os.path.join(tempfile.mkdtemp(), 'pintura.so')
subprocess.run(['g++', '-O2', '-shared', '-fPIC', '-DPTLOOK_ALONE', '-DPtLook_Find=pt_find', '-x', 'c++', '-o', so, '-include', 'stdint.h', fonte], check=True)
lib = ctypes.CDLL(so)
acha = getattr(lib, '_Z7pt_findPKc')
pinta = getattr(lib, '_Z12PtLook_PaintijPhiiiii')
cresce = getattr(lib, '_Z12PtLook_GrownijiiPiS_')
escala = getattr(lib, '_Z12PtLook_ScalePKhiiiPhiiii')


def com(nome, look, corte=None):
    a = np.ascontiguousarray(le(nome))
    h, w, c = a.shape
    w2, h2 = ctypes.c_int(), ctypes.c_int()
    if cresce(acha(nome.encode()), ctypes.c_uint(look), w, h, ctypes.byref(w2), ctypes.byref(h2)):
        m = np.zeros((h2.value, w2.value, c), np.uint8)
        escala(a.ctypes.data_as(ctypes.c_void_p), w, h, w * c, m.ctypes.data_as(ctypes.c_void_p), w2.value, h2.value, w2.value * c, c)
        a, w, h = m, w2.value, h2.value
    pinta(acha(nome.encode()), ctypes.c_uint(look), a.ctypes.data_as(ctypes.c_void_p), w, h, w * c, c, 0)
    im = Image.fromarray(a[:, :, 2::-1])
    if corte:
        im = im.crop([int(v * t) for v, t in zip(corte, (w, h, w, h))])
    return im.resize((170, 170), 3)


def olho(nome):
    (x, y), (rx, ry) = ROSTO[nome][0][-1], ROSTO[nome][1]
    return x - rx * 2.6, y - ry * 2.6, x + rx * 2.6, y + ry * 2.6


def folha(nomes, looks, arquivo, perto=False):
    S = Image.new('RGB', (172 * len(looks), 172 * len(nomes)))
    for j, n in enumerate(nomes):
        for i, k in enumerate(looks):
            S.paste(com(n, k, olho(n) if perto else None), (i * 172, j * 172))
    S.save(os.path.join(pasta, arquivo))


folha(['mfhb01-f.bmp', 'mfhc01-01.bmp', 'mfhc02.bmp', 'mfhc03.bmp', 'mmha01.bmp', 'mmhd01.tga', 'mmhe_face_01.tga', 'tfhd01a.bmp', 'tfhe.tga', 'tfhf.tga', 'tmha01.bmp', 'tmhb01.bmp', 'tmhb02.bmp', 'tmhc02.bmp', 'tmhc01-1.bmp'],
      [0, 0x110, 0x220, 0x340, 0x470, 0x560, 0x650], 'rostos.png')
folha(['mfhb01-h.bmp', 'mfbc01h-02.tga', 'mfhc02-01.bmp', 'mmha03.bmp', 'mmhd01c_tie.tga', 'mmhe01.tga', 'tfhd02b.tga', 'tfhe01.tga', 'tfhf01.tga', 'tmha03.bmp', 'tmhb02.bmp', 'tmhc02.bmp', 'tmhc03.bmp', 'yun_hair06.tga'],
      list(range(10)), 'cabelos.png')
folha(['mfhb01-f.bmp', 'mfhc01-01.bmp', 'mfhc02.bmp', 'mmha01.bmp', 'mmhd01.tga', 'mmhe_face_01.tga', 'tfhd01a.bmp', 'tfhe.tga', 'tfhf.tga', 'tmha01.bmp', 'tmhb01.bmp', 'tmhb02.bmp', 'tmhc02.bmp', 'tmhc01-1.bmp'],
      [0] + [(k & 15) << 4 | (k & 16) << 8 for k in range(8, 28)], 'olhos.png', True)
folha(['mfhb01-f.bmp', 'mfhc02.bmp', 'mmha01.bmp', 'mmhd01.tga', 'mmhe_face_01.tga', 'tfhd01a.bmp', 'tfhe.tga', 'tfhf.tga', 'tmha01.bmp', 'tmhb01.bmp', 'tmhc02.bmp'],
      [k << 8 for k in range(16)], 'marcas.png')
# as mesmas marcas para os botões do site (`marks` de criacao-artes.js)
S = Image.new('RGB', (100 * 16, 90))
for k in range(16):
    S.paste(com('tfhe.tga', k << 8).resize((512, 512), 3).crop((27, 60, 407, 402)).resize((100, 90), 1), (100 * k, 0))
S.save(os.path.join(pasta, 'marcas.webp'), quality=80, method=6)
