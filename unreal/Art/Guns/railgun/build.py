"""レールガンの形。原点は引き金の上の、弾の通る線。X 前、Y 右、Z 上 (cm)。

見分ける形: 左右に並ぶ2本の長い板と、その間で光る溝。板を締める角ばった枠が並び、後ろに大きな蓄電の箱。
"""
import art_guns as g


def build(a):
    # --- 本体: 後ろが重い、低いくさび
    body = a.profile([(-24.0, -3.4), (-25.0, 3.0), (-21.0, 5.0), (6.0, 5.0), (14.0, 3.4), (14.0, -3.8), (10.0, -4.8), (-20.0, -4.4)], 6.0, "Shell", bevel=0.8)
    g.slashes(a, body, 2.0, -2.8, 4, 2.0, 4.0, "Polymer", 3.0)
    # 蓄電の筒: 左右に3本ずつ、横倒しで並ぶ
    cells = []
    for y in (-3.3, 3.3):
        for i in range(3):
            cells += [a.tube((-11.4, y, 2.6 - i * 2.3), 15.0, 1.0, "Metal", sides=14, bevel=0.2), a.tube((-5.4 - i * 0.6, y, 2.6 - i * 2.3), 1.0, 1.08, "Light", sides=14)]
        cells += [a.box((x, y, 0.3), (1.2, 2.6, 7.4), "Polymer", bevel=0.25) for x in (-18.0, -10.6, -3.4)]

    # --- 2本の板。間は空いていて、内側が光る
    rails, inner = [], []
    for side in (-1, 1):
        rails.append(a.profile([(10.0, -2.6), (10.0, 2.6), (58.0, 2.2), (65.0, 0.8), (65.0, -0.8), (58.0, -2.2)], 1.5, "Metal", y=side * 1.9, bevel=0.3))
        inner.append(a.box((36.0, side * 1.1, 0), (50.0, 0.25, 0.7), "Light"))
    # 板を締める枠: 先へ行くほど小さい
    yokes = []
    for i in range(6):
        x, size = 18.0 + i * 7.2, 1.0 - i * 0.06
        yoke = a.box((x, 0, 0), (2.6, 7.4 * size, 7.6 * size), "Shell" if i % 2 == 0 else "Polymer", bevel=0.5)
        yokes.append(yoke.cut(a.box((x, 0, 0), (4, 2.0, 3.4), "Polymer")))
    spine = a.profile([(12.0, 2.6), (12.0, 4.6), (18.0, 4.8), (46.0, 3.2), (46.0, 2.2)], 1.8, "Metal", bevel=0.3)
    cable = [a.pipe([(8.0, y * 2.8, -3.0), (16.0, y * 4.0, -3.8), (26.0, y * 3.8, -3.6), (32.0, y * 2.6, -2.6)], 0.5, "Polymer", 10) for y in (-1, 1)]
    fore = a.profile([(19.0, -3.0), (33.0, -2.6), (31.4, -5.2), (27.0, -6.2), (21.0, -6.2)], 4.6, "Polymer", bevel=0.8)

    # --- 照準と肩当て
    rail = a.box((-2.0, 0, 5.2), (20.0, 2.2, 0.9), "Metal", bevel=0.2)
    sights = [*g.rear_sight(a, -6.0, 5.4, 7.8), *g.front_sight(a, 8.0, 5.4, 7.8)]
    pad = a.profile([(-23.6, 3.2), (-23.6, -8.4), (-27.0, -8.8), (-28.4, -3.6), (-27.4, 2.8)], 5.0, "Polymer", bevel=0.8)
    lock = a.profile([(-20.4, -4.0), (-8.8, -4.0), (-9.4, -5.2), (-19.8, -5.2)], 4.6, "Metal", bevel=0.3)
    parts = [body, *cells, *rails, *inner, *yokes, spine, *cable, fore, rail, *sights, pad, lock, g.grip(a, width=3.2), g.guard(a, 5.6), g.trigger(a, slot="Metal")]

    # --- 電池: 握りの後ろへ下から差す箱
    battery = a.profile([(-19.0, -4.8), (-11.8, -4.8), (-12.4, -11.0), (-13.4, -12.0), (-19.4, -12.0)], 3.8, "Shell", bevel=0.5)
    window = [a.box((-15.6, y, -8.2), (4.0, 0.3, 1.2), "Light", bevel=0.05) for y in (-1.92, 1.92)]
    foot = a.box((-16.2, 0, -12.2), (6.6, 4.2, 1.0), "Polymer", bevel=0.3)
    return {"Body": parts, "Magazine": [battery, *window, foot]}
