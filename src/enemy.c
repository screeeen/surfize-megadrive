#include "gm_art.h"
#include "enemy.h"
#include "spr.h"
#include "vramspr.h"
#include "resources.h"
#include "entity.h"
#include "fastmath.h"
#include "collision.h"
#include "hole.h"
#include "game.h"
#include "effect.h"
#include "foes.h"
#include "powerup.h"
#include "fastmath.h"

typedef struct
{
    Entity  e;
    fix16   animIndex;      // image_index del original
    MDSpr *sprite;
    VStream stream;         // su hueco de VRAM: el frame se sube al cambiar
    u8      shownF;         // frame (rot * 8 + anim) que hay subido en el hueco
    Foe     foe;            // la clase; FOE_SPIDER en todo el arcade
} EnemySlot;

static EnemySlot enemies[MAX_SPIDERS];

// El dibujo de cada clase: la rejilla de la araña (8 rotaciones x 8 frames).
static const SpriteDefinition *const foeDef[FOE_COUNT] =
{
    &spiderSprite, &foeMole, &foeHopper, &foeMother, &foeSpitter,
    &spiderSprite
};

// La Reina, de 24x24: no cabe en el hueco de una araña y tiene el suyo.
static MDSpr  *queenSpr;
static VStream queenStream;
static bool    queenKilled;
static u16     queenHp;

static const u8 *castList;
static u16       castCount, castNext;

// Las balas de las Escupidoras, aparte del pool de arañas: no se les puede
// disparar. Un solo frame precargado (4 tiles).
typedef struct
{
    fix16  x, y, dx, dy;
    bool   alive;
    MDSpr *sprite;
} Spit;

static Spit spits[FOE_SPIT_MAX];
static u16  spitCount;                  // las vivas
static u16       spitDue;               // arcade: arañas desde la última Escupidora
static u16       broodWait;             // crías por nacer (Nodriza)
static fix16     broodX, broodY;

// Las arañas van por VStream (ver inc/vramspr.h): cada una tiene su hueco de
// 4 tiles y el frame se sube por DMA al cambiar. Precargadas eran 256 tiles
// (8 rotaciones x 8 frames); así son 32, y los 224 que sobran se los lleva
// el fondo (VTILE_SHARED_TILES). El peor caso son 8 arañas cambiando a la
// vez: 8 x 128 bytes por frame, y medido en el caso peor eso costaba un 9 %
// de frames perdidos. Así que cada frame sólo pueden subir las arañas de una
// ventana de SPIDER_DMA_WINDOW, que va rotando: cada una se actualiza como
// mucho cada 3 frames (la animación avanza 1,2 frames por frame, no se nota).
#define SPIDER_DMA_WINDOW 3
static u16 spiderWindow;

// ---------------------------------------------------------------------------
// Caché de las arañas vivas, compactada, en coordenadas enteras.
//
// Todo lo que consulta a las arañas (14 proyectiles por frame, el jugador, el
// apuntado, las bombas) necesita la caja entera, y antes cada consulta la
// recalculaba desde el fix16: dos llamadas a F16_toInt por araña y consulta,
// más la comprobación de ranura viva. Medido, el barrido de proyectiles solo
// se comía el 79 % de un frame PAL.
//
// Ahora se calcula una vez por frame, al final de Enemy_updateAll, y el resto
// del frame recorre sólo lo que está vivo. Quien mata una araña la saca de la
// lista en el acto (liveKill) para que el frame siga siendo coherente.
// ---------------------------------------------------------------------------
static s16 liveX[MAX_SPIDERS];      // centro de la esfera (la posición)
static s16 liveY[MAX_SPIDERS];
static u8  liveSlot[MAX_SPIDERS];   // ranura de enemies[] de cada entrada
static u16 liveCount;

static void liveRebuild(void)
{
    u16 i;

    liveCount = 0;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        const Entity *e = &enemies[i].e;

        // Ni lo enterrado ni los proyectiles: las armas no los ven.
        if (!e->active || !e->visible) continue;

        liveX[liveCount] = F2I(e->x);
        liveY[liveCount] = F2I(e->y);
        liveSlot[liveCount] = (u8)i;
        liveCount++;
    }
}

