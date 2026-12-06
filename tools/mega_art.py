#!/usr/bin/env python3
"""La bala del regalo MEGA: el WBLOCK a lo grande (64 px, unas 2,7 veces).
PROVISIONAL, dibujada con los colores del WBLOCK.

Sólo se guarda el cuarto de arriba a la izquierda (32x32) de tres formas:
avanzando en horizontal, en vertical y en diagonal; los otros tres cuartos
son sus volteos. La hoja es una columna de tiles en el orden en que los lee
un sprite de 4x4 (por columnas): TILESET sin optimizar.

uso: python3 tools/mega_art.py
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sprite")
FILL, EDGE, BORDER = 2, 11, 3


def shape(inside):
    """Cuarto superior izquierdo de la forma inside(dx, dy), centrada."""
    y, x = np.mgrid[0:64, 0:64]
    m = inside(np.abs(x - 31.5), np.abs(y - 31.5))
    core = m.copy()
    out = np.where(m, EDGE, 0)
    for _ in range(BORDER):
        p = np.pad(core, 1)
        core = core & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    out[core] = FILL
    return out[:32, :32]


def main():
    _, plte = read_png(os.path.join(DIR, "projectiles.png"))
    quads = [shape(lambda a, b: (a <= 32) & (b <= 27)),
             shape(lambda a, b: (a <= 27) & (b <= 32)),
             shape(lambda a, b: (a <= 32) & (b <= 32) & (a + b <= 39))]
    tiles = [q[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8]
             for q in quads for tx in range(4) for ty in range(4)]
    write_png(os.path.join(DIR, "mega.png"), np.concatenate(tiles).astype(np.int32), plte)
    print("bala MEGA en res/sprite/mega.png (%d tiles)" % len(tiles))


if __name__ == "__main__":
    main()
