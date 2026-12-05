#!/usr/bin/env python3
"""Convierte los sonidos de MonsterLite a WAV para rescomp (bloque 12).

Los clips salen de la biblioteca de SoundManager tal como la serializa la
escena (Assets/Scenes/MonsterLite.unity, componente SoundManager: el prefab
tiene la biblioteca vieja, sin las voces de mujer ni el "ding"). El
driver XGM2 reproduce PCM de 8 bits sin signo a 13300 Hz, así que todo se baja
a 13300 Hz mono, como tools/gm2md_audio.py hace con los Ogg del GML.

Aquí no hace falta VLC: los originales son WAV y AIFF, que afconvert (de
macOS) lee y remuestrea. Dos pasos con afconvert:
  1. el original a PCM de 16 bits mono, a su frecuencia;
  2. ese PCM, con la frecuencia de la cabecera multiplicada por el tono que
     le pone SoundManager (playDing pone pitch 3 y playCaralludoClip pitch 2),
     a 16 bits a 13300 Hz. Declarar el doble de frecuencia y
     remuestrear es reproducirlo al doble de velocidad: el tono que oiría
     Unity, con el remuestreo de afconvert (con filtro) y no a pelo.
Lo demás se hace aquí, en 16 bits, y al final se pasa a 8 bits sin signo
redondeando (auditoría de audio del 2026-11-29; hasta entonces afconvert
sacaba directamente 8 bits):
  3. Filtro de DC (P8), sólo en DC_FILTER (mlCaralludo): paso alto de primer
     orden a DC_HZ (20 Hz). Fafarre.aiff son pulsos positivos sobre una base
     de 0 (DC de +32 de 128 en 8 bits): no se oye (la salida de la consola va
     en alterna), pero quitaba margen y saturaba con la música en el game
     over.
  4. Se recorta el silencio del final (lo que quedaría a +-1 del centro en 8
     bits, al nivel original: TRIM), que sólo ocupa ROM. El principio no se
     recorta, para no adelantar el sonido. El corte se decide antes de
     normalizar, para que la normalización no alargue las colas.
  5. Normalización (P7): el pico de cada muestra a PEAK (-6 dBFS, 64 de 128).
     Las muestras de MonsterLite eran muy bajas para 8 bits (3way.wav usaba
     menos de 4 bits) y, con dos canales de efectos, dos picos de -6 dBFS
     suman como mucho el fondo de escala (el Z80 de XGM2 suma sin dividir y
     satura). Cada muestra se normaliza por separado: cambia el balance entre
     sonidos de MonsterLite (docs/PORT_AUDIT_GML.md, bloque 12). Las mezclas
     se normalizan enteras y conservan su balance interno.
  6. Fundido de entrada (P3): las FADE_IN primeras muestras (2 ms) suben en
     línea recta desde 0, para que la muestra no entre de golpe sobre lo que
     sonaba en el canal (XGM2 no tiene volumen por canal y corta sin
     fundido). Y de salida: las FADE_OUT últimas (5 ms) bajan hasta 0, en
     vez de cortar en seco donde la cola pasaba de +-1.

El tono aleatorio entre 0,9 y 1,1 que SoundManager pone a casi todo no se
puede reproducir (XGM2 no cambia el tono de una muestra): se convierten a
tono 1. Ver docs/PORT_AUDIT_GML.md, bloque 12.

Desde la quinta entrega del bloque 12, además, las mezclas de la bomba y
los rayos (MIXES, más abajo).

Uso:  python3 tools/ml2md_audio.py
"""

import math
import os
import struct
import subprocess
import sys
import tempfile
import wave

ML = os.path.expanduser("~/MonsterLite/MonsterLite_ultimo_commit/Assets/Sound")
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "res", "sound")
RATE = 13300
FADE_IN = 27            # muestras de fundido de entrada: 2 ms a 13300 Hz
FADE_OUT = 66           # muestras de fundido de salida: 5 ms a 13300 Hz
PEAK = 16384            # pico tras normalizar, en 16 bits: -6 dBFS (64 de 128)
MUSIC_PEAK = 29696      # pico de la música: 116 de 128, el de musMenu
TAIL = 156 * 256        # cola fundida de musSplash: 3 s
TRIM = 384              # cola: lo que quedaría en +-1 al pasar a 8 bits
DC_FILTER = {"mlCaralludo"}
DC_HZ = 20.0

