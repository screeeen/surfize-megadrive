#!/usr/bin/env python3
"""Iconos PROVISIONALES de los regalos de la caja sorpresa: la caja enseña
en el suelo lo que lleva dentro.

res/sprite/gift_icons.png: 16x16 por icono, en el orden de GiftId
(inc/gifts.h), como una columna de tiles por columnas (lo que lee un sprite
de 2x2): TILESET sin optimizar.

uso: python3 tools/gift_icons.py [atlas.png]   # atlas ampliado, para la web
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sprite")

# Colores de PAL1
INK = {".": 8, "w": 2, "y": 3, "b": 5, "r": 6, "g": 11, "G": 7, "c": 12, "k": 1}

# El dibujo de dentro del marco, 12x12.
ICONS = [
    ("ICE", "c", [          # copo de nieve
        ".....cc.....", ".c...cc...c.", "..c..cc..c..", "...c.cc.c...",
        "....cwwc....", "cccccwwccccc", "cccccwwccccc", "....cwwc....",
        "...c.cc.c...", "..c..cc..c..", ".c...cc...c.", ".....cc....."]),
    ("SHIELD", "b", [       # escudo
        "............", ".wwwwwwwwww.", ".wbbbbwbbbw.", ".wbbbbwbbbw.",
        ".wbwwwwwwbw.", ".wbbbbwbbbw.", ".wbbbbwbbbw.", "..wbbbwbbw..",
        "..wbbbwbbw..", "...wbbbbw...", "....wbbw....", ".....ww....."]),
    ("MAGNET", "r", [       # imán de herradura
        "............", "...rrrrrr...", "..rrrrrrrr..", ".rrrr..rrrr.",
        ".rrr....rrr.", ".rrr....rrr.", ".rrr....rrr.", ".rrr....rrr.",
        ".ggg....ggg.", ".www....www.", "............", "............"]),
    ("MINES", "g", [        # mina
        ".....gg.....", ".g...gg...g.", "..g.gggg.g..", "...gGGGGg...",
        "..gGGrrGGg..", "gggGrrrrGggg", "gggGrrrrGggg", "..gGGrrGGg..",
        "...gGGGGg...", "..g.gggg.g..", ".g...gg...g.", ".....gg....."]),
    ("BOOMERANG", "y", [    # bumerán
        "............", "..yyy.......", "..yyyy......", "...yyyy.....",
        "....yyyy....", ".....yyyy...", ".....yyyy...", "....yyyy....",
        "...yyyy.....", "..yyyy......", "..yyy.......", "............"]),
    ("CHAIN", "y", [        # balas en fila, deprisa
        "............", "....ww..ww..", "yyy.ww..ww..", "............",
        "..ww..ww....", "yyww..ww....", "..........ww", "....ww..y.ww",
        "yyy.ww......", "............", "..ww..ww....", "yyww..ww...."]),
    ("MEGA", "w", [         # el bloque gigante y su estallido
        "y....y.....y", ".y...y....y.", "..wwwwwwww..", "..wwwwwwww..",
        "..wwwwwwww..", "yywwwwwwwwyy", "..wwwwwwww..", "..wwwwwwww..",
        "..wwwwwwww..", "..wwwwwwww..", ".y...y....y.", "y....y.....y"]),
]


def icon(edge, rows):
    """Marco de 16x16 del color 'edge', redondeado, con el dibujo dentro."""
    c = np.full((16, 16), INK["."], np.int32)
    c[0, :] = c[15, :] = c[:, 0] = c[:, 15] = INK["k"]
    c[1, 1:15] = c[14, 1:15] = c[1:15, 1] = c[1:15, 14] = INK[edge]
    for y, x in ((0, 0), (0, 15), (15, 0), (15, 15)):
        c[y, x] = 0
    for y, x in ((1, 1), (1, 14), (14, 1), (14, 14)):
        c[y, x] = INK["k"]
    for y, row in enumerate(rows):
        assert len(row) == 12, row
        for x, ch in enumerate(row):
            if ch != ".":
                c[2 + y, 2 + x] = INK[ch]
    return c


def main():
    _, plte = read_png(os.path.join(DIR, "projectiles.png"))
    icons = [icon(edge, rows) for _, edge, rows in ICONS]
    tiles = [i[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8]
             for i in icons for tx in range(2) for ty in range(2)]
    write_png(os.path.join(DIR, "gift_icons.png"), np.concatenate(tiles).astype(np.int32), plte)
    if len(sys.argv) > 1:
        atlas = np.concatenate(icons, axis=1)
        write_png(sys.argv[1], np.repeat(np.repeat(atlas, 3, 0), 3, 1).astype(np.int32), plte)
    print("iconos de los regalos en res/sprite/gift_icons.png")


if __name__ == "__main__":
    main()
