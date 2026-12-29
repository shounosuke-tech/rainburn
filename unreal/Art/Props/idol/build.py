"""遺跡の奥の石像。220 x 220、高さ 380 cm。前が +X。実在の神や遺跡を写さない: 積み木のような体に、輪の顔と1つの光る目。"""


def build(a):
    parts = [a.box((0, 0, 20), (220, 220, 40), "Stone", bevel=5), a.box((0, 0, 52), (184, 184, 26), "Dark", bevel=4)]
    # 膝をそろえて座る体
    parts += [a.box((26, y, 104), (112, 52, 80), "Stone", bevel=7) for y in (-34, 34)]
    parts += [a.box((78, y, 78), (28, 50, 26), "Dark", bevel=4) for y in (-34, 34)]
    parts.append(a.profile([(-66, 64), (-70, 236), (-48, 256), (22, 256), (38, 226), (24, 140), (28, 64)], 128, "Stone", bevel=9))
    # 肩の板と、膝に置いた太い腕
    for y in (-78, 78):
        parts += [a.box((-14, y, 226), (84, 40, 52), "Dark", bevel=7), a.profile([(-28, 130), (-34, 206), (6, 206), (14, 160), (78, 158), (80, 132)], 32, "Stone", y=y, bevel=6)]
        parts += [a.box((60 + i * 8, y, 160), (5, 34, 6), "Gold", bevel=1.0) for i in range(3)]
    # 胸の輪
    parts += [a.tube((33, 0, 200), 12, 34, "Gold", inner=26, axis="x", sides=32, bevel=1.5), a.tube((32, 0, 200), 8, 12, "Gold", axis="x", sides=8, bevel=1.5)]
    # 頭: 立てた厚い円盤と、真ん中の目
    parts += [a.tube((-10, 0, 316), 52, 60, "Stone", axis="x", sides=40, bevel=6), a.tube((18, 0, 316), 10, 48, "Dark", inner=38, axis="x", sides=40, bevel=1.5),
              a.tube((18, 0, 316), 8, 30, "Gold", inner=22, axis="x", sides=32, bevel=1.5), a.ball((14, 0, 316), (9, 15, 15), "Eye", 20), a.box((-8, 0, 262), (44, 52, 22), "Dark", bevel=3)]
    parts += [a.box((0, 0, 0), (18, 14, 18), "Gold", bevel=2.5).moved((-10, 0, 316)).moved((0, 0, 0)) for _ in range(1)]
    return {"Body": parts}
