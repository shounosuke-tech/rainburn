"""化学工場 (chemical)。48 x 44 m、2階建て。真ん中の反応室は吹き抜けで、2階の回廊が囲む。"""
import common as c
from floors import Floors, Style, glow, ground, wall

LOW = """
LLLLLLLLcPPPPPPcTTTTTTTT
LLLLLLLLcPPPPPPcTTTTTTTT
LLLLLLLLcPPPPPPcTTTTTTTT
LLLLLLLLcPPPPPPcTTTTTTTT
LLLLLLLLccccccccTTTTTTTT
LLLLLLLLRRRRRRRRTTTTTTTT
KKKKddddRRRRRRRReeeeNNNN
KKKKdSSSRRRRRRRRFFFeNNNN
KKKKdSSSRRRRRRRRFFFeNNNN
dddddSSSRRRRRRRRFFFeeeee
MMMMdSSSRRRRRRRRFFFeXXXX
MMMMdSSSRRRRRRRRFFFeXXXX
MMMMffffffffffffffffXXXX
MMMMMfBBBBBBBfHHHHHfXXXX
MMMMMfBBBBBBBfHHHHHfXXXX
MMMMMfBBBBBBBfHHHHHfffff
OOOOOfBBBBBBBfHHHHHfYYYY
OOOOOfBBBBBBBfHHHHHfYYYY
OOOOOfffffffffHHHHHfYYYY
OOOOOfDDDDDDDDDDDDDfYYYY
OOOOOfDDDDDDDDDDDDDfYYYY
OOOOOfDDDDDDDDDDDDDfYYYY
"""
HIGH = """
LLLLLLLLaAAAAAAaTTTTTTTT
LLLLLLLLaAAAAAAaTTTTTTTT
LLLLLLLLaAAAAAAaTTTTTTTT
LLLLLLLLaAAAAAAaTTTTTTTT
qqqqqqqqaaaaaaaapppppppp
qqqqqqqqggggggggpppppppp
UUUUUuuugRRRRRRgvvVVVVVV
UUUUUuuugRRRRRRgvvVVVVVV
UUUUUuuugRRRRRRgvvVVVVVV
UUUUUuuugRRRRRRgvvVVVVVV
WWWWWuuugRRRRRRgvvZZZZZZ
WWWWWuuuggggggggvvZZZZZZ
WWWWWwwwwwwwwwwwwwZZZZZZ
JJJJJwBBBBBBBwIIIIIiiiii
JJJJJwBBBBBBBwIIIIIiiiii
JJJJJwBBBBBBBwIIIIIiiiii
JJJJJwbbbbbbbwIIIIIiiiii
JJJJJwwwwwwwwwwwwwwiiiii
........................
........................
........................
........................
"""
m = Floors("chemical", LOW, HIGH, seed=11)
c.kinds(m)
GREEN, AMBER, CYAN, PINK, WHITE = "#9BFF8A", "#FFB65C", "#8FE0F2", "#FF9AC0", "#E6EEFF"
S = lambda *a, **k: Style(*a, **k)
hall = dict(lamp=WHITE, power=0.8)
m.styles = {
    # 1階
    "L": S("Yellow", "Concrete", "Roof", "LineAmber", AMBER, goods=[("CrateStack", 4), ("Crate", 3), ("LowWall", 1), ("ShelfRow", 2)], decor=[c.shutter(3), c.fan(2, AMBER)]),
    "P": S("Teal", "Grate", "Roof", "LineCyan", CYAN, goods=[("Machine", 4), ("Drums", 1), ("MachineWall", 1)], decor=[c.pipes(3)]),
    "T": S("Green", "Grate", "Roof", "LineGreen", GREEN, goods=[("Vat", 4), ("Drums", 3), ("LowWall", 1)], decor=[c.pipes(4), c.fan(2, GREEN)]),
    "R": S("Steel", "Grate", "Roof", "LineGreen", GREEN, 1.1, goods=[("Vat", 3), ("Machine", 3), ("LowWall", 2)], decor=[]),
    "K": S("White", "Tiles", "Panel", "LineCyan", WHITE, goods=[("Locker", 4), ("Desk", 1)], decor=[c.vending(1)]),
    "S": S("Yellow", "Concrete", "Panel", "LineAmber", AMBER, goods=[("Shelf", 3), ("Crate", 2)]),
    "F": S("Teal", "Grate", "Roof", "LineCyan", CYAN, goods=[("MachineWall", 2), ("Drums", 1)], decor=[c.pipes(1)]),
    "N": S("White", "Tiles", "Panel", "LinePink", PINK, goods=[("MachineWall", 3), ("Desk", 1)], decor=[c.screen(1, PINK)]),
    "M": S("Green", "Tiles", "Roof", "LineGreen", GREEN, goods=[("Vat", 2), ("Drums", 2), ("MachineWall", 2)], decor=[c.pipes(2)]),
    "X": S("White", "Tiles", "Panel", "LineCyan", CYAN, goods=[("DeskWall", 3), ("Desk", 2), ("Shelf", 1)], decor=[c.screen(1, CYAN)]),
    "B": S("Rust", "Grate", "Roof", "LineAmber", AMBER, goods=[("Machine", 4), ("Vat", 1), ("Drums", 1)], decor=[c.pipes(3)]),
    "H": S("Steel", "Concrete", "Roof", "LinePink", PINK, goods=[("Machine", 3), ("MachineWall", 2), ("Crate", 1)], decor=[c.pipes(2)]),
    "O": S("White", "Tiles", "Panel", "LineCyan", CYAN, goods=[("ShelfRow", 3), ("CrateStack", 1), ("Shelf", 1)], decor=[c.door(1)]),
    "D": S("Yellow", "Concrete", "Roof", "LineAmber", AMBER, goods=[("Drums", 6), ("ShelfRow", 3), ("CrateStack", 2)], decor=[c.shutter(3)]),
    "Y": S("Green", "Grate", "Roof", "LineGreen", GREEN, goods=[("Vat", 1), ("Drums", 2), ("Machine", 2)], decor=[c.pipes(2)]),
    "c": S("Steel", "Grate", "Roof", "LineAmber", **hall), "d": S("Steel", "Grate", "Roof", "LineCyan", **hall),
    "e": S("Steel", "Grate", "Roof", "LinePink", **hall), "f": S("Steel", "Grate", "Roof", "LineGreen", goods=[("Crate", 1)], **hall),
    # 2階
    "A": S("White", "Tiles", "Panel", "LinePink", PINK, goods=[("DeskWall", 3), ("Desk", 3), ("MachineWall", 1)], decor=[c.screen(2, PINK)]),
    "U": S("White", "Tiles", "Panel", "LineCyan", CYAN, goods=[("Desk", 3), ("DeskWall", 2), ("Shelf", 2)], decor=[c.screen(1, CYAN)]),
    "V": S("White", "Tiles", "Panel", "LineCyan", CYAN, goods=[("Desk", 4), ("DeskWall", 2), ("Locker", 1)], decor=[c.screen(1, CYAN)]),
    "W": S("Yellow", "Concrete", "Panel", "LineAmber", AMBER, goods=[("ShelfRow", 1), ("Shelf", 2), ("Crate", 1)]),
    "Z": S("White", "Tiles", "Panel", "LinePink", PINK, goods=[("Locker", 3), ("Desk", 2)], decor=[c.vending(1)]),
    "J": S("Teal", "Grate", "Roof", "LineCyan", CYAN, goods=[("Machine", 2), ("MachineWall", 2)], decor=[c.fan(1, CYAN)]),
    "I": S("Rust", "Grate", "Roof", "LineAmber", AMBER, goods=[("Machine", 2), ("Drums", 1), ("MachineWall", 1)], decor=[c.pipes(1)]),
    "i": S("Yellow", "Concrete", "Roof", "LineAmber", AMBER, goods=[("CrateStack", 2), ("ShelfRow", 2), ("Drums", 1)], decor=[c.fan(1, AMBER)]),
    "a": S("Steel", "Grate", "Roof", "LinePink", **hall), "u": S("Steel", "Grate", "Roof", "LineCyan", goods=[("LowWall", 1)], **hall), "v": S("Steel", "Grate", "Roof", "LineCyan", **hall),
    "w": S("Steel", "Grate", "Roof", "LineGreen", **hall), "b": S("Rust", "Grate", "Roof", "LineAmber", AMBER, 0.6),
    "q": S("Yellow", "Grate", "Roof", "LineAmber", AMBER, 0.8, goods=[("Crate", 2)]), "p": S("Green", "Grate", "Roof", "LineGreen", GREEN, 0.8, goods=[("Drums", 1), ("LowWall", 1)]),
    "g": S("Steel", "Grate", "Roof", "LineGreen", WHITE, 0.5),
}
for a, b in (("L", "q"), ("T", "p"), ("R", "g"), ("B", "b")):
    m.rail(a, b)
