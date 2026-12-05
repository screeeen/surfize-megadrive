#!/usr/bin/env python3
"""Convierte los sonidos del proyecto GameMaker a WAV para rescomp.

Los originales son Ogg Vorbis a 11-44 kHz, estéreo o mono. El driver XGM2 de
SGDK reproduce PCM de 8 bits sin signo en torno a 13 kHz, así que todo se
baja a 13300 Hz mono.

Pasos (auditoría de audio del 2026-11-29, P1, P3, P5 y P7):
  1. VLC decodifica a PCM de 16 bits con signo (s16l), mono, a 13300 Hz.
  2. Se aplica el "volume" del .yy de cada recurso, que es la ganancia con la
     que lo toca GameMaker (aranamorteSnd 0,75 y dustSnd 0,70; el resto, 1,0).
     En GameMaker 2022.1 el segundo argumento de audio_play_sound es la
     prioridad, no el volumen. Se lee del .yy para que sea reproducible.
  3. Las MEZCLAS (P5, MIXES): lo que el GML toca a la vez en un mismo paso,
     sumado en una sola muestra para que ocupe un canal y una petición.
     oExplosion/Create_0 toca aranamorteSnd y crea en el acto un oca, cuyo
     Create_0 toca dustSnd: suenan en el mismo paso, así que se suman desde la
     muestra 0, cada una con su ganancia del .yy. La cola por debajo de +-1
     (al nivel de la suma, antes de normalizar) se recorta, como en las
     mezclas de tools/ml2md_audio.py.
  4. Normalización (P7): el pico de cada muestra a PEAK (-6 dBFS, 64 de 128).
     Con dos canales de efectos, dos picos de -6 dBFS suman como mucho el
     fondo de escala: el Z80 de XGM2 suma sin dividir y satura. Cada muestra
     se normaliza por separado, así que en las sueltas (sfxAranaMorte del
     gusano) el 0,75 del paso 2 deja de notarse; sólo queda como proporción
     dentro de la mezcla, que se normaliza entera.
  5. Fundido de entrada lineal de FADE_IN muestras (2 ms, P3), para que no
     entren de golpe (sfxDust arrancaba en -47 de 128 y daba los chasquidos
     más fuertes en combate), y de salida de FADE_OUT muestras (5 ms, P3),
     para que acaben en 0 aunque la normalización suba la cola.
  6. Paso a 8 bits sin signo redondeando (antes VLC truncaba a u8).
La música (musMenu) sólo pasa por los pasos 1, 2 y 6: no se toca (decisión
del usuario). Todo en 16 bits antes de cuantizar, para no perder resolución.

No hay ffmpeg ni sox en el sistema, pero sí VLC, cuya interfaz dummy
transcodifica sin abrir ventana. VLC escribe una cabecera WAV inválida para
streams (formato 0 y tamaño desconocido), así que aquí se extrae el bloque de
datos y se reescribe la cabecera a mano.

Uso:  python3 tools/gm2md_audio.py
"""

import math
import os
import re
import struct
import subprocess
import sys

GM = "/Users/miguelangelalvarez/Desktop/___pendireve/game maker move/surfize_changes"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "res", "sound")
VLC = "/Applications/VLC.app/Contents/MacOS/VLC"
RATE = 13300
FADE_IN = 27            # muestras de fundido de entrada: 2 ms a 13300 Hz
FADE_OUT = 66           # muestras de fundido de salida: 5 ms a 13300 Hz
PEAK = 16384            # pico tras normalizar, en 16 bits: -6 dBFS (64 de 128)
TRIM = 384              # cola de las mezclas: lo que queda en +-1 al pasar a 8 bits
NO_TOUCH = {"musMenu"}  # la música no se toca (redondeo y fundido final)
MUSIC_FADE = 3 * RATE   # musMenu no va en bucle: sus últimos 3 s se funden

# Sonidos que usa el port, con el nombre del recurso. Desde el bloque 12
# (decisión del usuario del 2026-11-21) sólo los que no tienen equivalente en
# MonsterLite; los demás salen de tools/ml2md_audio.py. Los de voz suenan al
# cambiar de arma en el menú (triggerSpeech).
SOUNDS = [
    ("shotSnd",            "sfxShot"),        # oBulletThin
    ("laserSnd",           "sfxLaser"),       # oLaser y oBomba
    # boomSnd (sfxBoom) ya no: era la misma toma que el Boom.wav de
    # MonsterLite, que desde la quinta entrega del bloque 12 va dentro de la
    # mezcla de la bomba (tools/ml2md_audio.py).
    ("aranamorteSnd",      "sfxAranaMorte"),  # morteGusano (src/snake.c)
    # dustSnd (sfxDust) ya no va suelto: sólo sonaba con aranamorteSnd en
    # oExplosion, y desde la auditoría de audio (P5) va en sfxAranaDust.
    ("menuSong",           "musMenu"),        # menu(): audio_play_sound(menuSong)
    # triggerSpeech(weapon_index): una voz por arma al cambiarla en el menú
    ("fantasmaSnd",        "spk0"),           # arma 0, WBLOCK
    ("laserSpeechSnd",     "spk1"),           # arma 1, LASER
    ("threeWaySpeechSnd",  "spk2"),           # arma 2, 3WAY
    ("bolasSpeechSnd",     "spk3"),           # arma 3, PIVOT
    ("retroUFOSpeechSnd",  "spk4"),           # arma 4, PARA
]

