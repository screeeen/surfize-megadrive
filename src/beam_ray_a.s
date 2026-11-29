/*  =========================================================================== */
/*  Los rayos de MonsterLite: un rayo entero en la tabla del VDP */
/*  */
/*  u16 Beam_rayDraw(RayDraw *c)  (src/beam.c, que tiene la version en C) */
/*    Los 7 vertices con ruido del LineRenderer de RayoScr (Lerp(nave, */
/*    objetivo, i / 8) mas el ruido) y, por cada uno de los 8 trozos, sus */
/*    tramos de res/rayseg_tab.h: la celda de |dx|, |dy| en pasos de 4 px, el */
/*    volteo segun el cuadrante y, por tramo, dos palabras largas que ya */
/*    tienen la forma de la entrada del VDP mas dos sumas (el vertice en */
/*    pantalla y el atributo con la x), como las lineas a las holo. */
/*    Escribe mientras quepa (c->left) y devuelve 1 si el rayo ha cabido */
/*    entero, 0 si no. */
/*  */
/*  Por que en ensamblador: medido con el contador de linea del VDP (arnes de */
/*  out/bench/rays), la version en C costaba ~50 lineas de 490 ciclos por */
/*  frame con 3 rayos enteros (24 trozos): el compilador sacaba a la pila */
/*  casi todo lo que vive dentro del bucle. */
/*  */
/*  RayDraw, 32 bytes (src/beam.c, con _Static_assert): */
/*     0  u32 *out      4  const s8 *nz    8  fx   10 fy   12 tx   14 ty */
/*    16  attr         18  left            20 dx   22 dy   24 i    26 x1  28 y1 */
/*  =========================================================================== */

#include "hwlimits.h"

/*  Con PORT_NO_ASM=1 manda la version en C de src/beam.c. */
#if !defined(PORT_NO_ASM) || (PORT_NO_ASM == 0)

    .text
    .align  2
    .globl  Beam_rayDraw

    .set    RD_OUT,  0
    .set    RD_NZ,   4
    .set    RD_FX,   8
    .set    RD_FY,   10
    .set    RD_TX,   12
    .set    RD_TY,   14
    .set    RD_ATTR, 16
    .set    RD_LEFT, 18
    .set    RD_DX,   20
    .set    RD_DY,   22
    .set    RD_I,    24
    .set    RD_X1,   26
    .set    RD_Y1,   28

    .set    HFLIP,   0x0800         /* TILE_ATTR_HFLIP_MASK */
    .set    VFLIP,   0x1000         /* TILE_ATTR_VFLIP_MASK */
    .set    QMAX,    15             /* RAYSEG_Q - 1 */
    .set    REC,     16             /* LINESEG_REC */

/*  Registros: d2 x0, d3 y0 (el vertice de salida del trozo), d6 ax, d7 ay */
/*  (d * i sumado), a1 out, a2 el ruido, a3 raySegCell, a4 raySegRec, a6 c. */
/*  d0, d1, d4, d5, a0, a5: de cada trozo. */
Beam_rayDraw:
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    move.l  48(%sp),%a6
    move.l  RD_OUT(%a6),%a1
    move.l  RD_NZ(%a6),%a2
    lea     raySegCell,%a3
    lea     raySegRec,%a4
    move.w  RD_FX(%a6),%d2
    move.w  RD_FY(%a6),%d3
    move.w  RD_TX(%a6),%d0
    sub.w   %d2,%d0
    move.w  %d0,RD_DX(%a6)
    move.w  RD_TY(%a6),%d0
    sub.w   %d3,%d0
    move.w  %d0,RD_DY(%a6)
    moveq   #0,%d6
    moveq   #0,%d7
    move.w  #7,RD_I(%a6)            /* vertices con ruido que quedan */

.Rpiece:
    tst.w   RD_I(%a6)
    beq.s   .Rtarget
    subq.w  #1,RD_I(%a6)
