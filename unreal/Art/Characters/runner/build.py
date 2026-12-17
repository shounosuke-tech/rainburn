"""ランナー (運び屋) の体。x 左、y 前、z 上 (cm)。左側を作り、右へ写す。

見分ける形: かぶったフード、目を横切る光るバイザー、背負い袋、大きな靴。
"""
import math


def both(solids):
    return [*solids, *(solid.mirrored() for solid in solids)]


def toward(a, b, t):
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def oval(a, z, wide, deep, thickness, slot, y=1.6):
    """胴を囲む楕円の帯。"""
    points = [(math.cos(i * math.tau / 32) * wide, y + math.sin(i * math.tau / 32) * deep, z) for i in range(33)]
    return a.pipe(points, thickness, slot, 8)


def glove(a, side, wrist=4.4):
    """手袋。指は骨に沿わせる。"""
    hand = a.bone(f"hand_{side}")
    parts = [a.ball(hand, wrist, "Black")]
    for finger, size in (("index", 1.35), ("middle", 1.4), ("ring", 1.3), ("pinky", 1.15), ("thumb", 1.5)):
        joints = [a.bone(f"{finger}_0{i}_{side}") for i in (1, 2, 3)]
        tip = toward(joints[1], joints[2], 1.9)
        parts.append(a.limb(toward(hand, joints[0], 0.25), joints[0], 2.6, size * 1.25, "Black", 10))
        for start, stop in zip(joints, [*joints[1:], tip]):
            parts.append(a.limb(start, stop, size * 1.1, size, "Black", 10))
    return a.blend(parts, "Black", cell=0.42, smooth=6, triangles=2600)


