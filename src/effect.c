#include "effect.h"
#include "beam.h"
#include "bg.h"
#include "menu.h"
#include "bombdisc_tab.h"
#include "spr.h"
#include "vramspr.h"
#include "fastmath.h"
#include "resources.h"
#include "gm_art.h"
#include "audio.h"
#include "debris.h"
#include "shake.h"
#include "gm_art.h"

// PORT_NO_SMOKE: variante sin las explosiones grises (la humareda del oca y
// el parpadeo de oAutoDestruccion), para ver la partida sin ellas. Sólo se
// quita el dibujo: el fogonazo blanco, la metralla y los tiempos siguen.
#ifndef PORT_NO_SMOKE
#define PORT_NO_SMOKE 0
#endif

// ===========================================================================
// La muerte de un enemigo en el original son DOS cosas, no una:
//
//   oExplosion/Draw_0    t += random(3)
//                        draw_sprite_ext(sprExplosion, ..., t, t, ...)
//                        if t > 6 instance_destroy()
//
//   oExplosion/Create_0  u = instance_create(x, y, oca)      // el polvo
//   oca/Create_0         alarm = 40;  size = random(30*0.1)
//   oca/Draw_0           xf += 3;  yf += choose(-6,6)
//                        draw_sprite_ext(expl_4, ..., xf, yf, size, size, ...)
//                        draw_sprite_ext(expl_1, ..., xf, yf, size, size, ...)
//
// El fogonazo (lo primero) dura 4 frames: 80 ms, un parpadeo. Lo que de
// verdad se ve de una muerte es el polvo, que vive 40 frames (0,67 s) y mide
// hasta 124 px en pantalla. Aquí se portan los dos, encadenados en la misma
// ranura: primero el fogonazo y, cuando muere, la humareda.
//
// Desviaciones (ver docs/PORT_AUDIT_GML.md):
//   - el tamaño del polvo es random(3) en el original; la celda de 64 px topa
//     la escala en 1,55, así que se sortea entre tres tamaños hasta ese tope.
//   - la animación de la humareda avanza cada 2 frames en vez de cada uno,
//     para no pasarse del presupuesto de DMA por frame (64 tiles por cambio).
//   - sin el giro aleatorio por frame (angle = random(30)) ni el alpha 0,8:
//     el VDP no rota ni mezcla. El color sale del propio arte (gris oscuro).
//   - el oca también se mueve por su cuenta (speed/direction/gravity), pero
//     el Draw usa xf/yf, así que ese movimiento no se ve: no se porta.
// ===========================================================================

#define EFFECT_T_MAX    FIX16(6)
#define EFFECT_T_STEP   FIX16R(3.0 * 1.2)   // random(3) a 60 Hz -> 50 Hz

// Los restos por EFFECT_T_STEP, EXPL_DUST_SIZES y EXPL_DUST_FRAMES van con
// umod230/umod3/umod5 (inc/fastmath.h): mismos valores sin divu.w. Si cambia
// alguna de las tres, hay que cambiar también la función.
_Static_assert(EFFECT_T_STEP == 230, "umod230");
_Static_assert(EXPL_DUST_SIZES == 3, "umod3");
_Static_assert(EXPL_DUST_FRAMES == 5, "umod5");
#define EFFECT_SPR_OFF  (-(EXPL_CELL / 2))  // celda de 64x64 centrada

#define DUST_LIFE       GML_FRAMES(40)      // alarm = 40
#define DUST_DRIFT      GML_SPEED(3)        // xf += 3
#define DUST_SHAKE      GML_SPEED(6)        // yf += choose(-6,6)
#define DUST_OFFY       GML_POS(20)         // yf = y + choose(20,-20)
#define DUST_ANIM_EVERY 2

// oAutoDestruccion/Create_0: alarm = 80, y su Draw dibuja expl_4 a escala
// random_range(0.1, 20) con curvas de rayos encima. El VDP no escala ni
// dibuja curvas: lo que queda es el parpadeo de tamaño, con los tres de la
// hoja de humareda, y al agotarse el reloj el oEstallido de su Alarm_0.
#define AUTO_LIFE       GML_FRAMES(80)

enum { EFF_FREE = 0, EFF_FLASH, EFF_DUST, EFF_AUTO };

typedef struct
{
    u8     phase;
    fix16  t;                               // fogonazo
    u16    life;                            // polvo
    fix16  x, y;                            // xf, yf del polvo
    u8     anim;                            // fila de tamaño del polvo
    u8     frame;
    u8     tick;
    MDSpr *sprite;
} Effect;

static Effect effects[MAX_EFFECTS];
static u16 next;

