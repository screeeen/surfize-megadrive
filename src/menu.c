#include "menu.h"
#include "bg.h"
#include "game.h"
#include "resources.h"
#include "doctor_art.h"
#include "vramspr.h"
#include "hole.h"
#include "audio.h"
#include "campaign.h"
#include "hud.h"
#include "weapon.h"
#include "achieve.h"
#include "powerup.h"

#define COLS            (PLAYFIELD_W / 8)
#define ROW_CREDITS     (GML_POS(1200 * 70 / 100) / 8)      // fila 21
#define ROW_MARQUEE     ((PLAYFIELD_H - GML_LEN(20)) / 8)   // fila 29
#define COL_TEXT        (GML_POS(1600 * 25 / 100) / 8)      // WIDTH_OFFSET 0.25 -> col 10
#define WEAPON_GAP      (GML_LEN(128) / 8)                  // 26 px -> 3 tiles
// Game over (bloque 5, S/gameOverSrc.cs). Desde el 2026-12-03 (petición del
// usuario) con jerarquía y alineado a la izquierda: SCORE, BEST, NEW RECORD!
// y PLAY/GEAR con los glifos grandes (2 filas); LEVEL y COINS con la fuente
// del sistema.
#define GO_COL          4
#define GO_ROW_SCORE    8           // "SCORE n", 8-9
#define GO_ROW_BEST     11          // "BEST n", 11-12
#define GO_ROW_RECORD   14          // NEW RECORD!: 14-16, la ola sube una fila
#define GO_ROW_LEVEL    18
#define GO_ROW_COINS    19
#define GO_COL_NUM      (GO_COL + 12)   // las dos cifras, en columna
#define GO_ROW_OPTIONS  22          // PLAY y GEAR, 22-23
#define GO_COL_PLAY     GO_COL
#define GO_COL_GEAR     (GO_COL + 12)
#define GO_RECORD_TEXT  "NEW RECORD!"
#define GO_RECORD_LEN   11
#define GO_RECORD_EVERY 10          // segundos entre pasadas de la ola

// El doctor (petición del usuario del 2026-12-03): sus 5 cuadros de
// res/sprite/doctor.jpeg, sin añadir nada (tools/ml_doctor.py), en orden
// aleatorio, a la derecha. Línea de paleta 0, en índices libres.
#define DOC_COL         26
// 14x14 tiles en las columnas 26-39, pegado al borde de abajo de lo que se ve
#define DOC_ROW         (((IS_PAL_SYSTEM ? 240 : 224) / 8) - DOC_SIDE)
#define DOC_HOLD        (IS_PAL_SYSTEM ? 150 : 180) // frames por cuadro: 3 segundos
// Sólo se alternan los cuadros con la luz de frente, los tres primeros del
// JPEG (petición del usuario del 2026-12-04); el 4º está a oscuras y el 5º
// tiene la luz de lado.
#define DOC_FRONT       3

// PRUEBA PROVISIONAL (petición del usuario del 2026-12-03): 0 quita la banda
// gris del game over; la tienda y los logros conservan la suya.
#ifndef GO_BAND
#define GO_BAND         0
#endif

// La tienda GEAR (bloque 5, S/StoreMenu.cs:171-618) va en una banda más
// grande, de la fila 3 a la 27.
#define ST_ROW_TOP      3
#define ST_ROW_BOTTOM   27
#define MAP_ALL_ROWS    (PLAYFIELD_H / 8)   // el azul del mapa llena la pantalla entera
#define ST_ROW_TITLE    4
#define ST_ROW_ITEMS    6           // dos filas por arma: nombre y precio, descripción
#define ST_ROW_COINS    15
#define ST_ROW_SHELF    17          // los iconos (4 filas) y el cursor debajo
#define ST_ROW_SELECT   22
#define ST_ROW_NEXT     23
#define ST_ROW_ACH      24          // bloque 10: la entrada a la lista de logros
#define ST_ROW_AUDIO    25
#define ST_ROW_PLAY     26
#define ST_COL_SOUND    2
#define ST_COL_MUSIC    16

// La lista de logros (bloque 10, invención) va en la misma banda que la
// tienda: el título, los tres grupos con su cabecera y BACK.
#define ACH_ROW_TITLE   4
#define ACH_ROW_FIRST   6           // cabecera de PROGRESS; luego, seguido
#define ACH_ROW_BACK    26
#define ACH_COL_MARK    2           // "[*]" / "[ ]"
#define ACH_COL_NAME    6
#define ACH_COL_COINS   28          // "nnnn COINS" alineado a la derecha, hasta la 37
#define ACH_COINS_W     10

// "TAP TO START" (S/menu.cs) parpadea con "t % 100 < 50", t contado por
// llamada a OnGUI: dos por frame de 60 Hz, o sea 25 frames de Update
// encendido y 25 apagado -> 21 f a 50 Hz.
#define SPLASH_BLINK_F  21

// Tiles: los agujeros ocupan 64 y el suelo 16 desde TILE_USER_INDEX.
#define WEAPON_TILES     4                                  // 4x4 por icono



// oMenu/Create_0: los textos de marquesina, uno por arma (en el orden de
// inc/weapon.h). Los dos últimos, de las armas de MonsterLite, son sus
// nombres en la tienda (W/GameAssets.cs): "Circles" y "Moire".
static const char *marquee[WPN_COUNT] = {
    " WHITE BLOCK ", " LASER ", " 3 WAY ", " CIRCLE ", " TRIANGLE OF DESTRUCTION ",
    " CIRCLES ", " MOIRE "
};

// oMenu/Draw_0, rama del splash. Literal del original salvo tres cosas:
//   - SPACE y CURSORS, que en Mega Drive no existen, pasan a START y D-PAD
//     (sin créditos desde el bloque 5, Q13: START empieza);
//   - la firma dice SCREEN IMPLOSION, no REDEFINETECLAS: el GML lleva el
//     nombre viejo y el autor ha confirmado cuál es el bueno.
// El "AND AND" es del original y se deja: es su voz.
static const char *splashText =
    " PRESS START ... D-PAD TO MOVE ... SHOOT ALL THE BUGS AND AND SNAKES ..."
    "SURVIVE FOR GLORY... GAME BY SCREEN IMPLOSION 2012 ";

static s16  barHeight;      // t del original, en píxeles
static s16  scroll;         // scroll de la marquesina
static u16  marqueePos;     // primer carácter visible
static bool marqueeDirty;   // hay que escribir la línea aunque no haya avanzado
static u16  marqueeVis;     // columnas del texto ya en pantalla (scroll > 0)
static u16  prevPad;
static bool inMenu;
static bool staticDrawn;    // logo/iconos ya pintados: son tiles, no hace
                            // falta repetirlos cada frame como el original
static u16  shownWeapon;
static s16  shownBar;
static u16  splashBlink;    // parpadeo de PRESS START
static bool splashShown;

// La cuenta del game over (ver showStep).
static u32  counterK;       // lo que enseña SCORE
static u32  counterC;       // lo que enseña COINS COLLECTED
static u16  scoreRunners;   // corrutinas Show en el bucle de SCORE
static u16  coinWait[24];   // corrutinas en el de COINS, por el frame (mod 24) en que despiertan
static u16  updTick;        // frames de Update (60 Hz) desde que se abrió
static u8   updAcc;         // 6 de Update por cada 5 de 50 Hz
static u32  shownK, shownC;
static bool goDrawn;        // las líneas fijas del game over ya están
static u8   goChoice;       // 0 PLAY, 1 GEAR
static u16  recordT;        // frames de la animación de NEW RECORD!
static u16  docT;           // frames del game over, para el doctor
static u8   docShown;       // el cuadro que está en la VRAM
static u16  docRnd = 0xACE1;    // azar propio: random() es el de la partida
static u8   shownChoice;
static bool shownPlay;

// El fogonazo rojo del fondo (ver flashStep).
static bool flashOn;
static s16  flashCol[16][3];    // el color de ahora, canal a canal, en 1/16 de nivel

// La tienda.
static bool inStore;
static u8   stItem;         // 0-3 las armas de pago, 4 estante, 5 logros, 6 sonido, 7 música, 8 PLAY
static bool stDirty;

// La lista de logros, abierta desde la tienda.
static bool inAch;
static bool achDirty;

static s16  bandTop = -1;   // filas del plano B que ha pisado la banda
static s16  bandBottom = -1;

static void loadDoctor(void);
static void mapOpen(void);

static bool campaignSel;        // modo elegido: FALSE arcade (el de salida)
static bool inMap;
static bool mapDirty;
static bool mapBlue;            // la banda azul y los iconos del mapa están puestos
static void mapClose(void);
static void mapPalette(bool on);
static bool modeDirty;          // la línea MODE del splash o del game over

bool Menu_campaignSelected(void) { return campaignSel; }

#define MODE_TEXT()     (campaignSel ? "MODE: CAMPAIGN" : "MODE: ARCADE  ")

static void clearArea(void)
{
    // oInGameHUD sólo se dibuja "if !instance_exists(oMenu)" (y el HUD de
    // MonsterLite sale de la pantalla fuera de partida), así que al entrar en
    // el menú se quita el HUD con sus mensajes (HUD_clear deja los agujeros
    // que pasan por sus filas). El resto del plano A ya está limpio de texto
    // (lo deja así Menu_leave) y tiene los agujeros, que en el original siguen
    // viéndose detrás del menú: no se tocan.
    HUD_clear();
    VDP_clearTextLine(ROW_MARQUEE);
}

