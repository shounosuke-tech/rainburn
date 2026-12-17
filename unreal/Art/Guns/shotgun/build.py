"""ショットガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 上下に2本並ぶ太い筒、大きな木の前床、くの字に下がる木の銃床、横に差した赤い弾。
"""
import art_guns as g


def build(a):
    # --- 本体: 角の落ちた鉄の塊
    receiver = a.profile([(-10.5, -2.6), (-11.2, 0.6), (-8.6, 2.8), (13.6, 2.8), (14.6, 2.0), (14.6, -4.6), (4.6, -4.6), (2.4, -3.8), (-8.6, -3.8)], 4.8, "Metal", bevel=0.6)
    receiver.cut(a.box((5.0, 2.5, 0.4), (9.0, 1.0, 2.2), "Polymer", bevel=0.2))
    g.slashes(a, receiver, -8.8, -1.6, 3, 1.9, 2.8, "Polymer", 2.5)
    port = a.box((5.0, 2.0, 0.4), (8.6, 0.4, 1.8), "Steel", bevel=0.1)
    lift = a.profile([(5.2, -4.4), (13.4, -4.4), (12.6, -5.0), (6.0, -5.0)], 2.8, "Steel", bevel=0.12)

    # --- 上が銃身、下が弾を入れる筒。前で厚い板が束ねる
    barrel = a.lathe([(0, 13), (1.75, 13), (1.75, 47.5), (0, 47.5)], "Metal", sides=28)
    tube = a.lathe([(0, 13), (1.55, 13), (1.55, 41.5), (1.2, 42.4), (0, 42.4)], "Metal", at=(0, 0, -3.5), sides=28)
    clamp = a.profile([(38.4, 2.2), (41.4, 2.2), (42.2, -0.6), (41.6, -5.4), (38.8, -5.4)], 4.3, "Metal", bevel=0.5)
    # 角ばった銃口: 上へ抜ける溝を3本
    choke = a.profile([(45.0, -2.3), (45.0, 2.3), (52.6, 2.3), (54.0, 1.0), (53.2, -2.3)], 4.4, "Metal", bevel=0.55)
    for i in range(3):
        choke.cut(a.box((47.2 + i * 1.9, 0, 2.0), (0.8, 3.0, 2.2), "Polymer", bevel=0.1))
    choke.cut(a.tube((50, 0, 0), 12, 1.3, "Polymer"))
    rib = a.profile([(14, 2.6), (14, 3.2), (42.6, 2.6), (42.6, 2.0), (14, 1.6)], 1.2, "Metal", bevel=0.12)

    # --- 銃床: 握りから続く、くの字の木
    stock = a.profile([(-9.6, 1.8), (-9.8, -3.2), (-15.0, -4.8), (-32.4, -10.6), (-33.8, -0.8), (-32.8, 0.6), (-21.0, 0.6), (-14.0, 2.2)], 4.0, "Wood", bevel=1.0)
    stock.cut(a.profile([(-17.0, -2.4), (-27.6, -5.6), (-28.0, -2.6), (-19.0, -1.4)], 9, "Wood", bevel=0.5))
    pad = a.profile([(-32.2, 0.9), (-32.2, -11.0), (-34.2, -11.2), (-35.6, -5.2), (-35.0, 0.6)], 4.3, "Polymer", bevel=0.6)
    strap = a.profile([(-12.6, 2.6), (-8.4, 3.0), (-8.4, -3.4), (-12.0, -3.4)], 4.5, "Metal", bevel=0.4)

    # --- 左の横に差した予備の弾
    rack = a.profile([(-8.4, -2.0), (-8.4, 1.8), (3.2, 1.8), (3.2, -2.0)], 0.5, "Polymer", y=-2.6, bevel=0.12)
    shells = []
    for i in range(5):
        x = -7.2 + i * 2.3
        shells += [a.tube((x, -3.7, -0.5), 4.4, 0.9, "Shell", axis="z", sides=14, bevel=0.15), a.tube((x, -3.7, -3.0), 1.2, 0.98, "Steel", axis="z", sides=14, bevel=0.1)]

    body = [receiver, port, lift, barrel, tube, clamp, choke, rib, stock, pad, strap, rack, *shells, g.grip(a, "Wood", short=1.2), g.guard(a, 6.4), g.trigger(a),
            *g.pins(a, [(-6.6, -2.8), (11.6, -3.2)], 5.1), *g.rear_sight(a, -5.4, 2.8, 5.4, "Metal"), *g.front_sight(a, 40.0, 2.0, 5.4, light="Shell", ears=False)]

    # --- 前床: 撃つたびに引く木
    pump = a.profile([(20.2, -1.6), (19.4, -5.2), (21.0, -6.6), (33.6, -6.2), (35.2, -4.6), (34.6, -1.6)], 5.0, "Wood", bevel=1.0)
    pump.cut(a.tube((27, 0, -3.5), 30, 1.6, "Polymer"))
    pump.cut(a.tube((27, 0, 0), 30, 1.85, "Polymer"))
    for i in range(6):
        g.engrave(a, pump, [(22.0 + i * 2.0, -2.4), (22.7 + i * 2.0, -2.4), (22.2 + i * 2.0, -5.6), (21.5 + i * 2.0, -5.6)], 0.7, "Wood", 2.55)
    bars = [a.box((17.4, y, -2.0), (8.0, 0.4, 0.8), "Steel", bevel=0.08) for y in (-1.9, 1.9)]
    return {"Body": body, "Slide": [pump, *bars]}
