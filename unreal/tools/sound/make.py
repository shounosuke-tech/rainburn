"""効果音を作る。できた wav は unreal/Art/Audio/<名前>/ に入る。その後に art build Audio/<名前>。

使い方 (リポジトリ直下から。Python は Unreal に付いている物でよい):
    python -m pip install --target unreal/Saved/dev/python numpy
    PYTHONPATH=unreal/Saved/dev/python python unreal/tools/sound/make.py [名前…]

大きさは、Godot 版の同じ名前の音にそろえる (釣り合いは遊んで決めてあるため)。LOUDER で差を付ける。
"""
import glob
import os
import sys

import numpy as np

from synth import Bench, fade_out, loudness, read_wav, save

OLD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "sounds")
ORIGIN = "自作 (AI が書いた unreal/tools/sound/make.py の計算で合成)。録音や既存の音源は使っていない"
LOUDER = {}


def shot(b, crack=1.0, crack_low=1800, body=1.0, body_high=1500, body_decay=0.055, thump=1.0, thump_from=190, thump_to=52, thump_decay=0.07, tail=0.5, tail_decay=0.13, mech=0.35, mech_at=0.045, mech_pitch=2400, drive=3.2, wet=0.35, size=1.0):
    """実弾の銃声: 破裂、胴の鳴り、低い突き上げ、機械の戻り、路地の響き。"""
    b.add(b.noise(0.04, crack_low, 15000, 0.0055), 0, 1.5 * crack)
    b.add(b.noise(0.03, 700, 5000, 0.009), 0.0006, 1.2 * crack)
    b.add(b.noise(0.4, 130, body_high, body_decay, attack=0.001), 0.0008, 3.0 * body)
    b.add(b.sweep(0.35, thump_from, thump_to, 0.022, thump_decay, shape=1.6), 0, 1.15 * thump)
    b.drive(drive)
    b.add(b.noise(0.8, 240, 2600, tail_decay, attack=0.006, power=0.8), 0.012, 0.9 * tail)
    if mech > 0:
        b.click(mech_at, mech_pitch, mech)
        b.click(mech_at + 0.028, mech_pitch * 0.78, mech * 0.7)
    return b.alley(wet, size)


def shoot_handgun(b): return shot(b, body=0.8, body_high=2100, body_decay=0.035, thump=0.75, thump_from=240, thump_to=78, thump_decay=0.045, tail=0.35, tail_decay=0.09, mech=0.4, mech_at=0.038, mech_pitch=3000, wet=0.3, size=0.85)
def shoot_smg(b): return shot(b, crack=0.75, body=0.75, body_high=1700, body_decay=0.026, thump=0.65, thump_from=210, thump_to=88, thump_decay=0.032, tail=0.22, tail_decay=0.06, mech=0.45, mech_at=0.026, mech_pitch=2700, drive=2.8, wet=0.22, size=0.7)
def shoot_rifle(b): return shot(b, crack=1.1, body_high=1600, body_decay=0.045, thump_decay=0.055, tail=0.42, tail_decay=0.11, mech=0.34, mech_at=0.034, mech_pitch=2300, wet=0.32)
def shoot_lmg(b): return shot(b, crack=0.95, body=1.25, body_high=1150, body_decay=0.06, thump=1.2, thump_from=165, thump_to=48, thump_decay=0.075, tail=0.45, tail_decay=0.12, mech=0.5, mech_at=0.04, mech_pitch=1650, drive=3.8, wet=0.32)
def shoot_shotgun(b): return shot(b, crack=0.9, crack_low=1300, body=1.6, body_high=1000, body_decay=0.1, thump=1.5, thump_from=150, thump_to=38, thump_decay=0.12, tail=0.8, tail_decay=0.2, mech=0, drive=4.5, wet=0.45, size=1.25)


def shoot_sniper(b):
    b.add(b.noise(0.02, 3500, 17000, 0.003), 0, 1.6)
    shot(b, crack=1.6, crack_low=2300, body=1.25, body_high=1250, body_decay=0.08, thump=1.35, thump_from=170, thump_to=40, thump_decay=0.11, tail=1.0, tail_decay=0.34, mech=0, drive=4.2, wet=0.6, size=1.7)
    return b.add(b.noise(0.9, 300, 1400, 0.3, attack=0.02), 0.19, 0.22)


