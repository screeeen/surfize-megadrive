#!/usr/bin/env python3
"""Los tramos de los rayos de MonsterLite (power-up DELAYED RAYS).

RayoScr.Update (S/RayoScr.cs:43-58) pone cada frame un LineRenderer de 9
vértices: el 0 en la nave, el 8 en el objetivo y los 7 de en medio en
Lerp(nave, objetivo, i / 8) con ruido de +-0,4 u (+-8 px). O sea, 8 trozos
de recta de unos L / 8 px cada uno, quebrados al azar: un relámpago.

El VDP no dibuja líneas. Cada trozo se pinta con los mismos tramos de puntos
que las líneas a las naves holo (tools/ml_lineseg.py, res/sprite/lineseg.png):
no hace falta ni un tile más. La diferencia con aquellas es la escala: un
trozo de rayo mide de 0 a ~70 px (L / 8 más el ruido), y la tabla de las
líneas, pensada para líneas largas, no pone ningún tramo si la línea es más
corta que uno (15-30 px). Aquí cada trozo lleva de 1 a 3 tramos, centrados en
su punto medio, y las direcciones de 0 y 90 grados pueden usar además MEDIO
tramo (el 32x8 y el 8x32 de lineseg.png enseñados como 16x8 y 8x16: el VDP lee
los tiles por columnas, así que son sus 5 primeros puntos), para no pasarse
el doble en los trozos cortos.

Salida: res/rayseg_tab.h. Para cada |dx|, |dy| de un trozo en celdas de
RAYSEG_CELL px (0 a RAYSEG_Q - 1; lo que se pase se queda en la última), la
lista de tramos con la esquina de arriba a la izquierda de cada sprite
respecto al vértice de salida, en el mismo formato de 16 bytes que
lineSegRec (ver tools/ml_lineseg.py): la consola sólo suma dos palabras
largas por tramo (src/beam_ray_a.s, Beam_rayDraw, y su versión en C en
src/beam.c). raySegCell[celda] = primer tramo * 4 + cuántos (0 a 3): una
sola lectura por trozo.

uso: python3 tools/ml_rayseg.py
"""

import math
import os
import sys

sys.dont_write_bytecode = True     # que importar ml_lineseg no deje __pycache__ en tools/
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_lineseg import SEGS, carray, words32  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TAB = os.path.join(REPO, "res", "rayseg_tab.h")

CELL = 4                # px por celda
Q = 16                  # celdas por eje: trozos de hasta 63 px sin recortar
LMIN = 6                # un trozo más corto que esto no lleva tramo
MAXU = 3                # tramos por trozo como mucho


def tile_offsets():
    off, k = [], 0
    for sx, sy, cw, ch, *_ in SEGS:
        off.append(k)
        k += cw * ch
    return off


def units_for(d, length):
    """Los tramos de un trozo de 'length' px en la dirección d: lista de
    (celdas de ancho, celdas de alto, avance en px)."""
    sx, sy, cw, ch, n, *_ = SEGS[d]
    step = math.hypot(sx, sy)
    full = (cw, ch, n * step)
    if cw == 4 or ch == 4:
        # 0 y 90 grados: el tramo entero (10 puntos) o medio (5).
        half = ((2, 1) if cw == 4 else (1, 2)) + ((n // 2) * step,)
        combos = [[half], [full], [full, half], [full, full], [full, full, half]]
    else:
        combos = [[full] * m for m in range(1, MAXU + 1)]
    combos = [c for c in combos if len(c) <= MAXU]
    return min(combos, key=lambda c: (abs(sum(u[2] for u in c) - length), len(c)))


def table():
    angles = [math.atan2(sy, sx) for sx, sy, *_ in SEGS]
    toff = tile_offsets()
    idx, rec = [0], []
    count = 0
    for qy in range(Q):
        for qx in range(Q):
            ax, ay = qx * CELL + CELL / 2, qy * CELL + CELL / 2
            length = math.hypot(ax, ay)
            if length >= LMIN:
                ang = math.atan2(ay, ax)
                d = min(range(7), key=lambda i: abs(angles[i] - ang))
                ox, oy = SEGS[d][5], SEGS[d][6]
                units = units_for(d, length)
                total = sum(u[2] for u in units)
                ux, uy = ax / length, ay / length
                t = (length - total) / 2
                for cw, ch, adv in units:
                    # el centro del primer punto, apoyado en la recta
                    a = int(round(ux * t - (ox + 1)))
                    b = int(round(uy * t - (oy + 1)))
                    w, h = cw * 8, ch * 8
                    size = ((cw - 1) << 2) | (ch - 1)
                    rec += words32(b * 65536 + size * 256)
                    rec += words32((-b - h + 1) * 65536 + size * 256)
                    rec += words32(toff[d] * 65536 + a)
                    rec += words32(toff[d] * 65536 + (-a - w + 1))
                    t += adv
                    count += 1
            idx.append(count)
    return idx, rec


def main():
    idx, rec = table()
    maxc = max(idx[i + 1] - idx[i] for i in range(len(idx) - 1))
    assert maxc <= 3 and idx[-1] * 4 < 32768
    cells = [(idx[i] << 2) | (idx[i + 1] - idx[i]) for i in range(len(idx) - 1)]
    with open(TAB, "w") as f:
        f.write("// Generado por tools/ml_rayseg.py: no editar a mano.\n")
        f.write("// Los tramos de los trozos de los rayos (ver el script). Sólo la incluye\n")
        f.write("// src/beam.c; las lee src/beam_ray_a.s, así que no son static.\n")
        f.write("#ifndef _RAYSEG_TAB_H_\n#define _RAYSEG_TAB_H_\n\n")
        f.write("#define RAYSEG_CELL_SHIFT %d\n#define RAYSEG_Q_SHIFT %d\n#define RAYSEG_Q %d\n"
                % (CELL.bit_length() - 1, Q.bit_length() - 1, Q))
        f.write("#define RAYSEG_MAXC %d\n#define RAYSEG_CNT_MASK 3\n\n" % maxc)
        f.write("// Cada celda (qy * RAYSEG_Q + qx): primer tramo * 4 + cuántos.\n")
        f.write(carray("u16", "raySegCell", cells, static=False))
        f.write("\n// Cada tramo, 16 bytes (8 palabras), como lineSegRec: ver tools/ml_lineseg.py.\n")
        f.write(carray("u16", "raySegRec", rec, 16, static=False))
        f.write("\n#endif\n")
    print("  %s: %d celdas, %d tramos (hasta %d por celda), %d bytes de ROM" % (
        os.path.relpath(TAB, REPO), len(cells), idx[-1], maxc, 2 * len(cells) + 2 * len(rec)))


if __name__ == "__main__":
    main()