def head(a):
    face = a.blend([a.ball((0, 2.0, 169.5), (8.6, 10.2, 11.5), "Black"), a.ball((0, 5.0, 162.5), (6.6, 7.4, 6.5), "Black"), a.limb((0, -1, 150), (0, 1, 163), 6.4, 6.0, "Black")], "Black", cell=0.7, smooth=8, triangles=1200)
    # 目を横切る光る帯と、その枠
    visor = a.ball((0, 3.0, 171.2), (9.6, 10.9, 9.0), "Light", 32)
    visor.cut(a.box((0, 0, 182.0), (40, 40, 18), "Light")).cut(a.box((0, 0, 160.8), (40, 40, 18), "Light")).cut(a.box((0, -9.5, 171), (40, 22, 30), "Light"))
    frame = a.ball((0, 2.8, 171.2), (10.0, 11.2, 10.2), "Black", 32)
    frame.cut(a.box((0, 14, 171.2), (17.4, 16, 4.0), "Black", bevel=0.6)).cut(a.box((0, -10, 171), (40, 22, 30), "Black")).cut(a.box((0, 0, 188), (40, 40, 24), "Black")).cut(a.box((0, 0, 154.6), (40, 40, 24), "Black"))
    # 口元の面: 左右に丸い吸い込み口
    mask = a.box((0, 10.5, 162.6), (9.5, 6.5, 6.5), "Black", bevel=1.6)
    filters = both([a.tube((4.9, 10.8, 161.4), 3.6, 2.3, "Metal", axis="x", sides=20, bevel=0.4), a.tube((6.6, 10.8, 161.4), 0.5, 1.4, "Light", axis="x", sides=20)])
    slits = [a.box((0, 13.9, 161.2 + i * 1.3), (4.2, 0.5, 0.5), "Metal") for i in range(3)]
    # フード: 中をくり抜き、顔の前を開ける
    hood = a.blend([a.ball((0, -1.5, 171.5), (13.4, 15.4, 14.6), "Jacket"), a.ball((0, 6.5, 179.5), (8.5, 9.0, 6.0), "Jacket"), a.ball((0, -9.5, 167), (10, 9, 13), "Jacket"), a.limb((0, -5, 152), (0, -4, 160), 12.5, 12.0, "Jacket")], "Jacket", cell=0.8, smooth=8, triangles=5000, folds=0.7)
    hood.cut(a.ball((0, 1.2, 169.8), (10.6, 12.8, 11.8), "Yoke", 28)).cut(a.ball((0, 14, 168.2), (10.4, 13, 13.6), "Yoke", 28))
    trim = a.pipe([(x, 4.6 + y, z) for x, y, z in ((0, 1.6, 184.2), (5.5, 1.4, 182.4), (9.2, 0.6, 177.5), (10.9, -0.2, 170), (10.2, 0.3, 162.5), (7.6, 1.6, 157.2))], 0.75, "Yoke", 10)
    return [solid.on("head") for solid in (face, visor, frame, mask, *filters, *slits, hood, trim, trim.mirrored())]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    cuff = toward(elbow, hand, 0.86)
    torso = [a.ball((0, 0.5, 133.5), (17.6, 12.6, 15.5), "Jacket"), a.ball((0, 1.6, 114), (18.0, 14.4, 19), "Jacket"), a.ball((0, 1.8, 101), (17.8, 13.8, 9), "Jacket"), a.limb((0, 1.6, 98), (0, 1.6, 91), 16.2, 16.6, "Jacket").moved((0, 0.5, 0), scale=(1.12, 0.86, 1)), a.limb((-13, -1.5, 144.5), (13, -1.5, 144.5), 8.2, 8.2, "Jacket")]
    arm = [a.limb((11, -2, 144), shoulder, 8.0, 8.2, "Jacket"), a.limb(shoulder, elbow, 8.0, 6.7, "Jacket"), a.limb(elbow, cuff, 6.9, 6.0, "Jacket"), a.ball(toward(elbow, hand, 0.16), 7.3, "Jacket"), a.ball(toward(elbow, hand, 0.66), 6.8, "Jacket")]
    jacket = a.blend([*torso, *both(arm)], "Jacket", cell=0.75, smooth=7, triangles=15000, folds=0.95)
    collar = a.ring((0, -1.0, 151.5), (0, 0.15, 1), 10.4, 2.6, "Yoke", 28)
    jacket.cut(a.box((0, 0, 73), (80, 80, 28), "Yoke"))
    hem = oval(a, 87.2, 18.6, 14.6, 1.3, "Yoke", 1.9)
    # 肩の当て布、ひじ当て、腕の光る帯
    plate = a.ball(toward(shoulder, elbow, 0.08), (9.3, 9.2, 9.0), "Yoke", 24).cut(a.box((shoulder[0] - 5, shoulder[1], shoulder[2] - 13.5), (40, 40, 20), "Yoke"))
    plate.cut(a.box((shoulder[0] - 14, 0, shoulder[2]), (20, 40, 40), "Yoke"))
    way = tuple(q - p for p, q in zip(shoulder, elbow))
    low = tuple(q - p for p, q in zip(elbow, hand))
    bands = [a.ring(toward(shoulder, elbow, 0.5), way, 7.55, 0.55, "Light"), a.ring(toward(shoulder, elbow, 0.6), way, 7.4, 0.35, "Black")]
    sleeve = [a.ring(cuff, low, 5.4, 1.5, "Yoke"), a.ring(toward(elbow, hand, 0.72), low, 6.7, 0.45, "Black")]
    pad = a.ball((elbow[0] + 0.6, elbow[1] - 1.5, elbow[2] - 0.4), (6.7, 6.5, 7.6), "Yoke", 20)
    # 前の合わせ目と、胸の小さな物入れ
    zipper = a.pipe([(0, 11.4, 149), (0, 13.9, 141), (0, 14.0, 130), (0, 13.6, 112), (0, 15.6, 98), (0, 16.4, 88)], 0.7, "Metal", 8)
    # 胸の荷物掛け: 薄い板、脇の帯、3つの物入れ
    plate_front = a.box((0, 12.2, 129.5), (23, 5.6, 21), "Black", bevel=2.2)
    sides = [oval(a, z, 16.9, 13.4, 1.15, "Black", 0.9) for z in (116, 122.5)]
    pouches = []
    for x in (-8.0, 0, 8.0):
        pouches += [a.box((x, 15.8, 122.5), (7.0, 4.6, 11.5), "Trousers", bevel=1.0), a.box((x, 16.5, 127.4), (7.3, 4.8, 3.4), "Yoke", bevel=0.7), a.box((x, 19.0, 126.2), (1.8, 0.8, 1.6), "Metal", bevel=0.2)]
    panel = a.box((5.4, 15.2, 135.4), (9.6, 1.6, 5.6), "Yoke", bevel=0.5)
    badge = a.box((5.4, 16.1, 136.2), (6.4, 0.6, 1.0), "Light")
    radio = a.box((-7.2, 15.6, 136), (5.0, 3.4, 8.2), "Black", bevel=0.8)
    aerial = a.tube((-8.8, 15.4, 144), 9, 0.4, "Metal", axis="z", sides=8)
    chest = [plate_front, *pouches, panel, badge, radio, aerial]
    return [jacket, collar, hem, zipper, *both([plate, *bands, *sleeve, pad.on("lowerarm_l")]), *sides, *[solid.on("spine_04") for solid in chest]]


