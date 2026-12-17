"""ハンドガンの形。原点は引き金の上の、銃身の線。X 前、Y 右、Z 上 (cm)。

見分ける形: 前が斜めに切れ込んだ灰色の遊底、下へ長い角ばったあご、握りの横の光る残弾の窓。
"""
import art_guns as g


def build(a):
    # --- 本体: 遊底の下を前まで伸びる厚いあご
    frame = a.profile([(-7.4, -0.9), (-7.4, -2.2), (-9.2, -2.6), (-8.6, -3.6), (-2.4, -3.8), (3.6, -3.8), (5.6, -4.4), (13.0, -4.4), (14.8, -2.2), (14.2, -0.9)], 3.0, "Polymer", bevel=0.35)
    g.engrave(a, frame, [(5.8, -2.0), (13.2, -2.0), (12.6, -2.6), (6.2, -2.6)], 0.5, "Polymer", 1.5)
    chin = [a.box((7.2 + i * 1.7, 0, -4.4), (0.8, 2.2, 0.5), "Metal", bevel=0.1) for i in range(3)]
    barrel = a.lathe([(0, 2), (0.95, 2), (0.95, 15.2), (0.8, 15.8), (0, 15.8)], "Steel").cut(a.tube((15, 0, 0), 4, 0.5, "Polymer"))
    grip = g.grip(a, width=2.9, short=0.6)
    for y in (-1.5, 1.5):
        grip.cut(a.profile([(-7.2, -5.2), (-5.4, -5.0), (-6.4, -11.4), (-8.4, -11.4)], 0.5, "Polymer", y=y))
    cells = [a.profile([(-6.9 - i * 0.28, -5.7 - i * 1.15), (-5.8 - i * 0.2, -5.6 - i * 1.15), (-6.0 - i * 0.2, -6.4 - i * 1.15), (-7.1 - i * 0.28, -6.5 - i * 1.15)], 0.3, "Light", y=y) for i in range(5) for y in (-1.33, 1.33)]
    guard = a.profile([(-3.4, -6.4), (-2.6, -7.6), (3.4, -7.6), (6.2, -4.2), (5.2, -4.2), (3.0, -6.9), (-2.2, -6.9), (-2.8, -6.0)], 1.2, "Polymer", bevel=0.15)
    body = [frame, *chin, barrel, grip, *cells, guard, g.trigger(a), *g.pins(a, [(-4.4, -2.5), (4.2, -2.6)], 3.2, radius=0.35)]

    # --- 遊底: 前が斜めに切れ、後ろに指をかける溝
    slide = a.profile([(-8.2, -0.8), (-8.8, 1.4), (-7.6, 2.5), (9.0, 2.5), (14.6, 1.0), (14.6, -0.8)], 2.8, "Shell", bevel=0.4)
    slide.cut(a.tube((13, 0, 0), 6, 1.05, "Metal"))
    slide.cut(a.box((2.6, 1.0, 1.8), (4.6, 1.8, 1.8), "Metal", bevel=0.15))
    g.slashes(a, slide, -7.4, -0.3, 4, 1.15, 2.1, "Metal", 1.45, width=0.5, lean=0.8, depth=0.45)
    g.slashes(a, slide, 8.6, -0.2, 3, 1.15, 1.3, "Metal", 1.45, width=0.5, lean=0.5, depth=0.45)
    chamber = a.box((2.6, 0.55, 1.5), (4.4, 1.0, 1.3), "Steel", bevel=0.15)
    ridge = a.profile([(-6.0, 2.3), (-5.4, 2.9), (7.6, 2.9), (9.0, 2.3)], 1.1, "Metal", bevel=0.12)
    sights = [*g.rear_sight(a, -6.6, 2.4, 4.3, "Metal", gap=0.85), *g.front_sight(a, 9.6, 2.2, 4.3, "Metal", ears=False)]

    magazine = a.profile([(-8.9, -12.9), (-5.2, -12.5), (-5.4, -14.6), (-9.8, -15.2)], 3.3, "Metal", bevel=0.3)
    inner = a.profile([(-7.8, -6), (-5.2, -6), (-6.2, -13.2), (-9.2, -13.6)], 1.8, "Metal")
    return {"Body": body, "Slide": [slide, chamber, ridge, *sights], "Magazine": [magazine, inner]}
