"""体の素材で使い回す部品。キャラクターの build.py から import art_people で使う。
x 左、y 前、z 上 (cm)。左側を作り、右へ写す。大きさの倍率は、wide が胴の横幅、thick が手足の太さ。
ここを変えると全員に響く。1人だけの形は、その build.py に書く。
"""
import math


def both(solids):
    return [*solids, *(solid.mirrored() for solid in solids)]


def toward(a, b, t):
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def way(a, b):
    return tuple(q - p for p, q in zip(a, b))


def chain(a, points, sizes, slot, sides=12):
    """太さの変わる、丸い棒のつながり。"""
    return [a.limb(p, q, s, t, slot, sides) for p, q, s, t in zip(points, points[1:], sizes, sizes[1:])]


def oval(a, z, wide, deep, thickness, slot, y=1.6):
    """胴を囲む楕円の帯。"""
    points = [(math.cos(i * math.tau / 32) * wide, y + math.sin(i * math.tau / 32) * deep, z) for i in range(33)]
    return a.pipe(points, thickness, slot, 8)


def torso_parts(a, slot, wide=1.0, bottom=91):
    deep = (1 + wide) / 2
    return [
        a.ball((0, 0.5, 133.5), (17.6 * wide, 12.6 * deep, 15.5), slot), a.ball((0, 1.6, 114), (17.4 * wide, 13.8 * deep, 19), slot),
        a.ball((0, 1.8, 101), (17.4 * wide, 13.6 * deep, 9), slot),
        a.limb((0, 1.6, 98), (0, 1.6, bottom), 16, 16.2, slot).moved((0, 0.5, 0), scale=(1.1 * wide, 0.86 * deep, 1)),
        a.limb((-13 * wide, -1.5, 144.5), (13 * wide, -1.5, 144.5), 8.2, 8.2, slot)]


def arm_parts(a, slot, thick=1.0, reach=0.86):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    cuff = toward(elbow, hand, reach)
    return both([
        a.limb((11, -2, 144), shoulder, 8.0, 8.1 * thick, slot), a.limb(shoulder, elbow, 8.0 * thick, 6.6 * thick, slot),
        a.limb(elbow, cuff, 6.8 * thick, 5.9 * thick, slot), a.ball(toward(elbow, hand, 0.16), 7.2 * thick, slot)])


def leg_parts(a, slot, thick=1.0):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    return [a.ball((0, 1.4, 93), (14.8 * (0.5 + thick / 2), 10.6, 9.0), slot), *both([
        a.limb((8.0, 1.6, 90), knee, 9.2 * thick, 7.4 * thick, slot), a.ball((knee[0], knee[1] - 0.6, knee[2] - 5), 7.7 * thick, slot),
        a.limb(knee, (ankle[0], ankle[1] - 0.8, 24), 7.3 * thick, 7.2 * thick, slot)])]


def boots(a, slot, sole, thick=1.0, top=24):
    """靴と靴底。"""
    ankle, toe = a.bone("foot_l"), a.bone("ball_l")
    boot = a.blend([
        a.limb((ankle[0], ankle[1] - 1.4, top), (ankle[0], ankle[1] - 1.6, 9), 7.0 * thick, 6.9 * thick, slot),
        a.limb((ankle[0], -2.5, 7.2), (toe[0] + 0.2, toe[1] - 0.5, 5.6), 6.9 * thick, 6.0 * thick, slot),
        a.ball((toe[0] + 0.4, toe[1] + 2.4, 4.8), (6.3 * thick, 6.6, 5.2), slot)], slot, cell=0.7, smooth=7, triangles=2200)
    boot.cut(a.box((15, 5, -8.2), (60, 80, 20), slot))
    heel = a.box((14.2, -3.2, 1.6), (13.2 * thick, 13.6, 4.0), sole, bevel=0.8).on("foot_l")
    plate = a.box((0, 0, 0), (13.6 * thick, 21, 3.2), sole, bevel=0.8).moved((15.6, 12.6, 1.5), yaw=-6).on("ball_l")
    return [boot, heel, plate]


def glove(a, side, slot, thick=1.0):
    """手袋。指は骨に沿わせる。"""
    hand = a.bone(f"hand_{side}")
    parts = [a.ball(hand, 4.4 * thick, slot)]
    for finger, size in (("index", 1.35), ("middle", 1.4), ("ring", 1.3), ("pinky", 1.15), ("thumb", 1.5)):
        size *= thick
        joints = [a.bone(f"{finger}_0{i}_{side}") for i in (1, 2, 3)]
        tip = toward(joints[1], joints[2], 1.9)
        parts.append(a.limb(toward(hand, joints[0], 0.25), joints[0], 2.6 * thick, size * 1.25, slot, 10))
        parts += [a.limb(start, stop, size * 1.1, size, slot, 10) for start, stop in zip(joints, [*joints[1:], tip])]
    return a.blend(parts, slot, cell=0.42, smooth=6, triangles=2000)