static void liveKill(u16 n)
{
    liveCount--;
    liveX[n] = liveX[liveCount];
    liveY[n] = liveY[liveCount];
    liveSlot[n] = liveSlot[liveCount];
}

static void hide(EnemySlot *s)
{
    sprHide(s->sprite);
}

static void freeSlot(EnemySlot *s)
{
    if (s->foe.kind == FOE_QUEEN) sprHide(queenSpr);
    s->foe.kind = FOE_SPIDER;
    Entity_clear(&s->e);
    hide(s);
}

// La muerte por un arma. bomb: la bomba y los rayos, que se llevan las crías.
static void die(EnemySlot *s, bool bomb)
{
    if ((s->foe.kind == FOE_MOTHER) && !bomb)
    {
        broodWait += FOE_MOTHER_BROOD;
        broodX = s->e.x;
        broodY = s->e.y;
    }
    if (s->foe.kind == FOE_QUEEN) queenKilled = TRUE;
    freeSlot(s);
}

// dmg a una araña viva. TRUE si muere. La Reina sólo lo nota tras embestir.
static bool damage(EnemySlot *s, s16 dmg)
{
    if (s->foe.kind == FOE_QUEEN)
    {
        if (!Foe_vulnerable(&s->foe)) return FALSE;
        if (s->foe.hp > dmg) { s->foe.hp -= dmg; queenHp = s->foe.hp; return FALSE; }
        queenHp = 0;
    }
    else
    {
        s->e.hp -= dmg;
        if (s->e.hp >= 0) return FALSE;
    }

    die(s, FALSE);
    return TRUE;
}

// Los golpes que matan sin mirar el hp. La Nodriza, la Reina y la Escupidora
// aguantan.
static bool strike(EnemySlot *s)
{
    if (s->foe.kind == FOE_MOTHER) return damage(s, FOE_QUEEN_BOMB_DMG);
    if (s->foe.kind == FOE_QUEEN)  return damage(s, FOE_QUEEN_BOMB_DMG);
    // A la Escupidora, el láser y la bola le cuentan como un golpe.
    if (s->foe.kind == FOE_SPITTER) return damage(s, DMG_TO_SPIDER);

    die(s, FALSE);
    return TRUE;
}

static void spitHide(Spit *b)
{
    b->alive = FALSE;
    sprHide(b->sprite);
}

static void spitClear(void)
{
    u16 i;

    for (i = 0; i < FOE_SPIT_MAX; i++) spitHide(&spits[i]);
    spitCount = 0;
}

// La andanada: una en cada dirección.
static void spitVolley(fix16 x, fix16 y)
{
    u16 d, i = 0;

    for (d = 0; d < FOE_SPIT_DIRS; d++)
    {
        const fix16 a = FIX16(d * (360 / FOE_SPIT_DIRS));

        while ((i < FOE_SPIT_MAX) && spits[i].alive) i++;
        if (i == FOE_SPIT_MAX) return;

        spits[i].alive = TRUE;
        spits[i].x = x;
        spits[i].y = y;
        spits[i].dx = fmul(fcos(a), FOE_SPIT_SPEED);
        spits[i].dy = fmul(fsin(a), FOE_SPIT_SPEED);
        spitCount++;
    }
}

static void spitUpdate(void)
{
    u16 i;

    if (!spitCount) return;

    for (i = 0; i < FOE_SPIT_MAX; i++)
    {
        Spit *b = &spits[i];
        s16 x, y;

        if (!b->alive) continue;

        b->x += b->dx;
        b->y += b->dy;
        x = F2I(b->x);
        y = F2I(b->y);
        if ((x < -8) || (x > (PLAYFIELD_W + 8)) || (y < -8) || (y > (PLAYFIELD_H + 8)))
        {
            spitHide(b);
            spitCount--;
        }
        else sprPos(b->sprite, x - 8, y - 8);
    }
}

