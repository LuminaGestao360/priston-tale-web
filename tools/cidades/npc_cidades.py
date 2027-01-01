#!/usr/bin/env python3
r"""Arruma os NPCs das cidades nos .spc (npc-cidades.md), com o servidor PARADO:

- tira os NPCs [TESTE] de Ricarten e Pillai;
- tira os NPCs antigos que vendiam item de graca ou nao faziam sentido (lista FORA);
- leva o Sacerdote do Templo de Ricarten para a ponte estreita (posicao em tools/casamento/npc_casamento.py);
- leva a Ajudante Pria de Ricarten para perto do portao de saida;
- tira o Cacador Owen de Ricarten de dentro da arvore de Natal;
- poe o Tratador de Montarias e os bichos soltos na praca ao lado do armazem;
- poe os tres veteranos lendarios e o companheiro de cada um em Ricarten;
- poe o Elyon, Vigia da Torre, ao lado do Mural dos Herois em Ricarten;
- poe os mercadores da feirinha nas duas cidades (feirinha.md);
- poe a Flautista Noa na Estrada do Vento (a Stella do Jardim da Liberdade ja esta no mapa, so muda o arquivo dela).

  python3 npc_cidades.py aplicar /opt/priston BACKUP
  python3 npc_cidades.py estado  /opt/priston

Pode rodar de novo: so escreve quando algo muda. Os .spc de antes ficam em BACKUP.
Precisa de npc_teste.py e npc_casamento.py na mesma pasta (ou nas pastas deles em tools/).
"""
import importlib.util, os, shutil, struct, sys

here = os.path.dirname(os.path.abspath(__file__))


def modulo(nome, pasta):
    cand = [os.path.join(here, nome + ".py"), os.path.join(here, "..", pasta, nome + ".py")]
    spec = importlib.util.spec_from_file_location(nome, next(c for c in cand if os.path.exists(c)))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


T = modulo("npc_teste", "npc-teste")
is_test = T.is_test
C = modulo("npc_casamento", "casamento")
P = modulo("npc_pets", "pets")
REC, NREC = T.REC, T.NREC