def grip(a, right, slot, sleeve, thick=1.0):
    """銃を握る手。原点は握りの真ん中。x 前、y 右、z 上。sleeve(a, 手首, ひじ側) が前腕を返す。"""
    parts = []
    sizes = [size * thick for size in (1.15, 1.2, 1.15, 1.0)]
    if right:
        parts += [a.limb((-2.6, 0.4, 2.6), (-3.2, 0.4, -2.6), 2.7, 2.5, slot), a.ball((-3.6, 0.6, 0.2), (3.0, 2.9, 4.0), slot)]
        for i, size in enumerate(sizes):
            z = 2.2 - i * 2.05
            points = [(-2.6, 2.5, 3.4), (1.6, 2.7, 3.8), (5.0, 2.2, 3.7), (7.2, 1.0, 3.6)] if i == 0 else [(-2.4, 2.6, z), (1.2, 2.9, z + 0.1), (2.9, 1.4, z), (2.9, -1.4, z - 0.1), (1.0, -2.5, z - 0.1)]
            parts += [a.limb(p, q, size, size * 0.96, slot, 10) for p, q in zip(points, points[1:])]
        thumb = [(-3.2, -1.6, 3.4), (-0.4, -2.8, 3.6), (2.8, -2.7, 3.1)]
        wrist, far = (-5.6, 0.9, -0.9), (-30, 7, -15)
    else:
        parts += [a.ball((-0.5, 0, -2.9), (4.6, 3.6, 1.9), slot), a.limb((-3.0, -0.6, -2.6), (-4.6, -1.2, -3.0), 2.6, 2.8, slot)]
        for i, size in enumerate(sizes):
            x = 3.2 - i * 2.1
            points = [(x, 0.5, -3.2), (x + 0.1, 3.0, -2.4), (x + 0.2, 3.6, 0.2), (x + 0.2, 2.9, 1.9)]
            parts += [a.limb(p, q, size, size * 0.96, slot, 10) for p, q in zip(points, points[1:])]
        thumb = [(-2.6, -2.2, -2.6), (0.2, -3.5, -0.9), (3.2, -3.4, 0.6)]
        wrist, far = (-6.6, -1.8, -3.6), (-30, -12, -19)
    parts += [a.limb(p, q, 1.45 * thick, 1.25 * thick, slot, 10) for p, q in zip(thumb, thumb[1:])]
    cuff = toward(wrist, far, 0.12)
    parts.append(a.limb(wrist, cuff, 3.1, 3.5, slot))
    return [a.blend(parts, slot, cell=0.3, smooth=5, triangles=3000), *sleeve(a, cuff, far)]


def fist(a, side, slot, sleeve, extra=(), thick=1.0):
    """握った拳。原点は拳の真ん中。甲は z = 3.5 あたり。"""
    parts = [a.ball((-1.5, 0, 0), (4.6, 4.4 * thick, 3.6), slot)]
    size = 1.3 * thick
    for i in range(4):
        y = -3.1 + i * 2.05
        points = [(0.5, y, 2.6), (3.6, y, 1.9), (3.5, y, -1.2), (0.8, y, -1.9)]
        parts += [a.limb(p, q, size, size * 0.94, slot, 10) for p, q in zip(points, points[1:])]
    parts += [a.limb((-2.5, -3.8 * side, -0.5), (2.0, -4.0 * side, -1.6), 1.6, 1.4, slot, 10), a.limb((2.0, -4.0 * side, -1.6), (4.2, -1.2 * side, -2.4), 1.4, 1.2, slot, 10), a.limb((-4, 0, 0), (-8, 0.4 * side, -0.6), 3.4, 3.4, slot)]
    return [a.blend(parts, slot, cell=0.3, smooth=5, triangles=2400), *extra, *sleeve(a, (-8, 0.4 * side, -0.6), (-32, 3 * side, -8))]


def arms(a, slot, sleeve, knuckles=lambda a: (), thick=1.0):
    """手元に映る4つの部品。"""
    return {"ArmR": grip(a, True, slot, sleeve, thick), "ArmL": grip(a, False, slot, sleeve, thick), "FistR": fist(a, 1, slot, sleeve, knuckles(a), thick), "FistL": fist(a, -1, slot, sleeve, knuckles(a), thick)}
