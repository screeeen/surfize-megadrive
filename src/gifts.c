#include "gifts.h"
#include "spr.h"
#include "vramspr.h"
#include "resources.h"
#include "fastmath.h"
#include "entity.h"
#include "enemy.h"
#include "snake.h"
#include "powerup.h"
#include "effect.h"
#include "audio.h"
#include "shake.h"

static const char *const giftName[GIFT_COUNT] = { "ICE", "SHIELD", "MAGNET", "MINES", "BOOMERANG", "CHAIN", "MEGA" };
static const u16 giftTime[GIFT_COUNT] = { GIFT_ICE_F, 0, 0, GIFT_MINES_F, GIFT_BOOM_F, GIFT_CHAIN_F, GIFT_MEGA_F };

static const u8 arcadeGift[] = { GIFT_ICE, GIFT_MAGNET, GIFT_CHAIN, GIFT_MEGA };

static u16  next;
static u16  nextArcade;
static u16  timer[GIFT_COUNT];
static bool shield;
static u16  safe;               // intocable tras gastar el escudo

typedef struct { s16 x, y; bool alive; MDSpr *sprite; } Mine;

static Mine  mines[GIFT_MINE_MAX];
static MDSpr *disc;
static u16   mineTile, discTile;
static fix16 discX, discY, discA;
static u16   discT;             // > 0: va; 0 con discOn: vuelve
static bool  discOn;

// La bala del MEGA: cuatro sprites de 4x4, el cuarto de arriba a la izquierda
// y sus volteos (tools/mega_art.py). Los tiles, en el hueco del fogonazo.
#define MEGA_QUAD_TILES 16
#define MEGA_TILES      (3 * MEGA_QUAD_TILES)

typedef struct
{
    fix16  x, y, dx, dy;
    bool   alive, queenHit;
    MDSpr *q[4];
} Mega;

static Mega megas[GIFT_MEGA_MAX];
static u16  megaBase;
static bool megaShot;           // ha salido una en este frame

static const u16 megaFlip[4] =
{
    0, TILE_ATTR_HFLIP_MASK, TILE_ATTR_VFLIP_MASK,
    TILE_ATTR_HFLIP_MASK | TILE_ATTR_VFLIP_MASK
};

static void megaHide(Mega *m)
{
    u16 k;

    m->alive = FALSE;
    for (k = 0; k < 4; k++) sprHide(m->q[k]);
}

static void megaPlace(const Mega *m)
{
    const s16 x = F2I(m->x), y = F2I(m->y);
    u16 k;

    for (k = 0; k < 4; k++)
    {
        const s16 qx = (k & 1) ? x : (x - 32);
        const s16 qy = (k & 2) ? y : (y - 32);

        if (MDSPR_OFFSCREEN(qx, qy) || (qx <= -32) || (qy <= -32)) sprHide(m->q[k]);
        else sprPos(m->q[k], qx, qy);
    }
}

static void megaFire(s16 px, s16 py, fix16 angle)
{
    // 0 y 180, horizontal; 90 y 270, vertical; el resto, diagonal.
    const u16 dir = Entity_angleFrame8(angle);
    const u16 quad = (dir & 1) ? 2 : ((dir & 2) ? 1 : 0);
    const fix16 c = fcos(angle), s = fsin(angle);
    u16 i, k;

    for (i = 0; i < GIFT_MEGA_MAX; i++)
    {
        Mega *m = &megas[i];

        if (m->alive) continue;

        m->alive = TRUE;
        m->queenHit = FALSE;
        m->x = FIX16(px);
        m->y = FIX16(py);
        m->dx = fmul(c, GIFT_MEGA_SPEED);
        m->dy = fmul(s, GIFT_MEGA_SPEED);
        for (k = 0; k < 4; k++)
            m->q[k]->attr = TILE_ATTR_FULL(PAL1, FALSE, FALSE, FALSE,
                                           megaBase + quad * MEGA_QUAD_TILES) | megaFlip[k];

        Audio_sfx(SFX_MEGA_BOOM);
        Shake_recoil(F2I(fmul(c, FIX16(GIFT_MEGA_RECOIL))), F2I(fmul(s, FIX16(GIFT_MEGA_RECOIL))));
        // El temblor va detrás: mientras dura el retroceso, manda éste.
        Shake_small(GIFT_MEGA_TREMOR_F);
        Effect_shotFlash(GIFT_MEGA_FLASH_F);
        Effect_spawnQuiet(m->x + fmul(c, FIX16(GIFT_MEGA_MUZZLE_PX)),
                          m->y + fmul(s, FIX16(GIFT_MEGA_MUZZLE_PX)));
        megaShot = TRUE;
        return;
    }
}