// Escribe 'text' en la fila 'row' del plano A sobre lo que haya de agujeros:
// las celdas sin letra se quedan con el agujero, no con un hueco, y las
// letras que caen encima de un agujero se componen con él (ver
// Hole_drawTextRow), por si la fila cruza el dibujo de algún agujero. Una
// sola escritura de fila, así que no hay frame en que la fila salga a medias.
static void drawRowOverHoles(const char *text, u16 col, u16 row)
{
    Hole_drawTextRow(text, col, row);
}

// La marquesina va en la fila 29 del plano A, encima del fondo, y se mueve
// con el scroll horizontal POR FILA DE TILES: así sólo se desplaza su fila y
// el fondo (plano B) y los agujeros se quedan quietos. En partida el scroll
// vuelve a ser de plano entero, que es lo que usa la sacudida (src/shake.c).
static s16 rowScroll[PLAYFIELD_H / 8];

static void setMenuScrollMode(bool menu)
{
    u16 r;

    // Toda la tabla a cero ANTES de cambiar de modo: en ese momento no hay
    // sacudida (Shake_stop), así que ningún modo ve un valor distinto de 0
    // y el cambio, aunque caiga a mitad de frame, no se nota.
    for (r = 0; r < (PLAYFIELD_H / 8); r++) rowScroll[r] = 0;
    VDP_setHorizontalScrollTile(BG_A, 0, rowScroll, PLAYFIELD_H / 8, CPU);
    VDP_setHorizontalScrollTile(BG_B, 0, rowScroll, PLAYFIELD_H / 8, CPU);
    VDP_setScrollingMode(menu ? HSCROLL_TILE : HSCROLL_PLANE, VSCROLL_PLANE);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_B, 0);
}

// Índices repartidos al cargar, no escritos a mano (ver inc/vramspr.h).
static u16 weaponTileBase;
static u16 weaponMlBase;
static u16 logoTileBase;
static u16 barTile_;

// 80 tiles seguidos que en partida no se ven (los iconos de arma).
u16 Menu_spareTiles(void) { return weaponTileBase; }

// Los tres tilesets del menú van a la VRAM que SGDK no reparte (ver
// VTile_allocSpare): así no pisan el fondo y se suben una sola vez.
void Menu_loadTiles(void)
{
    if (!weaponTileBase)
    {
        weaponTileBase = VTile_allocSpare(weaponTiles.numTile);
        barTile_       = VTile_allocSpare(barTile.numTile);
        logoTileBase   = VTile_allocSpare(logoTiles.numTile);
        // Los dos iconos de MonsterLite (32 tiles) ya no caben en la VRAM
        // sobrante: van a la normal.
        weaponMlBase   = VTile_allocSpare(weaponMlTiles.numTile);
        if (!weaponMlBase) weaponMlBase = VTile_alloc(weaponMlTiles.numTile);
    }

    VDP_loadTileSet(&weaponTiles, weaponTileBase, DMA);
    VDP_loadTileSet(&weaponMlTiles, weaponMlBase, DMA);
    VDP_loadTileSet(&logoTiles, logoTileBase, DMA);
    VDP_loadTileSet(&barTile, barTile_, DMA);
}

void Menu_init(void)
{
    Menu_loadTiles();

    barHeight = 0;
    scroll = PLAYFIELD_W;
    splashBlink = 0;
    splashShown = FALSE;
    marqueePos = 0;
    marqueeDirty = TRUE;
    prevPad = 0;
    inMenu = FALSE;
    inMap = FALSE;
    modeDirty = TRUE;
    staticDrawn = FALSE;
    shownWeapon = 0xFFFF;
    shownBar = -1;
    clearArea();
    setMenuScrollMode(TRUE);
    Hole_holdDraw(TRUE);
}

void Menu_enter(void)
{
    // menu(): el récord se guarda al entrar (oMenu/Create_0)
    if (g_maxKills <= g_kills) g_maxKills = g_kills;

    // Lo que esté pulsado al entrar no cuenta como pulsación nueva (el GML
    // usa keyboard_check_pressed). Sin esto, el B que se mantiene en partida
    // para que corra el tiempo (Q8) contaba como pulsado en el primer frame.
    prevPad = JOY_readJoypad(JOY_1);

    barHeight = 0;
    inMenu = TRUE;
    inStore = FALSE;
    inAch = FALSE;
    inMap = FALSE;
    modeDirty = TRUE;
    staticDrawn = FALSE;

    // menu(): audio_play_sound(menuSong, 1, false)
    Audio_musicTrack(FALSE);
    Audio_menuMusic(TRUE);
    // NEW RECORD!: gameOverSrc.OnGUI llama a playAwesomeWoman en cada pasada
    // mientras lo dibuja (S/gameOverSrc.cs:257-264), o sea varias veces por
    // frame, superpuestas, todo el game over. Con 3 canales eso es un canal
    // reiniciando la voz cada frame (no se oiría): suena una vez, al entrar.
    if (Game_isRecord()) Audio_sfx(SFX_ML_AWESOME);
    shownWeapon = 0xFFFF;
    shownBar = -1;

    // El game over (bloque 5): la cuenta empieza de cero.
    {
        u16 i;

        counterK = counterC = 0;
        scoreRunners = 0;
        for (i = 0; i < 24; i++) coinWait[i] = 0;
        updTick = 0;
        updAcc = 0;
        shownK = shownC = 0xFFFFFFFFUL;
        goDrawn = FALSE;
        goChoice = 0;
        recordT = 0;
        docT = 0;
        docShown = 0;
        shownChoice = 0xFF;
        shownPlay = FALSE;
    }

    // gameOverSrc.Start: con más de 10 puntos el fondo se pone rojo puro
    // (ver flashStep).
    flashOn = (g_score > 10);
    if (flashOn)
    {
        const u16 *base = Bg_palette();
        u16 i;
        // En RAM y no en la pila: va por la cola de DMA, que lee el array en
        // el vblank, cuando esta función ya ha vuelto.
        static u16 red[16];

        for (i = 0; i < 16; i++)
        {
            red[i] = (i == 0) ? base[0] : 0x000E;
            flashCol[i][0] = 14 * 16;       // rojo
            flashCol[i][1] = 0;
            flashCol[i][2] = 0;
        }
        PAL_setColors(BG_PAL * 16, red, 16, DMA_QUEUE);
    }

    clearArea();
    // En la VRAM de los iconos de arma (ver HUD_loadMenuGlyphs).
    HUD_loadMenuGlyphs(weaponTileBase);
    loadDoctor();

    // El fondo y los agujeros se quedan: en el original el menú se dibuja
    // encima del room, que sigue entero detrás. Sólo la banda pisa las filas
    // del fondo que tapa, y Menu_leave las repinta.
    setMenuScrollMode(TRUE);
    Hole_holdDraw(TRUE);
    scroll = 0;
    marqueeDirty = TRUE;
}

void Menu_leave(void)
{
    u16 r;

    Audio_menuMusic(FALSE);
    inMenu = FALSE;
    inStore = FALSE;
    inAch = FALSE;
    inMap = FALSE;
    modeDirty = TRUE;
    staticDrawn = FALSE;

    // Si el fogonazo rojo no había acabado, el fondo vuelve a su paleta.
    if (flashOn)
    {
        PAL_setColors(BG_PAL * 16, Bg_palette(), 16, DMA_QUEUE);
        flashOn = FALSE;
    }

    // La marquesina sube por la cola de DMA (ver drawMarquee). Si en la cola
    // queda la del último frame del menú, se escribiría en el vblank, DESPUÉS
    // de limpiar el plano, y el texto se quedaba pintado encima del campo en
    // la partida siguiente. Se vacía ya, y lo que se borra a continuación
    // queda borrado.
    DMA_flushQueue();
    if (mapBlue)
    {
        mapBlue = FALSE;
        mapPalette(FALSE);
        VDP_loadTileSet(&logoTiles, logoTileBase, DMA);
        VDP_loadTileSet(&weaponTiles, weaponTileBase, DMA);
        bandTop = 0;                // el azul llenaba la pantalla
        bandBottom = MAP_ALL_ROWS - 1;
    }

    // Fuera el texto del menú, fila a fila y dejando los agujeros que pasan
    // por cada una: una sola escritura por fila, sin un frame en que el
    // agujero falte. Y el fondo, sólo en las filas que pisó la banda.
    for (r = 0; r < (PLAYFIELD_H / 8); r++)
    {
        u16 row[64];

        Hole_rowTiles(r, row, planeWidth);
        VDP_setTileMapDataRow(BG_A, row, r, 0, planeWidth, CPU);
    }
    // Las filas con texto encima de los agujeros (PRESS START) ya no lo
    // tienen: se olvidan y sus tiles vuelven a la reserva.
    Hole_forgetText();

    Bg_setCover(-1, -1);
    if (bandTop >= 0) Bg_drawRows(bandTop, bandBottom);
    bandTop = bandBottom = -1;

    setMenuScrollMode(FALSE);
    Hole_holdDraw(FALSE);
}

static void fillBand(s16 top, s16 bottom);

