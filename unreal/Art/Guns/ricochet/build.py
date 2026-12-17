"""リコシェットガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 短く太い胴、段のついたラッパ形の銃口、下に付いた丸い弾倉、桃色の輪。銃床がない。
"""
import math

import art_guns as g


def build(a):
    # --- 本体: 背の丸い短い塊
    shell = a.profile([(-8.6, -3.2), (-10.6, 0.2), (-9.4, 3.2), (-5.4, 4.4), (6.0, 4.4), (9.6, 3.2), (10.4, -3.0), (8.0, -4.0), (-6.4, -3.9)], 5.4, "Shell", bevel=1.0)
    g.slashes(a, shell, -5.0, -1.8, 3, 2.2, 3.2, "Polymer", 2.8, width=1.0)
    collar = a.tube((10.4, 0, 0), 2.6, 3.9, "Metal", sides=12, bevel=0.45)
    lights = [a.tube((12.1, 0, 0), 0.7, 3.5, "Light", sides=32), a.tube((17.0, 0, 0), 0.5, 3.0, "Light", sides=32)]

    # --- ラッパ: 3段に広がる
    horn = a.lathe([(0, 11.4), (3.2, 11.4), (3.2, 13.4), (2.6, 14.0), (2.6, 19.4), (3.4, 20.2), (3.4, 21.6), (4.6, 24.8), (4.6, 26.0), (4.2, 26.6), (0, 26.6)], "Metal", sides=32)
    horn.cut(a.lathe([(0, 16), (1.6, 16), (1.6, 21), (3.9, 25.6), (3.9, 28), (0, 28)], "Polymer", sides=32))
    throat = a.tube((20.2, 0, 0), 0.6, 2.1, "Light", inner=1.2, sides=28)
    teeth = [a.box((0, 0, 0), (3.0, 0.9, 1.2), "Steel", bevel=0.2).moved((25.0, math.sin(math.radians(t)) * 4.5, math.cos(math.radians(t)) * 4.5), roll=-t) for t in range(0, 360, 60)]
    vents = [a.profile([(14.6 + i * 1.6, 1.4), (15.4 + i * 1.6, 1.4), (15.8 + i * 1.6, 3.4), (15.0 + i * 1.6, 3.4)], 1.4, "Steel", bevel=0.1) for i in range(3)]

    # --- 後ろ: 丸い尾と、つり輪
    tail = a.ball((-9.4, 0, 0.6), (2.6, 2.3, 2.6), "Metal", 20)
    loop = a.ring((-12.4, 0, 0.4), (0, 1, 0), 1.3, 0.3, "Steel", 18)
    under = a.profile([(8.0, -2.4), (17.0, -2.2), (16.0, -5.0), (13.4, -8.8), (11.2, -8.8), (11.4, -5.4), (8.4, -4.2)], 2.8, "Polymer", bevel=0.6)

    body = [shell, collar, *lights, horn, throat, *teeth, *vents, tail, loop, under, g.grip(a, width=3.2), g.trigger(a),
            a.profile([(-3.4, -6.4), (-2.6, -7.4), (1.8, -7.4), (2.8, -3.6), (2.1, -3.6), (1.3, -6.7), (-2.2, -6.7), (-2.8, -6.0)], 1.2, "Metal", bevel=0.14),
            *g.pins(a, [(-6.6, 2.0), (7.6, 2.0), (8.0, -2.2)], 5.7), *g.rear_sight(a, -5.6, 4.2, 6.8, "Metal"), *g.front_sight(a, 14.0, 2.6, 6.8, "Metal")]

    # --- 弾倉: 左に張り出さない、縦の円盤。のぞき穴から弾が光る
    at = (6.6, 0, -8.0)
    drum = a.tube(at, 5.0, 4.0, "Metal", axis="y", sides=24, bevel=0.5)
    holes, balls = [], []
    for i in range(6):
        turn = math.radians(i * 60 + 15)
        x, z = at[0] + math.cos(turn) * 2.4, at[2] + math.sin(turn) * 2.4
        drum.cut(a.tube((x, 0, z), 8, 0.85, "Polymer", axis="y", sides=16))
        balls.append(a.ball((x, 0, z), (0.8, 2.3, 0.8), "Light", 14))
    hub = a.tube(at, 5.6, 1.0, "Steel", axis="y", sides=6, bevel=0.15)
    neck = a.profile([(4.4, -3.2), (9.0, -3.2), (9.4, -5.6), (4.0, -5.6)], 3.2, "Polymer", bevel=0.3)
    bolt = [a.tube((-1.0, 0, 4.4), 5.0, 0.8, "Steel", sides=12, bevel=0.2), a.box((-2.4, 0, 4.9), (1.4, 3.4, 1.0), "Steel", bevel=0.25)]
    return {"Body": body, "Magazine": [drum, *balls, hub, neck], "Slide": bolt}
