"""Lê as pictures das cabeças (char/tmABCD), com o cabeçalho embaralhado do jogo."""
import os, struct
import numpy as np

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
PASTA = os.path.join(RAIZ, 'data', 'char', 'tmABCD')
_nomes = {f.lower(): f for f in os.listdir(PASTA)}


def le(nome):
    """Matriz altura x largura x (3 ou 4), em BGR(A), de cima para baixo."""
    nome = nome.lower()
    b = bytearray(open(os.path.join(PASTA, _nomes[nome]), 'rb').read())
    if nome.endswith('.tga'):
        if b[:2] == b'G8':
            for i in range(18):
                b[i] = (b[i] - i * i) & 255
        w, h = struct.unpack_from('<HH', b, 12)
        c = b[16] // 8
        a = np.frombuffer(bytes(b), np.uint8, w * h * c, 18).reshape(h, w, c)
        return (a if b[17] & 0x20 else a[::-1]).copy()
    w, h = struct.unpack_from('<ii', b, 18)
    if (len(b) - 54) // 3 != w * abs(h):
        for w, h in ((512, 512), (256, 256), (128, 128), (64, 64), (32, 32), (256, 128), (128, 64), (64, 32), (128, 256), (64, 128), (16, 32)):
            if len(b) - 54 in (w * h * 3, w * h * 3 + 2):
                break
    return np.frombuffer(bytes(b), np.uint8, w * h * 3, 54).reshape(h, w, 3)[::-1].copy()