// La barra gris de draw_line_width_color: una línea horizontal de grosor t
// centrada en FIRST_ROW_HEIGHT, que aquí son filas de tiles.
static void drawBar(void)
{
    // x5/4: la banda del GML llega a las filas 12-19 y el game over necesita
    // las 6-25.
    const s16 half = (barHeight * 5) / 4;

    if (barHeight == shownBar) return;
    shownBar = barHeight;

    fillBand((GML_POS(1200 * 53 / 100) - half) / 8, (GML_POS(1200 * 53 / 100) + half) / 8);
}

// Pinta la banda en las filas top..bottom del plano B.
static void fillBand(s16 top, s16 bottom)
{
    s16 r, c;

    // La barra va al PLANO B, no al A, y esto es lo que la arregla.
    //
    // El original pinta una sola línea gruesa (draw_line_width_color) y
    // escribe el texto ENCIMA. Aquí el texto va en tiles del plano A, y en un
    // plano el color 0 no es transparente: pinta el fondo. O sea que cada
    // letra abría un agujero oscuro en la barra, y como además había que
    // saltarse las filas del texto para no taparlo, lo que salía eran franjas
    // grises en vez de una banda.
    //
    // Con la barra en el plano B, que está DETRÁS, el hueco de cada letra
    // deja ver la barra y queda la banda entera con el texto encima, como en
    // el original. La banda pisa las filas del fondo del campo que tapa (que
    // también vive en el plano B); Game_start lo repinta al salir.
    const s16 oldTop = bandTop;
    const s16 oldBottom = bandBottom;
    u16 line[64];

    if (top < 0) top = 0;
    if (bottom >= (PLAYFIELD_H / 8)) bottom = (PLAYFIELD_H / 8) - 1;
    if ((bandTop < 0) || (top < bandTop)) bandTop = top;
    if (bottom > bandBottom) bandBottom = bottom;
    // Un cambio de fondo con el menú abierto no tiene que comerse la banda.
    Bg_setCover(bandTop, bandBottom);

    // Prioridad alta: en el original oMenu va a depth -100, por delante de
    // los objetos del room, y la banda TAPA los paquetes y las réplicas que
    // siguen en el suelo durante el menú. Un plano de prioridad alta queda
    // por encima de los sprites (que van en baja, ver VSpr_add) y el texto,
    // en el plano A alto, encima. Las 64 columnas del plano, no sólo las 40
    // de la pantalla, por si el plano llega desplazado.
    for (c = 0; c < planeWidth; c++) line[c] = TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE, barTile_);

    // Sólo las filas que no estaban ya pintadas, y cada una de una sola
    // escritura: mientras la banda crecía se repintaban todas, celda a celda
    // (hasta 512 escrituras al VDP por frame), y el game over perdía frames.
    for (r = top; r <= bottom; r++)
    {
        if ((oldTop >= 0) && (r >= oldTop) && (r <= oldBottom)) continue;
        VDP_setTileMapDataRow(BG_B, line, r, 0, planeWidth, CPU);
    }
}

// Marquesina: el texto avanza 2 px por frame y se redibuja al pasar un tile.
// La marquesina va en el plano B y se mueve con el scroll por hardware: el
// texto sólo se reescribe cuando avanza un tile entero, en vez de redibujar
// los 40 caracteres cada frame.
static void drawMarquee(const char *text, u16 len)
{
    scroll -= MENU_SCROLL_SPEED;

    if (scroll <= -8)
    {
        scroll += 8;
        marqueePos = (marqueePos + 1) % len;
        marqueeDirty = TRUE;
    }

    // La primera línea se escribe ya al abrir: en el splash el scroll empieza
    // en PLAYFIELD_W y el texto entra deslizándose por la derecha. Antes no
    // se escribía nada hasta que el scroll llegaba a -8, y la fila se quedaba
    // vacía los primeros 164 frames.
    //
    // Mientras el scroll es positivo la línea va recortada a lo que ya ha
    // entrado en pantalla: el plano mide 64 columnas y da la vuelta, así que
    // las últimas columnas del texto asomarían por la izquierda.
    {
        const u16 vis = (scroll > 0) ? (u16)(((PLAYFIELD_W - scroll) / 8) + 1) : (COLS + 1);

        if (vis != marqueeVis)
        {
            marqueeVis = vis;
            marqueeDirty = TRUE;
        }
    }

    if (marqueeDirty)
    {
        char line[COLS + 2];
        u16 i;

        marqueeDirty = FALSE;

        for (i = 0; i <= COLS; i++)
            line[i] = (i < marqueeVis) ? text[(marqueePos + i) % len] : ' ';
        line[COLS + 1] = 0;

        // Por la cola de DMA, en el MISMO vblank que el scroll de abajo.
        // Con VDP_drawText el texto se reescribía en el acto, a mitad de
        // frame, y el scroll (que va en el vblank) no lo compensaba hasta el
        // frame siguiente: durante un frame el texto saltaba 8 px adelante y
        // volvía. Era el temblor de la marquesina.
        VDP_drawTextEx(BG_A, line,
                       TILE_ATTR(VDP_getTextPalette(), VDP_getTextPriority(), FALSE, FALSE),
                       0, ROW_MARQUEE, DMA_QUEUE);
    }

    // Por la cola de DMA también, para que caiga en el mismo vblank que el
    // texto: escribirlo a mitad de frame partía la fila (ver src/shake.c).
    rowScroll[ROW_MARQUEE] = scroll;
    VDP_setHorizontalScrollTile(BG_A, ROW_MARQUEE, &rowScroll[ROW_MARQUEE], 1, DMA_QUEUE);
}

// El estante de armas de la tienda (antes, el selector del interludio del
// GML): los iconos de las que se pueden elegir en la fila 'row' y el cursor
// debajo del arma equipada.
static void drawWeapons(s16 row)
{
    u16 i, tx, ty;

    if (g_weaponIndex == shownWeapon) return;
    shownWeapon = g_weaponIndex;

    for (i = 0; i < WPN_COUNT; i++)
    {
        const s16 col = COL_TEXT + (i * WEAPON_GAP);
        // weapons.png son 5 iconos en fila y weapons_ml.png 2: la fila ty
        // del icono k empieza en ty * (iconos * 4) + k * 4.
        const bool ml = (i >= 5);
        const u16 base = ml ? weaponMlBase : weaponTileBase;
        const u16 perRow = (ml ? 2 : 5) * WEAPON_TILES;
        const u16 k = ml ? (i - 5) : i;

        // Las que no se pueden elegir no se pintan (PIVOT y PARA hasta su
        // récord). Como sólo se añaden, nunca hay que borrar un icono.
        if (!(g_weaponsAvail & (1 << i))) continue;

        for (ty = 0; ty < WEAPON_TILES; ty++)
        {
            for (tx = 0; tx < WEAPON_TILES; tx++)
            {
                const s16 cx = col + tx;

                if (cx >= COLS) continue;

                VDP_setTileMapXY(BG_A,
                                 TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE,
                                                base + (ty * perRow)
                                                + (k * WEAPON_TILES) + tx),
                                 cx, row + ty);
            }
        }
    }

    // El arma elegida se marca debajo (el original le pinta sprite191 encima).
    VDP_clearTextLine(row + WEAPON_TILES);
    VDP_drawText("^", COL_TEXT + (g_weaponIndex * WEAPON_GAP) + 1,
                 row + WEAPON_TILES);
}

// El logo (desde el 2026-11-27 el ARENA de MonsterLite, tools/ml_arena_logo.py,
// en el hueco que tenía el sprite de oMenu: sprite176, 256x256 con el origen en el
// centro) dibujado en la posición de la instancia, que en el room está en
// (832, 608): el centro. Estaba pintado arriba del todo.
#define LOGO_TILES   7
#define LOGO_CX      GML_POS(832)
#define LOGO_CY      GML_POS(608)

// El logo va en el plano A, en las celdas 17-23 x 11-17; las que caen sobre
// dibujo de algún agujero se componen con él. Una celda sólo tiene un tile: con el del
// logo tal cual, donde el logo es transparente se veía el plano B y los seis
// agujeros salían cortados en rectángulo. En el original son sprites, que se
// componen píxel a píxel.
//
// Así que cada celda del logo con agujero debajo se compone (agujeros debajo,
// logo encima: comparten PAL2) y se sube ENCIMA del propio tile del logo: el
// logo sólo se ve en el splash, sus tiles no los usa nadie más y no hace
// falta ni un tile de VRAM nuevo (no queda VRAM sobrante, ver
// VTile_allocSpare). Se compone siempre desde el logo de la ROM, así que
// pintarlo otra vez da lo mismo. La celda entera pasa a prioridad alta, la
// parte de agujero incluida: en el splash no hay sprites encima.
static void drawLogo(void)
{
    u16 tx, ty;
    const s16 col = (LOGO_CX - ((LOGO_TILES * 8) / 2)) / 8;
    const s16 row = (LOGO_CY - ((LOGO_TILES * 8) / 2)) / 8;

    if (staticDrawn) return;
    staticDrawn = TRUE;

    for (ty = 0; ty < LOGO_TILES; ty++)
    {
        for (tx = 0; tx < LOGO_TILES; tx++)
        {
            const u16 t = (ty * LOGO_TILES) + tx;
            u32 cell[8];

            if (Hole_cellPixels(col + tx, row + ty, cell))
            {
                const u32 *logo = logoTiles.tiles + (t * 8);
                u16 w;

                for (w = 0; w < 8; w++)
                {
                    const u32 v = logo[w];
                    u32 m = (v | (v >> 1) | (v >> 2) | (v >> 3)) & 0x11111111;

                    m *= 0xF;
                    cell[w] = (cell[w] & ~m) | v;
                }
                VDP_loadTileData(cell, logoTileBase + t, 1, CPU);
            }

            VDP_setTileMapXY(BG_A,
                             TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE, logoTileBase + t),
                             col + tx, row + ty);
        }
    }
}

