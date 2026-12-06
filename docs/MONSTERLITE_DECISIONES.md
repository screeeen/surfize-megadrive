# Decisiones del usuario sobre MonsterLite (2026-11-15)

Respuestas a las preguntas abiertas de `docs/MONSTERLITE_GAP.md` §6. Mandan sobre lo que diga ese documento. El desarrollador las incorpora a §6 al trabajar cada bloque.

| Q | Tema | Decisión |
|---|---|---|
| Q1 | Escala | Apaisado, 1 unidad = 20 px. FixedUpdate 1:1, Update ÷1.2. |
| Q2 | Gusanos | Se mantienen **los dos gusanos del GML con su longitud** (12 y 10 partes); la decisión 4 sigue vigente. Se les aplica el resto de MonsterLite (velocidad, IA, hp, eslabones que no paran balas). |
| Q3 | Topes de población | Valores de MonsterLite, **recortados hasta donde aguante la consola** (medido con `tools/measure.sh`). Cada recorte se documenta. |
| Q4 | Arañas | Tope de **8**. |
| Q5 | Doble puntuación de la bala fina contra araña | **Se corrige**: toda baja suma el nivel. |
| Q6 | Agujeros y aparición | **Hexágono de MonsterLite centrado en pantalla.** La nave nace donde lo sitúe MonsterLite respecto al hexágono, recalculado para el hexágono centrado. |
| Q7 | Control | **4 px/f normalizado**: la misma velocidad en todas las direcciones. |
| Q8 | Congelar el tiempo | **El tiempo corre solo mientras se mantiene pulsado un botón**: B por defecto, pendiente de que el usuario pida otro. Sustituye a "KEEP YOUR FINGER ON SCREEN". |
| Q9 | Armas del GML | **Conviven**: las de MonsterLite se compran en la tienda, y las del GML se mantienen con su desbloqueo por récord. |
| Q10 | Munición entre partidas | **Se conserva hasta apagar la consola**; no se guarda en SRAM. |
| Q11 | Arte | **Solo la moneda y los iconos de MOIRE y CIRCULAR** se convierten desde el arte de MonsterLite; el resto sigue saliendo de GameMaker. La decisión 3 se reabre solo para eso. |
| Q12 | Fallos de armas y drops | **Se corrigen los cuatro**: cadencia propia de CIRCULAR (4 f), sin la cuarta bola superpuesta, WBLOCK hacia donde apunta, y las monedas ya no se pierden. |
| Q13 | Créditos de recreativa | **Se quitan**: START empieza la partida. |
| Q14 | Precios | **Se mantienen**: 6000 / 12000 / 24000 / 48000. |
| Q15 | Contadores del game over | **Mismo ritmo acelerado que el original**, con un "ding" por frame. "LAST SCORE" no se dibuja, igual que en el original. |
| Q16 | Fondo y fuente | **Se queda la imagen de ruinas del port**, sin color por nivel. Los textos nuevos van con la fuente del sistema. |
| Q17 | Hitstop | **Sí**: 1-2 frames por baja con bala, 5 frames con bomba y rayos. |
| Q18 | Logros | **Todos los grupos propuestos** (progreso, tienda, power-ups) y **cada logro se recompensa con monedas**. Las cantidades son invención: el desarrollador las propone y se le consultan al usuario antes de cerrarlas. |
| Q19 | Tutorial | **Solo una pantalla de instrucciones** la primera vez, sin la línea "AVOID THE HOLES". |
| Q20 | Sacudida grande | **Solo desplazamiento, al tamaño original** (±80/±60 px), sin zoom. |
| Q21 | Música | **Se convierten las 5 pistas `.xm`** de MonsterLite. |

## Decisiones añadidas durante el bloque 2 (2026-11-15)

| Tema | Decisión |
|---|---|
| Q8: botón B y el depurador de gráficos (`GFXDEBUG=1`) | **Con el panel del depurador abierto, el tiempo no se congela** y B sigue siendo del depurador. La ROM normal no cambia. |
| Aparición de la nave | **(160, 17)**, como en el original: 103 px por encima del centro del hexágono. Que quede bajo el HUD provisional se acepta hasta el bloque 9. |
| Orientación inicial de la nave | **Hacia arriba**, como ahora (desviación deliberada respecto a MonsterLite, que mira a la derecha). |

