"""アンドロイド (警備ロボ) の体。x 左、y 前、z 上 (cm)。

見分ける形: 小さくなめらかな頭に橙の一本線、黒い関節の上に浮いた銀の外装、細い腰。
"""
from art_people import arm_parts, arms, boots, both, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    skull = a.blend([a.ball((0, 0.8, 171.5), (8.4, 10.4, 10.6), "Shell"), a.ball((0, 4.6, 164.0), (6.4, 7.0, 6.4), "Shell")], "Shell", cell=0.5, smooth=8, triangles=1800)
    skull.cut(a.box((0, 13.5, 171.2), (30, 14, 4.6), "Joint"))
    # 一本線の目: 奥まった黒い帯の中で光る
    inner = a.ball((0, 0.6, 171.2), (7.9, 9.6, 8.0), "Joint", 20)
    eye = a.ball((0, 0.8, 171.2), (8.1, 10.0, 8.0), "Light", 20)
    eye.cut(a.box((0, 0, 181.9), (40, 40, 20), "Light")).cut(a.box((0, 0, 160.5), (40, 40, 20), "Light")).cut(a.box((0, -8.5, 171), (40, 28, 30), "Light"))
    ears = both([a.tube((8.2, -0.6, 170.0), 2.8, 3.4, "Dark", axis="x", sides=24, bevel=0.6), a.ring((9.7, -0.6, 170.0), (1, 0, 0), 2.0, 0.35, "Light", 20)])
    crest = a.box((0, -1.0, 180.4), (2.2, 15, 4.4), "Dark", bevel=0.7)
    seams = both([a.pipe([(3.2, 11.2, 167), (4.0, 10.4, 162.5), (3.0, 9.4, 158.2)], 0.4, "Dark", 8)])
    vents = [a.box((0, 11.2, 160.4 + i * 1.5), (3.6, 1.4, 0.6), "Dark") for i in range(3)]
    neck = [a.limb((0, -1.2, 151), (0, 0, 161), 4.6, 4.4, "Joint", 18), *(a.ring((0, -0.8 + i * 0.25, 153 + i * 2.6), (0, 0.1, 1), 4.7, 0.7, "Dark", 20) for i in range(3))]
    return [*(solid.on("head") for solid in (skull, inner, eye, *ears, crest, *seams, *vents)), *(solid.on("neck_01") for solid in neck)]


def frame(a):
    """外装の下の、曲がる黒い体。"""
    return a.blend([*torso_parts(a, "Joint", 0.74, 93), *arm_parts(a, "Joint", 0.7, 0.95), *leg_parts(a, "Joint", 0.74)], "Joint", cell=0.8, smooth=6, triangles=6500)


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    # 胸の外装: 左右2枚と、真ん中の光
    chest = a.blend([a.ball((0, 0.6, 135.5), (16.8, 13.8, 13.0), "Shell"), a.ball((0, 3.2, 128), (14.4, 12.4, 11.0), "Shell"), a.limb((-11, -1.5, 143.5), (11, -1.5, 143.5), 9.0, 9.0, "Shell")], "Shell", cell=0.7, smooth=8, triangles=3600)
    chest.cut(a.box((0, 15, 134), (1.3, 12, 40), "Dark")).cut(a.box((0, 0, 113), (60, 60, 11), "Dark")).cut(a.ball((0, 17.5, 134.5), (4.8, 6.5, 4.8), "Dark", 24))
    core = [a.tube((0, 12.2, 134.5), 2.0, 3.0, "Light", axis="y", sides=20, bevel=0.5), a.ring((0, 13.2, 134.5), (0, 1, 0), 4.2, 0.7, "Metal", 20)]
    lines = both([a.pipe([(4.6, 14.4, 130.0), (9.0, 13.0, 126.0), (14.2, 8.0, 125.0)], 0.5, "Dark", 8), a.box((8.8, 12.0, 139.0), (5.4, 2.2, 0.9), "Light")])
    collar = a.ring((0, -1.2, 150.8), (0, 0.12, 1), 8.4, 1.8, "Dark", 20)
    # 腹の輪
    ribs = [oval(a, z, w, d, 1.3, "Dark", 1.7).on(bone) for z, w, d, bone in ((116.5, 13.2, 12.4, "spine_03"), (111.8, 13.2, 12.3, "spine_03"), (107.1, 13.0, 12.0, "spine_02"), (102.4, 13.2, 12.0, "spine_01"))]
    back = [a.box((0, -13.5, 134), (13, 6.5, 20), "Dark", bevel=1.8), *(a.box((0, -17.0, 128 + i * 4.0), (8.0, 0.7, 1.4), "Light") for i in range(4)), *both([a.tube((9.4, -13.6, 136), 13, 2.5, "Metal", axis="z", sides=20, bevel=0.7)])]
    # 腕
    pad = a.ball((shoulder[0] + 1.6, shoulder[1], shoulder[2] + 1.4), (9.4, 9.2, 9.4), "Shell", 20)
    pad.cut(a.box((shoulder[0] - 14.5, 0, shoulder[2]), (20, 60, 60), "Dark")).cut(a.box((shoulder[0] + 2, 0, shoulder[2] - 12.5), (60, 60, 14), "Dark"))
    rim = a.ring((shoulder[0] + 2.0, shoulder[1], shoulder[2] - 4.6), (0, 0, 1), 8.0, 0.6, "Light", 20)
    plate = a.limb(toward(shoulder, elbow, 0.42), toward(shoulder, elbow, 0.72), 6.6, 6.2, "Shell", 22)
    joint = [a.ball(elbow, 6.4, "Dark", 20), a.tube(elbow, 14.0, 3.0, "Metal", axis="y", sides=20, bevel=0.6)]
    fore = a.blend([a.limb(toward(elbow, hand, 0.24), toward(elbow, hand, 0.5), 6.6, 7.2, "Shell", 20), a.limb(toward(elbow, hand, 0.5), toward(elbow, hand, 0.82), 7.2, 5.4, "Shell", 20)], "Shell", cell=0.55, smooth=4, triangles=1600)
    bands = [a.ring(toward(elbow, hand, t), low, r, w, s, 24) for t, r, w, s in ((0.2, 6.2, 0.8, "Dark"), (0.5, 7.0, 0.45, "Light"), (0.86, 5.2, 1.0, "Dark"))]
    arm = [*(s.on("upperarm_l") for s in (pad, rim, plate, a.ring(toward(shoulder, elbow, 0.76), up, 6.0, 0.8, "Dark", 22))), *(s.on("lowerarm_l") for s in (*joint, fore, *bands))]
    return [*ribs, collar, *both(arm), *(s.on("spine_04") for s in (chest, *core, *lines, *back))]