// ---------------------------------------------------------------------------
// La cuenta del game over (S/gameOverSrc.cs, Q15: el mismo ritmo acelerado)
//
// gameOverSrc.Update() lanza en CADA frame una corrutina Show nueva y no
// para las anteriores. Cada una, por su cuenta:
//
//     while (counterK < kills)        { counterK += 1; ding; espera 1 frame }
//     while (counterC < earnedCoins)  { counterC += 1; espera 0,4 s = 24 frames }
//
// Aquí no hay corrutinas: se cuenta cuántas hay en cada bucle. Las del de
// SCORE despiertan todos los frames; las del de COINS, cada 24, así que se
// agrupan por el frame (módulo 24) en que despiertan. Un frame de Update:
//   1. despiertan las de COINS de este grupo: cada una suma 1 mientras
//      quepa; las que ya no caben, acaban;
//   2. nace la corrutina nueva y, con las del bucle de SCORE, cada una suma 1
//      mientras quepa; las que ya no caben pasan al de COINS y dan su primer
//      paso en el acto (y despertarán dentro de 24 frames).
// Simulado contra la tabla de docs/MONSTERLITE_GAP.md §2.8: 100/60 acaban en
// los frames de Update 14/42; 1000/300, 45/117; 5000/500, 100/173; 20000/3000,
// 200/417. Igual.
//
// El "ding" sonaba una vez por corrutina, hasta ~200 superpuestos; Q15: uno
// por frame en que sube SCORE (dingSnd a tono 3, bloque 12; antes era un
// golpe de ruido del PSG). CARALLUDO (Fafarre.aiff a tono 2) suena una vez,
// cuando counterK pasa por kills - 1 (S/gameOverSrc.cs:129): con 0 o 1 punto
// no llega a sonar. Lo de no contar mientras la cámara se sacude
// (!globales.shaking): la sacudida de la muerte va antes de abrir el game
// over (Game_killPlayer), así que la cuenta ya empieza al acabar.
// ---------------------------------------------------------------------------
static bool showStep(void)
{
    const u32 kills = g_score;
    const u32 earned = g_coinsEarned;
    const u16 b = updTick % 24;
    u32 add, leaving;

    updTick++;

    add = coinWait[b];
    if (add > (earned - counterC)) add = earned - counterC;
    counterC += add;
    coinWait[b] = (u16)add;

    scoreRunners++;
    add = scoreRunners;
    if (add > (kills - counterK)) add = kills - counterK;
    counterK += add;
    leaving = scoreRunners - add;
    scoreRunners = (u16)add;

    add = leaving;
    if (add > (earned - counterC)) add = earned - counterC;
    counterC += add;
    coinWait[b] += (u16)add;

    return (scoreRunners != 0);
}

// El fogonazo rojo: cada corrutina nueva acerca el color del fondo al suyo
// con Lerp(actual, base, deltaTime · counterK), o sea una fracción
// counterK / 60 por frame de Update. Con counterK >= 60 (unos 11 frames) ya
// es el color de base: un fogonazo de ~0,2 s. Q16: el fondo del port es la
// imagen de ruinas, así que el rojo puro la tapa entera y se le vuelve a dar
// su paleta.
static void flashStep(void)
{
    const u16 *base = Bg_palette();
    // f / 60 en 1/1024: una multiplicación de 16 bits por canal en vez de
    // una división de 32.
    const s16 f1024 = (s16)((((counterK > 60) ? 60 : counterK) * 1024) / 60);
    // En RAM y no en la pila: va por la cola de DMA (ver Menu_enter).
    static u16 pal[16];
    bool done = TRUE;
    u16 i, k;

    for (i = 0; i < 16; i++)
    {
        for (k = 0; k < 3; k++)
        {
            // Canales del VDP en niveles de 0 a 14 (pares), aquí x16.
            const s16 target = (s16)(((base[i] >> (4 * k)) & 0xE) * 16);
            s16 *c = &flashCol[i][k];

            const s16 d = target - *c;
            s16 step = (s16)(((s32)d * f1024) >> 10);

            // Sin pasos de 0 que dejen el color a un pelo del suyo.
            if ((step == 0) && (d != 0) && (f1024 > 0)) step = (d > 0) ? 1 : -1;
            *c += step;
            if (*c != target) done = FALSE;
        }
        pal[i] = (u16)((((flashCol[i][2] / 16) & 0xE) << 8) |
                       (((flashCol[i][1] / 16) & 0xE) << 4) |
                        ((flashCol[i][0] / 16) & 0xE));
    }
    pal[0] = base[0];

    PAL_setColors(BG_PAL * 16, done ? base : pal, 16, DMA_QUEUE);
    if (done) flashOn = FALSE;
}

// Un u32 en decimal, rápido. El sprintf("%lu") de SGDK divide en 32 bits por
// software para cada cifra, y con dos contadores cambiando cada frame el game
// over perdía frames (medido: la cuenta iba al 37 % de su ritmo). Aquí una
// división de 32 entre 16 del 68000 (divu) parte el número en dos mitades de
// cuatro cifras, y cada mitad se escribe con divisiones de 16 bits. Vale
// hasta 655 359 999. Devuelve el final de la cadena.
static char *fmtU32(char *dst, u32 v)
{
    char tmp[12];
    u16 n = 0;
    u16 hi, lo;

    if (v > 655359999UL) v = 655359999UL;
    hi = (u16)(v / 10000);      // divu: cociente de 16 bits
    lo = (u16)(v - ((u32)hi * 10000));

    do { tmp[n++] = '0' + (lo % 10); lo /= 10; } while (lo && (n < 4));
    if (hi)
    {
        while (n < 4) tmp[n++] = '0';
        do { tmp[n++] = '0' + (hi % 10); hi /= 10; } while (hi);
    }
    while (n) *dst++ = tmp[--n];
    *dst = 0;
    return dst;
}

// Etiqueta seguida de un número. Devuelve el final de la cadena.
static char *labelNum(char *dst, const char *label, u32 v)
{
    while (*label) *dst++ = *label++;
    return fmtU32(dst, v);
}

// Escribe una línea de texto en la fila 'row' del plano A, en prioridad
// alta, con espacios hasta 'width' columnas para borrar lo que hubiera.
static void drawLine(const char *text, u16 col, u16 row, u16 width)
{
    char line[COLS + 1];
    u16 n = strlen(text);
    u16 i;

    if (width > COLS) width = COLS;
    for (i = 0; i < width; i++) line[i] = (i < n) ? text[i] : ' ';
    line[width] = 0;
    VDP_drawText(line, col, row);
}

// NEW RECORD!: las letras entran una a una (cada 3 f) y una ola las levanta
// 8 px de una en una; la ola vuelve a pasar cada GO_RECORD_EVERY segundos.
// Sólo se reescribe cuando cambia algo.

// Dos celdas de la fila 'row' vuelven a tener sólo los agujeros, por la cola
// de DMA como las letras: por la CPU la letra salía un frame partida.
static void restoreCells(u16 col, u16 row)
{
    u16 line[64];

    Hole_rowTiles(row, line, planeWidth);
    VDP_setTileMapDataRow(BG_A, &line[col], row, col, 2, DMA_QUEUE_COPY);
}

// La letra i del rótulo, en su sitio (up = 0) o levantada (up = 1). El hueco
// entre palabras no se escribe: no taparía nada más que agujeros.
static void recordLetter(u16 i, u16 up)
{
    const char one[2] = { GO_RECORD_TEXT[i], 0 };

    if (one[0] != ' ') HUD_drawBig(one, GO_COL + (i * 2), GO_ROW_RECORD + 1 - up);
}

static void drawRecord(void)
{
    const u16 intro = GO_RECORD_LEN * 3;
    const u16 every = GO_RECORD_EVERY * (IS_PAL_SYSTEM ? 50 : 60);
    const u16 t = recordT++;
    u16 i;

    if (recordT >= (intro + every)) recordT = intro;
    if (t % 3) return;

    if (t < intro)
    {
        recordLetter(t / 3, 0);
        return;
    }

    // La letra 'i' sube y la anterior vuelve a su sitio.
    i = (t - intro) / 3;
    if (i > GO_RECORD_LEN) return;
    if ((i > 0) && (GO_RECORD_TEXT[i - 1] != ' '))
    {
        restoreCells(GO_COL + ((i - 1) * 2), GO_ROW_RECORD);
        recordLetter(i - 1, 0);
    }
    if ((i < GO_RECORD_LEN) && (GO_RECORD_TEXT[i] != ' '))
    {
        restoreCells(GO_COL + (i * 2), GO_ROW_RECORD + 2);
        recordLetter(i, 1);
    }
}

// Los tiles del doctor van en VRAM que en el game over no se ve (0 tiles más),
// en tres trozos: la del logo del splash (que no vuelve sin reiniciar), la de
// los iconos de MonsterLite y la que dejan las 32 letras en la de los otros
// iconos. Caben 129: DOC_USED y el liso.
static u16 docTile(u16 i)
{
    const u16 logo = logoTiles.numTile;
    const u16 ml = weaponMlTiles.numTile;

    if (i < logo) return logoTileBase + i;
    if (i < (logo + ml)) return weaponMlBase + (i - logo);

    return weaponTileBase + 32 + (i - logo - ml);
}

