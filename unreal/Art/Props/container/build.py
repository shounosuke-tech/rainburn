"""荷物のコンテナ。長さ 500 cm で作り、並べる側が2倍に伸ばす。400 x 500 x 240 cm。原点は底の真ん中、長い面の片方が +X。"""


def build(a):
    parts = [a.box((0, 0, 120), (384, 486, 224), "Shell", bevel=1.0)]
    # 波打つ側面
    for side in (-1, 1):
        for i in range(25):
            parts.append(a.profile([(-4, 14), (-4, 226), (4, 226), (4, 14)], 8, "Shell", bevel=0.8).moved((side * 193, -228 + i * 19, 0)))
        parts += [a.profile([(-4, 14), (-4, 226), (4, 226), (4, 14)], 13, "Shell", bevel=0.8).moved((-168 + i * 24, side * 244, 0), yaw=90) for i in range(15)]
    # 枠と角の金具
    for x in (-192, 192):
        parts += [a.box((x, 0, z), (16, 500, 16), "Frame", bevel=1.5) for z in (8, 232)] + [a.box((x, y, 120), (16, 8, 240), "Frame", bevel=1.0) for y in (-246, 246)]
    parts += [a.box((0, y, z), (384, 8, 16), "Frame", bevel=1.5) for y in (-246, 246) for z in (8, 232)]
    parts.append(a.box((0, 0, 234), (376, 484, 10), "Frame", bevel=0.5))
    # 白い帯と、縁の光
    for side in (-1, 1):
        parts += [a.box((side * 197.6, -130 + i * 9, 170), (0.8, 4, 34), "Mark") for i in range(6)]
        parts += [a.box((side * 197.6, 110, 60), (0.8, 110, 14), "Mark"), a.box((side * 200.5, 0, 226), (1.0, 470, 2.4), "Neon")]
    return {"Body": parts}
