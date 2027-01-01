"""As arvores magicas (multiverso.md): copa lilas-azulada em Ricarten e dourada em Pillai. Os arbustos ficam verdes.

    python3 tools/multiverso/folhagem.py             (precisa de numpy e pillow)

Nao pesa nada: o mapa continua com as mesmas faces e o mesmo numero de materiais. A copa das arvores altas passa para um material
que o mapa ja trazia sem uso, com uma pintura nova (mv_folha_*.tga) feita da pintura velha: mesmo desenho, outras cores. Relevo,
colisao e servidor nao mudam. Parte sempre do mapa original guardado no git, entao pode rodar de novo.
"""
import os, re, struct, subprocess, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'conjuntos'))
import smd as conj
from modelo import DATA, RAIZ, Mapa, _FC, _VT

ORIGEM = 'f0dab76a'                                         # commit com os mapas de antes
# pinturas de folha, cor da folha escura e da clara, quantas arvores mudam (1 = todas, 2/3 = uma em cada tres fica verde)
CIDADES = {
    'r': ('Ricarten/village-2.smd', r'(l-q|ttem|na03_0[13478])\.tga$', (.34, .32, .66), (.95, .93, 1.), 2 / 3),
    'p': ('forever-fall/pilai.smd', r'(tem|temo|mo_g_036|mo_g_036_1|mo_g_037|mo_g_041|mo_g_031|l-q|l-m|ginkgo.*|maple.*)\.tga$', (.42, .14, .03), (1., .82, .34), 1),
}
ALTA = 150                                                  # menor que isso e arbusto


def arvores(m, folha):
    """Numero da arvore de cada face de folha: faces cujos centros estao a menos de 75 passos."""
    i = np.where(folha)[0]; c = m.p[i].mean(1); n = -np.ones(len(i), int); k = 0
    for z in range(len(i)):
        if n[z] >= 0: continue
        fila = [z]; n[z] = k
        while fila:
            v = np.where((n < 0) & (((c - c[fila.pop()]) ** 2).sum(1) < 75 ** 2))[0]; n[v] = k; fila += list(v)
        k += 1
    return i, n, k


def pinta(origem, destino, escuro, claro):
    a = np.array(conj.imload(origem).convert('RGBA'), float) / 255; l = a[..., :3] @ [.3, .59, .11]; v = l[a[..., 3] > .5]
    b, t = np.percentile(v, (4, 97)); f = np.clip((l - b) / (t - b), 0, 1)[..., None] ** .7
    a[..., :3] = np.array(escuro) * (1 - f) + np.array(claro) * f
    Image.fromarray(np.clip(a * 255 + .5, 0, 255).astype('u1')).save(destino)


def cidade(letra):
    arq, folhas, escuro, claro, parte = CIDADES[letra]; alvo = os.path.join(DATA, 'Field', arq)
    d = subprocess.run(['git', 'show', '%s:data/Field/%s' % (ORIGEM, arq)], cwd=RAIZ, capture_output=True, check=True).stdout
    open(alvo, 'wb').write(d); m = Mapa(arq)
    quer = np.array([bool(t[0] and re.search(folhas, t[0].lower())) for t in m.mat]); i, n, k = arvores(m, quer[m.m])
    novo = m.m.copy(); altas = 0
    for j in range(k):
        f = i[n == j]; y = m.p[f][..., 1]
        if y.max() - y.min() <= ALTA: continue
        altas += 1
        if parte == 1 or altas % 3: novo[f] = -m.m[f] - 1     # marcada
    usados = sorted({-x - 1 for x in novo[novo < 0]}); conta = np.bincount(m.m, minlength=len(m.mat))
    # os materiais do arquivo, um a um
    q = 0x402A0 + 88; mats = []
    for _ in m.mat:
        r = d[q:q + 320]; q += 320; nomes = b''
        if struct.unpack_from('<I', r, 0)[0]: t = struct.unpack_from('<i', d, q)[0]; nomes = d[q + 4:q + 4 + t]; q += 4 + t
        mats.append([r, nomes])
    vagos = [x for x in range(len(mats)) if not conta[x] and mats[x][1]]; assert len(vagos) >= len(usados), (len(vagos), usados)
    fim = q; pinturas = {}
    for x, vago in zip(usados, vagos):
        velho = m.mat[x][0]; base = velho.replace('\\', '/').split('/')[-1].lower(); nome = 'mv_folha_%s_%s' % (letra, base); pinturas[nome] = velho
        r, nomes = mats[x]; r = bytearray(r); r[128:132] = mats[vago][0][128:132]      # SerialNum fica o do lugar
        mats[vago] = [bytes(r), b'field\\ricarten\\' + nome.encode() + nomes[len(velho):]]
        novo[novo == -x - 1] = vago
    nv, nf = struct.unpack_from('<2i', d, 0x40260); faces = np.frombuffer(d, _FC, nf, fim + 28 * nv).copy(); faces['v'][:, 3] = novo
    o = d[:0x402A0 + 88] + b''.join(r + (struct.pack('<i', len(t)) + t if struct.unpack_from('<I', r, 0)[0] else b'') for r, t in mats)
    o += d[fim:fim + 28 * nv] + faces.tobytes() + d[fim + 28 * nv + 28 * nf:]
    open(alvo, 'wb').write(o)
    for nome, velho in pinturas.items():
        p = os.path.join(DATA, *velho.split('\\')); pasta = os.path.dirname(p)
        while not os.path.isdir(pasta): pasta = os.path.join(DATA, 'Field', next(x for x in os.listdir(DATA + '/Field') if x.lower() == os.path.basename(pasta).lower()))
        p = os.path.join(pasta, next(x for x in os.listdir(pasta) if x.lower() == os.path.basename(p).lower()))
        pinta(p, os.path.join(DATA, 'Field', 'Ricarten', nome), escuro, claro)
    b = Mapa(arq); assert (b.p == m.p).all() and (b.uv == m.uv).all() and len(b.mat) == len(m.mat)
    print(arq, 'arvores altas', altas, 'faces', int((novo != m.m).sum()), 'pinturas', sorted(pinturas))


if __name__ == '__main__':
    for c in CIDADES: cidade(c)
