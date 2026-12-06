# Plan: modo CAMPAÑA y elementos nuevos

Diseño de partida: artifact https://claude.ai/artifact/J75NsVAmocuWW8qcAM1gSj, secciones "El metajuego de Solaris" y "Elementos nuevos de juego". Todo es invención (no sale de MonsterLite). Escrito el 2026-12-05; nada implementado.

## Equipo

| Agente | Papel |
|---|---|
| `desarrollador` | Programa cada fase |
| `graficos-md` | Presupuesto de VRAM, sprites y paletas, y arte, antes de programar |
| `verificador` | Intenta demostrar que la fase está mal |
| `comercial-md` | Informe de viabilidad, una vez, al principio |
| `audio-md` | Sólo si una fase pide sonidos nuevos |

Orden en cada fase: gráficos (si hay arte) → desarrollador → verificador → el usuario revisa y hace el commit.

## Fase 0: antes de programar

**Respondidas por el usuario el 2026-12-05:** 1 sí, 2 sí, 3 sí, 4 sí, 5 provisionales. La columna "propuesta" queda confirmada.

| # | Pregunta | Propuesta |
|---|---|---|
| 1 | ¿Modo aparte del arcade o lo sustituye? | Aparte, "CAMPAÑA" |
| 2 | ¿Campaña de una sesión o se reabre guardar en SRAM? | Una sesión, sin SRAM |
| 3 | ¿Qué tres pantallas primero? | Ruinas, Nido, Refugio |
| 4 | ¿Se monta ese mínimo jugable? | Sí |
| 5 | ¿Arte nuevo del usuario o provisionales? | Provisionales marcados, hasta que haya arte |

Además:
- El verificador vuelve a medir la línea base. La de `.claude/agents/verificador.md` es anterior a los cambios del 2026-12-05 (niveles, velocidades, música en partida).
- El usuario hace commit del estado actual: es la referencia.

### Prompt: verificador, línea base

> Mide la línea base antes del modo campaña, sin editar código del repo. Ejecuta `tools/measure.sh` sobre el repo y sobre el HEAD del usuario (como indica tu punto 5). Lee `nextTile`, `userTileMaxIndex` y `loadedCount` en menú y en partida, y el tamaño de `out/rom.bin`. Comprueba que el arnés sigue siendo determinista (dos ejecuciones, mismos números). Dime qué ha cambiado respecto a la línea base escrita en tu definición y dame el texto exacto para actualizarla.

### Prompt: comercial-md

> Lee `docs/PLAN_CAMPANA.md`, `docs/MONSTERLITE_DECISIONES.md` y `src/main.c`. Evalúa la viabilidad comercial de arena para Mega Drive tal como está y con la campaña propuesta. Quiero saber qué es bloqueante para vender, qué fases del plan aportan más y cuáles recortarías.

## Criterios comunes a todas las fases

- El modo arcade no cambia: con `PORT_STRESS=1`, mismas bajas que la línea base y vueltas/600 dentro de ±2 %; si un cambio de disposición de ROM mueve más, se explica con medidas.
- `PORT_STRESS`, `PORT_BENCH` y `PORT_PROF` siguen siendo deterministas.
- VRAM medida: `nextTile <= userTileMaxIndex` y `loadedCount < MAX_LOADED` en cada pantalla.
- `make` sin avisos nuevos; `tools/check_header.py` correcto.
- Enemigos nuevos ocupan plazas de los pools actuales (8 arañas, 3 gusanos); no se amplían sin medir.
- Lógica en C separada del hardware.
- Cada invención queda en `docs/MONSTERLITE_DECISIONES.md`.
- Nada destinado al público con `TEST_ALL_WEAPONS=1`.

## Fase 1: esqueleto de la campaña

Archivos: `src/campaign.c`, `inc/campaign.h` (lógica pura), `tests/test_campaign.c`, `src/menu.c` (mapa, como otra pantalla del menú; selector de modo), `src/game.c`, `src/hud.c`.

**Estado (2026-12-05): hecha, pendiente de que el usuario la juegue y haga commit.** Sin pasar por el agente verificador. Para probar deprisa: `make EXTRA_FLAGS="-Wno-unterminated-string-initialization -DCAMPAIGN_TEST_GOAL=2 -DCAMPAIGN_TEST_SHIPS=2"`. Línea base de la fase 0: 562/600 vueltas y 33 bajas; VRAM `nextTile` 1425 de 1440, `loadedCount` 110 de 160. El informe comercial sigue sin lanzar.

Hecho cuando: desde el menú se entra en CAMPAÑA, se elige un nodo en un mapa de texto que cabe en 224 líneas, se juega una arena, se vuelve al mapa; munición y monedas se conservan; morir sin naves acaba la campaña.

