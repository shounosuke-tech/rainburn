"""壁を上る配管の束。高さ 560 cm。原点は壁の下。"""


def build(a):
    parts = [a.tube((9, -14, 280), 560, 6.2, "Pipe", axis="z", sides=20), a.tube((6, 3, 300), 520, 3.4, "Rust", axis="z", sides=14), a.tube((5, 13, 280), 560, 2.2, "Dark", axis="z", sides=10)]
    for z in (40, 170, 300, 430, 540):
        parts += [a.tube((9, -14, z), 7, 7.6, "Pipe", axis="z", sides=20, bevel=0.8), a.box((2, 0, z + 14), (5, 46, 4), "Dark", bevel=0.5)]
        parts += [a.tube((6, 3, z + 22), 5, 4.4, "Rust", axis="z", sides=14, bevel=0.6)]
    # 途中の箱と、枝分かれ
    parts += [a.box((8, 14, 130), (14, 26, 36), "Dark", bevel=1.4), a.box((15.6, 14, 130), (1.4, 20, 30), "Pipe", bevel=0.5), a.tube((17, 21, 130), 2, 1.6, "Rust", axis="x", sides=12)]
    parts += [a.pipe([(9, -14, 230), (9, -24, 236), (9, -40, 238), (2, -48, 238)], 4.2, "Pipe", 14), a.tube((13, -14, 96), 8, 2, "Rust", axis="x", sides=12)]
    wheel = a.ring((18, -14, 96), (1, 0, 0), 7, 0.9, "Rust")
    return {"Body": [*parts, wheel, *(a.box((18, -14, 96), (1, 13, 1.2), "Rust").moved() for _ in range(1))]}
