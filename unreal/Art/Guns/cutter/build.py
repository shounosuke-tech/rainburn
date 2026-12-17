"""カッター (刃を飛ばす銃) の形。原点は引き金の上の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 先で回る2枚の大きな丸い刃、その上をおおう黄色い覆い、しま模様の原動機、上の太い持ち手。
"""
import math

import art_guns as g

HUB = (25.0, 0.0, -3.0)


def saw(a, y, turn):
    """刃が1枚。自分の中心が原点で、Y が軸。"""
    teeth, count = [], 14
    for i in range(count):
        t = math.radians(turn + i * 360 / count)
        n = math.radians(turn + (i + 1) * 360 / count)
        teeth += [(math.cos(t) * 8.6, math.sin(t) * 8.6), (math.cos(t + (n - t) * 0.35) * 7.4, math.sin(t + (n - t) * 0.35) * 7.4)]
    blade = a.profile(teeth, 0.35, "Steel", y=y)
    for i in range(4):
        t = math.radians(turn + i * 90)
        blade.cut(a.tube((math.cos(t) * 4.6, y, math.sin(t) * 4.6), 2, 1.1, "Metal", axis="y", sides=14))
    return [blade, a.tube((0, y, 0), 0.7, 2.4, "Metal", axis="y", sides=20, bevel=0.12)]


def build(a):
    # --- 本体: 四角い原動機
    motor = a.profile([(-11.0, -3.6), (-11.6, 2.2), (-9.4, 3.8), (9.0, 3.8), (11.4, 2.2), (11.4, -4.6), (3.6, -4.6), (2.0, -3.8)], 6.4, "Polymer", bevel=0.7)
    for i in range(5):
        g.engrave(a, motor, [(-9.4 + i * 1.5, -1.8), (-8.7 + i * 1.5, -1.8), (-8.7 + i * 1.5, 2.2), (-9.4 + i * 1.5, 2.2)], 0.9, "Metal", 3.2)
    plate = [a.profile([(-1.0, -2.8), (-1.0, 2.6), (8.6, 2.6), (10.2, 1.0), (10.2, -2.8)], 0.6, "Shell", y=y, bevel=0.15) for y in (-3.3, 3.3)]
    stripes = [a.profile([(0.0 + i * 2.8, -2.4), (1.3 + i * 2.8, -2.4), (3.5 + i * 2.8, 2.0), (2.2 + i * 2.8, 2.0)], 0.3, "Polymer", y=y) for i in range(3) for y in (-3.6, 3.6)]

    # --- 刃を支える2本の腕と、上の覆い
    arms = [a.profile([(9.0, 1.4), (9.0, -3.8), (24.2, -4.8), (27.0, -3.6), (27.0, -1.6), (24.6, -0.8)], 0.9, "Metal", y=y, bevel=0.2) for y in (-3.9, 3.9)]
    axle = a.tube(HUB, 9.2, 0.9, "Steel", axis="y", sides=14, bevel=0.15)
    nuts = [a.tube((HUB[0], y, HUB[2]), 0.8, 1.7, "Steel", axis="y", sides=6, bevel=0.2) for y in (-4.6, 4.6)]
    arc = [(math.cos(math.radians(t)), math.sin(math.radians(t))) for t in range(28, 169, 10)]
    hood = a.profile([*((HUB[0] + x * 10.6, HUB[2] + z * 10.6) for x, z in arc), *((HUB[0] + x * 9.3, HUB[2] + z * 9.3) for x, z in reversed(arc))], 8.6, "Shell", bevel=0.25)
    for t in (60, 85, 110):
        x, z = HUB[0] + math.cos(math.radians(t)) * 10, HUB[2] + math.sin(math.radians(t)) * 10
        hood.cut(a.box((0, 0, 0), (2.0, 4.4, 4.0), "Metal", bevel=0.2).moved((x, 0, z), pitch=t - 90))
    stem = a.profile([(10.0, 3.2), (10.0, -2.6), (14.4, -1.8), (17.0, 3.4), (15.4, 4.4)], 4.0, "Metal", bevel=0.4)

    # --- 上の太い持ち手 (左手)
    side = a.pipe([(10.0, -3.4, -1.0), (11.2, -6.4, -1.0), (13.0, -7.6, -1.6), (13.6, -7.8, -6.4)], 0.8, "Metal", 12)
    hold = a.tube((13.6, -7.8, -5.6), 7.6, 1.45, "Polymer", axis="z", sides=14, bevel=0.35)

    # --- 後ろ: 短い銃床
    stock = a.profile([(-10.8, 2.6), (-10.8, -2.6), (-15.6, -2.8), (-21.0, -6.8), (-23.4, -6.8), (-23.4, 2.2)], 3.8, "Polymer", bevel=0.7)
    stock.cut(a.profile([(-15.0, 0.6), (-15.4, -1.0), (-20.6, -4.8), (-21.0, 0.6)], 9, "Polymer", bevel=0.3))
    pad = a.profile([(-22.8, 3.0), (-22.8, -7.6), (-24.6, -7.4), (-25.2, 2.8)], 4.4, "Shell", bevel=0.45)
    pipes = [a.pipe([(-8.0, y * 2.6, 3.4), (-5.0, y * 3.0, 4.6), (6.0, y * 3.0, 4.4), (12.0, y * 2.4, 2.4)], 0.5, "Metal", 10) for y in (-1, 1)]
    lamp = [a.box((-9.4, 0, 3.9), (2.0, 3.4, 0.4), "Light", bevel=0.1)]

    sights = [*g.rear_sight(a, -5.0, 3.6, 9.4, "Metal"), *g.front_sight(a, 22.0, 7.0, 9.4, "Metal")]
    body = [motor, *plate, *stripes, *arms, axle, *nuts, hood, stem, side, hold, stock, pad, *pipes, *lamp, *sights,
            g.grip(a, width=3.3), g.trigger(a), g.guard(a, 4.6), *g.pins(a, [(-9.6, -2.6)], 6.7, radius=0.5)]

    # --- 弾倉: 重ねた刃が見える箱
    case = a.profile([(5.2, -4.0), (12.8, -4.0), (13.4, -13.0), (12.0, -14.2), (6.2, -14.2), (4.8, -13.0)], 5.0, "Metal", bevel=0.5)
    case.cut(a.profile([(6.4, -5.8), (11.8, -5.8), (12.0, -12.4), (6.2, -12.4)], 9, "Polymer", bevel=0.2))
    disks = [a.tube((9.1, 0, -6.6 - i * 1.15), 0.45, 2.9, "Steel", axis="z", sides=12, bevel=0.1) for i in range(5)]
    rod = a.tube((9.1, 0, -9.0), 7.4, 0.7, "Light", axis="z", sides=10)
    return {"Body": body, "Magazine": [case, *disks, rod], "Blade": [*saw(a, -1.9, 0), *saw(a, 1.9, 13)]}