### Prompt: desarrollador

> Implementa la fase 1 de `docs/PLAN_CAMPANA.md`, con las respuestas del usuario a la fase 0: [PEGAR RESPUESTAS]. La regla "manda MonsterLite" no cubre este modo: es invención aprobada, y el arcade no debe cambiar. El estado del mapa y sus reglas van en un módulo C sin SGDK, con una prueba que compile con clang en el Mac. El mapa se dibuja con texto, sin arte nuevo; si necesitas tiles, di de dónde salen. Cumple los criterios comunes.

### Prompt: verificador

> Verifica la fase 1 de `docs/PLAN_CAMPANA.md`. Intenta romper: entrar y salir del mapa repetidas veces, morir, ir a la tienda desde el refugio, empezar un arcade después de una campaña (nada debe arrastrarse), RESET de consola, la música (splash, primera partida, récord). Ejecuta la prueba de la lógica con clang y los criterios comunes.

## Fase 2: parámetros por pantalla

Tabla de oleadas, paleta de fondo, objetivo (bajas, tiempo) y premio por nodo. Pantallas: Ruinas, Nido, Refugio.

**Estado (2026-12-05): hecha, sin agentes, pendiente de que el usuario la juegue y haga commit.** Ruinas: matar 20/30, premio 500/1000 monedas. Nido: aguantar 45/60 s de tiempo corriendo, sólo arañas (cada gusano de la oleada es una araña), fondo rojizo, premio 3/6 paquetes de munición del arma equipada. Tabla en `src/campaign.c`.

### Prompt: graficos-md

> Fase 2 de `docs/PLAN_CAMPANA.md`: propón la variante de paleta de la pantalla Nido a partir del fondo actual, sin tiles nuevos. Comprueba el índice 15 (nave holo) y la lectura de texto y enemigos encima. Entrega capturas de las dos pantallas.

### Prompt: desarrollador

> Implementa la fase 2: cada nodo define tabla de oleadas, paleta, objetivo y premio en una tabla de datos. El arcade usa la tabla `mlWaves` de siempre. Usa la paleta que entregó graficos-md.

### Prompt: verificador

> Verifica la fase 2: cada objetivo se cumple y se paga una sola vez; la paleta vuelve a la original al salir (incluidos blancazos de bomba y rayos y el rojo del game over).

## Estado de las fases 3 a 6 (2026-12-05)

Hechas seguidas a petición del usuario, **sin agentes** (ni graficos-md ni verificador ni comercial-md) y con **arte provisional** (`tools/camp_art.py`). Pendientes de que el usuario las juegue y haga commit.

- **Fase 3:** Topo y Saltadora como clases de araña (`src/foes.c`): ocupan sus 8 plazas y su hueco de VRAM.
- **Fase 4:** caja sorpresa (dibujo del power-up réplica) que da por turno HIELO, ESCUDO, IMÁN, MINAS, BUMERÁN y CADENA (`src/gifts.c`). No son armas de la tienda: se suman al disparo normal un rato. Racha: multiplica las monedas hasta x4.
- **Fase 5 (mapa ampliado el 2026-12-06):** rejilla de 6 x 8 = 48 nodos, como el scanner de Solaris (referencia del usuario); se mueve por casillas vecinas con la cruceta; sale del refugio de abajo (fila 7, columna 2) y el santuario está arriba (fila 0, columna 3), oculto hasta limpiar 3 arenas. Mapa en `src/campaign.c` (`layout`): 5 refugios y el resto RUINAS, NIDO, FOSO y CAUTIVOS; el nivel sube de 1 abajo a 7 arriba y la meta y el premio crecen con el nivel (fórmulas en `init()`). La plaga sale del santuario y gana 3 nodos por arena (por cercanía al santuario) (nivel +3; un refugio tomado pierde la tienda; sin refugios se acaba). FOSO (3 agujeros) y CAUTIVOS (recoger 3 naves holo: una nave más).
- **Fase 6:** santuario oculto hasta limpiar 3 arenas, Reina (sólo vulnerable tras embestir), Nodriza, Escupidora y CADENA.

**Fuera, sin hacer:** coste en monedas por salto, Tejedora, Gusano acorazado, ARPÓN, LANZALLAMAS, SELLO, TURBO, SEÑUELO, agujeros vivos, roce que carga bomba, mejoras a elegir en el refugio, que la Reina abra agujeros, fondo propio del santuario (es un tinte).

**Sin verificar:** rendimiento con las clases nuevas (la medida sólo cubre el arcade), el rescate de CAUTIVOS hasta ganarlo, el comportamiento de cada enemigo y ayuda uno a uno jugando, la colisión de la Reina (se dibuja a 24x24 y choca con el radio de la araña), consola real. Nada ajustado jugando.