// Sube los 'n' tiles de 'src' a los huecos desde 'first', un envío por trozo.
static void docUpload(const u32 *src, u16 first, u16 n, TransferMethod tm)
{
    while (n)
    {
        u16 run = 1;

        while ((run < n) && (docTile(first + run) == (docTile(first) + run))) run++;
        VDP_loadTileData(src, docTile(first), run, tm);
        src += run * 8;
        first += run;
        n -= run;
    }
}

static void loadDoctor(void)
{
    u16 i;

    docUpload(doctorTiles.tiles, 0, DOC_USED, DMA);
    for (i = 0; i < 16; i++)
        if (docPalette[i] != 0xFFFF) PAL_setColor((PAL0 * 16) + i, docPalette[i]);
}

static void drawDoctor(void)
{
    const u16 t = docT++;
    u8 frame;

    if (t == 0)
    {
        u16 line[64];
        u16 x, y;

        // Las celdas sin figura se quedan con lo que había (los agujeros).
        for (y = 0; y < DOC_SIDE; y++)
        {
            Hole_rowTiles(DOC_ROW + y, line, planeWidth);
            for (x = 0; x < DOC_SIDE; x++)
            {
                const u16 k = docMap[(y * DOC_SIDE) + x];

                if (k < DOC_USED)
                    line[DOC_COL + x] = TILE_ATTR_FULL(PAL0, TRUE, FALSE, FALSE, docTile(k));
            }
            VDP_setTileMapDataRow(BG_A, &line[DOC_COL], DOC_ROW + y, DOC_COL, DOC_SIDE, DMA_QUEUE_COPY);
        }
    }

    if ((t % DOC_HOLD) == (DOC_HOLD - 1))
    {
        // xorshift de 16 bits; uno de los OTROS cuadros de frente, para que
        // cambie siempre.
        docRnd ^= docRnd << 7;
        docRnd ^= docRnd >> 9;
        docRnd ^= docRnd << 8;
        frame = (docShown + 1 + (docRnd % (DOC_FRONT - 1))) % DOC_FRONT;
        docShown = frame;
        docUpload(doctorTiles.tiles + (frame * DOC_USED * 8), 0, DOC_USED, DMA_QUEUE);
    }
}

// Con récord, la línea BEST parpadea despacio (petición del usuario del
// 2026-12-04).
#define GO_BLINK    32

static void blinkBest(void)
{
    const u16 t = docT % (2 * GO_BLINK);
    u16 line[64];
    char buf[12];
    u16 r;

    if (t == GO_BLINK)
    {
        for (r = GO_ROW_BEST; r < (GO_ROW_BEST + 2); r++)
        {
            Hole_rowTiles(r, line, planeWidth);
            VDP_setTileMapDataRow(BG_A, line, r, 0, COLS, DMA_QUEUE_COPY);
        }
    }
    else if (t == 0)
    {
        HUD_drawBig("BEST", GO_COL, GO_ROW_BEST);
        fmtU32(buf, g_lastScore);
        HUD_drawBig(buf, GO_COL_NUM, GO_ROW_BEST);
    }
}

static void drawGameOver(void)
{
    char buf[COLS + 1];

    // Las líneas fijas: SCORE, BEST y LEVEL (gameOverSrc, 200-264). "LAST
    // SCORE" no se dibuja en el original (Q15).
    if (!goDrawn)
    {
        goDrawn = TRUE;
        HUD_drawBig("SCORE", GO_COL, GO_ROW_SCORE);
        // La palabra y la cifra por separado: el hueco no corta agujeros.
        HUD_drawBig("BEST", GO_COL, GO_ROW_BEST);
        fmtU32(buf, g_lastScore);
        HUD_drawBig(buf, GO_COL_NUM, GO_ROW_BEST);
        sprintf(buf, "LEVEL %u", g_level);
        // drawLine y no drawRowOverHoles, que reescribe la fila entera y se
        // llevaría al doctor.
        drawLine(buf, GO_COL, GO_ROW_LEVEL, strlen(buf));
    }

    // Las cifras sólo crecen mientras cuentan: la nueva tapa a la anterior.
    if (counterK != shownK)
    {
        shownK = counterK;
        fmtU32(buf, counterK);
        HUD_drawBig(buf, GO_COL_NUM, GO_ROW_SCORE);
    }

    if (counterC != shownC)
    {
        shownC = counterC;
        labelNum(buf, "COINS COLLECTED ", counterC);
        drawLine(buf, GO_COL, GO_ROW_COINS, strlen(buf));
    }

    drawDoctor();
    if (Game_isRecord())
    {
        drawRecord();
        blinkBest();
    }

    // PLAY sólo aparece cuando SCORE ha terminado; GEAR, siempre.
    {
        const bool playOn = (counterK >= g_score);

        if ((playOn != shownPlay) || (goChoice != shownChoice))
        {
            shownPlay = playOn;
            shownChoice = goChoice;
            if (playOn) HUD_drawBig("PLAY", GO_COL_PLAY, GO_ROW_OPTIONS);
            HUD_drawBig("GEAR", GO_COL_GEAR, GO_ROW_OPTIONS);
            drawLine((playOn && (goChoice == 0)) ? ">" : " ", GO_COL_PLAY - 2, GO_ROW_OPTIONS + 1, 1);
            drawLine((goChoice == 1) ? ">" : " ", GO_COL_GEAR - 2, GO_ROW_OPTIONS + 1, 1);
        }
    }
}

// ---------------------------------------------------------------------------
// La tienda GEAR (S/StoreMenu.cs, versión gold)
//
// Una fila por arma de pago con su nombre, su descripción y el precio
// ("<n> COINS") o "AVAILABLE!" si ya es tuya; "YOUR COINS"; el estante con
// las armas que se pueden elegir y "SELECT YOUR GEAR: <arma>"; los
// interruptores de sonido y música, y PLAY. Comprar descuenta el saldo y
// EQUIPA el arma (EventHandler, setMeOnly). Con el pad: arriba y abajo
// recorren las opciones, A o START eligen, y en el estante izquierda y
// derecha cambian de arma.
//
// Se descartan el botón del leaderboard y el GEAR, que no hace nada. Los
// iconos de bomba y rayos de la tienda son decorativos y no se portan.
// ---------------------------------------------------------------------------
#define ST_ITEMS        9
#define ST_ITEM_SHELF   4
#define ST_ITEM_ACH     5           // bloque 10
#define ST_ITEM_SOUND   6
#define ST_ITEM_MUSIC   7
#define ST_ITEM_PLAY    8

// W/GameAssets.cs:133-155: nombre, descripción y precio (Q14), en el orden
// de la tienda.
static const u8   storeWeapon[4] = { WPN_LASER, WPN_TWAY, WPN_CIRCULAR, WPN_MOIRE };
static const char *storeName[4]  = { "Laser", "Tway", "Circles", "Moire" };
static const char *storeDesc[4]  = { "fries it all", "Shoots in 3 ways",
                                     "Intelligent energy balls", "High frecuency laser" };
static const u16  storePrice[4]  = { 6000, 12000, 24000, 48000 };

// Nombres para "SELECT YOUR GEAR", en el orden de inc/weapon.h.
static const char *gearName[WPN_COUNT] = {
    "WBLOCK", "LASER", "TWAY", "PIVOT", "PARA", "CIRCULAR", "MOIRE"
};

static void storeOpen(void)
{
    s16 r;

    inStore = TRUE;
    inAch = FALSE;
    stItem = 0;
    stDirty = TRUE;

    // Las líneas grandes del game over van por la cola de DMA: se vacía antes
    // de borrar el plano (ver Menu_leave). Y los iconos del estante vuelven a
    // su VRAM, que el game over usa para letras.
    DMA_flushQueue();
    mapClose();
    VDP_loadTileSet(&weaponTiles, weaponTileBase, DMA);
    VDP_loadTileSet(&weaponMlTiles, weaponMlBase, DMA);

    // El HUD, ya fuera: el plano se borra aquí abajo.
    HUD_hideNow();

    // Fuera el game over (sus filas vuelven a tener sólo agujeros, que la
    // banda tapa) y la banda grande.
    // La fila de la marquesina también: ahí llega el doctor.
    for (r = 0; r < (PLAYFIELD_H / 8); r++) Hole_clearTextRow(r);
    marqueeDirty = TRUE;
    fillBand(ST_ROW_TOP, ST_ROW_BOTTOM);
    shownWeapon = 0xFFFF;
}

