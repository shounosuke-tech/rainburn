"""間取りの図から、2階建ての入り組んだマップを組み立てる。できた物は Content/Data/maps と dressing に入る。

使い方 (リポジトリ直下から。エンジンの Python で動く):
    python unreal/tools/maps/chemical.py

図は1文字が CELL m 四方の1ます、上が北 (+X)、左が西 (-Y)。文字が部屋の名前。
- 違う文字の境に壁を立てる。扉、窓、開けた所は名前の組で頼む
- 2階の図に1階と同じ文字を書くと、そこは床がなく、1階からの吹き抜けになる。吹き抜けと2階の部屋の間は手すりか壁
- '.' は何もない所
家具と復活地点は決まった乱数で置く。扉、階段、ほかの物との間を空けるので、道はふさがらない。
"""
import json
import math
import os
import random
import struct
import zlib

CELL = 2.0
THIN = 0.2      # 片側の壁の厚さ。両側で 0.4 m になり、部屋ごとに色を変えられる
SLAB = 0.4
DOOR = 2.5
WAYS = {"n": (-1, 0), "s": (1, 0), "w": (0, -1), "e": (0, 1)}
DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Data")
FLAT = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]


def tidy(v):
    return round(v, 4) + 0.0


class Style:
    """部屋の見た目と中身。wall、floor、ceil は材質の名前、line は壁の線の材質、lamp は明かりの色。
    goods は家具の [(名前, 数), …]。"""

    def __init__(self, wall, floor, ceil, line=None, lamp="#FFE2B8", power=1.0, goods=(), decor=()):
        self.wall, self.floor, self.ceil, self.line, self.lamp, self.power, self.goods, self.decor = wall, floor, ceil, line, lamp, power, goods, decor


