"""縦の看板: 傘と雨粒。文字の代わりに独自の図柄を使う。色は置く側が決める。"""
import math


def case(a):
    """箱と、建物へ留める腕。幅 60、高さ 220、原点は底の真ん中、前が +X。"""
    parts = [a.box((3, 0, 110), (9, 58, 216), "Case", bevel=1.4), a.box((8, 0, 110), (2, 50, 206), "Panel", bevel=0.4)]
    parts += [a.box((-6, y, z), (14, 5, 8), "Case", bevel=0.8) for y in (-18, 18) for z in (25, 195)]
    parts += [a.tube((8.5, y, z), 1.6, 1.2, "Case", axis="x", sides=10) for y in (-26, 26) for z in (8, 110, 212)]
    edge = [(10.5, -25, 12), (10.5, -25, 208), (10.5, 25, 208), (10.5, 25, 12), (10.5, -25, 12)]
    parts += [a.pipe([p, q], 1.0, "Neon", 8) for p, q in zip(edge, edge[1:])]
    return parts


def line(a, points, thick=1.3):
    """ネオン管。点は (右, 上)。"""
    return [a.limb((12, *p), (12, *q), thick, thick, "Neon", 8) for p, q in zip(points, points[1:])]


def arc(center, radius, start, stop, steps=14):
    return [(center[0] + math.cos(math.radians(start + (stop - start) * i / steps)) * radius, center[1] + math.sin(math.radians(start + (stop - start) * i / steps)) * radius) for i in range(steps + 1)]


def build(a):
    parts = case(a)
    parts += line(a, arc((0, 150), 18, 0, 180) + [(18, 150)]) + line(a, [(-18, 150), (-12, 146), (-6, 150), (0, 146), (6, 150), (12, 146), (18, 150)], 0.9)
    parts += line(a, [(0, 168), (0, 120)]) + line(a, arc((5, 120), 5, 180, 360), 1.3)
    for y, z in ((-14, 92), (0, 84), (14, 92), (-7, 68), (7, 68), (0, 50), (-14, 44), (14, 44)):
        parts += line(a, [(y, z + 6), (y - 2, z - 4)], 1.5)
    parts += line(a, arc((0, 26), 12, 200, 340), 0.9) + line(a, arc((0, 26), 7, 200, 340), 0.9)
    return {"Body": parts}