// ---------------------------------------------------------------------------
// oMuerte
//
// Draw_0: "t += 1; draw_sprite_ext(sprExplosion_2, ..., t*8, t*8, 0, c_white,
// 1); if t > 20 instance_destroy()". Empieza a escala 8 (51 px de pantalla) y
// al cuarto frame ya es más grande que el room entero: lo que se ve es un
// fogonazo blanco que se lo come todo.
//
// Aquí los tres primeros tamaños son sprite (hasta la celda de 64 px) y a
// partir de ahí se pone el color de fondo en blanco, que es lo que queda de
// ese sprite gigante. Step_0 además sacude la VISTA cambiándole el tamaño
// (zoom aleatorio de +-1600 sobre 1600): el VDP no escala el plano, así que
// se cambia por la sacudida más fuerte del juego. Documentado en el informe.
// ---------------------------------------------------------------------------
// El color de fondo se cambia por la cola de DMA, en el vblank: PAL_setColor
// escribe la CRAM en el acto, a mitad de frame, y eso deja un frame partido
// (gris arriba, blanco abajo) y en consola de verdad un punto de color en la
// linea donde cayo la escritura.
static const u16 deathWhiteColor = 0x0EEE;
static const u16 roomBgColor     = ROOM_BG_COLOR;

// ---------------------------------------------------------------------------
// oExplosionCruz (la bomba)
//
// Draw_0: "t += 1; draw_sprite_ext(sprExplosion, ..., t*8, t*8, 0, c_white,
// 0.5); if t > 60 instance_destroy()". Igual que oMuerte, el sprite escala a
// t*8: a los tres frames ya es más grande que el room, así que lo que se ve
// es la pantalla entera tapada por un blanco al 50 % durante 60 frames del
// original, y luego se va de golpe. El blancazo.
//
// El VDP no mezcla colores, pero sí se puede cambiar la paleta: las cuatro
// líneas (64 colores) pasan a la mitad de camino hacia el blanco, que es
// exactamente lo que da un blanco al 50 % por encima. Sube y baja por la
// cola de DMA, en el vblank. Desviación: el HUD también se aclara (en el
// original va por encima), porque comparte línea de paleta con los agujeros;
// es blanco y casi no se nota.
// ---------------------------------------------------------------------------
#define BOMB_LIFE   GML_FRAMES(60)

static u16  bombSaved[64];
static u16  bombPal[64];
static u16  bombTimer;
static bool discSaved;                      // ver Effect_bombDisc

// El de los rayos pasa por tres colores seguidos, blanco, rojo y azul, un
// tercio de BOMB_LIFE cada uno y en orden al azar (petición del usuario del
// 2026-12-05). Los canales van en niveles del VDP (0-7); 8 es "hacia el
// máximo".
#define FLASH_STEP  (BOMB_LIFE / 3)

enum { FLASH_WHITE, FLASH_RED, FLASH_BLUE };

// Los seis órdenes posibles.
static const u8 flashOrders[6][3] =
{
    { FLASH_WHITE, FLASH_RED,   FLASH_BLUE  }, { FLASH_WHITE, FLASH_BLUE,  FLASH_RED   },
    { FLASH_RED,   FLASH_WHITE, FLASH_BLUE  }, { FLASH_RED,   FLASH_BLUE,  FLASH_WHITE },
    { FLASH_BLUE,  FLASH_WHITE, FLASH_RED   }, { FLASH_BLUE,  FLASH_RED,   FLASH_WHITE },
};

void Effect_bombCancel(void);

static const u8 *flashOrder;    // el de los rayos en curso; NULL: la bomba
static bool flashShort;         // el en curso es el de un disparo

// La paleta guardada a medio camino del color (tr, tg, tb): 8 o 0 por canal.
static void flashTint(u16 tr, u16 tg, u16 tb)
{
    u16 i;

    for (i = 0; i < 64; i++)
    {
        const u16 c = bombSaved[i];
        // Cada canal (3 bits, en los bits 1-3, 5-7 y 9-11) a medio camino
        // del destino: hacia el 7, (c + 7 + 1) / 2; hacia el 0, c / 2.
        const u16 r = ((((c >> 1) & 7) + tr) >> 1);
        const u16 g = ((((c >> 5) & 7) + tg) >> 1);
        const u16 b = ((((c >> 9) & 7) + tb) >> 1);

        bombPal[i] = (b << 9) | (g << 5) | (r << 1);
    }

    PAL_setColors(0, bombPal, 64, DMA_QUEUE);
}

static void flashColor(u8 color)
{
    if (color == FLASH_RED)       flashTint(8, 0, 0);
    else if (color == FLASH_BLUE) flashTint(0, 0, 8);
    else                          flashTint(8, 8, 8);
}

