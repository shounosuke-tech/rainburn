"""銃の素材で使い回す部品。銃の build.py から import art_guns で使う。
X 前、Y 右、Z 上 (cm)。原点は引き金の上の、銃身の線。
ここを変えると全部の銃に響く。1つだけの形は、その build.py に書く。
"""


def shift(points, x=0.0, z=0.0):
    return [(p[0] + x, p[1] + z) for p in points]


def sides(a, points, width, slot, at, bevel=0.0):
    """左右の面に、同じ形を1枚ずつ。at は中心からの距離。"""
    return [a.profile(points, width, slot, y=y, bevel=bevel) for y in (-at, at)]


def engrave(a, solid, points, depth, slot, at):
    """左右の面に、同じ形の溝を彫る。"""
    for y in (-at, at):
        solid.cut(a.profile(points, depth, slot, y=y))
    return solid


def slashes(a, solid, x, z, count, step, height, slot, at, width=0.8, lean=1.4, depth=0.6):
    """斜めの溝の並び。この世界の銃に共通の印。"""
    for i in range(count):
        left = x + i * step
        engrave(a, solid, [(left, z), (left + width, z), (left + width + lean, z + height), (left + lean, z + height)], depth, slot, at)
    return solid


def grip(a, slot="Polymer", x=0.0, z=0.0, width=3.1, short=0.0):
    """右手の握り。上の端が z = -3.4、x = -8.6 から -2.6。short は下を縮める長さ。"""
    low = short
    solid = a.profile(shift([(-2.6, -3.0), (-8.6, -3.0), (-8.2, -6.2), (-10.8 + low * 0.3, -13.2 + low), (-9.4 + low * 0.3, -14.6 + low), (-5.6, -13.8 + low), (-4.6, -9.6), (-3.4, -6.8)], x, z), width, slot, bevel=0.85)
    for i in range(4 if short < 2 else 3):
        engrave(a, solid, shift([(-8.9 - i * 0.55, -7.4 - i * 1.5), (-5.2 - i * 0.3, -6.8 - i * 1.5), (-5.2 - i * 0.3, -7.3 - i * 1.5), (-8.9 - i * 0.55, -7.9 - i * 1.5)], x, z), 0.35, slot, width / 2 + 0.05)
    return solid


def trigger(a, slot="Steel", x=0.0, z=0.0):
    return a.profile(shift([(0.4, -3.0), (1.8, -3.0), (1.3, -5.2), (1.9, -6.6), (1.2, -6.8), (0.3, -5.2)], x, z), 0.7, slot, bevel=0.12)


def guard(a, end, slot="Metal", z=0.0, low=-8.0):
    """角ばった用心金。end は前の端の x。"""
    return a.profile(shift([(-3.6, -6.4), (-2.6, low), (end - 2.0, low), (end + 0.9, -3.2), (end, -3.2), (end - 2.5, low + 0.7), (-2.2, low + 0.7), (-3.0, -6.0)], 0, z), 1.3, slot, bevel=0.15)


def pins(a, points, width, slot="Steel", radius=0.45):
    return [a.tube((x, 0, z), width, radius, slot, axis="y", sides=6, bevel=0.1) for x, z in points]


def rear_sight(a, x, base, height, slot="Polymer", gap=1.05):
    """手前の左右の柱。height は照準の高さ。"""
    foot = a.profile([(x - 2.2, base - 0.3), (x - 1.4, base + 0.7), (x + 1.2, base + 0.7), (x + 2.4, base - 0.3)], gap * 2 + 0.7, slot, bevel=0.15)
    posts = [a.profile([(x - 1.0, base + 0.2), (x - 0.5, height + 0.45), (x + 0.5, height + 0.45), (x + 1.0, base + 0.2)], 0.55, slot, y=side, bevel=0.13) for side in (-gap, gap)]
    return [foot, *posts]


def front_sight(a, x, base, height, slot="Metal", ears=True, light="Light"):
    """先の光る柱と、左右の耳。"""
    foot = a.profile([(x - 2.6, base - 0.4), (x - 0.8, height - 1.5), (x + 0.9, height - 1.5), (x + 1.6, base - 0.4)], 1.5, slot, bevel=0.15)
    post = a.box((x, 0, height - 0.85), (0.55, 0.32, 1.8), light)
    walls = [a.profile([(x - 1.0, height - 2.0), (x - 0.4, height + 0.7), (x + 0.5, height + 0.7), (x + 1.0, height - 2.0)], 0.35, slot, y=side, bevel=0.08) for side in (-1.05, 1.05)] if ears else []
    return [foot, post, *walls]