static u16 megaUpdate(s16 px, s16 py, fix16 angle, u16 *snakeKills)
{
    u16 i, kills = 0;

    if (timer[GIFT_MEGA] && !(timer[GIFT_MEGA] % GIFT_MEGA_EVERY_F)) megaFire(px, py, angle);

    for (i = 0; i < GIFT_MEGA_MAX; i++)
    {
        Mega *m = &megas[i];
        s16 x, y;
        u16 n;

        if (!m->alive) continue;

        m->x += m->dx;
        m->y += m->dy;
        x = F2I(m->x);
        y = F2I(m->y);
        if ((x < -32) || (x > (PLAYFIELD_W + 32)) || (y < -32) || (y > (PLAYFIELD_H + 32)))
        {
            megaHide(m);
            continue;
        }

        // Atraviesa: sigue hasta salirse.
        n = Enemy_smash(x - GIFT_MEGA_HALF, y - GIFT_MEGA_HALF,
                        2 * GIFT_MEGA_HALF, 2 * GIFT_MEGA_HALF, &m->queenHit);
        while (Snake_smash(x - GIFT_MEGA_HALF, y - GIFT_MEGA_HALF,
                           2 * GIFT_MEGA_HALF, 2 * GIFT_MEGA_HALF))
        {
            Effect_spawnQuiet(Snake_lastKillX(), Snake_lastKillY());
            Pow_drop(Snake_lastKillX(), Snake_lastKillY(), FALSE);
            (*snakeKills)++;
            n++;
        }
        if (n) Audio_sfx(SFX_ML_XPL);
        kills += n;
        megaPlace(m);
    }

    return kills;
}

void Gifts_init(void)
{
    u16 i;

    mineTile = VSpr_loadFrame(&giftSprite, 0, 0);
    discTile = VSpr_loadFrame(&giftSprite, 0, 1);

    for (i = 0; i < GIFT_MINE_MAX; i++)
    {
        mines[i].sprite = VSpr_add(&giftSprite, PAL1, mineTile);
        sprAnimFrame(mines[i].sprite, 0, 0);
        sprHide(mines[i].sprite);
    }

    for (i = 0; i < GIFT_MEGA_MAX; i++)
    {
        u16 k;

        for (k = 0; k < 4; k++)
        {
            MDSpr *s = VSpr_add(&giftSprite, PAL1, mineTile);

            s->parts = 0;
            s->sizeLink = (u16)SPRITE_SIZE(4, 4) << 8;
            megas[i].q[k] = s;
        }
        megaHide(&megas[i]);
    }

    disc = VSpr_add(&giftSprite, PAL1, discTile);
    sprAnimFrame(disc, 0, 1);
    sprHide(disc);
}

void Gifts_reset(void)
{
    u16 i;

    for (i = 0; i < GIFT_COUNT; i++) timer[i] = 0;
    for (i = 0; i < GIFT_MINE_MAX; i++) { mines[i].alive = FALSE; sprHide(mines[i].sprite); }
    for (i = 0; i < GIFT_MEGA_MAX; i++) megaHide(&megas[i]);
    shield = FALSE;
    safe = 0;
    discOn = FALSE;
    sprHide(disc);
}

void Gifts_newRun(void) { next = 0; }
void Gifts_newArcade(void) { nextArcade = 0; }

GiftId Gifts_peek(bool arcade)
{
    u16 g = arcade ? arcadeGift[nextArcade] : next;

    if (GIFT_ONLY_MEGA) g = GIFT_MEGA;      // prueba, inc/arena.h

#ifdef CAMPAIGN_FORCE_GIFT
    g = CAMPAIGN_FORCE_GIFT;
#endif

    return (GiftId)g;
}

GiftId Gifts_open(bool arcade)
{
    const u16 g = Gifts_peek(arcade);

    if (arcade)
    {
        if (++nextArcade >= sizeof(arcadeGift)) nextArcade = 0;
    }
    else if (++next >= GIFT_COUNT) next = 0;

    if (g == GIFT_MEGA)
    {
        megaBase = Effect_borrowDeathTiles(MEGA_TILES);
        VDP_loadTileData(megaTiles.tiles, megaBase, MEGA_TILES, DMA_QUEUE);
    }

    if (g == GIFT_SHIELD) shield = TRUE;
    else timer[g] = giftTime[g];

    return (GiftId)g;
}

bool Gifts_takeShot(void)
{
    const bool shot = megaShot;

    megaShot = FALSE;
    return shot;
}

bool Gifts_frozen(void) { return timer[GIFT_ICE] != 0; }
bool Gifts_rapid(void)  { return timer[GIFT_CHAIN] != 0; }

