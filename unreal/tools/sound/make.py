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
    """小さな火器 (砲台) の銃声: 破裂、胴の鳴り、低い突き上げ、機械の戻り、路地の響き。"""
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


def heavy(b, deep=46, deep_decay=0.11, punch=105, chest=420, chest_decay=0.06, crack=0.5, snap=3200, roar=0.5, roar_decay=0.2, bolt=0.3, bolt_at=0.05, bolt_pitch=900, drive=4.0, wet=0.35, size=1.1):
    """実弾の重い銃声。
    deep: 腹に響く底の高さ。punch: 小さなスピーカーでも重さが分かる、その上の突き。chest: 胴鳴りの上限。
    crack と snap は出だしの破裂。輪郭だけに使い、耳に刺さる高さは残さない。
    """
    # 出だし: 空気が裂ける一瞬。短く、丸める。
    b.add(b.noise(0.03, 900, snap, 0.006, attack=0.0003), 0, 2.2 * crack)
    b.add(b.noise(0.02, snap, snap * 2.6, 0.0025, attack=0.0002), 0, 0.7 * crack)
    # 突き: 高い所から底へ落ちる2つの低音。倍音で厚くする。
    b.add(b.sweep(0.6, punch * 2.6, deep, 0.016, deep_decay, attack=0.0012, shape=2.4), 0, 1.5)
    b.add(b.sweep(0.4, punch * 4.0, punch, 0.012, deep_decay * 0.55, attack=0.0008, shape=3.2), 0, 1.0)
    # 胴鳴り: 低い雑音のかたまり。
    b.add(b.noise(0.6, 60, chest, chest_decay, attack=0.0012), 0.0006, 5.0)
    b.add(b.noise(0.3, 200, chest * 3.0, chest_decay * 0.45, attack=0.0008), 0.0004, 2.0)
    b.drive(drive)
    # 低音をつぶすと埋もれる破裂の輪郭を、上から薄く戻す。これがないと太鼓に聞こえる。
    b.add(b.noise(0.12, 500, snap, 0.013, attack=0.0003), 0, 1.7 * crack)
    b.add(b.noise(0.04, snap * 0.8, snap * 3, 0.004, attack=0.0002), 0, 0.8 * crack)
    # うなり: 発射の後に残る、低く転がる音。
    b.add(b.noise(1.4, 55, 520, roar_decay, attack=0.012, power=0.85), 0.01, 2.4 * roar)
    b.add(b.noise(1.0, 300, 1500, roar_decay * 0.6, attack=0.01, power=0.8), 0.014, 0.45 * roar)
    if bolt > 0:
        clank(b, bolt_at, bolt_pitch, bolt)
        clank(b, bolt_at + 0.032, bolt_pitch * 0.8, bolt * 0.8)
    b.alley(wet, size, 1900)
    return b


def clank(b, at, pitch=900, gain=1.0, seconds=0.14):
    """重い鉄どうしが当たる音。低い打音に、短い金属の鳴りを薄く重ねる。"""
    b.add(b.sweep(seconds, pitch * 0.55, pitch * 0.2, 0.008, 0.02, shape=2.0), at, gain * 0.9)
    b.add(b.ring(seconds, [(pitch, 1), (pitch * 1.47, 0.7), (pitch * 2.09, 0.5), (pitch * 3.3, 0.25)], 0.02), at, gain * 0.35)
    return b.add(b.noise(seconds, pitch * 0.5, pitch * 5, 0.007), at, gain * 0.9)


def slide(b, at, seconds, low=500, high=3200, gain=1.0):
    """金属やプラスチックがこすれて動く音。"""
    t = b.time(seconds)
    grain = 0.6 + 0.4 * np.sin(2 * np.pi * 70 * t + 2 * np.sin(2 * np.pi * 11 * t))
    return b.add(b.band(b.random.standard_normal(len(t)), low, high) * grain * np.sin(np.pi * (t / seconds) ** 0.7), at, gain * 0.5)


