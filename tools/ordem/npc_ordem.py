#!/usr/bin/env python3
r"""Poe o NPC "Mestre das Ordens" em Ricarten e Pillai (ao lado dos Mestres de Habilidade: Berkan em Ricarten, Raymon em Pillai).
Usa o mesmo metodo de tools/npc-teste/npc_teste.py (acrescenta um registro nos .spc das cidades).

  python3 npc_ordem.py preparar /opt/priston        baixa GameServer/NPC/ordens.npc
  python3 npc_ordem.py ligar    /opt/priston BACKUP
  python3 npc_ordem.py desligar /opt/priston BACKUP
  python3 npc_ordem.py estado   /opt/priston
"""
import os, sys, importlib.util

here = os.path.dirname(os.path.abspath(__file__))
cand = [os.path.join(here, "npc_teste.py"), os.path.join(here, "..", "npc-teste", "npc_teste.py")]
spec = importlib.util.spec_from_file_location("npc_teste", next(c for c in cand if os.path.exists(c)))
T = importlib.util.module_from_spec(spec)
spec.loader.exec_module(T)

T.NPCS = [("ordens", "Mestre das Ordens", r"char\npc\MN-012\MN-012.INI")]
T.TOWNS = {
    "Ricarten": ("village-2.ase.spc", [(649600, -4839680, 83812)]),
    "Pillai": ("pilai.ase.spc", [(801426, 19321137, 144102)]),
}
T.ITEMS = {}


def is_mine(rec):
    import struct
    if struct.unpack_from("<i", rec, 4)[0] == 0:
        return False
    return b"\\ordens.npc" in rec[104:168].split(b"\0")[0].lower()


T.is_test = is_mine
if __name__ == "__main__":
    T.main()
