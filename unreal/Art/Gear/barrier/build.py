"""アンドロイドの防壁。x 厚み (前が +)、y 幅、z 上 (cm)。原点は足元の真ん中。

当たりは 30 x 240 x 220 の箱 (abilities.json の wall_size)。見た目もその中に収め、両側から同じに見せる。
"""
HALF, TOP = 118.0, 218.0


def sides(solids):
    return [*solids, *(solid.moved(scale=(1, -1, 1)) for solid in solids)]


def build(a):
    parts = []
    # 足元の発生器: 低い土台と、床に張り出す爪
    parts.append(a.profile([(-14, 0), (14, 0), (14, 8), (8, 19), (-8, 19), (-14, 8)], 226, "Frame", bevel=1.2))
    parts += [a.box((x, 0, 13.0), (1.4, 150, 2.0), "Light") for x in (-11.4, 11.4)]
    for i in range(5):
        parts.append(a.box((0, -80 + i * 40, 18.5), (19, 14, 5.0), "Metal", bevel=1.0))
    parts += sides([
        a.box((0, 92, 6), (29, 24, 12), "Metal", bevel=2.0), a.tube((0, 92, 12.4), 2.4, 4.4, "Frame", axis="z", sides=20, bevel=0.5),
        # 支柱: 途中で太さの変わる角柱と、光の溝
        a.box((0, HALF - 8, 62), (24, 15, 110), "Frame", bevel=2.2), a.box((0, HALF - 7, 160), (18, 12, 112), "Frame", bevel=1.8),
        a.box((0, HALF - 7.5, 116), (27, 16.5, 12), "Metal", bevel=1.6), a.box((0, HALF - 7.5, 30), (27, 16.5, 10), "Metal", bevel=1.6),
        *(a.box((x * 12.0, HALF - 8, 74), (1.6, 4.0, 54), "Light") for x in (-1, 1)), *(a.box((x * 9.0, HALF - 7, 165), (1.6, 3.2, 70), "Light") for x in (-1, 1)),
        a.tube((0, HALF - 18, 45), 9.0, 3.2, "Metal", axis="y", sides=18, bevel=0.6), a.tube((0, HALF - 16, 190), 8.0, 2.6, "Metal", axis="y", sides=18, bevel=0.6)])
    # 上の梁
    parts.append(a.profile([(-9, TOP - 14), (9, TOP - 14), (9, TOP - 5), (5, TOP), (-5, TOP), (-9, TOP - 5)], 236, "Frame", bevel=1.2))
    parts.append(a.box((0, 0, TOP - 8), (20, 52, 11), "Metal", bevel=1.6))
    parts += [a.box((x * 10.0, 0, TOP - 8), (1.2, 34, 2.6), "Light") for x in (-1, 1)]
    # 光の膜: 六角の板を並べた面と、明るい縁
    parts.append(a.box((0, 0, 111.5), (2.2, 206, 186), "Field"))
    # 1辺 20 の六角。辺を共有するので、隣とは 30 と 34.64 ずつずらす。辺の途中から始めて、角の継ぎ目をなくす
    corners = [(10, 17.32), (20, 0), (10, -17.32), (-10, -17.32), (-20, 0), (-10, 17.32)]
    for column in range(-3, 4):
        for row in range(5):
            y, z = column * 30.0, 41 + row * 34.64 + (17.32 if column % 2 else 0.0)
            if z < 196:
                parts.append(a.pipe([(0, y + dy, z + dz) for dy, dz in [(0, 17.32), *corners, (0, 17.32)]], 1.4, "Edge", 6))
    parts += [a.box((0, 0, z), (3.4, 202, 1.6), "Light") for z in (22.5, 202.5)]
    return {"Body": parts}
