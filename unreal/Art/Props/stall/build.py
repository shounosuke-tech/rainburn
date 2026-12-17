"""屋台の台。幅 260、奥行き 90、高さ 110 cm の当たりに重なる。原点は底の真ん中、前が +X。"""
import math


def build(a):
    parts = [a.box((0, 0, 106), (94, 264, 7), "Wood", bevel=1.2), a.box((0, 0, 100.5), (88, 256, 5), "Steel", bevel=0.6)]
    parts += [a.box((x, y, 50), (7, 7, 100), "Steel", bevel=0.8) for x in (-40, 40) for y in (-124, 0, 124)]
    parts += [a.box((-2, 0, 14), (84, 252, 5), "Steel", bevel=0.6), a.box((-2, 0, 55), (80, 250, 3), "Wood", bevel=0.4)]
    # 前の板張り。少しずつ幅と色合いの違う板に見えるよう、すき間を開ける
    for side in (-1, 1):
        for i in range(11):
            parts.append(a.box((side * 42, -114 + i * 22.8, 46 + (i % 3) * 0.8), (3, 21.4, 74), "Wood", bevel=0.5))
    parts += [a.box((0, side * 126, 48), (80, 3, 78), "Wood", bevel=0.5) for side in (-1, 1)]
    # 短いのれん
    for i in range(6):
        parts.append(a.box((47.2, -105 + i * 42, 88), (1.2, 38, 20), "Cloth", bevel=0.4).moved(pitch=(i % 2) * 1.5 - 0.7))
    # 天板の上の品物: 丼の山、瓶、鍋。当たりがないので低い物だけにする
    for y, count in ((-96, 4), (-78, 3), (52, 5)):
        for i in range(count):
            parts.append(a.lathe([(3, 0), (4, 1), (7.5, 5), (8, 6), (7.4, 6), (3.6, 1.6), (0, 1.4)], "Cloth" if i % 2 else "Steel", at=(-18 + (y % 7), y, 109.5 + i * 2.2), axis="z", sides=18))
    for i in range(7):
        parts.append(a.lathe([(0, 0), (2.6, 0), (2.8, 1), (2.8, 10), (1.1, 14), (1.1, 17), (0, 17)], "Wood" if i % 3 else "Steel", at=(-30 + (i % 2) * 7, 78 + i * 5.5, 109.5), axis="z", sides=12))
    for y, size in ((-30, 15), (12, 12)):
        parts += [a.tube((-12, y, 116), 13, size, "Steel", axis="z", sides=24, bevel=1.0), a.tube((-12, y, 123), 2, size * 0.94, "Steel", axis="z", sides=24, bevel=0.8), a.ball((-12, y, 125), 1.6, "Wood")]
        parts += [a.box((-12, y + side * (size + 2), 119), (5, 4, 2), "Wood", bevel=0.5) for side in (-1, 1)]
    parts += [a.box((20, -50, 110.4), (24, 34, 1.8), "Wood", bevel=0.5), a.box((22, 30, 110.2), (30, 22, 1.4), "Steel", bevel=0.4)]
    # 天板の下の明かり
    parts += [a.box((46, 0, 99.4), (2, 244, 1.6), "Neon"), a.box((-46, 0, 99.4), (2, 244, 1.6), "Neon")]
    return {"Body": parts}