class Floors:
    def __init__(self, name, low, high, heights=(4.0, 4.0), seed=1):
        self.name = name
        self.plans = [[row for row in plan.strip().split("\n")] for plan in (low, high)]
        self.rows, self.cols = len(self.plans[0]), len(self.plans[0][0])
        for plan in self.plans:
            assert len(plan) == self.rows, f"行の数 {len(plan)} が {self.rows} でない"
            for row in plan:
                assert len(row) == self.cols, f"列の数が違う: {row} ({len(row)}、正しくは {self.cols})"
        self.plans = [[list(row) for row in plan] for plan in self.plans]
        self.base = (0.0, heights[0], heights[0] + heights[1])
        self.random = random.Random(seed)
        self.shapes, self.spawns, self.guns, self.props, self.lights = [], [], [], [], []
        self.gaps, self.joined, self.rails, self.stairs = {}, set(), set(), []
        self.styles, self.kinds, self.taken, self.clear = {}, {}, [[], []], [[], []]
        self.links = {}

    # ---- 頼む
    def door(self, a, b, t=0.5, width=2.0, bottom=0.0, top=DOOR, run=0):
        self.gaps.setdefault(frozenset((a, b)), []).append((t, width, bottom, top, run))
        if bottom == 0.0:
            self.links.setdefault(a, []).append(b)
            self.links.setdefault(b, []).append(a)

    def window(self, a, b, t=0.5, width=2.4, run=0):
        self.door(a, b, t, width, 1.0, 2.3, run)

    def join(self, *names):
        """この部屋どうしの境には壁を立てない。"""
        for a in names:
            for b in names:
                if a != b:
                    self.joined.add(frozenset((a, b)))
                    self.links.setdefault(a, []).append(b)

    def rail(self, a, b):
        self.rails.add(frozenset((a, b)))

    def stair(self, cells, landing):
        """cells は低い方から高い方への [(行, 列), …]。1階の部屋の中に坂を置き、2階の landing へ上る。"""
        room = self.plans[0][cells[0][0]][cells[0][1]]
        for r, c in cells:
            assert self.plans[0][r][c] == room, f"坂 {cells} が部屋 {room} からはみ出す"
            self.plans[1][r][c] = room
        r, c = 2 * cells[-1][0] - cells[-2][0], 2 * cells[-1][1] - cells[-2][1]
        assert self.plans[1][r][c] == landing, f"坂 {cells} の上が {landing} でなく {self.plans[1][r][c]}"
        self.stairs.append({"cells": cells, "landing": landing, "room": room, "end": (r, c)})
        self.links.setdefault(room, []).append(landing)
        self.links.setdefault(landing, []).append(room)

    # ---- 場所
    def at(self, storey, r, c):
        return self.plans[storey][r][c] if 0 <= r < self.rows and 0 <= c < self.cols else "."

    def is_void(self, r, c):
        """2階のこのますに床がないか (1階の部屋の吹き抜け)。"""
        name = self.at(1, r, c)
        return name != "." and name == self.at(0, r, c)

    def x(self, r):
        return (self.rows / 2 - r) * CELL

    def y(self, c):
        return (c - self.cols / 2) * CELL

    def cells(self, room):
        """床のあるます。"""
        for storey in (0, 1):
            found = [(r, c) for r in range(self.rows) for c in range(self.cols) if self.plans[storey][r][c] == room and not (storey == 1 and self.is_void(r, c))]
            if found:
                return storey, found
        raise AssertionError(f"部屋 {room} がない")

    # ---- 形
    def add(self, name, pos, size, solid=True, kind="box", axes=None):
        self.shapes.append({"name": name, "kind": kind, "solid": solid, "pos": [tidy(v) for v in pos], "axes": axes or FLAT, "size": [tidy(v) for v in size]})

    def span(self, name, x0, x1, y0, y1, z0, z1, solid=True):
        self.add(name, [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2], [abs(x1 - x0), abs(y1 - y0), z1 - z0], solid)

    def patches(self, wanted):
        """ますの集まりを、大きな四角に分ける。wanted は (行, 列) -> 印 (None なら要らない)。"""
        left = dict(wanted)
        for r in range(self.rows):
            for c in range(self.cols):
                mark = left.get((r, c))
                if mark is None:
                    continue
                right = c
                while left.get((r, right + 1)) == mark:
                    right += 1
                down = r
                while all(left.get((down + 1, k)) == mark for k in range(c, right + 1)):
                    down += 1
                for i in range(r, down + 1):
                    for k in range(c, right + 1):
                        left[(i, k)] = None
                yield mark, self.x(down + 1), self.x(r), self.y(c), self.y(right + 1)

    def style(self, room):
        return self.styles[room]

    def build_floors(self):
        z = self.base
        everywhere = [(r, c) for r in range(self.rows) for c in range(self.cols)]
        for s, x0, x1, y0, y1 in self.patches({p: self.style(self.at(0, *p)).floor for p in everywhere if self.at(0, *p) != "."}):
            self.span("Floor" + s, x0, x1, y0, y1, -0.5, 0.0)
        # 2階の床は、上の面と下の面を別の形にする。
        for s, x0, x1, y0, y1 in self.patches({p: self.style(self.at(1, *p)).floor for p in everywhere if self.at(1, *p) != "." and not self.is_void(*p)}):
            self.span("Floor" + s, x0, x1, y0, y1, z[1] - 0.1, z[1])
        under = {}
        for p in everywhere:
            a, b = self.at(0, *p), self.at(1, *p)
            if self.is_void(*p) or (a == "." and b == "."):
                continue
            under[p] = self.style(a if a != "." else b).ceil
        for s, x0, x1, y0, y1 in self.patches(under):
            self.span("Ceil" + s, x0, x1, y0, y1, z[1] - SLAB, z[1] - 0.1)
        for s, x0, x1, y0, y1 in self.patches({p: self.style(self.at(1, *p)).ceil for p in everywhere if self.at(1, *p) != "."}):
            self.span("Ceil" + s, x0, x1, y0, y1, z[2] - SLAB, z[2])

    def border(self, storey, a, b, r, c, way):
        """(r, c) の部屋 a から見た、way の向きの隣 b との境: wall、rail、open。"""
        pair = frozenset((a, b))
        if pair in self.joined:
            return "open"
        if storey == 1:
            low = [p for p in ((r, c), (r + WAYS[way][0], c + WAYS[way][1])) if 0 <= p[0] < self.rows and 0 <= p[1] < self.cols and self.is_void(*p)]
            for stair in self.stairs:
                for p in low:
                    if p in stair["cells"]:
                        other = (r + WAYS[way][0], c + WAYS[way][1]) if p == (r, c) else (r, c)
                        if p == stair["cells"][-1] and other == stair["end"]:
                            return "open"
                        if self.at(1, *other) == stair["landing"]:
                            return "rail"
        return "rail" if pair in self.rails else "wall"

    def runs(self, storey):
        """同じ部屋どうしが向き合う、まっすぐな境。(way, 線の番号, 始め, 終わり, a, b, 種類)。a の側から見る。"""
        for way, (dr, dc) in WAYS.items():
            across = dr != 0
            for line in range(self.rows if across else self.cols):
                now = None
                for i in range((self.cols if across else self.rows) + 1):
                    r, c = (line, i) if across else (i, line)
                    a, b = self.at(storey, r, c), self.at(storey, r + dr, c + dc)
                    mark = None
                    if a != "." and a != b:
                        kind = self.border(storey, a, b, r, c, way)
                        tall = storey == 0 and self.is_void(r, c)
                        mark = (a, b, kind, tall)
                    if now and now[0] != mark:
                        yield (way, line, now[1], i, *now[0])
                        now = None
                    if mark and not now:
                        now = (mark, i)

    def along(self, way, i):
        """境に沿う向きの座標。"""
        return self.y(i) if way in "ns" else self.x(i)

    def build_walls(self):
        for storey in (0, 1):
            z0 = self.base[storey]
            seen, longest = {}, {}
            every = list(self.runs(storey))
            # 扉の場所は、2つの側で同じになるよう、境ごとに1回だけ決める。
            for way, line, i0, i1, a, b, kind, tall in every:
                if way in "ne" and kind == "wall":
                    longest.setdefault(frozenset((a, b)), []).append((way, line, min(i0, i1), max(i0, i1)))
            # 高さの違い (吹き抜け) で切れた境も1つに数えるため、反対側から見た長さも足す。
            for way, line, i0, i1, a, b, kind, tall in every:
                if way in "sw" and kind == "wall":
                    dr, dc = WAYS[way]
                    longest.setdefault(frozenset((a, b)), []).append(({"s": "n", "w": "e"}[way], line + dr + dc, i0, i1))
            holes = {}
            for pair, wanted in self.gaps.items():
                if pair not in longest:
                    continue
                found = sorted(set(longest[pair]), key=lambda k: (k[2] - k[3], k))
                # 同じ線の上の短い物は、長い物に含まれる。
                lines = []
                for item in found:
                    if not any(o[0] == item[0] and o[1] == item[1] and o[2] <= item[2] and item[3] <= o[3] for o in lines):
                        lines.append(item)
                for t, width, bottom, top, run in wanted:
                    way, line, i0, i1 = lines[min(run, len(lines) - 1)]
                    size = (i1 - i0) * CELL
                    # 角から 0.5 m は残す。
                    width = min(width, size - 1.0)
                    middle = max(width / 2 + 0.5, min(size - width / 2 - 0.5, size * t))
                    holes.setdefault((way, line), []).append((i0 * CELL + middle - width / 2, i0 * CELL + middle + width / 2, bottom, top, pair))
                seen[pair] = True
            lost = [sorted(pair) for pair in self.gaps if storey == 1 and pair not in seen and pair not in self.found]
            assert not lost, f"扉を付ける壁がない: {lost}"
            if storey == 0:
                self.found = set(seen)
            for way, line, i0, i1, a, b, kind, tall in every:
                dr, dc = WAYS[way]
                key = (way, line) if way in "ne" else ({"s": "n", "w": "e"}[way], line + dr + dc)
                edge = (self.x(line) if way == "n" else self.x(line + 1)) if way in "ns" else (self.y(line) if way == "w" else self.y(line + 1))
                out = 1 if way in "ne" else -1
                if kind == "open":
                    continue
                if kind == "rail":
                    # 手すりは床のある側だけに立てる。
                    r, c = (line, i0) if way in "ns" else (i0, line)
                    if storey == 1 and self.is_void(r, c):
                        continue
                    self.strip("Rail", way, edge, out, 0.1, i0 * CELL, i1 * CELL, z0, z0 + 1.0)
                    continue
                look = self.style(a).wall
                void = storey == 1 and self.is_void(*((line, i0) if way in "ns" else (i0, line)))
                name = ("High" if void else "Wall") + look
                top = self.base[storey + 1] - (0.0 if tall else SLAB)
                deep = THIN if b != "." else -0.4
                # 階段の横では、通り道の側に2枚目を立てない。1階の壁より張り出すと、坂を上る頭がつかえる。
                beside = b != "." and any(self.beside_stair(way, line, i) for i in range(i0, i1))
                if void and beside:
                    deep = 0.0
                lo, hi = i0 * CELL, i1 * CELL
                # へこんだ角は、壁を 0.2 m のばして埋める。
                lo -= THIN if self.is_notch(storey, way, line, i0, -1, a) else 0.0
                hi += THIN if self.is_notch(storey, way, line, i1, 1, a) else 0.0
                at = lo
                for h0, h1, bottom, up, pair in sorted(holes.get(key, [])):
                    if pair != frozenset((a, b)) or h1 <= lo or h0 >= hi:
                        continue
                    if h0 > at:
                        self.strip(name, way, edge, out, deep, at, h0, z0, top)
                    if bottom > 0:
                        self.strip(name, way, edge, out, deep, h0, h1, z0, z0 + bottom)
                    self.strip("Over" + look, way, edge, out, 0.0 if beside else deep, h0, h1, z0 + up, top)
                    at = h1
                    if way in "ne":
                        self.frame(way, edge, h0, h1, z0 + bottom, z0 + up)
                    # 坂の横腹に扉があると、坂へ乗りかけた頭が扉の上につかえる。
                    over = sum(max(0.0, min(h1, (i + 1) * CELL) - max(h0, i * CELL)) for i in range(i0, i1) if self.beside_stair(way, line, i))
                    assert bottom > 0 or over < 0.3, f"扉 {sorted(pair)} が坂の横にある"
                    if bottom == 0:
                        self.block_door(storey, way, edge, h0, h1)
                if at < hi:
                    self.strip(name, way, edge, out, deep, at, hi, z0, top)

    def beside_stair(self, way, line, i):
        cell = (line, i) if way in "ns" else (i, line)
        return any(cell in s["cells"] and (way in "we") == (s["cells"][0][0] != s["cells"][-1][0]) for s in self.stairs)

    def is_notch(self, storey, way, line, i, side, a):
        """境の端 i の先で、部屋 a が折れて続いているか。"""
        dr, dc = WAYS[way]
        k = i if side > 0 else i - 1
        r, c = (line, k) if way in "ns" else (k, line)
        return self.at(storey, r, c) == a and self.at(storey, r + dr, c + dc) == a

    def strip(self, name, way, edge, out, deep, s0, s1, z0, z1):
        """境 edge の内側 (deep が負なら外側) へ厚さ deep の板。s は北か西の端からの長さ (m)。"""
        if s1 - s0 < 0.01 or z1 - z0 < 0.01 or deep == 0.0:
            return
        lo, hi = sorted((edge, edge - out * deep))
        if way in "ns":
            y0 = self.y(0)
            self.span(name, lo, hi, y0 + s0, y0 + s1, z0, z1)
        else:
            x0 = self.x(0)
            self.span(name, x0 - s1, x0 - s0, lo, hi, z0, z1)

    def frame(self, way, edge, s0, s1, z0, z1):
        """扉と窓の枠。当たりはない。"""
        def part(name, a, b, low, high, half):
            if way in "ns":
                self.span(name, edge - half, edge + half, self.y(0) + a, self.y(0) + b, low, high, False)
            else:
                self.span(name, self.x(0) - b, self.x(0) - a, edge - half, edge + half, low, high, False)
        part("Frame", s0 - 0.12, s0 + 0.04, z0, z1 + 0.12, 0.26)
        part("Frame", s1 - 0.04, s1 + 0.12, z0, z1 + 0.12, 0.26)
        part("Frame", s0, s1, z1 - 0.04, z1 + 0.12, 0.26)
        if z1 - z0 > 2:
            part("Glow", s0 + 0.1, s1 - 0.1, z1 + 0.02, z1 + 0.07, 0.28)

    def block_door(self, storey, way, edge, s0, s1, deep=1.7):
        if way in "ns":
            self.clear[storey].append((edge - deep, edge + deep, self.y(0) + s0 - 0.3, self.y(0) + s1 + 0.3))
        else:
            self.clear[storey].append((self.x(0) - s1 - 0.3, self.x(0) - s0 + 0.3, edge - deep, edge + deep))

    def check_stairs(self):
        """坂の上を、体の高さと幅が何にも当たらずに通れるか。"""
        solid = [s for s in self.shapes if s["solid"] and s["name"] != "Ramp"]
        for stair in self.stairs:
            (r0, c0), (r1, c1) = stair["cells"][0], stair["cells"][-1]
            up = ((r1 < r0) - (r1 > r0), (c1 > c0) - (c1 < c0))
            run = len(stair["cells"]) * CELL
            x0, y0 = self.x(r0) - CELL / 2 - up[0] * CELL / 2, self.y(c0) + CELL / 2 - up[1] * CELL / 2
            for i in range(1, 20):
                for side in (-0.9, -0.55, 0.0, 0.55, 0.9):
                    x, y, z = x0 + up[0] * run * i / 20 + up[1] * side, y0 + up[1] * run * i / 20 + up[0] * side, self.base[1] * i / 20
                    for s in solid:
                        # 端では、床から立つ壁はよい。途中から張り出す物に頭がつかえる。
                        if abs(side) > 0.6 and s["pos"][2] - s["size"][2] / 2 < z + 0.2:
                            continue
                        if abs(s["pos"][0] - x) < s["size"][0] / 2 and abs(s["pos"][1] - y) < s["size"][1] / 2 and s["pos"][2] - s["size"][2] / 2 < z + 1.9 and s["pos"][2] + s["size"][2] / 2 > z + 0.2:
                            raise AssertionError(f"階段 {stair['cells'][0]} の通り道に {s['name']} {s['pos']} がある")

    def build_stairs(self):
        for stair in self.stairs:
            (r0, c0), (r1, c1) = stair["cells"][0], stair["cells"][-1]
            dr, dc = (r1 > r0) - (r1 < r0), (c1 > c0) - (c1 < c0)
            run = len(stair["cells"]) * CELL
            middle = (self.x((r0 + r1 + 1) / 2), self.y((c0 + c1 + 1) / 2))
            up = (-dr, dc)
            low = (middle[0] - up[0] * run / 2, middle[1] - up[1] * run / 2)
            high = (middle[0] + up[0] * run / 2, middle[1] + up[1] * run / 2)
            rise = self.base[1]
            length = math.hypot(run, rise)
            s, c = rise / length, run / length
            f = [-up[0] * c, -up[1] * c, -s]
            u = [-up[0] * s, -up[1] * s, c]
            right = [u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]]
            thick = 0.3
            pos = [middle[0] - u[0] * thick / 2, middle[1] - u[1] * thick / 2, rise / 2 - u[2] * thick / 2]
            self.add("Ramp", pos, [length, CELL, thick], True, "box", [[round(v, 9) + 0.0 for v in axis] for axis in (f, right, u)])
            # 横に2階の床の縁があると、坂の端を上る体の頭がつかえる。そこは床から天井まで壁にする。
            for way in ("we" if dr else "ns"):
                wr, wc = WAYS[way]
                for r, c in stair["cells"]:
                    if self.at(0, r + wr, c + wc) != stair["room"] or self.is_void(r + wr, c + wc):
                        continue
                    line = r if way == "n" else r + 1 if way == "s" else c if way == "w" else c + 1
                    edge = self.x(line) if way in "ns" else self.y(line)
                    i = c if way in "ns" else r
                    self.strip("Wall" + self.style(stair["room"]).wall, way, edge, -1 if way in "ne" else 1, THIN, i * CELL, (i + 1) * CELL, 0.0, self.base[1] - SLAB)
            # 坂と、その前後には何も置かない。
            for storey in (0, 1):
                self.clear[storey].append((min(low[0], high[0]) - (2.0 if up[0] else 1.0), max(low[0], high[0]) + (2.0 if up[0] else 1.0), min(low[1], high[1]) - (2.0 if up[1] else 1.0), max(low[1], high[1]) + (2.0 if up[1] else 1.0)))

    # ---- 家具
    def kind(self, name, size, shape="box", wall=False, parts=None):
        """家具の種類。wall は壁に付ける。parts を付けると、いくつかの形を組にする [(名前, dx, dy, z, (大きさ))]。"""
        self.kinds[name] = (size, shape, wall, parts)

    def fits(self, storey, room, x0, x1, y0, y1, gap):
        if any(x0 - gap < b and x1 + gap > a and y0 - gap < d and y1 + gap > c for a, b, c, d in self.taken[storey]):
            return False
        if any(x0 < b and x1 > a and y0 < d and y1 > c for a, b, c, d in self.clear[storey]):
            return False
        r0, r1 = int((self.x(0) - x1 - gap) // CELL), int((self.x(0) - x0 + gap - 1e-6) // CELL)
        c0, c1 = int((y0 - gap - self.y(0)) // CELL), int((y1 + gap - 1e-6 - self.y(0)) // CELL)
        return all(self.at(storey, r, c) == room and not (storey == 1 and self.is_void(r, c)) for r in range(r0, r1 + 1) for c in range(c0, c1 + 1))

    def put(self, storey, name, x, y, turned):
        size, shape, _, parts = self.kinds[name]
        sx, sy = (size[1], size[0]) if turned else size[:2]
        z = self.base[storey]
        for part, dx, dy, dz, big in parts or [(name, 0, 0, 0, size)]:
            px, py = (dy, dx) if turned else (dx, dy)
            bx, by = (big[1], big[0]) if turned else big[:2]
            self.add(part, [x + px, y + py, z + dz + big[2] / 2], [bx, by, big[2]], True, shape)
        self.taken[storey].append((x - sx / 2, x + sx / 2, y - sy / 2, y + sy / 2))

    def furnish(self):
        short = []
        for room, style in self.styles.items():
            storey, cells = self.cells(room)
            for name, count in style.goods:
                size, _, wall, _ = self.kinds[name]
                done = 0
                for turn in range(900):
                    if done == count:
                        break
                    # 真ん中に置ける所を先に探し、なければ壁ぎわに寄せる。
                    if turn == 300 and not wall and size[0] < 2:
                        wall = True
                    r, c = self.random.choice(cells)
                    turned = self.random.random() < 0.5
                    sx, sy = (size[1], size[0]) if turned else size[:2]
                    if wall:
                        # 薄い向きを壁へ向け、壁の面にぴったり付ける。
                        way = self.random.choice("ns" if not turned else "we")
                        dr, dc = WAYS[way]
                        if self.at(storey, r + dr, c + dc) == room or self.border(storey, room, self.at(storey, r + dr, c + dc), r, c, way) != "wall":
                            continue
                        side = 1 if way in "ne" else -1
                        if way in "ns":
                            x = (self.x(r) if way == "n" else self.x(r + 1)) - side * (THIN + sx / 2)
                            y = self.y(c) + self.random.random() * CELL
                            walk = (x - sx / 2 - (1.1 if side > 0 else -0.05), x + sx / 2 + (1.1 if side < 0 else -0.05), y - sy / 2 - 0.25, y + sy / 2 + 0.25)
                        else:
                            y = (self.y(c) if way == "w" else self.y(c + 1)) - side * (THIN + sy / 2)
                            x = self.x(r) - self.random.random() * CELL
                            walk = (x - sx / 2 - 0.25, x + sx / 2 + 0.25, y - sy / 2 - (1.1 if side > 0 else -0.05), y + sy / 2 + (1.1 if side < 0 else -0.05))
                        if not self.fits(storey, room, *walk, 0.0):
                            continue
                    else:
                        x, y = self.x(r) - self.random.random() * CELL, self.y(c) + self.random.random() * CELL
                        if not self.fits(storey, room, x - sx / 2, x + sx / 2, y - sy / 2, y + sy / 2, 1.2):
                            continue
                    self.put(storey, name, x, y, turned)
                    done += 1
                if done < count:
                    short.append(f"{room} {name} {done}/{count}")
        if short:
            print("  置ききれない家具:", ", ".join(short))

    # ---- 立つ所
    def open_points(self, storey, cells, gap=0.75):
        room = lambda r, c: self.at(storey, r, c)
        for r, c in cells:
            for dx in (0.5, 1.0, 1.5):
                for dy in (0.5, 1.0, 1.5):
                    x, y = self.x(r) - dx, self.y(c) + dy
                    if any(a - gap < x < b + gap and d - gap < y < e + gap for a, b, d, e in self.solid[storey]):
                        continue
                    if all(self.at(storey, int((self.x(0) - x - ox) // CELL), int((y + oy - self.y(0)) // CELL)) not in "." and not (storey == 1 and self.is_void(int((self.x(0) - x - ox) // CELL), int((y + oy - self.y(0)) // CELL))) for ox in (-gap, gap) for oy in (-gap, gap)):
                        yield x, y

    def find_solid(self):
        """立つ所を探すための、床の高さにある物の四角。"""
        self.solid = [[], []]
        for s in self.shapes:
            if not s["solid"] or s["name"].startswith(("Floor", "Ceil")):
                continue
            reach = [sum(abs(s["axes"][k][i]) * s["size"][k] / 2 for k in range(3)) for i in range(3)]
            lo, hi = [s["pos"][i] - reach[i] for i in range(3)], [s["pos"][i] + reach[i] for i in range(3)]
            for storey in (0, 1):
                if hi[2] > self.base[storey] + 0.2 and lo[2] < self.base[storey] + 1.9:
                    self.solid[storey].append((lo[0], hi[0], lo[1], hi[1]))

    def gun(self, room, name, near=None):
        """部屋の真ん中 (near があれば、部屋の四角の中の割合 (南から北、西から東)) にいちばん近い、空いた所。"""
        storey, cells = self.cells(room)
        rows, cols = [r for r, _ in cells], [c for _, c in cells]
        fx, fy = near or (0.5, 0.5)
        goal = (self.x(max(rows) + 1) + fx * (max(rows) + 1 - min(rows)) * CELL, self.y(min(cols)) + fy * (max(cols) + 1 - min(cols)) * CELL)
        taken = [g["pos"] for g in self.guns]
        spots = [p for p in self.open_points(storey, cells, 0.42) if all(math.dist(p, t[:2]) > 2.0 or abs(t[2] - self.base[storey]) > 1 for t in taken)]
        x, y = min(spots, key=lambda p: math.dist(p, goal))
        self.guns.append({"gun": name, "pos": [tidy(x), tidy(y), tidy(self.base[storey])]})

    def add_spawns(self, count=24):
        """互いにいちばん遠くなるように選ぶ。いちばん長く見通せる方を向く。"""
        points = []
        for room in self.styles:
            storey, cells = self.cells(room)
            points += [(x, y, storey, room) for x, y in self.open_points(storey, cells, 0.9)]
        away = lambda a, b: math.hypot(a[0] - b[0], a[1] - b[1]) + (9.0 if a[2] != b[2] else 0.0)
        chosen = [min(points, key=lambda p: (p[0] + p[1], p))]
        while len(chosen) < count:
            chosen.append(max(points, key=lambda p: (min(away(p, q) * (0.75 if q[3] == p[3] else 1.0) for q in chosen), p)))
        for x, y, storey, _ in chosen:
            def view(turn):
                for i in range(1, 60):
                    px, py = x + math.cos(turn) * i * 0.4, y + math.sin(turn) * i * 0.4
                    if any(a < px < b and c < py < d for a, b, c, d in self.solid[storey]):
                        return i
                return 60
            turn = max(range(-180, 180, 15), key=lambda d: view(math.radians(d)))
            self.spawns.append({"pos": [tidy(x), tidy(y), tidy(self.base[storey])], "yaw": float(turn)})

    # ---- 明かりと壁の飾り
    def add_lamps(self, spread=4.8):
        """天井の明かり。吹き抜けの部屋は、高い天井と、張り出しの下の両方に付ける。"""
        for room, style in self.styles.items():
            storey, cells = self.cells(room)
            holes = {p for s in self.stairs for p in s["cells"]}
            open_up = [p for p in cells if storey == 0 and self.is_void(*p) and p not in holes]
            tall = len(open_up) > 12
            under = [p for p in cells if p not in holes and not (tall and p in open_up)]
            # 下の部屋の色が1色に染まらないよう、光は白へ寄せる。色は器具と壁の線で見せる。
            soft = "#" + "".join(f"{round(int(style.lamp[i:i + 2], 16) * 0.45 + 255 * 0.55):02X}" for i in (1, 3, 5))
            for group, high in ((open_up if tall else [], True), (under, False)):
                if not group or style.power <= 0:
                    continue
                z = self.base[2 if high or storey == 1 else 1] - SLAB
                for i, (x, y) in enumerate(self.spread_out(group, spread * (1.45 if high else 1.0))):
                    light = {"power": round((250 if high else 62) * style.power), "reach": 13.0 if high else 7.5, "color": soft}
                    if high and i == 0:
                        light["shadow"] = True
                    self.props.append({"prop": "ceiling_light", "at": [tidy(x), tidy(y), tidy(z)], "yaw": 90.0 if self.random.random() < 0.5 else 0.0, "scale": [1.0, 1.0, 1.0] if high else [0.8, 0.7, 0.42], "color": style.lamp, "light": light})

    def spread_out(self, cells, reach):
        """どのますからも reach (m) 以内に1つあるように選ぶ。まだ届かない所の真ん中寄りから順に。"""
        points = [(self.x(r) - CELL / 2, self.y(c) + CELL / 2) for r, c in cells]
        middle = (sum(p[0] for p in points) / len(points), sum(p[1] for p in points) / len(points))
        left, chosen = list(points), []
        while left:
            spot = max(points, key=lambda p: (sum(math.dist(p, q) < reach for q in left), -math.dist(p, middle)))
            chosen.append(spot)
            left = [q for q in left if math.dist(q, spot) >= reach]
        return chosen

    def decorate(self):
        """壁の飾り。当たりがないので薄い物だけ。decor は [(小物, 幅, 高さ, 底の高さ, 倍率, 数, 色)]。"""
        for room, style in self.styles.items():
            storey, cells = self.cells(room)
            for prop, wide, high, bottom, scale, count, color in style.decor:
                done = 0
                for _ in range(200):
                    if done == count:
                        break
                    r, c = self.random.choice(cells)
                    way = self.random.choice("nswe")
                    dr, dc = WAYS[way]
                    if self.at(storey, r + dr, c + dc) == room or self.border(storey, room, self.at(storey, r + dr, c + dc), r, c, way) != "wall":
                        continue
                    side = 1 if way in "ne" else -1
                    if way in "ns":
                        x, y = (self.x(r) if way == "n" else self.x(r + 1)) - side * (THIN + 0.02), self.y(c) + CELL / 2
                        box = (x - 0.1, x + 0.1, y - wide / 2, y + wide / 2)
                        ends = [(r, int((v - self.y(0)) // CELL)) for v in box[2:]]
                    else:
                        x, y = self.x(r) - CELL / 2, (self.y(c) if way == "w" else self.y(c + 1)) - side * (THIN + 0.02)
                        box = (x - wide / 2, x + wide / 2, y - 0.1, y + 0.1)
                        ends = [(int((self.x(0) - v) // CELL), c) for v in box[:2]]
                    if any(self.at(storey, *p) != room or self.at(storey, p[0] + dr, p[1] + dc) == room for p in ends):
                        continue
                    if bottom < 2.0 and any(box[0] < b and box[1] > a and box[2] < e and box[3] > d for a, b, d, e in self.taken[storey] + self.clear[storey]):
                        continue
                    if bottom >= 2.0 and any(box[0] < b and box[1] > a and box[2] < e and box[3] > d for a, b, d, e in self.hung[storey]):
                        continue
                    item = {"prop": prop, "at": [tidy(x), tidy(y), tidy(self.base[storey] + bottom)], "yaw": {"n": 180.0, "s": 0.0, "e": -90.0, "w": 90.0}[way], "scale": [1.0, scale, scale] if not isinstance(scale, (list, tuple)) else list(scale)}
                    if color:
                        item["color"] = color
                    self.props.append(item)
                    (self.taken if bottom < 2.0 else self.hung)[storey].append(box)
                    done += 1

    # ---- 書き出す
    def finish(self, materials, rules, picture, extra_trims=()):
        self.hung = [[], []]
        for room in {n for plan in self.plans for row in plan for n in row} - {"."}:
            assert room in self.styles, f"部屋 {room} の見た目がない"
            ways = len(self.links.get(room, []))
            if ways < 2:
                print(f"  {room}: 出入口が {ways} つ (行き止まり)")
        self.build_stairs()
        self.build_floors()
        self.build_walls()
        for do in getattr(self, "manual", []):
            do()
        self.furnish()
        self.check_stairs()
        self.find_solid()
        self.decorate()
        self.add_lamps()
        for args in self.wanted_guns:
            self.gun(*args)
        self.add_spawns()
        lines = {s.wall: s.line for s in self.styles.values() if s.line}
        trims = [{"match": "Wall" + wall, "material": line, "z": 1.25, "height": 0.09, "out": 0.012} for wall, line in lines.items()]
        trims += [{"match": "Wall", "material": "Trim", "z": 0, "height": 0.14, "out": 0.025}, {"match": "Rail", "material": "Trim", "z": -0.08, "height": 0.08, "out": 0.03},
                  {"match": "Ramp", "material": "Hazard", "z": -0.2, "height": 0.05, "out": 0.02}, *extra_trims]
        shapes = [*rules, {"match": "Rail", "materials": ["Rail"]}, {"match": "Ramp", "materials": ["Ramp"]}, {"match": "Frame", "materials": ["Trim"]}, {"match": "Glow", "materials": ["DoorGlow"]}]
        for part in ("Wall", "High", "Over"):
            shapes += [{"match": f"{part}{w}$", "materials": [w]} for w in sorted({s.wall for s in self.styles.values()})]
        shapes += [{"match": f"Floor{w}$", "materials": [w]} for w in sorted({s.floor for s in self.styles.values()})]
        shapes += [{"match": f"Ceil{w}$", "materials": [w]} for w in sorted({s.ceil for s in self.styles.values()})]
        dressing = {"materials": materials, "shapes": shapes, "trims": trims, "facades": [], "props": self.props, "lights": self.lights, "backdrop": [], **picture, "rain": 0}
        with open(os.path.join(DATA, "maps", self.name + ".json"), "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps({"shapes": self.shapes, "spawns": self.spawns, "guns": self.guns}, ensure_ascii=False, indent="\t") + "\n")
        with open(os.path.join(DATA, "dressing", self.name + ".json"), "w", encoding="utf-8", newline="\n") as f:
            f.write(dump(dressing))
        self.draw()
        print(f"{self.name}: 形 {len(self.shapes)}、小物 {len(self.props)}、明かり {sum('light' in p for p in self.props) + len(self.lights)}、復活 {len(self.spawns)}、銃 {len(self.guns)}")

    def draw(self, scale=12):
        """階ごとに上から見た図。Saved/dev/art/<名前>-plan.png。青は1階、右が2階。"""
        wide, high = int(self.cols * CELL * scale) + 20, int(self.rows * CELL * scale) + 20
        img = [bytearray(b"\x0c\x0c\x14" * (wide * 2)) for _ in range(high)]

        def fill(storey, x0, x1, y0, y1, color):
            left, right = int((y0 - self.y(0)) * scale) + 10 + storey * wide, int((y1 - self.y(0)) * scale) + 10 + storey * wide
            top, low = int((self.x(0) - x1) * scale) + 10, int((self.x(0) - x0) * scale) + 10
            for row in range(max(top, 0), min(low, high)):
                img[row][max(left, 0) * 3:min(right, wide * 2) * 3] = bytes(color) * max(min(right, wide * 2) - max(left, 0), 0)
        for storey in (0, 1):
            for r in range(self.rows):
                for c in range(self.cols):
                    name = self.at(storey, r, c)
                    if name != "." and not (storey == 1 and self.is_void(r, c)):
                        tint = zlib.crc32(name.encode()) & 0xffffff
                        fill(storey, self.x(r + 1), self.x(r), self.y(c), self.y(c + 1), (40 + (tint & 63), 40 + (tint >> 8 & 63), 60 + (tint >> 16 & 63)))
            for a, b, c, d in self.solid[storey]:
                fill(storey, a, b, c, d, (200, 198, 210))
        for s in self.stairs:
            (r0, c0), (r1, c1) = s["cells"][0], s["cells"][-1]
            for storey in (0, 1):
                fill(storey, self.x(max(r0, r1) + 1), self.x(min(r0, r1)), self.y(min(c0, c1)), self.y(max(c0, c1) + 1), (90, 160, 120))
        for items, color in ((self.spawns, (232, 67, 63)), (self.guns, (242, 193, 78))):
            for item in items:
                x, y, z = item["pos"]
                fill(1 if z > 1 else 0, x - 0.35, x + 0.35, y - 0.35, y + 0.35, color)
        raw = b"".join(b"\0" + bytes(row) for row in img)
        chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
        path = os.path.join(DATA, "..", "..", "Saved", "dev", "art", self.name + "-plan.png")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide * 2, high, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def dump(d):
    """見た目の JSON。1つの項目を1行にする (今ある dressing と同じ書き方)。"""
    one = lambda v: json.dumps(v, ensure_ascii=False)
    out = []
    for k, v in d.items():
        if k == "materials":
            out.append(f"\t{one(k)}: {{\n" + ",\n".join(f"\t\t{one(a)}: {one(b)}" for a, b in v.items()) + "\n\t}")
        elif isinstance(v, list) and v:
            out.append(f"\t{one(k)}: [\n" + ",\n".join("\t\t" + one(i) for i in v) + "\n\t]")
        else:
            out.append(f"\t{one(k)}: {one(v)}")
    return "{\n" + ",\n".join(out) + "\n}\n"


def wall(color, color2, pattern=0, wet=0.05, **more):
    return {"parent": "M_Wall", "Pattern": pattern, "Color": color, "Color2": color2, "Wet": wet, **more}


def ground(color, color2, **more):
    return {"parent": "M_Ground", "Color": color, "Color2": color2, "Puddles": 0.0, **more}


def glow(color, power):
    return {"parent": "M_Surface", "Color": color, "Glow": power}