def shoot_laser(b):
    """短い光の束: 高い所から落ちる音と、電気のざらつき。"""
    b.add(b.sweep(0.12, 5200, 620, 0.014, 0.034, shape=2.2), 0, 0.8)
    b.add(b.sweep(0.12, 2650, 305, 0.016, 0.042, shape=3.0), 0, 0.7)
    t = b.time(0.12)
    b.add(np.sin(2 * np.pi * 118 * t + 5 * np.sin(2 * np.pi * 236 * t)) * np.exp(-t / 0.03), 0, 0.45)
    b.add(b.noise(0.05, 4000, 14000, 0.008), 0, 0.6)
    return b.drive(1.8).alley(0.22, 0.6, 5200)


def shoot_ricochet(b):
    """ばねのように弾む、丸い低音と金属の輪。"""
    t = b.time(0.4)
    pitch = 150 + 260 * np.exp(-t / 0.03) + 26 * np.sin(2 * np.pi * 27 * t) * np.exp(-t / 0.12)
    b.add(np.tanh(2.2 * np.sin(2 * np.pi * np.cumsum(pitch) / b.rate)) * np.exp(-t / 0.09), 0, 1.0)
    b.add(b.ring(0.4, [(920, 1), (1480, 0.7), (2390, 0.5), (3710, 0.3)], 0.075), 0.002, 0.38)
    b.add(b.noise(0.06, 900, 9000, 0.008), 0, 1.0)
    return b.drive(2.0).alley(0.35, 0.9, 4200)


def shoot_cutter(b):
    """刃のかけらが飛ぶ: 鋭い擦れと、短い金属音。"""
    b.add(b.noise(0.08, 3200, 12000, 0.014), 0, 1.3)
    b.add(b.ring(0.12, [(2750, 1), (4130, 0.8), (5870, 0.5), (7900, 0.3)], 0.022), 0, 0.5)
    b.add(b.sweep(0.1, 420, 130, 0.01, 0.022, shape=2.0), 0, 0.8)
    return b.drive(1.9).alley(0.15, 0.5, 6000)


def turret_shot(b): return shot(b, crack=0.8, body=0.7, body_high=2300, body_decay=0.024, thump=0.6, thump_from=320, thump_to=120, thump_decay=0.03, tail=0.2, tail_decay=0.05, mech=0.5, mech_at=0.03, mech_pitch=3400, wet=0.25, size=0.7)


def hit(b):
    """当てた知らせ。乾いた短い音。銃声の中でも聞こえる高さに置く。"""
    b.add(b.ring(0.07, [(1850, 1), (2790, 0.45)], 0.014), 0, 0.9)
    b.add(b.noise(0.03, 2500, 9000, 0.004), 0, 0.8)
    return b.add(b.sweep(0.05, 520, 210, 0.008, 0.016), 0, 0.6).drive(1.6)


def headshot(b):
    """弱点。当たりより高く、澄んだ金属が二段に鳴る。"""
    b.add(b.ring(0.3, [(2640, 1), (3960, 0.6), (5310, 0.35), (7040, 0.2)], 0.075), 0, 0.9)
    b.add(b.ring(0.25, [(3520, 1), (5280, 0.5)], 0.07), 0.035, 0.7)
    b.add(b.noise(0.03, 3000, 14000, 0.004), 0, 1.0)
    return b.add(b.sweep(0.06, 700, 240, 0.01, 0.02), 0, 0.6).drive(1.5)


def down(b):
    """倒した。低い一撃の上に、上がる2音。"""
    b.add(b.sweep(0.3, 180, 48, 0.03, 0.09, shape=1.8), 0, 1.1)
    b.add(b.noise(0.1, 800, 6000, 0.018), 0, 0.8)
    for i, pitch in enumerate((587.3, 880.0)):
        b.add(b.ring(0.45, [(pitch, 1), (pitch * 2, 0.5), (pitch * 3.01, 0.25)], 0.13, attack=0.002), 0.03 + i * 0.075, 0.55)
    return b.drive(1.5).alley(0.25, 1.0, 6000)


