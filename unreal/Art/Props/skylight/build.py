"""下の部屋の明かりが漏れる天窓。200 x 400 x 90 cm の当たりに重なる。原点は底の真ん中。"""


def build(a):
    parts = [a.box((0, 0, 26), (198, 398, 52), "Curb", bevel=3.0), a.box((0, 0, 55), (190, 390, 8), "Frame", bevel=1.5)]
    # 低い山形のガラスと、桟
    def roof(low, high, y, width, slot, bevel=0.0):
        return a.profile([(-88, low), (0, high), (88, low)], width, slot, y=y, bevel=bevel)
    parts.append(roof(57, 84, 0, 372, "Neon"))
    for i in range(6):
        y = -186 + i * 74.4
        parts.append(a.profile([(-94, 57), (-94, 63), (0, 90), (94, 63), (94, 57), (0, 84)], 7, "Frame", y=y, bevel=0.8))
    parts += [a.box((0, 0, 87.5), (9, 384, 5), "Frame", bevel=1.0), *(a.box((x, 0, 60), (7, 384, 8), "Frame", bevel=1.0) for x in (-91, 91))]
    for side in (-1, 1):
        parts.append(a.box((0, 0, 0), (4, 378, 3), "Frame", bevel=0.5).moved((side * 46, 0, 73.5), pitch=side * 17))
    parts += [a.box((x, y, 30), (5, 26, 14), "Frame", bevel=1.0) for x in (-99, 99) for y in (-120, 0, 120)]
    return {"Body": parts}
