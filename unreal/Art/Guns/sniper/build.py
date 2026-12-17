"""スナイパーライフルの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 溝の入った長い銃身、深緑の平たい胴、大きな照準鏡、抜けの多い骨組みの銃床、たたんだ脚。
"""
import art_guns as g


def build(a):
    # --- 胴: 先へ細くなる1枚の板のような緑の土台
    chassis = a.profile([(-12.0, -1.0), (-12.0, -3.6), (3.4, -3.8), (4.4, -5.2), (14.6, -5.2), (16.4, -4.0), (33.5, -3.6), (37.5, -1.2), (36.5, 0.4), (-10.0, 0.4)], 4.0, "Shell", bevel=0.6)
    for i in range(4):
        x = 19.0 + i * 3.9
        chassis.cut(a.profile([(x, -2.7), (x + 2.2, -2.7), (x + 3.0, -1.2), (x + 0.8, -1.2)], 8, "Polymer", bevel=0.12))
    receiver = a.profile([(-12.4, -0.8), (-12.4, 1.8), (-10.6, 2.8), (14.0, 2.8), (17.0, 1.6), (17.0, -0.8)], 3.6, "Metal", bevel=0.5)
    receiver.cut(a.box((3.2, 1.8, 0.8), (8.2, 1.4, 2.0), "Polymer", bevel=0.2))
    spine = a.profile([(-9.0, 2.6), (-9.0, 3.4), (15.0, 3.4), (34.5, 2.6), (36.0, 1.8), (16.0, 2.2)], 1.8, "Metal", bevel=0.2)

    # --- 銃身: 縦の溝と、穴の開いた長い銃口
    barrel = a.lathe([(0, 15), (1.45, 15), (1.25, 40), (1.1, 62), (0, 62)], "Metal", sides=24)
    for y, z in ((1.35, 0), (-1.35, 0), (0, 1.35), (0, -1.35)):
        barrel.cut(a.box((47.0, y, z), (17.0, 0.55, 0.55), "Polymer"))
    brake = a.profile([(59.6, -1.5), (59.6, 1.5), (66.6, 1.5), (68.4, 0.2), (67.0, -1.5)], 3.6, "Metal", bevel=0.4)
    for x in (61.6, 64.2):
        brake.cut(a.profile([(x, -0.8), (x + 1.1, -0.8), (x + 1.6, 0.8), (x + 0.5, 0.8)], 8, "Polymer"))
    brake.cut(a.tube((66, 0, 0), 12, 0.65, "Polymer"))

    # --- 照準鏡
    glass = 6.8
    scope = a.lathe([(0, -10.0), (2.0, -10.0), (2.2, -9.4), (2.2, -5.4), (1.5, -3.4), (1.5, 8.2), (2.6, 12.0), (2.6, 20.4), (2.35, 21.0), (0, 21.0)], "Metal", at=(0, 0, glass), sides=32)
    scope.cut(a.tube((20.8, 0, glass), 3.0, 2.15, "Polymer", sides=32)).cut(a.tube((-10.0, 0, glass), 2.0, 1.7, "Polymer", sides=32))
    lenses = [a.lathe([(0, 19.7), (1.6, 19.5), (2.15, 19.1), (0, 19.1)], "Light", at=(0, 0, glass), sides=28), a.tube((-9.1, 0, glass), 0.2, 1.7, "Polymer", sides=24)]
    hood = a.profile([(16.0, glass + 2.4), (16.0, glass + 2.9), (23.6, glass + 2.9), (21.0, glass + 1.2), (21.0, glass + 2.4)], 3.4, "Shell", bevel=0.2)
    turrets = [a.tube((2.4, 0, glass + 1.9), 1.8, 1.05, "Shell", axis="z", sides=16, bevel=0.2), a.tube((2.4, 1.9, glass), 1.8, 1.05, "Shell", axis="y", sides=16, bevel=0.2)]
    mounts = [a.profile([(x - 1.5, 3.0), (x - 1.0, glass + 1.0), (x + 1.0, glass + 1.0), (x + 1.5, 3.0)], 2.4, "Metal", bevel=0.25) for x in (-2.0, 7.0)]

    # --- 銃床: 大きく抜いた骨組みと、動くほほ当て
    stock = a.profile([(-11.6, 0.6), (-11.6, -3.4), (-16.0, -3.6), (-29.0, -10.4), (-35.6, -10.4), (-35.6, 0.6)], 3.0, "Shell", bevel=0.5)
    stock.cut(a.profile([(-16.4, -1.2), (-16.8, -2.5), (-29.4, -8.8), (-33.0, -8.8), (-33.0, -1.2)], 8, "Polymer", bevel=0.4))
    cheek = a.profile([(-18.0, 0.2), (-18.8, 2.6), (-31.0, 2.6), (-31.8, 0.2)], 3.8, "Polymer", bevel=0.7)
    posts = [a.tube((x, 0, -0.2), 3.4, 0.5, "Steel", axis="z", sides=12) for x in (-21.5, -28.0)]
    pad = a.profile([(-35.2, 1.2), (-35.2, -11.2), (-37.0, -11.0), (-37.8, -4.6), (-37.2, 0.8)], 3.8, "Polymer", bevel=0.5)

    # --- たたんだ脚
    legs = [a.profile([(34.0, -2.0), (34.6, -3.2), (21.0, -5.4), (19.4, -5.2), (19.6, -4.4)], 0.9, "Metal", y=y, bevel=0.18) for y in (-2.6, 2.6)]
    hub = a.box((33.6, 0, -2.4), (2.4, 6.0, 1.6), "Metal", bevel=0.3)

    body = [chassis, receiver, spine, barrel, brake, scope, *lenses, hood, *turrets, *mounts, stock, cheek, *posts, pad, *legs, hub,
            g.grip(a), g.guard(a, 5.6), g.trigger(a), *g.pins(a, [(-9.8, -2.0), (-1.2, -2.4), (14.4, -3.2)], 4.3)]

    magazine = a.profile([(6.0, -4.4), (13.4, -4.4), (14.4, -10.6), (13.2, -11.4), (7.4, -11.4)], 2.9, "Polymer", bevel=0.45)
    cells = [a.box((9.6 + i * 1.6, y, -7.4 - i * 0.1), (0.8, 0.25, 2.2), "Light", bevel=0.05) for i in range(3) for y in (-1.45, 1.45)]
    # --- 槓桿: 引くと 9 cm 下がる
    bolt = [a.tube((-1.0, 0.6, 0.9), 14.0, 1.0, "Steel", sides=16, bevel=0.15), a.limb((-4.6, 1.2, 0.8), (-5.6, 5.0, -1.2), 0.5, 0.45, "Steel", 12), a.ball((-5.8, 5.6, -1.6), 1.05, "Polymer", 14)]
    return {"Body": body, "Magazine": [magazine, *cells], "Slide": bolt}
