#include "debris.h"
#include "spr.h"
#include "vramspr.h"
#include "fastmath.h"
#include "resources.h"
#include "gm_art.h"
#include "enemy.h"
#include "snake.h"
#include "effect.h"
#include "shake.h"

typedef struct
{
    u8    live;
    fix16 x, y;
    fix16 dx, dy;
    MDSpr *sprite;
} Shard;

static Shard  shards[MAX_DEBRIS];
static u16    nextSlot;                     // la ráfaga nueva recicla la vieja
static u16    debrisTile[DEBRIS_COLORS][DEBRIS_SIZES];

// Las ocho combinaciones de color y tamaño, resueltas al cargar (ver
// Debris_updateAll). Van en el orden de los bits del sorteo: el bit 0 es el
// color y los dos siguientes el tamaño, así que el índice es roll & 7.
#define DEBRIS_LOOKS        (DEBRIS_COLORS * DEBRIS_SIZES)
#define DEBRIS_LOOK_MASK    (DEBRIS_LOOKS - 1)
_Static_assert(DEBRIS_COLORS == 2, "el sorteo usa un bit para el color");
_Static_assert((DEBRIS_SIZES & (DEBRIS_SIZES - 1)) == 0, "el sorteo usa bits para el tamaño");
static SprLook debrisLook[DEBRIS_LOOKS];

// Cajas de descarte de las arañas y de los gusanos, pedidas una vez por
// frame al empezar el barrido (ver Debris_updateAll).
static CollBox spiderBox, snakeBox;

// Los restos de la ráfaga van con umod922/umod30 (inc/fastmath.h): mismos
// valores sin divu.w. Si cambia alguna constante, hay que cambiar la función.
_Static_assert((DEBRIS_SPEED_MAX - DEBRIS_SPEED_MIN) == 922, "umod922");
_Static_assert(DEBRIS_STEP_RAND == 30, "umod30");

// sprDebri mide 8x8 y la celda es de 16: el dibujo va centrado en el origen.
#define DEBRIS_SPR_OFF  (-(DEBRIS_CELL / 2))

void Debris_initAll(void)
{
    u16 i;

    VSpr_load(&debrisSprite, &debrisTile[0][0], DEBRIS_SIZES);

    for (i = 0; i < DEBRIS_LOOKS; i++)
    {
        const u16 color = i & 1;
        const u16 size = i >> 1;

        sprLookInit(&debrisLook[i], &debrisSprite, color, size, debrisTile[color][size]);
    }

    for (i = 0; i < MAX_DEBRIS; i++)
    {
        shards[i].live = FALSE;
        shards[i].sprite = VSpr_add(&debrisSprite, PAL1, debrisTile[0][0]);
    }

    nextSlot = 0;
}

void Debris_burst(fix16 x, fix16 y)
{
    u16 deg = umod360(random());    // la ráfaga tampoco empieza siempre igual
    u16 k;

    // oEstallido/Create_0: stShake(5, 15, 1)
    Shake_estallido();

    for (k = 0; k < DEBRIS_PER_BURST; k++)
    {
        Shard *s = &shards[nextSlot];
        const fix16 speed = DEBRIS_SPEED_MIN +
                            (fix16)umod922(random());   // % (MAX - MIN)

        if (++nextSlot >= MAX_DEBRIS) nextSlot = 0;

        s->live = TRUE;
        s->x = x;
        s->y = y;
        // deg < 360 siempre aquí: empieza por debajo y el bucle se corta en
        // cuanto llega a 360. El "% 360" que había no hacía nada.
        s->dx = fmul(fcosDeg(deg), speed);
        s->dy = fmul(fsinDeg(deg), speed);

        // "for (i = 0; i < 360; i += random(60))": el abanico se cierra
        // cuando se completa la vuelta, no al llegar a un número fijo.
        deg += DEBRIS_STEP_MIN + umod30(random());   // % DEBRIS_STEP_RAND
        if (deg >= 360) break;
    }
}

// Lo que devuelve hitShard.
#define SHARD_MISS          0   // no ha tocado nada: sigue volando
#define SHARD_HIT           1   // ha tocado y se ha deshecho
#define SHARD_KILL          2   // y además ha matado a una araña
#define SHARD_KILL_SNAKE    3   // o a un gusano

