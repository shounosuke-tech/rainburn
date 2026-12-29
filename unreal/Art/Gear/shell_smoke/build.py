"""スモークグレネード: 細長い缶。上下の輪と、煙の出る穴の並び。原点は真ん中 (cm)。"""
import math


def build(a):
    can = a.tube((0, 0, 0), 10.4, 2.8, "Shell", axis="z", sides=20, bevel=0.4)
    rims = [a.tube((0, 0, z), 0.9, 3.05, "Metal", axis="z", sides=20, bevel=0.2) for z in (-4.6, 4.6)]
    band = a.tube((0, 0, -1.4), 2.0, 2.9, "Light", axis="z", sides=20, bevel=0.1)
    holes = [a.ball((math.cos(math.radians(60 * i)) * 2.45, math.sin(math.radians(60 * i)) * 2.45, 2.6), 0.5, "Metal") for i in range(6)]
    neck = a.tube((0, 0, 5.8), 1.6, 1.3, "Metal", axis="z", sides=12, bevel=0.2)
    lever = a.profile([(-0.8, 7.0), (2.2, 7.0), (3.9, 4.8), (3.9, -1.6), (3.5, -1.6), (3.4, 4.6), (2.0, 6.3), (-0.8, 6.3)], 1.3, "Metal", bevel=0.08)
    pin = a.ring((-1.7, 0, 6.2), (0, 1, 0), 1.1, 0.2, "Metal")
    return {"Body": [can, *rims, band, *holes, neck, lever, pin]}
