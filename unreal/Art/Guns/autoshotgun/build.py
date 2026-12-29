"""コンバットショットガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 前に付いた大きな丸い弾倉、赤い箱形の胴、口の広い太い銃身。
"""
import art_guns as g


def build(a):
    # --- 胴: 赤い厚い箱。角を大きく落とす
    body = a.profile([(-12.6, -3.2), (-13.4, 2.0), (-10.6, 4.2), (20.0, 4.2), (23.0, 2.4), (23.0, -3.4), (20.6, -4.8), (-9.8, -4.0)], 5.6, "Shell", bevel=0.7)
    body.cut(a.box((3.0, 2.9, 0.9), (10.4, 1.0, 2.4), "Polymer", bevel=0.15))
    g.slashes(a, body, 11.6, -2.6, 4, 2.1, 4.2, "Polymer", 2.8)
    well = a.profile([(5.0, -3.8), (20.0, -3.8), (19.2, -6.2), (6.0, -6.2)], 5.4, "Metal", bevel=0.5)

    # --- 銃身と、上の放熱の板
    barrel = a.tube((36.0, 0, 0), 28.0, 1.75, "Metal", inner=1.2, sides=20, bevel=0.15)
    choke = a.tube((49.0, 0, 0), 6.0, 2.4, "Metal", inner=1.35, sides=8, bevel=0.35)
    for i in range(2):
        choke.cut(a.box((48.0 + i * 2.2, 0, 1.6), (1.0, 6, 2.0), "Polymer"))
    shield = a.profile([(22.0, 1.4), (22.0, 3.6), (40.6, 3.0), (42.4, 1.4)], 4.0, "Metal", bevel=0.4)
    for i in range(5):
        shield.cut(a.box((25.4 + i * 3.4, 0, 2.4), (1.8, 9, 0.9), "Polymer", bevel=0.1))
    # 前の持ち手: 大きな塊。滑り止めの溝
    fore = a.profile([(22.4, -1.0), (40.0, -1.0), (38.4, -4.4), (34.0, -5.4), (25.6, -5.4), (22.4, -4.0)], 5.0, "Polymer", bevel=0.9)
    for i in range(5):
        fore.cut(a.box((26.0 + i * 2.4, 0, -5.3), (0.9, 7, 1.0), "Polymer"))
    lamp = [a.box((21.6, y, 2.7), (1.6, 0.4, 0.8), "Light", bevel=0.05) for y in (-2.75, 2.75)]

    rail = a.box((2.0, 0, 4.4), (26.0, 2.4, 0.9), "Metal", bevel=0.2)
    sights = [*g.rear_sight(a, -6.0, 4.7, 7.0), *g.front_sight(a, 37.0, 3.0, 7.0)]

    # --- 銃床: 太い筒と、下がった板
    rod = a.tube((-20.0, 0, 0.6), 18.0, 1.6, "Metal", sides=12, bevel=0.2)
    stock = a.profile([(-17.0, 2.8), (-17.0, -1.6), (-27.0, -8.6), (-31.6, -8.6), (-31.6, 2.8)], 4.0, "Polymer", bevel=0.8)
    stock.cut(a.profile([(-21.4, -1.8), (-27.4, -6.4), (-28.8, -6.4), (-28.8, -1.8)], 9, "Polymer", bevel=0.3))
    pad = a.profile([(-31.0, 3.2), (-31.0, -9.2), (-33.6, -8.8), (-33.2, 2.8)], 4.4, "Metal", bevel=0.5)
    parts = [body, well, barrel, choke, shield, fore, *lamp, rail, *sights, rod, stock, pad, g.grip(a, width=3.4), g.guard(a, 5.2), g.trigger(a, slot="Metal"), *g.pins(a, [(-9.6, 0.4), (-1.6, -2.4), (18.4, 2.4)], 5.9, slot="Metal")]

    # --- 丸い弾倉: 横に輪と、残りの光
    drum = a.tube((12.5, 0, -12.6), 6.4, 6.6, "Polymer", axis="y", sides=28, bevel=0.7)
    neck = a.box((12.5, 0, -6.4), (9.4, 4.2, 4.0), "Polymer", bevel=0.4)
    faces = []
    for y in (-3.2, 3.2):
        faces += [a.tube((12.5, y, -12.6), 0.5, 5.0, "Metal", inner=3.9, axis="y", sides=28, bevel=0.1), a.tube((12.5, y, -12.6), 0.9, 1.7, "Metal", axis="y", sides=6, bevel=0.2),
                  a.tube((12.5, y, -12.6), 0.3, 3.2, "Light", inner=2.7, axis="y", sides=28)]
    bolt = [a.box((3.0, 2.5, 0.9), (10.0, 0.5, 2.0), "Metal", bevel=0.1), a.profile([(2.0, 0.0), (1.8, 1.4), (4.6, 1.4), (5.2, 0.0)], 2.6, "Metal", y=3.8, bevel=0.3)]
    return {"Body": parts, "Magazine": [drum, neck, *faces], "Slide": bolt}
