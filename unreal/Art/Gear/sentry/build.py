"""アンドロイドの砲台。x 前、y 右、z 上 (cm)。

Body は床に置く台で、原点は足元の真ん中。Head は回る頭で、原点は首の軸 (床から 110)。砲口は原点の 62 前。
当たりは 44 x 44 x 125 の箱。台の足はその外へ少し張り出す。
"""
import math


def body(a):
    parts = [
        a.tube((0, 0, 6), 12, 15.0, "Frame", axis="z", sides=28, bevel=1.6), a.tube((0, 0, 13.4), 3.0, 11.0, "Metal", axis="z", sides=28, bevel=0.8), a.ring((0, 0, 9.4), (0, 0, 1), 15.0, 0.9, "Light", 28),
        # 伸び縮みする柱
        a.tube((0, 0, 40), 52, 7.4, "Frame", axis="z", sides=24, bevel=1.0), a.tube((0, 0, 76), 34, 5.2, "Metal", axis="z", sides=24, bevel=0.6),
        *(a.ring((0, 0, z), (0, 0, 1), 7.4, 1.0, "Metal", 24) for z in (22, 44, 64)), a.tube((0, 0, 93), 9, 9.0, "Frame", axis="z", sides=26, bevel=1.4), a.ring((0, 0, 93), (0, 0, 1), 9.0, 0.7, "Light", 26)]
    for i in range(3):
        turn = 60 + i * 120
        leg = [
            a.profile([(10, 3), (34, 0), (38, 0), (38, 4.5), (14, 17), (10, 17)], 7.0, "Shell", bevel=1.1), a.box((36, 0, 2.0), (11, 12, 4.0), "Frame", bevel=1.0),
            a.box((0, 0, 0), (9, 2.4, 1.2), "Light").moved((25, 0, 11.2), pitch=-27.5), a.tube((11.5, 0, 12), 9.4, 3.0, "Metal", axis="y", sides=18, bevel=0.6), a.pipe([(17, 0, 11), (11, 0, 30), (7.0, 0, 40)], 1.6, "Metal", 10)]
        parts += [solid.moved(yaw=turn) for solid in leg]
    # 弾を送る電線
    parts.append(a.pipe([(-6.5, 5, 18), (-11, 8, 30), (-10.5, 7, 60), (-9.5, 6, 82), (-6, 4, 92)], 1.3, "Frame", 10))
    return parts


def head(a):
    shell = a.profile([(-22, -7), (-16, -11), (12, -11), (24, -5), (24, 4), (14, 13), (-14, 14), (-22, 7)], 21, "Shell", bevel=2.4)
    shell.cut(a.box((4, 0, 15), (18, 9, 6), "Frame", bevel=0.8))
    parts = [shell, a.tube((0, 0, -12.5), 5, 8.0, "Frame", axis="z", sides=26, bevel=0.8)]
    # 目: アンドロイドと同じ一本線
    parts += [a.box((23.2, 0, 5.2), (4.0, 17, 4.6), "Frame", bevel=0.8), a.box((25.0, 0, 5.2), (1.0, 13.5, 1.5), "Light")]
    # 2本の銃身。砲口は x = 62
    for y in (-5.6, 5.6):
        parts += [
            a.tube((37, y, -2.6), 46, 2.1, "Metal", inner=1.2, sides=20, bevel=0.3), a.tube((30, y, -2.6), 16, 3.6, "Frame", sides=20, bevel=0.7), a.tube((57.5, y, -2.6), 9, 3.1, "Frame", inner=1.4, sides=20, bevel=0.6),
            *(a.ring((43 + i * 3.4, y, -2.6), (1, 0, 0), 2.2, 0.55, "Light" if i == 1 else "Frame", 18) for i in range(3))]
    parts.append(a.box((44, 0, -2.6), (4, 10, 3.2), "Frame", bevel=0.6))
    for side in (-1, 1):
        parts += [
            a.profile([(-17, -6), (10, -6), (15, 0), (8, 9), (-15, 9)], 4.6, "Frame", y=side * 12.2, bevel=1.1), a.box((-3, side * 14.8, 1.6), (15, 0.8, 1.5), "Light"),
            a.tube((-8, side * 14.2, 1.6), 1.8, 3.4, "Metal", axis="y", sides=20, bevel=0.5), a.tube((-16, side * 6.5, 13), 12, 2.6, "Metal", sides=18, bevel=0.6)]
    # 後ろの放熱板と、探す頭
    parts += [a.box((-22.6, 0, -2 + i * 3.4), (4.0, 14, 1.3), "Metal", bevel=0.3) for i in range(4)]
    parts += [a.tube((-5, 0, 16.4), 5.0, 4.0, "Frame", axis="z", sides=22, bevel=0.7), a.ring((-5, 0, 17.4), (0, 0, 1), 4.0, 0.55, "Light", 22), a.tube((-13, 7.0, 22), 18, 0.5, "Metal", axis="z", sides=10), a.ball((-13, 7.0, 31.4), 1.0, "Light", 12)]
    return parts


def build(a):
    return {"Body": body(a), "Head": head(a)}