## Decisiones añadidas al cerrar el bloque 2 (2026-11-15)

| Tema | Decisión |
|---|---|
| Agujeros y aparición de la nave (**sustituye a Q6** y a la aparición en (160, 17)) | **Vuelven como estaban antes del bloque 2**: el anillo de 6 agujeros del port y la aparición de la nave del commit `4628c56` (bloque 1, anterior al bloque 2). El resto del bloque 2 se mantiene: velocidad, wrap, radio, congelar con B y arañas en un agujero al azar. |
| Armas que están en los dos juegos (WBLOCK, LASER, 3WAY/TWAY) | **Una sola versión de cada una, con los valores de MonsterLite**, y se consiguen **por compra** (WBLOCK gratis). PIVOT, PARA, BOMBA y RAY siguen desbloqueándose por récord, como en el GML. CIRCULAR y MOIRE, por compra. |

## Decisiones del 2026-11-16

| Tema | Decisión |
|---|---|
| Movimiento de la nave (**sustituye a Q7** y al wrap sin margen del bloque 2) | **Como en el GML (surfize)**: `acc = 6` por eje (1,44 px/f), sin normalizar la diagonal, y wrap con margen `offSet = 15` (3 px). |
| Color del fondo | Las ruinas en **verde oscuro y con menos brillo**. |
| Color de los agujeros | **Verdes, un poco más claros** que el negro original. El reborde rojo de cuando sale un gusano se queda. |
| Logo de Screen Implosion al arrancar | **Se convierte desde el arte de MonsterLite** (`screenImplosionLogo_inv_Square_1800.png`). La decisión 3 se reabre también para él. |
| Botones A y C | **Hacen lo mismo que B en partida** (el tiempo corre mientras se mantiene A, B o C; el aviso pasa a "HOLD A/B/C") **y lo mismo que A en el menú** (en el splash, A y C empiezan la partida igual que START; en el game over y la tienda ya aceptaban A, C y START). |

## Decisiones del 2026-11-20 (bloque 8)

| Tema | Decisión |
|---|---|
| Nave holo inactiva | **También muere cuando la toca una araña o una cabeza**, como en MonsterLite: `collideAndDie` sólo se habilita al activarla, pero Unity manda `OnTriggerEnter` también a los componentes desactivados. Mismos radios y misma explosión que la activa, en partida y fuera de ella. |
| Seguimiento de los eslabones del gusano | **Se mantienen las migas de 8 px de MonsterLite** (`segmentSpacing` 0,4 u) en lugar del `stepdelay` del GML. Los gusanos siguen siendo los dos del GML con 12 y 10 eslabones (Q2); la decisión 4 queda en "longitud fiel" en número de eslabones. |

## Decisiones del 2026-11-20 (bloque 9)

| Tema | Decisión |
|---|---|
| Fondo por nivel (Q16) | **No se porta `setCameraLevelColor`**: se queda la imagen de ruinas sin color por nivel. |
| Deslizamiento del HUD | **El HUD entra y sale deslizándose como en MonsterLite** (en el port, a escalones de una fila de 8 px). |
| Sombra | **Todas las fuentes llevan sombra** (la grande, la del sistema y las demás del HUD, los mensajes, los menús y las pantallas), **pintada en los tiles de la fuente**, sin segunda capa ni escrituras por frame. Sin sacrificar nada visible por VRAM. |
| Línea de arriba | **`BULLETS<n> <n>SCORE`**: la cifra de las balas pegada a BULLETS y la de la puntuación pegada a SCORE, alineada a la derecha; **SCORE del mismo tamaño que BULLETS** (fuente grande; las letras que falten, creadas con el mismo estilo). |
| Posición de "!!!" (**Q22**) | **Centrado, como estaba, pero un poco más arriba** para que la nave, que nace en (160, 120), no lo tape: fila 12 (96-103 px). |

## Decisiones del 2026-11-20 (guardado)

| Tema | Decisión |
|---|---|
| Guardado (**sustituye al progreso en SRAM** y al bloque 6) | **El juego no usa SRAM.** Récord, saldo, armas compradas, arma equipada, sonido y música se guardan sólo en RAM y se pierden al apagar; al encender, los valores de una partida nueva. La cabecera del cartucho no declara SRAM. |

