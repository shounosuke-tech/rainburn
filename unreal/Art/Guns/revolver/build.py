"""リボルバーの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 横から見える6発の太い弾倉、角ばった重い銃身、木の握り。
弾倉 (Magazine) はリロードで左へ外れる。
"""
import math

import art_guns as g


def build(a):
    # --- 枠: 弾倉の窓を、前後の板と上下の梁で囲む
    frame = a.profile([(-6.2, -3.2), (-6.0, 1.6), (-4.4, 2.8), (9.4, 2.8), (9.4, -3.2), (7.0, -4.3), (-4.0, -4.3)], 3.0, "Metal", bevel=0.4)
    frame.cut(a.box((3.3, 0, -1.0), (5.8, 6, 4.5), "Polymer", bevel=0.2))
    shield = a.tube((0.0, 0, -1.1), 0.9, 2.3, "Metal", sides=24, bevel=0.2)
    # 撃鉄
    hammer = a.profile([(-5.2, 1.0), (-7.4, 3.2), (-6.8, 3.9), (-4.4, 2.4)], 0.9, "Steel", bevel=0.15)

    # --- 銃身: 上に平たい背、下に重い角の棒。横に冷却の溝
    barrel = a.tube((16.0, 0, 0), 15.0, 1.15, "Metal", inner=0.6, sides=20, bevel=0.15)
    slab = a.profile([(9.0, 1.0), (9.0, 2.7), (22.0, 2.4), (23.2, 1.4), (23.2, 0.7)], 1.9, "Metal", bevel=0.3)
    for i in range(4):
        slab.cut(a.profile([(11.0 + i * 2.6, 1.4), (12.6 + i * 2.6, 1.4), (13.2 + i * 2.6, 2.1), (11.6 + i * 2.6, 2.1)], 5, "Polymer"))
    lug = a.profile([(9.0, -0.6), (9.0, -3.3), (19.4, -2.9), (22.6, -1.4), (22.6, -0.6)], 2.1, "Metal", bevel=0.4)
    g.slashes(a, lug, 11.0, -2.5, 3, 2.0, 1.3, "Polymer", 1.05)
    lamp = [a.box((20.6, y, -1.3), (1.8, 0.25, 0.5), "Light", bevel=0.05) for y in (-1.05, 1.05)]

    # --- 照準
    sights = [*g.rear_sight(a, -4.0, 2.5, 4.4, slot="Metal", gap=0.85), *g.front_sight(a, 21.0, 2.1, 4.4, ears=False)]

    # --- 木の握り: 下が膨らむ
    grip = a.profile([(-2.6, -3.4), (-6.6, -2.4), (-8.0, -5.6), (-11.0, -12.2), (-10.6, -14.4), (-5.8, -14.2), (-5.0, -10.4), (-3.6, -7.0)], 3.3, "Wood", bevel=1.0)
    cap = a.profile([(-11.2, -13.6), (-10.8, -15.0), (-5.6, -14.8), (-5.7, -13.6)], 3.0, "Metal", bevel=0.3)
    medal = [a.tube((-6.6, y, -6.0), 0.3, 0.8, "Steel", axis="y", sides=6, bevel=0.08) for y in (-1.65, 1.65)]
    body = [frame, shield, hammer, barrel, slab, lug, *lamp, *sights, grip, cap, *medal, g.guard(a, 5.2), g.trigger(a), *g.pins(a, [(-3.4, -1.6), (8.2, -2.2)], 3.2)]

    # --- 弾倉: 6つの穴と、外側の溝
    drum = a.tube((3.3, 0, -1.1), 5.2, 2.25, "Steel", sides=36, bevel=0.25)
    brass = []
    for i in range(6):
        turn = math.radians(60 * i + 90)
        y, z = math.cos(turn), math.sin(turn)
        drum.cut(a.tube((4.6, y * 1.3, z * 1.3 - 1.1), 5.0, 0.5, "Polymer", sides=14))
        flute = math.radians(60 * i + 60)
        drum.cut(a.tube((4.8, math.cos(flute) * 2.45, math.sin(flute) * 2.45 - 1.1), 3.4, 0.5, "Metal", sides=12))
        brass.append(a.tube((0.72, y * 1.3, z * 1.3 - 1.1), 0.3, 0.56, "Light", sides=14))
    return {"Body": body, "Magazine": [drum, *brass]}