# (recurso, fichero de Assets/Sound, tono, campo de la biblioteca)
SOUNDS = [
    ("mlShot",       "shot.wav",              1, "nBulletSnd"),
    ("mlWBlock",     "shotBasic.wav",         1, "wBulletSnd"),
    ("mlLaser",      "laser.wav",             1, "laserBulletSnd y moireBulletSnd"),
    ("mlTway",       "3way.wav",              1, "triBulletSnd"),
    ("mlCircular",   "retroUFO.wav",          1, "circularBulletSnd"),
    ("mlXpl",        "explosionDePolvo2.wav", 1, "bombaXPLSnd"),
    ("mlPowUp",      "powUp3Wah_d.wav",       1, "pillaPaqueteGameSnd"),
    ("mlRepetea",    "repeteaSpeech.wav",     1, "repeteaSpeechSnd"),
    ("mlArena",      "woman voice_short.wav", 1, "arenaWomanSnd"),
    ("mlAwesome",    "awe3.wav",              1, "awesomeWomanSnd"),
    ("mlCaralludo",  "Fafarre.aiff",          2, "caralludoSpeechSnd (pitch 2)"),
    ("mlDing",       "ding.wav",              3, "dingSnd (pitch 3)"),
    ("mlBtnShort",   "buttonShort.wav",       1, "buttonShortSnd"),
    ("mlBtnLong",    "buttonLong.wav",        1, "buttonLongSnd"),
]

# Las MEZCLAS (decisión del usuario del 2026-11-26): lo que MonsterLite toca
# a la vez con PlayOneShot en un mismo evento, sumado aquí en una sola
# muestra para que ocupe un solo canal de XGM2 (con dos canales para efectos,
# la bomba con tres voces separadas dejaba sin sitio al resto). Todas
# arrancan en el mismo frame en MonsterLite, así que se suman desde la
# muestra 0. Se suman en 16 bits sin recortar y la suma se normaliza entera
# (P7), así que nunca se recorta. Hasta el 2026-11-29 se recortaba lo que
# pasara de la escala, como haría el mezclador de Unity sin limitador (con
# estos clips no pasaba nada: la suma de la bomba llega a 0,74 de la escala).
#   bomba  (S/playerMovement.cs:199-210): playBoomClip (Boom.wav,
#          boomSpeechSnd), bombaAmarillaXPLSnd y explosionWomanSnd
#   rayos  (S/playerMovement.cs:212-220): bombaAmarillaXPLSnd y raysWomanSnd
# La bomba, más alta (petición del usuario del 2026-12-04): a fondo de escala
# y saturada en curva, por encima de los -6 dBFS de todo lo demás.
LOUD = {"mlBombMix": (32512, 2.0)}      # (pico en 16 bits, drive)

MIXES = [
    ("mlBombMix", ["Boom.wav", "bombaamarilla.wav", "xplosions.wav"], "bomba"),
    ("mlRaysMix", ["bombaamarilla.wav", "rays.wav"], "rayos"),
]


def afconvert(src, dst, fmt):
    subprocess.run(["afconvert", "-f", "WAVE", "-d", fmt, "-c", "1", src, dst],
                   check=True, capture_output=True)


def with_rate(src, dst, factor):
    """Copia un WAV de 16 bits cambiando sólo la frecuencia de la cabecera."""
    w = wave.open(src)
    params = w.getparams()
    frames = w.readframes(w.getnframes())
    w.close()
    o = wave.open(dst, "wb")
    o.setnchannels(params.nchannels)
    o.setsampwidth(params.sampwidth)
    o.setframerate(params.framerate * factor)
    o.writeframes(frames)
    o.close()


