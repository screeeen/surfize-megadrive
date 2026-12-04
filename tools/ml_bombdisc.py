#!/usr/bin/env python3
"""El círculo blanco de la bomba (petición del usuario del 2026-12-04).

Un disco que crece, dibujado en el plano del fondo con el centro en una esquina
de celda: los cuatro cuadrantes son el mismo con volteos. Por cada radio salen
los tiles del borde de un cuadrante (más el liso, el primero) y, por fila de
celdas, cuántas van llenas y qué tile lleva cada una del borde.

Salida: res/bombdisc_tab.h.   uso: python3 tools/ml_bombdisc.py
"""
import os

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "res", "bombdisc_tab.h")
RADII = [16 + 16 * k for k in range(16)]
COLS, ROWS = 40, 30             # lo más lejos que llega un cuadrante, en celdas
IDX = 10                        # el borde: DISC_IDX_RIM de PAL0 (src/effect.c)
SLOTS = 80                      # tiles de VRAM prestados (los iconos de arma)


def main():
    y, x = np.mgrid[0:ROWS * 8, 0:COLS * 8] + 0.5
    d = np.hypot(x, y)
    tiles, data, rows, steps = [], [], [], []
    for r in RADII:
        m = d <= r
        local = [np.ones((8, 8), bool)]
        offs = []
        for j in range(ROWS):
            cells = [m[j * 8:j * 8 + 8, i * 8:i * 8 + 8] for i in range(COLS)]
            full = 0
            while full < COLS and cells[full].all():
                full += 1
            edge = []
            i = full
            while i < COLS and cells[i].any():
                k = next((n for n, t in enumerate(local) if (t == cells[i]).all()), None)
                if k is None:
                    k = len(local)
                    local.append(cells[i])
                edge.append(k)
                i += 1
            offs.append(len(data))
            data += [full, len(edge)] + edge
        assert len(local) <= SLOTS, "radio %d: %d tiles" % (r, len(local))
        steps.append((len(tiles), len(local)))
        tiles += local
        rows.append(offs)

    with open(OUT, "w") as f:
        f.write("// Generado por tools/ml_bombdisc.py -- no editar a mano.\n")
        f.write("#ifndef _BOMBDISC_TAB_H_\n#define _BOMBDISC_TAB_H_\n\n#include <genesis.h>\n\n")
        f.write("#define DISC_STEPS  %d\n#define DISC_ROWS   %d\n#define DISC_SLOTS  %d\n\n" % (len(RADII), ROWS, SLOTS))
        f.write("// primer tile y número de tiles de cada radio\n")
        f.write("static const u16 discStep[DISC_STEPS][2] = {\n%s\n};\n\n" % ",\n".join("    { %d, %d }" % s for s in steps))
        f.write("static const u16 discRow[DISC_STEPS][DISC_ROWS] = {\n%s\n};\n\n" %
                ",\n".join("    { %s }" % ", ".join(map(str, o)) for o in rows))
        f.write("// por fila: celdas llenas, celdas de borde y el tile de cada una\n")
        f.write("static const u8 discData[%d] = {\n    %s\n};\n\n" % (len(data), ", ".join(map(str, data))))
        f.write("static const u32 discTiles[%d] = {\n" % (len(tiles) * 8))
        for t in tiles:
            f.write("    " + ", ".join("0x%08X" % sum(IDX << (28 - 4 * i) for i in range(8) if t[w, i]) for w in range(8)) + ",\n")
        f.write("};\n\n#endif\n")
    print("  %d tiles, el radio mayor usa %d" % (len(tiles), max(n for _, n in steps)))


if __name__ == "__main__":
    main()
