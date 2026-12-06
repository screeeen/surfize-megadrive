#include "audio.h"
#include "resources.h"

// ---------------------------------------------------------------------------
// Muestras, prioridades y reparto de canales
//
// MonsterLite lo toca todo por un solo AudioSource con PlayOneShot, que
// superpone tantas voces como haga falta. XGM2 tiene 3 canales PCM: el 1 es
// de la música del menú y del game over (en partida no hay música: Q21
// revocada por el usuario el 2026-11-21) y los efectos y las voces se
// reparten el 2 y el 3 (pickChannel):
//
//   1. el primer canal libre, en el orden 3, 2;
//   2. si no hay ninguno y el nuevo es de lo que se repite (disparo o
//      impacto: tiene grupo), el canal que tenga otro de su grupo (el más
//      viejo);
//   3. si no, el que tenga el sonido de MENOS prioridad, siempre que sea
//      menor o igual que la del nuevo; entre iguales, el más viejo;
//   4. si los dos tienen más prioridad que el nuevo, el nuevo no suena.
//
// El canal 1 no se usa para efectos aunque esté libre en partida: medido con
// tools/measure.sh, un tercer canal sonando cuesta ~14 vueltas de 600 en el
// caso peor (cada canal es una lectura de la ROM por muestra desde el Z80,
// que para al 68000), y además es el que necesita la música.
//
// No se usa SOUND_PCM_CH_AUTO del driver: mira el canal 3 antes que el 2
// aunque el 2 tenga algo menos importante, así que con la bomba (cuatro
// sonidos en el mismo frame, hasta la quinta entrega: ahora es una sola
// muestra) la voz "EXPLOSIONS" cortaba a "BOOM" teniendo el estallido, de
// menos prioridad, en el otro canal. Y el estado del driver
// no ve los sonidos pedidos en el mismo frame (el Z80 aún no los ha
// arrancado): dos en el mismo frame iban al mismo canal. Aquí cada canal
// guarda en RAM cuándo acaba lo suyo (la longitud con las muestras por frame
// que toca de verdad el Z80: 263 en PAL y 221 en NTSC, ver SPF_PAL) y con
// qué prioridad suena, sin leer el estado del Z80. Si aun así el driver
// rechaza la muestra (el Z80 todavía toca en ese canal algo de más
// prioridad), se prueba el otro canal (play()).
//
// Las prioridades no salen de MonsterLite (todo tiene la 128 del AudioSource)
// ni del GML: son del port (invención, docs/PORT_AUDIT_GML.md, bloque 12).
// El criterio: lo que suena una vez y explica lo que pasa (voces, bomba,
// rayos) no lo corta lo que se repite cada pocos frames (disparos, impactos,
// el ding), y lo que se repite se reparte los dos canales.
//
//   15  música del menú (canal 1): nada la corta
//   14  la mezcla de la bomba (BOOM + estallido + EXPLOSIONS): entra siempre
//       y nada la corta, salvo otra bomba (petición del usuario del
//       2026-12-04)
//   13  voces: ARENA, AWESOME, CARALLUDO, repetea, las de arma de la
//       tienda, y la mezcla de los rayos (estallido + RAYS). Las mezclas,
//       desde la quinta entrega, van en una sola muestra y un solo canal
//       (antes, con tres voces en dos canales, el estallido de los rayos se
//       quedaba sin canal)
//    9  recoger paquete o moneda, botones. El paquete (mlPowUp, 1,27 s)
//       baja a 5 pasados PICKUP_DECAY frames (0,3 s en PAL): con 9 toda la
//       muestra, los disparos y los impactos no podían cortarlo y al coger
//       un paquete con una voz sonando en el otro canal el combate se
//       quedaba mudo 1,3 s (auditoría de audio del 2026-11-29, P4).
//    8  el ding de la cuenta (uno por frame)
//    5  disparos (grupo de los disparos) y explosiones de enemigo (bombaXPL;
//       aranamorte, y la mezcla de aranamorte y dust del GML: grupo de los
//       impactos)
//
// Disparos e impactos con la misma prioridad, y cada uno cortando antes a
// uno de su grupo (pickChannel): con dos canales libres de voces, uno se
// queda con los disparos y el otro con los impactos; con uno solo (la voz
// ARENA ocupa el otro los 5 primeros segundos), se turnan. Con los disparos
// a 3 por debajo de los impactos, el impacto de bala (1,42 s) ocupaba los dos
// canales y en combate sonaba 1 disparo de cada 18; con los disparos por
// encima, se perdían los impactos (3 de 18). En MonsterLite se oyen todos.
// ---------------------------------------------------------------------------
#define PRIO_MUSIC      15
#define PRIO_BOMB       14
#define PRIO_VOICE      13
#define PRIO_PICKUP     9
#define PRIO_PICKUP_LATE 5      // el paquete, pasados PICKUP_DECAY frames
#define PRIO_SHOT       5
#define PRIO_XPL        5

