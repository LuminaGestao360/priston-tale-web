#!/usr/bin/env python3
r"""Poe o Refugio dos Companheiros (pets.md) em Ricarten (Lyra) e em Pillai (Theo), com tres bichos soltos em volta.
Usa o mesmo metodo de tools/npc-teste/npc_teste.py (acrescenta registros nos .spc das cidades). Rodar de novo troca
os que ja estao la, nunca repete.

  python3 npc_pets.py preparar /opt/priston        baixa os GameServer/NPC/refugio-*.npc
  python3 npc_pets.py ligar    /opt/priston BACKUP
  python3 npc_pets.py desligar /opt/priston BACKUP
  python3 npc_pets.py estado   /opt/priston
"""
import importlib.util
import os
import struct
import sys

here = os.path.dirname(os.path.abspath(__file__))
cand = [os.path.join(here, "npc_teste.py"), os.path.join(here, "..", "npc-teste", "npc_teste.py")]
spec = importlib.util.spec_from_file_location("npc_teste", next(c for c in cand if os.path.exists(c)))
T = importlib.util.module_from_spec(spec)
spec.loader.exec_module(T)

LYRA = ("refugio-lyra", "Lyra, Tratadora de Pets", r"char\npc\IceN-02\IceN-02.ini")
THEO = ("refugio-theo", "Theo, Tratador de Pets", r"char\npc\Bcn06\Bcn06.ini")
BICHOS = [
    ("refugio-hopy", "Hopy", r"char\monster\hopy\hopy.ini"),
    ("refugio-kakoa", "Kakoa", r"char\monster\Kakoa\Kakoa.ini"),
    ("refugio-lobo", "Lobo Dourado", r"char\monster\G_Wolverin\Wolverin_A.ini"),
]
# cidade: arquivo, tratador e posicoes (x, z, altura do chao, tirada do modelo do mapa), em unidades do mapa
CIDADES = {
    "Ricarten": ("village-2.ase.spc", LYRA, [(-390, -17430, 205.5), (-452, -17438, 205.5), (-314, -17460, 205.5), (-366, -17368, 205.5)]),
    "Pillai": ("pilai.ase.spc", THEO, [(1950, 75090, 542.5), (1888, 75082, 543.3), (2008, 75068, 540.8), (1974, 75152, 545.6)]),
}


def is_mine(rec):
    return struct.unpack_from("<i", rec, 4)[0] != 0 and b"\\refugio-" in rec[104:168].split(b"\0")[0].lower()


T.is_test = is_mine
T.ITEMS = {}

if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "preparar":
        T.NPCS = [LYRA, THEO] + BICHOS
        T.main()
    else:
        for nome, (arquivo, tratador, pos) in CIDADES.items():
            T.NPCS = [tratador] + BICHOS
            T.TOWNS = {nome: (arquivo, [tuple(int(v * 256) for v in p) for p in pos])}
            T.main()