/*  x1 = fx + (ax >> 3) + ruido, y1 igual */
    add.w   RD_DX(%a6),%d6
    add.w   RD_DY(%a6),%d7
    move.w  %d6,%d0
    asr.w   #3,%d0
    add.w   RD_FX(%a6),%d0
    move.b  (%a2)+,%d1
    ext.w   %d1
    add.w   %d1,%d0
    move.w  %d7,%d1
    asr.w   #3,%d1
    add.w   RD_FY(%a6),%d1
    move.b  (%a2)+,%d4
    ext.w   %d4
    add.w   %d4,%d1
    bra.s   .Remit
.Rtarget:
    move.w  #-1,RD_I(%a6)           /* el ultimo trozo */
    move.w  RD_TX(%a6),%d0
    move.w  RD_TY(%a6),%d1

/*  El trozo de (d2, d3) a (d0, d1) */
.Remit:
    move.w  %d0,RD_X1(%a6)
    move.w  %d1,RD_Y1(%a6)
    sub.w   %d2,%d0                 /* dx */
    sub.w   %d3,%d1                 /* dy */
    move.w  RD_ATTR(%a6),%d4
    move.l  #(8 << 16),%d5          /* ox (palabra alta) = 8, oy = 0 */
    tst.w   %d0
    bpl.s   1f
    neg.w   %d0
    move.l  #(12 << 16),%d5
    or.w    #HFLIP,%d4
1:  tst.w   %d1
    bpl.s   2f
    neg.w   %d1
    move.w  #4,%d5
    or.w    #VFLIP,%d4
2:  lsr.w   #2,%d0                  /* RAYSEG_CELL_SHIFT */
    cmp.w   #QMAX,%d0
    bls.s   3f
    moveq   #QMAX,%d0
3:  lsr.w   #2,%d1
    cmp.w   #QMAX,%d1
    bls.s   4f
    moveq   #QMAX,%d1
4:  lsl.w   #4,%d1                  /* RAYSEG_Q_SHIFT */
    add.w   %d0,%d1
    add.w   %d1,%d1
    move.w  0(%a3,%d1.w),%d1        /* primer tramo * 4 + cuantos */
    moveq   #3,%d0                  /* RAYSEG_CNT_MASK */
    and.w   %d1,%d0
    beq.s   .Rnext                  /* trozo sin tramos */
    and.w   #0xFFFC,%d1
    add.w   %d1,%d1
    add.w   %d1,%d1                 /* primer tramo * 16 */
    lea     0(%a4,%d1.w),%a0
    adda.w  %d5,%a0                 /* la y, con o sin volteo */
    swap    %d5
    lea     0(%a4,%d1.w),%a5
    adda.w  %d5,%a5                 /* la x, con o sin volteo */
    move.w  %d3,%d1
    swap    %d1
    clr.w   %d1                     /* k1 = y0 << 16 */
    swap    %d4
    move.w  %d2,%d4                 /* k2 = atributo << 16 | x0 */
    subq.w  #1,%d0
5:  tst.w   RD_LEFT(%a6)
    beq.s   .Rfull
    subq.w  #1,RD_LEFT(%a6)
    move.l  (%a0),%d5
    add.l   %d1,%d5
    move.l  %d5,(%a1)+
    move.l  (%a5),%d5
    add.l   %d4,%d5
    move.l  %d5,(%a1)+
    lea     REC(%a0),%a0
    lea     REC(%a5),%a5
    dbf     %d0,5b

.Rnext:
    move.w  RD_X1(%a6),%d2
    move.w  RD_Y1(%a6),%d3
    tst.w   RD_I(%a6)
    bpl     .Rpiece
    moveq   #1,%d0
    bra.s   .Rret
.Rfull:
    moveq   #0,%d0
.Rret:
    move.l  %a1,RD_OUT(%a6)
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

#endif