static void flashStart(const u8 *order)
{
    // Detrás del disco la CRAM aún no está repuesta (va por la cola): la
    // paleta buena es la que guardó Effect_bombDisc.
    if ((bombTimer == 0) && !discSaved) PAL_getColors(0, bombSaved, 64);
    discSaved = FALSE;

    flashShort = FALSE;
    flashOrder = order;
    flashColor(order ? order[0] : FLASH_WHITE);
    bombTimer = BOMB_LIFE;
}

void Effect_bombFlash(void)
{
    flashStart(NULL);
}

void Effect_raysFlash(void)
{
    flashStart(flashOrders[random() % 6]);
}

// ---------------------------------------------------------------------------
// El círculo blanco de la bomba (petición del usuario del 2026-12-04;
// invención)
//
// Un disco que crece desde el power-up, con el juego parado, y que se va
// haciendo transparente hasta que estalla la bomba (src/game.c, bombSeq). El
// VDP no mezcla colores: dentro del disco las celdas del plano B siguen siendo
// las del fondo, pero con la línea PAL0, donde los índices que usa el fondo
// (1-4 y 6-9, que en partida no usa nadie de PAL0) llevan esos mismos colores
// a medio camino del blanco, y el camino se acorta cada frame. El centro va a
// la esquina de celda más cercana (4 px como mucho), así los cuatro
// cuadrantes son el mismo con volteos: res/bombdisc_tab.h
// (tools/ml_bombdisc.py) trae por cada radio los tiles del borde y qué celdas
// van llenas. Los del borde no pueden dejar ver el fondo: son lisos, de un
// verde del fondo aclarado igual (DISC_IDX_RIM) sobre el color de detrás, que
// mientras tanto es ese verde. Van a la VRAM de los iconos de arma del menú,
// que en partida no se ven (el game over y la tienda la vuelven a llenar): 0
// tiles más. Los agujeros, el HUD y los sprites quedan encima.
// ---------------------------------------------------------------------------
#define DISC_FRAMES     3                   // lo que tarda en crecer
#define DISC_ALPHA0     16                  // blanco al nacer, de 16
#define DISC_ALPHA1     3                   // y al acabar
#define DISC_GROUND     0x0262              // el verde de detrás y del borde
#define DISC_IDX_RIM    10                  // en PAL0 (ver ml_bombdisc.py)
#define DISC_BG_IDX     0x03DE              // los índices del fondo: 1-4, 6-9
#define DISC_COLS       40
#define DISC_LINES      32                  // filas del plano

static u16  discBg[DISC_LINES * 64];        // el plano B tal cual
static u16  discMap[DISC_LINES * 64];       // y con el disco
static u16  discPal0[16];
static s16  discCol, discRowC;              // el centro, en celdas
static u16  discAge;
static u16  discDrawn;                      // el radio pintado
static bool discOn;                         // el disco está puesto o por poner

static void discSend(u16 first, u16 last)
{
    DMA_queueDma(DMA_VRAM, &discMap[first * 64], VDP_getPlaneAddress(BG_B, 0, first),
                 (last - first + 1) * 64, 2);
}

// Las celdas de la columna i a cada lado del centro, en la fila 'row': las
// llenas (edge == 0) son las del fondo pasadas a PAL0.
static void discPair(s16 row, s16 i, u16 edge, u16 mirrorFlip)
{
    const u16 first = row * 64;
    const s16 side[2] = { discCol + i, discCol - 1 - i };
    u16 k;

    for (k = 0; k < 2; k++)
    {
        const s16 c = side[k];

        if ((c < 0) || (c >= DISC_COLS)) continue;
        if (edge) discMap[first + c] = k ? (edge ^ mirrorFlip) : edge;
        else      discMap[first + c] = discBg[first + c] & ~TILE_ATTR_PALETTE_MASK;
    }
}

static void discDraw(u16 step)
{
    const u16 base = Menu_spareTiles();
    const u16 solid = TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, base);
    s16 top = DISC_LINES, bottom = -1;
    u16 j;

    DMA_queueDma(DMA_VRAM, (void*)&discTiles[discStep[step][0] * 8], base * 32,
                 discStep[step][1] * 16, 2);

    for (j = 0; j < DISC_ROWS; j++)
    {
        const u8 *d = &discData[discRow[step][j]];
        const u16 full = d[0], n = d[1];
        u16 half;

        if (!(full + n)) break;

        for (half = 0; half < 2; half++)    // 0: de la mitad para abajo
        {
            const s16 row = half ? (discRowC - 1 - j) : (discRowC + j);
            const u16 vflip = half ? TILE_ATTR_VFLIP_MASK : 0;
            u16 i;

            if ((row < 0) || (row >= DISC_ROWS)) continue;
            if (row < top) top = row;
            if (row > bottom) bottom = row;

            for (i = 0; i < full; i++) discPair(row, i, 0, 0);
            for (i = 0; i < n; i++)
                discPair(row, full + i, (solid + d[2 + i]) | vflip, TILE_ATTR_HFLIP_MASK);
        }
    }

    if (bottom >= 0) discSend(top, bottom);
}