## Decisiones del 2026-11-21 (guardado)

| Tema | Decisión |
|---|---|
| Botón RESET | **Reiniciar es lo mismo que apagar y encender**: récord, saldo, armas compradas, arma equipada, munición, sonido y música vuelven a los valores por defecto. |
| Tutorial "la primera vez" (bloque 11, **Q19**) | Sin SRAM, "la primera vez" quiere decir **desde que se enciende la consola** (o desde un RESET): el tutorial vuelve a salir en cada encendido y tras cada RESET. |

## Decisiones del 2026-11-21 (logros, bloque 10)

| Tema | Decisión |
|---|---|
| Recompensas de los logros (**cierra Q18**) | **17 logros**, cada uno con monedas que se suman al saldo al conseguirlo. PROGRESO: primera partida (terminar una) 50; llegar al nivel 5, 10 y 15: 100, 500 y 2000; puntuación 100, 1000 y 10 000: 100, 300 y 1000. TIENDA: comprar LASER 600, TWAY 1200, CIRCULAR 2400 y MOIRE 4800 (WBLOCK viene comprada); recoger 1000 y 10 000 monedas en total: 100 y 1000. POWER-UPS: usar una bomba 100, usar unos rayos 100, activar una nave holo 100, matar 10 enemigos con una sola bomba 500. (La propuesta decía 18 por error: son 17.) |
| Qué cuenta cada uno | "Recoger monedas en total": sólo las cogidas en partida (ni las de recompensa ni el saldo), en un contador `u32` acumulado entre partidas. "Usar una bomba / unos rayos": el power-up se dispara. "10 enemigos con una sola bomba": las bajas de una misma detonación. "Activar una nave holo": recogerla o activarla. |
| Dónde viven | **En RAM**: una máscara de bits y los contadores. Se pierden al apagar o con RESET; sin SRAM. |
| Qué es invención | Todo: MonsterLite no define logros. Va marcado en la tabla de divergencias de `docs/PORT_AUDIT_GML.md`. |

## Decisiones del 2026-11-21 (bloque 12)

| Tema | Decisión |
|---|---|
| Orden de los bloques | **El bloque 12 (efectos y sonido) va antes que el 11** (tutorial). |
| Q17, Q20, Q15 en el bloque 12 | Las de 2026-11-15, sin cambios. |
| **Q21 revocada: música** | **No se convierten las pistas `.xm`**, ni en el bloque 12 ni después. **En partida no hay música**; en el menú y el game over sigue la del GML (`musMenu`). El estudio que se hizo queda descartado (`docs/PORT_AUDIT_GML.md`, bloque 12). Sustituye a Q21 del 2026-11-15. |
| Líneas a las naves holo | **El mismo grosor que la estela de la nave**, con **puntos muy juntos que formen una línea**. Implementado con el punto de 2×2 de la estela en azul, uno cada 3 px como mínimo; como cada punto es un sprite (80 por frame, 20 por línea de pantalla), hay dos topes del desarrollador: 40 puntos entre todas las líneas y 6 por franja de 8 px. Las líneas casi horizontales y las de muchas holo salen más separadas; el detalle, en `docs/PORT_AUDIT_GML.md`, bloque 12. |
| Líneas a las naves holo a 3 px en cualquier dirección | **Se quitan tiles al fondo** (`VTILE_SHARED_TILES` de 528 a 504) para dibujar las líneas con **tramos de varios puntos de 2×2 ya dibujados en 7 direcciones** (24 tiles): ~3 px (2,8-3,6) en cualquier dirección. Sustituye a la fila anterior. |
| Sonido de la muerte | **Se quita el `morteSnd` del GML**: en MonsterLite la muerte no suena. |
| PCM del GML sin uso | **Se borran** de `res/resources.res` y de `res/sound/`: `sfxWBlock`, `sfxThreeWay`, `sfxCircular`, `sfxBomba`, `sfxRayos`, `sfxPowUp`, `sfxRepetea`, `sfxRisa` y `sfxMorte`. |

## Decisiones del 2026-11-22 (bloque 12)

