"""天井の下を通る四角い風の管。長さ 600 cm で、続けて並べられる。原点は天井、長い向きが X。"""


def build(a):
    parts = [a.box((0, 0, -62), (600, 78, 62), "Shell", bevel=1.5)]
    parts += [a.box((x, 0, -62), (7, 88, 72), "Shell", bevel=1.0) for x in (-296.5, -150, 0, 150, 296.5)]
    for x in (-225, 75):
        parts += [a.box((x, 0, -27), (5, 96, 4), "Dark", bevel=0.6), *(a.tube((x, y, -14), 28, 1.2, "Dark", axis="z", sides=8) for y in (-45, 45))]
    # 下の吹き出し口と、斜めの補強
    parts += [a.box((-75, 0, -94), (90, 56, 4), "Dark", bevel=0.8), *(a.box((-112 + i * 12, 0, -96), (3, 50, 3), "Shell", bevel=0.4) for i in range(7))]
    for side in (-1, 1):
        parts += [a.box((0, 0, 0), (128, 1.6, 2.4), "Shell", bevel=0.4).moved((x, side * 39.5, -62), pitch=24 * sign) for x in (-223, -75, 75, 223) for sign in (-1, 1)]
    return {"Body": parts}