void Enemy_initAll(void)
{
    u16 i;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        Entity_clear(&enemies[i].e);
        enemies[i].animIndex = 0;
        enemies[i].sprite = VStream_add(&enemies[i].stream, &spiderSprite, PAL1);
        enemies[i].shownF = 0xFF;
        enemies[i].foe.kind = FOE_SPIDER;
        // La animación la lleva el port (image_speed del original), no el
        // temporizador propio de SGDK.
    }

    // El hueco de VRAM de una araña es el mayor de sus frames: lo que se
    // suba ahí tiene que caber.
    {
        u16 k, a, fr;

        for (k = 1; k < FOE_COUNT; k++)
        {
            const SpriteDefinition *d = foeDef[k];

            for (a = 0; a < d->numAnimation; a++)
                for (fr = 0; fr < d->animations[a]->numFrame; fr++)
                    if (d->animations[a]->frames[fr]->tileset->numTile > enemies[0].stream.cap)
                        SYS_die("foe: frame demasiado grande");
        }
    }

    queenSpr = VStream_add(&queenStream, &queenSprite, PAL1);
    sprHide(queenSpr);

    {
        const u16 tile = VSpr_loadFrame(&foeSpit, 0, 0);

        for (i = 0; i < FOE_SPIT_MAX; i++)
        {
            spits[i].sprite = VSpr_add(&foeSpit, PAL1, tile);
            sprAnimFrame(spits[i].sprite, 0, 0);
        }
        spitClear();
    }
}

// Sin reparto (arcade): arañas y, de vez en cuando, una Escupidora. Si ya
// están todas las que caben, sale en cuanto haya sitio.
static u8 arcadeKind(void)
{
    u16 i, n = 0;

    if ((g_level < ARCADE_SPIT_LEVEL) || (++spitDue < ARCADE_SPIT_EVERY)) return FOE_SPIDER;

    for (i = 0; i < MAX_SPIDERS; i++)
        if (enemies[i].e.active && (enemies[i].foe.kind == FOE_SPITTER)) n++;

    if (n >= ARCADE_SPIT_MAX) return FOE_SPIDER;

    spitDue = 0;
    return FOE_SPITTER;
}

void Enemy_spawn(void)
{
    u16 i;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        if (enemies[i].e.active) continue;

        {
            // Antes de ocupar la plaza: la cuenta de vivas no se incluye.
            const u8  kind = castCount ? FOE_SPIDER : arcadeKind();
            const u16 h = Hole_spiderSpawn();

            // createSpider() + enemyMov.Start(): en un agujero al azar, ya
            // visible y en marcha (bloque 8: sin la espera de 75 f del GML),
            // con rumbo, destino y estado al azar, la velocidad por nivel
            // (maxSpeed 1 [prefab]) y el giro con turningSpeedMax 8 [prefab].
            Entity_spawnML(&enemies[i].e, Hole_x(h), Hole_y(h),
                           Entity_spiderSpeed(g_level),
                           ML_SPIDER_TURN_K_MAX, SPIDER_HP);
            enemies[i].animIndex = 0;
            enemies[i].shownF = 0xFF;
            hide(&enemies[i]);
            if (castCount)
            {
                Foe_init(&enemies[i].foe, &enemies[i].e, castList[castNext]);
                if (++castNext >= castCount) castNext = 0;
            }
            else if (kind != FOE_SPIDER) Foe_init(&enemies[i].foe, &enemies[i].e, kind);
            else enemies[i].foe.kind = FOE_SPIDER;
        }
        return;
    }
}

// Una de la clase dada en (x, y). NULL si no queda plaza.
static EnemySlot *spawnAt(u8 kind, fix16 x, fix16 y)
{
    u16 i;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        EnemySlot *s = &enemies[i];

        if (s->e.active) continue;

        Entity_spawnML(&s->e, x, y, Entity_spiderSpeed(g_level), ML_SPIDER_TURN_K_MAX, SPIDER_HP);
        s->animIndex = 0;
        s->shownF = 0xFF;
        hide(s);
        Foe_init(&s->foe, &s->e, kind);
        return s;
    }

    return NULL;
}

void Enemy_setCast(const u8 *cast, u16 count)
{
    castList = cast;
    castCount = count;
    castNext = 0;
    spitDue = 0;
    queenKilled = FALSE;
    queenHp = 0;
    broodWait = 0;
}

void Enemy_spawnQueen(void)
{
    if (spawnAt(FOE_QUEEN, FIX16(PLAYFIELD_W / 2), FIX16(40))) queenHp = FOE_QUEEN_HP;
}

