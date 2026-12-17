"""バイパー (刀使い) の体。x 左、y 前、z 上 (cm)。

見分ける形: 細い体、裾の割れた長い上着、光る黄のマスクとマフラー、背中に斜めの刀、後ろで束ねた髪。
"""
from art_people import arm_parts, arms, boots, both, chain, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    skull = a.blend([a.ball((0, 1.6, 171.0), (9.0, 10.6, 11.2), "Black"), a.ball((0, 5.2, 163.2), (6.6, 7.2, 6.4), "Black"), a.limb((0, -1, 151), (0, 1, 163), 5.6, 5.6, "Black")], "Black", cell=0.6, smooth=8, triangles=1500)
    # 鼻から下を覆う、とがったマスク
    mask = a.blend([a.ball((0, 6.6, 163.6), (7.8, 7.6, 6.6), "Plate"), a.limb((0, 10.0, 167.0), (0, 14.2, 160.5), 3.2, 1.6, "Plate"), *both([a.limb((5.6, 8.6, 165.6), (9.6, 0.0, 170.0), 3.0, 1.6, "Plate")])], "Plate", cell=0.5, smooth=4, triangles=1800)
    fangs = both([a.pipe([(2.0, 14.6, 165.6), (3.4, 13.8, 161.6), (2.4, 12.8, 158.0)], 0.65, "Light", 8), a.pipe([(5.4, 12.6, 166.2), (6.2, 11.6, 162.4), (5.0, 10.6, 158.8)], 0.6, "Light", 8)])
    # 細くつり上がった目
    eyes = both([a.pipe([(1.6, 12.4, 170.4), (4.6, 11.6, 171.6), (8.4, 8.0, 174.2)], 1.15, "Light", 10, 0.5)])
    brow = a.blend([a.limb((0, 11.8, 172.6), (7.4, 8.8, 176.4), 1.7, 1.3, "Plate"), a.limb((0, 11.8, 172.6), (-7.4, 8.8, 176.4), 1.7, 1.3, "Plate"), a.limb((0, 11.4, 173), (0, 8.6, 180.8), 1.9, 1.2, "Plate")], "Plate", cell=0.4, smooth=3, triangles=800)
    tail = chain(a, [(0, -14.5, 181), (0.5, -20.5, 178), (1.0, -23.5, 169), (0.4, -22.5, 158), (0, -24.5, 148)], (4.0, 4.4, 4.0, 2.9, 0.8), "Hair")
    hair = a.blend([
        a.ball((0, -1.4, 173.6), (10.4, 11.4, 10.8), "Hair"), a.limb((0, -9.5, 178), (0, -14.5, 181), 4.2, 3.6, "Hair"), *tail,
        a.limb((5, 8.0, 180), (9.6, 10.5, 171), 2.6, 0.7, "Hair"), a.limb((-5, 8.0, 180), (-9.2, 10.8, 173), 2.6, 0.7, "Hair")], "Hair", cell=0.55, smooth=4, triangles=2800, folds=0.3)
    hair.cut(a.ball((0, 13.2, 168), (8.8, 8.6, 10.2), "Hair", 22))
    tie = a.ring((0, -14.0, 180.8), (0, -1, 0.5), 3.8, 0.9, "Light", 20)
    return [solid.on("head") for solid in (skull, mask, *fangs, *eyes, brow, hair, tie)]


