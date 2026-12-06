#!/usr/bin/env python3
"""Arte PROVISIONAL de la campaña (docs/PLAN_CAMPANA.md), hasta que haya el
del usuario.

- Los enemigos nuevos son la araña recoloreada: se conserva su contorno negro
  (y por tanto sus recortes, spiderOffX/Y) y el interior pasa a un color de la
  paleta de sprites (PAL1).
- foe_spit.png: la bala de la Escupidora, un solo frame de 16x16.
- queen.png: la Reina, la araña a 24x24 (8 rotaciones x 2 frames).
- gift.png: la mina y el disco del bumerán, de 8x8 (casi no queda VRAM).

uso: python3 tools/camp_art.py
"""

import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sprite")
CELL = 16

# nombre: color del interior (índice de PAL1)
FOES = {"mole": 14, "hopper": 12, "mother": 6, "spitter": 13}


def interior(mask):
    p = np.pad(mask, 1)
    return mask & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]


def recolor(sheet, color):
    out = sheet.copy()
    for y in range(0, sheet.shape[0], CELL):
        for x in range(0, sheet.shape[1], CELL):
            cell = out[y:y + CELL, x:x + CELL]
            cell[interior(cell != 0)] = color
    return out


def disc(size, radius, fill, edge, hole=0):
    y, x = np.mgrid[0:size, 0:size]
    d = np.hypot(x - (size - 1) / 2, y - (size - 1) / 2)
    c = np.zeros((size, size), np.int32)
    c[d <= radius] = edge
    c[d <= radius - 1.2] = fill
    if hole:
        c[d <= hole] = 0
    return c


def main():
    src, plte = read_png(os.path.join(DIR, "spider.png"))
    src = src.reshape(src.shape[0], src.shape[1]).astype(np.int32)

    for name, color in FOES.items():
        write_png(os.path.join(DIR, "foe_%s.png" % name), recolor(src, color), plte)

    # La bala de la Escupidora: anillos negro, rojo, amarillo y centro blanco.
    y, x = np.mgrid[0:CELL, 0:CELL]
    d = np.hypot(x - 7.5, y - 7.5)
    spit = np.zeros((CELL, CELL), np.int32)
    for radius, color in ((7.9, 1), (6.9, 6), (4.9, 3), (2.6, 2)):
        spit[d <= radius] = color
    write_png(os.path.join(DIR, "foe_spit.png"), spit, plte)

    queen = np.zeros((8 * 24, 2 * 24), np.int32)
    for rot in range(8):
        for k, fr in enumerate((0, 4)):
            c = src[rot * CELL:(rot + 1) * CELL, fr * CELL:(fr + 1) * CELL]
            idx = (np.arange(24) * CELL) // 24
            big = c[idx][:, idx]
            big[interior(interior(big != 0))] = 6
            queen[rot * 24:(rot + 1) * 24, k * 24:(k + 1) * 24] = big
    write_png(os.path.join(DIR, "queen.png"), queen, plte)

    gift = np.concatenate([disc(8, 3.6, 6, 11), disc(8, 3.9, 12, 2, hole=1)], axis=1)
    write_png(os.path.join(DIR, "gift.png"), gift, plte)
    print("arte provisional de la campaña en res/sprite")


if __name__ == "__main__":
    main()
