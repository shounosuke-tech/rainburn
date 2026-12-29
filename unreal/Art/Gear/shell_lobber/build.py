"""グレネードランチャーの弾。原点は真ん中、前が X (cm)。ゆるい弧で飛ぶので、見つけやすい太さと光にする。"""
import unreal


def turned(a, points, slot, **shape):
    """回した形。a.lathe は材質の指定が効かず、いつも最初の材質になるので、ここで付け直す。"""
    solid = a.lathe(points, slot, **shape)
    unreal.GeometryScript_Materials.clear_material_i_ds(solid.mesh, a.slots.index(slot))
    return solid


def build(a):
    nose = turned(a, [(0, 1.0), (3.6, 1.0), (3.6, 4.0), (2.6, 7.0), (0, 8.4)], "Mark", sides=24)
    case = a.tube((-3.0, 0, 0), 8.0, 3.3, "Metal", sides=24, bevel=0.4)
    band = a.tube((0.4, 0, 0), 1.2, 3.75, "Light", sides=24, bevel=0.1)
    grooves = [a.tube((-2.4 - i * 1.6, 0, 0), 0.7, 3.5, "Metal", sides=24, bevel=0.1) for i in range(3)]
    return {"Body": [nose, case, band, *grooves]}