// El color c con 'alpha' dieciseisavos de blanco encima.
static u16 discWhiten(u16 c, u16 alpha)
{
    u16 r = (c >> 1) & 7, g = (c >> 5) & 7, b = (c >> 9) & 7;

    r += (((7 - r) * alpha) + 8) >> 4;
    g += (((7 - g) * alpha) + 8) >> 4;
    b += (((7 - b) * alpha) + 8) >> 4;

    return (b << 9) | (g << 5) | (r << 1);
}

static void discPalette(u16 alpha)
{
    const u16 *bg = &bombSaved[PAL3 * 16];
    u16 i;

    for (i = 0; i < 16; i++) discPal0[i] = bombSaved[i];
    for (i = 1; i < 10; i++)
        if (DISC_BG_IDX & (1 << i)) discPal0[i] = discWhiten(bg[i], alpha);
    discPal0[0] = DISC_GROUND;
    discPal0[DISC_IDX_RIM] = discWhiten(DISC_GROUND, alpha);

    PAL_setColors(PAL0 * 16, discPal0, 16, DMA_QUEUE);
}

// Quita el disco: el plano B y PAL0 vuelven a ser los de antes.
static void discEnd(void)
{
    if (!discOn) return;

    discOn = FALSE;
    memcpy(discMap, discBg, sizeof(discMap));
    discSend(0, DISC_LINES - 1);
    PAL_setColors(PAL0 * 16, bombSaved, 16, DMA_QUEUE);
}

void Effect_bombDisc(fix16 x, fix16 y)
{
    u16 r;

    discEnd();

    // La paleta de verdad, para el disco y para el blancazo que viene detrás.
    // Si quedaba otro blancazo, se corta aquí y la buena ya está guardada.
    if (bombTimer)
    {
        bombTimer = 0;
        PAL_setColors(0, bombSaved, 64, DMA_QUEUE);
    }
    else PAL_getColors(0, bombSaved, 64);
    discSaved = TRUE;

    for (r = 0; r < DISC_LINES; r++) Bg_rowTiles(r, &discBg[r * 64]);
    memcpy(discMap, discBg, sizeof(discMap));

    discCol = (F2I(x) + 4) >> 3;
    discRowC = (F2I(y) + 4) >> 3;
    discAge = 0;
    discDrawn = DISC_STEPS;
    discOn = TRUE;
}

bool Effect_bombDiscTick(void)
{
    u16 step;

    if (!discOn) return FALSE;

    if (discAge >= DISC_FRAMES)
    {
        discEnd();
        return FALSE;
    }

    // El último frame, con el radio mayor.
    step = (((discAge + 1) * DISC_STEPS) / DISC_FRAMES) - 1;
    discPalette(DISC_ALPHA0 - ((discAge * (DISC_ALPHA0 - DISC_ALPHA1)) / (DISC_FRAMES - 1)));
    if (step != discDrawn)
    {
        discDraw(step);
        discDrawn = step;
    }
    discAge++;

    return TRUE;
}

// Devuelve la paleta de antes. Lo llaman el final del blancazo y la muerte
// del jugador, que pone su propio blanco en el color de fondo.
void Effect_shotFlash(u16 frames)
{
    if (discOn || discSaved || (bombTimer && !flashShort)) return;

    flashStart(NULL);
    bombTimer = frames;
    flashShort = TRUE;

    // El primer golpe, la pantalla entera en blanco; bombUpdate la deja
    // enseguida a medias.
    {
        u16 i;

        for (i = 0; i < 64; i++) bombPal[i] = 0x0EEE;
        PAL_setColors(0, bombPal, 64, DMA_QUEUE);
    }
}

void Effect_shotFlashCancel(void)
{
    if (flashShort && bombTimer) Effect_bombCancel();
    flashShort = FALSE;
}

bool Effect_flashBusy(void) { return bombTimer || discOn || discSaved; }

void Effect_bombCancel(void)
{
    discEnd();
    discSaved = FALSE;

    if (bombTimer == 0) return;

    bombTimer = 0;
    PAL_setColors(0, bombSaved, 64, DMA_QUEUE);
}

