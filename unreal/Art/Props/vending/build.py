"""壁に埋め込まれた飲み物の自動販売機。出っ張りは 14 cm だけで、通る人とぶつからない。原点は壁の下の真ん中。"""


def build(a):
    shell = a.box((-20, 0, 98), (68, 104, 192), "Shell", bevel=2.4).cut(a.box((8, -8, 132), (24, 74, 96), "Dark", bevel=1.0)).cut(a.box((12, -8, 36), (14, 60, 20), "Dark", bevel=1.0))
    parts = [shell, a.box((-4, -8, 132), (2, 74, 96), "Neon"), a.box((4, -8, 36), (2, 58, 18), "Dark", bevel=0.4).moved(pitch=-8)]
    for shelf in range(3):
        z = 88 + shelf * 31
        parts += [a.box((4, -8, z), (12, 74, 2), "Dark"), a.box((10.5, -8, z - 1), (1, 74, 3.4), "Neon")]
        parts += [a.tube((4, -38 + i * 10, z + 9.5), 15 + (i + shelf) % 2 * 4, 3.4, "Cans" if (i + shelf) % 3 else "Shell", axis="z", sides=14, bevel=0.6) for i in range(7)]
    parts += [a.box((14.4, 40, 118), (2, 14, 30), "Dark", bevel=0.6), a.box((15.6, 40, 126), (0.8, 10, 6), "Neon"), a.box((15.6, 40, 108), (1.2, 8, 1.4), "Cans")]
    parts += [a.box((14.6, 0, 184), (1.4, 92, 9), "Neon"), a.box((-8, 0, 3), (40, 108, 6), "Dark", bevel=0.8)]
    return {"Body": parts}
