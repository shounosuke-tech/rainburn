"""鉄の棚と、箱や缶。奥行き 60、幅 200、高さ 220 cm。両側から見える。原点は底の真ん中。"""


def build(a):
    parts = [a.box((x, y, 110), (5, 5, 220), "Frame", bevel=0.6) for x in (-27.5, 27.5) for y in (-97.5, 97.5)]
    parts += [a.box((0, y, 110), (3, 3, 216), "Frame", bevel=0.4) for y in (-97.5, 97.5)]
    for z in (14, 66, 118, 170, 217):
        parts += [a.box((0, 0, z), (58, 198, 4), "Frame", bevel=0.6), *[a.box((x, 0, z), (2, 198, 8), "Frame", bevel=0.4) for x in (-29, 29)]]
    goods = [(0, -62, 48, 60, 34, "Box"), (0, 6, 44, 54, 28, "Shell"), (0, 66, 46, 46, 38, "Box"), (1, -70, 42, 40, 40, "Shell"), (1, -16, 50, 52, 30, "Box"), (1, 58, 46, 66, 36, "Box"),
             (2, -56, 48, 74, 32, "Box"), (2, 22, 40, 44, 40, "Shell"), (2, 72, 42, 38, 26, "Box"), (3, -40, 46, 90, 28, "Shell"), (3, 52, 48, 60, 36, "Box")]
    for level, y, deep, wide, high, slot in goods:
        z = 16 + level * 52
        parts += [a.box((0, y, z + high / 2), (deep, wide, high), slot, bevel=1.2), a.box((0, y, z + high * 0.62), (deep + 0.8, wide * 0.5, high * 0.22), "Mark")]
    return {"Body": parts}
