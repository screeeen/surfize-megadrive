#ifndef _FOES_H_
#define _FOES_H_

#include <genesis.h>
#include "entity.h"

// ===========================================================================
// Los enemigos de la campaña (invención, docs/PLAN_CAMPANA.md fases 3 y 6)
//
// Son clases de araña: ocupan sus 8 plazas y su hueco de VRAM (src/enemy.c).
// Aquí sólo está lo que hace cada uno; el dibujo y las colisiones, en
// enemy.c. En arcade todas son FOE_SPIDER y nada de esto corre.
// ===========================================================================

typedef enum
{
    FOE_SPIDER = 0,
    FOE_MOLE,           // Topo: se entierra y sale por un agujero cerca
    FOE_HOPPER,         // Saltadora: se encoge y salta a donde estaba la nave
    FOE_MOTHER,         // Nodriza: aguanta, y al morir suelta tres crías
    FOE_SPITTER,        // Escupidora: guarda distancia y escupe en 8 direcciones
    FOE_QUEEN,          // Reina: sólo se la hiere tras embestir
    FOE_COUNT
} FoeKind;

typedef struct
{
    u8    kind;
    u8    state;
    u16   t;            // frames que le quedan al estado
    fix16 gx, gy;       // destino del estado (agujero, salto, embestida)
    u16   hp;           // sólo la Reina
} Foe;

typedef enum { FOE_ACT_NONE = 0, FOE_ACT_GONE, FOE_ACT_CHILD, FOE_ACT_SHOOT } FoeAct;     // SHOOT: la andanada

// Deja f y e listos tras Entity_spawnML.
void Foe_init(Foe *f, Entity *e, u8 kind);

// Un frame (clases distintas de FOE_SPIDER). e->visible a 0: no choca.
FoeAct Foe_update(Foe *f, Entity *e, bool hasShip, fix16 sx, fix16 sy);

// TRUE: este frame no se dibuja (enterrado, o temblando).
bool Foe_hidden(const Foe *f);

// TRUE: los golpes le hacen daño.
bool Foe_vulnerable(const Foe *f);

#endif
