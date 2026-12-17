"""閉まった店のシャッター。幅 250、高さ 270 cm。原点は壁の下の真ん中。"""


def build(a):
    parts = [a.box((4, side * 122, 130), (12, 10, 262), "Frame", bevel=1.0) for side in (-1, 1)]
    parts += [a.box((11, 0, 250), (26, 254, 30), "Frame", bevel=1.6), a.box((3, 0, 4), (9, 236, 8), "Frame", bevel=0.8)]
    # 波板。下の数枚に色を塗った落書きのような帯
    for i in range(24):
        z = 13 + i * 9.5
        parts.append(a.tube((1, 0, z), 234, 5.0, "Paint" if 8 <= i <= 10 else "Slat", axis="y", sides=10))
    parts += [a.box((8, 0, 24), (4, 26, 5), "Frame", bevel=0.8), a.box((24.4, 0, 238), (1.4, 220, 2.4), "Neon")]
    parts += [a.box((25, y, 252), (3, 34, 16), "Slat", bevel=0.8) for y in (-70, 0, 70)]
    return {"Body": parts}