// Grupos de lo que se repite cada pocos frames: un sonido de un grupo corta
// antes a otro de su grupo que a uno distinto (pickChannel).
#define GRP_NONE        0
#define GRP_SHOT        1
#define GRP_XPL         2
#define PRIO_DING       8

// Muestras que toca el Z80 en un frame (de vtimer). XGM2 reproduce a
// 52781 / 4 = 13195 Hz en PAL y 13317 Hz en NTSC (drv_xgm2.s80): 263,9 por
// frame a 50 Hz y 221,9 a 60 Hz. Se redondea hacia abajo (la duración sale
// un poco larga, nunca corta) y la cuenta de frames se redondea hacia arriba
// (truncar dejaba el canal libre un frame antes de que acabara), más uno por
// el frame que tarda el Z80 en arrancarla. Hasta el 2026-11-29 eran 266 (de
// una medida que no contaba el frame de arranque): con eso el port daba el
// canal por libre antes de tiempo y el driver rechazaba lo siguiente
// (auditoría de audio, P2; docs/PORT_AUDIT_GML.md, bloque 12).
#define SPF_PAL             263
#define SPF_NTSC            221
#define PCM_FRAMES(len, spf) ((((len) + (spf) - 1) / (spf)) + 1)

// Frames que el paquete lleva la prioridad PRIO_PICKUP antes de bajar a
// PRIO_PICKUP_LATE: 0,3 s en PAL; en NTSC, 0,25 s.
#define PICKUP_DECAY        15

typedef struct
{
    const u8 *data;
    u32       len;
    u16       frames[2];    // PCM_FRAMES(len) en PAL y en NTSC, al compilar
    u8        prio;         // prioridad al empezar
    u8        late;         // pasados PICKUP_DECAY frames (= prio si no baja)
    u8        group;        // GRP_*
} Sample;

#define FR(res) { PCM_FRAMES(sizeof(res), SPF_PAL), PCM_FRAMES(sizeof(res), SPF_NTSC) }
#define S(res, p) { res, sizeof(res), FR(res), p, p, GRP_NONE }
#define SG(res, p, g) { res, sizeof(res), FR(res), p, p, g }
#define SL(res, p, l) { res, sizeof(res), FR(res), p, l, GRP_NONE }

