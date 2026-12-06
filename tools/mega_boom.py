#!/usr/bin/env python3
"""El zambombazo del MEGA, sintetizado: un golpe grave que cae de tono con
ruido encima. 8 bits mono a 13300 Hz.

uso: python3 tools/mega_boom.py
"""
import math
import os
import random
import wave

RATE = 13300
PEAK = 127          # a tope (el resto va a 64): tiene que reventar
DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res", "sound")


def main():
    rnd = random.Random(7)
    n = RATE * 390 // 1000                  # casi hasta el disparo siguiente
    out, phase, sub, low = [], 0.0, 0.0, 0.0
    for i in range(n):
        t = i / RATE
        f = 34 + 70 * math.exp(-t / 0.06)   # de 104 a 34 Hz
        phase += 2 * math.pi * f / RATE
        sub += math.pi * f / RATE           # una octava por debajo
        low += 0.10 * (rnd.uniform(-1, 1) - low)       # ruido grave
        v = (math.sin(phase) + 0.6 * math.sin(sub)) * math.exp(-t / 0.22)
        v += 5.0 * low * math.exp(-t / 0.09)
        v += rnd.uniform(-1, 1) * math.exp(-t / 0.006)  # el chasquido inicial
        v = math.tanh(3.5 * v)                          # muy saturado
        out.append(v * min(1.0, i / 4, (n - 1 - i) / 500))
    top = max(abs(v) for v in out)
    with wave.open(os.path.join(DIR, "megaBoom.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(1)
        w.setframerate(RATE)
        w.writeframes(bytes(128 + round(v * PEAK / top) for v in out))
    print("zambombazo en res/sound/megaBoom.wav")


if __name__ == "__main__":
    main()