def wall(b):
    """弾が壁に当たる。砕ける音と、細かいかけら。"""
    b.add(b.noise(0.12, 500, 7000, 0.014), 0, 1.4)
    b.add(b.sweep(0.06, 300, 110, 0.01, 0.018), 0, 0.6)
    for i in range(6):
        b.add(b.noise(0.03, 2500, 11000, 0.003), 0.02 + b.random.random() * 0.1, 0.25 + 0.3 * b.random.random())
    return b.drive(1.7).alley(0.2, 0.6)


def player_hurt(b):
    """撃たれた。体に響く鈍い音と、ざらつき。"""
    b.add(b.sweep(0.25, 150, 55, 0.03, 0.075, shape=2.4), 0, 1.3)
    b.add(b.noise(0.2, 250, 1500, 0.035), 0, 1.6)
    t = b.time(0.2)
    b.add(np.sign(np.sin(2 * np.pi * 92 * t)) * np.exp(-t / 0.05), 0.004, 0.25)
    return b.drive(2.4)


def empty(b):
    b.click(0, 1900, 1.0)
    return b.click(0.032, 1350, 0.6)


def punch(b):
    b.add(b.noise(0.14, 300, 2200, 0.05, attack=0.045), 0, 0.5)
    b.add(b.sweep(0.2, 210, 62, 0.02, 0.05, shape=1.8), 0.06, 1.4)
    return b.add(b.noise(0.08, 500, 4200, 0.014), 0.06, 1.5).drive(2.2)


def kick(b):
    b.add(b.noise(0.2, 200, 1600, 0.07, attack=0.07), 0, 0.5)
    b.add(b.sweep(0.3, 160, 44, 0.03, 0.085, shape=2.0), 0.09, 1.6)
    return b.add(b.noise(0.12, 350, 3000, 0.022), 0.09, 1.6).drive(2.6).alley(0.2, 0.7)


def bounce(b):
    b.add(b.ring(0.35, [(1730, 1), (2610, 0.8), (3920, 0.5), (5450, 0.3)], 0.07), 0, 0.9)
    b.add(b.sweep(0.15, 3400, 1500, 0.04, 0.04), 0, 0.3)
    return b.add(b.noise(0.02, 2000, 12000, 0.003), 0, 1.0).drive(1.3).alley(0.3, 0.8, 6000)


SECONDS = {"shoot_handgun": 0.55, "shoot_smg": 0.35, "shoot_rifle": 0.6, "shoot_lmg": 0.6, "shoot_shotgun": 0.95, "shoot_sniper": 1.5, "shoot_laser": 0.25, "shoot_ricochet": 0.55, "shoot_cutter": 0.18, "turret_shot": 0.3,
           "hit": 0.08, "headshot": 0.35, "down": 0.6, "wall": 0.25, "player_hurt": 0.28, "empty": 0.1, "punch": 0.28, "kick": 0.45, "bounce": 0.45}


def original(name):
    for path in (os.path.join(OLD, "guns", name + ".wav"), os.path.join(OLD, "abilities", name + ".wav"), os.path.join(OLD, f"placeholder_{name}.wav")):
        if os.path.exists(path):
            return read_wav(path)
    raise SystemExit(f"{name}: 元の音がない")


def main():
    for name in sys.argv[1:] or SECONDS:
        bench = Bench(SECONDS[name], seed=sum(map(ord, name)))
        sound = globals()[name](bench).out
        old, rate = original(name)
        goal = loudness(old, rate) + LOUDER.get(name, 0.0)
        sound = sound * 10 ** ((goal - loudness(sound, bench.rate)) / 20)
        peak = np.max(np.abs(sound))
        if peak > 0.97:
            # 大きさをそろえると頭が出る分は、丸めて収める。
            sound = np.tanh(sound / 0.97 * 1.1) * 0.97
        save("Audio", name, fade_out(sound, bench.rate), bench.rate, False, ORIGIN)
        share = np.abs(np.fft.rfft(sound)) ** 2
        f = np.fft.rfftfreq(len(sound), 1 / bench.rate)
        print(f"{name:15s} 大きさ {loudness(sound, bench.rate):6.1f} dB (元 {goal:6.1f})  頭 {peak:4.2f}  長さ {len(sound) / bench.rate:.2f} 秒 (元 {len(old) / rate:.2f})  重心 {np.sum(f * share) / np.sum(share):5.0f} Hz")


if __name__ == "__main__":
    main()
