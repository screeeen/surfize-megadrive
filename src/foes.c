#include "foes.h"
#include "arena.h"
#include "hole.h"
#include "fastmath.h"

enum { ST_WALK = 0, ST_GOHOLE, ST_UNDER, ST_WARN, ST_CROUCH, ST_JUMP, ST_REST,
       ST_AIM, ST_CHARGE, ST_STUN, ST_RETURN };

// Distancia aproximada en píxeles (el mayor de los dos ejes).
static s16 dist(fix16 ax, fix16 ay, fix16 bx, fix16 by)
{
    const s16 dx = abs(F2I(ax) - F2I(bx));
    const s16 dy = abs(F2I(ay) - F2I(by));

    return (dx > dy) ? dx : dy;
}

// Un paso hacia (tx, ty) a la velocidad dada. TRUE al llegar.
static bool steer(Entity *e, fix16 tx, fix16 ty, fix16 speed)
{
    const fix16 keep = e->speed;

    if (dist(e->x, e->y, tx, ty) <= (F2I(speed) + 3)) return TRUE;

    e->angle = Entity_angleTo(e, tx, ty);
    e->speed = speed;
    Entity_advance(e);
    e->speed = keep;
    return FALSE;
}

static fix16 clampF(fix16 v, s16 lo, s16 hi)
{
    if (F2I(v) < lo) return FIX16(lo);
    if (F2I(v) > hi) return FIX16(hi);
    return v;
}

// El agujero más cercano a (x, y) que esté al menos a 'min' píxeles.
static u16 holeNear(fix16 x, fix16 y, s16 min)
{
    u16 i, best = 0;
    s16 bd = 0x7FFF;

    for (i = 0; i < HOLE_COUNT; i++)
    {
        const s16 d = dist(x, y, Hole_x(i), Hole_y(i));

        if (Hole_isOpen(i) && (d >= min) && (d < bd)) { bd = d; best = i; }
    }

    return best;
}

static void toHole(Foe *f, const Entity *e, u8 state)
{
    const u16 h = holeNear(e->x, e->y, 0);

    f->gx = Hole_x(h);
    f->gy = Hole_y(h);
    f->state = state;
}

void Foe_init(Foe *f, Entity *e, u8 kind)
{
    f->kind = kind;
    f->state = ST_WALK;
    f->t = 0;
    f->hp = 0;

    switch (kind)
    {
        case FOE_MOLE:    f->t = FOE_MOLE_WALK_F; break;
        case FOE_HOPPER:  f->t = FOE_HOP_WALK_F; e->speed >>= 1; break;
        case FOE_MOTHER:  e->speed = (e->speed >> 1) + (e->speed >> 3); e->hp = FOE_MOTHER_HP; break;
        case FOE_SPITTER: f->t = FOE_SPIT_PERIOD_F; e->hp = FOE_SPITTER_HP; break;
        case FOE_QUEEN:   f->t = FOE_QUEEN_CENTER_F; f->hp = FOE_QUEEN_HP; e->speed = FIX16(1); break;
        default:          break;
    }
}

bool Foe_hidden(const Foe *f)
{
    if (f->state == ST_UNDER) return TRUE;
    // Temblando: parpadea para avisar.
    if ((f->state == ST_WARN) || (f->state == ST_CROUCH) || (f->state == ST_AIM))
        return (f->t & 4) != 0;

    return FALSE;
}

bool Foe_vulnerable(const Foe *f)
{
    return (f->kind != FOE_QUEEN) || (f->state == ST_STUN);
}

static void mole(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy)
{
    switch (f->state)
    {
        case ST_WALK:
            Entity_moveML(e, hasShip, sx, sy);
            Entity_tickML(e);
            if (--f->t == 0) toHole(f, e, ST_GOHOLE);
            break;

        case ST_GOHOLE:
            if (steer(e, f->gx, f->gy, e->speed + FOE_STEP))
            {
                e->visible = 0;
                f->state = ST_UNDER;
                f->t = FOE_MOLE_UNDER_F;
            }
            break;

        case ST_UNDER:
            if (--f->t == 0)
            {
                // Cerca de la nave, pero no encima.
                const u16 h = holeNear(sx, sy, FOE_MOLE_MIN_PX);

                e->x = Hole_x(h);
                e->y = Hole_y(h);
                f->state = ST_WARN;
                f->t = FOE_MOLE_WARN_F;
            }
            break;

        default:        // ST_WARN: aún no choca
            if (f->t > 1) f->t--;
            // Con la nave encima del agujero, espera.
            else if (!hasShip || (dist(e->x, e->y, sx, sy) > FOE_MOLE_SAFE_PX))
            {
                e->visible = 1;
                f->state = ST_WALK;
                f->t = FOE_MOLE_WALK_F;
            }
            break;
    }
}