def pack(a):
    """背負い袋: 運び屋の箱。"""
    case = a.box((0, -18.2, 127), (27, 13, 34), "Black", bevel=2.6)
    case.cut(a.box((0, -25, 127), (19, 2.2, 22), "Black", bevel=0.8))
    lid = a.box((0, -18.6, 145), (28.4, 14.2, 5.0), "Yoke", bevel=1.4)
    roll = a.tube((0, -18, 107.5), 30, 4.6, "Trousers", axis="x", sides=20, bevel=1.0)
    stripes = [a.box((0, -24.2, 118 + i * 6), (15 - i * 3, 0.7, 1.3), "Light") for i in range(4)]
    ribs = both([a.box((14.2, -18.5, 127), (1.6, 9, 26), "Metal", bevel=0.4), a.tube((10.6, -18, 107.5), 1.6, 5.1, "Black", axis="x", sides=20)])
    straps = both([a.pipe([(9.0, -12, 144), (9.4, -5, 152.0), (10.0, 4, 151.5), (10.8, 10.6, 143), (11.6, 12.2, 130), (13.2, 9.6, 117), (14.6, 1, 111), (12, -11, 112)], 1.5, "Black", 8)])
    return [*[solid.on("spine_04") for solid in (case, lid, roll, *stripes, *ribs)], *straps]


def lower(a):
    hip, knee, ankle, toe = a.bone("thigh_l"), a.bone("calf_l"), a.bone("foot_l"), a.bone("ball_l")
    leg = [a.limb((8.0, 1.6, 90), knee, 9.2, 7.4, "Trousers"), a.ball((knee[0], knee[1] - 0.6, knee[2] - 5), 7.7, "Trousers"), a.limb(knee, (ankle[0], ankle[1] - 0.8, 24), 7.3, 7.6, "Trousers"), a.ball((ankle[0], ankle[1] - 1.5, 24), (8.1, 8.6, 6.4), "Trousers")]
    trousers = a.blend([a.ball((0, 1.4, 93), (14.8, 10.6, 9.0), "Trousers"), *both(leg)], "Trousers", cell=0.75, smooth=6, triangles=10000, folds=0.9)
    boot = a.blend([a.limb((ankle[0], ankle[1] - 1.6, 24), (ankle[0], ankle[1] - 1.8, 9), 7.0, 6.9, "Black"), a.limb((ankle[0], -2.5, 7.2), (toe[0] + 0.2, toe[1] - 0.5, 5.6), 6.9, 6.0, "Black"), a.ball((toe[0] + 0.4, toe[1] + 2.4, 4.8), (6.3, 6.6, 5.2), "Black")], "Black", cell=0.7, smooth=7, triangles=2200)
    boot.cut(a.box((15, 5, -8.2), (60, 80, 20), "Black"))
    heel = a.box((14.2, -3.2, 1.6), (13.2, 13.6, 4.0), "Yoke", bevel=0.8).on("foot_l")
    sole = a.box((0, 0, 0), (13.6, 21, 3.2), "Yoke", bevel=0.8).moved((15.6, 12.6, 1.5), yaw=-6).on("ball_l")
    glow = a.box((0, 0, 0), (13.9, 9.0, 0.7), "Light").moved((14.2, -3.4, 2.4)).on("foot_l")
    clasps = [a.ring((ankle[0], ankle[1] - 1.7, z), (0, 0, 1), 7.4, 0.8, "Metal" if z < 15 else "Yoke", 18) for z in (12.5, 18)]
    pad = a.box((knee[0] + 0.3, knee[1] + 7.4, knee[2] + 0.5), (10.4, 4.2, 12.5), "Black", bevel=1.6)
    line = a.box((knee[0] + 0.3, knee[1] + 9.5, knee[2] + 2.6), (6.4, 0.5, 0.8), "Light")
    pouch = a.box((21.0, 1.5, 76), (5.4, 11, 15), "Trousers", bevel=1.3)
    tab = a.box((21.9, 1.5, 82), (5.0, 11.6, 4.0), "Black", bevel=0.8)
    belt = oval(a, 99.2, 19.2, 15.4, 1.4, "Black", 1.8)
    buckle = a.box((0, 17.6, 99.2), (6.4, 2.0, 4.4), "Metal", bevel=0.5)
    side = a.box((17.4, 9.2, 97.5), (5.5, 6.4, 8), "Black", bevel=1.2)
    return [trousers, belt, *both([boot, *clasps, heel, sole, glow, pad.on("calf_l"), line.on("calf_l"), pouch.on("thigh_l"), tab.on("thigh_l")]), buckle.on("pelvis"), *[s.on("pelvis") for s in both([side])]]


