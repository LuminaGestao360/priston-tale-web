"""Desenha as aparências com o código do próprio jogo (AparenciaPintura.cpp), para conferir a olho.

  python3 tools/aparencia/previa.py <pasta>     rostos.png (olhos e marcas) e cabelos.png (cores)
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


def com(nome, look):
    a = np.ascontiguousarray(le(nome))
    h, w, c = a.shape
    pinta(acha(nome.encode()), ctypes.c_uint(look), a.ctypes.data_as(ctypes.c_void_p), w, h, w * c, c, 0)
    return Image.fromarray(a[:, :, 2::-1]).resize((170, 170), 3)


def folha(nomes, looks, arquivo):
    S = Image.new('RGB', (172 * len(looks), 172 * len(nomes)))
    for j, n in enumerate(nomes):
        for i, k in enumerate(looks):
            S.paste(com(n, k), (i * 172, j * 172))
    S.save(os.path.join(pasta, arquivo))


folha(['mfhb01-f.bmp', 'mfhc01-01.bmp', 'mfhc02.bmp', 'mfhc03.bmp', 'mmha01.bmp', 'mmhd01.tga', 'mmhe_face_01.tga', 'tfhd01a.bmp', 'tfhe.tga', 'tfhf.tga', 'tmha01.bmp', 'tmhb01.bmp', 'tmhb02.bmp', 'tmhc02.bmp', 'tmhc01-1.bmp'],
      [0, 0x110, 0x220, 0x340, 0x470, 0x560, 0x650], 'rostos.png')
folha(['mfhb01-h.bmp', 'mfbc01h-02.tga', 'mfhc02-01.bmp', 'mmha03.bmp', 'mmhd01c_tie.tga', 'mmhe01.tga', 'tfhd02b.tga', 'tfhe01.tga', 'tfhf01.tga', 'tmha03.bmp', 'tmhb02.bmp', 'tmhc02.bmp', 'tmhc03.bmp', 'yun_hair06.tga'],
      list(range(10)), 'cabelos.png')