bool Enemy_queenDead(void) { return queenKilled; }
u16  Enemy_queenHp(void)   { return queenHp; }

void Enemy_updateAll(bool hasTarget, fix16 tx, fix16 ty)
{
    u16 i;

    while (broodWait)
    {
        EnemySlot *s = spawnAt(FOE_SPIDER, broodX, broodY);

        broodWait--;
        if (s) s->e.speed += s->e.speed >> 1;
        else broodWait = 0;
    }

    spiderWindow += SPIDER_DMA_WINDOW;
    if (spiderWindow >= MAX_SPIDERS) spiderWindow -= MAX_SPIDERS;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        EnemySlot *s = &enemies[i];

        if (!s->e.active) continue;

        if (s->foe.kind == FOE_SPIDER)
        {
            // enemyController llama a move() desde FixedUpdate, y el Update de
            // enemyMov lleva el temporizador. MonsterLite no hace wrap.
            Entity_moveML(&s->e, hasTarget, tx, ty);
            Entity_tickML(&s->e);
        }
        else
        {
            const FoeAct act = Foe_update(&s->foe, &s->e, hasTarget, tx, ty);

            if (act == FOE_ACT_GONE) { freeSlot(s); continue; }
            if (act == FOE_ACT_CHILD) spawnAt(FOE_SPIDER, s->e.x, s->e.y);
            if (act == FOE_ACT_SHOOT) spitVolley(s->e.x, s->e.y);
        }

        // image_speed por defecto del sprite: 1 frame de animación por frame
        // de juego a 60 Hz, que a 50 Hz son 1.2 para que el ciclo dure lo
        // mismo en tiempo real.
        s->animIndex += GML_SPEED_ANIM;
        if (s->animIndex >= FIX16(ENEMY_ANIM_FRAMES)) s->animIndex -= FIX16(ENEMY_ANIM_FRAMES);

        // Fila de la hoja = rotación (animación de rescomp), columna = frame
        // de animación. SPR_setAnimAndFrame pone las dos sin que el cambio de
        // rotación reinicie la animación.
        {
            const u16 rot = Entity_frame8(&s->e);
            const u16 fr  = (u16)F2I(s->animIndex);
            u16 f = (rot * ENEMY_ANIM_FRAMES) + fr;
            // ¿le toca subir este frame? (la ventana da la vuelta al pool)
            const u16 k = (i + MAX_SPIDERS - spiderWindow) % MAX_SPIDERS;

            if (s->foe.kind == FOE_QUEEN)
            {
                VStream_frame(&queenStream, queenSpr, queenSprite.animations[rot]->frames[(fr >> 2) & 1]);
                if (Foe_hidden(&s->foe)) sprHide(queenSpr);
                else sprPos(queenSpr, F2I(s->e.x) - 12, F2I(s->e.y) - 12);
                sprHide(s->sprite);
                continue;
            }

            if ((f != s->shownF) && ((k < SPIDER_DMA_WINDOW) || (s->shownF == 0xFF)))
            {
                VStream_frame(&s->stream, s->sprite, foeDef[s->foe.kind]->animations[rot]->frames[fr]);
                s->shownF = (u8)f;
            }
            // Si no le toca, sigue el frame de antes, con SU desplazamiento.
            f = s->shownF;

            // Los frames van recortados a 16x16 alrededor del dibujo (ver
            // trim en tools/gm2md.py): cada uno trae dónde cae su esquina
            // respecto al centro de la araña.
            if ((s->foe.kind != FOE_SPIDER) && Foe_hidden(&s->foe)) hide(s);
            else sprPos(s->sprite, F2I(s->e.x) + spiderOffX[f], F2I(s->e.y) + spiderOffY[f]);
        }
    }

    spitUpdate();
    liveRebuild();
}

void Enemy_tickFrozen(void)
{
    u16 i;

    for (i = 0; i < MAX_SPIDERS; i++)
        if (enemies[i].e.active) Entity_tickML(&enemies[i].e);
}

bool Enemy_touchCircle(s16 cx, s16 cy, s16 r2, s16 reach)
{
    u16 n;

    for (n = 0; n < liveCount; n++)
        if (Coll_circleCircle(cx - liveX[n], cy - liveY[n], r2, reach))
            return TRUE;

    return FALSE;
}

