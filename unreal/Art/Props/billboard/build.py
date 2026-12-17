"""屋上の大看板。500 x 200 cm で作り、並べる側が2倍にする。雨の中に沈む太陽の、架空の絵。原点は底の真ん中、前が +X。"""
import math


def build(a):
    parts = [a.box((-2, 0, 100), (6, 500, 200), "Case", bevel=1.5), a.box((1.5, 0, 100), (2, 488, 188), "Panel")]
    # 太陽: 下ほどすき間の広い横の帯
    z = 44.0
    while z < 168:
        up = (z - 44) / 124
        high = 4 + up * 12
        half = math.sqrt(max(0.0, 62 ** 2 - (z + high / 2 - 106) ** 2))
        if half > 4:
            parts.append(a.box((3.2, -70, z + high / 2), (1.2, half * 2, high), "Warm" if up < 0.55 else "Neon", bevel=0.4))
        z += high + 7.5 - up * 5
    # 街の影と、斜めの雨
    for i, (wide, high) in enumerate(((34, 30), (26, 52), (40, 22), (22, 66), (36, 40), (28, 26), (40, 56), (24, 34), (34, 20), (30, 44), (38, 28), (26, 60), (40, 36), (30, 24))):
        parts.append(a.box((4.4, -226 + i * 34.6, 8 + high / 2), (1.6, wide, high), "Panel"))
        parts.append(a.box((4.8, -226 + i * 34.6, 8 + high), (1.6, wide, 1.4), "Neon"))
    for i in range(16):
        y, low, long = 18 + (i * 61) % 214, 74 + (i * 37) % 70, 18 + (i * 13) % 26
        parts.append(a.pipe([(3.6, y, low), (3.6, y + long * 0.35, low + long)], 0.9, "Neon" if i % 3 else "Warm", 6))
    parts += [a.box((3.4, 120, 150), (1.2, 200, 2.0), "Neon"), a.box((3.4, 90, 158), (1.2, 140, 5.0), "Warm")]
    parts += [a.box((6, y, 198), (14, 26, 4), "Case", bevel=1.0) for y in (-160, 0, 160)]
    return {"Body": parts}
