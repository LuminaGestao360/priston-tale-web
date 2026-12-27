#!/usr/bin/env python3
"""Pacotes compactados dos arquivos do jogo (pacotes.md).

  pacotes.py mapas <pasta data> <pasta de saida> [--livre-gb N] [--so prefixo ...]
        todos os arquivos do jogo em pacotes de ate 1,5 MB, na ordem em que um mapa, um monstro ou um NPC os usa,
        e o indice.gz que o navegador le (sw.js do site). Rodar de novo so refaz o que mudou.
  pacotes.py inicio <pasta data> <lista> <pasta de saida> <json de saida>
        o pacote da entrada: os arquivos da lista, nesta ordem.

Um pacote e um gzip de: "PZ01", u16 quantos, depois para cada arquivo u16 tamanho do nome, nome, 8 bytes do hash
(o mesmo da data_manifest.txt), u32 tamanho, u8 filtro, u16 cabecalho, u8 passo, u32 linha; e por fim os dados na
mesma ordem. O filtro troca cada byte pela diferenca para o vizinho, como o PNG faz, e o gzip rende o dobro em imagens:
  0 nenhum; 1 a esquerda; 2 em cima; 3 a media dos dois; 4 Paeth; 5 som, 16 bits; 6 som, duas vezes;
  7 modelo: os bytes de cada numero de 32 bits separados em quatro filas.
"""
import gzip
import hashlib
import json
import math
import os
import re
import shutil
import struct
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

try:
    import numpy as np
except ImportError:
    np = None       # sem filtro: os pacotes ficam uns 30% maiores, e continuam certos

PACOTE = 1500000            # bytes abertos em um pacote; um arquivo maior vai sozinho
FORA = (".exe", ".dll", ".pdb", ".dmp", ".log", ".lib", ".ilk", ".ps1", ".bat", ".config")
# a figura que varios mapas usam fica com o primeiro: os mapas de quem esta comecando vem antes dos outros
PRIMEIROS = ["field/" + m + ".smd" for m in (
    "ricarten/village-2", "forever-fall/pilai", "forest/fore-1", "forever-fall/forever-fall-01", "forest/village-1",
    "forest/fore-2", "forever-fall/forever-fall-02", "forest/fore-3", "forever-fall/forever-fall-03")]
MAPA = 1000000              # um .smd menor que isso e um objeto do mapa, e anda com os outros da mesma pasta
FORA_PASTAS = ("programa", "pacotes", "painel", "server")
# o que mais gente precisa vem primeiro: se o disco acabar, falta so o fim da fila
ORDEM = ("image/", "effect/", "wav/", "startimage/", "field/", "char/monster/", "char/npc/", "char/mount/",
         "char/tmabcd/", "char/", "weapons/")


def hash_de(dados):
    return hashlib.blake2b(dados, digest_size=8).digest()


def forma(nome, tamanho):
    """(cabecalho, largura, bytes por ponto) de uma imagem sem compressao, pelo tamanho; None se nao der para saber.
    Errar aqui so deixa o pacote maior: o filtro sempre volta ao arquivo original."""
    ext = nome.lower()[-4:]
    cab = {".tga": 18, ".bmp": 54}.get(ext)
    if cab is None:
        return None
    for bpp in ((3, 4) if ext == ".bmp" else (4, 3)):
        for rabo in (0, 2, 26):
            n = tamanho - cab - rabo
            if n <= 0 or n % bpp:
                continue
            n //= bpp
            w = math.isqrt(n)
            if w * w == n:
                return cab, w, bpp
            for w in (1024, 512, 256, 128, 64, 32, 16):
                if n % w == 0 and n // w in (16, 32, 64, 128, 256, 512, 1024, 2048):
                    return cab, w, bpp
    return None


