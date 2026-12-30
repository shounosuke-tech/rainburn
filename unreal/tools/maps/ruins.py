"""地下の遺跡 (ruins)。48 x 44 m、2階建て。街の下で掘り出された古い神殿。1階が神殿、2階は発掘隊の足場と詰所。
実在の遺跡、文字、神の姿は写していない。"""
import common as c
from floors import Floors, Style, glow, ground, wall

LOW = """
IIIIIIIIpTTTTTTpCCCCCCCC
IIIIIIIIpTTTTTTpCCCCCCCC
IIIIIIIIpTTTTTTpCCCCCCCC
IIIIIIIIpTTTTTTpCCCCCCCC
IIIIIIIIppppppppCCCCCCCC
IIIIIIIINNNNNNNNNNqqqqqq
rrrrrrrrNNNNNNNNNNqGGGGG
rSSSSSSrNNNNNNNNNNqGGGGG
rSSSSSSrNNNNNNNNNNqGGGGG
rSSSSSSrNNNNNNNNNNqGGGGG
rSSSSSSrNNNNNNNNNNqqqqqq
rSSSSSSrNNNNNNNNNNqLLLLL
rrrrrrrrNNNNNNNNNNqLLLLL
KKKKKKrrNNNNNNNNNNqLLLLL
KKKKKKrssssssssssqqLLLLL
KKKKKKrsWWWWWWWWWsqLLLLL
KKKKKKrsWWWWWWWWWsqqqqqq
KKKKKKrsWWWWWWWWWsEEEEEE
rrrrrrrsWWWWWWWWWsEEEEEE
HHHHHHHsWWWWWWWWWsEEEEEE
HHHHHHHsssssssssssEEEEEE
HHHHHHHHHHssssssEEEEEEEE
"""
HIGH = """
IIIIIIIIaAAAAAAaCCCCCCCC
IIIIIIIIaAAAAAAaCCCCCCCC
IIIIIIIIaAAAAAAaCCCCCCCC
IIIIIIIIaAAAAAAaCCCCCCCC
iiiiiiiiaaaaaaaaXXXXXXXX
iiiiiiiinnnnnnnnnnXXXXXX
BBBBBBBbnNNNNNNNNnDDDDDD
BBBBBBBbnNNNNNNNNnDDDDDD
BBBBBBBbnNNNNNNNNnDDDDDD
bbbbbbbbnNNNNNNNNnDDDDDD
MMMMMMMbnNNNNNNNNndddddd
MMMMMMMbnNNNNNNNNndFFFFF
MMMMMMMbnNNNNNNNNndFFFFF
MMMMMMMbnnnnnnnnnndFFFFF
MMMMMMMmmmmmmmmmmmdFFFFF
OOOOOOOmWWWWWWWWWmdFFFFF
OOOOOOOmWWWWWWWWWmdddddd
OOOOOOOmWWWWWWWWWmeeeeee
OOOOOOOmwwwwwwwwwmeeeeee
OOOOOOOmWWWWWWWWWmeeeeee
OOOOOOOmmmmmmmmmmmeeeeee
........................
"""
m = Floors("ruins", LOW, HIGH, heights=(4.2, 4.0), seed=4)
c.kinds(m)
m.kind("Column", (1.0, 1.0, 3.8))
m.kind("Idol", (2.4, 2.4, 4.2))
m.kind("Brazier", (0.8, 0.8, 1.3))
m.kind("Block", (1.2, 1.8, 1.1))
m.kind("BlockTall", (1.2, 1.2, 2.2))
m.kind("Tomb", (1.3, 2.6, 1.0))
FIRE, SUN, JADE, WORK, COLD = "#FF9A4A", "#FFC98A", "#7FE8CC", "#EAF0FF", "#9FB8FF"
S = lambda *a, **k: Style(*a, **k)
passage = dict(lamp=FIRE, power=0.7)
m.styles = {
    # 1階: 神殿
    "N": S("Sand", "Slabs", "Rock", "LineGold", SUN, 0.9, goods=[("Idol", 1), ("Column", 6), ("Block", 4), ("Brazier", 2)]),
    "I": S("Sand", "Slabs", "Rock", "LineGold", FIRE, 0.9, goods=[("Idol", 1), ("Column", 4), ("Brazier", 2), ("Block", 2)]),
    "T": S("Dark", "Slabs", "Rock", "LineGold", SUN, goods=[("Tomb", 3), ("Brazier", 2), ("BlockTall", 1)]),
    "C": S("Moss", "Dirt", "Rock", "LineJade", JADE, 0.9, goods=[("Column", 5), ("Block", 4), ("BlockTall", 2)]),
    "S": S("Dark", "Slabs", "Rock", "LineGold", FIRE, goods=[("Tomb", 4), ("Column", 1), ("Brazier", 1)]),
    "G": S("Moss", "Dirt", "Rock", "LineJade", JADE, goods=[("Tomb", 2), ("BlockTall", 2), ("Block", 1)]),
    "L": S("Sand", "Slabs", "Rock", "LineGold", SUN, goods=[("Column", 4), ("Block", 1), ("Brazier", 1)]),
    "K": S("Moss", "Dirt", "Rock", "LineJade", JADE, goods=[("Tomb", 3), ("Column", 1), ("BlockTall", 1)]),
    "W": S("Moss", "Slabs", "Rock", "LineJade", JADE, 1.0, goods=[("Column", 4), ("BlockTall", 3), ("Block", 3)]),
    "H": S("Sand", "Dirt", "Rock", "LineGold", FIRE, goods=[("Block", 3), ("BlockTall", 1), ("Crate", 1)]),
    "E": S("Dark", "Dirt", "Rock", "LineGold", SUN, goods=[("Column", 2), ("Block", 2), ("CrateStack", 1)]),
    "p": S("Sand", "Dirt", "Rock", None, **passage), "q": S("Moss", "Dirt", "Rock", None, goods=[("Block", 1)], **passage),
    "r": S("Dark", "Dirt", "Rock", None, goods=[("Block", 1)], **passage), "s": S("Sand", "Dirt", "Rock", None, goods=[("Block", 1)], **passage),
    # 2階: 発掘隊
    "A": S("Dark", "Slabs", "Rock", "LineGold", FIRE, goods=[("Tomb", 2), ("BlockTall", 2), ("Brazier", 1)]),
    "B": S("Camp", "Planks", "Rock", "LineWork", WORK, goods=[("Desk", 3), ("Shelf", 2), ("Crate", 1)], decor=[c.screen(1, "#8AB4FF")]),
    "D": S("Camp", "Planks", "Rock", "LineWork", WORK, goods=[("Desk", 2), ("DeskWall", 1), ("Shelf", 2), ("Crate", 1)], decor=[c.screen(1, "#8AB4FF")]),
    "M": S("Camp", "Planks", "Rock", "LineWork", WORK, goods=[("Machine", 2), ("CrateStack", 2), ("ShelfRow", 1)]),
    "F": S("Rough", "Dirt", "Rock", "LineWork", SUN, goods=[("CrateStack", 2), ("Block", 2), ("Machine", 1)]),
    "O": S("Rough", "Dirt", "Rock", "LineWork", WORK, goods=[("BlockTall", 2), ("Machine", 1), ("CrateStack", 1), ("Drums", 2)]),
    "e": S("Rough", "Dirt", "Rock", "LineWork", COLD, goods=[("CrateStack", 2), ("Drums", 1), ("Block", 2)]),
    "a": S("Rough", "Dirt", "Rock", None, **passage), "b": S("Rough", "Planks", "Rock", None, **passage), "d": S("Rough", "Planks", "Rock", None, goods=[("Crate", 1)], **passage),
    "m": S("Rough", "Dirt", "Rock", None, goods=[("Block", 1)], **passage),
    "i": S("Sand", "Planks", "Rock", None, FIRE, 0.7, goods=[("Crate", 2)]), "X": S("Moss", "Planks", "Rock", None, JADE, 0.8, goods=[("Crate", 2), ("LowWall", 1)]),
    "n": S("Sand", "Planks", "Rock", None, SUN, 0.6, goods=[("LowWall", 1), ("Crate", 1)]), "w": S("Moss", "Planks", "Rock", None, JADE, 0),
}
for a, b in (("I", "i"), ("C", "X"), ("N", "n"), ("W", "w")):
    m.rail(a, b)
