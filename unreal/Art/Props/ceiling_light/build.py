"""天井からつる工場の明かり。原点は天井、長い向きが Y。"""


def build(a):
    parts = [a.tube((0, y, -35), 70, 1.2, "Steel", axis="z", sides=8) for y in (-80, 80)]
    parts += [a.box((0, y, -3), (14, 14, 6), "Dark", bevel=1.0) for y in (-80, 80)]
    shade = a.profile([(-26, -88), (-12, -72), (12, -72), (26, -88), (23, -88), (11, -75), (-11, -75), (-23, -88)], 240, "Dark", bevel=0.4)
    parts += [shade, a.box((0, 0, -73), (14, 244, 8), "Dark", bevel=1.2)]
    parts += [a.tube((x, 0, -81), 226, 2.6, "Neon", axis="y", sides=14) for x in (-7, 7)]
    parts += [a.box((0, y, -80), (24, 5, 12), "Dark", bevel=0.8) for y in (-117, 117)]
    return {"Body": parts}