static void bombUpdate(void)
{
    if (bombTimer == 0) return;
    if (--bombTimer == 0) PAL_setColors(0, bombSaved, 64, DMA_QUEUE);
    else if (flashShort && (bombTimer == 2)) flashColor(FLASH_WHITE);
    else if (flashOrder)
    {
        if (bombTimer == (BOMB_LIFE - FLASH_STEP))            flashColor(flashOrder[1]);
        else if (bombTimer == (BOMB_LIFE - (2 * FLASH_STEP))) flashColor(flashOrder[2]);
    }
}

static MDSpr *deathSprite;
// El fogonazo de la muerte va por VStream (ver inc/vramspr.h): sólo hay uno y
// son 3 frames en toda la partida, así que precargarlo (109 tiles) no compensa
// frente a un hueco de 64. Libera 45 tiles para el fondo.
static VStream deathStream;
static u16    deathTimer;
static u8     deathWhite;
static fix16  deathX, deathY;

// Fogonazo y humareda, precargados en VRAM (ver inc/vramspr.h): son los
// frames más gordos del juego (hasta 53 tiles) y subirlos por DMA cada vez
// que cambian se comía el presupuesto del vblank entero.
static u16 explTile[(1 + EXPL_DUST_SIZES) * EXPL_DUST_FRAMES];

// NO_INLINE no es un capricho: con este GCC (m68k 16.2.0, -O2/-O3) al
// integrar place() en Effect_spawn se pierden los desplazamientos de los dos
// campos y 'e->x = x; e->y = y;' se compilan como dos escrituras al offset 0
// de la ranura, que machacan 'phase' y dejan x/y sin inicializar: la
// explosión aparecía en una posición cualquiera, casi siempre fuera de la
// pantalla. Comprobado en el desensamblado (move.w 30(%sp),(%a2) dos veces)
// y con tools/check_codegen.py, que revisa el ROM entero tras cada build.
static NO_INLINE void place(Effect *e)
{
    const s16 ix = F2I(e->x) + EFFECT_SPR_OFF;
    const s16 iy = F2I(e->y) + EFFECT_SPR_OFF;

    // La humareda va a la deriva (xf += 3) y puede acabar fuera: lo que no se
    // ve se aparca, que es como el montador descarta (ver inc/spr.h).
    if (MDSPR_OFFSCREEN(ix, iy)) sprHide(e->sprite);
    else                         sprPos(e->sprite, ix, iy);
}

// ---------------------------------------------------------------------------
// El aro de recoger una nave holo (petición del usuario del 2026-11-27)
//
// No existe ni en MonsterLite ni en el GML: es una señal de que la nave ha
// recogido (activado) una holo. Desde el 2026-11-28 (el usuario lo quiere
// CERRADO y del color de la nave): un aro azul (el de la holo activa) que en
// HOLORING_LIFE frames (medio segundo a 50 Hz) crece de 9 a 14 px de radio,
// sin abrirse nunca, y se apaga parpadeando los últimos HOLORING_BLINK.
//
// Arte: un cuarto de aro de 16x16 por radio (tools/ml_holoring.py,
// HOLORING_FRAMES frames). El aro son cuatro sprites que apuntan a los
// MISMOS 4 tiles con los cuatro volteos, siempre pegados, así que siempre
// está cerrado; crecer es cambiar de frame, que sube por DMA los 4 tiles del
// radio nuevo (VStream, 128 bytes, como mucho HOLORING_FRAMES veces por aro).
// VRAM: 4 tiles, los mismos que antes. Sin random(): no toca la partida.
//
// HOLORING_MAX es 1 (y no puede ser más: los 4 tiles son de un solo aro).
// Cada ranura del pool, aunque esté aparcada, son 34 ciclos por frame en el
// montador (src/spr_a.s); con 3 aros el arnés g8 perdía ~1 % de vueltas.
// Recoger otra holo antes de medio segundo pasa el aro a la nueva.
// holoRingLive evita recorrer el aro cuando no hay ninguno.
//
// Va con los efectos: se para con el tiempo parado y se frena en la cámara
// lenta de la muerte, como las explosiones (Effect_updateWorld).
// ---------------------------------------------------------------------------
#define HOLORING_MAX    1
#define HOLORING_LIFE   25                  // 0,5 s a 50 Hz
#define HOLORING_FRAMES 6                   // radios 9..14 (tools/ml_holoring.py)
#define HOLORING_BLINK  6                   // últimos frames, uno sí y otro no
#define HOLORING_CELL   16                  // el cuarto: 2x2 tiles