**Comprobado en emulador:** RESET en mitad de una arena vuelve al splash limpio; tras el blancazo de la bomba y tras el HIELO vuelve el color de la arena.

**Flags de prueba** (con `-Wno-unterminated-string-initialization`): `-DCAMPAIGN_TEST_GOAL=n`, `-DCAMPAIGN_TEST_SHIPS=n`, `-DCAMPAIGN_TEST_NODE=n` (0-47; el santuario es el 3), `-DCAMPAIGN_TEST_GOD`, `-DCAMPAIGN_TEST_BOMB`, `-DCAMPAIGN_FORCE_ENEMY=k` (1 Topo, 2 Saltadora, 3 Nodriza, 4 Escupidora), `-DCAMPAIGN_FORCE_GIFT=g` (0-5), `-DFOE_QUEEN_HP=n`; en arcade, `-DARCADE_TEST_GOD`, `-DARCADE_BOX_F=n`, `-DARCADE_SPIT_LEVEL=n`, `-DARCADE_SPIT_EVERY=n`. VRAM: `nextTile` 1436 de 1440, `loadedCount` 112 de 160.

**Cambios del 2026-12-05 (usuario):** la Escupidora sale en arcade (desde el nivel 3, una de cada 8 arañas, 2 a la vez como mucho) y aguanta 30 golpes; el IMÁN trae volando todas las monedas y paquetes; HIELO, IMÁN, CADENA (balas normales muy rápidas 4 s) y MEGA (cinco zambombazos) salen en arcade con la caja sorpresa cada 15 s; la Escupidora dispara en 8 direcciones. El criterio "el arcade no cambia" cuenta desde estos cambios.

**La campaña vuelve al menú (2026-12-06):** `MENU_CAMPAIGN 1` en `inc/arena.h`; con 0 se oculta el selector MODE (el usuario la había quitado para centrarse en arcade hasta tener el mapa grande).

**MEGA probado y aprobado por el usuario (2026-12-06),** fogonazos incluidos. Para volver a probarlo: `-DGIFT_ONLY_MEGA=1` (todas las cajas lo dan, cada 5 s). Son 2,5 blancazos por segundo: conviene un aviso de fotosensibilidad antes de publicar.

## Fase 3: Topo y Saltadora

- **Topo:** entra en un agujero y sale por otro cercano a la nave; avisa temblando; invulnerable bajo tierra.
- **Saltadora:** camina lenta, se encoge 0,5 s y salta en línea recta a donde estaba la nave.

### Prompt: graficos-md

> Fase 3 de `docs/PLAN_CAMPANA.md`. Mide la VRAM libre real y presupuesta los dos enemigos: tiles, rotaciones, colores en PAL1, sprites por línea y DMA. Cada pantalla carga sólo su reparto: di qué sale para que entre cada uno. Entrega provisionales marcados y su herramienta de conversión. Si algo no cabe, propón qué recortar y para.

### Prompt: desarrollador

> Implementa Topo y Saltadora (fase 3) con el presupuesto y el arte de graficos-md: [PEGAR]. Ocupan plazas del pool de arañas. La velocidad parte de la de las arañas del nivel; todo número nuevo va en `inc/arena.h` marcado como invención. Añade un flag de compilación para forzar cada enemigo y poder probarlo.

### Prompt: verificador

> Verifica la fase 3: colisiones y puntuación de cada enemigo (bala, láser, rayos, bomba, holo, metralla), el Topo bajo tierra, game over con ellos vivos. Peor caso con 8 a la vez: vueltas/600, sprites por línea y VRAM.

## Fase 4: armas, ayudas y racha

MINAS, BUMERÁN, HIELO, ESCUDO, IMÁN y racha de bajas. Sólo en campaña hasta que el usuario diga otra cosa. Mismo ciclo: graficos-md presupuesta, desarrollador implementa, verificador prueba cada arma contra todos los enemigos y la tienda con las armas nuevas.

## Fase 5: la plaga

La plaga avanza tras cada arena, se pueden perder refugios; pantallas Foso (cerrar agujeros: comprobar antes que el dibujo compuesto lo admite) y Cautivos. La lógica del avance se prueba con clang.

## Fase 6: final

Santuario oculto, Nodriza, Escupidora, CADENA y la Reina. Antes de empezar: decidir con el informe comercial y las medidas qué entra.

## Pendiente fuera de la campaña

- Prueba en consola real.
- Bajar la pausa entre niveles a 1 s y el logro de 10000 puntos a 5000 (propuestos, sin decidir).
