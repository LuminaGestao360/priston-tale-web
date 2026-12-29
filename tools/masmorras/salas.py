#!/usr/bin/env python3
"""Finds the rooms of the closed dungeons (lines "sala" of Masmorras.txt; see masmorras.md).

usage: salas.py STAGE.smd [--n 6] [--near X,Z] [--skip Y,Y] [--png out.png]

Reads the walkable floor of a stage file and prints open, connected, single-floor spots, as "x z radius".
The server only needs a centre and a radius: the group is warped there and kept inside.
Some maps have a flat walkable plane under the void between the corridors (dun-3 at 213, dun-4 at 126 and 132):
leave it out with --skip, or a room falls in the dark outside the map. Look at each room in the game.
"""
import argparse
import struct
import sys

import numpy as np

HEAD = 0x22C
ST_NV, ST_NF = HEAD + 0x40260 - 0x22C, HEAD + 0x40264 - 0x22C
ST_RECT, ST_MATGRP = 0x40290, 0x402A0
MATGRP_SIZE, MAT_SIZE = 88, 320
CELL = 16                               # world units per grid cell


def load(path):
    b = open(path, 'rb').read()
    i32 = lambda o: struct.unpack_from('<i', b, o)[0]
    old = b[:23] == b'SMD Stage data Ver 0.72'
    nv, nf, nmat = i32(ST_NV), i32(ST_NF), i32(ST_MATGRP + 8)
    off, walk = ST_MATGRP + MATGRP_SIZE, []
    for _ in range(nmat):
        walk.append(bool(i32(off + 42 * 4) & 1))
        inuse = i32(off)
        off += MAT_SIZE
        if inuse:
            off += 4 + i32(off)
    v = np.frombuffer(b, '<i4', nv * 7, off).reshape(nv, 7)[:, 2:5] / 256.0
    size = 28 if old else 36
    raw = np.frombuffer(b, np.uint8, nf * size, off + nv * 28).reshape(nf, size)
    vi = raw[:, 8:16].copy().view('<u2') if old else raw[:, 8:24].copy().view('<u4')
    vi = vi.reshape(nf, 4).astype(np.int64)
    walk = np.array(walk + [False])
    ok = walk[np.minimum(vi[:, 3], nmat)] & (vi[:, :3].max(1) < nv)
    return v[vi[ok][:, :3]]             # n x 3 corners x (x, y, z)


def floor(tri):
    """Highest and lowest walkable height of each cell, and which cells hold a wall."""
    lo, hi = tri.min((0, 1)), tri.max((0, 1))
    ox, oz = lo[0], lo[2]
    w, h = int((hi[0] - ox) / CELL) + 2, int((hi[2] - oz) / CELL) + 2
    top, low = np.full((w, h), -1e9), np.full((w, h), 1e9)
    wall = np.zeros((w, h), bool)
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    up = -n[:, 1] / (np.linalg.norm(n, axis=1) + 1e-9)    # floors point down in these files
    for t, u in zip(tri, up):
        a = (t[:, [0, 2]] - (ox, oz)) / CELL
        x0, z0 = np.floor(a.min(0)).astype(int)
        x1, z1 = np.floor(a.max(0)).astype(int)
        if u < -.6:                     # a ceiling
            continue
        if u < .6:                      # steep: the cells its edges cross are blocked
            for p, q in ((0, 1), (1, 2), (2, 0)):
                for k in np.linspace(0, 1, int(np.abs(a[p] - a[q]).max() * 2) + 2):
                    c = np.floor(a[p] + (a[q] - a[p]) * k).astype(int)
                    if np.ptp(t[:, 1]) > 25:
                        wall[c[0], c[1]] = True
            continue
        gx, gz = np.meshgrid(np.arange(x0, x1 + 1), np.arange(z0, z1 + 1), indexing='ij')
        (ax, az), (bx, bz), (cx, cz) = a
        d = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz)
        if abs(d) < 1e-9:
            continue
        px, pz = gx + .5, gz + .5
        w0 = ((bz - cz) * (px - cx) + (cx - bx) * (pz - cz)) / d
        w1 = ((cz - az) * (px - cx) + (ax - cx) * (pz - cz)) / d
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        y = w0 * t[0, 1] + w1 * t[1, 1] + w2 * t[2, 1]
        gx, gz, y = gx[m], gz[m], y[m]
        np.maximum.at(top, (gx, gz), y)
        np.minimum.at(low, (gx, gz), y)
    return ox, oz, top, low, wall