// El frame (radio) de cada frame de vida: crece con frenada en los 16
// primeros, round(5 * (1 - (1 - t)^2)), y se queda en el más grande.
static const u8 holoRingFrame[HOLORING_LIFE] =
{
    0, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5
};
_Static_assert(HOLORING_MAX == 1, "un solo hueco de VRAM para el aro");

typedef struct
{
    s16    x, y;                            // centro, en el campo
    u8     age;                             // HOLORING_LIFE = libre
    MDSpr *q[4];                            // arriba izq., arriba der., abajo izq., abajo der.
} HoloRing;

static VStream  holoRingStream;
static HoloRing holoRings[HOLORING_MAX];
static u16      holoRingNext;
static u16      holoRingLive;           // aros en marcha

static void holoRingHide(HoloRing *r)
{
    u16 k;

    for (k = 0; k < 4; k++) sprHide(r->q[k]);
}

// Dibujo: el radio que toca (sube sus tiles si cambia) y los cuatro cuartos
// pegados alrededor del centro.
static void holoRingPlace(const HoloRing *r)
{
    const s16 x0 = r->x - HOLORING_CELL;
    const s16 y0 = r->y - HOLORING_CELL;
    const s16 x1 = r->x;
    const s16 y1 = r->y;

    VStream_frame(&holoRingStream, r->q[0],
                  holoRingSprite.animations[0]->frames[holoRingFrame[r->age]]);

    sprPos(r->q[0], x0, y0);
    sprPos(r->q[1], x1, y0);
    sprPos(r->q[2], x0, y1);
    sprPos(r->q[3], x1, y1);
}

void Effect_initHoloRing(void)
{
    static const u16 flip[4] =
    {
        0, TILE_ATTR_HFLIP_MASK, TILE_ATTR_VFLIP_MASK,
        TILE_ATTR_HFLIP_MASK | TILE_ATTR_VFLIP_MASK
    };
    u16 k;

    // El primer cuarto reserva el hueco (VTile_alloc del frame más gordo, 4
    // tiles) y los otros tres apuntan a él con su volteo.
    holoRings[0].age = HOLORING_LIFE;
    holoRings[0].q[0] = VStream_add(&holoRingStream, &holoRingSprite, PAL1);
    for (k = 1; k < 4; k++)
    {
        MDSpr *s = VSpr_add(&holoRingSprite, PAL1, holoRingStream.base);

        sprAnim(s, 0);
        s->attr |= flip[k];
        holoRings[0].q[k] = s;
    }
    holoRingNext = 0;
    holoRingLive = 0;
}

void Effect_holoRing(fix16 x, fix16 y)
{
    u16 i, slot = holoRingNext;

    for (i = 0; i < HOLORING_MAX; i++)
    {
        if (holoRings[i].age >= HOLORING_LIFE)
        {
            slot = i;
            break;
        }
    }

    if (holoRings[slot].age >= HOLORING_LIFE) holoRingLive++;
    holoRings[slot].x = F2I(x);
    holoRings[slot].y = F2I(y);
    holoRings[slot].age = 0;
    holoRingPlace(&holoRings[slot]);
    holoRingNext = (slot + 1) % HOLORING_MAX;
}

static void holoRingUpdate(void)
{
    u16 i;

    if (holoRingLive == 0) return;

    for (i = 0; i < HOLORING_MAX; i++)
    {
        HoloRing *r = &holoRings[i];

        if (r->age >= HOLORING_LIFE) continue;

        if (++r->age >= HOLORING_LIFE)
        {
            holoRingHide(r);
            holoRingLive--;
            continue;
        }

        if ((r->age >= (HOLORING_LIFE - HOLORING_BLINK)) && (r->age & 1))
            holoRingHide(r);
        else
            holoRingPlace(r);
    }
}

static void holoRingClear(void)
{
    u16 i;

    for (i = 0; i < HOLORING_MAX; i++)
    {
        holoRings[i].age = HOLORING_LIFE;
        holoRingHide(&holoRings[i]);
    }
    holoRingLive = 0;
}

u16 Effect_borrowDeathTiles(u16 count)
{
    if (deathStream.cap < count) SYS_die("mega: no cabe en el fogonazo");
    VStream_invalidate(deathSprite);
    return deathStream.base;
}

void Effect_initAll(void)
{
    u16 i;

    VSpr_load(&explosionSprite, explTile, EXPL_DUST_FRAMES);


    for (i = 0; i < MAX_EFFECTS; i++)
    {
        effects[i].phase = EFF_FREE;
        effects[i].t = 0;
        effects[i].sprite = VSpr_add(&explosionSprite, PAL1, explTile[0]);
    }

    deathSprite = VStream_add(&deathStream, &muerteSprite, PAL1);
    deathTimer = 0;
    deathWhite = FALSE;

    next = 0;
}