def scarf(a):
    """首に2重に巻き、後ろへ2本垂らす。"""
    wraps = [
        *both(chain(a, [(0, -8.6, 154.6), (6.6, -6.6, 154.8), (9.4, -0.5, 154.0), (7.4, 6.2, 152.0), (0, 9.4, 150.2)], (3.8, 3.8, 3.6, 3.6, 3.8), "Scarf")),
        *both(chain(a, [(0, -9.2, 149.4), (8.0, -6.4, 149.6), (11.2, 0, 148.6), (8.0, 8.2, 146.6), (0, 11.6, 144.8)], (3.6, 3.8, 3.6, 3.4, 3.6), "Scarf"))]
    ring = a.blend(wraps, "Scarf", cell=0.55, smooth=4, triangles=2600, folds=0.5)
    tails = [a.blend(chain(a, points, sizes, "Scarf"), "Scarf", cell=0.55, smooth=3, triangles=1300, folds=0.5) for points, sizes in (
        ([(4, -11, 149), (7.5, -19, 143), (10.5, -22.5, 132), (12.0, -22.0, 118), (14.5, -25.0, 104)], (3.2, 3.4, 3.6, 3.4, 1.4)),
        ([(0, -11, 148), (1.5, -19.5, 139), (2.0, -21.5, 128), (4.5, -22.5, 117)], (2.8, 3.0, 3.0, 1.2)))]
    hems = [a.ring((13.2, -23.4, 110), (0.16, -0.2, -0.96), 2.9, 0.5, "Light", 16), a.ring((3.6, -22.1, 121), (0.2, -0.1, -0.97), 2.4, 0.45, "Light", 16)]
    return [ring, *(solid.on("spine_04") for solid in (*tails, *hems))]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    coat = a.blend([*torso_parts(a, "Coat", 0.86, 92), *arm_parts(a, "Coat", 0.88)], "Coat", cell=0.75, smooth=7, triangles=9500, folds=0.8)
    coat.cut(a.box((0, 0, 73), (80, 80, 28), "Lining"))
    edge = a.pipe([(5.0, 10.0, 146), (3.0, 12.8, 136), (-2.0, 13.8, 122), (-4.6, 14.0, 110), (-5.0, 15.0, 98), (-5.0, 15.2, 88)], 0.75, "Light", 8)
    buttons = [a.tube((x, 14.0 + y, z), 1.6, 1.1, "Metal", axis="y", sides=14, bevel=0.25) for x, y, z in ((-7.6, -1.6, 131), (-8.8, -1.4, 122), (-9.2, -0.8, 113))]
    plates = []
    for t, size in ((0.04, 9.4), (0.22, 8.6)):
        center = toward(shoulder, elbow, t)
        plates.append(a.ball((center[0] + 0.6, center[1], center[2] + 0.8), (size, size, size * 0.95), "Plate", 22).cut(a.box((center[0] - 5, center[1], center[2] - 13.0), (40, 40, 22), "Plate")).cut(a.box((center[0] - 18, 0, center[2]), (26, 60, 60), "Plate")))
    guards = [
        a.limb(toward(elbow, hand, 0.3), toward(elbow, hand, 0.78), 6.9, 5.9, "Plate", 18), a.ring(toward(elbow, hand, 0.32), low, 6.8, 0.7, "Metal", 22),
        a.ring(toward(elbow, hand, 0.54), low, 6.6, 0.45, "Light", 22), a.ring(toward(elbow, hand, 0.78), low, 6.0, 0.7, "Metal", 22)]
    return [coat, edge, *both([*(p.on("upperarm_l") for p in plates), *(g.on("lowerarm_l") for g in guards), a.ring(toward(shoulder, elbow, 0.62), up, 6.2, 0.6, "Lining", 20).on("upperarm_l")]), *(b.on("spine_04") for b in buttons)]


def skirt(a):
    """腰から下の裾。前と後ろを割り、腿に付けて脚と一緒に開く。"""
    side = a.blend([a.limb((7.0, 1.2, 94), (11.4, -1.6, 44), 11.4, 13.2, "Coat", 20), a.limb((6.0, -2.0, 92), (10.0, -8.0, 42), 10.0, 11.0, "Coat", 20)], "Coat", cell=0.8, smooth=5, triangles=3600, folds=1.1)
    side.cut(a.box((0, 0, 30), (90, 90, 26), "Lining")).cut(a.box((-19.4, 0, 70), (40, 80, 120), "Lining")).cut(a.limb((11.6, 0.4, 30), (11.0, 0.6, 70), 11.4, 9.0, "Lining", 18))
    # 前の真ん中を広く開ける
    side.cut(a.box((0, 18, 46), (22, 34, 80), "Lining"))
    hem = [a.pipe([(x, y, 44.6) for x, y in points], 0.7, "Light", 8) for points in [[(2.6, -18.6), (8.0, -19.4), (14.0, -18.6), (19.6, -14.0), (23.4, -7.0)]]]
    return both([side.on("thigh_l"), *(h.on("thigh_l") for h in hem)])


