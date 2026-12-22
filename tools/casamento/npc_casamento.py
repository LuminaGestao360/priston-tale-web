#!/usr/bin/env python3
r"""Poe o NPC "Sacerdote do Templo" (casamento.md) em Ricarten e Pillai, na praca (Ricarten) e perto da fonte (Pillai).
Usa o mesmo metodo de tools/npc-teste/npc_teste.py (acrescenta um registro nos .spc das cidades).

  python3 npc_casamento.py preparar /opt/priston        baixa GameServer/NPC/casamento.npc
  python3 npc_casamento.py ligar    /opt/priston BACKUP
  python3 npc_casamento.py desligar /opt/priston BACKUP
  python3 npc_casamento.py estado   /opt/priston
"""
import os, sys, importlib.util

here = os.path.dirname(os.path.abspath(__file__))
cand = [os.path.join(here, "npc_teste.py"), os.path.join(here, "..", "npc-teste", "npc_teste.py")]
spec = importlib.util.spec_from_file_location("npc_teste", next(c for c in cand if os.path.exists(c)))
T = importlib.util.module_from_spec(spec)
spec.loader.exec_module(T)

T.NPCS = [("casamento", "Sacerdote do Templo", r"char\npc\MN-006\MN-006.INI")]
T.TOWNS = {
    "Ricarten": ("village-2.ase.spc", [(-157664, -4469040, 52608)]),
    "Pillai": ("pilai.ase.spc", [(434800, 19263376, 138287)]),
}
T.ITEMS = {}


def is_mine(rec):
    import struct
    if struct.unpack_from("<i", rec, 4)[0] == 0:
        return False
    return b"\\casamento.npc" in rec[104:168].split(b"\0")[0].lower()


T.is_test = is_mine
if __name__ == "__main__":
    T.main()