static const Sample samples[SFX_COUNT] =
{
    // Del GML (tools/gm2md_audio.py)
    [SFX_SHOT]         = SG(sfxShot,       PRIO_SHOT, GRP_SHOT),
    [SFX_LASER]        = SG(sfxLaser,      PRIO_SHOT, GRP_SHOT),
    [SFX_ARANAMORTE]   = SG(sfxAranaMorte, PRIO_XPL, GRP_XPL),
    [SFX_ARANA_DUST]   = SG(sfxAranaDust,  PRIO_XPL, GRP_XPL),
    // De MonsterLite (tools/ml2md_audio.py)
    [SFX_ML_SHOT]      = SG(mlShot,        PRIO_SHOT, GRP_SHOT),
    [SFX_ML_WBLOCK]    = SG(mlWBlock,      PRIO_SHOT, GRP_SHOT),
    [SFX_ML_LASER]     = SG(mlLaser,       PRIO_SHOT, GRP_SHOT),
    [SFX_ML_TWAY]      = SG(mlTway,        PRIO_SHOT, GRP_SHOT),
    [SFX_ML_CIRCULAR]  = SG(mlCircular,    PRIO_SHOT, GRP_SHOT),
    [SFX_ML_XPL]       = SG(mlXpl,         PRIO_XPL, GRP_XPL),
    [SFX_ML_POWUP]     = SL(mlPowUp,      PRIO_PICKUP, PRIO_PICKUP_LATE),
    [SFX_ML_REPETEA]   = S(mlRepetea,     PRIO_VOICE),
    [SFX_ML_ARENA]     = S(mlArena,       PRIO_VOICE),
    // La bomba y los rayos, cada uno en una sola muestra (las voces BOOM y
    // EXPLOSIONS o RAYS con el estallido de bombaAmarilla): con la prioridad
    // de las voces, que es lo que llevan dentro.
    [SFX_ML_BOMB_MIX]  = S(mlBombMix,     PRIO_BOMB),
    [SFX_ML_RAYS_MIX]  = S(mlRaysMix,     PRIO_VOICE),
    [SFX_ML_AWESOME]   = S(mlAwesome,     PRIO_VOICE),
    [SFX_ML_CARALLUDO] = S(mlCaralludo,   PRIO_VOICE),
    [SFX_ML_DING]      = S(mlDing,        PRIO_DING),
    [SFX_ML_BTN_SHORT] = S(mlBtnShort,    PRIO_PICKUP),
    [SFX_ML_BTN_LONG]  = S(mlBtnLong,     PRIO_PICKUP),
    // El tic-tac del HIELO: 35 ms, por encima de disparos e impactos.
    [SFX_ICE_TICK]     = S(iceTick,       PRIO_PICKUP),
    [SFX_ICE_TOCK]     = S(iceTock,       PRIO_PICKUP),
    [SFX_MEGA_BOOM]    = S(megaBoom,      PRIO_VOICE),
};

// Las voces de arma de la tienda (triggerSpeech del GML)
static const Sample voice[5] =
{
    S(spk0, PRIO_VOICE), S(spk1, PRIO_VOICE), S(spk2, PRIO_VOICE),
    S(spk3, PRIO_VOICE), S(spk4, PRIO_VOICE),
};

static const u16 musicFrames[2] = FR(musMenu);

// La música que toca Audio_menuMusic: la del splash hasta salir de él.
static bool splashTrack;
// vtimer en que arranca la del splash (0: no hay ninguna esperando).
static u32 splashAt;

// Retardo de la música del splash (petición del usuario del 2026-12-05).
#define SPLASH_DELAY_S      4
// Salido del splash, la canción acaba la vuelta en la que va (o da una, si
// aún esperaba) sin que la corten la partida ni el game over (petición del
// usuario del 2026-12-05); morir sí la para. themeStop es el vtimer en que se para (0: aún no
// ha arrancado). Muestras por segundo que toca el Z80 en PAL y en NTSC:
#define PCM_HZ_PAL          13195
#define PCM_HZ_NTSC         13317
static bool themeLast;      // ya fuera del splash: es la última vuelta
static u32  themeStart;     // vtimer en que arrancó (0: no suena)
static u32  themeStop;
static bool themeTail;      // ya suena la cola fundida (musSplashTail)

#undef S
#undef SG
#undef SL
#undef FR

// Interruptores de la tienda (AudioToggle y musicToggle de MonsterLite,
// S/globales.cs:457-494). Encendidos al arrancar; duran hasta apagar (sin
// SRAM).
bool g_soundOn = TRUE;
bool g_musicOn = TRUE;


static u32 chEnd[3];        // vtimer en que acaba lo que suena (0: libre)
static u8  chPrio[3];       // prioridad al empezar
static u8  chLate[3];       // prioridad pasados PICKUP_DECAY frames
static u32 chBegin[3];      // vtimer en que empezó
static u16 chSeq[3];        // orden de llegada, para desempatar
static u8  chGroup[3];      // GRP_* de lo que suena
static u16 seq;
static u8  region;          // 0: PAL (50 Hz), 1: NTSC (60 Hz); índice de frames[]

void Audio_init(void)
{
    u16 i;

    XGM2_loadDriver(TRUE);

    region = IS_PAL_SYSTEM ? 0 : 1;
    for (i = 0; i < 3; i++)
    {
        chEnd[i] = 0; chPrio[i] = 0; chLate[i] = 0; chBegin[i] = 0;
        chSeq[i] = 0; chGroup[i] = GRP_NONE;
    }
    seq = 0;
}

