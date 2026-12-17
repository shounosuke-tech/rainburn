"""サブマシンガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 穴の開いた太い丸筒の前半分、前へ反った細長い弾倉、針金のような折りたたみの肩当て。
"""
import math

import art_guns as g


def build(a):
    # --- 本体: 短い箱。上が青灰色、下が黒
    upper = a.profile([(-10.5, -0.6), (-10.5, 2.2), (-8.4, 3.4), (12.2, 3.4), (14.0, 2.2), (14.0, -0.6)], 4.4, "Shell", bevel=0.5)
    upper.cut(a.box((4.4, 2.4, 1.0), (7.2, 1.0, 1.7), "Polymer", bevel=0.15))
    g.slashes(a, upper, -8.6, -0.1, 4, 1.7, 2.4, "Polymer", 2.3)
    lower = a.profile([(-9.8, -0.4), (-9.8, -3.2), (-8.6, -3.8), (6.4, -3.8), (7.6, -6.6), (13.4, -6.0), (14.2, -0.4)], 3.8, "Polymer", bevel=0.45)
    rail = [a.box((-4.6 + i * 2.1, 0, 3.6), (1.1, 1.9, 0.5), "Metal", bevel=0.1) for i in range(8)]

    # --- 太い筒: 銃身を包み、丸い穴が3列に並ぶ
    can = a.lathe([(0, 13.4), (2.1, 13.4), (2.9, 14.4), (2.9, 31.0), (2.4, 32.4), (0, 32.4)], "Metal", sides=32)
    can.cut(a.tube((24, 0, 0), 30, 1.9, "Polymer"))
    for i in range(5):
        for turn in (0, 60, 120):
            s, c = math.sin(math.radians(turn + i % 2 * 30)), math.cos(math.radians(turn + i % 2 * 30))
            middle = a.tube((0, 0, 0), 8, 0.85, "Polymer", axis="y", sides=14).moved((17.0 + i * 3.0, 0, 0), roll=turn + i % 2 * 30)
            can.cut(middle)
    bands = [a.tube((x, 0, 0), 1.1, 3.15, "Shell", inner=2.7, sides=32, bevel=0.15) for x in (14.8, 30.6)]
    barrel = a.lathe([(0, 10), (1.0, 10), (1.0, 33.6), (0.8, 34.4), (0, 34.4)], "Steel").cut(a.tube((33, 0, 0), 5, 0.55, "Polymer"))

    # --- 左手を添える短い角
    stop = a.profile([(15.6, -2.4), (21.8, -2.4), (21.2, -4.2), (19.6, -7.2), (17.4, -7.2), (16.8, -4.4)], 2.6, "Polymer", bevel=0.6)

    # --- 肩当て: 2本の細い棒と、曲がった板
    wires = [a.pipe([(-9.6, y, 1.2), (-21.5, y, 1.0), (-23.6, y, -0.6), (-24.2, y, -6.6)], 0.5, "Metal", 10) for y in (-1.5, 1.5)]
    plate = a.profile([(-24.8, 1.4), (-23.2, 1.0), (-23.4, -8.2), (-25.2, -8.6), (-25.8, -4.0)], 4.2, "Polymer", bevel=0.5)
    hinge = a.profile([(-12.2, 2.2), (-9.4, 2.4), (-9.4, -2.4), (-11.6, -2.0)], 4.0, "Metal", bevel=0.35)

    body = [upper, lower, *rail, can, *bands, barrel, stop, *wires, plate, hinge, g.grip(a), g.guard(a, 6.6), g.trigger(a),
            *g.pins(a, [(-8.2, -1.8), (3.6, -2.2), (12.2, -1.8)], 4.0), *g.rear_sight(a, -6.8, 3.5, 6.0), *g.front_sight(a, 14.8, 3.0, 6.0)]

    # --- 弾倉: 細長く、前へ反る
    def at(t, depth):
        turn = math.radians(8 + 24 * t)
        x, z = 10.4 + 17 * (t * math.sin(math.radians(8 + 12 * t))), -5.0 - 17 * t
        return x + depth * math.cos(turn), z + depth * math.sin(turn)
    steps = [i / 8 for i in range(9)]
    magazine = a.profile([*(at(t, 2.0) for t in steps), *(at(t, -2.0) for t in reversed(steps))], 2.3, "Metal", bevel=0.35)
    cells = []
    for y in (-1.15, 1.15):
        for t in (0.2, 0.34, 0.48, 0.62, 0.76):
            cells.append(a.profile([at(t, -0.5), at(t, 0.9), at(t + 0.08, 0.9), at(t + 0.08, -0.5)], 0.25, "Light", y=y))
    foot = a.profile([at(0.95, -2.4), at(0.95, 2.5), at(1.05, 2.5), at(1.05, -2.4)], 2.8, "Polymer", bevel=0.25)

    bolt = [a.box((4.4, 1.95, 1.0), (6.8, 0.5, 1.4), "Steel", bevel=0.12), a.tube((6.6, 3.0, 1.0), 2.4, 0.55, "Steel", axis="y", sides=12, bevel=0.15)]
    return {"Body": body, "Magazine": [magazine, *cells, foot], "Slide": bolt}