# mapa, arquivo do NPC, (x, z, altura) na escala do .spc (256 = 1), angulo
LUGARES = [
    ("village-2.ase.spc", "casamento.npc", C.T.TOWNS["Ricarten"][1][0], C.ANGULO["Ricarten"]),
    ("village-2.ase.spc", "teacher01.npc", (2300 * 256, -15650 * 256, 156 * 256), 0),
    # o Cacador Owen ficava dentro da arvore de Natal
    ("village-2.ase.spc", "hunter.npc", (2080 * 256, -17860 * 256, 211 * 256), 2434),
]
# NPCs que entram no mapa se ainda nao estiverem la: mapa, arquivo, nome, modelo, (x, z, altura), angulo.
# O mesmo arquivo em varias linhas = varios iguais (2 galinhas).
NOVOS = [
    ("village-2.ase.spc", "tratador.npc", "Tratador de Montarias", r"char\npc\TN-006\TN-006.INI", (445, -17020, 206), 0),
    # Vendedor do Beta (beta-aberto.md), ao lado do Tratador e no vao da feirinha de Pillai
    ("village-2.ase.spc", "vendedor-beta.npc", "Vendedor do Beta", r"char\npc\TN-009\TN-009.INI", (550, -17020, 205.5), 0),
    ("pilai.ase.spc", "vendedor-beta.npc", "Vendedor do Beta", r"char\npc\TN-009\TN-009.INI", (2318, 75074, 544.0), 2048),
    ("village-2.ase.spc", "cavalo.npc", "Cavalo", r"char\npc\cavalo\cavalo.INI", (375, -16930, 206), 0),
    ("village-2.ase.spc", "galinha.npc", "Galinha", r"char\npc\galinha\galinha.INI", (370, -17130, 206), 0),
    ("village-2.ase.spc", "galinha.npc", "Galinha", r"char\npc\galinha\galinha.INI", (520, -17115, 206), 0),
    ("village-2.ase.spc", "porco.npc", "Porco", r"char\npc\porco\porco.INI", (605, -17190, 206), 0),
    # veteranos lendarios, de enfeite (veteranos.py e [project]/src/Veteranos.cpp): fora do caminho, parados, e longe das arvores do mapa de Natal
    ("village-2.ase.spc", "veterano-cavaleiro.npc", "Baldur, Cavaleiro Lendário", r"char\npc\veterano-cavaleiro\veterano-cavaleiro.INI", (2455, -16345, 164.5), 2048),
    ("village-2.ase.spc", "veterana-assassina.npc", "Nyra, Assassina Lendária", r"char\npc\veterana-assassina\veterana-assassina.INI", (20, -17130, 205.5), 0),
    ("village-2.ase.spc", "veterano-mago.npc", "Aldren, Mago Lendário", r"char\npc\veterano-mago\veterano-mago.INI", (2740, -15610, 155), 0),
    ("village-2.ase.spc", "veterano-lanceiro.npc", "Torvan, Lanceiro Lendário", r"char\npc\veterano-lanceiro\veterano-lanceiro.INI", (2170, -15600, 155), 0),
    ("village-2.ase.spc", "veterana-atalanta.npc", "Ilara, Atalanta Lendária", r"char\npc\veterana-atalanta\veterana-atalanta.INI", (-100, -17720, 205.5), 2048),
    ("village-2.ase.spc", "veterano-lutador.npc", "Kael, Lutador Lendário", r"char\npc\veterano-lutador\veterano-lutador.INI", (2200, -18050, 211.3), 2048),
    ("village-2.ase.spc", "veterano-guardiao.npc", "Guardião de Gelo", r"char\monster\Sabertooth\Sabertooth.ini", (2830, -15580, 155), 0),
    ("village-2.ase.spc", "veterano-quimera.npc", "Quimera de Brasa", r"char\monster\Chimera\kimera_A.ini", (2385, -16315, 164.5), 2048),
    ("village-2.ase.spc", "veterano-loba.npc", "Loba das Sombras", r"char\monster\Wolverin\Wolverin_A.ini", (95, -17115, 205.5), 0),
    # ao lado do Mural dos Herois da Aeternum, diante da pergola do leste (torre.md)
    ("village-2.ase.spc", "vigia-torre.npc", "Elyon, Vigia da Torre", r"char\npc\veterano-mago\veterano-mago.INI", (3035, -17575, 236), 1024),
    # o cristal do Mural, sobre o pedestal de tools/multiverso/aeternum.py (LUGAR_MURAL, 34 de altura)
    ("village-2.ase.spc", "mural-torre.npc", "Mural dos Heróis", r"char\monster\Cstone\Cstone.INI", (3092, -17680, 267), 0),
    # feirinha (feirinha.md): na frente das barracas de tools/multiverso/feira.py
    ("village-2.ase.spc", "feira-rosa.npc", "Rosa, Mercadora", r"char\npc\MN-005\MN-005.INI", (-375, -17382, 205.5), 0),
    ("village-2.ase.spc", "feira-lino.npc", "Lino, Mercador", r"char\npc\TN-009\TN-009.INI", (-264, -17384, 205.5), 0),
    ("village-2.ase.spc", "feira-bento.npc", "Bento, Mercador", r"char\npc\MN-004\MN-004.INI", (63, -17383, 205.5), 0),
    ("village-2.ase.spc", "feira-celeste.npc", "Celeste, Mercadora", r"char\npc\IceN-02\IceN-02.INI", (178, -17381, 205.5), 0),
    ("village-2.ase.spc", "feira-tome.npc", "Tomé, Mercador", r"char\npc\TN-001\TN-001.INI", (2130, -18504, 329.4), 0),
    ("village-2.ase.spc", "feira-clara.npc", "Clara, Mercadora", r"char\npc\SN-003\SN-003.INI", (2243, -18501, 329.4), 0),
    ("village-2.ase.spc", "feira-gil.npc", "Gil, Mercador", r"char\npc\TN-003\TN-003.INI", (2863, -18503, 329.4), 0),
    ("pilai.ase.spc", "feira-dalva.npc", "Dalva, Mercadora", r"char\npc\TN-005\TN-005.INI", (2100, 75072, 543.5), 2048),
    ("pilai.ase.spc", "feira-caio.npc", "Caio, Mercador", r"char\npc\TN-009\TN-009.INI", (2426, 75075, 544.0), 2048),
    ("pilai.ase.spc", "feira-iris.npc", "Íris, Mercadora", r"char\npc\IceN-02\IceN-02.INI", (2210, 75073, 544.1), 2048),
    ("forever-fall-01.ase.spc", "noa.npc", "Flautista Noa", r"char\npc\MN-009\MN-009.INI", (1800, 69780, 498), 0),
]
# Refugio dos Companheiros (pets.md), no canto de pedra ao sul de Ricarten: lugares de tools/pets/npc_pets.py (angulo None = o do Sod_05)
for _spc, _tratador, _pos in P.CIDADES.values():
    NOVOS += [(_spc, f + ".npc", nome, ini, pos, None) for (f, nome, ini), pos in zip([_tratador] + P.BICHOS, _pos)]
MAPAS = ("village-2.ase.spc", "pilai.ase.spc", "forever-fall-01.ase.spc")


