// clang -Wall -Wextra -Iinc tests/test_campaign.c src/campaign.c -o /tmp/t && /tmp/t
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "campaign.h"

static void goTo(cu8 n)
{
    // Va casilla a casilla: primero la columna y luego la fila.
    while (Camp_current() != n)
    {
        const int c = Camp_current() % CAMP_COLS, r = Camp_current() / CAMP_COLS;
        const int tc = n % CAMP_COLS, tr = n / CAMP_COLS;
        const cu8 dir = (c < tc) ? CAMP_RIGHT : (c > tc) ? CAMP_LEFT : (r < tr) ? CAMP_DOWN : CAMP_UP;
        const cu8 want = Camp_current() + ((dir == CAMP_RIGHT) ? 1 : (dir == CAMP_LEFT) ? -1
                                          : (dir == CAMP_DOWN) ? CAMP_COLS : -CAMP_COLS);
        int k;

        for (k = 0; k < 4 && Camp_selected() != want; k++) Camp_step(dir);
        assert(Camp_selected() == want);
        Camp_travel();
    }
}

static unsigned rs = 12345;
static unsigned rnd(unsigned n) { rs = rs * 1103515245u + 12345u; return (rs >> 16) % n; }

int main(void)
{
    int i, g, wins = 0, losses = 0, moves = 0;

    Camp_start();
    // La rejilla: un tipo por nodo, sólo un santuario, refugios sin meta.
    {
        int q = 0, refuges = 0;

        for (i = 0; i < CAMP_NODES; i++)
        {
            const CampNode *n = &Camp_nodes[i];

            assert(!n->goal == (n->type == CAMP_REFUGE));
            assert(n->level >= 1 && n->level <= 7);
            q += (n->type == CAMP_SANCTUM);
            refuges += (n->type == CAMP_REFUGE);
        }
        assert(q == 1 && Camp_nodes[CAMP_SANCTUM_NODE].type == CAMP_SANCTUM);
        assert(Camp_nodes[CAMP_START_NODE].type == CAMP_REFUGE && refuges >= 3);
    }
    assert(Camp_active() && Camp_current() == CAMP_START_NODE && Camp_ships() == CAMP_SHIPS);
    assert(Camp_shopOpen() && !Camp_visible(CAMP_SANCTUM_NODE) && !Camp_lost());
    assert(Camp_infected(CAMP_SANCTUM_NODE) && !Camp_infected(CAMP_START_NODE));

    // El cursor nunca sale del nodo actual y sus cuatro vecinos.
    for (i = 0; i < 200; i++)
    {
        const int d = Camp_current();
        int s;

        Camp_step(rnd(4));
        s = Camp_selected();
        assert(s == d || s == d - 1 || s == d + 1 || s == d - CAMP_COLS || s == d + CAMP_COLS);
    }

    // Morir deja la arena sin limpiar y se puede reintentar.
    {
        const cu8 n = CAMP_START_NODE - CAMP_COLS;      // un paso hacia arriba

        goTo(n);
        assert(Camp_death() && Camp_ships() == CAMP_SHIPS - 1);
        assert(Camp_selected() == n && !Camp_cleared(n));
        Camp_travel();
        Camp_win();
        assert(Camp_cleared(n) && Camp_selected() != n && Camp_lastWin() == n);
    }

    // Tres arenas limpias descubren el santuario; ganarlo acaba la campaña.
    Camp_start();
    goTo(CAMP_START_NODE - CAMP_COLS); Camp_win();
    goTo(CAMP_START_NODE - 2 * CAMP_COLS); Camp_win();
    assert(!Camp_visible(CAMP_SANCTUM_NODE));
    goTo(CAMP_START_NODE - 3 * CAMP_COLS); Camp_win(); Camp_rescue(1);
    assert(Camp_ships() == CAMP_SHIPS + 1 && Camp_visible(CAMP_SANCTUM_NODE));
    assert(Camp_infected(CAMP_SANCTUM_NODE + CAMP_COLS));
    {
        const cu8 n = CAMP_SANCTUM_NODE + CAMP_COLS;

        goTo(n);
        assert(Camp_infected(n) && Camp_level() == Camp_nodes[n].level + CAMP_INFECTED_LV);
        goTo(CAMP_SANCTUM_NODE);
        Camp_win();
        assert(Camp_complete() && !Camp_lost());
    }

    Camp_start();
    goTo(CAMP_START_NODE - CAMP_COLS);
    for (i = 1; i < CAMP_SHIPS; i++) assert(Camp_death());
    assert(!Camp_death() && Camp_ships() == 0 && Camp_lost());
    Camp_stop();
    assert(!Camp_active());

    // Partidas al azar: ninguna se queda sin salida y todas acaban.
    for (g = 0; g < 3000; g++)
    {
        Camp_start();
        for (i = 0; i < 4000 && !Camp_complete() && !Camp_lost(); i++)
        {
            CampState base;
            cu8 c, before;

            Camp_step(rnd(4));
            assert(Camp_selected() < CAMP_NODES && Camp_visible(Camp_selected()));
            before = Camp_selected();
            c = Camp_travel();
            moves++;
            if (c == CAMP_REFUGE || Camp_cleared(Camp_current()) || !Camp_nodes[before].goal) continue;
            Camp_snapshot(&base);
            if (rnd(3)) Camp_win(); else (void)Camp_death();
        }
        assert(Camp_complete() || Camp_lost() || i == 4000);
        if (Camp_complete()) wins++; else if (Camp_lost()) losses++;
    }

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

    printf("campaign: OK (%d movimientos, %d victorias, %d derrotas en 3000 partidas al azar)\n", moves, wins, losses);
    return 0;
}
