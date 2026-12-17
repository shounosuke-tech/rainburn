"""ブルーザー (用心棒) の体。x 左、y 前、z 上 (cm)。

見分ける形: 幅の広い体、丸い銀の肩当て、太い銀の腕、とさか頭。
"""
from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    face = a.blend([
        a.ball((0, 1.2, 171.5), (10.0, 11.6, 11.8), "Skin"), a.ball((0, 6.0, 163.5), (8.8, 7.8, 7.4), "Skin"), a.limb((-5.5, 11.0, 173.6), (5.5, 11.0, 173.6), 2.6, 2.6, "Skin"),
        a.limb((0, 12.0, 171), (0, 13.8, 167), 1.5, 2.1, "Skin"), a.limb((0, -1, 153), (0, 0, 163), 8.8, 9.2, "Skin"),
        *both([a.ball((10.0, 0, 169.5), (1.8, 3.2, 4.0), "Skin")])], "Skin", cell=0.6, smooth=6, triangles=4200)
    # 目を覆う角ばった遮光の板と、赤い線
    shade = a.box((0, 11.4, 171.0), (19.6, 6.4, 5.4), "Black", bevel=1.3)
    line = a.box((0, 14.7, 171.2), (15.5, 0.6, 1.1), "Light")
    temples = both([a.box((10.2, 4.5, 171.4), (1.4, 12, 2.4), "Black", bevel=0.4)])
    # 銀のあご当て
    jaw = a.ball((0, 6.6, 162.6), (9.9, 9.0, 7.8), "Metal", 28)
    jaw.cut(a.box((0, 0, 175.4), (40, 60, 17), "Metal")).cut(a.box((0, -11, 163), (40, 24, 30), "Metal")).cut(a.ball((0, 5.0, 163.2), (8.4, 8.0, 7.6), "Black", 20))
    bolts = both([a.tube((9.6, 4.4, 164.2), 2.2, 1.7, "Black", axis="x", sides=14, bevel=0.3)])
    slits = [a.box((i * 2.6, 15.0, 161.8), (1.1, 1.6, 4.4), "Black") for i in (-1, 0, 1)]
    # とさか: 前から後ろへ並べた、先の細い束
    roots = [((0, 9.5, 180.0), (0, 14.5, 184.0)), ((0, 5.5, 182.0), (0, 8.8, 187.2)), ((0, 1.0, 182.8), (0, 1.2, 188.4)), ((0, -3.5, 182.0), (0, -7.0, 187.4)), ((0, -7.5, 179.5), (0, -13.6, 184.6)), ((0, -10.2, 175.5), (0, -17.5, 181.5)), ((0, -11.0, 170.5), (0, -18.0, 173.0)), ((0, -10.5, 165.5), (0, -15.5, 165.5))]
    crest = a.blend([a.limb(p, q, 3.5, 1.1, "Hair", 12).moved(scale=(0.72, 1, 1)) for p, q in roots], "Hair", cell=0.5, smooth=3, triangles=2600)
    return [solid.on("head") for solid in (face, shade, line, *temples, jaw, *bolts, *slits, crest)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    shirt = a.blend(torso_parts(a, "Black", 1.0, 91), "Black", cell=0.9, smooth=7, triangles=4000, folds=0.5)
    jacket = a.blend([*torso_parts(a, "Jacket", 1.24, 92), *arm_parts(a, "Jacket", 1.25, 0.3), *both([a.limb((4, -3.5, 151), (18, -3, 146), 7.0, 7.0, "Jacket")])], "Jacket", cell=0.8, smooth=7, triangles=9500, folds=0.9)
    jacket.cut(a.box((0, 0, 75), (90, 80, 28), "Yoke")).cut(a.box((0, 22, 118), (13, 36, 80), "Yoke")).cut(a.ball((0, 18, 146), (12.5, 18, 15), "Yoke", 24))
    edges = both([a.pipe([(7.0, 11.8, 144), (7.0, 14.6, 136), (7.0, 16.2, 124), (7.0, 17.4, 112), (7.0, 17.2, 100), (7.0, 17.0, 89)], 1.0, "Metal", 8)])
    collar = a.blend([*both(chain(a, [(0, -13.0, 154), (8.0, -10.5, 154.5), (12.5, -3.5, 153), (12.2, 4.5, 149.5), (9.0, 10.5, 145)], (3.4, 3.4, 3.4, 3.0, 2.2), "Yoke"))], "Yoke", cell=0.6, smooth=4, triangles=1600)
    # 銀の肩当て: 重ねた3枚の板と鋲
    pads = []
    for i, (t, size) in enumerate(((0.02, 14.2), (0.2, 12.8), (0.36, 11.4))):
        center = toward(shoulder, elbow, t)
        dome = a.ball((center[0] + 1.0, center[1], center[2] + 1.2), (size, size * 1.04, size * 0.96), "Metal", 24)
        dome.cut(a.box((0, 0, -30), (80, 80, 40), "Black").moved((center[0] - 9, 0, center[2] + 10 - i * 1.5))).cut(a.box((center[0] - 28, 0, center[2]), (40, 80, 80), "Black"))
        pads.append(dome)
    top = toward(shoulder, elbow, 0.02)
    studs = [a.ball((top[0] + 3.0, top[1] + y, top[2] + 13.6), 1.5, "Black", 12) for y in (-5.0, 0.0, 5.0)]
    # 太い銀の腕: 黒い関節の上に、削り出した外装
    start, stop = toward(elbow, hand, 0.14), toward(elbow, hand, 0.9)
    fore = a.blend([a.limb(start, toward(elbow, hand, 0.45), 9.4, 10.2, "Metal", 20), a.limb(toward(elbow, hand, 0.45), stop, 10.2, 7.6, "Metal", 20)], "Metal", cell=0.6, smooth=4, triangles=2400)
    bands = [a.ring(toward(elbow, hand, t), low, r, w, s, 28) for t, r, w, s in ((0.14, 9.0, 1.5, "Black"), (0.34, 10.0, 0.6, "Light"), (0.6, 9.4, 0.8, "Black"), (0.88, 7.5, 1.3, "Black"))]
    joint = a.ball(elbow, 8.8, "Black", 20)
    bolt = a.tube((elbow[0], elbow[1] - 8.2, elbow[2]), 2.6, 3.6, "Metal", axis="y", sides=18, bevel=0.5)
    cuff = a.ring(toward(shoulder, elbow, 0.78), up, 8.9, 1.5, "Yoke", 24).on("upperarm_l")
    # 胸の帯と、背中の板
    strap = a.pipe([(-13, 13.0, 141), (-6, 17.2, 131), (2, 18.6, 120), (10, 18.0, 109), (17, 13.5, 100)], 1.7, "Black", 8)
    buckle = a.box((-2, 18.8, 125.5), (6.5, 2.6, 5.5), "Metal", bevel=0.6)
    back = a.box((0, -14.6, 130), (26, 4.6, 20), "Black", bevel=1.6)
    marks = [a.box((x, -17.0, 130 + y), (w, 0.7, 1.5), "Light") for x, y, w in ((0, 5, 18), (0, 0, 12), (0, -5, 6))]
    return [shirt, jacket, collar, *edges, *both([*(pad.on("upperarm_l") for pad in pads), *(stud.on("upperarm_l") for stud in studs), fore.on("lowerarm_l"), *(band.on("lowerarm_l") for band in bands), joint.on("lowerarm_l"), bolt.on("lowerarm_l"), cuff]), *(solid.on("spine_04") for solid in (strap, buckle, back, *marks))]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    trousers = a.blend(leg_parts(a, "Trousers", 1.22), "Trousers", cell=0.8, smooth=6, triangles=6500, folds=1.0)
    belt = oval(a, 94.5, 21.4, 16.6, 2.2, "Black", 1.8)
    plate = a.box((0, 18.6, 94.5), (11, 2.8, 7.2), "Metal", bevel=0.9)
    light = a.box((0, 20.1, 94.5), (6.5, 0.5, 1.2), "Light")
    guard = a.blend([a.ball((knee[0] + 0.3, knee[1] + 4.6, knee[2] + 1.5), (8.6, 6.6, 10.5), "Metal")], "Metal", cell=0.7, smooth=2, triangles=900).cut(a.box((knee[0], knee[1] - 4, knee[2]), (40, 14, 40), "Black"))
    rim = a.ring((knee[0] + 0.3, knee[1] + 4.0, knee[2] + 1.5), (0, 1, 0), 8.4, 0.9, "Black", 24, 1.2)
    clasps = [a.ring((ankle[0], ankle[1] - 1.5, z), (0, 0, 1), 8.4, 1.0, "Metal", 20) for z in (13, 19.5)]
    cap = a.ball((16.4, 19.5, 4.6), (8.2, 7.4, 6.0), "Metal", 20).cut(a.box((16, 10.5, 5), (40, 12, 30), "Black")).cut(a.box((16, 10, -8.4), (60, 80, 20), "Black"))
    return [trousers, belt, *both([*boots(a, "Black", "Yoke", 1.14), *clasps, cap.on("ball_l"), guard.on("calf_l"), rim.on("calf_l")]), plate.on("pelvis"), light.on("pelvis")]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [a.limb(start, stop, 5.0, 8.2, "Metal", 16), a.ring(toward(start, stop, 0.04), along, 4.9, 1.2, "Black", 16), a.ring(toward(start, stop, 0.2), along, 5.7, 0.45, "Light", 16), a.ring(toward(start, stop, 0.34), along, 6.1, 0.7, "Black", 16), a.ring(toward(start, stop, 0.4), along, 6.3, 0.35, "Black", 16)]


def knuckles(a):
    return [a.box((1.9, 0, 3.6), (4.2, 9.4, 1.9), "Metal", bevel=0.6), *(a.ball((2.4, -3.2 + i * 2.1, 4.5), 0.95, "Metal", 12) for i in range(4))]


def build(a):
    hands = [glove(a, "l", "Black", 1.2), glove(a, "r", "Black", 1.2)]
    return {"Body": [*head(a), *upper(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 1.12)}