| Tema | Decisión |
|---|---|
| Coste de las líneas a las naves holo | **Las líneas no deben notarse en el rendimiento**: con 10 holo, la diferencia con y sin líneas, dentro del ruido (±2 %), y el caso normal sin empeorar. Implementado guardando lo hecho de un frame al siguiente y rehaciendo 2 líneas por frame cuando se mueve la nave (`docs/PORT_AUDIT_GML.md`, bloque 12, tercera entrega): −2,2 % con la nave quieta (el arnés de medida) y −9 % moviéndose. Se mantienen el grosor de la estela, los puntos a ~3 px y los topes por línea de pantalla. |
| Explosión de la muerte | **El usuario la prefería como antes del bloque 12** (con su destello blanco y la sacudida). Comparada frame a frame con HEAD, el destello blanco es igual y en HEAD no había sacudida (se cortaba en el mismo frame): no se ha cambiado nada. **Pendiente de que el usuario elija**: dejarla así, poner la sacudida del GML a cámara lenta, o volver a la muerte de HEAD sin cámara lenta (`docs/PORT_AUDIT_GML.md`, bloque 12, tercera entrega). |

## Decisiones del 2026-11-22 (bloque 12, cuarta entrega)

| Tema | Decisión |
|---|---|
| La bomba | **"Blancazo en pantalla y super screenshake"**, como antes del bloque 12. Vuelven el blancazo del `oExplosionCruz` del GML (la paleta a medio camino del blanco 50 frames; el de `fffe0af`, que el bloque 8 había quitado) y su sacudida de 30 px que se apaga en ~4 s (la del bloque 8, `1838619`), sumados al `shake(1)` de MonsterLite. La muerte se queda como está. (Corregido el 2026-11-26: decía "como en el bloque 8", pero el bloque 8 sólo tenía la sacudida.) |
| Líneas a las naves holo | **"Optimízalo mucho, mucho. No quiero que bajen los FPS ni la velocidad del juego en ningún momento."** Con 10 holo, la diferencia con y sin líneas, dentro del ruido, con la nave quieta y moviéndose, y sin retraso visible. Resultado de la cuarta entrega: −2,2 % quieta y −7,2 % moviéndose (`docs/PORT_AUDIT_GML.md`, bloque 12); quedan opciones que tocan el aspecto, para que el usuario elija. |
| Rendimiento general | **50 fps siempre**, también en el caso peor (`PORT_STRESS`) y con 10 holo. Para la entrega siguiente; en la cuarta, sólo el plan. Sin cambiar los topes del juego sin su permiso. |

## Decisiones del 2026-11-26 (bloque 12, quinta entrega)

| Tema | Decisión |
|---|---|
| Líneas a las naves holo | **Menos del 1 % en todos los casos**, también con la nave moviéndose, con las holo en posiciones irregulares y con holo que no mueren, **sin cambio visual**. Optimización máxima; entre las opciones, todo `buildLine` en ensamblador, quitar el tope de 6 sprites por franja y no calcular ni colocar las líneas que no van a caber en la tabla del VDP, y que las líneas nunca echen de la tabla a los sprites del juego. Resultado en `docs/PORT_AUDIT_GML.md`, bloque 12, quinta entrega. |
| ROM | **Primero la velocidad.** La tabla de tramos sólo se reduce (simetría de la diagonal, deltas) si no cuesta ni un ciclo por frame; si no, se queda: queda en 0x15FFFF. |
| Muestras mezcladas por evento | **Aprobadas**: rayos (`bombaamarilla` + `rays`) y bomba (`Boom` + `bombaamarilla` + `xplosions`), una muestra cada uno. |
| 50 fps | **Aprobado el plan**: el juego siempre a 50 fps, también en el estrés con 10 holo (600/600), en el orden propuesto (montador de sprites, rejilla de colisiones, gusanos…), midiendo tras cada paso y **sin tocar el juego**. El sonido a 6,65 kHz y la IA lejana cada 2 frames, no sin preguntar. Sin cambiar los topes de enemigos. |
| La sacudida de la bomba | (Hallazgo del verificador.) La "super screenshake" no puede cortarla una sacudida más floja: **manda la más fuerte hasta que se apague**. |

## Decisiones del 2026-11-27 (bloque 12, sexta entrega)