static void drawStore(void)
{
    char buf[COLS + 1];
    u16 i;

    drawWeapons(ST_ROW_SHELF);

    if (!stDirty) return;
    stDirty = FALSE;

    drawLine("GEAR", (COLS - 4) / 2, ST_ROW_TITLE, 4);

    for (i = 0; i < 4; i++)
    {
        const bool owned = (g_weaponsBought & (1 << storeWeapon[i])) != 0;
        const u16 row = ST_ROW_ITEMS + (2 * i);

        if (owned) sprintf(buf, "%c%-9s AVAILABLE!", (stItem == i) ? '>' : ' ', storeName[i]);
        else       sprintf(buf, "%c%-9s %u COINS", (stItem == i) ? '>' : ' ', storeName[i], storePrice[i]);
        drawLine(buf, 1, row, COLS - 2);
        drawLine(storeDesc[i], 3, row + 1, COLS - 4);
    }

    labelNum(buf, "YOUR COINS: ", g_coins);
    drawLine(buf, 2, ST_ROW_COINS, COLS - 4);

    sprintf(buf, "%cSELECT YOUR GEAR: %s", (stItem == ST_ITEM_SHELF) ? '>' : ' ',
            gearName[(g_weaponIndex < WPN_COUNT) ? g_weaponIndex : 0]);
    drawLine(buf, 1, ST_ROW_SELECT, COLS - 2);

    // PIVOT y PARA siguen yendo por récord de bajas (GML).
    if (g_nextWeapon == NEXT_WEAPON_DONE) buf[0] = 0;
    else sprintf(buf, "NEXT GEAR AT %lu KILLS", g_nextWeapon + 1);
    drawLine(buf, 2, ST_ROW_NEXT, COLS - 4);

    // Bloque 10: la lista de logros, con cuántos hay conseguidos.
    {
        char *e = labelNum(buf, (stItem == ST_ITEM_ACH) ? ">ACHIEVEMENTS " : " ACHIEVEMENTS ",
                           Achieve_doneCount());

        *e++ = '/';
        fmtU32(e, ACH_COUNT);
        drawLine(buf, 1, ST_ROW_ACH, COLS - 2);
    }

    sprintf(buf, "%cSOUND %s", (stItem == ST_ITEM_SOUND) ? '>' : ' ', g_soundOn ? "ON " : "OFF");
    drawLine(buf, ST_COL_SOUND - 1, ST_ROW_AUDIO, 12);
    sprintf(buf, "%cMUSIC %s", (stItem == ST_ITEM_MUSIC) ? '>' : ' ', g_musicOn ? "ON " : "OFF");
    drawLine(buf, ST_COL_MUSIC - 1, ST_ROW_AUDIO, 12);

    // En el refugio de la campaña, la salida es volver al mapa.
    if (Camp_active()) drawLine((stItem == ST_ITEM_PLAY) ? ">MAP " : " MAP ", (COLS - 5) / 2, ST_ROW_PLAY, 5);
    else drawLine((stItem == ST_ITEM_PLAY) ? ">PLAY" : " PLAY", (COLS - 5) / 2, ST_ROW_PLAY, 5);
}

// ---------------------------------------------------------------------------
// La lista de logros (bloque 10)
//
// Invención: MonsterLite no tiene logros (ver inc/achieve.h). Se abre desde
// la tienda (ACHIEVEMENTS, entre NEXT GEAR y SOUND) y vuelve a ella. Misma
// banda, misma fuente y mismo estilo que la tienda: el título centrado, una
// cabecera por grupo y una línea por logro con "[*]" si está conseguido o
// "[ ]" si no, su nombre y sus monedas. A, B, C o START vuelven.
// ---------------------------------------------------------------------------

// Fuera el texto de la banda (la tienda o la lista), dejando los agujeros,
// que la banda tapa. Los iconos del estante también se van: drawWeapons los
// vuelve a pintar.
static void clearBandText(void)
{
    s16 r;

    for (r = ST_ROW_TOP; r <= ST_ROW_BOTTOM; r++) Hole_clearTextRow(r);
    shownWeapon = 0xFFFF;
}

static void drawAchList(void)
{
    static const char *const group[3] = { "PROGRESS", "SHOP", "POWER-UPS" };
    static const u8 groupFirst[3] = { ACH_FIRST_GAME, ACH_GROUP_SHOP, ACH_GROUP_POWER };
    char buf[COLS + 1];
    u16 row = ACH_ROW_FIRST;
    u16 g, id = 0;

    if (!achDirty) return;
    achDirty = FALSE;

    {
        char *e = labelNum(buf, "ACHIEVEMENTS ", Achieve_doneCount());

        *e++ = '/';
        fmtU32(e, ACH_COUNT);
        drawLine(buf, (COLS - strlen(buf)) / 2, ACH_ROW_TITLE, strlen(buf));
    }

    for (g = 0; g < 3; g++)
    {
        const u16 last = (g < 2) ? groupFirst[g + 1] : ACH_COUNT;

        drawLine(group[g], 1, row++, COLS - 2);

        for (id = groupFirst[g]; id < last; id++, row++)
        {
            char coins[ACH_COINS_W + 1];
            const char *name = Achieve_name(id);
            u16 i, n;

            for (i = 0; i < (COLS - 2); i++) buf[i] = ' ';
            buf[ACH_COL_MARK - 1] = '[';
            buf[ACH_COL_MARK] = Achieve_done(id) ? '*' : ' ';
            buf[ACH_COL_MARK + 1] = ']';
            for (i = 0; name[i]; i++) buf[ACH_COL_NAME - 1 + i] = name[i];

            n = labelNum(coins, "", Achieve_reward(id)) - coins;
            for (i = 0; i < n; i++) buf[ACH_COL_COINS - 1 + (ACH_COINS_W - 6 - n) + i] = coins[i];
            for (i = 0; i < 5; i++) buf[ACH_COL_COINS - 1 + ACH_COINS_W - 5 + i] = "COINS"[i];
            buf[COLS - 2] = 0;
            drawLine(buf, 1, row, COLS - 2);
        }
    }

    drawLine(">BACK", (COLS - 5) / 2, ACH_ROW_BACK, 5);
}

static void achOpen(void)
{
    inAch = TRUE;
    achDirty = TRUE;
    clearBandText();
}

static void achInput(u16 pressed)
{
    if (!(pressed & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START))) return;

    // De vuelta a la tienda, en la misma entrada.
    inAch = FALSE;
    clearBandText();
    stDirty = TRUE;
}

// Una pulsación en la tienda. TRUE si hay que empezar la partida.
static bool storeInput(u16 pressed)
{
    if (pressed & BUTTON_UP)   { stItem = (stItem + ST_ITEMS - 1) % ST_ITEMS; stDirty = TRUE; }
    if (pressed & BUTTON_DOWN) { stItem = (stItem + 1) % ST_ITEMS; stDirty = TRUE; }

    // Izquierda y derecha cambian el arma equipada entre las que se pueden
    // elegir (setMeOnly), y anuncian su nombre. En MonsterLite sólo en el
    // estante; desde el 2026-11-29 en cualquier fila de la tienda (decisión
    // del usuario).
    {
        if (pressed & BUTTON_LEFT)
        {
            s16 w = (s16)g_weaponIndex - 1;

            while ((w >= 0) && !(g_weaponsAvail & (1 << w))) w--;
            // El estante de MonsterLite suena con playShortButton
            // (S/StoreMenu.cs:475); la voz del arma es del GML.
            if (w >= 0) { g_weaponIndex = w; Audio_sfx(SFX_ML_BTN_SHORT); Audio_speech(g_weaponIndex); stDirty = TRUE; }
        }
        if (pressed & BUTTON_RIGHT)
        {
            u16 w = g_weaponIndex + 1;

            while ((w < WPN_COUNT) && !(g_weaponsAvail & (1 << w))) w++;
            if (w < WPN_COUNT) { g_weaponIndex = w; Audio_sfx(SFX_ML_BTN_SHORT); Audio_speech(g_weaponIndex); stDirty = TRUE; }
        }
    }

    if (!(pressed & (BUTTON_A | BUTTON_START | BUTTON_C))) return FALSE;

    stDirty = TRUE;

    if (stItem < 4)
    {
        const u8 w = storeWeapon[stItem];

        if (!(g_weaponsBought & (1 << w)))
        {
            // El botón de compra: playShortButton antes de BuyItem
            // (S/StoreMenu.cs:226), con saldo o sin él.
            Audio_sfx(SFX_ML_BTN_SHORT);
            // PurchaseWithVirtualItem: sin saldo, no pasa nada.
            if (g_coins < storePrice[stItem]) return FALSE;
            g_coins -= storePrice[stItem];
            g_weaponsBought |= (u16)(1 << w);
            // Comprar ya no equipa: hay que forzar el repintado del estante
            // para que salga el icono del arma nueva (verificador 2026-11-29).
            shownWeapon = 0xFFFF;
            // Con la munición de UN paquete de esa arma (decisión del usuario
            // del 2026-11-28; en MonsterLite se compra sin munición).
            g_ammo[w] += Pow_packAmmo(w);
            Game_checkWeapons();
            // Bloque 10: comprar el arma (el orden de storeWeapon es el de
            // los logros). La recompensa entra en el saldo ya.
            Achieve_unlock(ACH_BUY_LASER + stItem);
        }
        // En MonsterLite el botón también equipaba el arma comprada. Desde el
        // 2026-11-29 sólo compra (decisión del usuario): el arma se elige con
        // izquierda/derecha en cualquier fila, y si ya está comprada el botón
        // no hace nada.
        return FALSE;
    }

    if (stItem == ST_ITEM_ACH) { achOpen(); return FALSE; }

    if (stItem == ST_ITEM_SOUND)
    {
        // globales.audioToggle: playShortButton al encenderlo (al apagarlo
        // ya no se oiría), S/globales.cs:457-462.
        g_soundOn = !g_soundOn;
        if (g_soundOn) Audio_sfx(SFX_ML_BTN_SHORT);
        return FALSE;
    }

    if (stItem == ST_ITEM_MUSIC)
    {
        g_musicOn = !g_musicOn;
        Audio_menuMusic(g_musicOn);
        return FALSE;
    }

    if (stItem != ST_ITEM_PLAY) return FALSE;

    if (Camp_active()) { mapOpen(); return FALSE; }

    return TRUE;
}