def filtrar(nome, dados):
    """(filtro, cabecalho, passo, linha, dados filtrados), o que comprime melhor."""
    igual = (0, 0, 0, 0, dados)
    if np is None or len(dados) < 600:
        return igual
    melhor, menor = igual, len(zlib.compress(dados, 1)) * 0.97
    cabe = forma(nome, len(dados))
    if cabe:
        cab, w, bpp = cabe
        linha = w * bpp
        d = np.frombuffer(dados, np.uint8)[cab:]
        if len(d) <= linha + bpp or cab > 65535:
            return igual
        a = np.zeros(len(d), np.uint8)
        b = a.copy()
        c = a.copy()
        a[bpp:], b[linha:], c[linha + bpp:] = d[:-bpp], d[:-linha], d[:-linha - bpp]
        ai, bi, ci = a.astype(np.int16), b.astype(np.int16), c.astype(np.int16)
        p = ai + bi - ci
        pa, pb, pc = abs(p - ai), abs(p - bi), abs(p - ci)
        previsto = (a, b, ((ai + bi) >> 1).astype(np.uint8),
                    np.where((pa <= pb) & (pa <= pc), a, np.where(pb <= pc, b, c)))
        for i, x in enumerate(previsto):
            z = dados[:cab] + (d - x).tobytes()
            n = len(zlib.compress(z, 1))
            if n < menor:
                melhor, menor = (i + 1, cab, bpp, linha, z), n
    elif nome.lower().endswith(".wav"):
        cab = 44
        n = (len(dados) - cab) & ~1
        d = np.frombuffer(dados[cab:cab + n], "<u2")
        for canais in (1, 2):
            x = d
            for vez in (5, 6):
                y = x.copy()
                y[canais:] -= x[:-canais]
                x = y
                z = dados[:cab] + (x & 255).astype(np.uint8).tobytes() + (x >> 8).astype(np.uint8).tobytes() + dados[cab + n:]
                q = len(zlib.compress(z, 1))
                if q < menor:
                    melhor, menor = (vez, cab, canais, n, z), q
    elif nome.lower().endswith((".smb", ".smd")):
        n = len(dados) & ~3
        z = np.frombuffer(dados[:n], np.uint8).reshape(-1, 4).T.tobytes() + dados[n:]
        if len(zlib.compress(z, 1)) < menor:
            melhor = (7, 0, 4, n, z)
    return melhor


def fechar(arquivos):
    """[(nome, dados, hash)] -> bytes do pacote."""
    cab, corpo = [b"PZ01" + struct.pack("<H", len(arquivos))], []
    for nome, dados, h in arquivos:
        f, c, passo, linha, z = filtrar(nome, dados)
        assert len(z) == len(dados)
        n = nome.encode("utf8")
        cab.append(struct.pack("<H", len(n)) + n + h + struct.pack("<IBHBI", len(dados), f, c, passo, linha))
        corpo.append(z)
    o = zlib.compressobj(9, zlib.DEFLATED, 31, 9)
    return o.compress(b"".join(cab + corpo)) + o.flush()


def abrir(pacote):
    """O contrario de fechar: [(nome, dados)]. Serve para conferir."""
    b = zlib.decompress(pacote, 31)
    assert b[:4] == b"PZ01"
    n, o, lista = struct.unpack_from("<H", b, 4)[0], 6, []
    for _ in range(n):
        t = struct.unpack_from("<H", b, o)[0]
        nome = b[o + 2:o + 2 + t].decode("utf8")
        o += 2 + t
        lista.append((nome, b[o:o + 8]) + struct.unpack_from("<IBHBI", b, o + 8))
        o += 8 + 12
    saida = []
    for nome, h, tam, f, cab, passo, linha in lista:
        d = bytearray(b[o:o + tam])
        o += tam
        if f in (1, 2, 3, 4):
            for i in range(cab, tam):
                k = i - cab
                a = d[i - passo] if k >= passo else 0
                e = d[i - linha] if k >= linha else 0
                c = d[i - linha - passo] if k >= linha + passo else 0
                if f == 1:
                    x = a
                elif f == 2:
                    x = e
                elif f == 3:
                    x = (a + e) >> 1
                else:
                    p = a + e - c
                    pa, pb, pc = abs(p - a), abs(p - e), abs(p - c)
                    x = a if pa <= pb and pa <= pc else e if pb <= pc else c
                d[i] = (d[i] + x) & 255
        elif f in (5, 6):
            m = linha // 2
            v = [d[cab + i] | d[cab + m + i] << 8 for i in range(m)]
            for _ in range(f - 4):
                for i in range(passo, m):
                    v[i] = (v[i] + v[i - passo]) & 65535
            d[cab:cab + linha] = struct.pack("<%dH" % m, *v)
        elif f == 7:
            q = linha // 4
            for i in range(4):
                d[i:linha:4] = b[o - tam + i * q:o - tam + (i + 1) * q]
        d = bytes(d)
        assert hash_de(d) == h, nome
        saida.append((nome, d))
    return saida


NOMES = re.compile(rb"[\w \\/.()\-]{3,80}\.(?:bmp|tga)", re.I)


def listar(raiz):
    """caminho -> (tamanho, data), sem o que o navegador nunca pede."""
    achados = {}
    for d, pastas, nomes in os.walk(raiz):
        if d == raiz:
            pastas[:] = [p for p in pastas if p.lower() not in FORA_PASTAS]
        pastas.sort()
        for n in sorted(nomes):
            if n.lower().endswith(FORA) or n.startswith("."):
                continue
            p = os.path.join(d, n)
            s = os.stat(p)
            if s.st_size:
                achados[os.path.relpath(p, raiz).replace(os.sep, "/")] = (s.st_size, s.st_mtime_ns)
    return achados


