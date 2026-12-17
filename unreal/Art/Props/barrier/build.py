"""低い遮蔽のコンクリート塀。長さ 350 cm で作り、並べる側が2倍に伸ばす。50 x 350 x 120 cm。原点は底の真ん中。"""


def build(a):
    parts = []
    for y in (-88, 88):
        wall = a.profile([(-25, 0), (-25, 22), (-17, 46), (-14, 112), (-9, 120), (9, 120), (14, 112), (17, 46), (25, 22), (25, 0)], 173, "Concrete", y=y, bevel=1.2)
        wall.cut(a.box((0, y, 0), (60, 60, 14), "Dark", bevel=1.0))
        parts.append(wall)
        parts += [a.tube((0, y + s * 52, 120), 2, 3, "Dark", axis="z", sides=12) for s in (-1, 1)]
        # 危険のしま
        for side in (-1, 1):
            for i in range(5):
                stripe = a.box((0, 0, 0), (0.8, 9, 26), "Paint").moved(roll=28).moved((side * 15.9, y - 60 + i * 30, 78), pitch=side * 2.6)
                parts.append(stripe)
    parts += [a.box((0, 0, z), (20, 6, 8), "Dark", bevel=0.8) for z in (40, 90)]
    return {"Body": parts}
