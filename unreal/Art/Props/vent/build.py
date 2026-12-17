"""室外機。壁の棚に載っている。原点は壁の、棚の高さ。"""
import math


def build(a):
    shell = a.box((24, 0, 32), (36, 86, 60), "Shell", bevel=2.0).cut(a.tube((41, -14, 32), 8, 25, "Dark", axis="x", sides=36))
    parts = [shell, a.tube((36, -14, 32), 2, 25, "Dark", axis="x", sides=36), a.tube((39, -14, 32), 5, 6, "Dark", axis="x", sides=20, bevel=1.0)]
    for i in range(5):
        parts.append(a.box((0, 13, 0), (1.2, 17, 11), "Dark", bevel=0.3).moved(roll=0).moved((38, -14, 32), roll=i * 72))
    parts += [a.tube((42.5, -14, 32), 0.9, 25.4 - i * 4.2, "Dark", inner=24.4 - i * 4.2, axis="x", sides=36) for i in range(6)]
    parts += [a.box((42.6, 29, 12 + i * 5), (1.2, 20, 2), "Dark", bevel=0.3) for i in range(9)]
    parts += [a.box((20, y, -1), (40, 5, 4), "Dark", bevel=0.6) for y in (-32, 32)]
    parts += [a.pipe([(2, y, -22), (36, y, -3)], 1.6, "Dark", 8) for y in (-32, 32)]
    for i in range(2):
        parts.append(a.pipe([(24, 43, 18 + i * 7), (24, 50 + i * 3, 18 + i * 7), (20, 53 + i * 4, 10), (8, 54 + i * 4, 0), (4, 54 + i * 4, -70)], 1.7, "Copper", 10))
    return {"Body": parts}