m.join("r", "s"); m.join("q", "s")
# 1階
m.door("I", "p", 0.3); m.door("I", "N", 0.5); m.door("I", "r", 0.3); m.door("T", "p", 0.25, run=0); m.door("T", "p", 0.7, run=1); m.door("T", "p", 0.3, run=2)
m.door("p", "N", 0.5, 3.0); m.door("p", "C", 0.3); m.door("C", "N", 0.5); m.door("C", "q", 0.6); m.door("N", "q", 0.25); m.door("N", "q", 0.8)
m.door("N", "r", 0.3); m.door("N", "r", 0.75); m.door("S", "r", 0.7, run=0); m.door("S", "r", 0.3, run=1); m.door("S", "r", 0.4, run=2); m.door("S", "r", 0.6, run=3)
m.door("G", "q", 0.3, run=0); m.door("G", "q", 0.7, run=1); m.door("G", "q", 0.5, run=2); m.door("L", "q", 0.25, run=0); m.door("L", "q", 0.3, run=1); m.door("L", "q", 0.75, run=2)
m.door("K", "r", 0.2, run=0); m.door("K", "r", 0.7, run=0); m.door("K", "r", 0.4, run=1); m.door("N", "s", 0.5, 2.6)
m.door("W", "s", 0.2, run=0); m.door("W", "s", 0.75, run=1); m.door("W", "s", 0.5, run=2); m.door("W", "s", 0.35, run=3)
m.door("H", "r", 0.7); m.door("H", "s", 0.5, run=0); m.door("H", "s", 0.5, run=1); m.door("E", "s", 0.5, run=0); m.door("E", "q", 0.7); m.door("E", "s", 0.5, run=1)
# 2階
m.door("i", "a", 0.5, 1.4); m.door("i", "n", 0.5, 1.4); m.door("i", "b", 0.9); m.door("a", "A", 0.7, run=0); m.door("a", "A", 0.3, run=1); m.door("a", "n", 0.4, 2.6); m.door("a", "X", 0.5, 1.4)
m.door("X", "n", 0.5, 1.4); m.door("X", "D", 0.6); m.door("B", "b", 0.3, run=0); m.door("B", "b", 0.5, run=1); m.door("b", "n", 0.6); m.door("b", "M", 0.3, run=0); m.door("b", "M", 0.6, run=1)
m.door("n", "D", 0.6); m.door("D", "d", 0.6); m.door("n", "d", 0.5, run=0); m.door("n", "m", 0.5, 2.6); m.door("M", "m", 0.5, 1.4); m.door("M", "O", 0.4); m.door("b", "m", 0.5, 1.4)
m.door("d", "F", 0.3, run=0); m.door("d", "F", 0.5, run=1); m.door("d", "F", 0.4, run=2); m.door("m", "d", 0.5); m.door("m", "O", 0.7); m.door("m", "w", 0.5, 1.4, run=0); m.door("m", "w", 0.5, 1.4, run=1)
m.window("m", "W", 0.3, run=0); m.window("m", "W", 0.6, run=1); m.door("m", "e", 0.6); m.door("d", "e", 0.6)
m.stair([(1, 0), (2, 0), (3, 0)], "i")
m.stair([(1, 23), (2, 23), (3, 23)], "X")
m.stair([(10, 9), (11, 9), (12, 9)], "n")
m.stair([(8, 16), (7, 16), (6, 16)], "n")
m.stair([(19, 0), (19, 1), (19, 2)], "O")
m.stair([(17, 23), (18, 23), (19, 23)], "e")
m.wanted_guns = [("N", "rocket", (0.3, 0.6)), ("I", "omen", (0.25, 0.3)), ("I", "revolver", (0.7, 0.6)), ("T", "shotgun"), ("C", "burst", (0.5, 0.4)), ("S", "cutter"), ("G", "smg"), ("L", "ricochet"), ("K", "autoshotgun"), ("W", "launcher"),
                 ("H", "smg"), ("E", "lmg"), ("A", "railgun"), ("B", "marksman"), ("F", "laser"), ("w", "sniper"), ("O", "rifle"), ("D", "frag"), ("M", "fire"), ("e", "smoke"), ("n", "emp", (0.0, 0.5))]
