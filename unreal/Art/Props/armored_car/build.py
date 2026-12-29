"""角ばった装甲車。長さ 500 (Y)、幅 240、高さ 230 cm。前が +Y。並べる側は、薄い向き (X) を前として扱う。原点は底の真ん中。架空の車で、国や部隊の印はない。"""


def build(a):
    hull = a.profile([(-246, 90), (-236, 178), (120, 178), (176, 146), (246, 122), (250, 96), (206, 62), (-216, 62)], 176, "Shell", bevel=5)
    parts = [hull]
    for side in (-1, 1):
        # 車輪の上の張り出しと、道具の箱
        parts.append(a.profile([(-244, 104), (-240, 132), (214, 132), (234, 104)], 40, "Shell", y=side * 100, bevel=3))
        parts += [a.box((x, side * 104, 148), (76, 28, 30), "Frame" if i % 2 else "Shell", bevel=2.5) for i, x in enumerate((-190, -96, 6))]
        for x in (-172, -4, 164):
            parts.append(a.tube((x, side * 100, 52), 38, 52, "Frame", axis="y", sides=32, bevel=5))
            parts += [a.box((0, 0, 51), (10, 39, 5), "Frame", bevel=0.8).moved((x, side * 100, 52), pitch=i * 30) for i in range(12)]
            parts += [a.tube((x, side * 117, 52), 8, 28, "Shell", axis="y", sides=20, bevel=2.0), a.tube((x, side * 119, 52), 6, 10, "Shell", axis="y", sides=6, bevel=1.0)]
        parts += [a.box((218, side * 62, 126), (14, 26, 14), "Frame", bevel=1.5).moved((0, 0, 0)), a.box((226, side * 62, 126), (3, 20, 8), "Neon", bevel=0.4)]
        parts += [a.box((150, side * 40, 163), (22, 34, 9), "Glass", bevel=1.5).moved((0, 0, 0))]
        parts.append(a.pipe([(-238, side * 60, 150), (-248, side * 60, 150), (-248, side * 60, 120), (-240, side * 60, 120)], 2.2, "Frame", 8))
    # 上の丸い台と、低い砲塔 (銃は外してある)
    parts += [a.tube((-40, 0, 181), 10, 74, "Frame", axis="z", sides=32, bevel=2.0),
              a.profile([(-118, 184), (-106, 222), (10, 222), (44, 200), (44, 184)], 112, "Shell", bevel=6),
              a.tube((-66, 24, 224), 8, 24, "Frame", axis="z", sides=20, bevel=2.0), a.box((26, 0, 206), (40, 30, 18), "Frame", bevel=2.5), a.tube((36, 0, 206), 24, 7, "Frame", axis="x", sides=16, bevel=1.0)]
    parts += [a.box((-120 + i * 14, 0, 180), (7, 70, 4), "Frame", bevel=0.8).moved((-80, 0, 0)) for i in range(4)]
    parts += [a.box((-242, 0, 124), (6, 84, 74), "Frame", bevel=2.0), a.box((240, 0, 92), (16, 120, 16), "Frame", bevel=2.5)]
    return {"Body": [part.moved((0, 0, 0), yaw=90) for part in parts]}
