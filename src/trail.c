#include "trail.h"
#include "spr.h"
#include "vramspr.h"
#include "resources.h"
#include "arena.h"

#define TRAIL_SPR_OFF   (-4)        // el punto está en el centro de la celda de 8
#define TRAIL_BIG_AGE   7           // edad hasta la que va el punto de 2x2

// Cada vértice del anillo tiene su sprite fijo (dot[k] es el de vtx[k]): se
// coloca al nacer, cambia de punto una vez (a los TRAIL_BIG_AGE frames) y se
// aparca al caducar. Así un frame normal no toca la tabla de sprites más que
// para el vértice nuevo; sólo con la cámara sacudiéndose hay que recolocarlos
// todos (sprPos resta la sacudida).
//
// El anillo va en tres tablas (x, y y el valor de 'now' al dejarlo) en vez de
// una de estructuras de 6 bytes: así cada acceso es un índice por 2 y no una
// multiplicación por 6 (2026-11-29, ver "Jugador" en docs/PORT_AUDIT_GML.md).
static MDSpr  *dot[ML_TRAIL_F];
static u16     dotTile[2];       // trail.png: el punto de 2x2 y el de 1x1
// Los dos puntos ya resueltos (inc/spr.h): lo mismo que sprAnim + sprTile.
static SprLook dotLook[2];
static s16     vtxX[ML_TRAIL_F];    // anillo: el índice head es el más nuevo
static s16     vtxY[ML_TRAIL_F];
static u16     vtxBorn[ML_TRAIL_F];
static u16     head, count;
static u16     now;
static s16     placedSX, placedSY;  // la sacudida con la que se colocaron

void Trail_init(void)
{
    u16 i;

    VSpr_load(&trailSprite, dotTile, 1);
    // Fila 0 de trail.png: el punto de 2x2 de la mitad nueva; fila 1, el de
    // 1x1 de la mitad vieja.
    sprLookInit(&dotLook[0], &trailSprite, 0, 0, dotTile[0]);
    sprLookInit(&dotLook[1], &trailSprite, 1, 0, dotTile[1]);

    for (i = 0; i < ML_TRAIL_F; i++)
        dot[i] = VSpr_add(&trailSprite, PAL1, dotTile[0]);

    Trail_clear();
}

void Trail_clear(void)
{
    u16 i;

    for (i = 0; i < ML_TRAIL_F; i++) sprHide(dot[i]);
    head = 0;
    count = 0;
}

static void place(u16 k)
{
    sprPos(dot[k], vtxX[k] + TRAIL_SPR_OFF, vtxY[k] + TRAIL_SPR_OFF);
}

// Envejece un frame: caduca lo de 13 f o más (TrailRenderer.time) y pasa al
// punto fino lo que cumple TRAIL_BIG_AGE.
static void age(void)
{
    u16 i, k;

    now++;

    // El más viejo es vtx[head - (count - 1)]. Como mucho nace uno por
    // frame, así que el anillo de 13 no se desborda.
    while (count > 0)
    {
        k = head + ML_TRAIL_F - (count - 1);
        if (k >= ML_TRAIL_F) k -= ML_TRAIL_F;
        if ((u16)(now - vtxBorn[k]) < ML_TRAIL_F) break;
        sprHide(dot[k]);
        count--;
    }

    // El que cumple TRAIL_BIG_AGE pasa al punto de 1x1. Del más nuevo al más
    // viejo la edad crece siempre (nace uno como mucho por frame, en head, y
    // 'now' sube en cada uno), así que hay uno como mucho y, en cuanto la
    // edad llega a TRAIL_BIG_AGE, los que quedan ya son más viejos.
    for (i = 0, k = head; i < count; i++)
    {
        const u16 a = (u16)(now - vtxBorn[k]);

        if (a >= TRAIL_BIG_AGE)
        {
            if (a == TRAIL_BIG_AGE) sprSetLook(dot[k], &dotLook[1]);
            break;
        }
        k = (k == 0) ? (ML_TRAIL_F - 1) : (k - 1);
    }

    if ((g_shakeX != placedSX) || (g_shakeY != placedSY))
    {
        // place() con el sesgo de la cámara sacado del bucle (inc/spr.h).
        const s16 bx = sprBiasX() + TRAIL_SPR_OFF;
        const s16 by = sprBiasY() + TRAIL_SPR_OFF;

        placedSX = g_shakeX;
        placedSY = g_shakeY;
        for (i = 0, k = head; i < count; i++)
        {
            sprPosBias(dot[k], vtxX[k] + bx, vtxY[k] + by);
            k = (k == 0) ? (ML_TRAIL_F - 1) : (k - 1);
        }
    }
}

void Trail_update(s16 x, s16 y)
{
    age();

    // Vértice nuevo si se ha movido más de 2 px desde el último (o si no
    // queda ninguno). Con el wrap el salto es de toda la pantalla: Unity
    // tiraría una línea de un borde al otro; aquí sólo sale el punto nuevo.
    if (count > 0)
    {
        const s16 dx = x - vtxX[head];
        const s16 dy = y - vtxY[head];

        if (((s32)dx * dx + (s32)dy * dy) <= (ML_TRAIL_MIN_DIST * ML_TRAIL_MIN_DIST))
            return;

        if (++head >= ML_TRAIL_F) head = 0;
    }

    vtxX[head] = x;
    vtxY[head] = y;
    vtxBorn[head] = now;
    if (count < ML_TRAIL_F) count++;

    // Fila 0 de trail.png: el punto de 2x2 de la mitad nueva.
    sprSetLook(dot[head], &dotLook[0]);
    place(head);
}

void Trail_age(void)
{
    age();
}
