"""軍用車庫 (depot)。48 x 44 m、2階建て。上が車の並ぶ車庫と兵舎、下が整備の広場と、曲がりくねった地下道。"""
import common as c
from floors import Floors, Style, glow, ground, wall

LOW = """
MMMMMMMMtFFFFFFtAAAAAAAA
MMMMMMMMtFFFFFFtAAAAAAAA
MMMMMMMMtFFFFFFtAAAAAAAA
MMMMMMMMtFFFFFFtAAAAAAAA
MMMMMMMMttttttttttAAAAAA
tttttttttPPPPPPPPtAAAAAA
RRRRRRtPPPPPPPPPPtuuuuuu
RRRRRRtPPPPPPPPPPtuBBBBB
RRRRRRtPPPPPPPPPPtuBBBBB
RRRRRRtPPPPPPPPPPtuBBBBB
tttttttPPPPPPPPPPtuBBBBB
wwwwwwwPPPPPPPPPPtuuuuuu
wEEEEEwPPPPPPPPPPtCCCCCC
wEEEEEwwwwwwwwwwwtCCCCCC
wEEEEEwLLLLLLLLLwtCCCCCC
wEEEEEwLLLLLLLLLwtCCCCCC
wwwwwwwLLLLLLLLLwuuuuuuu
SSSSSSwLLLLLLLLLwuDDDDDD
SSSSSSwwwwwwwwwwwuDDDDDD
SSSSSSwKKKKKKKKKwuDDDDDD
SSSSSSwKKKKKKKKKwuDDDDDD
SSSSSSwKKKKKKKKKwuDDDDDD
"""
HIGH = """
VVVVVVVVVVVVVVVVvXXXXXXX
VVVVVVVVVVVVVVVVvXXXXXXX
VVVVVVVVVVVVVVVVvXXXXXXX
VVVVVVVVVVVVVVVVvXXXXXXX
VVVVVVVVVVVVVVVVvvvvvvvv
VVVVVVVVVVVVVVVVvYYYYYYY
ggggggggggggggggvYYYYYYY
QQQQQQgPPPPPPPPPvYYYYYYY
QQQQQQgPPPPPPPPPvYYYYYYY
QQQQQQgPPPPPPPPPvvvvvvvv
QQQQQQgPPPPPPPPPvZZZZZZZ
ggggggggggggggggvZZZZZZZ
HHHHHHHHHgOOOOOOvZZZZZZZ
HHHHHHHHHgOOOOOOvZZZZZZZ
HHHHHHHHHgOOOOOOvvvvvvvv
HHHHHHHHHgOOOOOOvWWWWWWW
HHHHHHHHHgggggggvWWWWWWW
HHHHHHHHHgNNNNNNvWWWWWWW
jjjjjjjjjjNNNNNNvWWWWWWW
JJJJJJJJJjNNNNNNvvvvvvvv
JJJJJJJJJjNNNNNNvUUUUUUU
JJJJJJJJJjNNNNNNvUUUUUUU
"""
m = Floors("depot", LOW, HIGH, heights=(4.0, 5.0), seed=9)
c.kinds(m)
m.kind("Truck", (2.4, 6.0, 2.7))
m.kind("Armored", (2.4, 5.0, 2.3))
m.kind("Bunk", (0.9, 2.1, 1.6))
m.kind("Pillar", (0.8, 0.8, 3.6))
WHITE, AMBER, RED, BLUE, GREEN = "#EAF0FF", "#FFC070", "#FF7A5C", "#9FC4FF", "#C8F0A0"
S = lambda *a, **k: Style(*a, **k)
hall = dict(lamp=WHITE, power=0.75)
m.styles = {
    # 地下
    "P": S("Olive", "Concrete", "Roof", "LineAmber", WHITE, 0.9, goods=[("Armored", 2), ("Truck", 1), ("Pillar", 2), ("CrateStack", 2), ("LowWall", 2), ("Drums", 1)]),
    "M": S("Olive", "Concrete", "Roof", "LineAmber", AMBER, goods=[("Armored", 1), ("Machine", 2), ("MachineWall", 2), ("Drums", 2), ("Pillar", 2)], decor=[c.pipes(2)]),
    "F": S("Rust", "Metal", "Roof", "LineRed", RED, goods=[("Drums", 4), ("MachineWall", 1), ("LowWall", 1)], decor=[c.pipes(2)]),
    "A": S("Olive", "Concrete", "Roof", "LineRed", RED, goods=[("ShelfRow", 4), ("CrateStack", 3), ("Shelf", 2)]),
    "R": S("Grey", "Concrete", "Roof", "LineBlue", BLUE, goods=[("Machine", 2), ("MachineWall", 3)], decor=[c.pipes(2)]),
    "B": S("Grey", "Metal", "Roof", "LineBlue", BLUE, goods=[("MachineWall", 3), ("Machine", 1), ("Desk", 1)], decor=[c.screen(1, BLUE)]),
    "E": S("Olive", "Concrete", "Roof", "LineAmber", AMBER, goods=[("CrateStack", 2), ("ShelfRow", 1), ("Crate", 1)]),
    "L": S("Grey", "Concrete", "Roof", "LineGreen", GREEN, goods=[("ShelfRow", 4), ("CrateStack", 2), ("Pillar", 2)]),
    "C": S("Rust", "Metal", "Roof", "LineRed", RED, goods=[("Drums", 2), ("Machine", 2), ("Crate", 1)], decor=[c.pipes(1)]),
    "S": S("Grey", "Concrete", "Roof", "LineBlue", BLUE, goods=[("Bunk", 4), ("Locker", 2), ("Crate", 1)]),
    "D": S("Olive", "Concrete", "Roof", "LineAmber", AMBER, goods=[("CrateStack", 3), ("Crate", 2), ("Shelf", 2)]),
    "K": S("Grey", "Concrete", "Roof", "LineGreen", GREEN, goods=[("LowWall", 3), ("Pillar", 3), ("Crate", 2)]),
    "t": S("Grey", "Metal", "Roof", "LineAmber", **hall), "u": S("Grey", "Metal", "Roof", "LineRed", **hall), "w": S("Grey", "Concrete", "Roof", "LineBlue", goods=[("Crate", 1)], **hall),
    # 地上
    "V": S("Olive", "Asphalt", "Roof", "LineAmber", WHITE, 1.6, goods=[("Truck", 4), ("Armored", 1), ("CrateStack", 2), ("LowWall", 2), ("Drums", 1)], decor=[c.shutter(5), c.fan(3, AMBER)]),
    "X": S("Grey", "Concrete", "Roof", "LineRed", RED, 1.2, goods=[("ShelfRow", 2), ("Shelf", 3), ("Desk", 1)], decor=[c.door(1)]),
    "Y": S("Olive", "Concrete", "Roof", "LineAmber", AMBER, 1.2, goods=[("Armored", 1), ("Machine", 1), ("MachineWall", 2), ("Drums", 1)], decor=[c.shutter(1)]),
    "Q": S("Blue", "Tiles", "Roof", "LineBlue", BLUE, 1.2, goods=[("Desk", 4), ("DeskWall", 1), ("Locker", 1)], decor=[c.screen(2, BLUE)]),
    "Z": S("Blue", "Tiles", "Roof", "LineBlue", BLUE, 1.2, goods=[("DeskWall", 3), ("Desk", 2), ("MachineWall", 1)], decor=[c.screen(2, BLUE)]),
    "H": S("Grey", "Tiles", "Roof", "LineGreen", WHITE, 1.2, goods=[("Bunk", 7), ("Locker", 4)]),
    "O": S("Blue", "Tiles", "Roof", "LineBlue", WHITE, 1.2, goods=[("Desk", 3), ("Shelf", 1)], decor=[c.screen(1, BLUE)]),
    "N": S("Grey", "Tiles", "Roof", "LineGreen", GREEN, 1.2, goods=[("Desk", 4), ("DeskWall", 2)], decor=[c.vending(2)]),
    "W": S("Olive", "Concrete", "Roof", "LineRed", RED, 1.2, goods=[("ShelfRow", 3), ("CrateStack", 2), ("Shelf", 1)]),
    "U": S("Olive", "Concrete", "Roof", "LineAmber", AMBER, 1.2, goods=[("CrateStack", 1), ("Crate", 2)], decor=[c.shutter(1)]),
    "J": S("Rust", "Metal", "Roof", "LineRed", AMBER, 1.2, goods=[("Machine", 3), ("MachineWall", 2), ("Drums", 1)], decor=[c.pipes(2)]),
    "g": S("Olive", "Metal", "Roof", "LineAmber", lamp=WHITE, power=0.9, goods=[("Crate", 2), ("LowWall", 1)]), "v": S("Grey", "Metal", "Roof", "LineRed", lamp=WHITE, power=0.9, goods=[("Crate", 2)]),
    "j": S("Grey", "Metal", "Roof", "LineBlue", lamp=WHITE, power=0.9),
}
m.rail("P", "g"); m.join("g", "j")
# 地下
m.door("M", "t", 0.4, 2.6, run=0); m.door("M", "t", 0.5, run=1); m.door("F", "t", 0.3, run=0); m.door("F", "t", 0.7, run=1); m.door("F", "t", 0.7, run=2)
m.door("A", "t", 0.3, run=0); m.door("A", "t", 0.5, run=1); m.door("A", "u", 0.6); m.door("t", "P", 0.3, 2.6, run=0); m.door("t", "P", 0.6, 2.6, run=1); m.door("t", "P", 0.6, run=2)
m.door("R", "t", 0.3, run=0); m.door("R", "t", 0.7, run=1); m.door("R", "t", 0.3, run=2); m.door("t", "w", 0.4); m.door("P", "w", 0.4, 2.6, run=0); m.door("t", "u", 0.2); m.door("t", "u", 0.8)
m.door("B", "u", 0.3, run=0); m.door("B", "u", 0.7, run=1); m.door("B", "u", 0.6, run=2); m.door("C", "u", 0.5, run=0); m.door("C", "u", 0.3, run=1); m.door("C", "t", 0.6)
m.door("E", "w", 0.3, run=0); m.door("E", "w", 0.7, run=1); m.door("E", "w", 0.4, run=2); m.door("L", "w", 0.2, run=0); m.door("L", "w", 0.75, run=1); m.door("L", "w", 0.3, run=2); m.door("L", "w", 0.6, run=3)
m.door("S", "w", 0.3, run=0); m.door("S", "w", 0.6, run=1); m.door("K", "w", 0.3, run=0); m.door("K", "w", 0.7, run=1); m.door("K", "w", 0.5, run=2); m.door("u", "w", 0.3); m.door("t", "w", 0.5, run=1)
m.door("D", "u", 0.4, run=0); m.door("D", "u", 0.4, run=1)
# 地上
m.door("V", "g", 0.2, 3.6, top=3.2); m.door("V", "g", 0.8, 3.6, top=3.2); m.door("V", "v", 0.25); m.door("V", "v", 0.8); m.door("X", "v", 0.4, run=0); m.door("X", "v", 0.3, run=1)
m.door("Y", "v", 0.5, run=0); m.door("Y", "v", 0.6, run=1); m.door("Y", "v", 0.6, run=2); m.door("g", "v", 0.5, 1.4, run=0); m.door("g", "v", 0.5, 1.4, run=1); m.door("g", "v", 0.5, 1.4, run=2); m.window("v", "P", 0.5)
m.door("Q", "g", 0.6, run=0); m.door("Q", "g", 0.3, run=1); m.door("Q", "g", 0.6, run=2); m.window("Q", "g", 0.75, run=2); m.door("Z", "v", 0.4, run=0); m.door("Z", "v", 0.5, run=1); m.door("Z", "v", 0.6, run=2)
m.door("H", "g", 0.3, run=0); m.door("H", "g", 0.35, run=1); m.door("H", "j", 0.6); m.door("O", "g", 0.6, run=0); m.door("O", "g", 0.5, run=1); m.door("O", "g", 0.3, run=2); m.door("O", "v", 0.5)
m.door("N", "g", 0.3); m.door("N", "j", 0.4); m.door("N", "v", 0.7); m.door("W", "v", 0.3, run=0); m.door("W", "v", 0.4, run=1); m.door("W", "v", 0.4, run=2); m.door("U", "v", 0.3, run=0)
m.door("J", "j", 0.5, run=0); m.door("J", "j", 0.5, run=1)
m.stair([(9, 8), (8, 8), (7, 8)], "g")
m.stair([(8, 14), (9, 14), (10, 14)], "g")
m.stair([(1, 0), (2, 0), (3, 0)], "V")
m.stair([(1, 23), (2, 23), (3, 23)], "v")
m.stair([(14, 23), (13, 23), (12, 23)], "Z")
m.stair([(20, 0), (19, 0), (18, 0)], "H")
m.stair([(18, 23), (19, 23), (20, 23)], "U")
m.wanted_guns = [("P", "autoshotgun"), ("P", "omen", (0.85, 0.5)), ("M", "lmg"), ("F", "cutter"), ("A", "launcher"), ("R", "ricochet"), ("B", "laser"), ("E", "revolver"), ("L", "shotgun"), ("K", "burst"), ("S", "smg"), ("D", "smg"),
                 ("V", "rifle", (0.4, 0.3)), ("V", "marksman", (0.6, 0.85)), ("X", "railgun"), ("W", "rocket"), ("J", "sniper"), ("Y", "burst"), ("H", "revolver"), ("Q", "frag"), ("O", "smoke"), ("N", "emp"), ("Z", "fire")]
