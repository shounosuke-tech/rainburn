"""3枚の屋内マップで使い回す家具と材質。"""
from floors import glow, ground, wall

METAL = {
    "Trim": wall("#1E1D26", "#2A2834"),
    "Rail": wall("#3A3C48", "#4C4F5C", 2),
    "Ramp": wall("#4E505C", "#62646E", 2),
    "Hazard": {"parent": "M_Surface", "Color": "#C98A2A", "Roughness": 0.7},
    "Machine": wall("#4A5560", "#5E6A76", 2),
    "Locker": wall("#3E5A60", "#527078", 2),
    "Desk": wall("#4A4038", "#5C5048"),
}


def kinds(m):
    """家具の種類。(奥行き, 幅, 高さ)。"""
    m.kind("Crate", (1.2, 1.2, 1.2))
    m.kind("CrateStack", (1.2, 2.5, 2.2), parts=[("Crate", 0, -0.62, 0, (1.2, 1.2, 1.2)), ("Crate", 0, 0.62, 0, (1.2, 1.2, 1.2)), ("CrateTop", 0, -0.4, 1.2, (1.0, 1.0, 1.0))])
    m.kind("Drums", (1.35, 1.35, 0.9), "cylinder", parts=[("Drum", -0.36, -0.36, 0, (0.62, 0.62, 0.9)), ("Drum", -0.36, 0.36, 0, (0.62, 0.62, 0.9)), ("Drum", 0.36, -0.2, 0, (0.62, 0.62, 0.9))])
    m.kind("Vat", (3.0, 3.0, 3.6), "cylinder")
    m.kind("Shelf", (0.6, 2.0, 2.2), wall=True)
    m.kind("ShelfRow", (0.7, 3.0, 2.2), parts=[("Shelf", 0, 0, 0, (0.7, 3.0, 2.2))])
    m.kind("LowWall", (0.4, 2.4, 1.15))
    m.kind("Machine", (1.3, 2.2, 1.5))
    m.kind("MachineWall", (0.9, 1.8, 2.1), wall=True)
    m.kind("Locker", (0.6, 1.8, 2.0), wall=True)
    m.kind("Desk", (0.8, 1.7, 0.85))
    m.kind("DeskWall", (0.7, 2.0, 0.85), wall=True)


RULES = [
    {"match": "Crate", "props": ["crate"], "fit": True},
    {"match": "Drum", "props": ["drum"], "fit": True},
    {"match": "Vat", "props": ["vat"], "fit": True},
    {"match": "Shelf", "props": ["shelf"], "fit": True},
    {"match": "LowWall", "props": ["barrier"], "fit": True},
    {"match": "Machine", "materials": ["Machine"]},
    {"match": "Locker", "materials": ["Locker"]},
    {"match": "Desk", "materials": ["Desk"]},
    {"match": "Pillar", "materials": ["Trim"]},
]
TRIMS = [
    {"match": "Machine", "material": "Trim", "z": 0, "height": 0.12, "out": 0.03},
    {"match": "Machine", "material": "DoorGlow", "z": -0.35, "height": 0.05, "out": 0.012},
    {"match": "Machine", "material": "Trim", "z": -0.06, "height": 0.06, "out": 0.03},
    {"match": "Locker", "material": "Trim", "z": -0.05, "height": 0.05, "out": 0.02},
    {"match": "Locker", "material": "Trim", "z": 0, "height": 0.1, "out": 0.01},
    {"match": "Desk", "material": "Trim", "z": -0.05, "height": 0.05, "out": 0.04},
]
SKY = {"moon_pitch": -55, "moon_yaw": -60, "moon_power": 0.3, "moon_color": "#8FA8E8"}


def picture(ambient, power, fog, fill=0.9, density=0.012):
    return {"sky": {**SKY, "ambient_power": power, "ambient_color": ambient, "fill": fill},
            "fog": {"density": density, "falloff": 0.05, "color": fog, "power": 0.25, "haze": 0.7},
            "picture": {"bloom": 0.7, "vignette": 0.3, "saturation": 1.05, "contrast": 1.05, "exposure": 0}}


# 壁の飾り: (小物, 幅, 高さ, 底の高さ, 倍率 (奥、幅、高さ), 数, 色)
def pipes(n): return ("pipes", 1.4, 3.6, 0.0, (1.0, 1.0, 0.62), n, None)
def screen(n, color): return ("screen", 2.2, 1.2, 1.35, (1.0, 0.7, 0.7), n, color)
def shutter(n): return ("shutter", 2.6, 2.7, 0.0, 1.0, n, None)
def door(n): return ("door", 1.3, 2.6, 0.0, 1.0, n, None)
def fan(n, color): return ("fan", 1.3, 1.3, 2.75, 0.6, n, color)
def vending(n): return ("vending", 1.2, 2.0, 0.0, 1.0, n, None)
