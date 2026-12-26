"""Guarda em pecas.npz so as pecas usadas pelos temas (tiradas dos mapas do jogo). So precisa rodar de novo se um tema
usar peca nova: python3 extrair.py pecas_todas.pkl"""
import re, sys, pickle, numpy as np
import gerar, motor
todas = dict(enumerate(pickle.load(open(sys.argv[1], 'rb')))); gerar.PECAS = todas
uso = set()


class Conta(dict):
    def __getitem__(s, k): uso.add(k); return dict.__getitem__(s, k)



for n in gerar.ORDEM:
    m = motor.Mapa(dict(gerar.T[n]), Conta(todas)); gerar.T[n]['decora'](m)
for l in re.findall(r'espalha\(\[([^\]]*)', open(gerar.AQUI + '/temas.py').read()): uso |= {int(x) for x in l.split(',')}     # as sorteadas
d = {}
for i in sorted(uso):
    p = todas[i]
    d['%d_P' % i] = p['P'].astype('f4'); d['%d_UV' % i] = p['UV'].astype('f4'); d['%d_M' % i] = p['M'].astype('i4'); d['%d_s' % i] = np.array(p['size'], 'f4')
    d['%d_o' % i] = np.frombuffer(p['src'].encode(), 'u1')
    for k, (raw, blob) in p['mats'].items(): d['%d_m%d' % (i, k)] = np.frombuffer(raw + (blob or b''), 'u1')
np.savez_compressed(gerar.AQUI + '/pecas.npz', **d); print(len(uso), 'pecas')
