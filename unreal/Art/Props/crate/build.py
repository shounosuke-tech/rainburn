"""荷物の箱。100 cm の立方体の当たりにぴったり重なる。原点は底の真ん中。"""


def build(a):
    parts = [a.box((0, 0, 50), (92, 92, 92), "Shell", bevel=1.0)]
    # 角の柱と、上下の枠
    for x in (-45, 45):
        for y in (-45, 45):
            parts.append(a.box((x, y, 50), (10, 10, 100), "Frame", bevel=1.2))
    for z in (5, 95):
        for side in (-45, 45):
            parts += [a.box((side, 0, z), (9, 82, 9), "Frame", bevel=1.0), a.box((0, side, z), (82, 9, 9), "Frame", bevel=1.0)]
    # 面ごとの、へこみのある板と取っ手
    for turn in range(4):
        rows = [a.box((46.5, y, 50), (2.4, 7, 72), "Shell", bevel=0.6) for y in (-30, -15, 0, 15, 30)]
        latch = a.box((49, 0, 70), (3, 22, 12), "Frame", bevel=0.8).cut(a.box((51, 0, 69), (4, 14, 5), "Frame", bevel=0.4))
        mark = a.box((48.2, -24, 24), (0.8, 18, 10), "Mark", bevel=0.2)
        parts += [piece.moved(yaw=turn * 90) for piece in (*rows, latch, mark)]
    parts += [a.box((0, 0, 96.5), (70, 70, 3), "Shell", bevel=0.8), a.box((49.2, 24, 24), (0.8, 10, 1.6), "Neon")]
    return {"Body": parts}
