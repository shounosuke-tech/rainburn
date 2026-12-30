"""ディーラー (武器商人) の体。x 左、y 前、z 上 (cm)。

見分ける形: つばの広い帽子、口を覆う布と片目の照準器、胸で交わる弾帯、銃身が何本も突き出た背負い箱。
"""
import math

from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    skull = a.blend([a.ball((0, 1.6, 170.4), (9.2, 10.6, 10.8), "Black"), a.ball((0, 5.4, 163.2), (7.2, 7.4, 6.6), "Black"), a.limb((0, -1, 151), (0, 1, 163), 6.4, 6.4, "Black")], "Black", cell=0.6, smooth=8, triangles=1500)
    # 鼻から下を覆う布
    cloth = a.blend([a.ball((0, 6.4, 163.6), (8.4, 7.8, 6.8), "Shirt"), a.limb((0, 11.6, 162), (0, 10.0, 153.6), 4.6, 1.2, "Shirt"), *both([a.limb((6.5, 7.0, 165), (9.4, -2.0, 167.5), 3.0, 2.2, "Shirt")])], "Shirt", cell=0.5, smooth=4, triangles=2200, folds=0.7)
    # 右目は細い光、左目は筒の照準器
    eye = a.box((-4.2, 11.6, 170.8), (5.2, 1.2, 1.5), "Light", bevel=0.3)
    scope = [a.tube((4.2, 12.0, 170.8), 6.4, 3.3, "Brass", axis="y", sides=24, bevel=0.6), a.tube((4.2, 15.0, 170.8), 1.2, 2.5, "Light", axis="y", sides=22, bevel=0.3), a.ring((4.2, 14.6, 170.8), (0, 1, 0), 3.2, 0.6, "Metal", 24)]
    strap = a.pipe([(7.6, 9.0, 171), (10.0, 1.0, 171.6), (7.8, -7.5, 172), (0, -10.8, 172.2), (-7.8, -7.5, 172), (-10.0, 1.0, 171.6), (-7.0, 9.2, 171)], 0.9, "Black", 8)
    # つばの広い帽子。左右が少し上がる
    rim = [(math.cos(i * math.tau / 40) * 16.6, 0.8 + math.sin(i * math.tau / 40) * 17.2, 176.4 + 2.6 * math.cos(i * math.tau / 40) ** 2 - 0.8 * max(math.sin(i * math.tau / 40), 0)) for i in range(41)]
    brim = a.blend([a.ball((0, 0.8, 177.2), (17.2, 17.8, 1.7), "Hat", 40), a.pipe(rim, 1.2, "Hat", 10)], "Hat", cell=0.5, smooth=5, triangles=3600)
    crown = a.blend([a.ball((0, -0.2, 180.2), (10.8, 12.0, 8.6), "Hat"), a.limb((0, 5, 184.4), (0, -6, 185.2), 6.0, 5.6, "Hat")], "Hat", cell=0.5, smooth=4, triangles=1800, folds=0.3)
    crown.cut(a.limb((0, 9, 190.6), (0, -9, 191.6), 3.4, 3.0, "Hat", 14))
    band = a.pipe([(math.cos(i * math.tau / 32) * 10.9, -0.2 + math.sin(i * math.tau / 32) * 12.1, 179.0) for i in range(33)], 0.9, "Light", 8)
    shell = [a.tube((9.4, 6.2, 181.4), 5.0, 1.0, "Brass", axis="z", sides=12, bevel=0.2)]
    return [solid.on("head") for solid in (skull, cloth, eye, *scope, strap, brim, crown, band, *shell)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    shirt = a.blend(torso_parts(a, "Shirt", 0.98, 91), "Shirt", cell=0.85, smooth=7, triangles=4000, folds=0.6).cut(a.box((0, 0, 72), (80, 80, 48), "Black"))
    coat = a.blend([*torso_parts(a, "Coat", 1.1, 91), *arm_parts(a, "Coat", 1.05)], "Coat", cell=0.75, smooth=7, triangles=10500, folds=0.9)
    coat.cut(a.box((0, 0, 73), (80, 80, 28), "Black")).cut(a.box((0, 24, 112), (15.0, 40, 90), "Black")).cut(a.ball((0, 17, 146), (12.0, 17, 16), "Black", 22))
    collar = a.blend(both(chain(a, [(0, -11.0, 155.5), (7.4, -9.0, 156.4), (11.6, -2.5, 155.0), (11.4, 5.5, 150.2), (9.4, 11.4, 143.0)], (3.0, 3.2, 3.2, 3.0, 2.2), "Coat")), "Coat", cell=0.55, smooth=3, triangles=1700)
    # 胸で交わる2本の弾帯
    belts = []
    for side in (1, -1):
        points = [(side * 13.5, 9.5, 145), (side * 8.0, 15.2, 135), (0, 17.6, 125.5), (side * -8.0, 17.8, 115.5), (side * -15.0, 14.0, 105)]
        belts.append(a.pipe(points, 1.7, "Black", 10))
        for start, stop in zip(points, points[1:]):
            for t in (0.15, 0.4, 0.65, 0.9):
                spot = toward(start, stop, t)
                belts.append(a.tube((spot[0], spot[1] + 1.6, spot[2]), 5.0, 0.95, "Brass", axis="z", sides=12, bevel=0.25))
    badge = [a.tube((0, 19.6, 125.5), 1.8, 3.6, "Metal", axis="y", sides=22, bevel=0.5), a.tube((0, 20.6, 125.5), 0.8, 2.2, "Light", axis="y", sides=18)]
    patch = [a.ring(toward(shoulder, elbow, 0.5), up, 8.6, 1.0, "Light", 24).on("upperarm_l"), a.ring(toward(shoulder, elbow, 0.62), up, 8.2, 0.6, "Black", 24).on("upperarm_l")]
    cuffs = [a.ring(toward(elbow, hand, 0.8), low, 6.6, 1.7, "Coat", 22).on("lowerarm_l"), a.ring(toward(elbow, hand, 0.7), low, 6.6, 0.5, "Brass", 22).on("lowerarm_l")]
    return [shirt, coat, collar, *both([*patch, *cuffs]), *(solid.on("spine_04") for solid in (*belts, *badge))]


def skirt(a):
    side = a.blend([a.limb((8.0, 1.0, 94), (12.4, -1.0, 58), 12.6, 14.0, "Coat", 20), a.limb((7.0, -1.5, 92), (11.0, -5.0, 57), 11.0, 12.4, "Coat", 20)], "Coat", cell=0.8, smooth=5, triangles=3400, folds=1.1)
    side.cut(a.box((0, 0, 41), (90, 90, 26), "Black")).cut(a.box((-19.2, 0, 70), (40, 80, 100), "Black")).cut(a.limb((12.2, 0.8, 46), (11.4, 1.0, 72), 11.8, 9.8, "Black", 18)).cut(a.box((0, 18, 56), (17, 30, 64), "Black"))
    return both([side.on("thigh_l"), a.box((21.4, 2.0, 78), (5.0, 12, 12), "Coat", bevel=1.1).on("thigh_l")])


def pack(a):
    """売り物を詰めた箱。銃身と銃床が上へ突き出る。"""
    box = a.box((0, -20.0, 124), (30, 12.5, 32), "Hat", bevel=1.6)
    frame = [a.box((0, -20.0, z), (31.4, 13.8, 2.6), "Metal", bevel=0.5) for z in (111, 137)]
    lock = [a.box((0, -27.2, 125), (8, 2.0, 9), "Brass", bevel=0.6), a.box((0, -28.4, 126), (4.0, 0.6, 1.4), "Light")]
    barrels = []
    for x, y, tall, radius, slot in ((-11.0, -18, 24, 1.3, "Metal"), (-6.4, -21, 32, 1.7, "Black"), (-1.4, -18, 20, 1.2, "Metal"), (4.0, -21, 27, 2.6, "Black")):
        barrels += [a.tube((x, y, 139 + tall / 2), tall, radius, slot, axis="z", sides=16, bevel=0.25), a.tube((x, y, 139 + tall), 3.4, radius + 0.7, "Metal", axis="z", sides=16, bevel=0.3)]
    stock = a.box((10.4, -20, 147), (3.6, 9.0, 17), "Shirt", bevel=1.2)
    straps = both([a.pipe([(10.5, -13, 143), (11.0, -5, 154.0), (11.6, 4, 151.5), (13.6, 11.4, 141), (15.6, 11.0, 128), (17.0, 6, 114), (13, -12, 112)], 1.4, "Black", 8)])
    return [*(solid.on("spine_04") for solid in (box, *frame, *lock, *barrels, stock)), *straps]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    legs = a.blend(leg_parts(a, "Black", 1.0), "Black", cell=0.75, smooth=6, triangles=6000, folds=0.9)
    belt = oval(a, 97.5, 17.0, 13.8, 2.0, "Hat", 2.0)
    buckle = a.box((0, 16.6, 97.5), (8.4, 2.2, 6.0), "Brass", bevel=0.7).on("pelvis")
    shin = [a.box((knee[0] + 0.3, knee[1] + 7.2, knee[2] + 0.5), (10.4, 3.6, 12.0), "Hat", bevel=1.5).on("calf_l")]
    clasps = [a.ring((ankle[0], ankle[1] - 1.5, z), (0, 0, 1), 7.4, 0.9, "Brass", 18) for z in (14, 22)]
    return [legs, belt, buckle, *both([*shin, *clasps, *boots(a, "Hat", "Black", 1.04)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [a.limb(start, stop, 4.6, 7.2, "Coat", 16), a.ring(toward(start, stop, 0.06), along, 4.8, 1.3, "Coat", 16), a.ring(toward(start, stop, 0.17), along, 5.2, 0.45, "Brass", 16), a.ring(toward(start, stop, 0.34), along, 5.8, 0.8, "Light", 16)]


def knuckles(a):
    return [a.box((0.8, 0, 3.4), (4.0, 7.2, 1.0), "Hat", bevel=0.4), *(a.ball((2.0, -3.0 + i * 2.0, 3.9), 0.8, "Brass", 12) for i in range(4))]


def build(a):
    hands = [glove(a, "l", "Black", 1.02), glove(a, "r", "Black", 1.02)]
    return {"Body": [*head(a), *upper(a), *skirt(a), *pack(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 1.02)}