def reach(top, good, c, r):
    """Cells joined to c by walking, no farther than r cells."""
    seen, stack = {c}, [c]
    while stack:
        x, z = stack.pop()
        for q in ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1)):
            if q in seen or (q[0] - c[0]) ** 2 + (q[1] - c[1]) ** 2 > r * r:
                continue
            if 0 <= q[0] < top.shape[0] and 0 <= q[1] < top.shape[1] and good[q] and abs(top[q] - top[x, z]) < CELL * .9:
                seen.add(q)
                stack.append(q)
    return seen


def rooms(path, want, radius, near=None, gap=2.2, skip=()):
    ox, oz, top, low, wall = floor(load(path))
    good = (top > -1e8) & (top - low < 40) & ~wall
    for y in skip:
        good &= abs(top - y) > 3
    # clearance: how many cells to the nearest bad one (city block, two passes are plenty)
    d = np.where(good, 9999, 0)
    for _ in range(int(radius / CELL) + 2):
        p = np.pad(d, 1)
        d = np.minimum(d, 1 + np.minimum.reduce([p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]]))
    r = int(radius / CELL)
    cand = np.argwhere(d >= 4)
    if near:
        q = np.array([(near[0] - ox) / CELL, (near[1] - oz) / CELL])
        cand = cand[((cand - q) ** 2).sum(1) < (near[2] / CELL) ** 2]
    cand = cand[(cand[:, 0] % 6 == 0) & (cand[:, 1] % 6 == 0)]
    scored = []
    for x, z in cand:
        s = reach(top, good, (x, z), r)
        scored.append((len(s) / (3.1416 * r * r), min(int(d[x, z]), r), x, z))
    scored.sort(key=lambda s: -(s[0] + .3 * s[1] / r))
    out = []
    for fill, clear, x, z in scored:
        if fill < .3:
            continue
        if all((x - a) ** 2 + (z - b) ** 2 > (gap * r) ** 2 for _, _, a, b in out):
            out.append((fill, clear, x, z))
        if len(out) >= want:
            break
    return ox, oz, top, good, out


def main():
    a = argparse.ArgumentParser()
    a.add_argument('stage')
    a.add_argument('--n', type=int, default=8)
    a.add_argument('--radius', type=int, default=420)
    a.add_argument('--near', help='x,z,distance')
    a.add_argument('--skip', help='heights of a plane under the void')
    a.add_argument('--png')
    a = a.parse_args()
    near = tuple(float(v) for v in a.near.split(',')) if a.near else None
    ox, oz, top, good, out = rooms(a.stage, a.n, a.radius, near, skip=[float(v) for v in a.skip.split(',')] if a.skip else ())
    for fill, clear, x, z in out:
        print(f'{int(ox + (x + .5) * CELL)} {int(oz + (z + .5) * CELL)} floor {fill:.0%} clear {clear * CELL} y {top[x, z]:.0f}')
    if a.png:
        from PIL import Image, ImageDraw
        t = np.where(top > -1e8, top, np.nan)
        lo, hi = np.nanmin(t), np.nanmax(t)
        g = np.nan_to_num((t - lo) / (hi - lo + 1) * 150 + 90).astype(np.uint8)
        im = Image.fromarray(np.dstack([np.where((g > 0) & ~good, 255, g), g, g]).transpose(1, 0, 2)[::-1])
        dr = ImageDraw.Draw(im)
        for i, (_, _, x, z) in enumerate(out):
            r, zz = a.radius / CELL, top.shape[1] - 1 - z
            dr.ellipse([x - r, zz - r, x + r, zz + r], outline=(0, 255, 0))
            dr.text((x, zz), str(i + 1), fill=(255, 255, 0))
        im.save(a.png)


if __name__ == '__main__':
    sys.exit(main())
