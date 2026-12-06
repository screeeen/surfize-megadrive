#ifndef _GIFTS_H_
#define _GIFTS_H_

#include <genesis.h>
#include "arena.h"

// ===========================================================================
// Armas y ayudas de la campaña (invención, docs/PLAN_CAMPANA.md fases 4 y 6)
//
// No son armas de la tienda: salen de una caja sorpresa (el dibujo del
// power-up réplica, que ya estaba cargado y no salía nunca) y se suman al
// disparo normal durante un rato. Cada caja da el siguiente de la lista.
// ===========================================================================

typedef enum
{
    GIFT_ICE = 0,       // HIELO: los enemigos se paran
    GIFT_SHIELD,        // ESCUDO: aguanta un golpe
    GIFT_MAGNET,        // IMÁN: recoge de golpe monedas y paquetes
    GIFT_MINES,         // MINAS: la nave las va dejando
    GIFT_BOOMERANG,     // BUMERÁN: un disco que va y vuelve
    GIFT_CHAIN,         // CADENA: la nave dispara mucho más deprisa
    GIFT_MEGA,          // MEGA: ráfaga de WBLOCK gigantes
    GIFT_COUNT
} GiftId;

void Gifts_init(void);          // reserva sus sprites, al arrancar
void Gifts_newRun(void);        // campaña nueva: la lista desde el principio
void Gifts_newArcade(void);     // partida arcade: la suya, también
void Gifts_reset(void);         // quita todo lo activo

// Se ha cogido la caja: activa el siguiente regalo de la lista (arcade: sólo
// HIELO, IMÁN, CADENA y MEGA) y lo devuelve. El IMÁN no dura: lo pone en
// marcha quien llama (Pow_magnetStart).
GiftId Gifts_open(bool arcade);
// El que dará la próxima caja: es el icono que enseña.
GiftId Gifts_peek(bool arcade);

// Un frame de tiempo corriendo. Devuelve las bajas; *snakeKills, las cabezas.
u16 Gifts_update(s16 px, s16 py, fix16 angle, u16 *snakeKills);

bool Gifts_frozen(void);
bool Gifts_takeShot(void);      // MEGA: TRUE una vez por cada disparo
bool Gifts_rapid(void);         // CHAIN

// La nave toca un enemigo: TRUE si no le pasa nada (escudo o su margen).
bool Gifts_absorb(void);

// Lo activo, para la fila de la arena: nombre y segundos (0: el escudo).
// NULL si no hay nada.
const char *Gifts_status(u16 *secs);

#endif
