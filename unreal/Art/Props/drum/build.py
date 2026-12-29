"""薬品のドラム缶。直径 60、高さ 90 cm。原点は底の真ん中。"""


def build(a):
    body = a.tube((0, 0, 45), 88, 28.5, "Shell", axis="z", sides=32, bevel=1.0)
    hoops = [a.tube((0, 0, z), 3.4, 30.0, "Shell", axis="z", sides=32, bevel=1.0) for z in (30, 60)]
    rims = [a.tube((0, 0, z), 4.0, 29.8, "Frame", inner=26.5, axis="z", sides=32, bevel=0.6) for z in (2, 88)]
    caps = [a.tube((14, 0, 90), 3, 4.0, "Frame", axis="z", sides=8, bevel=0.4), a.tube((-15, 6, 89.5), 2, 2.4, "Frame", axis="z", sides=8, bevel=0.3)]
    band = a.tube((0, 0, 45), 15, 28.9, "Mark", axis="z", sides=32)
    return {"Body": [body, *hoops, *rims, *caps, band]}
