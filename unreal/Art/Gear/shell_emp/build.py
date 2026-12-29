"""電磁グレネード: 光る芯を、3本の輪と上下のふたで囲んだ玉。原点は真ん中 (cm)。"""
import math


def build(a):
    core = a.ball((0, 0, 0), 2.5, "Light")
    caps = [a.tube((0, 0, z), 1.8, 2.4, "Shell", axis="z", sides=8, bevel=0.4) for z in (-3.6, 3.6)]
    ribs = []
    for i in range(4):
        x, y = math.cos(math.radians(90 * i + 45)), math.sin(math.radians(90 * i + 45))
        ribs.append(a.pipe([(x * 2.0, y * 2.0, -3.6), (x * 3.6, y * 3.6, -1.8), (x * 3.6, y * 3.6, 1.8), (x * 2.0, y * 2.0, 3.6)], 0.5, "Shell", 10))
    coil = [a.ring((0, 0, z), (0, 0, 1), 3.0, 0.32, "Metal") for z in (-1.3, 0.0, 1.3)]
    button = a.tube((0, 0, 4.9), 1.0, 1.0, "Metal", axis="z", sides=12, bevel=0.2)
    return {"Body": [core, *caps, *ribs, *coil, button]}
