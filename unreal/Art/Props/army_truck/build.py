"""幌付きの軍用トラック。長さ 600 (Y)、幅 240、高さ 270 cm。前が +Y。並べる側は、薄い向き (X) を前として扱う。原点は底の真ん中。架空の車で、国や部隊の印はない。"""


def wheel(a, x, y, side):
    tire = a.tube((x, y, 48), 34, 48, "Frame", axis="y", sides=24, bevel=4)
    lugs = [a.box((0, 0, 47), (13, 35, 5), "Frame").moved((x, y, 48), pitch=i * 30) for i in range(12)]
    hub = [a.tube((x, y + side * 14, 48), 10, 26, "Shell", axis="y", sides=20, bevel=1.5), a.tube((x, y + side * 19, 48), 6, 10, "Shell", axis="y", sides=8, bevel=1.0)]
    return [tire, *lugs, *hub]


def build(a):
    parts = [a.box((-10, y, 74), (560, 14, 20), "Frame", bevel=1.5) for y in (-42, 42)]
    parts += [a.tube((x, 0, 48), 190, 7, "Frame", axis="y", sides=12) for x in (205, -110, -215)]
    for x in (205, -110, -215):
        for side in (-1, 1):
            parts += wheel(a, x, side * 100, side)
    # --- 鼻の短い運転席
    parts.append(a.profile([(118, 84), (118, 214), (128, 224), (206, 224), (232, 158), (284, 146), (290, 138), (290, 84), (262, 84), (252, 108), (158, 108), (148, 84)], 216, "Shell", bevel=5))
    parts.append(a.profile([(209, 214), (229, 164), (232, 166), (212, 216)], 176, "Glass", bevel=0.6))
    parts += [a.box((0, 0, 0), (4, 5, 60), "Frame", bevel=0.8).moved((222, 0, 190), pitch=22)]
    for y in (-109, 109):
        parts += [a.profile([(134, 164), (134, 208), (198, 208), (214, 164)], 2, "Glass", y=y), a.box((160, y * 1.005, 136), (44, 2, 40), "Shell", bevel=0.8), a.box((140, y * 1.015, 150), (14, 3, 4), "Frame", bevel=0.8),
                  a.box((216, y * 1.07, 196), (5, 12, 26), "Frame", bevel=1.0), a.box((160, y * 0.98, 88), (50, 14, 5), "Frame", bevel=0.8)]
    # 前の格子、明かり、太い緩衝の棒
    parts += [a.box((291, 0, 98 + i * 8), (3, 96, 4), "Frame", bevel=0.6) for i in range(5)]
    parts += [a.box((294, 0, 70), (12, 232, 22), "Frame", bevel=2.5)]
    for y in (-78, 78):
        parts += [a.tube((291, y, 116), 6, 15, "Frame", axis="x", sides=24, bevel=1.0), a.tube((293, y, 116), 4, 11, "Glass", axis="x", sides=24)]
    # --- 荷台と、骨に張った幌
    parts += [a.box((-94, 0, 94), (404, 232, 12), "Frame", bevel=1.5), a.box((106, 0, 130), (6, 232, 62), "Shell", bevel=1.5), a.box((-294, 0, 124), (6, 232, 52), "Shell", bevel=1.5)]
    for y in (-114, 114):
        parts.append(a.box((-94, y, 124), (400, 6, 52), "Shell", bevel=1.5))
        parts += [a.box((-270 + i * 50, y * 1.03, 124), (7, 5, 54), "Frame", bevel=1.0) for i in range(8)]
    for i in range(7):
        x, tall = -276 + i * 61, 2.0 if i % 2 else 0.0
        width = 61 if i < 6 else 20
        half = [(-112, 148), (-112, 226), (-96, 252), (-60, 266 - tall), (60, 266 - tall), (96, 252), (112, 226), (112, 148)]
        parts.append(a.profile(half, width, "Canvas", bevel=2.0).moved((x + width / 2 - 14, 0, 0), yaw=90))
        parts.append(a.pipe([(x - 14, y, z + 1.5) for y, z in half], 2.4, "Canvas", 6))
    return {"Body": [part.moved((0, 0, 0), yaw=90) for part in parts]}
