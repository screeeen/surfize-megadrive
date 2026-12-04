#!/usr/bin/env python3
"""La fuente de texto del juego: sFont2 del GML a 8x8, en vez de la de SGDK
(petición del usuario del 2026-12-04).

res/font_src/font16.png (los 96 glifos de sFont2 desde el espacio, 16 por
fila, a 16 px) es una fuente de 8x8 doblada: se toma un píxel de cada 2x2 sin
perder nada (salvo en '@', el ©). Los signos que sFont2 no trae van dibujados
aquí (DRAWN), con el mismo trazo.

Salida: res/sprite/font8.png, en el índice 15 (como la fuente que sustituye).

uso: python3 tools/ml_font8.py
"""
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ml_icons import read_png, write_png  # noqa: E402

SRC = os.path.join(HERE, "..", "res", "font_src", "font16.png")
OUT = os.path.join(HERE, "..", "res", "sprite", "font8.png")
INK = 15

# 7 filas de 7; la octava queda libre para la sombra
DRAWN = {
    "#": ".##.##. ####### .##.##. .##.##. .##.##. ####### .##.##.",
    "$": "..##... .#####. ##..... .####.. ....##. #####.. ..##...",
    "%": ".#...#. #.#.##. .#.##.. ..##... .##.#.. ##.#.#. #...#..",
    "&": ".###... ##.##.. .###... .###.#. ##.###. ##..##. .###.#.",
    "'": "..##... ..##... .##.... ....... ....... ....... .......",
    "(": "...##.. ..##... .##.... .##.... .##.... ..##... ...##..",
    ")": ".##.... ..##... ...##.. ...##.. ...##.. ..##... .##....",
    "+": "....... ..##... ..##... ###### ..##... ..##... .......",
    "/": "......# .....## ....##. ...##.. ..##... .##.... ##.....",
    ":": "....... ..##... ..##... ....... ..##... ..##... .......",
    ">": ".##.... ..##... ...##.. ....##. ...##.. ..##... .##....",
    "[": ".####.. .##.... .##.... .##.... .##.... .##.... .####..",
    "\\": "#...... ##..... .##.... ..##... ...##.. ....##. .....##",
    "]": ".####.. ...##.. ...##.. ...##.. ...##.. ...##.. .####..",
    "^": "..##... .####.. ##..##. ....... ....... ....... .......",
    "_": "....... ....... ....... ....... ....... ....... #######",
    "`": ".##.... ..##... ....... ....... ....... ....... .......",
    "{": "...###. ..##... ..##... .##.... ..##... ..##... ...###.",
    "|": "..##... ..##... ..##... ..##... ..##... ..##... ..##...",
    "}": ".###... ...##.. ...##.. ....##. ...##.. ...##.. .###...",
}


def main():
    a, plte = read_png(SRC)
    if a.ndim == 3:
        a = a[:, :, 0]
    assert a.shape == (96, 256)
    font = (a[0::2, 0::2] > 0).copy()           # 48 x 128
    for ch, art in DRAWN.items():
        i = ord(ch) - 32
        cell = font[(i // 16) * 8:(i // 16) * 8 + 8, (i % 16) * 8:(i % 16) * 8 + 8]
        # en el sitio de '^', sFont2 repite la estrella; la tienda lo usa de
        # flecha bajo el arma elegida
        assert ch == "^" or not cell.any(), "sFont2 ya trae %r" % ch
        cell[:] = False
        for y, row in enumerate(art.split()):
            for x, v in enumerate(row):
                cell[y, x] = v == "#"
    pal = bytearray(48)
    pal[3 * INK:3 * INK + 3] = b"\xff\xff\xff"
    write_png(OUT, np.where(font, INK, 0).astype(np.uint8), bytes(pal))
    print("  %s: 96 glifos, %d dibujados" % (os.path.basename(OUT), len(DRAWN)))


if __name__ == "__main__":
    main()