def shoot_handgun(b): return heavy(b, deep=62, deep_decay=0.075, punch=135, chest=560, chest_decay=0.04, crack=0.6, snap=3600, roar=0.32, roar_decay=0.13, bolt=0.3, bolt_at=0.045, bolt_pitch=1350, drive=3.6, wet=0.28, size=0.9)
def shoot_smg(b): return heavy(b, deep=66, deep_decay=0.05, punch=130, chest=520, chest_decay=0.03, crack=0.5, snap=3000, roar=0.2, roar_decay=0.085, bolt=0.34, bolt_at=0.03, bolt_pitch=1150, drive=3.4, wet=0.2, size=0.75)
def shoot_rifle(b): return heavy(b, deep=50, deep_decay=0.085, punch=112, chest=470, chest_decay=0.052, crack=0.7, snap=3400, roar=0.42, roar_decay=0.17, bolt=0.3, bolt_at=0.042, bolt_pitch=980, drive=4.2, wet=0.32, size=1.05)
def shoot_lmg(b): return heavy(b, deep=44, deep_decay=0.1, punch=96, chest=400, chest_decay=0.065, crack=0.55, snap=2700, roar=0.48, roar_decay=0.18, bolt=0.45, bolt_at=0.048, bolt_pitch=720, drive=4.8, wet=0.32, size=1.15)
def shoot_shotgun(b): return heavy(b, deep=38, deep_decay=0.17, punch=80, chest=380, chest_decay=0.11, crack=0.6, snap=2400, roar=0.8, roar_decay=0.28, bolt=0, drive=5.5, wet=0.45, size=1.4)


def shoot_sniper(b):
    heavy(b, deep=36, deep_decay=0.2, punch=86, chest=430, chest_decay=0.1, crack=1.0, snap=3800, roar=1.0, roar_decay=0.42, bolt=0, drive=5.0, wet=0.55, size=1.9)
    # 遠くのビルから返る、低い二発目。
    return b.add(b.noise(1.1, 60, 480, 0.34, attack=0.05), 0.24, 0.9)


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


def mag_out(b):
    """弾倉を抜く: 留め金を押す、こすれて抜ける。"""
    clank(b, 0, 1500, 0.6, 0.05)
    slide(b, 0.02, 0.14, 500, 3000, 1.0)
    return clank(b, 0.13, 620, 0.4).alley(0.1, 0.5)


def mag_in(b):
    """弾倉を差す: 滑り込み、奥で重く止まる。音の鳴る時刻が、奥に着いた瞬間。"""
    b.add(b.sweep(0.12, 320, 95, 0.012, 0.03, shape=2.2), 0, 1.3)
    clank(b, 0, 880, 1.0)
    clank(b, 0.022, 1750, 0.4, 0.06)
    return b.drive(1.8).alley(0.12, 0.5)


def mag_out_rifle(b):
    clank(b, 0, 1150, 0.7, 0.07)
    slide(b, 0.025, 0.18, 380, 2400, 1.1)
    b.add(b.sweep(0.12, 240, 90, 0.02, 0.035, shape=2.0), 0.15, 0.6)
    return clank(b, 0.155, 480, 0.5).alley(0.12, 0.6)


def mag_in_rifle(b):
    b.add(b.sweep(0.16, 260, 72, 0.014, 0.042, shape=2.4), 0, 1.5)
    clank(b, 0, 660, 1.1)
    clank(b, 0.026, 1400, 0.45, 0.07)
    return b.drive(2.0).alley(0.14, 0.6)


def mag_out_lmg(b):
    """弾の箱: 留め金を2つ外し、重い箱が離れる。中で弾の帯が鳴る。"""
    clank(b, 0, 820, 0.8)
    clank(b, 0.09, 640, 0.8)
    slide(b, 0.12, 0.24, 260, 1800, 1.2)
    for i in range(5):
        b.click(0.2 + i * 0.035 + b.random.random() * 0.01, 2300 + 500 * b.random.random(), 0.16)
    return b.alley(0.14, 0.7)


def mag_in_lmg(b):
    b.add(b.sweep(0.22, 200, 52, 0.02, 0.06, shape=2.4), 0, 1.7)
    clank(b, 0, 470, 1.2)
    for i in range(4):
        b.click(0.02 + i * 0.026, 2200 + 600 * b.random.random(), 0.16)
    return clank(b, 0.1, 900, 0.6).drive(2.0).alley(0.16, 0.7)