MATERIALS = {
    **c.METAL,
    "DoorGlow": glow("#F2A24E", 4),
    "Concrete": ground("#4C4E4C", "#5C5E5A"), "Asphalt": ground("#34363A", "#42444A"), "Tiles": ground("#5A6068", "#6A7078"), "Metal": wall("#444A4E", "#565C60", 2),
    "Roof": wall("#30333A", "#3C3F48", 2), "Olive": wall("#565C42", "#686E52", 0), "Grey": wall("#62666C", "#74787E", 0), "Rust": wall("#6E4A38", "#805A48", 2), "Blue": wall("#46566C", "#58687E", 0),
    "LineAmber": {"parent": "M_Surface", "Color": "#D09A34", "Roughness": 0.7}, "LineRed": {"parent": "M_Surface", "Color": "#B0483A", "Roughness": 0.7},
    "LineBlue": {"parent": "M_Surface", "Color": "#5A8AC0", "Roughness": 0.7}, "LineGreen": {"parent": "M_Surface", "Color": "#6A9A50", "Roughness": 0.7},
    "Bunk": wall("#4E5A48", "#606C5A", 0),
}
RULES = [{"match": "Truck", "props": ["army_truck"], "fit": True}, {"match": "Armored", "props": ["armored_car"], "fit": True}, {"match": "Bunk", "materials": ["Bunk"]}, {"match": "Pillar", "materials": ["Grey"]}, *c.RULES]
TRIMS = [{"match": "Bunk", "material": "Desk", "z": 0.55, "height": 0.35, "out": 0.02}, {"match": "Bunk", "material": "Trim", "z": 0.0, "height": 0.12, "out": 0.03}, {"match": "Pillar", "material": "Hazard", "z": 0.9, "height": 0.3, "out": 0.012}, *c.TRIMS]
if __name__ == "__main__":
    m.finish(MATERIALS, RULES, c.picture("#BCC4D0", 26, "#242C38"), TRIMS)
