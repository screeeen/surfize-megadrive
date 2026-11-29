#!/usr/bin/env python3
"""Pasa los píxeles de un índice de color a otro en una hoja de tiles indexada.

Para dejar libre un índice de la línea de paleta del fondo: el índice 5 de
PAL3 es el color blanco de los rayos de MonsterLite (src/beam.c), y el fondo
de las ruinas sólo usa los índices 1 a 8 (bg2md.py). Se aplica DESPUÉS de
tools/bg2md.py (ver el comando en res/resources.res); src/bg.c pone en el
índice de destino el color que tenía el de origen. Falla si el de destino ya
se usa. Idempotente: si el de origen ya no se usa, no cambia nada.

uso: python3 tools/bg_freeidx.py res/sprite/bg_ruins.png 5 9
"""

import os
import sys

sys.dont_write_bytecode = True     # que importar ml_icons no deje __pycache__ en tools/
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ml_icons import read_png, write_png  # noqa: E402


def main():
    path, src, dst = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    img, plte = read_png(path)
    img = img[:, :, 0]
    if not (img == src).any():
        print("  %s: el índice %d ya no se usa" % (path, src))
        return
    assert not (img == dst).any(), "el índice %d ya se usa" % dst
    img[img == src] = dst
    p = bytearray(plte)
    if len(p) < 3 * (dst + 1):
        p += bytes(3 * (dst + 1) - len(p))
    p[3 * dst:3 * dst + 3] = plte[3 * src:3 * src + 3]
    write_png(path, img, bytes(p))
    print("  %s: índice %d -> %d" % (path, src, dst))


if __name__ == "__main__":
    main()