bool Gifts_absorb(void)
{
    if (safe) return TRUE;
    if (!shield) return FALSE;

    shield = FALSE;
    safe = GIFT_SHIELD_SAFE_F;
    Audio_sfx(SFX_ML_XPL);
    return TRUE;
}

const char *Gifts_status(u16 *secs)
{
    u16 i;

    for (i = 0; i < GIFT_COUNT; i++)
        if (timer[i]) { *secs = (timer[i] + 49) / 50; return giftName[i]; }

    *secs = 0;
    return shield ? giftName[GIFT_SHIELD] : NULL;
}

// Hace daño a lo que haya en el cuadrado de media caja h. Devuelve las bajas.
static u16 blast(s16 x, s16 y, s16 h, u16 *snakeKills)
{
    bool killed = FALSE, body = FALSE;
    u16 n = Enemy_damageArea(x - h, y - h, 2 * h, 2 * h);

    if (Snake_hit(x - h, y - h, 2 * h, 2 * h, &killed, &body) && killed)
    {
        Effect_spawnQuiet(Snake_lastKillX(), Snake_lastKillY());
        (*snakeKills)++;
        n++;
    }

    return n;
}

static u16 minesUpdate(s16 px, s16 py, u16 *snakeKills)
{
    u16 i, kills = 0;

    if (timer[GIFT_MINES] && ((timer[GIFT_MINES] % GIFT_MINE_EVERY_F) == 0))
        for (i = 0; i < GIFT_MINE_MAX; i++)
        {
            if (mines[i].alive) continue;
            mines[i].alive = TRUE;
            mines[i].x = px;
            mines[i].y = py;
            break;
        }

    for (i = 0; i < GIFT_MINE_MAX; i++)
    {
        Mine *m = &mines[i];

        if (!m->alive) continue;

        sprPos(m->sprite, m->x - 4, m->y - 4);
        if (Enemy_touchCircle(m->x, m->y, ML_HOLO_SPIDER_R2, ML_HOLO_SPIDER_REACH) ||
            Snake_headTouchCircle(m->x, m->y, ML_HOLO_SNAKE_R2, ML_HOLO_SNAKE_REACH))
        {
            kills += blast(m->x, m->y, GIFT_MINE_PX, snakeKills);
            Effect_spawnQuiet(FIX16(m->x), FIX16(m->y));
            Audio_sfx(SFX_ML_XPL);
            m->alive = FALSE;
            sprHide(m->sprite);
        }
    }

    return kills;
}

static u16 boomerangUpdate(s16 px, s16 py, fix16 angle, u16 *snakeKills)
{
    static u16 wait;
    s16 x, y;

    if (!discOn)
    {
        if (wait) { wait--; return 0; }
        if (!timer[GIFT_BOOMERANG]) return 0;
        discOn = TRUE;
        discT = GIFT_BOOM_OUT_F;
        discA = angle;
        discX = FIX16(px);
        discY = FIX16(py);
    }
    else
    {
        if (discT) discT--;
        else discA = Fast_angle(discX, discY, FIX16(px), FIX16(py));
        discX += fmul(fcos(discA), GIFT_BOOM_SPEED);
        discY += fmul(fsin(discA), GIFT_BOOM_SPEED);
    }

    x = F2I(discX);
    y = F2I(discY);

    // Ha vuelto (o se ha salido: no hay wrap).
    if ((!discT && (abs(x - px) < 8) && (abs(y - py) < 8)) ||
        MDSPR_OFFSCREEN(x - 8, y - 8))
    {
        discOn = FALSE;
        wait = GIFT_BOOM_WAIT_F;
        sprHide(disc);
        return 0;
    }

    sprPos(disc, x - 4, y - 4);
    return blast(x, y, 8, snakeKills);
}

u16 Gifts_update(s16 px, s16 py, fix16 angle, u16 *snakeKills)
{
    u16 i, kills;

    kills = minesUpdate(px, py, snakeKills);
    kills += boomerangUpdate(px, py, angle, snakeKills);
    kills += megaUpdate(px, py, angle, snakeKills);

    // El reloj del HIELO: tic al cogerlo y luego tac, tic... mientras dure.
    if (timer[GIFT_ICE] && !(timer[GIFT_ICE] % GIFT_TICK_F))
        Audio_sfx(((timer[GIFT_ICE] / GIFT_TICK_F) & 1) ? SFX_ICE_TOCK : SFX_ICE_TICK);

    for (i = 0; i < GIFT_COUNT; i++)
        if (timer[i]) timer[i]--;
    if (safe) safe--;

    // Las minas que quedan se van con el regalo.
    if (!timer[GIFT_MINES])
        for (i = 0; i < GIFT_MINE_MAX; i++)
            if (mines[i].alive) { mines[i].alive = FALSE; sprHide(mines[i].sprite); }

    return kills;
}