// ---------------------------------------------------------------------------
// El mapa de la campaña (invención, docs/PLAN_CAMPANA.md): en la banda de la
// tienda, con la fuente del sistema. Cruceta: elegir destino; A, C o START:
// viajar.
// ---------------------------------------------------------------------------
#define MAP_COL0        2               // 6 casillas de 6 columnas: 36 tiles, con aire a los lados
#define MAP_ROW0        6               // 2 filas por casilla
#define MAP_LAST_ROW    (MAP_ROW0 + (CAMP_ROWS * 2))   // la última es la sombra
// Tiles de map_icons.png (tools/map_icons.py): fondo, las seis líneas de una
// casilla, la sombra (arriba-derecha, derecha, esquina, abajo-izquierda,
// abajo) y los iconos.
#define MAP_EXTRA_TILES 2               // al final del PNG (la marca de plaga), a la VRAM de las armas
enum { MT_BG, MT_TL, MT_T, MT_TR, MT_BL, MT_B, MT_BR, MT_SRT, MT_SR, MT_SC, MT_SBL, MT_SB, MT_ICON };

static void mapOpen(void)
{
    s16 r;
    u16 line[64];

    inMap = TRUE;
    inStore = FALSE;
    inAch = FALSE;
    mapDirty = TRUE;

    DMA_flushQueue();
    HUD_hideNow();
    for (r = 0; r < (PLAYFIELD_H / 8); r++) Hole_clearTextRow(r);
    VDP_clearTextLine(ROW_MARQUEE);
    fillBand(0, MAP_ALL_ROWS - 1);

    // Fondo azul del scanner: la banda, con un tile azul liso de la paleta
    // de los sprites (PAL1), y los iconos en la VRAM del logo, que en el mapa
    // no se ve (mapClose lo devuelve).
    if ((mapTiles.numTile - MAP_EXTRA_TILES) > logoTiles.numTile) SYS_die("mapa: no caben los iconos");
    VDP_loadTileData(mapTiles.tiles, logoTileBase, mapTiles.numTile - MAP_EXTRA_TILES, DMA);
    VDP_loadTileData(mapTiles.tiles + ((mapTiles.numTile - MAP_EXTRA_TILES) * 8), weaponTileBase, MAP_EXTRA_TILES, DMA);
    if (!mapBlue) mapPalette(TRUE);
    mapBlue = TRUE;
    {
        u16 c;

        for (r = 0; r < MAP_ALL_ROWS; r++)
        {
            const u16 t = logoTileBase + MT_BG;

            for (c = 0; c < planeWidth; c++) line[c] = TILE_ATTR_FULL(PAL1, TRUE, FALSE, FALSE, t);
            VDP_setTileMapDataRow(BG_B, line, r, 0, planeWidth, CPU);
        }
    }
}

// Colores que el mapa toma prestados mientras está abierto (en el menú no hay
// sprites de partida a la vista): de PAL1, el 5 azul del fondo, el 8 el
// mismo más oscuro (las líneas de barrido), el 9 las líneas y el 10 la sombra; PAL2 y PAL3 son copias de PAL1 con el fondo más
// claro y la línea amarilla (destinos posibles) o verde (la casilla elegida); y el
// color de fondo, que se ve en los bordes de la pantalla, también azul.
static void mapPalette(bool on)
{
    static u16 saved1[4], saved2[16], saved3[16], backdrop;
    static const u16 mine[4] = { 0x0822, 0x0612, 0x0C86, 0x0411 };
    static const u8 idx[4] = { 5, 8, 9, 10 };
    u16 i;

    if (on)
    {
        for (i = 0; i < 4; i++) saved1[i] = PAL_getColor((PAL1 * 16) + idx[i]);
        for (i = 0; i < 16; i++) { saved2[i] = PAL_getColor((PAL2 * 16) + i); saved3[i] = PAL_getColor((PAL3 * 16) + i); }
        backdrop = PAL_getColor(0);
        for (i = 0; i < 4; i++) PAL_setColor((PAL1 * 16) + idx[i], mine[i]);
        for (i = 0; i < 16; i++)
        {
            const u16 c = PAL_getColor((PAL1 * 16) + i);

            PAL_setColor((PAL2 * 16) + i, (i == 5) ? 0x0A44 : (i == 8) ? 0x0833 : (i == 9) ? 0x00EE : c);
            PAL_setColor((PAL3 * 16) + i, (i == 5) ? 0x0A60 : (i == 8) ? 0x0840 : (i == 9) ? 0x00E4 : c);
        }
        PAL_setColor(0, mine[0]);
    }
    else
    {
        for (i = 0; i < 4; i++) PAL_setColor((PAL1 * 16) + idx[i], saved1[i]);
        for (i = 0; i < 16; i++) { PAL_setColor((PAL2 * 16) + i, saved2[i]); PAL_setColor((PAL3 * 16) + i, saved3[i]); }
        PAL_setColor(0, backdrop);
    }
}

// Fuera el azul: la banda gris y el logo en su sitio.
static void mapClose(void)
{
    u16 line[64], c;
    s16 r;

    if (!mapBlue) return;
    mapBlue = FALSE;
    mapPalette(FALSE);
    VDP_loadTileSet(&logoTiles, logoTileBase, DMA);
    VDP_loadTileSet(&weaponTiles, weaponTileBase, DMA);
    // El fondo del campo fuera de la banda y la banda gris dentro.
    bandTop = ST_ROW_TOP;
    bandBottom = ST_ROW_BOTTOM;
    Bg_setCover(bandTop, bandBottom);
    Bg_drawRows(0, ST_ROW_TOP - 1);
    Bg_drawRows(ST_ROW_BOTTOM + 1, MAP_ALL_ROWS - 1);
    for (c = 0; c < planeWidth; c++) line[c] = TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE, barTile_);
    for (r = ST_ROW_TOP; r <= ST_ROW_BOTTOM; r++) VDP_setTileMapDataRow(BG_B, line, r, 0, planeWidth, CPU);
}

void Menu_enterMap(void)
{
    prevPad = JOY_readJoypad(JOY_1);
    inMenu = TRUE;
    staticDrawn = FALSE;
    clearArea();
    setMenuScrollMode(TRUE);
    Hole_holdDraw(TRUE);
    mapOpen();
}

// Una fila del mapa, como el scanner de Solaris: casillas de 6 tiles de ancho y
// 2 de alto con un icono pequeño en el centro y mucho aire alrededor. La
// elegida lleva el contorno verde (PAL3), los destinos posibles el contorno
// amarillo y el fondo más claro (PAL2), la arena con plaga un punto rojo y donde
// estás sale la nave. Detrás del cuadro, una sombra. Una sola
// escritura de la fila.
#define MAP_ICON_UNKNOWN    6
#define MAP_ICON_CLEARED    7
#define MAP_ICON_SHIP       8
#define MAP_W               (CAMP_COLS * 6)
#define MAPT(pal, t)        TILE_ATTR_FULL(pal, TRUE, FALSE, FALSE, logoTileBase + (t))
#define MAPW(pal, t)        TILE_ATTR_FULL(pal, TRUE, FALSE, FALSE, weaponTileBase + (t))
static void mapRow(u16 row)
{
    u16 tiles[MAP_W + 1];
    const u16 k = row - MAP_ROW0, r = k / 2, ty = k & 1;
    u16 c, x, n = 0;

    if (k == (CAMP_ROWS * 2))
    {
        tiles[n++] = MAPT(PAL1, MT_SBL);
        for (x = 1; x < MAP_W; x++) tiles[n++] = MAPT(PAL1, MT_SB);
        tiles[n++] = MAPT(PAL1, MT_SC);
        VDP_setTileMapDataRow(BG_A, tiles, row, MAP_COL0, n, CPU);
        return;
    }

    for (c = 0; c < CAMP_COLS; c++)
    {
        const u16 i = (r * CAMP_COLS) + c;
        const bool vis = Camp_visible(i);
        const u16 ic = !vis ? MAP_ICON_UNKNOWN : (Camp_current() == i) ? MAP_ICON_SHIP
                     : Camp_cleared(i) ? MAP_ICON_CLEARED : Camp_nodes[i].type;
        const u16 base = MT_ICON + (ic * 4) + (ty * 2);
        const bool sick = vis && !Camp_cleared(i) && Camp_infected(i);
        const u16 pal = (Camp_selected() == i) ? PAL3 : (vis && Camp_canGo(i)) ? PAL2 : PAL1;

        tiles[n++] = MAPT(pal, ty ? MT_BL : MT_TL);
        tiles[n++] = sick ? MAPW(pal, ty) : MAPT(pal, ty ? MT_B : MT_T);
        tiles[n++] = MAPT(pal, base);
        tiles[n++] = MAPT(pal, base + 1);
        tiles[n++] = MAPT(pal, ty ? MT_B : MT_T);
        tiles[n++] = MAPT(pal, ty ? MT_BR : MT_TR);
    }
    tiles[n++] = MAPT(PAL1, (k == 0) ? MT_SRT : MT_SR);

    VDP_setTileMapDataRow(BG_A, tiles, row, MAP_COL0, n, CPU);
}