// La prioridad con la que suena ahora el canal (el paquete baja pasado un
// rato: chLate).
static u8 curPrio(u8 ch, u32 t)
{
    return ((t - chBegin[ch]) >= PICKUP_DECAY) ? chLate[ch] : chPrio[ch];
}

// El canal para un sonido nuevo, o -1. skip: canal que no se mira (el que
// el driver acaba de rechazar), o -1.
static s16 pickChannel(u8 prio, u8 group, s16 skip)
{
    static const u8 order[2] = { SOUND_PCM_CH3, SOUND_PCM_CH2 };
    const u32 t = vtimer;
    s16 best = -1;
    u16 i;

    for (i = 0; i < 2; i++)
        if ((order[i] != skip) && (chEnd[order[i]] <= t)) return order[i];

    // Lo que se repite (disparos e impactos) corta primero a otro de su
    // grupo, el más viejo: así en combate un canal se queda con los disparos y
    // el otro con los impactos, y ninguno de los dos se come al otro.
    if (group != GRP_NONE)
    {
        for (i = 0; i < 2; i++)
        {
            const u8 ch = order[i];

            if (ch == skip) continue;
            if ((chGroup[ch] == group) &&
                ((best < 0) || ((u16)(seq - chSeq[ch]) > (u16)(seq - chSeq[best]))))
                best = ch;
        }
        if (best >= 0) return best;
    }

    {
        // curPrio una vez por canal (se pedía hasta 3 veces por canal; en los
        // frames al límite eso costaba un frame, verificador 2026-11-29).
        u8 bestP = 0;

        for (i = 0; i < 2; i++)
        {
            const u8 ch = order[i];
            u8 p;

            if (ch == skip) continue;
            p = curPrio(ch, t);
            if (p > prio) continue;
            if ((best < 0) || (p < bestP) ||
                ((p == bestP) &&
                 ((u16)(seq - chSeq[ch]) > (u16)(seq - chSeq[best]))))
            {
                best = ch;
                bestP = p;
            }
        }
    }

    return best;
}

// Al driver se le pasa la prioridad de después (late): XGM2 no deja cambiar
// la de un canal que ya suena, y con la de antes rechazaría los disparos que
// el port deja cortar al paquete pasados PICKUP_DECAY frames.
static bool start(const Sample *s, s16 ch)
{
    return XGM2_playPCMEx(s->data, s->len, (SoundPCMChannel)ch, s->late, FALSE, FALSE);
}

static void play(const Sample *s)
{
    s16 ch = pickChannel(s->prio, s->group, -1);

    if (ch < 0) return;

    if (!start(s, ch))
    {
        // El Z80 aún toca en ese canal algo de más prioridad que el port daba
        // por acabado o cortable: se prueba el otro, una vez.
        ch = pickChannel(s->prio, s->group, ch);
        if ((ch < 0) || !start(s, ch)) return;
    }

    chEnd[ch] = vtimer + s->frames[region];
    chPrio[ch] = s->prio;
    chLate[ch] = s->late;
    chBegin[ch] = vtimer;
    chGroup[ch] = s->group;
    chSeq[ch] = ++seq;
}

void Audio_sfx(u8 id)
{
    if (!g_soundOn || (id >= SFX_COUNT)) return;

    play(&samples[id]);
}

void Audio_speech(u16 weaponIndex)
{
    if (!g_soundOn || (weaponIndex >= 5)) return;

    play(&voice[weaponIndex]);
}

void Audio_musicTrack(bool splash)
{
    splashTrack = splash;
}

// El primer final de vuelta de la canción posterior a 'elapsed' frames de
// haber arrancado, un frame antes para que el bucle no vuelva a empezar.
static u32 themePassEnd(u32 elapsed)
{
    const u32 fps = IS_PAL_SYSTEM ? 50 : 60;
    const u32 hz = IS_PAL_SYSTEM ? PCM_HZ_PAL : PCM_HZ_NTSC;
    u32 k = 1;

    while (((k * sizeof(musSplash) * fps) / hz) <= elapsed) k++;

    return ((k * sizeof(musSplash) * fps) / hz) - 1;
}

void Audio_splashMusic(void)
{
    splashTrack = TRUE;
    splashAt = vtimer + (SPLASH_DELAY_S * (IS_PAL_SYSTEM ? 50 : 60));
}

