#ifndef _BEAM_H_
#define _BEAM_H_

#include <genesis.h>
#include "arena.h"
#include "hole.h"

// ===========================================================================
// Las dos cadenas de sprites del original
//
// 1. EL HAZ DEL ARMA PARA (object0 + object1)
//
// oPlayer/Step_0 case 4 crea object0, cuyo Step llama a script0(1):
//
//     if global.playerBulletsCounter > 0 and instance_exists(object1) = 0
//      { b = instance_create(x, y, object1); b.master = id }
//     if instance_exists(oPlayer) { x = oPlayer.x; y = oPlayer.y }
//
// y object1/Draw_0 encadena 14 copias de sprite0 a lo largo de
// oPlayer.image_angle + 90 (que es su direction, porque el Draw de la nave
// hace image_angle = direction - 90), separadas por la altura del sprite,
// cambiando de color cada frame entre azul, rojo y gris y con la escala
// latiendo entre 0,5 y 1.
//
// object1/Collision_oMalo: "with other if hp != undefined hp -= 1;
// instance_destroy()". No desciende de oBulletS, así que no hay manejador del
// enemigo que gane: el haz resta 1 y SE BORRA, y script0 lo vuelve a crear al
// frame siguiente mientras quede munición. O sea: 1 de daño por frame de
// contacto, y el haz parpadea al tocar.
//
// 2. LA LÍNEA A LAS NAVES HOLO
//
// gizmosProxy/LineScr de MonsterLite: una línea azul (de azul a blanco) del
// jugador a cada nave holo activa. Es sólo dibujo, sin colisión. En el GML
// era la línea de oPlayer/Draw_0 a cada réplica.
//
// El VDP no dibuja líneas ni rota ni mezcla alfa: las dos cadenas se hacen
// con sprites. Desviaciones (ver docs/PORT_AUDIT_GML.md): el haz no late de
// escala ni se desvanece al quedarse sin munición (aparece y desaparece), y
// la línea azul son puntos espaciados, no un trazo continuo.
// ===========================================================================

// 3. LOS RAYOS DE MONSTERLITE (bloque 7; dibujo nuevo el 2026-11-27)
//
// RayoScr: un LineRenderer de 9 vértices de la nave al objetivo, los siete
// intermedios con ruido de +-8 px y color al azar cada frame. Aquí los 8
// trozos, cada uno con 0 a 3 tramos de puntos de las líneas a las holo
// (tools/ml_rayseg.py), en las entradas de la tabla del VDP que deja libres
// el juego (Beam_raysFlush). Hasta el 2026-11-27 eran 3 puntos sueltos de
// 2x2 por rayo, en la cola del pool, y no se distinguían en pantalla.
//
// Cuántos rayos se ven a la vez como mucho. Es un tope de CPU, no de
// MonsterLite (que los enseña todos): cada frame se rehace un solo rayo, ~13
// líneas de 490 ciclos (src/beam_ray_a.s), y se enseñan los últimos
// BEAM_RAYS_SHOWN rehechos, así que con más rayos se turnan y cada uno va
// como mucho BEAM_RAYS_SHOWN - 1 frames tarde. Con la arena llena el tope lo
// pone antes la tabla del VDP: el juego deja ~16 entradas libres, unos 2
// rayos. Ver la auditoría, "Los rayos se ven".
#define BEAM_RAYS_SHOWN     3

// Los colores de los rayos (decisión del usuario del 2026-11-27): cada rayo,
// al nacer, uno de tres al azar: verde, blanco, o azul/plata (que sigue
// cambiando entre los dos cada vez que se rehace, como antes). Los tramos de
// lineseg.png son todos del índice BEAM_RAY_IDX, así que cada color es ese
// índice en una línea de paleta distinta, sin tiles nuevos:
//   PAL1: el azul de los sprites (spritePalette[5]), compartido;
//   PAL0: la plata, spritePalette[11] (src/beam.c);
//   PAL2: el verde; los agujeros le dejan el índice (src/hole.c pasa el
//         reborde rojo oscuro del 5 al 6);
//   PAL3: el blanco; el fondo le deja el índice (tools/bg_freeidx.py pasa
//         sus píxeles del 5 al 9, y src/bg.c lo pone en sus paletas).
// Verde: (70, 255, 0), el color de vértice del prefab Rayo de MonsterLite,
// a 3 bits por canal (70 >> 5 = 2, 255 >> 5 = 7): 0x0BGR = 0x00E4.
#define BEAM_RAY_IDX        5
#define BEAM_RAY_GREEN      0x00E4
#define BEAM_RAY_WHITE      0x0EEE

