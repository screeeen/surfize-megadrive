#!/usr/bin/env python3
"""El doctor del game over, desde res/sprite/doctor.jpeg (arte del usuario).

La imagen trae 5 cuadros cuadrados en fila. Aquí no se dibuja ni se retoca
nada: cada cuadro se reduce a SIZE x SIZE y sus colores se llevan a los niveles
del VDP. Ver main() para la reducción.

Salen res/sprite/doctor.png (los tiles) y res/doctor_art.h (paleta y mapa). El
fondo liso que rodea la figura sale transparente (petición del usuario); las
celdas que no tienen figura en ningún cuadro no se pintan.

Los colores van a la línea 0 (la de la fuente), en índices que nadie usa:
1-4 y 6-11; el negro es el 12 (la sombra de la fuente).

uso: python3 tools/ml_doctor.py
"""
import os
import subprocess
import sys

import numpy as np

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ml_icons import write_png  # noqa: E402

SRC = os.path.join(HERE, "..", "res", "sprite", "doctor.jpeg")
OUT = os.path.join(HERE, "..", "res", "sprite", "doctor.png")
HDR = os.path.join(HERE, "..", "res", "doctor_art.h")
FRAMES = 5
SIDE = 14                       # tiles de lado
SIZE = SIDE * 8
SLOTS = 128                     # tiles por cuadro que caben (src/menu.c), sin el liso
IDX = [1, 2, 3, 4, 6, 7, 8, 9, 10, 11]
BLACK = 12
LEV = np.array([0, 36, 73, 109, 146, 182, 219, 255])


