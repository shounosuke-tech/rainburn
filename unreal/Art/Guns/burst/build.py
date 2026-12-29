"""バーストライフルの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 弾倉が握りの後ろに入る短い銃。白い殻が後ろから前へ1枚でかぶさり、横に3つの光が並ぶ (3発)。
"""
import art_guns as g


def build(a):
    # --- 殻: 後ろが深く、前へ細くなる1枚
    shell = a.profile([(-31.0, -4.6), (-31.6, 1.4), (-28.0, 3.6), (4.0, 4.2), (17.0, 3.2), (24.0, 1.6), (24.0, -1.6), (12.0, -3.4), (-6.0, -3.4), (-10.4, -4.6)], 5.0, "Shell", bevel=0.8)
    g.slashes(a, shell, -27.0, -3.0, 3, 2.0, 2.6, "Polymer", 2.5)
    shell.cut(a.box((10.0, 2.5, 3.0), (9.0, 1.0, 1.0), "Polymer", bevel=0.1))
    dots = [a.box((-1.6 + i * 2.2, y, 1.0), (1.3, 0.3, 1.3), "Light", bevel=0.1) for i in range(3) for y in (-2.5, 2.5)]
    # 黒い下半分: 弾倉の入口と、手を添える所
    well = a.profile([(-20.6, -3.4), (-9.6, -3.4), (-10.2, -7.0), (-20.0, -7.0)], 4.4, "Polymer", bevel=0.5)
    fore = a.profile([(7.0, -2.6), (24.6, -1.0), (23.0, -3.6), (17.0, -5.0), (10.6, -5.0), (7.4, -4.2)], 4.2, "Polymer", bevel=0.8)
    for i in range(4):
        fore.cut(a.box((12.2 + i * 2.2, 0, -5.0), (0.7, 6, 0.7), "Polymer"))
    pad = a.profile([(-30.6, 2.0), (-30.6, -5.2), (-32.8, -5.8), (-33.8, -3.6), (-33.2, 1.6)], 4.2, "Polymer", bevel=0.6)
    port = a.box((-15.0, 2.45, 0.6), (6.0, 0.3, 1.7), "Metal", bevel=0.1)

    # --- 銃身と、縦に割れた銃口
    barrel = a.tube((27.0, 0, 0), 12.0, 1.0, "Metal", inner=0.55, sides=18, bevel=0.1)
    brake = a.profile([(29.0, -1.5), (29.0, 1.5), (36.0, 1.5), (37.4, 0.4), (36.6, -1.5)], 2.4, "Metal", bevel=0.35)
    brake.cut(a.tube((35.0, 0, 0), 7.0, 0.6, "Polymer"))
    for x in (31.0, 33.2):
        brake.cut(a.box((x, 0, 0.4), (0.9, 5.0, 1.3), "Polymer"))

    # --- 上の長い取っ手。中に照準
    bridge = a.profile([(-14.0, 3.4), (-10.6, 6.2), (-8.4, 6.2), (-9.4, 3.6)], 2.4, "Polymer", bevel=0.3)
    rail = a.box((1.0, 0, 4.3), (22.0, 2.0, 1.0), "Metal", bevel=0.2)
    sights = [*g.rear_sight(a, -5.0, 4.6, 7.2), *g.front_sight(a, 11.0, 4.6, 7.2)]
    cheek = a.profile([(-28.0, 3.2), (-26.8, 4.6), (-15.6, 4.8), (-14.0, 3.4)], 3.6, "Polymer", bevel=0.5)
    body = [shell, *dots, well, fore, pad, port, barrel, brake, bridge, rail, *sights, cheek, g.grip(a), g.guard(a, 6.2), g.trigger(a), *g.pins(a, [(-23.0, 0.4), (6.0, -0.6)], 5.3)]

    magazine = a.profile([(-18.6, -5.0), (-11.4, -5.0), (-12.2, -17.4), (-19.2, -16.6)], 2.7, "Polymer", bevel=0.5)
    marks = [a.box((-14.0 - i * 0.12, y, -8.6 - i * 2.2), (3.0, 0.25, 0.7), "Light") for i in range(3) for y in (-1.38, 1.38)]
    foot = a.profile([(-19.6, -16.2), (-11.8, -17.0), (-12.0, -18.4), (-19.6, -17.6)], 3.2, "Metal", bevel=0.25)
    handle = [a.box((10.0, 2.2, 3.0), (8.4, 0.5, 0.8), "Steel", bevel=0.1), a.profile([(8.8, 2.4), (8.6, 4.2), (11.0, 4.2), (11.8, 2.4)], 2.0, "Steel", y=3.4, bevel=0.25)]
    return {"Body": body, "Magazine": [magazine, *marks, foot], "Slide": handle}
