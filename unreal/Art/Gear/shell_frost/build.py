"""冷却弾: 氷のとげが出た光る玉を、金属の輪2本で締めた物。原点は真ん中 (cm)。"""
import math


def build(a):
    core = a.ball((0, 0, 0), 7.0, "Ice", 20)
    spikes = []
    for i in range(14):
        z = 1 - 2 * (i + 0.5) / 14
        flat, angle = math.sqrt(1 - z * z), i * 2.39996
        x, y = math.cos(angle) * flat, math.sin(angle) * flat
        spikes.append(a.limb((x * 5, y * 5, z * 5), (x * 11.5, y * 11.5, z * 11.5), 2.2, 0.3, "Ice", 6))
    rings = [a.ring((0, 0, 0), axis, 7.8, 0.9, "Metal", 28) for axis in ((0, 0, 1), (0, 1, 0))]
    return {"Body": [core, *spikes, *rings]}
