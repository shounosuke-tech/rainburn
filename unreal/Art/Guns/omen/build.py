"""オーメンの形。原点は引き金の上の、玉の通る線。X 前、Y 右、Z 上 (cm)。

見分ける形: 先で3本の太い爪が、赤く光る玉を抱える。胴は短く背が高く、後ろに放熱の板が並ぶ。架空の銃。
"""
import math

import art_guns as g


def around(solid, count, start=0):
    return [solid.moved((0, 0, 0), roll=start + 360 / count * i) for i in range(count)]


def build(a):
    # --- 胴: 前へ太くなる塊
    body = a.profile([(-13.0, -3.4), (-15.0, 1.0), (-12.4, 5.2), (2.0, 7.0), (14.0, 7.0), (17.0, 4.6), (17.0, -4.6), (12.0, -5.6), (-9.0, -4.4)], 7.4, "Shell", bevel=1.1)
    g.slashes(a, body, 1.6, -2.6, 4, 2.4, 4.6, "Polymer", 3.7, width=1.0)
    vents = [a.profile([(-12.4 + i * 2.4, 3.0), (-11.4 + i * 2.4, 3.0), (-10.8 + i * 2.4, 7.4 + i * 0.35), (-11.8 + i * 2.4, 7.4 + i * 0.35)], 5.4, "Metal", bevel=0.2) for i in range(5)]
    seams = [a.box((4.5, y, 4.4), (17.0, 0.4, 0.8), "Light", bevel=0.05) for y in (-3.62, 3.62)]

    # --- 玉を送り出す輪と、抱える玉
    collar = a.tube((18.0, 0, 0), 3.4, 7.0, "Metal", inner=3.6, sides=36, bevel=0.5)
    throat = a.tube((19.4, 0, 0), 1.0, 5.4, "Light", inner=4.4, sides=36)
    orb = a.ball((28.6, 0, 0), 4.6, "Light", 32)
    band = a.ring((28.6, 0, 0), (1, 0, 0.35), 5.0, 0.35, "Polymer", 32)

    # --- 3本の爪: 太い根元から外へ張り出し、先で内へ曲がる
    claw = a.profile([(16.4, 5.0), (19.0, 8.6), (28.0, 10.2), (36.0, 8.4), (41.0, 3.6), (39.6, 3.2), (34.6, 6.2), (27.6, 7.4), (21.4, 6.0), (18.6, 3.8)], 2.6, "Shell", bevel=0.45)
    spur = a.profile([(20.0, 6.0), (27.6, 7.7), (33.8, 6.6), (33.4, 6.0), (27.6, 7.0), (20.4, 5.4)], 1.0, "Light", bevel=0.05)
    knuckle = a.tube((21.4, 0, 7.2), 4.2, 1.5, "Metal", axis="y", sides=16, bevel=0.3)
    claws = [part for piece in (claw, spur, knuckle) for part in around(piece, 3, 60)]

    # --- 前の握り、照準、肩当て
    fore = a.profile([(9.4, -5.0), (19.4, -4.4), (18.6, -8.0), (15.6, -9.6), (10.8, -9.4)], 4.8, "Polymer", bevel=0.9)
    rail = a.box((4.0, 0, 7.3), (18.0, 2.2, 0.9), "Metal", bevel=0.2)
    sights = [*g.rear_sight(a, -3.0, 7.6, 10.4), *g.front_sight(a, 11.0, 7.6, 10.4)]
    rods = [a.pipe([(-12.0, y, 0.6), (-21.0, y, 0.0), (-26.0, y, -1.0)], 0.75, "Metal", 12) for y in (-1.7, 1.7)]
    pad = a.profile([(-25.0, 3.0), (-25.0, -8.2), (-28.0, -8.8), (-29.2, -3.6), (-28.4, 2.6)], 5.0, "Polymer", bevel=0.8)
    parts = [body, *vents, *seams, collar, throat, orb, band, *claws, fore, rail, *sights, *rods, pad, g.grip(a, width=3.3), g.guard(a, 5.6), g.trigger(a, slot="Metal"), *g.pins(a, [(-6.0, 1.4), (14.0, -2.6)], 7.8, slot="Metal")]

    # --- 玉の素の入った筒。握りの後ろへ下から差す
    cell = a.tube((-12.2, 0, -7.6), 9.0, 2.5, "Metal", axis="z", sides=20, bevel=0.4)
    glow = [a.tube((-12.2, 0, z), 0.9, 2.6, "Light", axis="z", sides=20) for z in (-6.6, -9.4)]
    foot = a.tube((-12.2, 0, -12.2), 1.2, 2.9, "Polymer", axis="z", sides=8, bevel=0.3)
    return {"Body": parts, "Magazine": [cell, *glow, foot]}