// Un texto centrado en su fila (la fila entera, para borrar lo anterior).
static void centerLine(const char *text, u16 row)
{
    char line[COLS + 1];
    const u16 n = strlen(text);
    u16 i, off = (COLS > n) ? ((COLS - n) / 2) : 0;

    for (i = 0; i < COLS; i++) line[i] = ((i >= off) && (i - off < n)) ? text[i - off] : ' ';
    line[COLS] = 0;
    VDP_drawText(line, 0, row);
}

static void drawMap(void)
{
    char buf[COLS + 8], warn[COLS + 1];
    u16 r;

    if (!mapDirty) return;
    mapDirty = FALSE;

    // Como la pantalla del scanner: arriba la cifra, el título, el mapa, el
    // texto de la casilla y el panel con lo demás.
    sprintf(buf, "%lu", g_coins);
    centerLine(buf, 1);
    centerLine("SCANNER", 3);

    // Lo que ha dado la arena de la que se vuelve.
    buf[0] = 0;
    if (Camp_lastWin() != CAMP_NONE)
    {
        const CampNode *n = &Camp_nodes[Camp_lastWin()];

        if (n->type == CAMP_NEST)          sprintf(buf, "WON: %u AMMO", n->reward * Pow_packAmmo(g_weaponIndex));
        else if (n->type == CAMP_CAPTIVES) sprintf(buf, "WON: AN EXTRA SHIP");
        else if (n->reward)                sprintf(buf, "WON: %u COINS", n->reward);
    }
    centerLine(buf, 26);

    for (r = MAP_ROW0; r <= MAP_LAST_ROW; r++) mapRow(r);

    sprintf(buf, "SHIPS %u", Camp_ships());
    drawLine(buf, 2, 27, 12);
    drawLine("A: GO", 31, 27, 8);

    if (Camp_complete() || Camp_lost())
    {
        centerLine(Camp_complete() ? "CAMPAIGN CLEAR!" : "THE PLAGUE WINS", 24);
        centerLine("PRESS A", 25);
        return;
    }

    warn[0] = 0;
    {
        const u8 s = Camp_selected();
        const CampNode *n = &Camp_nodes[s];

        if (n->type == CAMP_REFUGE)
            strcpy(buf, Camp_infected(s) ? "REFUGE LOST: NO SHOP" : "SHOP AND REST");
        else if (Camp_cleared(s))           strcpy(buf, "ARENA ALREADY CLEAR");
        else if (n->type == CAMP_NEST)      sprintf(buf, "SURVIVE %u S: %u AMMO PACKS", n->goal, n->reward);
        else if (n->type == CAMP_PIT)       sprintf(buf, "SNAKES, KILL %u: %u COINS", n->goal, n->reward);
        else if (n->type == CAMP_CAPTIVES)  sprintf(buf, "RESCUE %u HOLOS: EXTRA SHIP", n->goal);
        else if (n->type == CAMP_SANCTUM)   strcpy(buf, "KILL THE QUEEN");
        else                                sprintf(buf, "KILL %u: %u COINS", n->goal, n->reward);

        if (Camp_infected(s) && n->goal && !Camp_cleared(s) && (n->type != CAMP_SANCTUM))
            strcpy(warn, "PLAGUE: HARDER");
    }
    centerLine(buf, 24);
    centerLine(warn, 25);
}

// TRUE: empezar la arena del nodo al que se ha viajado.
static bool mapInput(u16 pressed)
{
    if (Camp_complete() || Camp_lost())
    {
        if (!(pressed & (BUTTON_A | BUTTON_START | BUTTON_C))) return FALSE;
        Camp_stop();
        Menu_leave();
        Menu_enter();
        return FALSE;
    }

    {
        const u8 old = Camp_selected();

        if (pressed & BUTTON_UP)    Camp_step(CAMP_UP);
        if (pressed & BUTTON_DOWN)  Camp_step(CAMP_DOWN);
        if (pressed & BUTTON_LEFT)  Camp_step(CAMP_LEFT);
        if (pressed & BUTTON_RIGHT) Camp_step(CAMP_RIGHT);
        if (Camp_selected() != old) { mapDirty = TRUE; Audio_sfx(SFX_ML_BTN_SHORT); }
    }

    if (!(pressed & (BUTTON_A | BUTTON_START | BUTTON_C))) return FALSE;

    Audio_sfx(SFX_ML_BTN_LONG);
    mapDirty = TRUE;
    {
        const u8 type = Camp_travel();

        if (type == CAMP_REFUGE)
        {
            if (Camp_shopOpen()) { inMap = FALSE; storeOpen(); }
            return FALSE;
        }
    }

    return !Camp_cleared(Camp_current());
}

bool Menu_update(u16 pad, bool firstTime)
{
    const u16 pressed = pad & ~prevPad;

    prevPad = pad;
    (void)firstTime;

    if (inMap)
    {
        drawMap();
        return mapInput(pressed);
    }

    if (inStore && inAch)
    {
        drawAchList();
        drawMarquee(marquee[(g_weaponIndex < WPN_COUNT) ? g_weaponIndex : 0],
                    strlen(marquee[(g_weaponIndex < WPN_COUNT) ? g_weaponIndex : 0]));
        achInput(pressed);
        return FALSE;
    }

    if (inStore)
    {
        drawStore();
        drawMarquee(marquee[(g_weaponIndex < WPN_COUNT) ? g_weaponIndex : 0],
                    strlen(marquee[(g_weaponIndex < WPN_COUNT) ? g_weaponIndex : 0]));
        return storeInput(pressed);
    }

    if (inMenu)
    {
        // t += STEP hasta FIRST_STEP
        if (barHeight < MENU_FIRST_STEP) barHeight += MENU_STEP;
        if (GO_BAND) drawBar();

        // La cuenta va a 60 Hz como en MonsterLite: 6 frames de Update por
        // cada 5 de los nuestros.
        {
            u16 steps = 1;
            bool dinged = FALSE;
            bool fanfare = FALSE;

            if (++updAcc >= 5) { updAcc = 0; steps = 2; }

            while (steps--)
            {
                const u32 before = counterK;

                showStep();
                if (counterK != before)
                {
                    dinged = TRUE;
                    // counterK sube de uno en uno dentro de cada corrutina:
                    // pasa por todos los valores intermedios.
                    if ((g_score >= 2) && (before < (g_score - 1)) &&
                        (counterK >= (g_score - 1)))
                        fanfare = TRUE;
                }
                if (flashOn) flashStep();
            }
            if (dinged) Audio_sfx(SFX_ML_DING);
            if (fanfare) Audio_sfx(SFX_ML_CARALLUDO);
        }

        // Sin marquesina en el game over (petición del usuario del
        // 2026-12-03); la tienda la conserva.
        drawGameOver();

        if (MENU_CAMPAIGN && (pressed & (BUTTON_UP | BUTTON_DOWN))) { campaignSel = !campaignSel; modeDirty = TRUE; }
        if (modeDirty)
        {
            modeDirty = FALSE;
            if (MENU_CAMPAIGN) drawLine(MODE_TEXT(), 11, ST_ROW_AUDIO, 14);
        }

        if (pressed & (BUTTON_LEFT | BUTTON_RIGHT)) goChoice ^= 1;

        if (pressed & (BUTTON_A | BUTTON_START | BUTTON_C))
        {
            if (goChoice == 1)
            {
                // GEAR: playLongButton (S/gameOverSrc.cs:381). PLAY no suena.
                Audio_sfx(SFX_ML_BTN_LONG);
                storeOpen();
                return FALSE;
            }
            // PLAY sólo cuando la cuenta de SCORE ha terminado.
            if (counterK >= g_score) return TRUE;
        }
        return FALSE;
    }

    drawLogo();
    drawMarquee(splashText, strlen(splashText));

    // "PRESS START" parpadeando donde el GML ponía los créditos (Q13).
    {
        const bool on = (splashBlink < SPLASH_BLINK_F);

        if (++splashBlink >= (2 * SPLASH_BLINK_F)) splashBlink = 0;
        if (on != splashShown)
        {
            splashShown = on;
            // Centrado con el logo (LOGO_CX, 166 px), no con la pantalla:
            // 11 letras de 8 px, 44 a cada lado, a la celda más cercana.
            if (on) drawRowOverHoles("PRESS START", (LOGO_CX - 44 + 4) / 8, ROW_CREDITS);
            else    Hole_clearTextRow(ROW_CREDITS);
        }
    }

    // Arriba y abajo: ARCADE o CAMPAIGN.
    if (MENU_CAMPAIGN && (pressed & (BUTTON_UP | BUTTON_DOWN))) { campaignSel = !campaignSel; modeDirty = TRUE; }
    if (modeDirty)
    {
        modeDirty = FALSE;
        if (MENU_CAMPAIGN) drawRowOverHoles(MODE_TEXT(), 13, ROW_CREDITS + 2);
    }

    // Selector de fondo PROVISIONAL (no está en el original, que no tiene
    // fondos): arriba y abajo recorren los fondos de la ROM.
    if (BG_COUNT > 1)
    {
        if (pressed & BUTTON_UP)   Bg_select(Bg_current() + BG_COUNT - 1);
        if (pressed & BUTTON_DOWN) Bg_select(Bg_current() + 1);
    }

    // Q13: sin créditos, START empieza la partida. A y C también, como en el
    // resto del menú (decisión del usuario, 2026-11-16).
    return (pressed & (BUTTON_A | BUTTON_START | BUTTON_C)) != 0;
}