// oSpider/oCabeza*/Collision_oDestro: "hp -= 1" + explosión + destruye la
// astilla. Los eslabones se la quedan sin recibir daño, igual que con las
// balas. Primero las arañas y luego los gusanos, como siempre; cada pregunta
// sólo se hace si la astilla cae en la caja del grupo, porque fuera de ella
// devolvería FALSE sin tocar nada.
//
// Aparte y sin en línea a propósito: sólo llegan aquí las astillas que caen
// en alguna caja (~2 de cada 9, medido), y con esto dentro el bucle de
// Debris_updateAll se quedaba sin registros y recorrer cada ranura vacía
// costaba el doble. Devuelve el resultado en vez de sumar a través de
// punteros por lo mismo.
static NO_INLINE u16 hitShard(Shard *s, s16 px, s16 py)
{
    bool killed, body;
    u16 r;

    if (Coll_boxHasPoint(&spiderBox, px, py) &&
        Enemy_hitPoint(px, py, DMG_DEBRIS, &killed))
    {
        Effect_spawn(s->x, s->y);
        r = killed ? SHARD_KILL : SHARD_HIT;
    }
    else if (Coll_boxHasPoint(&snakeBox, px, py) &&
             Snake_hitPoint(px, py, &killed, &body))
    {
        Effect_spawn(s->x, s->y);
        r = killed ? SHARD_KILL_SNAKE : SHARD_HIT;
    }
    else return SHARD_MISS;

    s->live = FALSE;
    sprHide(s->sprite);
    return r;
}

u16 Debris_updateAll(u16 *snakeKills)
{
    Shard *s;
    u16 kills = 0;
    // El tamaño y el color los sortea el original en CADA frame y para CADA
    // astilla (random(8) y choose(c_dkgray, c_black)); aquí sale un número por
    // frame y cada astilla usa un trozo distinto, que da el mismo parpadeo sin
    // doce llamadas a random().
    u16 roll = random();

    // Lo caro de la metralla eran las dos preguntas por astilla (medido,
    // docs/PORT_AUDIT_GML.md, "Metralla"): ~450 ciclos la de los gusanos y
    // ~300 la de las arañas, casi siempre para decir que no. Las cajas se
    // piden una vez por frame: arañas y gusanos no se mueven durante el
    // barrido, y las bajas que haga sólo encogen lo que envuelven.
    // La cámara de la sacudida no cambia durante el barrido.
    const s16 biasX = sprBiasX() + DEBRIS_SPR_OFF;
    const s16 biasY = sprBiasY() + DEBRIS_SPR_OFF;

    Enemy_pointBox(&spiderBox);
    Snake_pointBox(&snakeBox);

    for (s = shards; s < &shards[MAX_DEBRIS]; s++)
    {
        s16 px, py;

        if (!s->live) continue;

        s->x += s->dx;
        s->y += s->dy;
        px = F2I(s->x);
        py = F2I(s->y);

        // Other_40 ("fuera de la vista 0"): muere al salir, sin wrap.
        if ((px < 0) || (px >= PLAYFIELD_W) || (py < 0) || (py >= PLAYFIELD_H))
        {
            s->live = FALSE;
            sprHide(s->sprite);
            continue;
        }

        if (Coll_boxHasPoint(&spiderBox, px, py) || Coll_boxHasPoint(&snakeBox, px, py))
        {
            const u16 r = hitShard(s, px, py);

            if (r >= SHARD_KILL) kills++;
            if (r == SHARD_KILL_SNAKE) (*snakeKills)++;
            if (r != SHARD_MISS) continue;
        }

        // sprPos con la cámara ya sumada, y lo mismo que
        // sprAnimFrame(roll & 1, (roll >> 1) & 3) + sprTile, ya resuelto.
        sprPosBias(s->sprite, px + biasX, py + biasY);
        sprSetLook(s->sprite, &debrisLook[roll & DEBRIS_LOOK_MASK]);
        roll = (roll >> 3) | (roll << 13);
    }

    return kills;
}

void Debris_clearAll(void)
{
    u16 i;

    for (i = 0; i < MAX_DEBRIS; i++)
    {
        shards[i].live = FALSE;
        sprHide(shards[i].sprite);
    }

    nextSlot = 0;
}
