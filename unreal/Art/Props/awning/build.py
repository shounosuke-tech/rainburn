"""屋台の日よけ。160 x 300 cm。原点は日よけの底の真ん中。"""
import math


def build(a):
    parts = []
    # 布: 波打つ縞。両側へ下がる
    for i in range(10):
        y = -135 + i * 30
        slot = "Cloth" if i % 2 else "Stripe"
        top = [(-84, -8), (-60, 2 + (i % 2)), (0, 16), (60, 2 + (i % 2)), (84, -8), (84, -9.2), (60, 0.8 + (i % 2)), (0, 14.6), (-60, 0.8 + (i % 2)), (-84, -9.2)]
        parts.append(a.profile(top, 30, slot, y=y))
        for side in (-1, 1):
            parts.append(a.box((side * 84, y, -15), (1.2, 28.5, 14), slot, bevel=0.4))
    parts += [a.tube((x, 0, z), 304, 1.8, "Steel", axis="y", sides=12) for x, z in ((-60, -2), (60, -2), (0, 12))]
    parts += [a.tube((0, y, -2), 124, 1.5, "Steel", axis="x", sides=12) for y in (-120, 0, 120)]
    # つり下げた裸電球
    for y in (-90, -30, 30, 90):
        parts += [a.tube((0, y, 1), 22, 0.35, "Steel", axis="z", sides=8), a.tube((0, y, -11), 4, 2.4, "Steel", axis="z", sides=12), a.ball((0, y, -15.5), 4.2, "Neon")]
    # 建物から下がる針金
    parts += [a.pipe([(x, y, 2), (x * 0.5, y * 1.02, 60), (0, y * 1.05, 140)], 0.5, "Steel", 6) for x in (-60, 60) for y in (-120, 120)]
    return {"Body": parts}
