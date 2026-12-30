"""クライオ (冷却技師) の体。x 左、y 前、z 上 (cm)。

見分ける形: 毛の縁の付いた丸い防寒の頭巾、横に広い光る面、段になった厚い上着、背中の斜めに開いた2本の冷却の筒。
"""
import math

from art_people import arms, boots, both, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    neck = a.limb((0, -1, 151), (0, 0, 163), 6.6, 7.0, "Black", 18)
    hood = a.blend([a.ball((0, -1.0, 171.5), (13.0, 12.6, 13.2), "Coat"), a.ball((0, -2.0, 163), (11.8, 10.4, 8.4), "Coat")], "Coat", cell=0.6, smooth=5, triangles=3200, folds=0.6)
    hood.cut(a.ball((0, 13.0, 169.6), (10.0, 10.5, 12.0), "Navy", 26))
    # 頭巾の口をふちどる毛
    ruff = []
    for i in range(22):
        t = i * math.tau / 22
        x, z = math.cos(t) * 10.4, 169.6 + math.sin(t) * 12.0
        ruff.append(a.ball((x, 8.2 - abs(math.sin(t)) * 1.6, z), (2.5 + 0.5 * (i % 2), 2.5, 2.5 + 0.5 * (i % 3 == 0)), "Fur", 12))
    fur = a.blend(ruff, "Fur", cell=0.5, smooth=2, triangles=3000, folds=0.8)
    # 横に広い面と、口元の丸い弁
    mask = a.blend([a.ball((0, 4.6, 169.4), (9.0, 8.6, 10.6), "Black")], "Black", cell=0.6, smooth=2, triangles=1200)
    glass = a.blend([a.limb((-5.4, 10.0, 172.4), (5.4, 10.0, 172.4), 3.4, 3.4, "Light", 18)], "Light", cell=0.4, smooth=2, triangles=900)
    frame = [a.pipe([(-8.4, 10.4, 172.4), (-6.2, 12.4, 176.2), (6.2, 12.4, 176.2), (8.4, 10.4, 172.4), (6.2, 12.4, 168.6), (-6.2, 12.4, 168.6), (-8.4, 10.4, 172.4)], 0.8, "Metal", 10)]
    valve = [a.tube((0, 12.4, 163.6), 3.6, 3.0, "Metal", axis="y", sides=20, bevel=0.5), a.tube((0, 14.2, 163.6), 0.8, 1.8, "Black", axis="y", sides=16)]
    hoses = both([a.pipe([(2.4, 12.6, 163.2), (6.6, 11.4, 160.4), (9.4, 5.0, 158.2)], 1.0, "Navy", 10)])
    return [solid.on("head") for solid in (neck, hood, fur, mask, glass, *frame, *valve, *hoses)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    # 段になった、ふくらんだ上着。袖も輪切りの段
    rolls = [a.ball((0, 1.0, z), (w, d, 6.2), "Coat") for z, w, d in ((143, 17.0, 12.6), (135, 19.6, 15.0), (126, 20.2, 15.8), (117, 19.8, 15.8), (108, 19.2, 15.4), (99, 18.8, 15.0))]
    puffs = both([a.limb((9, -2, 145), shoulder, 8.4, 9.6, "Coat"), *(a.ball(toward(shoulder, elbow, t), 9.6 - t, "Coat") for t in (0.1, 0.4, 0.7)), *(a.ball(toward(elbow, hand, t), 8.8 - t * 1.2, "Coat") for t in (0.02, 0.3, 0.58))])
    coat = a.blend([*rolls, *puffs], "Coat", cell=0.75, smooth=3, triangles=12000, folds=0.6)
    under = a.blend(torso_parts(a, "Navy", 0.95, 90), "Navy", cell=0.9, smooth=7, triangles=3000)
    zipper = [a.box((0, 16.6, 121), (3.6, 2.4, 44), "Navy", bevel=0.6), a.box((0, 18.0, 121), (0.9, 0.6, 42), "Light")]
    # 胸の計器
    dial = [a.tube((-9.6, 15.0, 133), 2.6, 4.2, "Metal", axis="y", sides=24, bevel=0.5), a.tube((-9.6, 16.2, 133), 1.0, 3.2, "Light", axis="y", sides=24), a.box((-9.2, 16.8, 133.8), (0.6, 0.6, 3.0), "Black")]
    straps = both([a.pipe([(10.0, -12, 146), (11.0, -4, 154.6), (11.8, 5, 152), (13.0, 13.4, 141), (14.0, 15.4, 128), (15.6, 13.0, 112)], 1.5, "Navy", 10)])
    clip = a.box((0, 18.6, 128), (12, 2.0, 4.0), "Navy", bevel=0.6)
    band = [a.ring(toward(shoulder, elbow, 0.55), up, 9.6, 0.9, "Light", 26).on("upperarm_l")]
    cuffs = [a.ring(toward(elbow, hand, 0.74), low, 6.8, 1.8, "Fur", 22).on("lowerarm_l"), a.limb(toward(elbow, hand, 0.76), toward(elbow, hand, 0.96), 5.6, 5.2, "Navy", 18).on("lowerarm_l")]
    return [under, coat, *straps, *both([*band, *cuffs]), *(solid.on("spine_04") for solid in (*zipper, *dial, clip))]


def pack(a):
    """斜めに開いた2本の筒。肩の上へ出る。"""
    case = a.box((0, -19.0, 126), (20, 9.0, 24), "Navy", bevel=2.0)
    fins = [a.box((0, -24.0, 118 + i * 3.4), (14, 3.0, 1.2), "Metal", bevel=0.3) for i in range(6)]
    tanks = []
    for side in (1, -1):
        low, high = (side * 9.0, -22.0, 112), (side * 17.5, -22.0, 158)
        along = way(low, high)
        tanks += [a.limb(low, high, 6.2, 6.2, "Coat", 24), a.limb(toward(low, high, 0.98), toward(low, high, 1.16), 3.0, 2.2, "Metal", 16)]
        tanks += [a.ring(toward(low, high, t), along, 6.2, w, s, 28) for t, w, s in ((0.08, 1.0, "Metal"), (0.36, 0.8, "Light"), (0.5, 0.8, "Light"), (0.64, 0.8, "Light"), (0.94, 1.0, "Metal"))]
        tanks.append(a.pipe([toward(low, high, 1.14), (side * 15.0, -16.0, 160), (side * 12.5, -9.0, 152)], 1.0, "Black", 10))
    return [solid.on("spine_04") for solid in (case, *fins, *tanks)]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    legs = a.blend(leg_parts(a, "Navy", 1.08), "Navy", cell=0.75, smooth=6, triangles=6500, folds=1.0)
    belt = oval(a, 94.5, 18.4, 14.8, 2.0, "Black", 1.8)
    buckle = a.box((0, 17.0, 94.5), (7.0, 2.2, 5.0), "Metal", bevel=0.6).on("pelvis")
    pocket = a.box((19.0, 2.0, 78), (5.0, 11.5, 13), "Navy", bevel=1.3).on("thigh_l")
    pad = a.box((knee[0] + 0.3, knee[1] + 7.6, knee[2] + 0.5), (11.0, 4.0, 13.0), "Coat", bevel=1.8).on("calf_l")
    fur = a.ring((ankle[0], ankle[1] - 1.4, 25), (0, 0, 1), 7.4, 2.0, "Fur", 22)
    line = a.ring((ankle[0], ankle[1] - 1.5, 17), (0, 0, 1), 7.6, 0.6, "Light", 20)
    return [legs, belt, buckle, *both([pocket, pad, fur, line, *boots(a, "Coat", "Black", 1.1)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [a.limb(start, toward(start, stop, 0.2), 4.4, 5.0, "Navy", 16), a.ring(toward(start, stop, 0.2), along, 5.4, 1.6, "Fur", 18), *(a.ball(toward(start, stop, t), 6.4 + t * 2.0, "Coat", 20) for t in (0.36, 0.6, 0.86)), a.ring(toward(start, stop, 0.1), along, 4.9, 0.45, "Light", 16)]


def knuckles(a):
    return [a.box((0.8, 0, 3.4), (4.4, 7.4, 1.2), "Coat", bevel=0.5), a.box((0.6, 0, 4.1), (2.6, 0.8, 0.4), "Light")]


def build(a):
    hands = [glove(a, "l", "Black", 1.06), glove(a, "r", "Black", 1.06)]
    return {"Body": [*head(a), *upper(a), *pack(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 1.05)}
