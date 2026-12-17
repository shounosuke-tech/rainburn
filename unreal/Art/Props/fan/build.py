"""壁にはまった大きな換気扇。200 cm 角。奥から光が漏れる。原点は壁の、羽根の真ん中。"""


def build(a):
    frame = a.box((5, 0, 0), (14, 200, 200), "Shell", bevel=2.0).cut(a.tube((5, 0, 0), 30, 84, "Dark", axis="x", sides=48))
    parts = [frame, a.tube((0.5, 0, 0), 1, 84, "Neon", axis="x", sides=48), a.tube((6, 0, 0), 14, 88, "Dark", inner=82, axis="x", sides=48, bevel=1.0), a.tube((7, 0, 0), 12, 16, "Steel", axis="x", sides=24, bevel=2.0)]
    for i in range(7):
        parts.append(a.profile([(-9, 14), (-17, 60), (-13, 80), (15, 80), (19, 56), (9, 14)], 1.6, "Dark", bevel=0.3).moved(yaw=90).moved(roll=0).moved((6, 0, 0), roll=i * 360 / 7))
    parts += [a.tube((13, 0, 0), 1.4, 80 - i * 18, "Steel", inner=78.4 - i * 18, axis="x", sides=48) for i in range(4)]
    parts += [a.box((13, 0, 0), (1.6, 164, 2.4), "Steel"), a.box((13, 0, 0), (1.6, 2.4, 164), "Steel")]
    parts += [a.tube((12.5, y, z), 3, 4, "Steel", axis="x", sides=6, bevel=0.6) for y in (-90, 90) for z in (-90, 90)]
    return {"Body": parts}
