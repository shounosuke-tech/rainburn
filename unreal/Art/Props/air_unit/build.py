"""屋上の大きな室外機。200 x 250 x 140 cm の当たりに重なる。原点は底の真ん中、前が +X。"""


def build(a):
    parts = [a.box((0, 0, 73), (188, 240, 118), "Shell", bevel=3.0), a.box((0, 0, 7), (196, 246, 14), "Dark", bevel=2.0)]
    # 上: 2つの大きな羽根と、丸い網
    for y in (-60, 60):
        parts[0].cut(a.tube((0, y, 130), 30, 50, "Dark", axis="z", sides=40))
        parts += [a.tube((0, y, 134), 10, 54, "Shell", inner=49, axis="z", sides=40, bevel=1.0), a.tube((0, y, 126), 8, 11, "Dark", axis="z", sides=20, bevel=1.5)]
        parts += [a.box((28, 0, 0), (38, 15, 1.6), "Dark", bevel=0.4).moved(roll=24).moved((0, y, 125), yaw=i * 60) for i in range(6)]
        parts += [a.tube((0, y, 137.4), 1.4, 50 - i * 11, "Steel", inner=48.6 - i * 11, axis="z", sides=40) for i in range(4)]
        parts += [a.box((0, y, 137.4), (100, 1.6, 1.4), "Steel"), a.box((0, y, 137.4), (1.6, 100, 1.4), "Steel")]
    # 前と後ろ: 横の羽板、点検の戸、管
    for side in (1, -1):
        for y in (-61, 61):
            parts += [a.box((side * 93, y, 72), (4, 104, 88), "Dark", bevel=1.0)]
            parts += [a.box((side * 96, y, 36 + i * 9), (4, 98, 3), "Shell", bevel=0.5).moved() for i in range(9)]
    for side in (1, -1):
        parts += [a.box((0, side * 121, 72), (90, 5, 92), "Shell", bevel=1.5), a.box((34, side * 124, 72), (4, 4, 16), "Steel", bevel=0.8), a.box((-24, side * 124, 98), (20, 1.5, 12), "Neon", bevel=0.4)]
    parts += [a.box((x, y, 73), (8, 8, 120), "Dark", bevel=1.5) for x in (-93, 93) for y in (-119, 119)]
    parts += [a.pipe([(-60 + i * 12, 118, 30), (-60 + i * 12, 124, 22), (-60 + i * 12, 124, 4)], 3, "Steel", 12) for i in range(2)]
    return {"Body": parts}
