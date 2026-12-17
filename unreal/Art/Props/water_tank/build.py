"""屋上の水の桶。直径 280、高さ 350 cm の当たりに重なる。原点は底の真ん中。"""
import math


def build(a):
    parts = [a.tube((0, 0, 14), 28, 138, "Dark", axis="z", sides=40, bevel=2.0), a.tube((0, 0, 168), 290, 124, "Dark", axis="z", sides=40)]
    # 縦の板を並べた胴と、鉄の輪
    for i in range(30):
        turn = i * 12
        x, y = math.cos(math.radians(turn)) * 127, math.sin(math.radians(turn)) * 127
        parts.append(a.box((0, 0, 0), (9, 25.4, 278 + (i * 7) % 5), "Wood", bevel=1.3).moved((x, y, 168), yaw=turn))
    parts += [a.ring((0, 0, z), (0, 0, 1), 133, 2.6, "Steel", 40) for z in (52, 92, 140, 196, 256, 296)]
    # 低い三角の屋根
    parts += [a.lathe([(0, 305), (140, 305), (140, 312), (20, 342), (0, 343)], "Steel", axis="z", sides=20), a.tube((0, 0, 345), 10, 14, "Dark", axis="z", sides=16, bevel=1.5)]
    # はしごと管
    parts += [a.tube((137, y, 160), 310, 1.8, "Steel", axis="z", sides=10) for y in (-20, 20)]
    parts += [a.tube((137, 0, 24 + i * 28), 40, 1.5, "Steel", axis="y", sides=8) for i in range(11)]
    parts += [a.pipe([(-100, 80, 30), (-110, 88, 60), (-110, 88, 290), (-70, 60, 318)], 5, "Steel", 14)]
    parts += [a.box((128, -70, 120), (14, 46, 60), "Dark", bevel=2.0).moved(yaw=0), a.box((136, -70, 134), (2, 26, 5), "Neon", bevel=0.5)]
    return {"Body": parts}
