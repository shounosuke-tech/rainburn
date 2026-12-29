"""火炎瓶: 光る燃料の入った瓶と、口に詰めて燃えている布。原点は真ん中 (cm)。ラベルや商標はない。"""
import unreal


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    bottle = turned(a, [(0, -6.0), (2.9, -6.0), (3.3, -5.4), (3.3, 1.4), (2.6, 3.2), (1.3, 4.8), (1.2, 7.2), (1.5, 7.4), (1.5, 8.0), (0, 8.0)], "Glass", axis="z", sides=20)
    fuel = a.tube((0, 0, -2.4), 4.4, 3.36, "Light", axis="z", sides=20, bevel=0.15)
    wire = [a.tube((0, 0, z), 0.4, 3.45, "Metal", axis="z", sides=20, bevel=0.08) for z in (-5.0, 0.4)]
    cloth = a.pipe([(0, 0, 7.6), (0.4, 0.2, 9.4), (1.5, 0.4, 10.4), (2.5, 0.2, 9.6)], 0.75, "Cloth", 10)
    flame = turned(a, [(0, 9.6), (1.0, 10.4), (0.9, 11.8), (0, 14.4)], "Fire", at=(1.8, 0.3, 0), axis="z", sides=10)
    return {"Body": [bottle, fuel, *wire, cloth, flame]}