static void hopper(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy)
{
    switch (f->state)
    {
        case ST_WALK:
            Entity_moveML(e, hasShip, sx, sy);
            Entity_tickML(e);
            if (--f->t == 0)
            {
                if (!hasShip) { f->t = FOE_HOP_WALK_F; break; }
                f->state = ST_CROUCH;
                f->t = FOE_HOP_CROUCH_F;
                // A donde estaba la nave al encogerse, dentro del campo.
                f->gx = clampF(sx, 8, PLAYFIELD_W - 8);
                f->gy = clampF(sy, 8, PLAYFIELD_H - 8);
                e->angle = Entity_angleTo(e, f->gx, f->gy);
            }
            break;

        case ST_CROUCH:
            if (--f->t == 0) { f->state = ST_JUMP; f->t = FOE_HOP_JUMP_F; }
            break;

        case ST_JUMP:
            if (steer(e, f->gx, f->gy, FOE_HOP_SPEED) || (--f->t == 0))
            {
                f->state = ST_REST;
                f->t = FOE_HOP_REST_F;
            }
            break;

        default:        // ST_REST
            if (--f->t == 0) { f->state = ST_WALK; f->t = FOE_HOP_WALK_F; }
            break;
    }
}

static FoeAct spitter(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy)
{
    if (f->state == ST_AIM)
    {
        e->angle = Entity_angleTo(e, sx, sy);
        if (--f->t == 0)
        {
            f->state = ST_WALK;
            f->t = FOE_SPIT_PERIOD_F;
            return FOE_ACT_SHOOT;
        }
        return FOE_ACT_NONE;
    }

    if (!hasShip)
    {
        // Sin a quién apuntar, deambula como las demás.
        Entity_moveML(e, FALSE, 0, 0);
        Entity_tickML(e);
        return FOE_ACT_NONE;
    }

    {
        const s16 d = dist(e->x, e->y, sx, sy);

        if (d > FOE_SPIT_FAR_PX) steer(e, sx, sy, e->speed);
        else if (d < FOE_SPIT_NEAR_PX)
        {
            // Se aleja, sin salirse.
            steer(e, clampF(e->x + (e->x - sx), 12, PLAYFIELD_W - 12),
                     clampF(e->y + (e->y - sy), 12, PLAYFIELD_H - 12), e->speed);
        }
    }

    if (--f->t == 0) { f->state = ST_AIM; f->t = FOE_SPIT_AIM_F; }
    return FOE_ACT_NONE;
}

static FoeAct queen(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy)
{
    switch (f->state)
    {
        case ST_WALK:       // en el centro, criando
            if (hasShip) e->angle = Entity_angleTo(e, sx, sy);
            if (--f->t == 0)
            {
                if (!hasShip) { f->t = FOE_QUEEN_CENTER_F; break; }
                f->state = ST_CROUCH;
                f->t = FOE_QUEEN_CROUCH_F;
            }
            else if ((f->t % FOE_QUEEN_BROOD_F) == 0) return FOE_ACT_CHILD;
            break;

        case ST_CROUCH:
            if (--f->t == 0)
            {
                f->state = ST_CHARGE;
                f->t = FOE_HOP_JUMP_F * 2;
                f->gx = clampF(sx, 16, PLAYFIELD_W - 16);
                f->gy = clampF(sy, 16, PLAYFIELD_H - 16);
            }
            break;

        case ST_CHARGE:
            if (steer(e, f->gx, f->gy, FOE_HOP_SPEED) || (--f->t == 0))
            {
                f->state = ST_STUN;
                f->t = FOE_QUEEN_STUN_F;
            }
            break;

        case ST_STUN:
            if (--f->t == 0) f->state = ST_RETURN;
            break;

        default:            // ST_RETURN
            if (steer(e, FIX16(PLAYFIELD_W / 2), FIX16(PLAYFIELD_H / 2), FIX16(1)))
            {
                f->state = ST_WALK;
                f->t = FOE_QUEEN_CENTER_F;
            }
            break;
    }

    return FOE_ACT_NONE;
}

FoeAct Foe_update(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy)
{
    switch (f->kind)
    {
        case FOE_MOLE:    mole(f, e, hasShip, sx, sy);   break;
        case FOE_HOPPER:  hopper(f, e, hasShip, sx, sy); break;
        case FOE_SPITTER: return spitter(f, e, hasShip, sx, sy);
        case FOE_QUEEN:   return queen(f, e, hasShip, sx, sy);

        default:          // FOE_MOTHER anda como una araña
            Entity_moveML(e, hasShip, sx, sy);
            Entity_tickML(e);
            break;
    }

    return FOE_ACT_NONE;
}