void Audio_themeOnce(void)
{
    splashTrack = TRUE;
    Audio_menuMusic(TRUE);
    if (!themeStart) return;            // música apagada

    themeLast = TRUE;
    themeStop = themeStart + themePassEnd(0);
}

void Audio_splashLeave(void)
{
    if (themeStart) themeStop = themeStart + themePassEnd(vtimer - themeStart);
    else if (!splashAt) return;         // música apagada: nada que acabar

    themeLast = TRUE;
}

void Audio_splashEnd(void)
{
    if (!themeLast) return;

    themeLast = FALSE;
    Audio_menuMusic(FALSE);
}

// La última vuelta no acaba en seco: cuando le queda lo que dura la cola, se
// cambia el bucle por musSplashTail, que es ese mismo trozo fundido. Si se
// sale del splash con menos por delante, se entra en la cola a la altura que
// toque (en múltiplos de 256, que es lo que pide XGM2).
static void themeFade(void)
{
    const u32 fps = IS_PAL_SYSTEM ? 50 : 60;
    const u32 hz = IS_PAL_SYSTEM ? PCM_HZ_PAL : PCM_HZ_NTSC;
    const u32 tailF = (sizeof(musSplashTail) * fps) / hz;
    const u32 left = themeStop - vtimer + 1;
    u32 skip;

    if (left > tailF) return;

    skip = (((tailF - left) * hz) / fps) & ~255UL;
    XGM2_playPCMEx(musSplashTail + skip, sizeof(musSplashTail) - skip, SOUND_PCM_CH1,
                   PRIO_MUSIC, FALSE, FALSE);
    themeTail = TRUE;
}

void Audio_update(void)
{
    if (themeLast && themeStop && !themeTail && (vtimer < themeStop)) themeFade();

    if (splashAt && (vtimer >= splashAt))
    {
        const bool last = themeLast;

        themeLast = FALSE;
        splashTrack = TRUE;             // el game over puede haber cambiado
        Audio_menuMusic(TRUE);
        if (last)
        {
            themeLast = TRUE;
            themeStop = themeStart + themePassEnd(0);
        }
    }
    else if (themeLast && themeStop && (vtimer >= themeStop))
    {
        themeLast = FALSE;
        Audio_menuMusic(FALSE);
    }
}

void Audio_menuMusic(bool on)
{
    // Mientras la canción del splash da su última vuelta, ni la partida
    // (Menu_leave) ni el game over (Menu_enter) la tocan. Sólo el
    // interruptor de la tienda, que apaga g_musicOn, la corta.
    if (themeLast && g_musicOn) return;

    // Parar, o tocar ya (el interruptor de la tienda), anula la espera.
    splashAt = 0;
    themeLast = FALSE;
    themeStart = 0;
    themeStop = 0;
    themeTail = FALSE;

    if (on && g_musicOn)
    {
        // La del game over suena una vez, como en el original; la del splash,
        // en bucle. Van siempre al canal 1, con la prioridad máxima: ningún
        // efecto las corta.
        if (splashTrack)
        {
            XGM2_playPCMEx(musSplash, sizeof(musSplash), SOUND_PCM_CH1, PRIO_MUSIC, FALSE, TRUE);
            chEnd[SOUND_PCM_CH1] = 0xFFFFFFFF;
            themeStart = vtimer;
        }
        else
        {
            XGM2_playPCMEx(musMenu, sizeof(musMenu), SOUND_PCM_CH1, PRIO_MUSIC, FALSE, FALSE);
            chEnd[SOUND_PCM_CH1] = vtimer + musicFrames[region];
        }
        chPrio[SOUND_PCM_CH1] = PRIO_MUSIC;
        chLate[SOUND_PCM_CH1] = PRIO_MUSIC;
        chBegin[SOUND_PCM_CH1] = vtimer;
        chGroup[SOUND_PCM_CH1] = GRP_NONE;
        chSeq[SOUND_PCM_CH1] = ++seq;
    }
    else
    {
        XGM2_stopPCM(SOUND_PCM_CH1);
        chEnd[SOUND_PCM_CH1] = 0;
        chPrio[SOUND_PCM_CH1] = 0;
        chLate[SOUND_PCM_CH1] = 0;
    }
}
