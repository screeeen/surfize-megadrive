#include "campaign.h"

#ifdef CAMPAIGN_TEST_GOAL
#define GOAL(n)     CAMPAIGN_TEST_GOAL
#else
#define GOAL(n)     (n)
#endif

#define BYTE(n)     ((n) >> 3)
#define MASK(n)     ((cu8)(1 << ((n) & 7)))

// El mapa, de izquierda a derecha y de arriba abajo (la nave sale de abajo):
//   R refugio  X ruinas  N nido  P foso  C cautivos  Q santuario
static const char layout[CAMP_NODES + 1] =
    "NXPQXN"
    "XPXXCX"
    "XRNXPX"
    "CXPNXN"
    "NXRXCP"
    "PNXCXX"
    "XRPNXR"
    "XXRXNX";

CampNode Camp_nodes[CAMP_NODES];

static cu8 rankOf[CAMP_NODES];      // por qué puesto la toma la plaga
static cu8 inited;

static CampState st;
static cu16 streak, streakT;

void Camp_snapshot(CampState *out)     { *out = st; }
void Camp_restore(const CampState *in) { st = *in; }

static cu8 absd(cu8 a, cu8 b) { return (a > b) ? (a - b) : (b - a); }

// El nivel sube con la distancia al fondo del mapa; el premio y la meta, con
// el nivel (tabla en docs/PLAN_CAMPANA.md).
static void init(void)
{
    cu8 i, k, t;

    if (inited) return;
    inited = 1;

    for (i = 0; i < CAMP_NODES; i++)
    {
        CampNode *n = &Camp_nodes[i];
        const cu8 lv = 1 + (cu8)(((CAMP_ROWS - 1 - (i / CAMP_COLS)) * 6) / (CAMP_ROWS - 1));

        n->level = lv;
        n->goal = n->reward = 0;
        switch (layout[i])
        {
        case 'X': n->type = CAMP_RUINS;    n->goal = GOAL(15 + 3 * lv);     n->reward = 400 + 150 * lv; break;
        case 'N': n->type = CAMP_NEST;     n->goal = GOAL(35 + 4 * lv);     n->reward = 2 + lv / 2; break;
        case 'P': n->type = CAMP_PIT;      n->goal = GOAL(6 + lv / 2);      n->reward = 1000 + 150 * lv; break;
        case 'C': n->type = CAMP_CAPTIVES; n->goal = GOAL(2 + lv / 3);      n->reward = 1; break;
        case 'Q': n->type = CAMP_SANCTUM;  n->level = 7; n->goal = 1; break;
        default:  n->type = CAMP_REFUGE; break;
        }
    }

    // La plaga toma primero lo más cercano al santuario (empata la fila de
    // arriba y la izquierda).
    for (i = 0; i < CAMP_NODES; i++) rankOf[i] = CAMP_NONE;
    for (k = 0; k < CAMP_NODES; k++)
    {
        cu8 best = CAMP_NONE, bd = 255;

        for (i = 0; i < CAMP_NODES; i++)
        {
            if (rankOf[i] != CAMP_NONE) continue;
            t = absd(i / CAMP_COLS, CAMP_SANCTUM_NODE / CAMP_COLS)
              + absd(i % CAMP_COLS, CAMP_SANCTUM_NODE % CAMP_COLS);
            if (t < bd) { bd = t; best = i; }
        }
        rankOf[best] = k;
    }
}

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

cu8 Camp_cleared(cu8 node) { return (st.cleared[BYTE(node)] & MASK(node)) != 0; }

cu8 Camp_infected(cu8 node) { return rankOf[node] < st.spread; }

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

// El vecino de n en esa dirección, o CAMP_NONE si se sale del mapa.
static cu8 nb(cu8 n, cu8 dir)
{
    const cu8 r = n / CAMP_COLS, c = n % CAMP_COLS;

    switch (dir)
    {
    case CAMP_UP:    return r ? (n - CAMP_COLS) : CAMP_NONE;
    case CAMP_DOWN:  return (r < CAMP_ROWS - 1) ? (n + CAMP_COLS) : CAMP_NONE;
    case CAMP_LEFT:  return c ? (n - 1) : CAMP_NONE;
    default:         return (c < CAMP_COLS - 1) ? (n + 1) : CAMP_NONE;
    }
}

static cu8 target(cu8 n)
{
    cu8 d;

    if (!Camp_visible(n)) return 0;
    if (n == st.current)
        return Camp_shopOpen() || (Camp_nodes[n].goal && !Camp_cleared(n));
    for (d = 0; d < 4; d++)
        if (nb(st.current, d) == n) return 1;

    return 0;
}

cu8 Camp_canGo(cu8 node) { return target(node); }

// La selección vuelve al nodo actual o, si no sirve, al primer vecino.
static void seek(void)
{
    cu8 d;

    st.selected = st.current;
    if (target(st.current)) return;
    for (d = 0; d < 4; d++)
    {
        const cu8 n = nb(st.current, d);

        if ((n != CAMP_NONE) && target(n)) { st.selected = n; return; }
    }
}

// Una dirección elige el vecino de ese lado; la contraria, estando elegido
// ese vecino, vuelve al nodo actual (si es un destino).
void Camp_step(cu8 dir)
{
    const cu8 n = nb(st.current, dir);

    if ((st.selected != st.current) && (st.selected == nb(st.current, dir ^ 1)) && target(st.current))
    {
        st.selected = st.current;
        return;
    }
    if ((n != CAMP_NONE) && target(n)) st.selected = n;
}

void Camp_start(void)
{
    cu8 i;

    init();
    st.active = 1;
    st.current = CAMP_START_NODE;
    for (i = 0; i < sizeof(st.cleared); i++) st.cleared[i] = 0;
    st.spread = 1;          // el santuario es de la plaga desde el principio
    st.lastWin = CAMP_NONE;
    st.ships = CAMP_SHIPS;
#ifdef CAMPAIGN_TEST_NODE
    // Prueba: tres arenas limpias y la nave a un paso del nodo pedido.
    st.cleared[0] = 0x07;
    st.cleared[BYTE(CAMPAIGN_TEST_NODE)] &= ~MASK(CAMPAIGN_TEST_NODE);
    st.current = (nb(CAMPAIGN_TEST_NODE, CAMP_DOWN) != CAMP_NONE) ? nb(CAMPAIGN_TEST_NODE, CAMP_DOWN)
                                                                  : nb(CAMPAIGN_TEST_NODE, CAMP_UP);
    seek();
    st.selected = CAMPAIGN_TEST_NODE;
#else
    seek();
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

cu8 Camp_travel(void)
{
    st.current = st.selected;
    st.lastWin = CAMP_NONE;
    // La selección queda en un destino válido desde el nodo nuevo.
    seek();

    return Camp_nodes[st.current].type;
}

static void advance(void)
{
    st.spread += CAMP_PLAGUE_STEP;
    if (st.spread > CAMP_NODES) st.spread = CAMP_NODES;
}

void Camp_win(void)
{
    st.cleared[BYTE(st.current)] |= MASK(st.current);
    st.lastWin = st.current;
    if (!Camp_complete()) advance();
    seek();
}

cu8 Camp_death(void)
{
    if (st.ships) st.ships--;
    advance();
    seek();

    return !Camp_lost();
}

void Camp_rescue(cu8 n)
{
    st.ships += n;
    if (st.ships > CAMP_MAX_SHIPS) st.ships = CAMP_MAX_SHIPS;
}