def lower(a):
    hip, knee, ankle = a.bone("thigh_l"), a.bone("calf_l"), a.bone("foot_l")
    pelvis = a.blend([a.ball((0, 1.6, 94), (15.4, 12.8, 8.4), "Shell"), a.limb((0, 4.5, 93), (0, 3.4, 86), 8.4, 6.4, "Shell")], "Shell", cell=0.6, smooth=5, triangles=1600).on("pelvis")
    belt = [a.box((0, 14.4, 96), (5.0, 2.2, 3.0), "Dark", bevel=0.5).on("pelvis"), a.box((0, 15.6, 96), (3.0, 0.5, 0.9), "Light").on("pelvis")]
    disc = [a.tube((hip[0] + 6.6, hip[1] + 0.5, hip[2] - 3), 3.0, 5.4, "Dark", axis="x", sides=20, bevel=0.8), a.ring((hip[0] + 8.1, hip[1] + 0.5, hip[2] - 3), (1, 0, 0), 3.4, 0.45, "Light", 22)]
    thigh = a.blend([a.limb(toward(hip, knee, 0.2), toward(hip, knee, 0.5), 8.6, 8.4, "Shell", 22), a.limb(toward(hip, knee, 0.5), toward(hip, knee, 0.8), 8.4, 6.8, "Shell", 22)], "Shell", cell=0.65, smooth=4, triangles=2000)
    thigh.cut(a.box((knee[0] + 3, knee[1] + 9.0, 72), (1.0, 6, 30), "Dark"))
    joint = [a.ball(knee, 7.0, "Dark", 20), a.tube(knee, 15.6, 3.4, "Metal", axis="x", sides=22, bevel=0.7)]
    cap = a.ball((knee[0], knee[1] + 4.0, knee[2] + 0.5), (5.8, 5.4, 7.4), "Shell", 22).cut(a.box((knee[0], knee[1] - 6, knee[2]), (40, 18, 40), "Dark"))
    low = toward(knee, ankle, 0.5)
    shin = a.blend([a.limb(toward(knee, ankle, 0.24), low, 7.4, 8.0, "Shell", 22), a.limb(low, toward(knee, ankle, 0.86), 7.6, 5.4, "Shell", 22), a.ball((low[0], low[1] - 2.6, low[2] + 5), (6.4, 7.0, 9.0), "Shell")], "Shell", cell=0.65, smooth=4, triangles=2200)
    stripe = a.pipe([(knee[0] + 0.6, knee[1] + 8.2, 37), (ankle[0] - 0.2, ankle[1] + 6.9, 20)], 0.55, "Light", 8)
    cuff = a.ring(toward(knee, ankle, 0.9), way(knee, ankle), 5.6, 1.0, "Dark", 22)
    toes = a.ball((15.8, 14.5, 5.4), (6.8, 10.5, 5.2), "Shell", 22).cut(a.box((16, 12, -8.0), (60, 80, 22), "Dark")).cut(a.box((16, 1.5, 5), (40, 8, 30), "Dark"))
    return [pelvis, *belt, *both([*(s.on("thigh_l") for s in (*disc, thigh)), *(s.on("calf_l") for s in (*joint, cap, shin, stripe, cuff)), *boots(a, "Joint", "Dark", 0.92, 16), toes.on("ball_l")])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [
        a.limb(start, stop, 3.6, 5.2, "Joint", 16), a.limb(toward(start, stop, 0.16), toward(start, stop, 0.34), 4.8, 6.0, "Shell", 16), a.limb(toward(start, stop, 0.34), stop, 6.0, 6.8, "Shell", 16),
        a.ring(toward(start, stop, 0.05), along, 4.2, 0.9, "Dark", 16), a.ring(toward(start, stop, 0.26), along, 5.7, 0.4, "Light", 16), a.ring(toward(start, stop, 0.36), along, 6.1, 0.35, "Dark", 16)]


def knuckles(a):
    return [a.box((-0.6, 0, 3.4), (4.4, 6.6, 1.5), "Shell", bevel=0.5), a.box((2.2, 0, 3.2), (2.0, 8.2, 1.2), "Shell", bevel=0.4), a.box((-0.6, 0, 4.2), (0.7, 4.6, 0.3), "Light")]


def build(a):
    hands = [glove(a, "l", "Joint", 0.95), glove(a, "r", "Joint", 0.95)]
    return {"Body": [*head(a), frame(a), *upper(a), *lower(a), *hands], **arms(a, "Joint", sleeve, knuckles)}
