"""ライトマシンガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 下の大きな弾の箱と、そこから上がる弾の帯、放熱のひれが並ぶ太い銃身、上の持ち手。
"""
import math

import art_guns as g


def build(a):
    # --- 本体: 厚い箱。上のふたは後ろが高い
    receiver = a.profile([(-12.6, -3.8), (-12.6, 1.6), (-11.0, 2.6), (19.0, 2.6), (20.6, 1.2), (20.6, -4.4), (4.0, -4.4), (2.2, -3.8)], 5.6, "Metal", bevel=0.6)
    receiver.cut(a.box((11.0, 2.9, 0.6), (8.4, 1.2, 2.2), "Polymer", bevel=0.2))
    g.slashes(a, receiver, -10.6, -2.4, 4, 1.9, 3.2, "Polymer", 2.9)
    cover = a.profile([(-11.4, 2.2), (-10.4, 4.4), (-2.0, 4.8), (14.0, 3.8), (17.6, 2.2)], 5.0, "Shell", bevel=0.6)
    for i in range(3):
        cover.cut(a.box((1.0 + i * 3.0, 0, 4.5), (1.4, 3.0, 0.7), "Polymer", bevel=0.1))

    # --- 前: 緑の覆い、放熱のひれ、広がった銃口
    shroud = a.profile([(20.0, -3.8), (20.0, 1.8), (30.6, 1.8), (33.4, -0.6), (31.6, -3.8)], 5.0, "Shell", bevel=0.7)
    for i in range(2):
        g.slashes(a, shroud, 22.0 + i * 4.2, -2.2, 2, 1.9, 2.6, "Polymer", 2.6, depth=0.9)
    barrel = a.lathe([(0, 18), (1.35, 18), (1.35, 52), (0, 52)], "Metal")
    fins = [a.tube((34.6 + i * 1.5, 0, 0), 0.6, 2.3 - i * 0.05, "Metal", sides=8, bevel=0.1) for i in range(9)]
    horn = a.lathe([(0, 50), (1.5, 50), (1.5, 52.4), (2.3, 57.4), (2.3, 58.0), (0, 58.0)], "Metal", sides=20)
    horn.cut(a.lathe([(0, 50), (0.8, 50), (0.8, 53), (1.8, 59), (0, 59)], "Polymer", sides=20))
    gas = a.tube((35, 0, -2.6), 18, 0.75, "Metal", sides=14, bevel=0.15)
    block = a.profile([(47.6, 1.8), (50.4, 1.8), (50.4, -3.6), (44.0, -3.6), (44.0, -1.8)], 2.4, "Metal", bevel=0.3)

    # --- 上の持ち手
    handle = [a.pipe([(17.6, 0, 2.6), (18.4, -2.6, 5.4), (20.0, -3.0, 6.0)], 0.55, "Metal", 10), a.tube((24.8, -3.0, 6.0), 10.2, 1.05, "Polymer", sides=12, bevel=0.25)]

    # --- 銃床: 厚い三角の板。下が斜めに抜ける
    stock = a.profile([(-12.0, 1.8), (-12.0, -3.4), (-17.0, -3.8), (-28.0, -9.6), (-33.6, -9.6), (-33.6, 1.4)], 4.2, "Polymer", bevel=0.8)
    stock.cut(a.profile([(-18.6, -0.8), (-19.0, -2.6), (-28.8, -7.4), (-30.8, -7.4), (-30.8, -0.8)], 9, "Polymer", bevel=0.4))
    pad = a.profile([(-33.0, 2.6), (-33.0, -10.4), (-35.0, -10.2), (-35.6, 2.4), (-30.0, 3.0), (-30.0, 1.8)], 4.6, "Metal", bevel=0.4)

    # --- たたんだ脚
    legs = [a.profile([(45.6, -2.6), (46.0, -3.8), (26.4, -5.6), (24.6, -5.4), (25.0, -4.6)], 1.0, "Metal", y=y, bevel=0.2) for y in (-2.2, 2.2)]

    body = [receiver, cover, shroud, barrel, *fins, horn, gas, block, *handle, stock, pad, *legs, g.grip(a, width=3.3), g.guard(a, 5.0), g.trigger(a),
            *g.pins(a, [(-10.4, -0.4), (0.6, -2.6), (18.4, -2.6)], 5.95, radius=0.5), *g.rear_sight(a, -7.6, 4.4, 7.4), *g.front_sight(a, 48.8, 1.8, 7.4)]

    # --- 弾の箱: 角を落とした箱と、左の口へ上がる弾の帯
    box = a.profile([(6.2, -5.0), (19.8, -5.0), (20.6, -7.0), (20.0, -16.2), (18.4, -17.6), (8.0, -17.6), (6.4, -16.2)], 8.8, "Shell", bevel=0.9)
    for y in (-4.4, 4.4):
        box.cut(a.profile([(8.4, -7.2), (18.2, -7.2), (17.8, -15.4), (8.8, -15.4)], 0.6, "Polymer", y=y, bevel=0.1))
    ribs = [a.profile([(9.4 + i * 2.9, -7.8), (10.6 + i * 2.9, -7.8), (11.8 + i * 2.9, -14.8), (10.6 + i * 2.9, -14.8)], 0.4, "Metal", y=y, bevel=0.08) for i in range(2) for y in (-4.2, 4.2)]
    window = [a.box((17.0, y, -8.8 - i * 1.2), (0.9, 0.35, 0.8), "Light", bevel=0.05) for i in range(5) for y in (-4.15, 4.15)]
    strap = a.box((13.2, 0, -11.4), (1.6, 9.3, 12.9), "Polymer", bevel=0.2)
    belt = []
    for i in range(7):
        turn = math.radians(-40 + i * 22)
        y, z = -2.5 - math.cos(turn) * 2.7, -1.9 + math.sin(turn) * 3.0
        belt += [a.lathe([(0, 7.4), (0.55, 7.4), (0.55, 12.0), (0.32, 12.6), (0.32, 14.0), (0, 14.8)], "Steel", at=(0, y, z), sides=10), a.tube((9.4, y, z), 1.0, 0.68, "Metal", sides=10)]
    lid = a.profile([(7.0, -3.6), (18.8, -3.6), (19.4, -5.2), (6.4, -5.2)], 6.4, "Metal", bevel=0.35)
    bolt = [a.box((11.0, 2.5, 0.6), (8.0, 0.5, 1.8), "Steel", bevel=0.12), a.profile([(12.2, -0.2), (12.2, 1.4), (14.4, 1.4), (14.8, -0.2)], 2.4, "Steel", y=3.8, bevel=0.25)]
    return {"Body": body, "Magazine": [box, *ribs, *window, strap, *belt, lid], "Slide": bolt}