def main():
    info = subprocess.run(["magick", SRC, "-format", "%w %h", "info:"],
                          capture_output=True, check=True).stdout.split()
    w, h = int(info[0]), int(info[1])
    assert w == FRAMES * h, "se esperaban %d cuadros cuadrados en fila" % FRAMES
    raw = subprocess.run(["magick", SRC, "-depth", "8", "RGB:-"],
                         capture_output=True, check=True).stdout
    rgb = np.frombuffer(raw, np.uint8).reshape(h, w, 3).astype(np.int32)
    # Reducción: cada píxel de salida sale de su celda de origen; negro si el
    # contorno ocupa el 40 % o más, y si no la MEDIANA del resto, que quita el
    # ruido del JPEG sin inventar bordes. El fondo liso, a un solo color.
    ground = rgb[5, 5].copy()
    flat = np.abs(rgb - ground).sum(-1) < 24
    # fondo: lo liso que toca el borde (lo oscuro de DENTRO de la figura no)
    back = np.zeros_like(flat)
    for f in range(FRAMES):
        m = flat[:, f * h:(f + 1) * h]
        b = np.zeros_like(m)
        b[0, :] = m[0, :]
        b[:, 0] = m[:, 0]
        b[:, -1] = m[:, -1]
        while True:
            g = b.copy()
            g[1:] |= b[:-1]
            g[:-1] |= b[1:]
            g[:, 1:] |= b[:, :-1]
            g[:, :-1] |= b[:, 1:]
            g &= m
            if (g == b).all():
                break
            b = g
        back[:, f * h:(f + 1) * h] = b
    # Los cuadros del JPEG no están calados: la figura baila 1-3 px de origen
    # entre uno y otro. Se mide el desplazamiento de cada uno contra el primero
    # (el que más hace coincidir las líneas negras) y se corrige.
    line = rgb.sum(-1) < 30             # el negro del contorno
    first = line[:, :h]
    shift = [0]
    for f in range(1, FRAMES):
        def match(dx):
            other = line[:, f * h + 24 + dx:(f + 1) * h - 24 + dx]
            ref = first[:, 24:h - 24]
            return (ref & other).sum() / max(1, (ref | other).sum())
        shift.append(max(range(-12, 13), key=match))

    # Aun calados quedan diferencias de 1-2 px, que al reducir hacen temblar el
    # contorno: la silueta y las líneas negras son LAS DEL PRIMER CUADRO en
    # todos, y de cada cuadro salen sólo los colores.
    clear = np.zeros((SIZE, SIZE), bool)
    black = np.zeros((SIZE, SIZE), bool)
    edge = np.linspace(0, h, SIZE + 1).round().astype(int)
    small = np.zeros((FRAMES, SIZE, SIZE, 3), np.int32)
    for y in range(SIZE):
        for x in range(SIZE):
            y0, y1, x0, x1 = edge[y], edge[y + 1], edge[x], edge[x + 1]
            b = back[y0:y1, x0:x1]
            if b.mean() >= 0.5:
                clear[y, x] = True
                continue
            if (line[y0:y1, x0:x1] & ~b).mean() >= 0.4:
                black[y, x] = True
                continue
            for f in range(FRAMES):
                grow = 0
                while True:             # si en su celda no hay color, alrededor
                    ys = slice(max(0, y0 - grow), min(h, y1 + grow))
                    xs = slice(max(0, f * h + x0 + shift[f] - grow),
                               min(w, f * h + x1 + shift[f] + grow))
                    ok = ~line[ys, xs] & ~back[ys, xs]
                    if ok.any():
                        break
                    grow += 1
                small[f, y, x] = np.median(rgb[ys, xs][ok], 0)
    print("  desplazamientos corregidos (px de origen):", shift)

    snap = LEV[np.abs(small[..., None] - LEV).argmin(-1)]

    # paleta: el negro y los 10 colores del VDP más repetidos
    u, c = np.unique(snap[:, ~clear & ~black].reshape(-1, 3), axis=0, return_counts=True)
    cols = [tuple(u[i]) for i in np.argsort(-c) if u[i].any()][:len(IDX)]
    pal = np.array([(0, 0, 0)] + cols)
    ids = np.array([BLACK] + IDX, np.uint8)
    # lo que no entra, al más parecido al color SIN redondear
    # el negro, sólo en las líneas: un color oscuro va al más parecido de los otros
    near = ((small[..., None, :] - pal[None, None, None, 1:]) ** 2).sum(-1).argmin(-1) + 1
    near[:, black] = 0
    sheet = ids[near]
    sheet[:, clear] = 0

    tiles = sheet.reshape(FRAMES, SIDE, 8, SIDE, 8).transpose(0, 1, 3, 2, 4).reshape(FRAMES, SIDE * SIDE, 8, 8)
    flat = 0                                    # transparente
    used = [p for p in range(SIDE * SIDE) if not (tiles[:, p] == flat).all()]
    assert len(used) <= SLOTS, "%d tiles por cuadro, caben %d" % (len(used), SLOTS)

    out = [tiles[f, p] for f in range(FRAMES) for p in used] + [np.full((8, 8), flat, np.uint8)]
    while len(out) % 8:
        out.append(out[-1])
    img = np.array(out).reshape(-1, 8, 8, 8).transpose(0, 2, 1, 3).reshape(-1, 64)
    plte = bytearray(48)
    for k, color in zip(ids, pal):
        plte[3 * k:3 * k + 3] = bytes(int(v) for v in color)
    write_png(OUT, img, bytes(plte))

    md = lambda col: (int(col[2]) // 36 << 9) | (int(col[1]) // 36 << 5) | (int(col[0]) // 36 << 1)
    where = [used.index(p) if p in used else len(used) for p in range(SIDE * SIDE)]
    with open(HDR, "w") as f:
        f.write("// Generado por tools/ml_doctor.py -- no editar a mano.\n")
        f.write("#ifndef _DOCTOR_ART_H_\n#define _DOCTOR_ART_H_\n\n#include <genesis.h>\n\n")
        f.write("#define DOC_FRAMES  %d\n#define DOC_SIDE    %d\n" % (FRAMES, SIDE))
        f.write("#define DOC_USED    %d          // tiles por cuadro; detrás de todos, el vacío\n\n" % len(used))
        f.write("// Índices de la línea 0 (0xFFFF: no se toca).\n")
        full = [0xFFFF] * 16
        for k, color in zip(ids, pal):
            full[k] = md(color)
        f.write("static const u16 docPalette[16] = {\n    %s\n};\n\n" % ", ".join("0x%04X" % v for v in full))
        f.write("// Qué tile va en cada celda (DOC_USED: sin figura).\n")
        f.write("static const u8 docMap[DOC_SIDE * DOC_SIDE] = {\n")
        for r in range(SIDE):
            f.write("    " + ", ".join("%3d" % v for v in where[r * SIDE:(r + 1) * SIDE]) + ",\n")
        f.write("};\n\n#endif\n")

    # vista previa: los cinco cuadros en fila
    if len(sys.argv) > 1:
        write_png(sys.argv[1], np.concatenate(list(sheet), 1), bytes(plte))
    print("  %d tiles por cuadro" % len(used))


if __name__ == "__main__":
    main()
