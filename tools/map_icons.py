#!/usr/bin/env python3
"""Tiles PROVISIONALES del mapa de la campaña (menú), como el scanner de Solaris.

res/sprite/map_icons.png: 8 px de ancho, tiles apilados:
  0 fondo azul liso
  1-6 las líneas de una casilla: esquina sup. izq., arriba, esquina sup. der.,
      esquina inf. izq., abajo, esquina inf. der. (una línea de 1 px por casilla:
      entre dos casillas quedan 2 px, y la elegida se repinta entera con la
      paleta blanca, sin tocar a las demás)
  7-11 la sombra del cuadro (4 px abajo y a la derecha): arriba-derecha,
      derecha, esquina, abajo-izquierda, abajo
  48-49 la marca de plaga: un punto rojo a la izquierda del icono, repartido en
      dos tiles (arriba y abajo). Van a la VRAM de los iconos de arma, que se
      devuelve al salir del mapa.
  12-47 nueve iconos de 16x16 (4 tiles cada uno, fila a fila), con el dibujo de
      10x10 en el centro y aire alrededor: 0-5 los CampType (refugio, ruinas,
      nido, foso, cautivos, santuario), 6 '?', 7 arena limpia, 8 la nave del jugador (tú), sacada de res/sprite/player.png

uso: python3 tools/map_icons.py [atlas.png]   # atlas ampliado, para mirarlo
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402

DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sprite")
INK = {".": 5, "L": 9, "S": 10, "w": 2, "y": 3, "r": 6, "g": 11, "G": 7, "c": 12, "k": 1}
BLUE = 5
SCAN = 8

GLYPHS = [
    ["...gg...", "..gggg..", ".gggggg.", "gggggggg", ".wwwwww.", ".ww..ww.", ".ww..ww.", ".wwwwww."],
    ["ww....ww", "www..www", ".wwwwww.", "..wwww..", "..wwww..", ".wwwwww.", "www..www", "ww....ww"],
    ["..yyyy..", ".yyyyyy.", ".yyyyyy.", "..yyyy..", "yy....yy", "yyy..yyy", "yyy..yyy", "yy....yy"],
    ["..gggg..", ".gkkkkg.", "gkkkkkkg", "gkkkkkkg", "gkkkkkkg", "gkkkkkkg", ".gkkkkg.", "..gggg.."],
    ["...cc...", "...cc...", "..cccc..", "..cwwc..", ".ccwwcc.", ".cccccc.", "cc.cc.cc", "c..cc..c"],
    ["y..yy..y", "yy.yy.yy", "yyyyyyyy", "yyyyyyyy", "rrrrrrrr", "rrwrrwrr", "rrrrrrrr", "........"],
    ["..wwww..", ".wwwwww.", ".ww..ww.", ".....ww.", "....ww..", "...ww...", "........", "...ww..."],
    ["G..G..G.", "........", ".G..G..G", "........", "G..G..G.", "........", ".G..G..G", "........"],
]


def ship():
    """La nave del juego, mirando arriba (el fotograma 24 de 32 de player.png),
    sin la estela, a 8 x 8 px (se quitan dos filas)."""
    px, _ = read_png(os.path.join(DIR, "player.png"))
    f = px.reshape(-1, 24, 24)[24][8:18, 8:16][[0, 1, 2, 3, 5, 6, 8, 9]]
    return f.astype(np.int32)


def icon(rows):
    c = np.full((16, 16), BLUE, np.int32)
    c[0, :] = c[15, :] = INK["L"]
    if isinstance(rows, np.ndarray):
        for y in range(8):
            for x in range(8):
                if rows[y, x]:
                    c[4 + y, 4 + x] = rows[y, x]
        return c
    for y, row in enumerate(rows):
        assert len(row) == 8, row
        for x, ch in enumerate(row):
            if ch != ".":
                c[4 + y, 4 + x] = INK[ch]
    return c


def scan(a):
    """Líneas de barrido de pantalla antigua: el fondo, una fila sí y otra no, en
    un azul más oscuro (color 8)."""
    a = a.copy()
    a[1::2][a[1::2] == BLUE] = SCAN
    return a


def shared():
    def t(left=0, right=0, top=0, bottom=0, shadow=None):
        a = np.full((8, 8), BLUE, np.int32)
        if left: a[:, 0] = INK["L"]
        if right: a[:, 7] = INK["L"]
        if top: a[0, :] = INK["L"]
        if bottom: a[7, :] = INK["L"]
        if shadow:
            x0, x1, y0, y1 = shadow
            a[y0:y1, x0:x1] = INK["S"]
        return a
    return [t(), t(left=1, top=1), t(top=1), t(right=1, top=1),
            t(left=1, bottom=1), t(bottom=1), t(right=1, bottom=1),
            t(shadow=(0, 4, 4, 8)), t(shadow=(0, 4, 0, 8)), t(shadow=(0, 4, 0, 4)),
            t(shadow=(4, 8, 0, 4)), t(shadow=(0, 8, 0, 4))]


def plague():
    """Un punto rojo de 6 px entre las líneas de la casilla, a la izquierda del
    icono: media mitad en el tile de arriba y media en el de abajo."""
    rows = [(3, 5), (2, 6), (1, 7), (1, 7), (2, 6), (3, 5)]
    top = np.full((8, 8), BLUE, np.int32)
    bot = np.full((8, 8), BLUE, np.int32)
    top[0, :] = bot[7, :] = INK["L"]
    for k, (a, b) in enumerate(rows):
        y = 5 + k
        (top if y < 8 else bot)[y % 8, a:b] = INK["r"]
    return [top, bot]


def main():
    _, plte = read_png(os.path.join(DIR, "projectiles.png"))
    icons = [icon(g) for g in GLYPHS] + [icon(ship())]
    tiles = shared()
    for i in icons:
        tiles += [i[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] for ty in range(2) for tx in range(2)]
    tiles += plague()
    # Sin líneas de barrido (el usuario las quitó, 2026-12-06): para volver a
    # ponerlas, tiles = [scan(x) for x in tiles].
    write_png(os.path.join(DIR, "map_icons.png"), np.concatenate(tiles).astype(np.int32), plte)
    if len(sys.argv) > 1:
        atlas = np.concatenate(icons, axis=1)
        write_png(sys.argv[1], np.repeat(np.repeat(atlas, 4, 0), 4, 1).astype(np.int32), plte)
    print("res/sprite/map_icons.png: %d tiles" % len(tiles))


if __name__ == "__main__":
    main()
