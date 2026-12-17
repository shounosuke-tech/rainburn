"""通りを渡る電線と提灯。長さ 560 cm。原点は片側の壁の取り付け。X へ渡る。"""
import math


def hang(y, drop, lift=0.0, steps=14):
    return [(560 * i / steps, y + math.sin(i / steps * math.pi) * lift, -drop * math.sin(i / steps * math.pi)) for i in range(steps + 1)]


def build(a):
    parts = [a.pipe(hang(y, drop, lift), size, "Dark", 6) for y, drop, lift, size in ((-16, 46, 6, 1.4), (-9, 62, -8, 1.0), (4, 38, 4, 1.8), (12, 70, 10, 0.9), (17, 54, -3, 1.2))]
    parts += [a.box((x, 0, 0), (6, 48, 8), "Steel", bevel=0.8) for x in (3, 557)]
    wire = hang(4, 38, 4)
    for n, i in enumerate((3, 5, 7, 9, 11)):
        x, y, z = wire[i]
        slot = "Neon" if n % 2 else "Cool"
        lantern = a.lathe([(0, 13), (7, 12.5), (11, 8), (12.2, 0), (11, -8), (7, -12.5), (0, -13)], slot, at=(x, y, z - 24), axis="z", sides=20)
        ribs = [a.ring((x, y, z - 24 + h), (0, 0, 1), r, 0.45, "Dark", 16) for h, r in ((-8, 11.2), (0, 12.4), (8, 11.2))]
        parts += [lantern, *ribs, a.tube((x, y, z - 10.5), 3, 6, "Dark", axis="z", sides=14), a.tube((x, y, z - 38), 3, 6, "Dark", axis="z", sides=14), a.tube((x, y, z - 4), 12, 0.5, "Dark", axis="z", sides=6)]
    return {"Body": parts}