| Tema | Decisión |
|---|---|
| Líneas a las holo | Sí a subir sólo las coordenadas (DMA de paso 8, o lo más barato), sin cambio visual; el objetivo sigue siendo <1 % en vueltas, medido con un arnés determinista. |
| Sacudida de la bomba | **La mitad de larga** (por ejemplo, el doble de desvanecimiento), con el mismo pico inicial y el blancazo. |
| 50 fps | Seguir con los pasos 2 a 5 del plan, con las mismas reglas (bajas iguales a HEAD, sin tocar topes, sin sonido a 6,65 kHz ni IA cada 2 frames sin preguntar). |
| Arquitectura | **"Piensa siempre en una arquitectura que facilite un futuro port"**: lógica separada del hardware, cada rutina en ensamblador con su versión en C (`PORT_NO_ASM`), generadores documentados, topes del hardware con nombre y en un sitio. Sin refactor grande ahora: aplicarlo a lo que se toque y documentar lo que lo rompe (`docs/PORT_AUDIT_GML.md`, "Arquitectura para portar"). |
| Uso semanal | Pausa al 60 %: entregar por pasos que compilen y estén documentados. |
| Color de los rayos | **Al azar entre tres** para cada rayo, al nacer: verde (el (70, 255, 0) de MonsterLite, 0x0E4 en el VDP), blanco, o azul/plata (que sigue alternando entre los dos como antes). Sin tiles nuevos: el índice 5 de cada línea de paleta (ver `docs/PORT_AUDIT_GML.md`, "Los rayos se ven"). |

## Decisiones del 2026-11-27 (pausa entre niveles)

- Al subir de nivel el mensaje se queda en pantalla y dejan de salir oleadas; cuando muere el último enemigo del nivel anterior se esperan 2 s (100 f), se quita el mensaje y vuelven las oleadas. No está en MonsterLite. Detalle en `docs/PORT_AUDIT_GML.md`, "Pausa entre niveles".
- Las pausas son progresivas (decisión posterior del mismo día): sin pausa del 2 al 4; del 5 al 6 sólo hasta limpiar la arena (10 s como mucho); 0,5 / 1 / 1,5 s en el 7 / 8 / 9; 2 s desde el 10. Tabla `levelPauses` en `src/game.c`.

## Decisiones del 2026-11-27 (recoger una nave holo)

- Al recoger (activar) una nave holo, un aro alrededor de ella durante medio segundo. No está en MonsterLite ni en el GML. Arte y tiempos inventados: un aro blanco de 11 px de radio que crece 4 px y parpadea al final, 25 frames. Detalle en `docs/PORT_AUDIT_GML.md`, "Recoger una nave holo: el aro".
- La holo inerte en un azul más claro: **opción B1**. La moneda deja el índice 15 de PAL1 (oliva 0x0022 -> el 8, 0x0222); el 15 de PAL1 pasa a ser el azul de la holo (0x0E00, igual que el 5) y la holo inerte va en PAL3, con su 15 en azul claro 0x0E86. Recogida, vuelve a PAL1 con su color de siempre. Los rayos no cambian.

## Decisiones del 2026-11-28

- Los gusanos van un 10 % más lentos en todos los niveles (velocidad sorteada × 9/10). Detalle en `docs/PORT_AUDIT_GML.md`, "Gusanos un 10 % más lentos".
- El aro de recoger una nave holo, **cerrado** (sin huecos en ningún frame) y en el azul de la holo activa: crece de 9 a 14 px de radio en medio segundo y parpadea al final. Detalle en `docs/PORT_AUDIT_GML.md`, "Recoger una nave holo: el aro".
- Al comprar un arma en la tienda, trae la munición de **un paquete** de esa arma (entonces LASER 4, TWAY 10, CIRCULAR 4, MOIRE 3; desde el 2026-11-29, los valores nuevos de más abajo). Invención: MonsterLite no da munición al comprar. Ver `docs/PORT_AUDIT_GML.md`, auditoría del LASER.

## Decisiones del 2026-11-29