def read16(path):
    """Las muestras de un WAV de 16 bits, como lista de float."""
    w = wave.open(path)
    raw = w.readframes(w.getnframes())
    w.close()
    return [float(x) for x in struct.unpack("<%dh" % (len(raw) // 2), raw)]


def dc_filter(v):
    """Paso alto de primer orden a DC_HZ: y[n] = x[n] - x[n-1] + r*y[n-1]."""
    r = 1.0 - 2.0 * math.pi * DC_HZ / RATE
    out = []
    px = py = 0.0
    for x in v:
        py = x - px + r * py
        px = x
        out.append(py)
    return out


def finish(v, peak=PEAK, drive=0.0):
    """Recorta la cola, normaliza el pico a 'peak', funde la entrada y la
    salida y pasa a u8 redondeando. Con 'drive' > 0, además, satura en curva
    (tanh): sube el volumen percibido por encima de lo que da el pico solo.
    Devuelve (u8, ganancia)."""
    end = len(v)
    while end > 1 and abs(v[end - 1]) < TRIM:
        end -= 1
    v = v[:end]
    n = len(v)
    k = peak / max(1.0, max(abs(x) for x in v))
    out = bytearray(n)
    for i, x in enumerate(v):
        x = x * k
        if drive > 0:
            x = peak * math.tanh(drive * x / peak) / math.tanh(drive)
        if i < FADE_IN:
            x = x * i / FADE_IN
        if i >= n - FADE_OUT:
            x = x * (n - 1 - i) / FADE_OUT
        q = math.floor(x / 256.0 + 0.5)        # redondeo, no al par
        out[i] = max(-128, min(127, q)) + 128
    return bytes(out), k


def write_wav(path, pcm, rate):
    """WAV PCM de 8 bits sin signo, mono, con cabecera mínima."""
    n = len(pcm)
    hdr = b"RIFF" + struct.pack("<I", 36 + n) + b"WAVE"
    hdr += b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate, 1, 8)
    hdr += b"data" + struct.pack("<I", n)
    with open(path, "wb") as f:
        f.write(hdr + pcm)


def main():
    if not os.path.isdir(ML):
        sys.exit(f"no existe {ML}")
    os.makedirs(OUT, exist_ok=True)

    total = 0
    with tempfile.TemporaryDirectory() as tmp:
        for res, name, pitch, field in SOUNDS:
            src = os.path.join(ML, name)
            a = os.path.join(tmp, "a.wav")
            b = os.path.join(tmp, "b.wav")
            c = os.path.join(tmp, "c.wav")

            afconvert(src, a, "LEI16")
            with_rate(a, b, pitch)
            afconvert(b, c, f"LEI16@{RATE}")

            v = read16(c)
            if res in DC_FILTER:
                v = dc_filter(v)
            pcm, k = finish(v)

            write_wav(os.path.join(OUT, res + ".wav"), pcm, RATE)
            total += len(pcm)
            print(f"  {res + '.wav':18s} {len(pcm) / 1024:6.1f} KB  "
                  f"{len(pcm) / RATE:5.2f}s  {name} ({field}), "
                  f"normalizado {20 * math.log10(k):+.1f} dB"
                  f"{', sin DC' if res in DC_FILTER else ''}")

        for res, names, what in MIXES:
            acc = []
            for name in names:
                a = os.path.join(tmp, "a.wav")
                afconvert(os.path.join(ML, name), a, f"LEI16@{RATE}")
                v = read16(a)
                if len(v) > len(acc):
                    acc += [0.0] * (len(v) - len(acc))
                for i, x in enumerate(v):
                    acc[i] += x
            peak = max(abs(x) for x in acc)
            pcm, k = finish(acc, *LOUD.get(res, (PEAK, 0.0)))
            write_wav(os.path.join(OUT, res + ".wav"), pcm, RATE)
            total += len(pcm)
            print(f"  {res + '.wav':18s} {len(pcm) / 1024:6.1f} KB  "
                  f"{len(pcm) / RATE:5.2f}s  {what}: {' + '.join(names)} "
                  f"(pico de la suma {peak / 32768:.2f} de la escala, "
                  f"normalizado {20 * math.log10(k):+.1f} dB)")

    # La música del splash (petición del usuario del 2026-12-05). Va en bucle:
    # sin recortar la cola, que le cambiaría el compás, y completada a
    # múltiplo de 256, que es lo que pide XGM2 (rescomp rellenaría igual). El
    # pico, como el de musMenu, no a -6 dBFS (encima sólo suenan la voz ARENA
    # y los botones).
    with tempfile.TemporaryDirectory() as tmp:
        a = os.path.join(tmp, "a.wav")
        afconvert(os.path.join(ML, "serpentSong.wav"), a, f"LEI16@{RATE}")
        v = read16(a)
        k = MUSIC_PEAK / max(abs(x) for x in v)
        n = len(v)
        pcm = bytearray(n)
        for i, x in enumerate(v):
            x *= k
            if i < FADE_IN:
                x = x * i / FADE_IN
            if i >= n - FADE_OUT:
                x = x * (n - 1 - i) / FADE_OUT
            pcm[i] = max(-128, min(127, math.floor(x / 256.0 + 0.5))) + 128
        pcm += bytes([128]) * (-n % 256)
        write_wav(os.path.join(OUT, "musSplash.wav"), bytes(pcm), RATE)
        # Su final fundido, para cuando no sigue en bucle: XGM2 no tiene
        # volumen por canal, así que src/audio.c cambia a esta cola.
        tail = pcm[-TAIL:]
        for i, q in enumerate(tail):
            g = ((TAIL - 1 - i) / (TAIL - 1)) ** 2
            tail[i] = math.floor((q - 128) * g + 0.5) + 128
        write_wav(os.path.join(OUT, "musSplashTail.wav"), bytes(tail), RATE)
        total += len(pcm) + len(tail)
        print(f"  musSplash.wav      {len(pcm) / 1024:6.1f} KB  "
              f"{len(pcm) / RATE:5.2f}s  serpentSong.wav, "
              f"normalizado {20 * math.log10(k):+.1f} dB")

    print(f"\n  total {total / 1024:.0f} KB de PCM")


if __name__ == "__main__":
    main()
