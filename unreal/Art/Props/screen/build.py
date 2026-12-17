"""壁の大きな画面。300 x 160 cm。架空の街の地図と波形を映す。原点は底の真ん中、前が +X。"""
import math


def build(a):
    parts = [a.box((4, 0, 80), (12, 304, 164), "Case", bevel=2.0), a.box((10.4, 0, 80), (1.4, 290, 150), "Panel")]
    parts += [a.box((-6, y, z), (14, 14, 14), "Case", bevel=1.0) for y in (-110, 110) for z in (30, 130)]
    # 街区の地図
    for row in range(5):
        for column in range(6):
            if (row * 7 + column * 5) % 4:
                parts.append(a.box((11.4, -128 + column * 22, 26 + row * 25), (0.5, 17 - (row + column) % 3 * 4, 18 - (row * column) % 3 * 5), "Neon"))
    parts += [a.box((11.8, -62, 80), (0.5, 3, 138), "Warm"), a.ball((12, -62, 92), (1.5, 6, 6), "Warm")]
    # 波形と目盛り
    wave = [(12, 8 + i * 5.4, 104 + math.sin(i * 0.8) * 22 * math.exp(-((i - 11) / 7) ** 2) + math.sin(i * 2.3) * 4) for i in range(24)]
    parts.append(a.pipe(wave, 1.1, "Warm", 6))
    parts += [a.box((11.6, 10 + i * 11, 22 + (8 + (i * 13) % 31) / 2), (0.5, 7, 8 + (i * 13) % 31), "Neon") for i in range(12)]
    parts += [a.box((11.6, 72, 146), (0.5, 130, 2), "Neon"), a.box((11.6, 72, 66), (0.5, 130, 1), "Neon")]
    return {"Body": parts}