- En la tienda (GEAR), izquierda y derecha cambian el arma equipada en cualquier fila, no sólo en el estante.
- En las filas de armas de pago, el botón sólo compra: no equipa (ni la recién comprada) y, si ya está comprada, no hace nada.
- Munición por paquete: LASER 25, PIVOT 10, PARA 20, CIRCULAR 10, MOIRE 30 (WBLOCK y TWAY sin cambios, 10).
- Al pulsar START en el menú del encendido, la partida empieza sin sacudida (MonsterLite hace shake(4), `S/gameControl.cs:219`).
- Prueba de todas las armas (`TEST_ALL_WEAPONS`): WBLOCK empieza sin munición, como en una consola recién encendida; la primera partida dispara la bala fina.
- PARA: sin el haz de colores (object0/object1); sólo las balas azules, sin tope de una a la vez y una cada 4 frames. Reversible con `PARA_GML` 1.

## Game over con jerarquía (petición del usuario, 2026-12-03)

SCORE (rótulo y cifra), BEST, NEW RECORD! (animado: las letras entran una a una y luego las recorre una ola) y PLAY/GEAR van con los glifos grandes de sFont2; LEVEL y COINS COLLECTED, centrados con la fuente del sistema. La banda crece a las filas 6-25 (en el GML y el port anterior, 12-19). Las letras N W D ! P A Y G se suben al entrar en el game over a la VRAM de los iconos de arma (0 tiles más) y la tienda vuelve a subir los iconos.

- Game over (2026-12-03): SCORE y su cifra en la misma línea; retrato animado del doctor a la derecha, con los 5 cuadros del usuario (res/sprite/doctor.jpeg) sin añadir nada.