# trajes de 1 dia e de festa a preco zero (hoje sao da loja de gemas) e o sorteio coreano de premios
FORA = ("event-costume-cuepy.npc", "event-costume-hopy.npc", "mollydisguises.npc", "eventgirl.npc")


def arquivo(rec):
    if struct.unpack_from("<i", rec, 4)[0] == 0:
        return ""
    return rec[104:168].split(b"\0")[0].decode("latin-1").lower().replace("/", "\\").split("\\")[-1]


def por_novos(data, spc, modo):
    """Acerta o lugar dos que ja estao no mapa e poe os que faltam nos registros vazios."""
    quer = [n for n in NOVOS if n[0] == spc]
    tem = {}
    for i in range(NREC):
        tem.setdefault(arquivo(data[i * REC:(i + 1) * REC]), []).append(i)
    vazios = tem.get("", [])
    modelo = next(i for f, l in tem.items() if f for i in l)
    # o angulo do Refugio e o do Sod_05, como em tools/npc-teste/npc_teste.py
    angulo = struct.unpack_from("<i", data, tem.get("sod_05.npc", [modelo])[0] * REC + 492)[0]
    faltam = 0
    for _, npc, nome, ini, (x, z, h), ang in quer:
        if tem.get(npc):
            i = tem[npc].pop(0)
        else:
            faltam += 1
            if modo != "aplicar":
                continue
            if not vazios:
                sys.exit("ERRO: sem lugar para " + nome + " em " + spc)
            i = vazios.pop(0)
            rec = bytearray(data[modelo * REC:(modelo + 1) * REC])
            for ofs, n, txt in ((8, 32, nome), (40, 64, ini), (104, 64, "GameServer\\npc\\" + npc)):
                rec[ofs:ofs + n] = txt.encode("latin-1").ljust(n, b"\0")
            struct.pack_into("<I", rec, 472, 0)
            data[i * REC:(i + 1) * REC] = rec
        if modo == "aplicar":
            struct.pack_into("<6i", data, i * REC + 476, int(x * 256), int(h * 256), int(z * 256), 0, angulo if ang is None else ang, 0)
    if quer:
        print("%s: %d NPCs novos, %d %s" % (spc, len(quer), faltam, "postos agora" if modo == "aplicar" else "ainda faltam"))


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("aplicar", "estado"):
        sys.exit(__doc__)
    modo, base = sys.argv[1], sys.argv[2]
    backup = sys.argv[3] if len(sys.argv) > 3 else None
    if modo == "aplicar" and not backup:
        sys.exit("ERRO: falta a pasta do backup")
    novos = []
    for spc in MAPAS:
        paths = T.find_all(base, "GameServer", "Field", spc)
        if not paths:
            sys.exit("ERRO: nao achei " + spc)
        for path in paths:
            antes = open(path, "rb").read()
            if len(antes) != REC * NREC:
                sys.exit("ERRO: tamanho estranho em " + path)
            data = bytearray(antes)
            tirados = 0
            antigos = 0
            for i in range(NREC):
                rec = data[i * REC:(i + 1) * REC]
                if is_test(rec):
                    tirados += 1
                    if modo == "aplicar":
                        data[i * REC:(i + 1) * REC] = bytes(REC)
                        continue
                if arquivo(rec) in FORA:
                    antigos += 1
                    if modo == "aplicar":
                        data[i * REC:(i + 1) * REC] = bytes(REC)
                        continue
                for mapa, npc, (x, z, h), ang in LUGARES:
                    if mapa == spc and arquivo(rec) == npc:
                        if modo == "aplicar":
                            struct.pack_into("<6i", data, i * REC + 476, x, h, z, 0, ang, 0)
                        x, h, z = struct.unpack_from("<3i", data, i * REC + 476)
                        print("%s: %s em x %d, z %d, altura %d" % (spc, npc, x // 256, z // 256, h // 256))
            print("%s: %d NPCs de teste %s" % (spc, tirados, "tirados" if modo == "aplicar" else "agora"))
            print("%s: %d NPCs antigos %s" % (spc, antigos, "tirados" if modo == "aplicar" else "agora"))
            por_novos(data, spc, modo)
            if modo == "aplicar" and bytes(data) != antes:
                novos.append((path, bytes(data)))
    # so escreve depois de conferir todos os mapas
    if novos:
        os.makedirs(backup, exist_ok=True)
        for path, _ in novos:
            shutil.copy2(path, os.path.join(backup, os.path.basename(path)))
        for path, data in novos:
            with open(path + ".novo", "wb") as f:
                f.write(data)
            os.replace(path + ".novo", path)


if __name__ == "__main__":
    main()
