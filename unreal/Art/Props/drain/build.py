"""道の真ん中の溝のふた。長さ 300 cm、厚さ 1 cm。原点は地面。"""


def build(a):
    parts = [a.box((0, side * 21, 0.2), (300, 4, 2), "Iron", bevel=0.4) for side in (-1, 1)]
    parts += [a.box((-147 + i * 7, 0, 0), (2.6, 38, 1.6), "Iron", bevel=0.3) for i in range(43)]
    return {"Body": parts}
