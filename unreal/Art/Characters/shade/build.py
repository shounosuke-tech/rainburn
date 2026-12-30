"""シェイド (密偵) の体。x 左、y 前、z 上 (cm)。

見分ける形: 先のとがった頭巾、縦に3つ並んだ光る目、片方の肩だけを覆う外套、体に沿う光る線。
"""
from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    face = a.blend([a.ball((0, 2.2, 170.2), (8.8, 9.8, 11.0), "Suit"), a.ball((0, 5.0, 163.4), (6.6, 6.8, 6.4), "Suit"), a.limb((0, -1, 151), (0, 1, 163), 5.6, 5.6, "Suit")], "Suit", cell=0.6, smooth=8, triangles=1400)
    mask = a.blend([a.ball((0, 7.2, 167.4), (6.8, 6.4, 10.4), "Plate"), a.limb((0, 12.6, 172), (0, 11.6, 159.6), 2.2, 1.6, "Plate")], "Plate", cell=0.5, smooth=4, triangles=1500)
    # 縦に3つの目。大、中、小
    eyes = []
    for z, r, y in ((173.0, 2.5, 13.2), (167.6, 1.7, 14.2), (163.6, 1.1, 13.6)):
        eyes += [a.tube((0, y, z), 2.4, r + 0.8, "Metal", axis="y", sides=20, bevel=0.35), a.tube((0, y + 0.9, z), 1.4, r, "Light", axis="y", sides=20, bevel=0.25)]
    # 頭巾: 前へかぶさり、後ろへとがる
    hood = a.blend([
        a.ball((0, -0.8, 172.6), (12.4, 12.8, 12.6), "Cloak"), a.ball((0, -1.6, 164.0), (11.8, 10.8, 9.0), "Cloak"), a.limb((0, -1, 176), (0, -16.0, 184.5), 9.4, 1.0, "Cloak", 24),
        a.limb((0, 1.0, 175.5), (0, 14.6, 180.0), 10.6, 1.0, "Cloak", 24)], "Cloak", cell=0.55, smooth=9, triangles=4000, folds=0.7)
    hood.cut(a.ball((0, 12.4, 167.6), (8.8, 12.4, 12.4), "Lining", 28))
    edge = a.pipe([(0, 11.6, 179.4), (6.0, 9.8, 176.6), (8.6, 7.6, 170.0), (8.0, 6.6, 162.6)], 0.5, "Light", 8)
    return [solid.on("head") for solid in (face, mask, *eyes, hood, edge, edge.mirrored())]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    suit = a.blend([*torso_parts(a, "Suit", 0.84, 91), *arm_parts(a, "Suit", 0.84)], "Suit", cell=0.75, smooth=7, triangles=9000, folds=0.5)
    neck = a.blend([*both(chain(a, [(0, -10.5, 154), (7.4, -8.0, 154.4), (10.4, -1.0, 152.6), (8.0, 7.0, 149.0), (0, 11.4, 144.6)], (4.0, 4.0, 3.8, 3.6, 3.4), "Cloak"))], "Cloak", cell=0.55, smooth=4, triangles=2200, folds=0.6)
    # 胸の板と、体に沿って下りる光
    plate = a.blend([a.ball((0, 7.8, 133), (12.8, 6.0, 10.5), "Plate")], "Plate", cell=0.6, smooth=2, triangles=1500)
    veins = both([a.pipe([(5.2, 13.4, 138.5), (6.6, 13.8, 131.0), (4.0, 14.4, 124.0), (5.4, 15.0, 114.0), (4.6, 15.4, 103.0)], 0.5, "Light", 8)])
    # 左の肩だけを覆う外套
    drape = a.blend([
        a.ball((shoulder[0] - 1.0, shoulder[1] - 0.5, shoulder[2] + 0.5), (12.6, 12.4, 10.6), "Cloak"), a.limb((3, -4.0, 149), shoulder, 7.0, 9.0, "Cloak"),
        a.limb((shoulder[0] + 1.0, shoulder[1] - 2.0, shoulder[2] - 2), toward(shoulder, elbow, 0.86), 11.4, 10.8, "Cloak")], "Cloak", cell=0.65, smooth=5, triangles=3400, folds=1.1)
    trim = a.ring(toward(shoulder, elbow, 0.9), up, 10.6, 0.6, "Light", 26)
    # 右の肩は細い板だけ
    top = toward(shoulder, elbow, 0.08)
    slim = a.ball((top[0] + 0.6, top[1], top[2] + 0.8), (9.0, 9.0, 8.4), "Plate", 22).cut(a.box((top[0] - 5, top[1], top[2] - 12.0), (40, 40, 22), "Plate")).cut(a.box((top[0] - 18, 0, top[2]), (26, 60, 60), "Plate")).mirrored()
    guards = [a.limb(toward(elbow, hand, 0.3), toward(elbow, hand, 0.8), 6.5, 5.6, "Plate", 18), a.ring(toward(elbow, hand, 0.4), low, 6.4, 0.45, "Light", 22), a.ring(toward(elbow, hand, 0.8), low, 5.8, 0.7, "Metal", 22)]
    return [suit, neck, *veins, drape.on("upperarm_l"), trim.on("upperarm_l"), slim.on("upperarm_r"), *both([g.on("lowerarm_l") for g in guards]), plate.on("spine_04")]