- Bomba (2026-12-04): al tocar el power-up el juego se para 1 frame y, aún parado, crece desde él un círculo blanco que se va haciendo transparente (3 frames: el usuario lo pidió 8 veces más rápido que los 24 de la primera versión); entonces estallan los enemigos, con el sonido, la sacudida y el blancazo (invención pedida por el usuario; el aro de puntos y el disco opaco se rechazaron). mlBombMix más alta (fondo de escala y saturación en curva) y con prioridad 14, por encima de las voces.
- Power-up de rayos (2026-12-04): al cogerlo, el mismo blancazo que la bomba y 7 rayos al azar que salen del power-up hacia ninguna parte durante 30 frames (invención pedida por el usuario; sólo dibujo).
- 2026-12-04: los rayos gruesos se rechazaron; rayos y líneas a las holo, un trazo de 1 px (el haz de LASER y MOIRE sigue con puntos de 2x2). Con récord, BEST parpadea despacio (en partida, donde pasa a mostrar la puntuación, y en el game over). Al subir de nivel el mensaje es "NEW LEVEL n", con NEW animado como NEW RECORD! (un pase, y otro cada 10 s si el mensaje sigue).
- Doctor del game over (2026-12-04): sólo alternan los tres cuadros con luz de frente (1º a 3º), en orden aleatorio, uno cada 3 segundos (10 y 3 por segundo resultaban rápidos).
- 2026-12-04: todo el texto pequeño usa sFont2 a 8x8 (res/sprite/font8.png), no la fuente de SGDK; revoca Q16. Los signos que sFont2 no trae (# $ % & ' ( ) + / : > [ \ ] ^ _ ` { | }) son dibujo del port.
- 2026-12-04: la nave es amarilla y pasa por encima del HUD (sprite con prioridad). Todas las cifras del HUD van en amarillo para distinguirlas de las palabras, también las grandes del game over (MonsterLite: sólo BEST y COINS).
- 2026-12-04 (revisión): las cifras del HUD no van en amarillo sino en un gris pálido (0x08AA). Bomba: el parón pasa de 1 a 6 frames y el sonido arranca nada más acabar, con el círculo (antes, al estallar).
- 2026-12-04 (segunda revisión, sustituye a lo anterior sobre las cifras): cifras en blanco y palabras en gris claro (0x0CCC, ~85 % del blanco), en todo el texto: HUD, menú, game over y tienda.
- 2026-12-04: la caja de la bomba (power-up) pasa de 14 a 28 px (MonsterLite: 14). Vale para recogerla y para el rayo de LASER y MOIRE, que choca con ella.
- 2026-12-04: el paquete de balas dura 334 frames (6,7 s), el doble que en MonsterLite (167). La moneda no cambia.
- 2026-12-05: progresión de niveles nueva (sustituye al factor que se duplica de MonsterLite): de L a L+1, min(4 + 3(L−1), 30) bajas; si se cruzan varios umbrales, se suben varios niveles.
- 2026-12-05: arañas con la velocidad "opción C": f = min(1800 + 650(L−1), 9800), sin la caída cada 10 niveles. Los gusanos no cambian.
- 2026-12-05: en el splash suena serpentSong (MonsterLite no la usa), a los 4 s, en bucle, en PCM, a la vez que la voz ARENA.
- 2026-12-05: la canción del splash no se corta al empezar la primera partida: acaba la vuelta en la que va (si aún no había empezado, suena una vez entera), pero morir la para y el game over suena con su música de siempre. Excepción a "sin música en partida".
- 2026-12-05: tras cada récord (NEW RECORD!), la partida siguiente empieza con serpentSong, una vez; morir la para.
- 2026-12-05: la música que no va en bucle se funde en sus últimos 3 s (serpentSong tras el splash o un récord, con la cola musSplashTail; musMenu, en la propia muestra).
- 2026-12-05: el blancazo de los rayos pasa por blanco, rojo y azul seguidos, en orden al azar (el de la bomba sigue blanco).
- 2026-12-05: dificultad "intermedia" (sustituye a la progresión de este mismo día): de L a L+1, min(⌈0,75 (4 + 3(L−1))⌉, 23) bajas; los gusanos con f = min(L, 9) + 0,8, sin la caída cada 10 niveles. Arañas (opción C) y pausas, sin cambios.
- 2026-12-05: modo CAMPAIGN, fase 1 (invención, docs/PLAN_CAMPANA.md): aparte del arcade, se elige con arriba/abajo en el splash y en el game over; mapa fijo de 5 nodos (refugio con tienda y cuatro arenas), objetivo en bajas (20, 25, 30, 35), 3 naves; munición y monedas se conservan; los logros cuentan, las puntuaciones no son récord. Arcade sin cambios.
- 2026-12-05: campaña, fase 2 (invención): RUINS, matar 20/30 por 500/1000 monedas; NEST, aguantar 45/60 s de tiempo corriendo, sólo arañas y fondo rojizo, por 3/6 paquetes de munición.
- 2026-12-05: campaña, fases 3 a 6 (invención entera, docs/PLAN_CAMPANA.md): Topo, Saltadora, Nodriza, Escupidora y Reina; caja sorpresa con HIELO, ESCUDO, IMÁN, MINAS, BUMERÁN y CADENA; racha de monedas; mapa 3 x 3 con plaga; FOSO, CAUTIVOS y SANTUARIO. Números en inc/arena.h y src/campaign.c; arte provisional. Arcade sin cambios de juego.
- 2026-12-05: la Escupidora sale también en ARCADE (usuario): desde el nivel 3, una de cada 8 arañas y como mucho 2 a la vez (ARCADE_SPIT_* en inc/arena.h). Sin nave a la que apuntar, deambula.
- 2026-12-05 (usuario): el IMÁN ya no atrae durante 8 s: al coger la caja recoge de golpe todas las monedas y paquetes de la pantalla y se acaba (la bomba y los rayos se quedan). HIELO, IMÁN y CADENA salen también en ARCADE: la caja sorpresa cada 15 s de tiempo corriendo (ARCADE_BOX_F), por turno en ese orden.
- 2026-12-05 (usuario): al coger HIELO suena un reloj: tic al cogerlo y tac/tic cada medio segundo de tiempo corriendo mientras dura. Muestras sintetizadas con tools/ice_tick.py (los .wav no están en git).
- 2026-12-05 (usuario): la Escupidora aguanta 10 golpes (FOE_SPITTER_HP), en arcade y campaña. Cada bala, láser, bola, mina o salto de CADENA cuenta uno (el bumerán, uno por frame de contacto); la metralla, un cuarto. La bomba y los rayos del suelo la siguen matando.
- 2026-12-05 (usuario): regalo MEGA (arcade y campaña, de la caja): ráfaga de 2 s, una bala cada 3 frames (WBLOCK: 4) hacia donde apunta la nave, aunque no haya enemigo; bala de 64 px (unas 2,7 veces el WBLOCK, dibujo provisional de tools/mega_art.py) con caja de 48 px (el triple), atraviesa y mata de un golpe arañas, enemigos de campaña y cabezas; a la Reina le hace lo de una bomba. Cada disparo echa la vista 8 px en contra del tiro (Shake_recoil). Los tiles van en el hueco de VRAM del fogonazo de la muerte. Se suma al disparo normal.
- 2026-12-06 (usuario): el IMÁN ya no recoge de golpe: monedas y paquetes vuelan a la nave en 16 frames con arranque y frenada suaves (smoothstep). CADENA deja de ser una descarga: durante 4 s la nave dispara una vez cada 2 frames y sin gastar munición (MOIRE ya iba a esa cadencia). La Escupidora escupe 8 balas a la vez, una cada 45 grados, a 200 px/s; van aparte del pool de arañas (16 como mucho), con dibujo propio más grande.
- 2026-12-06 (usuario): el MEGA son cinco zambombazos, uno cada 20 frames (antes, uno cada 3), cada uno con un golpe grave sintetizado (tools/mega_boom.py) y 16 px de retroceso que vuelven en 5 frames.
- 2026-12-06 (usuario): durante CHAIN sólo salen balas finas, cada 2 frames; el arma equipada no dispara ni gasta munición.
- 2026-12-06 (usuario): cada disparo del MEGA, más violento: 28 px de retroceso y 12 frames de temblor detrás, un blancazo de 3 frames y un golpe más grave y saturado a volumen completo.
- 2026-12-06 (usuario): MEGA aún más violento: 44 px de retroceso, 70 ms de parón en cada disparo, un frame de blanco puro antes del blancazo, fogonazo delante de la nave y bala a 16 px por frame.
- 2026-12-06 (usuario): cada caja sorpresa enseña en el suelo un icono provisional de lo que lleva (tools/gift_icons.py): copo, escudo, imán, mina, bumerán, balas en fila (CHAIN) y bloque (MEGA). Se sube sobre los tiles de la réplica, sin VRAM nueva.
- 2026-12-06 (usuario): la Escupidora aguanta 30 golpes (antes 10), FOE_SPITTER_HP 116.
- 2026-12-06 (usuario, referencia: el scanner de Solaris): el mapa de la campaña pasa de 3 x 3 a una rejilla de 6 x 8 nodos; cruceta por casillas; plaga +3 nodos por arena; dificultad, metas y premios por fórmula según la fila. Invención entera, números provisionales (src/campaign.c). La campaña vuelve a ofrecerse en el menú.
- 2026-12-06 (usuario: "casi idéntico al screenshot", varias vueltas): el mapa de la campaña se dibuja como el scanner de Solaris: pantalla entera azul oscuro (también el color de fondo de los bordes), título SCANNER, rejilla de 6 x 8 casillas de 48 x 16 px que ocupa el ancho con aire a los lados, icono pequeño (10 x 10) centrado en cada una, la casilla elegida con contorno blanco, la que tiene plaga con fondo granate, la nave donde estás, y sombra del cuadro (4 px). Sin barras laterales ni flechas. Tiles en tools/map_icons.py (provisionales). Toma prestados colores de PAL1, PAL2, PAL3 y el de fondo mientras el mapa está abierto, y la VRAM del logo para los tiles.
- 2026-12-06 (usuario: mejorar la semiótica del mapa, sin flechas): las casillas a las que puede ir la nave (las cuatro vecinas, y la actual si es un destino) llevan contorno amarillo y fondo más claro; la elegida, contorno blanco; la arena con plaga, un punto rojo; las limpias, punteadas; y donde estás sale la nave real del juego (fotograma de player.png). Dos tiles más (tools/map_icons.py) en la VRAM de los iconos de arma, que se recarga al salir del mapa.
- 2026-12-06 (usuario: aspecto de display retro): el mapa lleva líneas de barrido (una fila de píxeles sí y otra no, en un azul más oscuro), iconos de 8 x 8 px y la casilla elegida en verde (contorno y fondo); los destinos posibles siguen en amarillo.
- 2026-12-06 (usuario): quitadas las líneas de barrido del mapa; se mantienen los iconos de 8 x 8 y la casilla elegida en verde.
