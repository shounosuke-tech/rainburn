"""グレネードランチャーの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 横に張り出した5発の太い回る弾倉と、短くて口の大きい筒。弾を1発ずつ込めるので、外れる弾倉はない。
"""
import math

import art_guns as g


def build(a):
    # --- 枠: 後ろの板、上の梁、前の板で、弾倉を抱く
    frame = a.profile([(-10.0, -3.4), (-10.6, 2.6), (-8.0, 4.4), (20.6, 4.4), (21.6, 3.0), (21.6, -4.2), (18.6, -4.2), (18.6, 2.6), (4.4, 2.6), (4.4, -4.4), (-7.0, -4.0)], 4.2, "Shell", bevel=0.55)
    g.slashes(a, frame, -7.8, -1.8, 3, 2.1, 3.2, "Polymer", 2.1)
    plate = a.tube((4.0, 0, -2.4), 1.2, 5.0, "Metal", sides=30, bevel=0.3)
    front = a.tube((19.0, 0, -2.4), 1.2, 4.6, "Metal", sides=30, bevel=0.3)

    # --- 5発の弾倉。穴の奥に弾の頭が見え、外側に深い溝
    drum = a.tube((11.4, 0, -2.4), 13.2, 5.6, "Metal", sides=40, bevel=0.5)
    rounds = []
    for i in range(5):
        turn = math.tau * i / 5 + math.pi / 2
        y, z = math.cos(turn) * 3.2, math.sin(turn) * 3.2 - 2.4
        drum.cut(a.tube((14.6, y, z), 9.0, 1.65, "Polymer", sides=20))
        rounds += [a.ball((13.4, y, z), (2.4, 1.5, 1.5), "Mark", 14), a.tube((4.5, y, z), 0.5, 1.5, "Mark", sides=18, bevel=0.1)]
        flute = turn + math.pi / 5
        drum.cut(a.tube((13.0, math.cos(flute) * 6.2, math.sin(flute) * 6.2 - 2.4), 8.6, 1.35, "Metal", sides=16))
    ring = a.tube((6.6, 0, -2.4), 0.8, 5.75, "Light", sides=40)

    # --- 太い筒と、口の輪
    barrel = a.tube((27.0, 0, 0), 14.0, 2.9, "Metal", inner=2.1, sides=28, bevel=0.2)
    mouth = a.tube((33.4, 0, 0), 3.2, 3.7, "Shell", inner=2.2, sides=8, bevel=0.4)
    collar = a.tube((23.0, 0, 0), 2.0, 3.5, "Metal", inner=2.2, sides=8, bevel=0.3)
    marks = [a.tube((26.2 + i * 1.6, 0, 0), 0.7, 3.0, "Mark", inner=2.4, sides=28) for i in range(2)]

    # --- 前の縦の握り
    fore = a.profile([(22.6, -2.6), (28.4, -2.6), (27.8, -5.0), (28.8, -12.0), (27.4, -13.2), (24.2, -12.8), (23.6, -6.0)], 3.3, "Polymer", bevel=0.8)
    for i in range(4):
        fore.cut(a.box((26.0, 0, -6.2 - i * 1.6), (9.0, 5.0, 0.4), "Polymer"))

    # --- 照準: 弧を描くので、背の高い梯子の形
    rail = a.box((4.0, 0, 4.7), (22, 2.2, 0.9), "Metal", bevel=0.2)
    sights = [*g.rear_sight(a, -4.0, 4.9, 8.0), *g.front_sight(a, 14.0, 4.9, 8.0)]

    # --- 銃床: 2本の棒と肩当て
    rods = [a.pipe([(-9.4, y, 0.4), (-24.0, y, 0.0), (-28.0, y, -1.0)], 0.6, "Metal", 12) for y in (-1.3, 1.3)]
    pad = a.profile([(-27.2, 2.4), (-27.2, -8.4), (-29.8, -8.8), (-30.6, -4.0), (-30.0, 2.0)], 4.2, "Polymer", bevel=0.6)
    brace = a.profile([(-10.0, -2.6), (-12.0, -1.0), (-27.8, -6.0), (-27.8, -7.6)], 1.4, "Metal", bevel=0.25)
    return {"Body": [frame, plate, front, drum, *rounds, ring, barrel, mouth, collar, *marks, fore, rail, *sights, *rods, pad, brace, g.grip(a, width=3.3), g.guard(a, 3.8), g.trigger(a, slot="Metal"), *g.pins(a, [(-8.0, 1.2), (20.0, 3.4)], 4.6, slot="Metal")]}
