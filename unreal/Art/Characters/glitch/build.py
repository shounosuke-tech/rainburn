"""グリッチ (ハッカー) の体。x 左、y 前、z 上 (cm)。

見分ける形: 細い体に短くふくらんだ上着、大きなヘッドホン、丸い光る目、2本のアンテナ。
"""
from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    skull = a.blend([a.ball((0, 2.0, 170.5), (9.2, 10.4, 11.2), "Black"), a.ball((0, 5.4, 163.4), (6.8, 7.0, 6.2), "Black"), a.limb((0, -1, 151), (0, 1, 163), 5.6, 5.6, "Black")], "Black", cell=0.6, smooth=8, triangles=1400)
    # 丸い目: 枠、光る輪、瞳
    eyes = both([
        a.tube((4.4, 11.2, 170.4), 4.6, 4.3, "Metal", axis="y", sides=24, bevel=0.6), a.tube((4.4, 12.6, 170.4), 2.8, 3.5, "Light", axis="y", sides=24, bevel=0.4),
        a.tube((4.4, 13.5, 170.4), 1.6, 1.7, "Black", axis="y", sides=18, bevel=0.3)])
    mouth = [a.box((x, 12.0, 161.8 + abs(x) * 0.25), (1.2, 1.6, h), "Light") for x, h in ((-3.4, 1.0), (-1.7, 2.2), (0, 1.2), (1.7, 2.6), (3.4, 1.0))]
    # 前髪の跳ねた短い髪
    tufts = [((-7, 5.5, 178), (-10.5, 12.0, 174.5)), ((-3, 8.0, 180), (-4.5, 14.6, 176.0)), ((2, 8.5, 180.5), (2.6, 15.2, 177.2)), ((6.5, 6.0, 178.5), (10.0, 12.6, 175.2)), ((-3, -6, 182), (-5.5, -11, 187)), ((3, -4, 183), (6.0, -8, 188.5)), ((0, -9, 180), (0, -16, 184)), ((-7, -8, 172), (-9.5, -13.5, 163)), ((7, -8, 172), (9.5, -13.5, 163)), ((0, -10, 170), (0, -14.5, 160))]
    hair = a.blend([a.ball((0, -1.2, 173.6), (11.2, 11.8, 11.4), "Hair"), a.ball((0, -4.0, 168), (10.4, 9.0, 10.0), "Hair"), *(a.limb(p, q, 4.4, 1.0, "Hair", 12) for p, q in tufts)], "Hair", cell=0.55, smooth=3, triangles=4200)
    hair.cut(a.ball((0, 12.5, 167.5), (9.6, 9.5, 9.2), "Hair", 24))
    # ヘッドホン
    cups = both([
        a.tube((12.2, 0.6, 169.6), 5.6, 6.8, "Jacket", axis="x", sides=28, bevel=1.2), a.tube((14.6, 0.6, 169.6), 2.4, 5.0, "Black", axis="x", sides=28, bevel=0.6),
        a.ring((15.4, 0.6, 169.6), (1, 0, 0), 4.0, 0.6, "Light", 24), a.ball((15.4, 0.6, 169.6), (1.0, 1.7, 1.7), "Light", 14), a.ring((10.2, 0.6, 169.6), (1, 0, 0), 5.8, 1.7, "Black", 24)])
    band = a.pipe([(13.0, 0.6, 175.5), (12.2, 0.2, 181.0), (8.6, -0.2, 185.4), (0, -0.4, 187.2), (-8.6, -0.2, 185.4), (-12.2, 0.2, 181.0), (-13.0, 0.6, 175.5)], 1.7, "Black", 10)
    pad = a.pipe([(7.4, -0.3, 186.3), (0, -0.4, 188.0), (-7.4, -0.3, 186.3)], 1.9, "Jacket", 10)
    mic = a.pipe([(14.0, 3.5, 166), (13.0, 10.0, 161.5), (8.0, 14.0, 160.4)], 0.5, "Metal", 8)
    tip = a.ball((7.6, 14.2, 160.4), 1.3, "Light", 12)
    return [solid.on("head") for solid in (skull, *eyes, *mouth, hair, *cups, band, pad, mic, tip)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    suit = a.blend(torso_parts(a, "Suit", 0.8, 93), "Suit", cell=0.8, smooth=7, triangles=4500, folds=0.4)
    # 丈の短い、ふくらんだ上着
    jacket = a.blend([
        a.ball((0, 0.4, 133.0), (17.6, 14.4, 15.6), "Jacket"), a.ball((0, 1.0, 119.0), (18.2, 15.6, 11.0), "Jacket"), a.limb((-11.5, -1.5, 144.5), (11.5, -1.5, 144.5), 8.0, 8.0, "Jacket"),
        *arm_parts(a, "Jacket", 1.0), *both([a.ball(toward(shoulder, elbow, 0.62), 8.6, "Jacket"), a.ball(toward(elbow, hand, 0.42), 8.9, "Jacket"), a.ball(toward(elbow, hand, 0.66), 8.4, "Jacket")])], "Jacket", cell=0.75, smooth=6, triangles=10500, folds=1.1)
    jacket.cut(a.box((0, 0, 92), (80, 80, 40), "Yoke")).cut(a.ball((0, 15, 147.5), (6.2, 15, 14), "Yoke", 20))
    rib = oval(a, 112.4, 14.9, 12.7, 2.2, "Yoke", 1.0)
    hood = a.blend([*both(chain(a, [(0, -12.5, 149), (6.5, -11.0, 151), (10.5, -4.5, 152), (9.8, 4.0, 149.0), (6.4, 10.0, 143.5)], (5.4, 4.8, 3.4, 2.8, 2.0), "Jacket")), a.ball((0, -13.5, 144), (8.5, 5.0, 7.5), "Jacket")], "Jacket", cell=0.6, smooth=5, triangles=2400, folds=0.4)
    zipper = a.pipe([(0, 13.8, 139), (0, 15.4, 130), (0, 16.4, 121), (0, 15.6, 113)], 0.7, "Metal", 8)
    strings = both([a.pipe([(3.4, 13.0, 142), (3.6, 15.8, 136), (3.4, 16.6, 128)], 0.45, "Light", 8)])
    cuff = [a.ring(toward(elbow, hand, 0.85), low, 5.4, 1.9, "Yoke", 20), a.ring(toward(shoulder, elbow, 0.36), up, 8.3, 0.6, "Light", 24).on("upperarm_l"), a.ring(toward(shoulder, elbow, 0.46), up, 8.5, 0.6, "Light", 24).on("upperarm_l")]
    patch = [a.box((6.6, 15.2, 126), (6.0, 1.6, 6.0), "Black", bevel=0.5), *(a.box((5.2 + x * 1.5, 16.2, 124.6 + z * 1.5), (1.1, 0.5, 1.1), "Light") for x, z in ((0, 0), (1, 1), (2, 0), (0, 2), (2, 2)))]
    # 左腕の端末
    at = toward(elbow, hand, 0.6)
    screen = [a.box((0, 0, 0), (12.5, 7.4, 3.4), "Black", bevel=0.8), a.box((0, 0, 1.6), (9.5, 5.0, 0.7), "Light")]
    tablet = [solid.moved((at[0] + 5.2, at[1] - 1.0, at[2] + 6.6), pitch=-42) for solid in screen]
    return [suit, jacket, rib, hood, zipper, *strings, *both(cuff), *(solid.on("spine_04") for solid in patch), *(solid.on("lowerarm_l") for solid in tablet)]


def pack(a):
    """計算機の背負い物。左右で高さの違うアンテナ。"""
    case = a.box((0, -19.0, 129), (23, 10.5, 25), "Black", bevel=2.2)
    shell = a.box((0, -23.0, 131), (17, 5.0, 17), "Metal", bevel=1.2)
    shell.cut(a.box((0, -26, 131), (13.6, 2.4, 13.4), "Black"))
    cells = [a.box((-4.6 + x * 3.1, -25.0, 126.4 + z * 3.1), (2.1, 0.6, 2.1), "Light") for x, z in ((0, 0), (1, 0), (3, 0), (0, 1), (2, 1), (1, 2), (2, 2), (3, 2), (0, 3), (3, 3))]
    masts = []
    for x, tall in ((9.0, 40.0), (-9.0, 30.0)):
        masts += [a.tube((x, -19.5, 144), 8.0, 1.9, "Metal", axis="z", sides=16, bevel=0.4), a.tube((x, -19.5, 146 + tall / 2), tall, 0.55, "Black", axis="z", sides=10), a.ball((x, -19.5, 146.6 + tall), 1.5, "Light", 14), a.ring((x, -19.5, 152 + tall * 0.35), (0, 0, 1), 1.5, 0.4, "Metal", 14)]
    cables = both([a.pipe([(10.5, -17, 119), (13.5, -19, 112), (9.5, -20.5, 107), (3.0, -19, 110), (2.0, -18, 117)], 0.8, "Jacket", 8)])
    straps = both([a.pipe([(8.0, -13, 142), (8.4, -6, 150.5), (9.0, 3, 150.0), (9.6, 11.8, 141), (10.4, 14.4, 130), (12.6, 11.6, 119), (14.0, 1, 114), (10, -13, 116)], 1.3, "Black", 8)])
    return [*(solid.on("spine_04") for solid in (case, shell, *cells, *masts, *cables)), *straps]


def lower(a):
    knee, hip = a.bone("calf_l"), a.bone("thigh_l")
    legs = a.blend(leg_parts(a, "Suit", 0.84), "Suit", cell=0.75, smooth=6, triangles=7000, folds=0.5)
    belt = oval(a, 98.5, 15.6, 13.0, 1.5, "Black", 1.8)
    second = a.pipe([(-15.0, 3, 99), (-8, 14.6, 95), (2, 16.0, 92), (12, 12, 91), (16.2, 2, 93), (11, -9.5, 96), (0, -12.0, 98), (-11, -8.5, 99), (-15.0, 3, 99)], 1.0, "Jacket", 8)
    pouch = [a.box((17.4, 2.5, 86), (4.6, 10, 12), "Black", bevel=1.1).on("thigh_l"), a.box((19.3, 2.5, 88), (1.4, 6.4, 1.2), "Light").on("thigh_l")]
    strap = a.ring(toward(hip, knee, 0.42), way(hip, knee), 7.2, 1.0, "Black", 22).on("thigh_l")
    side = a.pipe([(17.6, 0.8, 78), (17.6, 0.6, 66), (18.2, 0.2, 54)], 0.55, "Light", 8)
    # 厚底の運動靴
    shoes = [
        *boots(a, "Jacket", "Black", 1.06, 17), a.box((14.2, -3.2, 4.2), (14.6, 13.8, 1.1), "Light").on("foot_l"), a.box((0, 0, 0), (14.7, 20.6, 1.0), "Light").moved((15.6, 12.6, 3.6), yaw=-6).on("ball_l"),
        a.ring((14.2, -5.2, 19.5), (0, 0, 1), 6.2, 1.9, "Yoke", 20), *(a.box((15.2, 6.0 + i * 2.6, 12.6 - i * 1.1), (7.0, 0.9, 0.9), "Light").on("foot_l") for i in range(3))]
    return [legs, belt, second, *pouch, *both([strap, side, *shoes])]


def sleeve(a, start, stop):
    along = way(start, stop)
    puff = a.blend([a.limb(toward(start, stop, 0.1), stop, 5.4, 8.0, "Jacket", 18), a.ball(toward(start, stop, 0.35), 6.9, "Jacket")], "Jacket", cell=0.5, smooth=5, triangles=1500, folds=0.7)
    return [a.limb(start, toward(start, stop, 0.12), 3.8, 4.6, "Suit", 18), puff, a.ring(toward(start, stop, 0.1), along, 4.6, 1.5, "Yoke", 16), a.ring(toward(start, stop, 0.02), along, 4.2, 0.4, "Light", 16)]


def knuckles(a):
    return [a.box((-0.6, 0, 3.4), (4.6, 5.6, 1.1), "Metal", bevel=0.35), *(a.box((-1.6 + i * 1.5, 0, 4.0), (0.6, 3.8, 0.3), "Light") for i in range(3))]


def build(a):
    hands = [glove(a, "l", "Black", 0.92), glove(a, "r", "Black", 0.92)]
    return {"Body": [*head(a), *upper(a), *pack(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 0.95)}
