#!/usr/bin/env python3
"""El aro de cuando la nave recoge una nave holo (petición del usuario del
2026-11-27; no sale ni de MonsterLite ni del GML).

Un cuarto de aro en una celda de 16x16 con el centro del aro en la esquina de
abajo a la derecha (16, 16). El port pinta el aro entero con cuatro sprites
de 2x2 tiles que comparten esos 4 tiles con las cuatro combinaciones de
volteo, así que el aro siempre está cerrado. Para que crezca sin abrirse
(2026-11-28, el usuario lo quiere cerrado y del color de la nave), la hoja
trae HOLORING_RADII cuartos, uno por radio, en fila (una animación de
rescomp, un frame por radio): src/effect.c sube por DMA el que toca a los
mismos 4 tiles (VStream), así que la VRAM sigue siendo de 4 tiles.

Cada píxel se muestrea 4x4 veces: con más de la mitad de cobertura es el
azul de la nave holo (índice 5 de PAL1, 0x0E00, el mismo que su 15), con más
de 1/5 es el azul oscuro (índice 9, 0x0642), que suaviza el borde. La paleta
del PNG se copia de res/sprite/dot.png, como ml_trail.py.

Salida: res/sprite/holo_ring.png, 96x16 indexado (6 frames de 16x16).

uso: python3 tools/ml_holoring.py
"""

import os
import sys

import numpy as np

sys.dont_write_bytecode = True     # que importar ml_icons no deje __pycache__ en tools/
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAL_SRC = os.path.join(REPO, "res", "sprite", "dot.png")
OUT = os.path.join(REPO, "res", "sprite", "holo_ring.png")

HOLORING_RADII = (9, 10, 11, 12, 13, 14)  # radio del trazo de cada frame (src/effect.c)
HALF_W = 0.75           # medio grosor del trazo
SS = 4                  # muestras por lado de píxel
IDX_FULL, IDX_EDGE = 5, 9


def main():
    _, plte = read_png(PAL_SRC)
    idx = np.zeros((16, 16 * len(HOLORING_RADII)), np.int32)
    for f, rad in enumerate(HOLORING_RADII):
        for y in range(16):
            for x in range(16):
                hit = 0
                for sy in range(SS):
                    for sx in range(SS):
                        px = x + (sx + 0.5) / SS
                        py = y + (sy + 0.5) / SS
                        d = np.hypot(16.0 - px, 16.0 - py)
                        if abs(d - rad) <= HALF_W:
                            hit += 1
                cov = hit / float(SS * SS)
                if cov > 0.5:
                    idx[y, f * 16 + x] = IDX_FULL
                elif cov > 0.2:
                    idx[y, f * 16 + x] = IDX_EDGE
    write_png(OUT, idx, plte)
    print("  " + os.path.relpath(OUT, REPO))


if __name__ == "__main__":
    main()