MATERIALS = {
    **c.METAL,
    "Trim": wall("#3A3228", "#4A4034"), "Rail": wall("#6A5A42", "#7C6A50", 0), "Ramp": wall("#6E6450", "#7E745E", 0),
    "Hazard": {"parent": "M_Surface", "Color": "#C98A2A", "Roughness": 0.7},
    "DoorGlow": glow("#4FE0C0", 4),
    "Slabs": ground("#6A604E", "#7C715C"), "Dirt": ground("#4E4436", "#5E5342", Step="dirt"), "Planks": wall("#6A4E34", "#7C5E42", 0),
    "Rock": wall("#3E372C", "#4C4438", 0), "Rough": wall("#5A4F3E", "#6C604C", 0), "Camp": wall("#5C6660", "#6C7670", 0),
    "Sand": wall("#8A7A5C", "#9E8E6E", 1), "Dark": wall("#5C5242", "#6E6350", 1), "Moss": wall("#56604A", "#68745A", 1),
    "LineGold": {"parent": "M_Surface", "Color": "#B98A3C", "Roughness": 0.45}, "LineJade": glow("#4FE0C0", 1.2), "LineWork": {"parent": "M_Surface", "Color": "#C98A2A", "Roughness": 0.7},
}
RULES = [{"match": "Column", "props": ["ruin_column"], "fit": True}, {"match": "Idol", "props": ["idol"], "fit": True},
         {"match": "Brazier", "props": ["brazier"], "fit": True, "light": {"power": 26, "reach": 6.0, "color": "#FF8A3A"}},
         {"match": "Block", "materials": ["Sand"]}, {"match": "Tomb", "materials": ["Dark"]}, *c.RULES]
TRIMS = [{"match": "Tomb", "material": "Rough", "z": -0.2, "height": 0.2, "out": 0.08}, {"match": "Tomb", "material": "LineGold", "z": 0.45, "height": 0.05, "out": 0.012}, {"match": "Block", "material": "Rough", "z": 0.0, "height": 0.12, "out": 0.05}, *c.TRIMS]
if __name__ == "__main__":
    m.finish(MATERIALS, RULES, c.picture("#D0C8B8", 24, "#40301C"), TRIMS)