def sleeve(a, start, stop):
    """手元に映る前腕。x 前。"""
    way = tuple(q - p for p, q in zip(start, stop))
    return [a.limb(start, stop, 4.6, 7.0, "Jacket", 20), a.ring(toward(start, stop, 0.06), way, 4.5, 1.15, "Yoke"), a.ring(toward(start, stop, 0.2), way, 5.35, 0.4, "Light"), a.ring(toward(start, stop, 0.26), way, 5.5, 0.3, "Black")]


def grip(a, right):
    """銃を握る手。原点は握りの真ん中。x 前、y 右、z 上。"""
    parts = []
    if right:
        parts += [a.limb((-2.6, 0.4, 2.6), (-3.2, 0.4, -2.6), 2.7, 2.5, "Black"), a.ball((-3.6, 0.6, 0.2), (3.0, 2.9, 4.0), "Black")]
        for i, size in enumerate((1.15, 1.2, 1.15, 1.0)):
            z = 2.2 - i * 2.05
            if i == 0:
                points = [(-2.6, 2.5, 3.4), (1.6, 2.7, 3.8), (5.0, 2.2, 3.7), (7.2, 1.0, 3.6)]
            else:
                points = [(-2.4, 2.6, z), (1.2, 2.9, z + 0.1), (2.9, 1.4, z), (2.9, -1.4, z - 0.1), (1.0, -2.5, z - 0.1)]
            parts += [a.limb(p, q, size, size * 0.96, "Black", 10) for p, q in zip(points, points[1:])]
        thumb = [(-3.2, -1.6, 3.4), (-0.4, -2.8, 3.6), (2.8, -2.7, 3.1)]
        wrist, far = (-5.6, 0.9, -0.9), (-30, 7, -15)
    else:
        parts += [a.ball((-0.5, 0, -2.9), (4.6, 3.6, 1.9), "Black"), a.limb((-3.0, -0.6, -2.6), (-4.6, -1.2, -3.0), 2.6, 2.8, "Black")]
        for i, size in enumerate((1.15, 1.2, 1.15, 1.0)):
            x = 3.2 - i * 2.1
            points = [(x, 0.5, -3.2), (x + 0.1, 3.0, -2.4), (x + 0.2, 3.6, 0.2), (x + 0.2, 2.9, 1.9)]
            parts += [a.limb(p, q, size, size * 0.96, "Black", 10) for p, q in zip(points, points[1:])]
        thumb = [(-2.6, -2.2, -2.6), (0.2, -3.5, -0.9), (3.2, -3.4, 0.6)]
        wrist, far = (-6.6, -1.8, -3.6), (-30, -12, -19)
    parts += [a.limb(p, q, 1.45, 1.25, "Black", 10) for p, q in zip(thumb, thumb[1:])]
    parts.append(a.limb(wrist, toward(wrist, far, 0.12), 3.1, 3.5, "Black"))
    return [a.blend(parts, "Black", cell=0.3, smooth=5, triangles=3600), *sleeve(a, toward(wrist, far, 0.12), far)]


def fist(a, side):
    """握った拳。原点は拳の真ん中。"""
    parts = [a.ball((-1.5, 0, 0), (4.6, 4.4, 3.6), "Black")]
    for i in range(4):
        y = -3.1 + i * 2.05
        parts += [a.limb((0.5, y, 2.6), (3.6, y, 1.9), 1.35, 1.3, "Black", 10), a.limb((3.6, y, 1.9), (3.5, y, -1.2), 1.3, 1.2, "Black", 10), a.limb((3.5, y, -1.2), (0.8, y, -1.9), 1.2, 1.1, "Black", 10)]
    parts += [a.limb((-2.5, -3.8 * side, -0.5), (2.0, -4.0 * side, -1.6), 1.6, 1.4, "Black", 10), a.limb((2.0, -4.0 * side, -1.6), (4.2, -1.2 * side, -2.4), 1.4, 1.2, "Black", 10), a.limb((-4, 0, 0), (-8, 0.4 * side, -0.6), 3.4, 3.4, "Black")]
    knuckles = a.box((1.8, 0, 3.5), (3.4, 8.6, 1.3), "Yoke", bevel=0.45)
    light = a.box((1.8, 0, 4.2), (0.8, 6.4, 0.25), "Light")
    return [a.blend(parts, "Black", cell=0.3, smooth=5, triangles=3000), knuckles, light, *sleeve(a, (-8, 0.4 * side, -0.6), (-32, 3 * side, -8))]


def build(a):
    hands = [glove(a, "l"), glove(a, "r")]
    return {"Body": [*head(a), *upper(a), *pack(a), *lower(a), *hands], "ArmR": grip(a, True), "ArmL": grip(a, False), "FistR": fist(a, 1), "FistL": fist(a, -1)}
