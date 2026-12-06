#ifndef _CAMPAIGN_H_
#define _CAMPAIGN_H_

// Tipos propios: <stdint.h> no está en este GCC cruzado y el bool de SGDK
// choca con <stdbool.h>.
typedef unsigned char  cu8;
typedef unsigned short cu16;

// ===========================================================================
// Modo CAMPAIGN (docs/PLAN_CAMPANA.md)
//
// Invención entera (no sale de MonsterLite ni del GML): una rejilla de
// 6 x 8 nodos al estilo del scanner de Solaris. La plaga sale del santuario y
// avanza CAMP_PLAGUE_STEP nodos tras cada arena jugada. Lógica pura, sin SGDK, para poder probarla en el Mac:
//     clang -Iinc tests/test_campaign.c src/campaign.c -o /tmp/t && /tmp/t
// El dibujo del mapa está en src/menu.c y la arena en src/game.c.
// ===========================================================================

#define CAMP_COLS           6
#define CAMP_ROWS           8
#define CAMP_NODES          (CAMP_COLS * CAMP_ROWS)
#define CAMP_SANCTUM_NODE   3           // fila 0, columna 3
#define CAMP_START_NODE     44          // fila 7, columna 2: un refugio
#define CAMP_PLAGUE_STEP    3           // nodos que gana la plaga por arena
#define CAMP_SANCTUM_NEEDS  3       // arenas limpias para que aparezca
#define CAMP_INFECTED_LV    3       // niveles de más en una arena con plaga
#ifndef CAMPAIGN_TEST_SHIPS
#define CAMP_SHIPS          3       // naves por campaña
#else
#define CAMP_SHIPS          CAMPAIGN_TEST_SHIPS
#endif
#define CAMP_MAX_SHIPS      9
#define CAMP_NONE           0xFF

typedef enum
{
    CAMP_REFUGE = 0,
    CAMP_RUINS,         // matar goal; premio: monedas
    CAMP_NEST,          // aguantar goal segundos; premio: paquetes de munición
    CAMP_PIT,           // gusanos y menos agujeros; matar goal; premio: monedas
    CAMP_CAPTIVES,      // recoger goal naves holo; premio: naves
    CAMP_SANCTUM        // matar a la Reina: fin de la campaña
} CampType;

typedef struct
{
    cu8  type;          // CampType
    cu8  level;         // nivel con el que empieza la arena
    cu16 goal;          // 0: sin combate
    cu16 reward;
} CampNode;

extern CampNode Camp_nodes[CAMP_NODES];    // se rellena en Camp_start

// Todo el estado: la prueba lo copia para recorrer todas las partidas.
typedef struct
{
    cu8  active;
    cu8  current, selected, ships, lastWin;
    cu8  spread;        // nodos que ha tomado la plaga
    cu8  cleared[(CAMP_NODES + 7) / 8];     // un bit por nodo
} CampState;

void Camp_snapshot(CampState *out);
void Camp_restore(const CampState *in);

void Camp_start(void);      // nodo 0 (refugio), CAMP_SHIPS naves, nada limpio
void Camp_stop(void);
cu8  Camp_active(void);

cu8  Camp_current(void);
cu8  Camp_selected(void);
cu8  Camp_ships(void);
cu8  Camp_cleared(cu8 node);
cu8  Camp_infected(cu8 node);
cu8  Camp_visible(cu8 node);        // el santuario está oculto al principio
cu8  Camp_complete(void);           // la Reina ha caído
cu8  Camp_lost(void);               // sin naves, o sin refugios
cu16 Camp_goal(void);               // el del nodo actual
cu8  Camp_level(void);              // el del nodo actual, con la plaga
cu8  Camp_lastWin(void);            // la arena recién limpiada, o CAMP_NONE
cu8  Camp_canGo(cu8 node);          // un destino válido desde el nodo actual
cu8  Camp_shopOpen(void);           // el nodo actual es un refugio sin plaga

// Elige el vecino del nodo actual por ese lado (CAMP_UP...); la dirección
// contraria, con ese vecino elegido, vuelve al nodo actual si es un destino.
enum { CAMP_UP = 0, CAMP_DOWN, CAMP_LEFT, CAMP_RIGHT };
void Camp_step(cu8 dir);

// Va al nodo seleccionado y devuelve su tipo.
cu8  Camp_travel(void);

void Camp_win(void);        // la arena actual queda limpia; la plaga avanza
cu8  Camp_death(void);      // se pierde una nave y la plaga avanza; 0: acabó
void Camp_rescue(cu8 n);    // naves ganadas

// Racha: las bajas seguidas (menos de CAMP_STREAK_F frames entre una y otra)
// multiplican las monedas que se recogen, hasta x4.
#define CAMP_STREAK_F   120
#define CAMP_STREAK_X   5           // bajas por cada punto de multiplicador
void Camp_streakKills(cu16 n);
void Camp_streakTick(void);         // un frame de tiempo corriendo
void Camp_streakReset(void);
cu16 Camp_coinMult(void);           // 1..4

#endif
