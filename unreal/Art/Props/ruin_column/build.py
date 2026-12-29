"""遺跡の柱。100 cm 角、高さ 360 cm。八角の積み石で、帯に独自の渦の彫り。原点は底の真ん中。"""
import math


def build(a):
    parts = [a.box((0, 0, 14), (100, 100, 28), "Stone", bevel=3), a.box((0, 0, 35), (88, 88, 16), "Dark", bevel=3),
             a.box((0, 0, 346), (100, 100, 28), "Stone", bevel=3), a.box((0, 0, 325), (90, 90, 16), "Dark", bevel=3)]
    # 積み石: 1段ごとに少し回し、角の欠けを入れる
    for i, high in enumerate((62, 54, 66, 50, 48)):
        z = 42 + sum((62, 54, 66, 50, 48)[:i]) + high / 2
        block = a.tube((0, 0, 0), high - 1.6, 39 - i * 0.7, "Stone", axis="z", sides=8, bevel=2.2)
        turn = 0.7 + i * 1.9
        block.cut(a.box((math.cos(turn) * 42, math.sin(turn) * 42, high * (0.4 if i % 2 else -0.4)), (17, 21, 15), "Dark"))
        parts.append(block.moved((0, 0, z), yaw=22.5 + (i % 2) * 2.5))
    # 胸の高さの帯と、4面の渦
    parts.append(a.tube((0, 0, 158), 26, 41.5, "Dark", axis="z", sides=8, bevel=1.5).moved((0, 0, 0), yaw=22.5))
    for i in range(4):
        spiral = []
        for k in range(17):
            t = k / 16 * 9.0
            spiral.append((41.0, math.cos(t) * (1.5 + t * 0.95), 158 + math.sin(t) * (1.5 + t * 0.95)))
        parts.append(a.pipe(spiral, 1.3, "Gold", 6).moved((0, 0, 0), yaw=90 * i))
    return {"Body": parts}