static void spawnAt(fix16 x, fix16 y)
{
    u16 i, slot = next;

    // Primero una ranura libre; si no hay, la más antigua.
    for (i = 0; i < MAX_EFFECTS; i++)
    {
        if (effects[i].phase == EFF_FREE)
        {
            slot = i;
            break;
        }
    }

    effects[slot].phase = EFF_FLASH;
    effects[slot].t = 0;
    effects[slot].x = x;
    effects[slot].y = y;
    // size = random(30*0.1): aquí, uno de los tres tamaños de la hoja.
    effects[slot].anim = EXPL_ANIM_DUST + umod3(random());   // % EXPL_DUST_SIZES
    effects[slot].frame = 0;
    effects[slot].tick = 0;

    sprAnimFrame(effects[slot].sprite, EXPL_ANIM_FLASH, 0);
    sprTile(effects[slot].sprite, explTile[EXPL_ANIM_FLASH * EXPL_DUST_FRAMES]);
    place(&effects[slot]);

    next = (slot + 1) % MAX_EFFECTS;
}

void Effect_spawn(fix16 x, fix16 y)
{
    // oExplosion/Create_0: audio_play_sound(aranamorteSnd, .7, false), y en
    // el mismo paso crea un oca, cuyo Create_0 hace
    // audio_play_sound(dustSnd, .5, false).
    // En GameMaker 2022.1 el .7 y el .5 son prioridades, no volúmenes. La
    // ganancia es el "volume" del .yy de cada recurso (aranamorteSnd 0,75,
    // dustSnd 0,70). tools/gm2md_audio.py suma las dos con esas ganancias en
    // una sola muestra (auditoría de audio del 2026-11-29, P5): una petición
    // y un canal, en vez de dos sonidos del mismo grupo en el mismo frame
    // (con un solo canal libre, dust cortaba a aranamorte en el acto).
    Audio_sfx(SFX_ARANA_DUST);

    spawnAt(x, y);
}

void Effect_spawnQuiet(fix16 x, fix16 y)
{
    spawnAt(x, y);
}

void Effect_autoDest(fix16 x, fix16 y)
{
    u16 i, slot = next;

    for (i = 0; i < MAX_EFFECTS; i++)
    {
        if (effects[i].phase == EFF_FREE)
        {
            slot = i;
            break;
        }
    }

    effects[slot].phase = EFF_AUTO;
    effects[slot].life = AUTO_LIFE;
    effects[slot].x = x;
    effects[slot].y = y;
    effects[slot].anim = EXPL_ANIM_DUST;
    effects[slot].frame = 0;
    effects[slot].tick = 0;
#if PORT_NO_SMOKE
    sprHide(effects[slot].sprite);
#else
    place(&effects[slot]);
#endif

    next = (slot + 1) % MAX_EFFECTS;
}

void Effect_death(fix16 x, fix16 y)
{
    // La paleta vuelve a la de verdad antes de que el fogonazo de la muerte
    // ponga su blanco en el color de fondo.
    Effect_bombCancel();

    deathTimer = MUERTE_LIFE;
    deathWhite = FALSE;
    deathX = x;
    deathY = y;

    VStream_frame(&deathStream, deathSprite, muerteSprite.animations[0]->frames[0]);
    sprPos(deathSprite, F2I(x) - (MUERTE_CELL / 2), F2I(y) - (MUERTE_CELL / 2));

    // oMuerte/Step_0 deforma la vista cada frame, y el port lo imitaba con la
    // sacudida del oExplosionCruz (que Game_killPlayer cortaba en el acto).
    // Desde el bloque 12 la muerte es la de MonsterLite: cámara lenta y, al
    // acabar, la sacudida grande (ver Game_killPlayer).
}

bool Effect_deathActive(void)
{
    return deathTimer != 0;
}

static void deathUpdate(void)
{
    u16 frame;

    if (deathTimer == 0) return;

    deathTimer--;

    if (deathTimer == 0)
    {
        sprHide(deathSprite);
        if (deathWhite)
        {
            PAL_setColors(0, &roomBgColor, 1, DMA_QUEUE);
            deathWhite = FALSE;
        }
        return;
    }

    // Los primeros frames son el sprite creciendo; el resto, la pantalla en
    // blanco que deja ese sprite cuando se pasa del tamaño del room.
    frame = MUERTE_LIFE - deathTimer - 1;

    if (frame < MUERTE_FRAMES)
    {
        VStream_frame(&deathStream, deathSprite, muerteSprite.animations[0]->frames[frame]);
        // Recolocado cada frame: justo aquí arranca la sacudida más fuerte
        // del juego y el fogonazo tiene que moverse con el resto.
        sprPos(deathSprite, F2I(deathX) - (MUERTE_CELL / 2), F2I(deathY) - (MUERTE_CELL / 2));
    }
    else if (!deathWhite)
    {
        sprHide(deathSprite);
        PAL_setColors(0, &deathWhiteColor, 1, DMA_QUEUE);
        deathWhite = TRUE;
    }
}