# (recurso, sonidos del GML que se suman desde la muestra 0)
MIXES = [
    # oExplosion/Create_0: aranamorteSnd, y en el mismo paso crea un oca, cuyo
    # Create_0 toca dustSnd (src/effect.c, Effect_spawn)
    ("sfxAranaDust", ["aranamorteSnd", "dustSnd"]),
]


def decode(src, dst_raw):
    """OGG -> PCM s16 mono a RATE, vía VLC."""
    cmd = [
        VLC, "-I", "dummy", "--no-interact", "--quiet", src,
        "--sout",
        f"#transcode{{acodec=s16l,channels=1,samplerate={RATE}}}:"
        f"standard{{access=file,mux=wav,dst={dst_raw}}}",
        "vlc://quit",
    ]
    subprocess.run(cmd, capture_output=True, check=False)


def extract_data(path):
    """Saca el bloque 'data' del WAV que escribe VLC, cuya cabecera es inválida."""
    d = open(path, "rb").read()
    i = d.find(b"data")
    if i < 0:
        raise RuntimeError(f"{path}: sin bloque data")
    size = struct.unpack("<I", d[i + 4:i + 8])[0]
    payload = d[i + 8:]
    # VLC deja el tamaño a 0 o a 0xFFFFFFFF en streams: usa lo que haya.
    if size == 0 or size > len(payload):
        size = len(payload)
    return payload[:size]


def yy_volume(path):
    """El "volume" del .yy del recurso. El .yy no es JSON estricto (lleva
    comas al final), así que se lee con una expresión regular."""
    m = re.search(r'"volume"\s*:\s*([0-9.]+)', open(path).read())
    if m is None:
        raise RuntimeError(f"{path}: sin volume")
    return float(m.group(1))


def load(name):
    """El Ogg del recurso, en 16 bits a RATE y con la ganancia de su .yy
    (lista de float), y esa ganancia."""
    src = os.path.join(GM, "sounds", name, name + ".ogg")
    gain = yy_volume(os.path.join(GM, "sounds", name, name + ".yy"))
    tmp = os.path.join(OUT, "_tmp.wav")
    decode(src, tmp)
    s16 = extract_data(tmp)
    os.remove(tmp)
    v = struct.unpack("<%dh" % (len(s16) // 2), s16[:len(s16) & ~1])
    return [x * gain for x in v], gain


def finish(v, touch):
    """Normaliza el pico a PEAK, funde la entrada y la salida y pasa a u8.
    Con touch FALSE (la música), sólo redondea y funde el final (MUSIC_FADE).
    Devuelve (u8, ganancia)."""
    n = len(v)
    k = 1.0
    if touch:
        k = PEAK / max(1.0, max(abs(x) for x in v))
    out = bytearray(n)
    for i, x in enumerate(v):
        x = x * k
        if touch:
            if i < FADE_IN:
                x = x * i / FADE_IN
            if i >= n - FADE_OUT:
                x = x * (n - 1 - i) / FADE_OUT
        elif i >= n - MUSIC_FADE:
            x = x * ((n - 1 - i) / MUSIC_FADE) ** 2
        q = math.floor(x / 256.0 + 0.5)        # redondeo, no al par
        out[i] = max(-128, min(127, q)) + 128
    return bytes(out), k


def write_wav(path, pcm, rate):
    """WAV PCM de 8 bits sin signo, mono, con cabecera correcta."""
    n = len(pcm)
    hdr = b"RIFF" + struct.pack("<I", 36 + n) + b"WAVE"
    hdr += b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate, 1, 8)
    hdr += b"data" + struct.pack("<I", n)
    open(path, "wb").write(hdr + pcm)


def db(k):
    return 20 * math.log10(k)


def main():
    if not os.path.isfile(VLC):
        sys.exit("hace falta VLC para decodificar los Ogg")
    os.makedirs(OUT, exist_ok=True)

    total = 0
    for name, res in SOUNDS:
        if not os.path.isfile(os.path.join(GM, "sounds", name, name + ".ogg")):
            print(f"  {name}: no existe, saltado")
            continue

        v, gain = load(name)
        touch = res not in NO_TOUCH
        pcm, k = finish(v, touch)

        write_wav(os.path.join(OUT, res + ".wav"), pcm, RATE)
        total += len(pcm)
        print(f"  {res + '.wav':20s} {len(pcm) / 1024:7.1f} KB  "
              f"{len(pcm) / RATE:5.2f}s  (de {name}.ogg, volumen {gain:g}, "
              + (f"normalizado {db(k):+.1f} dB)" if touch else "sin tocar)"))

    for res, names in MIXES:
        acc = []
        for name in names:
            v, _ = load(name)
            if len(v) > len(acc):
                acc += [0.0] * (len(v) - len(acc))
            for i, x in enumerate(v):
                acc[i] += x
        peak = max(abs(x) for x in acc)
        end = len(acc)
        while end > 1 and abs(acc[end - 1]) < TRIM:
            end -= 1
        pcm, k = finish(acc[:end], True)

        write_wav(os.path.join(OUT, res + ".wav"), pcm, RATE)
        total += len(pcm)
        print(f"  {res + '.wav':20s} {len(pcm) / 1024:7.1f} KB  "
              f"{len(pcm) / RATE:5.2f}s  ({' + '.join(names)}: pico de la "
              f"suma {peak / 32768:.2f} de la escala, normalizado {db(k):+.1f} dB)")

    print(f"\n  total {total / 1024:.0f} KB de PCM")


if __name__ == "__main__":
    main()