def grupos(raiz, arquivos):
    """Arquivos que o jogo pede juntos. Num mapa: o proprio mapa e as figuras cujo nome esta escrito nele."""
    baixo = {a.lower(): a for a in arquivos}
    usado, saida = set(), []

    def por(nome, lista):
        lista = [a for a in lista if a not in usado]
        usado.update(lista)
        if lista:
            saida.append((nome, lista))

    def do_mapa(m):
        """O .smd, o movimento dele e as figuras cujo nome esta escrito nele."""
        with open(os.path.join(raiz, m), "rb") as f:
            texto = f.read()
        pasta = m.lower().rsplit("/", 1)[0] + "/"
        base = m.lower().rsplit(".", 1)[0]
        figuras = []
        for x in NOMES.findall(texto):
            x = re.sub(r"/+", "/", x.decode("latin1").replace("\\", "/")).strip().lower()
            figuras.append(baixo.get(x) or baixo.get(pasta + x.rsplit("/", 1)[-1]))
        return list(dict.fromkeys(a for a in [m, baixo.get(base + ".smb"), baixo.get(base + ".inx")] + figuras if a))

    todos = sorted(a for a in arquivos if a.lower().startswith("field/") and a.lower().endswith(".smd"))
    primeiros = [baixo[m] for m in PRIMEIROS if m in baixo]
    for m in primeiros:
        por(m, do_mapa(m))
    # os objetos soltos de cada pasta (fontes, portais, bandeiras), os das primeiras cidades antes
    objetos = {}
    for m in todos:
        if arquivos[m][0] < MAPA:
            objetos.setdefault(m.rsplit("/", 1)[0], []).append(m)
    cedo = [m.rsplit("/", 1)[0] for m in primeiros]
    for pasta in sorted(objetos, key=lambda p: (cedo.index(p) if p in cedo else len(cedo), p)):
        por(pasta, list(dict.fromkeys(a for m in objetos[pasta] for a in do_mapa(m))))
    for m in todos:
        por(m, do_mapa(m) if m not in usado else [])
    pastas = {}
    for a in arquivos:
        pastas.setdefault(a.rsplit("/", 1)[0] if "/" in a else "", []).append(a)
    for p in sorted(pastas):
        por(p, pastas[p])

    def vez(g):
        n = g[1][0].lower()
        # os mapas do comeco antes de tudo
        return -1 if g[0].lower() in PRIMEIROS or g[0] in cedo else next((i for i, o in enumerate(ORDEM) if n.startswith(o)), len(ORDEM))
    return sorted(saida, key=vez)


def repartir(grupo, arquivos):
    """Um grupo em pacotes de ate PACOTE bytes."""
    lista, soma = [], 0
    for a in grupo:
        t = arquivos[a][0]
        if lista and soma + t > PACOTE:
            yield lista
            lista, soma = [], 0
        lista.append(a)
        soma += t
    if lista:
        yield lista


def fazer(tarefa):
    raiz, lista = tarefa
    itens = []
    for a in lista:
        with open(os.path.join(raiz, a), "rb") as f:
            dados = f.read()
        itens.append((a, dados, hash_de(dados)))
    return fechar(itens), [h.hex() for _, _, h in itens], sum(len(d) for _, d, _ in itens)


def gravar(caminho, dados):
    with open(caminho + ".novo", "wb") as f:
        f.write(dados)
    os.chmod(caminho + ".novo", 0o644)
    os.replace(caminho + ".novo", caminho)


