"""2階の小さな鉄のベランダと干した布。幅 220 cm。原点は壁の、床の高さ。"""


def build(a):
    parts = [a.box((36, 0, 0), (72, 222, 6), "Steel", bevel=1.0), *(a.profile([(0, -4), (64, -4), (0, -44)], 5, "Dark", y=y) for y in (-95, 95))]
    rail = [(2, -108, 92), (70, -108, 92), (70, 108, 92), (2, 108, 92)]
    for lift in (0, -80):
        parts += [a.limb((p[0], p[1], p[2] + lift), (q[0], q[1], q[2] + lift), 1.8, 1.8, "Steel", 10) for p, q in zip(rail, rail[1:])]
    parts += [a.tube((70, -108 + i * 12, 48), 84, 0.9, "Steel", axis="z", sides=8) for i in range(19)]
    parts += [a.tube((x, side * 108, 48), 84, 0.9, "Steel", axis="z", sides=8) for x in (14, 28, 42, 56) for side in (-1, 1)]
    for y, wide, drop, slot in ((-60, 46, 62, "Cloth"), (-8, 34, 48, "Cloth2"), (50, 60, 56, "Cloth")):
        parts += [a.box((72.6, y, 93 - drop / 2), (1.4, wide, drop), slot, bevel=0.5), a.box((67.6, y, 93 - drop / 4), (1.4, wide, drop / 2), slot, bevel=0.5), a.box((70, y, 94), (6, wide, 1.4), slot, bevel=0.5)]
    parts += [a.box((20, 84, 22), (30, 36, 38), "Dark", bevel=1.4)]
    return {"Body": parts}
