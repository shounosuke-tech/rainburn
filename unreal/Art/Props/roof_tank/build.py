"""屋上の水の桶とアンテナ。空に形を出す。原点は屋上の床。"""


def build(a):
    parts = [a.tube((0, 0, 150), 150, 70, "Shell", axis="z", sides=32, bevel=2.0), a.lathe([(74, 0), (72, 6), (10, 30), (0, 31)], "Shell", at=(0, 0, 224), axis="z"), *(a.ring((0, 0, z), (0, 0, 1), 71, 2, "Dark", 32) for z in (95, 150, 205))]
    parts += [a.box((x, y, 38), (8, 8, 76), "Dark", bevel=0.8) for x in (-44, 44) for y in (-44, 44)]
    parts += [a.limb((-44, y, 8), (44, y, 68), 2, 2, "Dark", 8) for y in (-44, 44)]
    parts += [a.tube((90, 60, 190), 380, 2.4, "Dark", axis="z", sides=10), a.ball((90, 60, 383), 5, "Neon"), *(a.tube((90, 60, 250 + i * 34), 90 - i * 18, 1.2, "Dark", axis="y", sides=8) for i in range(4))]
    return {"Body": parts}