def sword(a):
    """背中の刀。右肩から左の腰へ斜めに。"""
    low, high, top = (13, -17.0, 99), (-13.5, -17.0, 154), (-22.5, -17.0, 172.7)
    sheath = a.pipe([low, high], 2.5, "Black", 14)
    caps = [a.ring(toward(low, high, t), way(low, high), 2.5, w, s, 18) for t, w, s in ((0.01, 0.8, "Metal"), (0.3, 0.5, "Light"), (0.36, 0.5, "Light"), (0.7, 0.9, "Metal"), (0.98, 0.9, "Metal"))]
    guard = a.ring(high, way(low, high), 3.2, 1.2, "Light", 22)
    hilt = a.pipe([high, top], 1.7, "Coat", 12)
    wraps = [a.ring(toward(high, top, 0.15 + i * 0.17), way(high, top), 1.6, 0.5, "Scarf", 14) for i in range(5)]
    mount = a.box((0, -14.0, 126.5), (13, 6.0, 9), "Black", bevel=1.2)
    return [solid.on("spine_04") for solid in (sheath, *caps, guard, hilt, *wraps, a.ball(top, 2.1, "Metal", 14), mount)]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    legs = a.blend(leg_parts(a, "Black", 0.84), "Black", cell=0.75, smooth=6, triangles=5500, folds=0.7)
    belt = oval(a, 98.0, 16.6, 13.6, 1.9, "Lining", 1.8)
    buckle = a.box((0, 16.0, 98.0), (7.4, 2.0, 5.0), "Metal", bevel=0.6).on("pelvis")
    shin = a.blend([a.limb((knee[0] + 0.2, knee[1] + 3.0, 45), (ankle[0], ankle[1] + 2.6, 20), 6.0, 5.2, "Plate")], "Plate", cell=0.6, smooth=2, triangles=900).cut(a.box((15, -12, 30), (40, 22, 70), "Plate")).on("calf_l")
    line = a.pipe([(knee[0] + 0.2, knee[1] + 9.0, 44), (ankle[0], ankle[1] + 7.9, 22)], 0.5, "Light", 8).on("calf_l")
    wraps = [a.ring((ankle[0], ankle[1] - 1.2, z), (0, 0, 1), 6.6, 0.9, "Lining", 18) for z in (13, 17.5)]
    return [legs, belt, buckle, *both([shin, line, *wraps, *boots(a, "Black", "Plate", 0.92, 22)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [
        a.limb(start, stop, 4.2, 6.2, "Coat", 16), a.limb(toward(start, stop, 0.14), toward(start, stop, 0.6), 4.9, 5.9, "Plate", 16), a.ring(toward(start, stop, 0.1), along, 4.6, 0.8, "Metal", 16),
        a.ring(toward(start, stop, 0.3), along, 5.3, 0.4, "Light", 16), a.ring(toward(start, stop, 0.64), along, 5.8, 0.8, "Metal", 16)]


def knuckles(a):
    return [a.box((1.2, 0, 3.4), (4.6, 7.6, 1.2), "Plate", bevel=0.4), a.box((0.6, 0, 4.0), (3.0, 0.7, 0.4), "Light")]


def build(a):
    hands = [glove(a, "l", "Black", 0.92), glove(a, "r", "Black", 0.92)]
    return {"Body": [*head(a), *scarf(a), *upper(a), *skirt(a), *sword(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 0.95)}
