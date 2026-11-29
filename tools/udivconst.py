#!/usr/bin/env python3
"""Constantes de la división exacta de un u16 entre una constante (inc/fastmath.h).

El 68000 divide con divu.w en ~140 ciclos; multiplicar 16x16 con mulu.w cuesta
38-70. Para un divisor fijo d, x / d == ((x >> pre) * m) >> s para TODO x de
0 a 65535 si se eligen bien pre, m y s (m tiene que caber en 16 bits para que
sea un mulu.w). Esto busca la pareja más pequeña para cada divisor de la lista
y la comprueba valor a valor; si una no existe con pre = 0, prueba a quitar
antes los factores 2 del divisor (pre = 1, 2...).

uso: python3 tools/udivconst.py [divisores...]   (por defecto, los del juego)

Los del juego (ver los _Static_assert de quien los usa):
  3    EXPL_DUST_SIZES       (src/effect.c)
  5    EXPL_DUST_FRAMES      (src/effect.c)
  30   DEBRIS_STEP_RAND      (src/debris.c)
  230  EFFECT_T_STEP         (src/effect.c)
  360  grados de la ráfaga   (src/debris.c)
  922  DEBRIS_SPEED_MAX - DEBRIS_SPEED_MIN (src/debris.c)
"""
import sys


def find(d):
    pre = 0
    while True:
        q, r = divmod(d, 1 << pre)
        if r:
            return None
        for s in range(16, 33):
            m = -(-(1 << s) // q)
            if m > 0xFFFF:
                break
            if all((((x >> pre) * m) >> s) == x // d for x in range(65536)):
                return pre, m, s
        pre += 1


def main():
    ds = [int(a) for a in sys.argv[1:]] or [3, 5, 30, 230, 360, 922]
    bad = 0
    for d in ds:
        r = find(d)
        if r is None:
            print(f'{d}: sin pareja de 16 bits')
            bad += 1
        else:
            pre, m, s = r
            print(f'{d}: pre {pre}, m {m}, s {s}   (comprobado para los 65536 valores)')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
