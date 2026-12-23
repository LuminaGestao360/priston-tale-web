"""Mapa da Arena do PVP (campo 94): o Rival Ground do Torneio deslocado para uma parte vazia do mundo, com as mesmas
texturas. Assim o duelo e a Arena funcionam a qualquer hora, sem encontrar quem esta no Torneio. Ver pvp.md.

  python3 tools/pvp/arena.py
"""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, '[project]', 'src', 'web'))
import port_old_maps as p      # noqa: E402

DX = 131072         # multiplo de 16384 (a grade de colisao da a volta)


class Iguais:
    """As texturas ficam com o nome que ja tem."""
    def resolve(self, name):
        return name


def main():
    data, info, _ = p.port_stage(os.path.join(ROOT, 'data', 'Field', 'R_Ground', 'R_Ground.smd'), DX, 0, Iguais())
    for out in (os.path.join(ROOT, 'data'), os.path.join(ROOT, '[project]', 'dist', 'server')):
        open(os.path.join(out, 'Field', 'R_Ground', 'R_Ground2.smd'), 'wb').write(data)
    print(len(data), 'bytes', info['rect'])


if __name__ == '__main__':
    main()