def back(a):
    """姿を消す装置と、左の背へ垂れる外套。"""
    tail = a.blend([a.limb((9, -12, 147), (13, -17.5, 118), 9.0, 10.0, "Cloak"), a.limb((13, -17.5, 118), (14.5, -20.0, 92), 10.0, 6.0, "Cloak"), a.limb((2, -12, 147), (3.5, -16.5, 114), 7.0, 5.0, "Cloak")], "Cloak", cell=0.75, smooth=5, triangles=3000, folds=1.1)
    tail.cut(a.box((10, -2.6, 116), (60, 18, 90), "Lining"))
    unit = [a.box((-7.5, -15.0, 128), (11, 6.0, 21), "Plate", bevel=1.6), *(a.box((-7.5, -18.2, 121 + i * 4.6), (7.0, 0.7, 1.4), "Light") for i in range(4))]
    return [solid.on("spine_04") for solid in (tail, *unit)]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    legs = a.blend(leg_parts(a, "Suit", 0.84), "Suit", cell=0.75, smooth=6, triangles=5500, folds=0.6)
    belt = oval(a, 97.0, 16.2, 13.4, 1.8, "Lining", 1.8)
    buckle = a.box((0, 15.6, 97.0), (6.0, 2.0, 5.0), "Metal", bevel=0.6).on("pelvis")
    pouch = a.box((16.5, 2.0, 86.0), (5.0, 11.0, 13.0), "Lining", bevel=1.3).on("thigh_l")
    shin = a.blend([a.limb((knee[0] + 0.2, knee[1] + 3.0, 45), (ankle[0], ankle[1] + 2.6, 18), 5.9, 5.1, "Plate")], "Plate", cell=0.6, smooth=2, triangles=900).cut(a.box((15, -12, 30), (40, 22, 70), "Plate")).on("calf_l")
    line = a.pipe([(knee[0] + 0.2, knee[1] + 8.8, 44), (ankle[0], ankle[1] + 7.7, 20)], 0.5, "Light", 8).on("calf_l")
    wraps = [a.ring((ankle[0], ankle[1] - 1.2, z), (0, 0, 1), 6.6, 0.8, "Lining", 18) for z in (12, 16)]
    return [legs, belt, buckle, *both([pouch, shin, line, *wraps, *boots(a, "Suit", "Plate", 0.92, 22)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [a.limb(start, stop, 4.2, 6.0, "Suit", 16), a.limb(toward(start, stop, 0.12), toward(start, stop, 0.55), 4.8, 5.7, "Plate", 16), a.ring(toward(start, stop, 0.24), along, 5.1, 0.45, "Light", 16), a.ring(toward(start, stop, 0.6), along, 5.7, 1.0, "Cloak", 16)]


def knuckles(a):
    return [a.box((1.2, 0, 3.4), (4.4, 7.4, 1.1), "Plate", bevel=0.4), a.box((0.6, 0, 4.0), (0.7, 5.0, 0.4), "Light")]


def build(a):
    hands = [glove(a, "l", "Suit", 0.92), glove(a, "r", "Suit", 0.92)]
    return {"Body": [*head(a), *upper(a), *back(a), *lower(a), *hands], **arms(a, "Suit", sleeve, knuckles, 0.95)}