def mapas(raiz, saida, livre, so):
    os.makedirs(saida, exist_ok=True)
    arquivos = listar(raiz)
    if so:
        arquivos = {a: v for a, v in arquivos.items() if a.lower().startswith(tuple(so))}
    memoria = os.path.join(saida, ".feitos.json")
    try:
        with open(memoria) as f:
            feitos = json.load(f)
    except (OSError, ValueError):
        feitos = {}
    # nada mudou desde a ultima vez que foi ate o fim: nem abre os mapas
    marca = hashlib.blake2b(json.dumps([4, bool(np is not None), sorted((a, *v) for a, v in arquivos.items())]).encode(),
                            digest_size=16).hexdigest()
    if feitos.get("marca") == marca and os.path.exists(os.path.join(saida, "indice.gz")):
        return print("Nada mudou.")
    planos = []
    for _, grupo in grupos(raiz, arquivos):
        for lista in repartir(grupo, arquivos):
            chave = hashlib.blake2b(json.dumps([4, bool(np is not None)] + [[a, *arquivos[a]] for a in lista]).encode(),
                                    digest_size=10).hexdigest()
            planos.append((chave, lista))
    agora, cheio = {}, False

    def anotar():
        """O indice do que ja esta no disco: quem joga usa os primeiros enquanto os outros ainda sao feitos."""
        linhas = []
        for chave, _ in planos:
            r = agora.get(chave) or feitos.get(chave)
            if r and os.path.exists(os.path.join(saida, r[0])):
                agora[chave] = r
                # nome, tamanho, tamanho aberto e o comeco do hash de cada arquivo
                linhas.append("%s %d %d %s\n" % (r[0][:-4], r[1], r[2], "".join(h[:10] for h in r[3])))
        gravar(os.path.join(saida, "indice.gz"), gzip.compress("".join(linhas).encode(), mtime=0))
        gravar(memoria, json.dumps(agora).encode())        # sem a marca: ainda nao foi ate o fim

    faltam = [(c, l) for c, l in planos if not (c in feitos and os.path.exists(os.path.join(saida, feitos[c][0])))]
    novos = 0
    print("%d pacotes, %d por fazer" % (len(planos), len(faltam)), flush=True)
    with ProcessPoolExecutor(max(1, (os.cpu_count() or 2) - 1)) as varios:
        for i in range(0, len(faltam), 64):
            if shutil.disk_usage(saida).free < livre * 1e9:
                cheio = True
                break
            parte = faltam[i:i + 64]
            for (chave, _), (dados, hashes, aberto) in zip(parte, varios.map(fazer, [(raiz, l) for _, l in parte])):
                nome = hashlib.blake2b(dados, digest_size=10).hexdigest() + ".bin"
                gravar(os.path.join(saida, nome), dados)
                agora[chave] = [nome, len(dados), aberto, hashes]
                novos += 1
            if i % 640 == 0:
                anotar()
                print("  %d de %d" % (min(i + 64, len(faltam)), len(faltam)), flush=True)
    anotar()
    if not cheio:
        gravar(memoria, json.dumps({**agora, "marca": marca}).encode())
    valem = {r[0] for r in agora.values()}
    for n in os.listdir(saida):
        if n.endswith(".bin") and n not in valem:
            os.unlink(os.path.join(saida, n))
    print("%d pacotes no ar (%d novos), %.0f MB no lugar de %.0f MB%s" % (
        len(agora), novos, sum(r[1] for r in agora.values()) / 1e6, sum(r[2] for r in agora.values()) / 1e6,
        "; PAREI ANTES DO FIM: pouco disco livre" if cheio else ""))


def inicio(raiz, lista, saida, ficha):
    baixo = {a.lower(): a for a in listar(raiz)}
    nomes = [l.strip() for l in open(lista, encoding="utf8") if l.strip() and l[0] != "#"]
    faltam = [n for n in nomes if n.lower() not in baixo]
    if faltam:
        sys.exit("nao existem: %s" % faltam[:5])
    nomes = list(dict.fromkeys(baixo[n.lower()] for n in nomes))
    tamanhos = {n: (os.path.getsize(os.path.join(raiz, n)), 0) for n in nomes}
    if os.path.isdir(saida):
        shutil.rmtree(saida)
    os.makedirs(saida)
    pacotes = []
    partes = list(repartir(nomes, tamanhos))
    with ProcessPoolExecutor() as varios:
        for lista_, (dados, hashes, aberto) in zip(partes, varios.map(fazer, [(raiz, l) for l in partes])):
            nome = hashlib.blake2b(dados, digest_size=10).hexdigest() + ".bin"
            gravar(os.path.join(saida, nome), dados)
            # o tamanho que estes arquivos tomam no pacote aberto que o jogo le (web/pre.js)
            pacotes.append([nome, len(dados), aberto + sum(6 + len(a.encode("utf8")) for a in lista_), len(lista_),
                            "".join(h[:10] for h in hashes)])
    with open(ficha, "w") as f:
        f.write(json.dumps(pacotes).replace("], [", "],\n  [").replace("[[", "[\n  [").replace("]]", "]\n]") + "\n")
    print("%d arquivos, %d pacotes, %.1f MB no lugar de %.1f MB" % (
        len(nomes), len(pacotes), sum(p[1] for p in pacotes) / 1e6, sum(p[2] for p in pacotes) / 1e6))


def main():
    a = sys.argv[1:]
    if a[:1] == ["inicio"] and len(a) == 5:
        return inicio(*a[1:])
    if a[:1] == ["mapas"] and len(a) >= 3:
        livre, so = 4.0, []
        resto = a[3:]
        if resto[:1] == ["--livre-gb"]:
            livre, resto = float(resto[1]), resto[2:]
        if resto[:1] == ["--so"]:
            so = [x.lower() for x in resto[1:]]
        return mapas(a[1], a[2], livre, so)
    sys.exit(__doc__)


if __name__ == "__main__":
    main()
