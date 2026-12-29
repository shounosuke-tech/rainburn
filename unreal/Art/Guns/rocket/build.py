"""ロケットランチャーの形。原点は引き金の上の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 肩に担ぐ八角の太い筒と、前に突き出た弾頭、後ろで開いた噴き出し口、筒の上の照準の枠。
弾頭 (Magazine) は撃つとなくなり、前から差し込む。
"""
import unreal

import art_guns as g

# 筒の軸の高さ
AXIS = 0.4


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    # --- 筒: 八角の本体と、前後の太い輪
    tube = a.tube((9, 0, AXIS), 66, 3.9, "Shell", inner=3.1, sides=8, bevel=0.35)
    front = a.tube((40.5, 0, AXIS), 6.0, 4.6, "Metal", inner=3.2, sides=8, bevel=0.4)
    collar = a.tube((14.5, 0, AXIS), 3.0, 4.4, "Metal", inner=3.2, sides=8, bevel=0.35)
    rear = a.tube((-16.5, 0, AXIS), 3.0, 4.4, "Metal", inner=3.2, sides=8, bevel=0.35)
    # 後ろの噴き出し口: 外へ開いたらっぱ
    horn = turned(a, [(0, -24), (3.3, -25), (4.9, -32), (5.4, -32), (5.5, -31), (4.2, -25), (4.0, -22), (0, -22)], "Metal", at=(0, 0, AXIS), sides=24)
    bands = [a.tube((20.0 + i * 2.2, 0, AXIS), 0.9, 4.2, "Warhead", inner=3.3, sides=8, bevel=0.1) for i in range(3)]

    # --- 下の箱: 引き金の機構。左右に斜めの溝
    box = a.profile([(-13.0, -2.2), (13.0, -2.2), (11.4, -5.6), (3.8, -5.6), (2.2, -4.2), (-10.4, -4.2)], 4.6, "Metal", bevel=0.5)
    g.slashes(a, box, 4.6, -5.2, 3, 1.9, 2.2, "Polymer", 2.4)
    lamp = [a.box((-9.4, y, -3.0), (2.6, 0.4, 0.8), "Light", bevel=0.05) for y in (-2.35, 2.35)]

    # --- 前の握り
    fore = a.profile([(23.4, -2.6), (30.0, -2.6), (29.4, -5.0), (30.2, -12.6), (28.6, -13.8), (25.4, -13.4), (24.6, -6.0)], 3.4, "Polymer", bevel=0.8)
    for i in range(4):
        fore.cut(a.box((27.6, 0, -6.4 - i * 1.7), (9.0, 5.0, 0.4), "Polymer"))
    clamp = a.box((26.6, 0, -3.0), (9.0, 4.4, 2.2), "Metal", bevel=0.4)

    # --- 肩当て
    pad = a.profile([(-10.6, -2.4), (-11.8, -5.6), (-20.0, -6.4), (-21.0, -2.4)], 5.2, "Polymer", bevel=0.9)

    # --- 筒の上の照準: 台と、手前の枠、先の光る柱
    rail = a.box((8.0, 0, AXIS + 4.2), (30, 2.2, 1.6), "Metal", bevel=0.3)
    sights = [*g.rear_sight(a, -4.0, AXIS + 4.8, 8.6), *g.front_sight(a, 21.0, AXIS + 4.8, 8.6)]
    strap = a.pipe([(-16.5, -4.0, AXIS), (-13, -6.0, -3.4), (-4, -6.4, -6.2), (8, -5.6, -4.6), (14.5, -4.1, AXIS)], 0.45, "Polymer", 10)

    body = [tube, front, collar, rear, horn, *bands, box, *lamp, fore, clamp, pad, rail, *sights, strap,
            g.grip(a, width=3.3), g.guard(a, 5.0), g.trigger(a, slot="Metal"), *g.pins(a, [(-6.4, -3.0), (8.6, -3.2)], 4.9, slot="Metal", radius=0.5)]

    # --- 弾頭: 太い胴から丸い先へ。筒の中に細い尾が入る
    head = turned(a, [(0, 38), (2.9, 38), (2.9, 44.4), (4.8, 46.6), (4.8, 52.0), (3.8, 56.4), (2.0, 59.8), (1.1, 60.6), (0, 60.6)], "Warhead", at=(0, 0, AXIS), sides=24)
    tip = turned(a, [(0, 60.0), (1.1, 60.0), (0.9, 62.4), (0, 62.8)], "Metal", at=(0, 0, AXIS), sides=16)
    ring = a.tube((50.2, 0, AXIS), 1.2, 4.95, "Light", sides=24, bevel=0.1)
    tail = a.tube((29, 0, AXIS), 20, 2.0, "Metal", sides=14, bevel=0.2)
    return {"Body": body, "Magazine": [head, tip, ring, tail]}
