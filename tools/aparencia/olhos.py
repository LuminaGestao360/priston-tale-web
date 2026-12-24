"""Desenha os olhos especiais (EyeArt, AparenciaPintura.cpp), um ao lado do outro, para os botões do site.

  python3 tools/aparencia/olhos.py <arquivo.webp>     vai em `eyes` de criacao-artes.js, no site
"""
import ctypes, os, re, subprocess, sys, tempfile
import numpy as np
from PIL import Image
from texturas import RAIZ

LADO = 80
src = os.path.join(RAIZ, '[project]', 'src')
h = open(os.path.join(src, 'AparenciaPintura.h'), encoding='utf-8').read()
primeiro, ultimo = (int(re.search(r'PTLOOK_EYE_%s\s+(\d+)' % n, h)[1]) for n in ('ART', 'MAX'))
so = os.path.join(tempfile.mkdtemp(), 'pintura.so')
subprocess.run(['g++', '-O2', '-shared', '-fPIC', '-DPTLOOK_ALONE', '-x', 'c++', '-o', so, '-include', 'stdint.h',
                os.path.join(src, 'AparenciaPintura.cpp')], check=True)
pinta = getattr(ctypes.CDLL(so), '_Z17PtLook_EyePictureiPhi')
S = Image.new('RGB', (LADO * (ultimo - primeiro + 1), LADO))
for i in range(primeiro, ultimo + 1):
    a = np.zeros((LADO, LADO, 3), np.uint8)
    pinta(i, a.ctypes.data_as(ctypes.c_void_p), LADO)
    S.paste(Image.fromarray(a[:, :, ::-1]), ((i - primeiro) * LADO, 0))
S.save(sys.argv[1], quality=82, method=6)
