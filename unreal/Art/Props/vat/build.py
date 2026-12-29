"""化学工場の反応釜。直径 300、高さ 360 cm。のぞき窓の中で薬液が光る。原点は底の真ん中。"""
import math

import unreal


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    shell = turned(a, [(0, 30), (60, 30), (118, 62), (138, 90), (138, 268), (126, 300), (84, 326), (30, 336), (0, 336)], "Shell", axis="z", sides=48)
    bands = [a.tube((0, 0, z), 9, 143, "Frame", inner=136, axis="z", sides=48, bevel=1.5) for z in (98, 180, 262)]
    legs, windows, bolts = [], [], []
    for i in range(6):
        turn = math.tau * i / 6 + 0.26
        x, y = math.cos(turn), math.sin(turn)
        legs.append(a.box((0, 0, 48), (18, 18, 96), "Frame", bevel=2.0).moved((x * 122, y * 122, 0), yaw=math.degrees(turn)))
        legs.append(a.box((0, 0, 3), (34, 34, 6), "Frame", bevel=1.0).moved((x * 122, y * 122, 0), yaw=math.degrees(turn)))
    for i in range(3):
        turn = math.tau * i / 3
        yaw = math.degrees(turn)
        x, y = math.cos(turn), math.sin(turn)
        windows.append(a.tube((0, 0, 0), 10, 30, "Frame", inner=23, axis="x", sides=28, bevel=1.5).moved((x * 139, y * 139, 140), yaw=yaw))
        windows.append(a.tube((0, 0, 0), 4, 24, "Neon", axis="x", sides=28).moved((x * 138, y * 138, 140), yaw=yaw))
        windows.append(a.box((0, 0, 0), (4, 9, 62), "Neon", bevel=0.5).moved((math.cos(turn + 1.05) * 138, math.sin(turn + 1.05) * 138, 220), yaw=yaw + 60))
        bolts += [a.ball((x * 145 - y * 26.5 * math.cos(b), y * 145 + x * 26.5 * math.cos(b), 140 + 26.5 * math.sin(b)), 2.4, "Frame", 8) for b in (0.4, 1.57, 2.74, 3.54, 4.71, 5.88)]
    top = [a.tube((0, 0, 344), 26, 26, "Frame", axis="z", sides=28, bevel=2.0), a.box((52, 0, 330), (40, 24, 22), "Mark", bevel=2.0)]
    pipes = [a.pipe([(-60, 40, 316), (-60, 40, 350), (-110, 74, 350), (-128, 86, 320), (-128, 86, 100)], 7, "Frame", 14), a.pipe([(0, -60, 320), (0, -78, 346), (0, -140, 336), (0, -146, 260)], 5, "Mark", 12)]
    return {"Body": [shell, *bands, *legs, *windows, *bolts, *top, *pipes]}