bool Enemy_collides(s16 cx, s16 cy)
{
    u16 n;

    // Esfera de la nave (3,6 px) contra la de la araña (8,4 px): 12 px.
    for (n = 0; n < liveCount; n++)
        if (Coll_circleCircle(cx - liveX[n], cy - liveY[n], ML_PLAYER_SPIDER_R2, ML_PLAYER_SPIDER_REACH))
            return TRUE;

    // Las balas de las Escupidoras.
    if (spitCount)
        for (n = 0; n < FOE_SPIT_MAX; n++)
        {
            s16 dx, dy;

            if (!spits[n].alive) continue;
            dx = cx - F2I(spits[n].x);
            dy = cy - F2I(spits[n].y);
            if ((abs(dx) <= 8) && (abs(dy) <= 8) && (((dx * dx) + (dy * dy)) <= FOE_SPIT_R2))
                return TRUE;
        }

    return FALSE;
}

u16 Enemy_explodeAll(void)
{
    u16 i, n = 0;

    for (i = 0; i < MAX_SPIDERS; i++)
    {
        EnemySlot *s = &enemies[i];

        if (!s->e.active) continue;
        if (!s->e.visible) continue;        // bajo tierra no le llega

        Effect_spawnQuiet(s->e.x, s->e.y);
        if (s->foe.kind == FOE_QUEEN) { if (damage(s, FOE_QUEEN_BOMB_DMG)) n++; continue; }
        die(s, TRUE);
        n++;
    }

    spitClear();
    broodWait = 0;
    liveRebuild();
    return n;
}

bool Enemy_slotPos(u16 slot, s16 *x, s16 *y)
{
    const Entity *e = &enemies[slot].e;

    if (!e->active || !e->visible) return FALSE;

    *x = F2I(e->x);
    *y = F2I(e->y);
    return TRUE;
}

bool Enemy_closest(s16 x, s16 y, s16 *outX, s16 *outY, s32 *bestIO)
{
    u16 n;
    bool found = FALSE;
    s32 best = *bestIO;

    // Desde el bloque 8 no hay arañas escondidas en su agujero: todas las
    // vivas están en la lista.
    for (n = 0; n < liveCount; n++)
    {
        const s16 ex = liveX[n];
        const s16 ey = liveY[n];
        const s16 dx = ex - x;
        const s16 dy = ey - y;
        const s32 d = (s32)(dx * dx) + (s32)(dy * dy);

        if (d < best)
        {
            found = TRUE;
            best = d;
            *outX = ex;
            *outY = ey;
        }
    }

    *bestIO = best;
    return found;
}

bool Enemy_hit(s16 x, s16 y, s16 w, s16 h, s16 dmg, bool *killed)
{
    u16 n;

    *killed = FALSE;

    for (n = 0; n < liveCount; n++)
    {
        EnemySlot *s;

        if (!Coll_circleBox(liveX[n], liveY[n], ML_SPIDER_R2, ML_SPIDER_REACH, x, y, w, h)) continue;

        // oSpider/Collision_oBulletS: "hp = hp - 4; if hp < 0 { ... }"
        // oSpider/Collision_oDestro: "hp = hp - 1".
        s = &enemies[liveSlot[n]];
        if (damage(s, dmg))
        {
            liveKill(n);
            *killed = TRUE;
        }

        return TRUE;
    }

    return FALSE;
}

bool Enemy_hitCircle(s16 cx, s16 cy, s16 r2, s16 reach, bool *killed)
{
    u16 n;

    *killed = FALSE;

    for (n = 0; n < liveCount; n++)
    {
        if (!Coll_circleCircle(cx - liveX[n], cy - liveY[n], r2, reach)) continue;

        // circularScr con "arana": la araña muere sin mirar su hp.
        *killed = Enemy_killLive(n, NULL, NULL);
        return TRUE;
    }

    return FALSE;
}

