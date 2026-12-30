"""バラスト (解体屋) の体。x 左、y 前、z 上 (cm)。

見分ける形: 丸い潜水服のような兜、肩まで覆う分厚い作業着、筒の太い腕、背中の大きな重力の輪。
"""
import math

from art_people import arm_parts, arms, boots, both, glove, leg_parts, oval, torso_parts, toward, way


def head(a):
    neck = a.limb((0, -1, 151), (0, 0, 162), 8.0, 8.6, "Black", 20)
    dome = a.ball((0, 1.0, 171.0), (13.0, 13.6, 13.4), "Plate", 34)
    dome.cut(a.tube((0, 13.0, 170.6), 9.0, 8.4, "Black", axis="y", sides=30))
    window = [a.tube((0, 10.6, 170.6), 2.0, 8.0, "Black", axis="y", sides=30), a.ring((0, 12.6, 170.6), (0, 1, 0), 8.3, 1.3, "Metal", 32)]
    # 窓の中の光る目と、窓を守る3本の棒
    eye = [a.box((0, 11.8, 171.6), (12.5, 0.8, 2.6), "Light", bevel=0.3)]
    bars = [a.pipe([(x, 12.6, 178.0), (x * 1.05, 15.2, 170.6), (x, 12.6, 163.2)], 0.75, "Metal", 10) for x in (-4.2, 0.0, 4.2)]
    bolts = [a.ball((math.cos(t) * 8.3, 13.8, 170.6 + math.sin(t) * 8.3), 1.0, "Black", 10) for t in (i * math.tau / 8 + 0.39 for i in range(8))]
    ports = both([a.tube((12.6, 1.0, 169.6), 3.0, 4.2, "Metal", axis="x", sides=22, bevel=0.6), a.tube((14.0, 1.0, 169.6), 1.2, 2.3, "Light", axis="x", sides=18, bevel=0.3)])
    ridge = a.pipe([(0, 11.0, 181.0), (0, 1.0, 185.4), (0, -9.0, 181.6), (0, -13.0, 174.0)], 1.5, "Metal", 10)
    collar = a.ring((0, 0.2, 159.4), (0, 0, 1), 10.4, 2.0, "Metal", 30)
    return [solid.on("head") for solid in (neck, dome, *window, *eye, *bars, *bolts, *ports, ridge, collar)]


def upper(a):
    shoulder, elbow, hand = a.bone("upperarm_l"), a.bone("lowerarm_l"), a.bone("hand_l")
    up, low = way(shoulder, elbow), way(elbow, hand)
    suit = a.blend([*torso_parts(a, "Suit", 1.16, 90), *arm_parts(a, "Suit", 1.2, 0.5), *both([a.limb((3, -3.5, 150), (17, -3, 146), 7.4, 7.4, "Suit")])], "Suit", cell=0.8, smooth=7, triangles=10000, folds=1.0)
    ring = a.ring((0, -0.6, 152.6), (0, 0.12, 1), 12.6, 3.0, "Black", 32)
    # 胸の板と、重力の核の小窓
    chest = a.box((0, 14.8, 131.0), (27, 6.0, 21), "Plate", bevel=2.2)
    chest.cut(a.tube((0, 18.4, 132.0), 4.0, 5.6, "Black", axis="y", sides=26))
    core = [a.tube((0, 16.8, 132.0), 1.6, 5.0, "Black", axis="y", sides=26), a.ring((0, 17.8, 132.0), (0, 1, 0), 4.0, 0.8, "Light", 26), a.ball((0, 17.0, 132.0), 2.0, "Light", 16)]
    rivets = [a.ball((x, 17.9, z), 0.9, "Metal", 10) for x in (-11.4, 11.4) for z in (123.4, 138.6)]
    belly = [a.box((0, 16.4, 116.5 - i * 5.4), (22 - i * 1.5, 4.0, 4.4), "Black", bevel=0.9) for i in range(3)]
    pads = []
    for t, size in ((0.05, 13.0), (0.3, 11.2)):
        center = toward(shoulder, elbow, t)
        pads.append(a.ball((center[0] + 0.8, center[1], center[2] + 1.0), (size, size, size * 0.9), "Plate", 26).cut(a.box((center[0], center[1], center[2] - 14.5), (50, 50, 22), "Plate")).cut(a.box((center[0] - 26, 0, center[2]), (36, 80, 80), "Plate")))
    # 筒の太い腕: 杭を打つ機械
    drum = [a.limb(toward(elbow, hand, 0.2), toward(elbow, hand, 0.86), 10.4, 10.4, "Plate", 24), a.ball(elbow, 9.0, "Black", 20)]
    drum += [a.ring(toward(elbow, hand, t), low, r, w, s, 28) for t, r, w, s in ((0.12, 9.6, 1.6, "Metal"), (0.5, 10.4, 0.7, "Light"), (0.86, 9.4, 1.8, "Metal"))]
    rods = [a.pipe([toward(elbow, hand, 0.16), toward(elbow, hand, 0.9)], 1.4, "Metal", 10).moved((x, y, 0)) for x, y in ((0, 10.4), (0, -10.4))]
    band = a.ring(toward(shoulder, elbow, 0.74), up, 8.8, 1.3, "Black", 24).on("upperarm_l")
    return [suit, *both([*(p.on("upperarm_l") for p in pads), *(d.on("lowerarm_l") for d in (*drum, *rods)), band]), *(solid.on("spine_04") for solid in (ring, chest, *core, *rivets, *belly))]


