"""マークスマンライフルの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 骨のように肉を抜いた長い枠、太い銃身に刻んだ輪、上に載る短く太い照準の筒。
"""
import art_guns as g


def build(a):
    body = a.profile([(-12.0, -3.0), (-12.0, 2.6), (-9.0, 3.4), (18.0, 3.4), (20.0, 2.0), (20.0, -3.0), (17.0, -4.6), (-9.0, -3.8)], 4.4, "Metal", bevel=0.5)
    body.cut(a.box((2.0, 2.4, 0.9), (9.6, 0.9, 1.6), "Polymer", bevel=0.15))
    g.slashes(a, body, 12.4, -2.0, 3, 1.9, 3.0, "Polymer", 2.2)
    well = a.profile([(6.6, -3.4), (17.6, -3.4), (17.2, -6.4), (7.4, -6.4)], 4.6, "Polymer", bevel=0.4)

    # --- 前の枠: 三角に肉を抜いた梁
    beam = a.profile([(19.0, -3.2), (19.0, 2.8), (44.0, 2.2), (46.0, 0.6), (44.0, -2.4)], 4.2, "Tan", bevel=0.5)
    for i in range(4):
        x = 21.4 + i * 5.6
        beam.cut(a.profile([(x, -1.8), (x + 3.6, -1.8), (x + 4.6, 1.2)] if i % 2 else [(x, 1.4), (x + 4.4, 1.2), (x + 1.2, -1.8)], 9, "Polymer", bevel=0.2))
    under = a.profile([(20.0, -2.4), (41.0, -1.8), (38.0, -4.0), (24.0, -4.6)], 3.2, "Polymer", bevel=0.6)

    # --- 太い銃身と輪、長い銃口
    barrel = a.tube((38.0, 0, 0), 40.0, 1.25, "Metal", inner=0.6, sides=20, bevel=0.1)
    rings = [a.tube((47.6 + i * 1.7, 0, 0), 0.8, 1.7, "Metal", inner=1.1, sides=20, bevel=0.12) for i in range(5)]
    muzzle = a.tube((60.6, 0, 0), 7.0, 1.75, "Metal", inner=0.7, sides=8, bevel=0.3)
    for i in range(3):
        muzzle.cut(a.box((58.6 + i * 2.0, 0, 0), (0.8, 5, 1.4), "Polymer"))
    band = a.tube((56.2, 0, 0), 0.7, 1.55, "Light", sides=20)

    # --- 照準: 短く太い筒。のぞくと中が抜けて見える
    tube = a.tube((3.0, 0, 7.4), 9.0, 2.6, "Polymer", inner=2.15, sides=32, bevel=0.2)
    hood = a.tube((8.4, 0, 7.4), 2.4, 2.9, "Metal", inner=2.25, sides=32, bevel=0.2)
    mount = a.profile([(-1.6, 3.2), (-0.6, 5.4), (6.6, 5.4), (7.6, 3.2)], 2.0, "Metal", bevel=0.3)
    dial = a.tube((3.0, 2.9, 7.4), 1.4, 1.0, "Steel", axis="y", sides=12, bevel=0.15)
    post = a.box((7.6, 0, 6.35), (0.4, 0.22, 2.1), "Light")

    # --- 銃床: 親指の抜ける1枚の板
    stock = a.profile([(-11.4, 2.4), (-11.4, -3.2), (-15.0, -3.6), (-30.0, -9.4), (-34.0, -9.4), (-34.0, 1.8), (-30.0, 2.8)], 3.4, "Tan", bevel=0.7)
    stock.cut(a.profile([(-15.6, -0.2), (-16.6, -2.6), (-29.0, -7.2), (-30.6, -6.4), (-30.6, -1.6), (-28.0, -0.2)], 9, "Polymer", bevel=0.4))
    cheek = a.profile([(-29.6, 2.2), (-28.6, 4.2), (-17.6, 4.2), (-15.6, 2.2)], 3.7, "Polymer", bevel=0.6)
    pad = a.profile([(-33.4, 2.2), (-33.4, -9.8), (-35.8, -9.4), (-35.4, 1.8)], 3.8, "Polymer", bevel=0.5)
    legs = [a.pipe([(43.0, y * 1.4, -2.2), (30.0, y * 2.4, -4.2)], 0.45, "Steel", 10) for y in (-1, 1)]

    parts = [body, well, beam, under, barrel, *rings, muzzle, band, tube, hood, mount, dial, post, stock, cheek, pad, *legs, g.grip(a), g.guard(a, 6.2), g.trigger(a), *g.pins(a, [(-8.0, 0.2), (18.2, -1.8)], 4.7)]
    magazine = a.profile([(8.2, -4.6), (16.0, -4.6), (15.6, -13.6), (8.8, -13.6)], 2.9, "Polymer", bevel=0.5)
    window = [a.box((14.2, y, -9.0), (0.8, 0.25, 5.4), "Light") for y in (-1.46, 1.46)]
    foot = a.box((12.2, 0, -13.8), (7.6, 3.4, 1.0), "Metal", bevel=0.25)
    bolt = [a.box((2.0, 2.0, 0.9), (9.2, 0.4, 1.4), "Steel", bevel=0.1), a.profile([(1.0, 0.0), (0.8, 1.2), (3.2, 1.2), (3.8, 0.0)], 2.6, "Steel", y=3.2, bevel=0.25)]
    return {"Body": parts, "Magazine": [magazine, *window, foot], "Slide": bolt}
