"""飛んでいるロケット。原点は真ん中、前が X (cm)。弾頭は Guns/rocket の Magazine と同じ形に、開いた羽を足した物。"""
import unreal


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    head = turned(a, [(0, -2), (3.6, -2), (6.0, 1), (6.0, 7.4), (4.8, 11.6), (2.4, 14.8), (1.3, 15.6), (0, 15.6)], "Warhead", sides=24)
    tip = turned(a, [(0, 15.0), (1.3, 15.0), (1.1, 17.4), (0, 17.8)], "Metal", sides=16)
    tail = a.tube((-11, 0, 0), 20, 2.4, "Metal", sides=14, bevel=0.2)
    ring = a.tube((4.2, 0, 0), 1.3, 6.15, "Light", sides=24, bevel=0.1)
    fin = a.profile([(-20.6, 1.8), (-13.0, 1.8), (-17.0, 8.6), (-21.6, 8.6)], 0.6, "Metal", bevel=0.12)
    fins = [fin.moved((0, 0, 0), roll=90 * i + 45) for i in range(4)]
    # 噴き出す火
    fire = turned(a, [(0, -21.0), (2.0, -21.0), (1.5, -27), (0, -36)], "Fire", sides=14)
    return {"Body": [head, tip, tail, ring, *fins, fire]}