// Las líneas a las holo (decisión del usuario del 2026-11-21): el grosor de
// la estela y puntos muy juntos. Tramos de varios puntos de 2x2 a ~3 px, ya
// dibujados en 7 direcciones (tools/ml_lineseg.py), un sprite por tramo: una
// línea de 150 px son de 5 (horizontal) a 10 sprites. BEAM_LINE_SPRITES
// tramos entre todas las líneas, a partes iguales, y nunca más de los que
// deje libres el juego en la tabla del VDP (ver Beam_linesFlush).
//
// Hasta la cuarta entrega había además un tope de 6 sprites de línea por
// franja de 8 líneas de pantalla, para que el montador no rotara la tabla
// por su culpa. Desde la quinta (2026-11-26) las líneas van siempre detrás
// de todo el juego en la lista del VDP y no cuentan para la rotación, así
// que si una línea de pantalla se llena, lo que se pierde es de ellas: el
// tope ya no protegía nada (opción que dio el usuario).
#define BEAM_LINE_SPRITES LINE_SAT_SLOTS    // tramos a la vez, entre todas las líneas (inc/hwlimits.h)

void Beam_init(void);

// Sólo los rayos de MonsterLite, que siguen con el tiempo parado.
void Beam_updateRays(fix16 px, fix16 py);

// Los rayos acaban de nacer: en este frame no se rehace ninguno (los nuevos
// se ven desde el siguiente en que corra el juego; si ya había rayos, siguen
// los de antes). En MonsterLite el Thread.Sleep(100) del
// toque va ANTES de crearlos (S/playerMovement.cs:213-215), así que la
// pantalla que se queda congelada es la de antes, sin rayos; aquí la
// congelación (hitstop, 5 frames) enseñaba ya los rayos. De paso el frame del
// toque, que es el más cargado (sonido, logro, rayos nuevos), no los dibuja.
void Beam_raysDefer(void);

// Los tiles de los tramos de las líneas y los rayos (ver src/beam.c).
void Beam_initDots(void);

// La descarga del power-up de rayos: rayos al azar desde (x, y), sólo dibujo.
// Tick, una vez por frame de partida, también con el juego parado.
void Beam_burstStart(fix16 x, fix16 y);
void Beam_burstTick(void);
void Beam_burstStop(void);

// Una vez por frame, dentro de la partida.
void Beam_update(u16 weaponIndex, u16 ammo, fix16 px, fix16 py, fix16 angle);

void Beam_clear(void);

// Las líneas a las holo, montadas en su trozo de la tabla del VDP (las
// entradas 40 a 79 de vdpSpriteCache). Lo llama Spr_flush después de montar
// las nGame entradas del juego; devuelve cuántas de las líneas van a la
// vista (enganchadas detrás de las del juego, desde la 79 hacia abajo) y en
// *satLen cuántas entradas de vdpSpriteCache hay que subir por DMA.
u16 Beam_linesFlush(u16 nGame, u16 *satLen);

// Los rayos, montados en las entradas nGame en adelante de vdpSpriteCache (las
// primeras que deja libres el juego), y delante de ellos el haz de LASER y
// MOIRE si se ve (Beam_laserDraw). Lo llama Spr_flush antes que
// Beam_linesFlush, que recibe nGame más lo que devuelve esto: los rayos van
// detrás del juego y delante de las líneas, y les quitan sitio a ellas, nunca
// al juego. Devuelve cuántas entradas; vienen enlazadas entre sí, y el enlace
// de la última lo pone Spr_flush.
u16 Beam_raysFlush(u16 nGame);

// El haz de LASER y MOIRE (ver src/beam.c, "4."): una línea recta de
// (x0, y0) a (x1, y1), en píxeles del campo y sin la sacudida, que se ve
// hasta Beam_laserOff (o Beam_clear). Va en la tabla del VDP con los rayos
// (Beam_raysFlush), delante de ellos.
void Beam_laserDraw(s16 x0, s16 y0, s16 x1, s16 y1);
// El mismo haz, entero, desplazado para que empiece en (x0, y0): el del
// MOIRE sigue a la nave sin rehacerse (ver drawBeam, src/projectile.c).
void Beam_laserMoveTo(s16 x0, s16 y0);
void Beam_laserOff(void);
// La tabla de este frame no ha llegado a la cola de DMA (llena).
void Beam_linesDmaLost(void);

// Las entradas de las líneas que fueron a la vista en el último Spr_flush
// (para el depurador de gráficos): count entradas seguidas.
const VDPSprite *Beam_lineEntries(u16 *count);

#endif