s32 Enemy_rayFirst(s16 ox, s16 oy, fix16 c, fix16 s, u16 *which)
{
    s32 best = -1;
    u16 n;

    for (n = 0; n < liveCount; n++)
    {
        const s32 d = Coll_rayCircle(liveX[n] - ox, liveY[n] - oy,
                                     c, s, ML_X10_TO_F16(ML_SPIDER_RADIUS_X10));

        if ((d >= 0) && ((best < 0) || (d < best))) { best = d; *which = n; }
    }

    return best;
}

bool Enemy_killLive(u16 n, fix16 *x, fix16 *y)
{
    EnemySlot *s = &enemies[liveSlot[n]];

    if (x) *x = s->e.x;
    if (y) *y = s->e.y;
    if (!strike(s)) return FALSE;
    liveKill(n);
    return TRUE;
}

bool Enemy_hitPoint(s16 x, s16 y, s16 dmg, bool *killed)
{
    u16 n;

    *killed = FALSE;

    for (n = 0; n < liveCount; n++)
    {
        EnemySlot *s;

        // Punto contra la esfera de 8,4 px. El descarte por eje de
        // Coll_circleCircle es una comparación sin signo, como antes con la
        // caja: casi nunca llega a multiplicar.
        if (!Coll_circleCircle(x - liveX[n], y - liveY[n], ML_SPIDER_R2, ML_SPIDER_REACH)) continue;

        s = &enemies[liveSlot[n]];
        if (damage(s, dmg))
        {
            liveKill(n);
            *killed = TRUE;
        }

        return TRUE;
    }

    return FALSE;
}

void Enemy_pointBox(CollBox *b)
{
    const s16 w = COLL_CIRCLE_WINDOW(ML_SPIDER_REACH);
    u16 n;

    Coll_boxClear(b);

    for (n = 0; n < liveCount; n++)
        Coll_boxAdd(b, liveX[n] - w, liveY[n] - w, liveX[n] + w, liveY[n] + w);
}

bool Enemy_damageNoKill(s16 x, s16 y, s16 w, s16 h, s16 dmg)
{
    u16 n;

    for (n = 0; n < liveCount; n++)
    {
        if (!Coll_circleBox(liveX[n], liveY[n], ML_SPIDER_R2, ML_SPIDER_REACH, x, y, w, h)) continue;

        if (enemies[liveSlot[n]].foe.kind != FOE_QUEEN) enemies[liveSlot[n]].e.hp -= dmg;
        return TRUE;
    }

    return FALSE;
}

u16 Enemy_smash(s16 x, s16 y, s16 w, s16 h, bool *queenHit)
{
    u16 n = liveCount, kills = 0;

    while (n--)
    {
        EnemySlot *s;
        fix16 ex, ey;

        if (!Coll_circleBox(liveX[n], liveY[n], ML_SPIDER_R2, ML_SPIDER_REACH, x, y, w, h)) continue;

        s = &enemies[liveSlot[n]];
        ex = s->e.x;
        ey = s->e.y;
        if (s->foe.kind == FOE_QUEEN)
        {
            if (*queenHit) continue;
            *queenHit = TRUE;
            if (!damage(s, FOE_QUEEN_BOMB_DMG)) continue;
        }
        else die(s, FALSE);

        liveKill(n);
        Effect_spawnQuiet(ex, ey);
        Pow_drop(ex, ey, FALSE);
        kills++;
    }

    return kills;
}

u16 Enemy_damageArea(s16 x, s16 y, s16 w, s16 h)
{
    u16 n = liveCount, kills = 0;

    // Hacia atrás: liveKill() mueve la última entrada al hueco.
    while (n--)
    {
        EnemySlot *s;

        if (!Coll_circleBox(liveX[n], liveY[n], ML_SPIDER_R2, ML_SPIDER_REACH, x, y, w, h)) continue;

        s = &enemies[liveSlot[n]];
        if (damage(s, DMG_TO_SPIDER))
        {
            liveKill(n);
            kills++;
        }
    }

    return kills;
}

void Enemy_clearAll(void)
{
    u16 i;

    for (i = 0; i < MAX_SPIDERS; i++) freeSlot(&enemies[i]);

    spitClear();
    liveCount = 0;
    broodWait = 0;
}

u16 Enemy_countAlive(void)
{
    u16 i, n = 0;

    for (i = 0; i < MAX_SPIDERS; i++)
        if (enemies[i].e.active) n++;

    return n;
}
