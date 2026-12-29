"""石の台に載った火の鉢。直径 80、高さ 130 cm。原点は底の真ん中。"""
import math

import unreal


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    base = turned(a, [(0, 0), (38, 0), (38, 9), (26, 14), (17, 26), (15, 62), (21, 74), (27, 78), (0, 78)], "Stone", axis="z", sides=8)
    bowl = turned(a, [(0, 76), (18, 77), (33, 88), (39, 102), (40, 106), (35, 106), (30, 94), (0, 88)], "Bronze", axis="z", sides=28)
    ears = [a.ring((math.cos(t) * 40, math.sin(t) * 40, 94), (-math.sin(t), math.cos(t), 0), 6, 1.2, "Bronze", 14) for t in (0, 1.571, 3.142, 4.712)]
    coals = [a.ball((math.cos(i * 2.4) * (6 + i * 1.7), math.sin(i * 2.4) * (6 + i * 1.7), 96), (6, 5, 4), "Stone", 8) for i in range(12)]
    fire = []
    for i in range(9):
        turn, far = i * 2.4, 2 + i * 2.3
        x, y, tall = math.cos(turn) * far, math.sin(turn) * far, 32 - i * 2.0
        fire.append(turned(a, [(0, 0), (6.0, 3), (4.6, tall * 0.45), (0, tall)], "Fire", axis="z", at=(x, y, 95), sides=8))
    return {"Body": [base, bowl, *ears, *coals, *fire]}
