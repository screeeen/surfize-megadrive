#include "campaign.h"

#ifdef CAMPAIGN_TEST_GOAL
#define GOAL(n)     CAMPAIGN_TEST_GOAL
#else
#define GOAL(n)     (n)
#endif

#define BIT(n)      ((cu16)(1 << (n)))

// El mapa, de izquierda a derecha y de arriba abajo:
//   0 REFUGIO   1 RUINAS    2 NIDO
//   3 RUINAS    4 FOSO      5 CAUTIVOS
//   6 REFUGIO   7 NIDO      8 SANTUARIO
const CampNode Camp_nodes[CAMP_NODES] =
{
    { CAMP_REFUGE,   0, BIT(1) | BIT(3),                   0,        0 },
    { CAMP_RUINS,    1, BIT(0) | BIT(2) | BIT(4),          GOAL(20), 500 },
    { CAMP_NEST,     2, BIT(1) | BIT(5),                   GOAL(45), 3 },
    { CAMP_RUINS,    3, BIT(0) | BIT(4) | BIT(6),          GOAL(30), 1000 },
    { CAMP_PIT,      4, BIT(1) | BIT(3) | BIT(5) | BIT(7), GOAL(8),  1500 },
    { CAMP_CAPTIVES, 3, BIT(2) | BIT(4) | BIT(8),          GOAL(3),  1 },
    { CAMP_REFUGE,   0, BIT(3) | BIT(7),                   0,        0 },
    { CAMP_NEST,     5, BIT(4) | BIT(6) | BIT(8),          GOAL(60), 6 },
    { CAMP_SANCTUM,  7, BIT(5) | BIT(7),                   1,        0 },
};

// Por dónde avanza la plaga, desde el santuario.
static const cu8 plague[CAMP_NODES] = { 8, 7, 5, 4, 2, 6, 3, 1, 0 };

static CampState st;
static cu16 streak, streakT;

void Camp_snapshot(CampState *out)     { *out = st; }
void Camp_restore(const CampState *in) { st = *in; }

void Camp_streakReset(void) { streak = streakT = 0; }

void Camp_streakKills(cu16 n)
{
    if (!n) return;
    if (streak < 100) streak += n;
    streakT = CAMP_STREAK_F;
}

void Camp_streakTick(void)
{
    if (streakT && !--streakT) streak = 0;
}

cu16 Camp_coinMult(void)
{
    const cu16 m = 1 + (streak / CAMP_STREAK_X);

    return (m > 4) ? 4 : m;
}

cu8 Camp_cleared(cu8 node) { return (st.cleared & BIT(node)) != 0; }

cu8 Camp_infected(cu8 node)
{
    cu8 i;

    for (i = 0; i < st.spread; i++)
        if (plague[i] == node) return 1;

    return 0;
}

cu8 Camp_visible(cu8 node)
{
    cu8 i, n = 0;

    if (node != CAMP_SANCTUM_NODE) return 1;
    for (i = 0; i < CAMP_NODES; i++) n += Camp_cleared(i);

    return n >= CAMP_SANCTUM_NEEDS;
}

cu8 Camp_complete(void) { return Camp_cleared(CAMP_SANCTUM_NODE); }

cu8 Camp_lost(void)
{
    cu8 i;

    if (!st.ships) return 1;
    for (i = 0; i < CAMP_NODES; i++)
        if ((Camp_nodes[i].type == CAMP_REFUGE) && !Camp_infected(i)) return 0;

    return 1;
}

cu8 Camp_shopOpen(void)
{
    return (Camp_nodes[st.current].type == CAMP_REFUGE) && !Camp_infected(st.current);
}

static cu8 target(cu8 n)
{
    if (!Camp_visible(n)) return 0;
    if (n == st.current)
        return Camp_shopOpen() || (Camp_nodes[n].goal && !Camp_cleared(n));

    return (Camp_nodes[st.current].adj & BIT(n)) != 0;
}

// Selecciona el primer destino a partir de 'from', en el sentido 'dir'.
static void seek(cu8 from, signed char dir)
{
    cu8 n = from, i;

    for (i = 0; i < CAMP_NODES; i++)
    {
        n = (dir > 0) ? ((n + 1 < CAMP_NODES) ? (n + 1) : 0)
                      : ((n > 0) ? (n - 1) : (CAMP_NODES - 1));
        if (target(n)) break;
    }
    st.selected = n;
}

void Camp_start(void)
{
    st.active = 1;
    st.current = 0;
    st.cleared = 0;
    st.spread = 1;          // el santuario es de la plaga desde el principio
    st.lastWin = CAMP_NONE;
    st.ships = CAMP_SHIPS;
    seek(0, 1);
#ifdef CAMPAIGN_TEST_NODE
    // Prueba: tres arenas limpias y la nave a un paso del nodo pedido.
    st.cleared = BIT(1) | BIT(2) | BIT(3);
    st.cleared &= ~BIT(CAMPAIGN_TEST_NODE);
    st.current = (CAMPAIGN_TEST_NODE == 8) ? 5 : CAMPAIGN_TEST_NODE;
    st.selected = CAMPAIGN_TEST_NODE;
#endif
}

void Camp_stop(void)     { st.active = 0; }
cu8  Camp_active(void)   { return st.active; }
cu8  Camp_current(void)  { return st.current; }
cu8  Camp_selected(void) { return st.selected; }
cu8  Camp_ships(void)    { return st.ships; }
cu8  Camp_lastWin(void)  { return st.lastWin; }
cu16 Camp_goal(void)     { return Camp_nodes[st.current].goal; }

cu8 Camp_level(void)
{
    const CampNode *n = &Camp_nodes[st.current];

    return n->level + ((Camp_infected(st.current) && (n->type != CAMP_SANCTUM)) ? CAMP_INFECTED_LV : 0);
}

void Camp_move(signed char dir) { seek(st.selected, dir); }

cu8 Camp_travel(void)
{
    st.current = st.selected;
    st.lastWin = CAMP_NONE;
    // La selección queda en un destino válido desde el nodo nuevo.
    if (!target(st.selected)) seek(st.selected, 1);

    return Camp_nodes[st.current].type;
}

static void advance(void)
{
    if (st.spread < CAMP_NODES) st.spread++;
}

void Camp_win(void)
{
    st.cleared |= BIT(st.current);
    st.lastWin = st.current;
    if (!Camp_complete()) advance();
    seek(st.current, 1);
}

cu8 Camp_death(void)
{
    if (st.ships) st.ships--;
    advance();
    st.selected = st.current;
    if (!target(st.selected)) seek(st.current, 1);

    return !Camp_lost();
}

void Camp_rescue(cu8 n)
{
    st.ships += n;
    if (st.ships > CAMP_MAX_SHIPS) st.ships = CAMP_MAX_SHIPS;
}
