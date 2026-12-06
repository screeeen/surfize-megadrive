// clang -Iinc tests/test_campaign.c src/campaign.c -o /tmp/t && /tmp/t
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "campaign.h"

static void goTo(cu8 n)
{
    int i;
    for (i = 0; i < CAMP_NODES && Camp_selected() != n; i++) Camp_move(1);
    assert(Camp_selected() == n);
    Camp_travel();
    assert(Camp_current() == n);
}

// Todos los estados alcanzables (viajando, ganando y muriendo): ninguno sin
// salida, y al menos una forma de ganar.
#define MAXS 400000
static CampState *seen;
static int nSeen, wins, losses;

static unsigned hash[1 << 21];

static void push(void)
{
    CampState s;
    unsigned h, k;

    memset(&s, 0, sizeof(s));
    Camp_snapshot(&s);
    s.lastWin = 0;
    s.selected = 0;
    h = (s.current | (s.ships << 4) | (s.spread << 8) | ((unsigned)s.cleared << 12)) * 2654435761u >> 11;
    for (k = h; hash[k]; k = (k + 1) & ((1 << 21) - 1))
    {
        const CampState *o = &seen[hash[k] - 1];
        if (o->current == s.current && o->ships == s.ships && o->spread == s.spread && o->cleared == s.cleared) return;
    }
    assert(nSeen < MAXS);
    Camp_snapshot(&seen[nSeen]);
    hash[k] = ++nSeen;
}

static void explore(void)
{
    int i, m;

    seen = calloc(MAXS, sizeof(CampState));
    Camp_start();
    push();
    for (i = 0; i < nSeen; i++)
    {
        CampState base = seen[i];
        cu16 targets = 0;

        Camp_restore(&base);
        if (Camp_complete()) { wins++; continue; }
        if (Camp_lost()) { losses++; continue; }
        // El primer destino válido desde cualquier selección, y todos los demás.
        Camp_move(1);
        for (m = 0; m < CAMP_NODES * 2; m++) { targets |= 1 << Camp_selected(); Camp_move(1); }
        assert(targets);
        for (m = 0; m < CAMP_NODES; m++)
        {
            if (!(targets & (1 << m))) continue;
            Camp_restore(&base);
            Camp_move(1);
            goTo(m);
            assert(Camp_visible(m));
            if (!Camp_nodes[m].goal || Camp_cleared(m)) { push(); continue; }
            {
                CampState at;
                Camp_snapshot(&at);
                Camp_win();
                push();
                Camp_restore(&at);
                Camp_death();
                push();
            }
        }
    }
    free(seen);
}

int main(void)
{
    int a, b, i;

    // El grafo es simétrico y ningún nodo es vecino de sí mismo.
    for (a = 0; a < CAMP_NODES; a++)
    {
        const int fight = Camp_nodes[a].type != CAMP_REFUGE;

        assert(!(Camp_nodes[a].adj & (1 << a)));
        assert(!Camp_nodes[a].goal == !fight);
        for (b = 0; b < CAMP_NODES; b++)
            assert(!(Camp_nodes[a].adj & (1 << b)) == !(Camp_nodes[b].adj & (1 << a)));
    }

    Camp_start();
    assert(Camp_active() && Camp_current() == 0 && Camp_ships() == CAMP_SHIPS);
    assert(Camp_shopOpen() && !Camp_visible(CAMP_SANCTUM_NODE) && !Camp_lost());
    for (i = 0; i < 20; i++) { Camp_move(1); assert(Camp_selected() == 0 || Camp_selected() == 1 || Camp_selected() == 3); }

    // Morir deja la arena sin limpiar y se puede reintentar.
    goTo(1);
    assert(Camp_death() && Camp_ships() == CAMP_SHIPS - 1);
    assert(Camp_selected() == 1 && !Camp_cleared(1) && Camp_infected(7));
    Camp_travel();
    Camp_win();
    assert(Camp_cleared(1) && Camp_selected() != 1 && Camp_lastWin() == 1);

    // Tres arenas limpias descubren el santuario; ganarlo acaba la campaña.
    Camp_start();
    goTo(1); Camp_win();
    goTo(2); Camp_win();
    assert(!Camp_visible(CAMP_SANCTUM_NODE));
    goTo(5); Camp_win(); Camp_rescue(1);
    assert(Camp_ships() == CAMP_SHIPS + 1 && Camp_visible(CAMP_SANCTUM_NODE));
    assert(Camp_infected(5) && Camp_level() == Camp_nodes[5].level + CAMP_INFECTED_LV);
    goTo(8); Camp_win();
    assert(Camp_complete() && !Camp_lost());

    Camp_start();
    goTo(1);
    for (i = 1; i < CAMP_SHIPS; i++) assert(Camp_death());
    assert(!Camp_death() && Camp_ships() == 0 && Camp_lost());
    Camp_stop();
    assert(!Camp_active());

    Camp_streakReset();
    assert(Camp_coinMult() == 1);
    Camp_streakKills(CAMP_STREAK_X);
    assert(Camp_coinMult() == 2);
    Camp_streakKills(100);
    assert(Camp_coinMult() == 4);
    for (i = 0; i < CAMP_STREAK_F - 1; i++) Camp_streakTick();
    assert(Camp_coinMult() == 4);
    Camp_streakTick();
    assert(Camp_coinMult() == 1);

    explore();
    assert(wins && losses);
    printf("campaign: OK (%d estados, %d victorias, %d derrotas)\n", nSeen, wins, losses);
    return 0;
}
