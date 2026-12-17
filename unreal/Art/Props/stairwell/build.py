"""屋上へ出る階段の小屋。400 x 400 x 260 cm の当たりに重なる。上に乗れるので平ら。原点は底の真ん中、前が +X。"""


def build(a):
    hut = a.box((0, 0, 128), (388, 388, 254), "Wall", bevel=3.0)
    hut.cut(a.box((192, 0, 106), (24, 116, 212), "Dark", bevel=1.0))
    parts = [hut, a.box((0, 0, 8), (398, 398, 16), "Dark", bevel=2.0), a.box((0, 0, 250), (400, 400, 20), "Dark", bevel=2.5)]
    # 鉄の戸と、上の出口の明かり
    parts += [a.box((186, 0, 104), (6, 108, 208), "Steel", bevel=1.2), a.box((190, 0, 156), (3, 60, 44), "Dark", bevel=1.0), a.box((190, 0, 56), (3, 84, 70), "Dark", bevel=1.0), a.box((194, 0, 100), (4, 100, 6), "Dark", bevel=0.8), a.box((197, 0, 228), (6, 74, 18), "Neon", bevel=1.0), a.box((194, 0, 228), (4, 84, 26), "Dark", bevel=1.0)]
    # 横: 換気の羽板と配管
    for side in (-1, 1):
        parts += [a.box((-70, side * 194, 176), (110, 6, 70), "Dark", bevel=1.0), *(a.box((-70, side * 197, 148 + i * 9), (104, 4, 3.5), "Steel", bevel=0.5) for i in range(7))]
        parts += [a.pipe([(90 + i * 14, side * 196, 16), (90 + i * 14, side * 196, 236)], 3.2, "Steel", 12) for i in range(3)]
        parts += [a.box((104, side * 196, z), (48, 7, 5), "Dark", bevel=0.6) for z in (60, 140, 214)]
    parts += [a.box((-195, -60, 110), (9, 90, 120), "Dark", bevel=1.5), a.box((-199, -60, 140), (3, 60, 3), "Neon"), a.box((-196, 80, 190), (8, 60, 60), "Steel", bevel=1.5)]
    return {"Body": parts}
