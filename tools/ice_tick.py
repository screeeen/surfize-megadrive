#!/usr/bin/env python3
"""El tic-tac del HIELO: sintetizado (no hay reloj en MonsterLite ni en el
GML). 8 bits mono a 13300 Hz, pico a -6 dBFS, como el resto (ml2md_audio.py).

uso: python3 tools/ice_tick.py
"""
import math
import os
import random
import wave

RATE = 13300
PEAK = 64
DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sound")


def click(freq, ms=35):
    rnd = random.Random(freq)
    n = RATE * ms // 1000
    out = []
    for i in range(n):
        t = i / RATE
        # Golpe de ruido muy corto sobre una resonancia que se apaga.
        v = math.sin(2 * math.pi * freq * t) * math.exp(-t / 0.006)
        v += rnd.uniform(-1, 1) * math.exp(-t / 0.0012)
        v *= min(1.0, i / 4, (n - 1 - i) / 60)
        out.append(v)
    top = max(abs(v) for v in out)
    return bytes(128 + round(v * PEAK / top) for v in out)


def main():
    for name, freq in (("iceTick", 2600), ("iceTock", 1700)):
        with wave.open(os.path.join(DIR, name + ".wav"), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(1)
            w.setframerate(RATE)
            w.writeframes(click(freq))
    print("tic-tac del HIELO en res/sound")


if __name__ == "__main__":
    main()
