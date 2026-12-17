"""裏口の鉄の扉と、上の明かり。幅 120、高さ 260 cm。原点は壁の下の真ん中。"""


def build(a):
    parts = [a.box((3, side * 54, 108), (10, 9, 216), "Frame", bevel=1.0) for side in (-1, 1)]
    parts += [a.box((3, 0, 217), (10, 117, 9), "Frame", bevel=1.0), a.box((4, 0, 3), (12, 100, 6), "Steel", bevel=0.8)]
    leaf = a.box((2, 0, 109), (6, 99, 208), "Leaf", bevel=0.8)
    leaf.cut(a.box((6, 0, 158), (5, 62, 70), "Leaf", bevel=1.0)).cut(a.box((6, 0, 60), (5, 70, 74), "Leaf", bevel=1.0))
    parts += [leaf, *(a.box((4, 0, 134 + i * 8), (2, 54, 3), "Frame", bevel=0.3).moved() for i in range(7))]
    parts += [a.box((6, 41, 104), (2, 8, 22), "Steel", bevel=0.5), a.tube((10, 38, 104), 14, 1.3, "Steel", axis="y", sides=10), *(a.tube((6, -49, z), 14, 2, "Steel", axis="z", sides=10) for z in (40, 110, 180))]
    # 明かり
    parts += [a.box((6, 0, 238), (12, 22, 9), "Frame", bevel=1.0), a.profile([(8, 246), (34, 238), (34, 236), (8, 243)], 32, "Frame"), a.tube((20, 0, 235), 24, 2.4, "Neon", axis="y", sides=12)]
    parts += [a.box((2, 74, 150), (5, 14, 20), "Steel", bevel=0.8), a.box((5, 74, 154), (1, 9, 6), "Neon")]
    return {"Body": parts}