def pack(a):
    """背中の重力の輪。肩の上へはみ出す。"""
    at = (0, -21.0, 139)
    box = a.box((0, -16.0, 130), (22, 8, 24), "Black", bevel=1.8)
    wheel = [a.ring(at, (0, 1, 0), 22.0, 2.8, "Metal", 44), a.ring((0, -23.2, 139), (0, 1, 0), 22.0, 0.8, "Light", 44), a.ball(at, (6.4, 4.4, 6.4), "Plate", 24), a.ring((0, -24.0, 139), (0, 1, 0), 4.2, 0.8, "Light", 24)]
    spokes, blocks = [], []
    for i in range(6):
        t = i * math.tau / 6 + math.tau / 12
        x, z = math.cos(t), math.sin(t)
        spokes.append(a.pipe([(x * 5, -21, 139 + z * 5), (x * 21, -21, 139 + z * 21)], 1.1, "Black", 10))
        blocks.append(a.box((0, 0, 0), (7.5, 5.6, 5.4), "Plate", bevel=0.9).moved((x * 22.5, -21, 139 + z * 22.5), pitch=0))
    return [solid.on("spine_04") for solid in (box, *wheel, *spokes, *blocks)]


def lower(a):
    knee, ankle = a.bone("calf_l"), a.bone("foot_l")
    trousers = a.blend(leg_parts(a, "Suit", 1.2), "Suit", cell=0.8, smooth=6, triangles=6500, folds=1.1)
    belt = oval(a, 95.0, 20.8, 16.4, 2.5, "Black", 1.8)
    plate = a.box((0, 18.4, 95.0), (12, 3.0, 8.0), "Plate", bevel=0.9).on("pelvis")
    pouch = [a.box((17.5, 11.5, 92.0), (7.5, 6.0, 10), "Black", bevel=1.2).on("pelvis")]
    guard = [a.box((knee[0] + 0.3, knee[1] + 8.0, knee[2] + 1.0), (13.5, 5.0, 15.0), "Plate", bevel=2.0), a.box((knee[0] + 0.3, knee[1] + 10.8, knee[2] + 1.0), (7.0, 0.6, 1.4), "Light")]
    clasps = [a.ring((ankle[0], ankle[1] - 1.5, z), (0, 0, 1), 8.4, 1.2, "Metal", 20) for z in (13, 20)]
    cap = a.ball((16.4, 19.5, 4.6), (8.4, 7.6, 6.2), "Plate", 20).cut(a.box((16, 10.5, 5), (40, 12, 30), "Black")).cut(a.box((16, 10, -8.4), (60, 80, 20), "Black"))
    return [trousers, belt, plate, *both([*pouch, *(g.on("calf_l") for g in guard), *clasps, cap.on("ball_l"), *boots(a, "Black", "Metal", 1.16)])]


def sleeve(a, start, stop):
    along = way(start, stop)
    return [a.limb(toward(start, stop, 0.08), stop, 6.6, 8.4, "Plate", 18), a.ring(toward(start, stop, 0.08), along, 6.2, 1.5, "Metal", 18), a.ring(toward(start, stop, 0.3), along, 7.2, 0.5, "Light", 18), a.ring(toward(start, stop, 0.46), along, 7.5, 1.0, "Metal", 18)]


def knuckles(a):
    return [a.box((2.2, 0, 3.8), (4.6, 9.8, 2.2), "Plate", bevel=0.6), a.box((2.2, 0, 5.0), (1.2, 7.0, 0.4), "Light")]


def build(a):
    hands = [glove(a, "l", "Black", 1.18), glove(a, "r", "Black", 1.18)]
    return {"Body": [*head(a), *upper(a), *pack(a), *lower(a), *hands], **arms(a, "Black", sleeve, knuckles, 1.12)}
