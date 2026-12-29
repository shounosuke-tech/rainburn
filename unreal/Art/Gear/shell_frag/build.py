"""破片グレネード: 溝で区切った八角の胴、上の留め具と曲がった握り金。原点は真ん中 (cm)。"""


def build(a):
    body = a.lathe([(0, -4.4), (2.2, -4.4), (3.3, -3.0), (3.5, 0.0), (3.3, 2.6), (2.0, 4.0), (0, 4.0)], "Shell", axis="z", sides=8)
    for z in (-2.2, 0.0, 2.2):
        body.cut(a.tube((0, 0, z), 0.45, 5.0, "Metal", inner=3.1, axis="z", sides=24))
    neck = a.tube((0, 0, 4.8), 2.0, 1.5, "Metal", axis="z", sides=12, bevel=0.2)
    cap = a.box((0.2, 0, 6.2), (3.0, 1.8, 1.2), "Metal", bevel=0.25)
    lever = a.profile([(1.4, 6.6), (2.4, 6.0), (4.4, 2.4), (4.4, -2.2), (4.0, -2.2), (3.9, 2.2), (2.1, 5.4), (1.4, 5.8)], 1.3, "Metal", bevel=0.08)
    pin = a.ring((-1.9, 0, 6.2), (0, 1, 0), 1.2, 0.2, "Metal")
    lights = [a.box((x, y, 0.9), (1.0, 1.0, 0.7), "Light", bevel=0.1) for x, y in ((0, 3.1), (0, -3.1), (-3.1, 0))]
    return {"Body": [body, neck, cap, lever, pin, *lights]}