def rack_pistol(b):
    """遊底を引き、手を離して戻る。戻る音を強くする。"""
    slide(b, 0, 0.12, 700, 3600, 0.9)
    clank(b, 0.1, 1250, 0.5, 0.07)
    b.add(b.sweep(0.12, 300, 100, 0.012, 0.03, shape=2.2), 0.2, 1.0)
    return clank(b, 0.2, 1000, 1.0).drive(1.6).alley(0.12, 0.6)


def rack_rifle(b):
    slide(b, 0, 0.15, 420, 2600, 1.0)
    clank(b, 0.13, 800, 0.7)
    b.add(b.sweep(0.18, 240, 66, 0.014, 0.045, shape=2.4), 0.25, 1.4)
    clank(b, 0.25, 620, 1.2)
    return clank(b, 0.275, 1300, 0.4, 0.07).drive(1.9).alley(0.15, 0.7)


def bolt(b):
    """狙撃銃のボルト: 起こす、引く、押す、倒す。"""
    clank(b, 0, 1150, 0.6, 0.08)
    slide(b, 0.06, 0.12, 450, 2800, 0.9)
    clank(b, 0.17, 720, 0.9)
    slide(b, 0.24, 0.12, 450, 2400, 0.9)
    clank(b, 0.36, 640, 1.0)
    return clank(b, 0.415, 980, 0.8, 0.1).alley(0.18, 0.8)


def pump(b):
    """前床を引いて、戻す。"""
    slide(b, 0, 0.1, 320, 2200, 1.0)
    b.add(b.sweep(0.14, 230, 78, 0.014, 0.04, shape=2.2), 0.085, 1.1)
    clank(b, 0.085, 640, 1.1)
    slide(b, 0.15, 0.1, 320, 2400, 0.9)
    b.add(b.sweep(0.16, 210, 66, 0.014, 0.045, shape=2.2), 0.235, 1.3)
    return clank(b, 0.235, 560, 1.2).drive(1.8).alley(0.18, 0.8)


def shell_in(b):
    """散弾を筒へ押し込む: ばねを押し、爪がかかる。"""
    slide(b, 0, 0.07, 500, 2400, 0.7)
    b.add(b.sweep(0.1, 280, 110, 0.012, 0.028, shape=2.0), 0.05, 0.9)
    return clank(b, 0.055, 1050, 0.9, 0.09).drive(1.5).alley(0.1, 0.5)


SECONDS = {"shoot_handgun": 0.7, "shoot_smg": 0.45, "shoot_rifle": 0.85, "shoot_lmg": 0.9, "shoot_shotgun": 1.4, "shoot_sniper": 2.0, "shoot_laser": 0.25, "shoot_ricochet": 0.55, "shoot_cutter": 0.18, "turret_shot": 0.3,
           "hit": 0.08, "headshot": 0.35, "down": 0.6, "wall": 0.25, "player_hurt": 0.28, "empty": 0.1, "punch": 0.28, "kick": 0.45, "bounce": 0.45,
           "mag_out": 0.28, "mag_in": 0.25, "mag_out_rifle": 0.36, "mag_in_rifle": 0.3, "mag_out_lmg": 0.5, "mag_in_lmg": 0.4, "rack_pistol": 0.42, "rack_rifle": 0.5, "bolt": 0.65, "pump": 0.5, "shell_in": 0.22}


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
        # 頭が 0 から始まらないと、ぷつっと鳴る。
        start = int(0.0003 * bench.rate)
        sound[:start] *= np.linspace(0, 1, start)
        save("Audio", name, fade_out(sound, bench.rate), bench.rate, False, ORIGIN)
        share = np.abs(np.fft.rfft(sound)) ** 2
        f = np.fft.rfftfreq(len(sound), 1 / bench.rate)
        print(f"{name:15s} 大きさ {loudness(sound, bench.rate):6.1f} dB (元 {goal:6.1f})  頭 {peak:4.2f}  長さ {len(sound) / bench.rate:.2f} 秒 (元 {len(old) / rate:.2f})  重心 {np.sum(f * share) / np.sum(share):5.0f} Hz")


if __name__ == "__main__":
    main()
