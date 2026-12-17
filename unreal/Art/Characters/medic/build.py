"""メディック (闇医者) の体。x 左、y 前、z 上 (cm)。十字の印は使わない。

見分ける形: 前の開いた白い上着、大きなゴーグル、胸を横切る光る波形、腕章、薬の筒を2本立てた背負い物。
"""
from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    face = a.blend([
        a.ball((0, 1.8, 170.5), (9.0, 10.6, 11.4), "Skin"), a.ball((0, 5.6, 163.4), (6.8, 7.0, 6.6), "Skin"), a.limb((0, 11.4, 170), (0, 13.2, 166.4), 1.2, 1.7, "Skin"),
        a.limb((0, -1, 151), (0, 1, 163), 6.0, 6.0, "Skin"), *both([a.ball((9.0, 0.5, 169), (1.6, 2.8, 3.6), "Skin")])], "Skin", cell=0.6, smooth=6, triangles=2600)
    # 口を覆う布と、丸い吸い込み口
    mask = a.blend([a.ball((0, 7.2, 162.6), (7.4, 7.4, 6.4), "White"), a.limb((-5, 9.0, 165.2), (5, 9.0, 165.2), 2.6, 2.6, "White")], "White", cell=0.5, smooth=4, triangles=1300)
    filters = both([a.tube((6.4, 10.0, 161.6), 3.0, 2.5, "Metal", axis="x", sides=18, bevel=0.5), a.tube((8.0, 10.0, 161.6), 0.5, 1.5, "Light", axis="x", sides=18), a.pipe([(7.6, 6.0, 165), (9.6, 0.5, 167.0)], 0.5, "Black", 8)])
    # 額まで届く大きなゴーグル
    frame = a.box((0, 11.0, 172.4), (19.6, 6.8, 8.6), "Black", bevel=2.2)
    lenses = both([a.tube((4.8, 13.8, 172.4), 3.4, 4.2, "Metal", axis="y", sides=26, bevel=0.6), a.tube((4.8, 15.2, 172.4), 1.6, 3.4, "Light", axis="y", sides=26, bevel=0.4), a.ring((4.8, 15.6, 172.4), (0, 1, 0), 2.0, 0.35, "Black", 20)])
    band = a.pipe([(9.4, 9.0, 172.4), (11.0, 1.0, 172.8), (9.0, -7.5, 173.2), (0, -12.4, 173.4), (-9.0, -7.5, 173.2), (-11.0, 1.0, 172.8), (-9.4, 9.0, 172.4)], 1.5, "Black", 10)
    # 後ろでまとめた髪
    hair = a.blend([
        a.ball((0, -1.6, 174.2), (10.4, 11.0, 10.6), "Hair"), a.ball((0, -12.5, 180.0), (5.4, 5.2, 5.2), "Hair"),
        a.limb((-4, 7.5, 181), (-8.6, 8.6, 175.6), 2.6, 1.2, "Hair"), a.limb((2, 8.2, 181.4), (8.4, 9.2, 176.6), 2.8, 1.2, "Hair")], "Hair", cell=0.55, smooth=4, triangles=2400, folds=0.35)
    hair.cut(a.ball((0, 12.6, 167.8), (9.0, 8.8, 10.6), "Hair", 22))
    pin = a.pipe([(-7.5, -13.0, 183.0), (7.5, -12.0, 177.0)], 0.55, "Light", 8)
    return [solid.on("head") for solid in (face, mask, *filters, frame, *lenses, band, hair, pin)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    shirt = a.blend(torso_parts(a, "Navy", 0.9, 92), "Navy", cell=0.85, smooth=7, triangles=4000, folds=0.5)
    coat = a.blend([*torso_parts(a, "White", 1.0, 92), *arm_parts(a, "White", 1.0)], "White", cell=0.75, smooth=7, triangles=11000, folds=0.85)
    coat.cut(a.box((0, 0, 73), (80, 80, 28), "Trim")).cut(a.box((0, 24, 112), (8.0, 40, 70), "Trim")).cut(a.ball((0, 16, 147), (9.0, 16, 17), "Trim", 22))
    edges = both([a.pipe([(8.0, 8.6, 148.5), (6.6, 12.2, 139), (4.8, 13.8, 130), (4.4, 14.4, 112), (4.4, 15.6, 98), (4.4, 15.8, 88)], 0.85, "Trim", 8)])
    collar = a.blend(both(chain(a, [(0, -9.6, 153.5), (6.4, -8.0, 153.8), (9.8, -2.0, 152.4), (9.2, 5.0, 149.2), (8.4, 10.2, 142.5)], (2.4, 2.4, 2.4, 2.4, 2.0), "White")), "White", cell=0.5, smooth=3, triangles=1500)
    # 胸の波形: 左の胸を横切る光
    wave = a.pipe([(15.6, 9.0, 128.5), (12.8, 12.0, 128.5), (11.4, 13.0, 132.5), (9.8, 14.0, 123.0), (8.4, 14.6, 130.0), (7.2, 14.8, 128.0), (5.2, 15.0, 128.0)], 0.65, "Light", 8)
    card = [a.box((-10.0, 13.0, 131.5), (6.2, 1.4, 8.0), "Black", bevel=0.4), a.box((-10.0, 13.9, 133.2), (4.4, 0.4, 2.4), "Light"), a.box((-10.0, 13.9, 129.8), (4.4, 0.4, 0.8), "Metal")]
    vials = [a.tube((7.0 + i * 2.6, 13.6 - i * 0.9, 118.5), 6.5, 1.0, "Light" if i == 1 else "Metal", axis="z", sides=14, bevel=0.3) for i in range(3)]
    pocket = a.box((9.6, 11.8, 113.5), (10.0, 4.4, 7.5), "White", bevel=1.0)
    # 腕章
    badge = [a.ring(toward(shoulder, elbow, t), up, 7.8, w, s, 24).on("upperarm_l") for t, w, s in ((0.4, 0.6, "Trim"), (0.5, 1.1, "Light"), (0.6, 0.6, "Trim"))]
    rolled = [a.ring(toward(elbow, hand, 0.82), low, 5.8, 1.5, "White", 22), a.ring(toward(elbow, hand, 0.74), low, 6.4, 0.45, "Trim", 22)]
    return [shirt, coat, *edges, collar, *both([*badge, *rolled]), *(solid.on("spine_04") for solid in (wave, *card, *vials, pocket))]


def skirt(a):
    """上着の裾。前と後ろを割る。"""
    side = a.blend([a.limb((7.4, 1.4, 94), (11.0, -0.4, 66), 12.8, 14.4, "White", 20), a.limb((6.4, -1.0, 92), (10.0, -3.5, 66), 11.0, 12.4, "White", 20)], "White", cell=0.8, smooth=5, triangles=3400, folds=1.0)
    side.cut(a.box((0, 0, 49), (90, 90, 24), "Trim")).cut(a.box((-19.5, 0, 70), (40, 80, 90), "Trim")).cut(a.limb((11.8, 1.2, 54), (11.0, 1.2, 72), 11.4, 9.6, "Trim", 18)).cut(a.box((0, 18, 56), (14, 30, 64), "Trim"))
    pocket = a.box((20.4, 1.0, 79), (5.2, 11.5, 10), "White", bevel=1.0).on("thigh_l")
    return both([side, pocket])


def pack(a):
    """薬の筒を立てた背負い物。"""
    case = a.box((0, -18.0, 126), (24, 10.5, 28), "White", bevel=3.2)
    frame = [a.box((0, -18.2, 126), (25.4, 8.4, 3.0), "Trim", bevel=0.7), a.box((0, -22.8, 117), (15, 2.6, 7.6), "Black", bevel=0.7), a.box((0, -24.2, 117), (11, 0.6, 1.4), "Light")]
    tubes = []
    for x in (-7.2, 7.2):
        tubes += [
            a.tube((x, -21.5, 135.5), 20, 4.0, "Light", axis="z", sides=24, bevel=0.6), a.tube((x, -21.5, 146.6), 4.0, 4.6, "Metal", axis="z", sides=24, bevel=0.8), a.tube((x, -21.5, 124.8), 4.0, 4.6, "Metal", axis="z", sides=24, bevel=0.8),
            a.tube((x, -21.5, 135.5), 1.6, 4.3, "Black", axis="z", sides=24), a.tube((x, -21.5, 149.6), 2.6, 1.7, "Black", axis="z", sides=14, bevel=0.3)]
    hose = a.pipe([(7.2, -21.5, 150), (8.5, -18.5, 156), (13.5, -10, 154), (14.6, 0, 150.5), (12.6, 7.6, 143), (12.2, 10.6, 136)], 0.9, "Black", 8)
    screen = [a.box((0, -23.6, 131), (4.6, 1.6, 11), "Black", bevel=0.4), *(a.box((0, -24.5, 127.4 + i * 2.4), (2.6, 0.4, 1.1), "Light") for i in range(4))]
    straps = both([a.pipe([(8.6, -12, 142), (9.0, -5, 152.0), (9.8, 4, 150.5), (11.6, 11.0, 141), (13.4, 11.2, 130), (15.0, 8.6, 118), (15.6, 1, 112), (12, -11, 113)], 1.3, "Trim", 8)])
    return [*(solid.on("spine_04") for solid in (case, *frame, *tubes, hose, *screen)), *straps]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    legs = a.blend(leg_parts(a, "Navy", 0.96), "Navy", cell=0.75, smooth=6, triangles=7000, folds=0.9)
    belt = oval(a, 98.0, 15.6, 12.2, 1.6, "Black", 3.4)
    buckle = a.box((0, 15.8, 98.0), (6.0, 1.8, 4.4), "Metal", bevel=0.5).on("pelvis")
    pad = a.box((knee[0] + 0.3, knee[1] + 7.0, knee[2] + 0.5), (10.0, 4.0, 12.0), "White", bevel=1.6).on("calf_l")
    line = a.box((knee[0] + 0.3, knee[1] + 9.0, knee[2] + 1.0), (1.4, 0.6, 7.0), "Light").on("calf_l")
    clasps = [a.ring((ankle[0], ankle[1] - 1.5, z), (0, 0, 1), 7.2, 0.9, "Trim", 18) for z in (13.5, 20)]
    return [legs, belt, buckle, *both([pad, line, *clasps, *boots(a, "Black", "White", 1.0)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [
        a.limb(start, stop, 4.4, 6.9, "White", 16), a.ring(toward(start, stop, 0.05), along, 4.5, 1.2, "White", 16), a.ring(toward(start, stop, 0.15), along, 5.0, 0.4, "Trim", 16),
        a.ring(toward(start, stop, 0.3), along, 5.35, 0.75, "Light", 16), a.ring(toward(start, stop, 0.38), along, 5.6, 0.4, "Trim", 16)]


def knuckles(a):
    return [a.box((-0.8, 0, 3.3), (4.0, 5.0, 1.1), "White", bevel=0.4), a.box((-0.8, 0, 3.95), (2.6, 0.8, 0.3), "Light")]


def build(a):
    hands = [glove(a, "l", "Glove"), glove(a, "r", "Glove")]
    return {"Body": [*head(a), *upper(a), *skirt(a), *pack(a), *lower(a), *hands], **arms(a, "Glove", sleeve, knuckles)}