static void kill(Effect *e);

static void toDust(Effect *e)
{
#if PORT_NO_SMOKE
    kill(e);
    return;
#endif

    e->phase = EFF_DUST;
    e->life = DUST_LIFE;
    e->frame = 0;
    e->tick = 0;
    // oca/Create_0: yf = y + choose(20,-20)
    e->y += (random() & 1) ? DUST_OFFY : -DUST_OFFY;

    sprAnimFrame(e->sprite, e->anim, 0);
    sprTile(e->sprite, explTile[e->anim * EXPL_DUST_FRAMES]);
    place(e);
}

static void kill(Effect *e)
{
    e->phase = EFF_FREE;
    sprHide(e->sprite);
}

void Effect_updateAll(void)
{
    deathUpdate();
    Effect_updateWorld();
}

void Effect_updateDeath(void)
{
    deathUpdate();
}

void Effect_updateWorld(void)
{
    u16 i;

    bombUpdate();
    holoRingUpdate();

    for (i = 0; i < MAX_EFFECTS; i++)
    {
        Effect *e = &effects[i];

        if (e->phase == EFF_FREE) continue;

        if (e->phase == EFF_FLASH)
        {
            s16 frame;

            e->t += (fix16)umod230(random());   // % EFFECT_T_STEP

            if (e->t > EFFECT_T_MAX)
            {
                toDust(e);
                continue;
            }

            // El frame n está dibujado a escala n+1.
            frame = F2I(e->t);
            if (frame >= EXPL_FLASH_FRAMES) frame = EXPL_FLASH_FRAMES - 1;

            sprAnimFrame(e->sprite, EXPL_ANIM_FLASH, frame);
            sprTile(e->sprite, explTile[(EXPL_ANIM_FLASH * EXPL_DUST_FRAMES) + frame]);
            // Cada frame, no sólo al nacer: la cámara de la sacudida cambia
            // bajo el efecto y el sprite tiene que seguirla (ver sprPos).
            place(e);
            continue;
        }

        if (e->phase == EFF_AUTO)
        {
            // random_range(0.1, 20) cada frame: aquí, uno de los tres tamaños
            // y uno de los cinco frames, sorteados en cada frame.
            const u16 r = random();
            const u16 a = EXPL_ANIM_DUST + umod3(r);    // % EXPL_DUST_SIZES
            const u16 f = umod5(r >> 4);                // % EXPL_DUST_FRAMES

            if (--e->life == 0)
            {
                // Alarm_0: instance_create(x, y, oEstallido)
                Debris_burst(e->x, e->y);
                kill(e);
                continue;
            }

#if PORT_NO_SMOKE
            (void)a; (void)f;
            sprHide(e->sprite);
#else
            sprAnimFrame(e->sprite, a, f);
            sprTile(e->sprite, explTile[(a * EXPL_DUST_FRAMES) + f]);
            place(e);
#endif
            continue;
        }

        // Polvo.
        if (--e->life == 0)
        {
            kill(e);
            continue;
        }

        // oca/Draw_0: xf += 3; yf += choose(-6,6)
        e->x += DUST_DRIFT;
        e->y += (random() & 1) ? DUST_SHAKE : -DUST_SHAKE;
        place(e);

        // La animación avanza cada 2 frames, desfasada por ranura para no
        // juntar los cuatro cambios de frame (64 tiles cada uno) en el mismo.
        if (++e->tick >= DUST_ANIM_EVERY)
        {
            e->tick = 0;
            if (++e->frame >= EXPL_DUST_FRAMES) e->frame = 0;
            sprAnimFrame(e->sprite, e->anim, e->frame);
            sprTile(e->sprite, explTile[(e->anim * EXPL_DUST_FRAMES) + e->frame]);
        }
    }
}

void Effect_clearAll(void)
{
    u16 i;

    for (i = 0; i < MAX_EFFECTS; i++)
    {
        effects[i].t = 0;
        kill(&effects[i]);
    }

    deathTimer = 0;
    sprHide(deathSprite);
    Effect_bombCancel();
    holoRingClear();

    if (deathWhite)
    {
        PAL_setColors(0, &roomBgColor, 1, DMA_QUEUE);
        deathWhite = FALSE;
    }
}