m.join("d", "f")
# 1階の扉
m.door("L", "c", 0.35); m.door("L", "d", 0.75); m.door("L", "R", 0.5)
m.door("P", "c", 0.3, run=0); m.door("P", "c", 0.7, run=1); m.door("P", "c", 0.3, run=2)
m.door("c", "T", 0.3); m.door("c", "R", 0.7, 2.6); m.door("R", "T", 0.5); m.door("T", "e", 0.2)
m.door("K", "d", 0.25, run=0); m.door("K", "d", 0.7, run=1); m.door("d", "S", 0.9, 1.6); m.door("S", "R", 0.2); m.window("S", "R", 0.75)
m.door("R", "F", 0.9, 1.6); m.door("F", "e", 0.25); m.door("F", "f", 0.5); m.door("R", "f", 0.5, 2.6); m.door("R", "e", 0.5)
m.door("e", "N", 0.7, run=0); m.door("e", "N", 0.3, run=1); m.door("e", "X", 0.5); m.door("e", "f", 0.5)
m.door("M", "f", 0.7, run=0); m.door("M", "d", 0.5); m.door("X", "f", 0.35, run=0); m.door("X", "f", 0.7, run=1)
m.door("B", "f", 0.25, run=0); m.door("B", "f", 0.75, run=1); m.door("B", "f", 0.6, run=2)
m.door("H", "f", 0.3, run=0); m.door("H", "f", 0.6, run=1); m.door("H", "D", 0.5)
m.door("M", "O", 0.3); m.door("O", "f", 0.2, run=0); m.door("O", "f", 0.85, run=0)
m.door("D", "f", 0.2, run=0); m.door("D", "f", 0.5, run=1); m.door("D", "f", 0.5, run=2); m.door("Y", "f", 0.15, run=0); m.door("Y", "f", 0.7, run=1)
# 2階の扉
m.door("q", "a", 0.3); m.door("q", "g", 0.5); m.door("A", "a", 0.3, run=0); m.door("A", "a", 0.6, run=1); m.door("A", "a", 0.7, run=2)
m.door("a", "p", 0.5); m.door("g", "p", 0.5); m.door("a", "g", 0.5, 3.0); m.window("a", "T", 0.3)
m.door("q", "u", 0.4); m.door("U", "u", 0.25); m.door("W", "u", 0.4); m.door("u", "g", 0.6); m.window("u", "g", 0.2)
m.door("g", "v", 0.4); m.door("v", "V", 0.6); m.door("v", "Z", 0.3); m.door("V", "Z", 0.7); m.door("p", "V", 0.8); m.door("v", "p", 0.5)
m.door("g", "w", 0.5, 2.6); m.door("u", "w", 0.5); m.door("v", "w", 0.5); m.door("W", "w", 0.5, 1.6); m.door("W", "J", 0.3); m.door("J", "w", 0.8)
m.door("U", "W", 0.3); m.window("w", "B", 0.3, run=0); m.window("w", "B", 0.5, run=1); m.door("w", "b", 0.5, 1.4, run=0); m.door("w", "b", 0.5, 1.4, run=1)
m.door("I", "w", 0.25, run=0); m.door("I", "w", 0.6, run=1); m.door("I", "i", 0.4); m.door("i", "w", 0.5, 1.4); m.door("i", "Z", 0.6)
# 坂
m.stair([(1, 0), (2, 0), (3, 0)], "q")
m.stair([(1, 23), (2, 23), (3, 23)], "p")
m.stair([(8, 5), (9, 5), (10, 5)], "u")
m.stair([(10, 16), (9, 16), (8, 16)], "v")
m.stair([(20, 0), (19, 0), (18, 0)], "J")
m.wanted_guns = [("R", "launcher"), ("B", "omen"), ("L", "burst", (0.8, 0.7)), ("T", "autoshotgun"), ("P", "smg"), ("D", "shotgun"), ("Y", "ricochet"), ("O", "revolver"), ("N", "laser"), ("M", "cutter"),
                 ("A", "marksman"), ("V", "rifle"), ("i", "railgun"), ("J", "lmg"), ("b", "sniper"), ("g", "rocket", (0.1, 0.5)), ("X", "frag"), ("K", "smoke"), ("Z", "fire"), ("U", "emp")]
MATERIALS = {
    **c.METAL,
    "DoorGlow": glow("#6BE07A", 5),
    "Concrete": ground("#4A4C52", "#5A5C62"), "Tiles": ground("#5C666C", "#6C767C"),
    "Grate": wall("#3C444C", "#4E5862", 2, Step="metal"),
    "Roof": wall("#2C3038", "#383C46", 2), "Panel": wall("#565A62", "#666A72"),
    "Steel": wall("#4A525C", "#5C6670", 2), "White": wall("#8E9498", "#A0A6AA", 0), "Teal": wall("#33585C", "#456E72", 2),
    "Green": wall("#3F5A44", "#527058", 2), "Yellow": wall("#7C6A3A", "#8E7C4C", 0), "Rust": wall("#6A4434", "#7E5644", 2),
    "LineAmber": glow("#F2A24E", 1.6), "LineCyan": glow("#3FD0D8", 1.6), "LineGreen": glow("#6BE07A", 1.6), "LinePink": glow("#E86BB0", 1.6),
}
if __name__ == "__main__":
    m.finish(MATERIALS, c.RULES, c.picture("#B8CCC4", 26, "#204038"), c.TRIMS)
