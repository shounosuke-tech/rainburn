"""効果音を作る。できた wav は unreal/Art/Audio/<名前>/ に入る。その後に art build Audio/<名前>。

使い方 (numpy の入れ方と、PowerShell での動かし方は docs/UNREAL_SETUP.md の「音を作る人だけ」):
    PYTHONPATH=unreal/Saved/dev/python <エンジンの Python> unreal/tools/sound/make.py [名前…]

大きさは GOAL の値にそろえる。Godot 版の同じ名前の音を測った値で、釣り合いは遊んで決めてある。LOUDER で差を付ける。
新しい音を足すときは、近い役割の音の値を GOAL に書き、遊んで決める。
"""
import sys

import numpy as np

from synth import Bench, fade_out, loudness, save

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


def reload_start(b):
    """弾倉を使わない銃のリロードの始め: 留め金を外し、ふたが開く。"""
    b.click(0, 2100, 0.9)
    slide(b, 0.018, 0.06, 600, 3200, 0.6)
    return clank(b, 0.06, 1300, 0.5, 0.05).alley(0.08, 0.4)


def reload_end(b):
    """リロードの終わり: 中身が奥に着き、ふたが閉じる。"""
    b.add(b.sweep(0.1, 300, 105, 0.01, 0.026, shape=2.0), 0, 0.9)
    clank(b, 0, 1000, 0.9, 0.08)
    b.click(0.055, 2400, 0.7)
    return b.drive(1.5).alley(0.1, 0.5)


def overheat(b):
    """熱くなりすぎた: 弁が開いて熱い空気が抜け、冷める鉄が小さく鳴る。"""
    clank(b, 0, 1500, 0.6, 0.05)
    t = b.time(0.8)
    hiss = b.band(b.random.standard_normal(len(t)), 2200, 11000) * np.minimum(t / 0.01, 1) * np.exp(-t / 0.28)
    # 抜ける勢いが落ちるにつれ、こもっていく。
    b.add(hiss * (0.55 + 0.45 * np.exp(-t / 0.15)), 0.01, 1.4)
    b.add(b.noise(0.5, 600, 2400, 0.12, attack=0.01), 0.01, 0.5)
    for i, at in enumerate((0.32, 0.47, 0.63)):
        b.add(b.ring(0.18, [(3100 - 180 * i, 1), (4750 - 260 * i, 0.5)], 0.03), at, 0.16)
    return b.drive(1.6).alley(0.15, 0.6, 7000)


def spin_loop(b):
    """回る刃のうなり。くり返して鳴らすので、頭と終わりがつながるように、
    すべての高さを 1 周 (0.5 秒) の整数倍に置く。高さと大きさは回る速さに合わせてゲームが変える。"""
    n = len(b.out)
    t = np.arange(n) / b.rate
    loop = n / b.rate

    def whole(hz):
        return round(hz * loop) / loop

    hum = sum(a * np.sin(2 * np.pi * whole(f) * t + p) for f, a, p in ((112, 1.0, 0), (224, 0.55, 1.1), (336, 0.3, 2.3), (448, 0.18, 0.4), (672, 0.1, 1.9)))
    blade = 0.6 + 0.4 * np.sin(2 * np.pi * whole(28) * t)
    # 風切りの雑音も、周期の雑音 (1 周の長さで作る) にして切れ目を消す。
    shape = np.fft.rfftfreq(n, 1 / b.rate)
    shape = ((shape > 600) & (shape < 5000)) * 1.0
    air = np.fft.irfft(np.fft.rfft(b.random.standard_normal(n)) * shape, n)
    air /= np.max(np.abs(air))
    b.out = np.tanh(1.6 * hum / 2.1) * blade + air * (0.35 + 0.25 * np.sin(2 * np.pi * whole(56) * t)) * 0.5
    return b


def barrier(b):
    """防壁が立つ: 床に据わる重い音の後、光の膜が下から上へ張られる。"""
    clank(b, 0, 520, 1.0, 0.18)
    b.add(b.sweep(0.25, 140, 48, 0.03, 0.08, shape=2.2), 0, 1.3)
    t = b.time(0.55)
    rise = 90 + 150 * (1 - np.exp(-t / 0.18))
    tone = sum(a * np.sin(2 * np.pi * np.cumsum(rise * k) / b.rate) for k, a in ((1, 1.0), (2, 0.5), (3.01, 0.3), (4.02, 0.15)))
    b.add(tone * np.minimum(t / 0.06, 1) * np.exp(-t / 0.3), 0.04, 0.7)
    shimmer = b.band(b.random.standard_normal(len(t)), 3000, 9000) * np.sin(np.pi * np.minimum(t / 0.45, 1)) * (0.6 + 0.4 * np.sin(2 * np.pi * 31 * t))
    b.add(shimmer, 0.06, 0.3)
    return b.drive(1.8).alley(0.25, 0.9)


def break_(b):
    """防壁や砲台が壊れる: 割れる一撃、飛び散るかけら、切れる電気。"""
    b.add(b.noise(0.2, 400, 12000, 0.06), 0, 1.6)
    b.add(b.sweep(0.3, 200, 50, 0.025, 0.08, shape=2.2), 0, 1.1)
    for i in range(9):
        at = 0.015 + b.random.random() * 0.22
        pitch = 2200 + 3800 * b.random.random()
        b.add(b.ring(0.12, [(pitch, 1), (pitch * 1.41, 0.6), (pitch * 2.13, 0.3)], 0.025), at, 0.12 + 0.18 * b.random.random())
    t = b.time(0.25)
    spark = np.sign(np.sin(2 * np.pi * 70 * t + 6 * b.random.standard_normal(len(t)).cumsum() / b.rate)) * (b.random.random(len(t)) < 0.06)
    b.add(b.band(spark, 1500, 9000) * np.exp(-t / 0.08), 0.03, 0.8)
    # 響きまでつぶして、割れる音の大きさを頭を出さずに稼ぐ。
    return b.alley(0.3, 0.9).drive(4.0)


def dash(b):
    """前へ飛び出す: 足元の噴射と、体の横を抜ける風。"""
    t = b.time(0.28)
    center = 900 + 3200 * np.exp(-t / 0.06)
    wind = b.random.standard_normal(len(t))
    # 中心の高さが下がっていく風: 2つの帯を、時間で混ぜ替える。
    high, low = b.band(wind, 2500, 7000), b.band(wind, 500, 2200)
    mix = (center - 900) / 3200
    b.add((high * mix + low * (1 - mix)) * np.minimum(t / 0.006, 1) * np.exp(-t / 0.09), 0, 1.4)
    b.add(b.sweep(0.2, 360, 120, 0.03, 0.06, shape=1.8), 0, 0.6)
    return b.drive(1.6).alley(0.12, 0.6, 6000)


def heal(b):
    """興奮剤: 針の小さな音、薬が入る息の音、上がる2音。"""
    b.click(0, 3200, 0.5)
    b.add(b.noise(0.22, 3000, 10000, 0.08, attack=0.015), 0.01, 0.6)
    for i, pitch in enumerate((659.3, 987.8)):
        b.add(b.ring(0.45, [(pitch, 1), (pitch * 2, 0.35), (pitch * 3, 0.12)], 0.16, attack=0.006), 0.05 + i * 0.09, 0.7)
    t = b.time(0.4)
    b.add(np.sin(2 * np.pi * np.cumsum(200 + 260 * t / 0.4) / b.rate) * np.sin(np.pi * t / 0.4) ** 2, 0.04, 0.35)
    return b.drive(1.3).alley(0.25, 0.8, 7000)


def pulse(b):
    """探知パルス: 広がる波と、遠くから返るこだま。"""
    b.add(b.sweep(0.25, 520, 90, 0.04, 0.09, shape=1.5), 0, 0.8)
    ping = [(1180, 1), (2360, 0.3), (3545, 0.12)]
    b.add(b.ring(0.8, ping, 0.18, attack=0.002), 0, 0.9)
    for i, (at, gain) in enumerate(((0.21, 0.4), (0.4, 0.22), (0.6, 0.11))):
        b.add(b.band(b.ring(0.5, ping, 0.12, attack=0.004), 500, 2600 - 400 * i), at, gain)
    b.add(b.noise(0.04, 2000, 9000, 0.008), 0, 0.4)
    return b.drive(1.3)


def ram(b):
    """突進: 重い体が踏み切り、低くうなって前へ出る。"""
    b.add(b.sweep(0.3, 220, 60, 0.03, 0.08, shape=2.6), 0, 0.9)
    # 低い所だけだと小さなスピーカーで消えるので、踏み切りの音を中ほどの高さに置く。
    b.add(b.noise(0.12, 300, 2400, 0.03), 0, 1.8)
    t = b.time(0.35)
    b.add(b.band(b.random.standard_normal(len(t)), 250, 1600) * np.minimum(t / 0.04, 1) * np.exp(-t / 0.12), 0.02, 1.4)
    b.add(np.tanh(3 * np.sin(2 * np.pi * np.cumsum(70 - 20 * t) / b.rate)) * np.minimum(t / 0.02, 1) * np.exp(-t / 0.1), 0.01, 0.5)
    return b.drive(2.6).alley(0.18, 0.8, 2600)


def slash(b):
    """踏み込み斬り: 鋭く空を切る音と、刃の短い鳴り。"""
    t = b.time(0.28)
    swish = b.band(b.random.standard_normal(len(t)), 2400, 12000) * np.sin(np.pi * np.minimum(t / 0.16, 1)) ** 1.5 * np.exp(-t / 0.08)
    b.add(swish, 0, 1.5)
    b.add(b.ring(0.3, [(3300, 1), (4950, 0.6), (7080, 0.35), (9200, 0.2)], 0.06), 0.04, 0.35)
    b.add(b.sweep(0.12, 900, 300, 0.02, 0.03, shape=1.5), 0.03, 0.3)
    return b.drive(1.5).alley(0.15, 0.6, 7000)


def ult(b):
    """ULT を使う: 力がたまって上がり、はじけて広がる。全員で共通なので、技の音より大きく、長い。"""
    t = b.time(0.85)
    rise = 70 + 260 * (1 - np.exp(-t / 0.14))
    voice = sum(np.sin(2 * np.pi * np.cumsum(rise * k * (1 + d)) / b.rate) / k ** 0.8 for k in (1, 2, 3, 4, 5) for d in (-0.006, 0.006))
    b.add(voice * np.minimum(t / 0.12, 1) * np.exp(-np.maximum(t - 0.15, 0) / 0.25), 0, 0.5)
    b.add(b.sweep(0.6, 160, 38, 0.06, 0.2, shape=2.0), 0.14, 1.3)
    b.add(b.noise(0.5, 1200, 9000, 0.12, attack=0.02), 0.14, 0.7)
    for i, pitch in enumerate((293.7, 440.0, 587.3)):
        b.add(b.ring(0.6, [(pitch, 1), (pitch * 2, 0.4), (pitch * 3.01, 0.2)], 0.2, attack=0.004), 0.15 + i * 0.03, 0.4)
    return b.drive(2.0).alley(0.3, 1.2, 5000)


def shock(b):
    """衝撃波: 地面を打つ重い一撃と、外へ広がる低い波。"""
    b.add(b.sweep(0.5, 210, 34, 0.05, 0.16, shape=2.4), 0, 1.6)
    b.add(b.noise(0.12, 250, 2600, 0.025), 0, 1.5)
    t = b.time(0.6)
    b.add(b.band(b.random.standard_normal(len(t)), 120, 900) * np.minimum(t / 0.05, 1) * np.exp(-t / 0.16), 0.03, 1.5)
    return b.drive(3.0).alley(0.28, 1.1, 3000)


def cloak(b):
    """光学迷彩: 高い音がほどけながら下がり、空気に溶ける。"""
    t = b.time(0.7)
    for i, pitch in enumerate((1760, 2217, 2637)):
        fall = pitch * (0.45 + 0.55 * np.exp(-t / 0.18))
        b.add(np.sin(2 * np.pi * np.cumsum(fall) / b.rate + 2.5 * np.sin(2 * np.pi * 23 * t)) * np.minimum(t / 0.02, 1) * np.exp(-t / 0.2), i * 0.03, 0.45)
    b.add(b.band(b.random.standard_normal(len(t)), 2500, 9000) * np.sin(np.pi * np.minimum(t / 0.5, 1)) ** 2, 0, 0.5)
    return b.drive(1.3).alley(0.3, 1.0, 7000)


def frost_burst(b):
    """冷却弾: 玉が割れ、床がぱりぱりと凍っていく。"""
    b.add(b.noise(0.08, 2500, 12000, 0.014), 0, 1.2)
    b.add(b.sweep(0.25, 300, 80, 0.03, 0.07, shape=2.0), 0, 0.8)
    for i in range(26):
        at = 0.02 + 0.6 * b.random.random() ** 1.6
        pitch = 2400 + 4600 * b.random.random()
        b.add(b.ring(0.1, [(pitch, 1), (pitch * 1.47, 0.5), (pitch * 2.09, 0.25)], 0.016), at, (0.15 + 0.35 * b.random.random()) * (1 - at))
    b.add(b.noise(0.7, 3000, 10000, 0.2, attack=0.04), 0.02, 0.4)
    return b.drive(1.6).alley(0.22, 0.8, 8000)


def supply(b):
    """補給: 箱の留め金、弾倉を続けて2つ差す音。"""
    b.click(0, 2600, 0.7)
    clank(b, 0.02, 1500, 0.6, 0.1)
    for at in (0.14, 0.3):
        b.add(b.sweep(0.08, 260, 110, 0.012, 0.025, shape=2.0), at, 0.9)
        clank(b, at, 900, 0.9, 0.12)
    return b.drive(1.6).alley(0.18, 0.6)


def shoot_rocket(b):
    """筒から押し出す低い一発の後、噴射が遠ざかる。"""
    b.add(b.sweep(0.35, 210, 46, 0.03, 0.1, shape=2.4), 0, 1.5)
    b.add(b.noise(0.1, 400, 3800, 0.02), 0, 1.6)
    b.add(b.noise(0.5, 60, 520, 0.1, attack=0.002), 0, 3.0)
    t = b.time(1.0)
    jet = b.random.standard_normal(len(t))
    high, low = b.band(jet, 1400, 6500), b.band(jet, 220, 1400)
    near = np.exp(-t / 0.18)
    b.add((high * near + low * (1 - 0.5 * near)) * np.minimum(t / 0.03, 1) * np.exp(-t / 0.3), 0.02, 1.3)
    return b.drive(3.0).alley(0.35, 1.2, 2800)


def rocket_in(b):
    """弾頭を前から差す: 長くこすれ、奥で重くはまり、留め金が回る。鳴り始めが、奥に着いた瞬間。"""
    b.add(b.sweep(0.22, 210, 54, 0.02, 0.06, shape=2.4), 0, 1.6)
    clank(b, 0, 430, 1.2, 0.18)
    slide(b, 0.09, 0.12, 300, 2000, 0.8)
    return clank(b, 0.21, 980, 0.8, 0.1).drive(1.9).alley(0.16, 0.7)


def blast(b):
    """爆発: 空気が裂ける一瞬、腹に響く底、転がる低音、落ちてくるかけら。"""
    heavy(b, deep=30, deep_decay=0.3, punch=70, chest=340, chest_decay=0.18, crack=0.9, snap=2600, roar=1.3, roar_decay=0.5, bolt=0, drive=6.0, wet=0.5, size=1.8)
    for i in range(14):
        at = 0.25 + b.random.random() * 0.9
        b.add(b.noise(0.05, 900, 7000, 0.006), at, (0.1 + 0.2 * b.random.random()) * (1.3 - at))
    return b


def smoke_burst(b):
    """煙が吹き出す: 栓が抜ける音の後、こもった息が長く続く。"""
    clank(b, 0, 900, 0.7, 0.08)
    b.add(b.sweep(0.12, 420, 130, 0.015, 0.03, shape=1.8), 0, 0.9)
    t = b.time(1.5)
    hiss = b.random.standard_normal(len(t))
    b.add((b.band(hiss, 1800, 8000) * np.exp(-t / 0.35) + 0.8 * b.band(hiss, 500, 2400) * np.exp(-t / 0.7)) * np.minimum(t / 0.02, 1), 0.02, 0.9)
    return b.drive(1.5).alley(0.2, 0.8, 5000)


def fire_burst(b):
    """火炎瓶: 瓶が割れ、燃料に火が回って膨らむ。"""
    for i in range(12):
        pitch = 2600 + 4200 * b.random.random()
        b.add(b.ring(0.12, [(pitch, 1), (pitch * 1.43, 0.6), (pitch * 2.17, 0.3)], 0.02), b.random.random() * 0.12, 0.2 + 0.25 * b.random.random())
    b.add(b.noise(0.1, 2500, 12000, 0.016), 0, 1.2)
    t = b.time(0.95)
    roar = b.random.standard_normal(len(t))
    b.add((b.band(roar, 70, 420) * 2.2 + b.band(roar, 420, 1800) * 0.8) * np.minimum(t / 0.09, 1) * np.exp(-t / 0.26), 0.05, 1.3)
    return b.drive(2.2).alley(0.25, 0.9, 5000)


def fire_loop(b):
    """燃え続ける床。くり返して鳴らすので、うなりは周期の雑音で作り、はぜる音は輪を越えて回り込ませる。"""
    n = len(b.out)
    t, f = np.arange(n) / b.rate, np.fft.rfftfreq(n, 1 / b.rate)
    loop = n / b.rate

    def air(low, high):
        sound = np.fft.irfft(np.fft.rfft(b.random.standard_normal(n)) * ((f > low) & (f < high)), n)
        return sound / np.max(np.abs(sound))

    flicker = 0.7 + 0.18 * np.sin(2 * np.pi * 5 / loop * t) + 0.12 * np.sin(2 * np.pi * 13 / loop * t + 1.3)
    b.out = (air(60, 340) * 1.0 + air(340, 1500) * 0.4 + air(1500, 5000) * 0.12) * flicker
    for i in range(26):
        spark = b.noise(0.03, 1200, 9000, 0.003) * (0.15 + 0.5 * b.random.random() ** 3)
        b.out[(np.arange(len(spark)) + int(b.random.random() * n)) % n] += spark
    b.out = np.tanh(b.out * 1.4)
    return b


def emp_burst(b):
    """電磁: 吸い込むような高い音から、電気がはじけて、機械の声が落ちていく。"""
    b.add(b.noise(0.05, 3000, 14000, 0.008), 0, 1.3)
    b.add(b.sweep(0.7, 2400, 60, 0.09, 0.22, shape=2.6), 0, 0.9)
    b.add(b.sweep(0.4, 160, 42, 0.03, 0.1, shape=2.0), 0, 1.2)
    t = b.time(0.6)
    arc = (b.random.random(len(t)) < 0.02) * b.random.standard_normal(len(t))
    b.add(b.band(arc, 1500, 11000) * np.exp(-t / 0.2), 0.01, 2.6)
    b.add(np.sin(2 * np.pi * 120 * t + 6 * np.sin(2 * np.pi * 61 * t)) * np.exp(-t / 0.16), 0.02, 0.4)
    return b.drive(2.2).alley(0.3, 1.0, 6000)


def throw(b):
    """投げる: ピンの抜ける小さな音と、腕が空を切る音。"""
    b.click(0, 3600, 0.6)
    t = b.time(0.24)
    return b.add(b.band(b.random.standard_normal(len(t)), 500, 3000) * np.sin(np.pi * t / 0.24) ** 2, 0.05, 1.0)


def grenade_bounce(b):
    """投げ物が床や壁に当たる、短く詰まった金属の音。"""
    b.add(b.sweep(0.08, 420, 170, 0.01, 0.02, shape=1.8), 0, 0.9)
    return clank(b, 0, 1250, 1.0, 0.1).drive(1.5).alley(0.18, 0.6)


def shoot_revolver(b): return heavy(b, deep=48, deep_decay=0.13, punch=104, chest=520, chest_decay=0.07, crack=0.95, snap=3900, roar=0.6, roar_decay=0.24, bolt=0, drive=4.6, wet=0.42, size=1.3)
def shoot_burst(b): return heavy(b, deep=58, deep_decay=0.06, punch=126, chest=620, chest_decay=0.036, crack=0.8, snap=4000, roar=0.28, roar_decay=0.11, bolt=0.26, bolt_at=0.028, bolt_pitch=1500, drive=3.8, wet=0.24, size=0.85)
def shoot_marksman(b): return heavy(b, deep=42, deep_decay=0.13, punch=98, chest=460, chest_decay=0.075, crack=0.9, snap=3500, roar=0.7, roar_decay=0.28, bolt=0.32, bolt_at=0.055, bolt_pitch=860, drive=4.6, wet=0.45, size=1.5)
def shoot_autoshotgun(b): return heavy(b, deep=42, deep_decay=0.12, punch=88, chest=400, chest_decay=0.08, crack=0.55, snap=2300, roar=0.5, roar_decay=0.18, bolt=0.5, bolt_at=0.06, bolt_pitch=640, drive=5.0, wet=0.36, size=1.15)


def shoot_launcher(b):
    """太い筒から押し出す、こもった一発。火薬の破裂は弱く、筒の鳴りを残す。"""
    b.add(b.sweep(0.3, 330, 78, 0.02, 0.06, shape=2.2), 0, 1.6)
    b.add(b.ring(0.25, [(196, 1), (402, 0.5), (611, 0.25)], 0.05), 0.002, 0.7)
    b.add(b.noise(0.2, 180, 1500, 0.03), 0, 1.8)
    return clank(b, 0.075, 760, 0.35).drive(2.6).alley(0.3, 0.9, 3000)


def shoot_railgun(b):
    """溜めた電気が一度に抜ける: 裂ける高音、底の一撃、長く残る帯電。"""
    heavy(b, deep=34, deep_decay=0.2, punch=84, chest=420, chest_decay=0.08, crack=1.1, snap=4600, roar=0.7, roar_decay=0.32, bolt=0, drive=4.4, wet=0.4, size=1.6)
    b.add(b.sweep(0.5, 6800, 240, 0.03, 0.11, shape=2.4), 0, 0.9)
    t = b.time(0.9)
    arc = (b.random.random(len(t)) < 0.014) * b.random.standard_normal(len(t))
    return b.add(b.band(arc, 1800, 11000) * np.exp(-t / 0.26), 0.03, 2.2)


def charge_railgun(b):
    """溜める: 0.7 秒かけて上がり続ける。終わりが発射と重なるので、最後まで弱めない。"""
    t = b.time(0.7)
    k = t / 0.7
    turn = 2 * np.pi * np.cumsum(140 * 9.0 ** k) / b.rate
    b.add((np.sin(turn) + 0.5 * np.sin(2 * turn) + 0.3 * np.sin(3.02 * turn)) * (0.15 + 0.85 * k ** 1.5) * (0.75 + 0.25 * np.sin(2 * np.pi * (18 + 30 * k) * t)), 0, 0.5)
    b.add(b.band(b.random.standard_normal(len(t)), 2500, 9000) * k ** 3, 0, 0.25)
    return b.drive(1.5)


def shoot_omen(b):
    """玉を押し出す: 底から持ち上がる重い一押しと、濁った3つの低い声が残る。火薬の破裂はない。"""
    b.add(b.sweep(0.5, 40, 150, 0.09, 0.12, attack=0.004, shape=1.8), 0, 1.4)
    b.add(b.sweep(0.6, 190, 38, 0.05, 0.16, attack=0.002, shape=2.2), 0.05, 1.5)
    t = b.time(1.1)
    swell = np.minimum(t / 0.05, 1) * np.exp(-t / 0.3)
    voice = sum(np.sin(2 * np.pi * f * t + 1.6 * np.sin(2 * np.pi * (f / 7) * t)) for f in (73.4, 77.8, 110.0)) + 0.5 * sum(np.sin(2 * np.pi * f * t + 2.2 * np.sin(2 * np.pi * 11 * t)) for f in (293.7, 311.1, 440.0))
    b.add(voice * swell, 0.03, 0.7)
    b.add(b.noise(0.5, 350, 2600, 0.12, attack=0.01), 0.01, 2.0)
    return b.drive(2.8).alley(0.45, 1.5, 2600)


def omen_burst(b):
    """玉がはじける: 吸い込んでから割れ、濁った低い声が落ちていく。"""
    t = b.time(0.12)
    b.add(b.band(b.random.standard_normal(len(t)), 600, 5000) * (t / 0.12) ** 3, 0, 0.7)
    b.add(b.noise(0.12, 700, 7000, 0.02), 0.11, 3.0)
    b.add(b.sweep(0.8, 260, 34, 0.05, 0.2, attack=0.001, shape=2.4), 0.11, 1.7)
    b.add(b.ring(0.8, [(311, 1), (329, 0.9), (466, 0.5), (659, 0.3)], 0.2), 0.112, 0.4)
    return b.drive(3.0).alley(0.5, 1.7, 2600)


# 足音: かかと、つま先の順に着く。床で変わるのは、低い打音の高さ、鳴り、ざらつき。
def step(b, thud=110, thud_gain=1.0, low=250, high=2600, grit=1.0, grit_decay=0.016, roll=0.055):
    vary = 0.92 + 0.16 * b.random.random()
    b.add(b.sweep(0.1, thud * 2.1 * vary, thud * vary, 0.01, 0.024, attack=0.001, shape=1.6), 0, 1.2 * thud_gain)
    b.add(b.noise(0.09, low, high, grit_decay, attack=0.001), 0, 1.1 * grit)
    return b.add(b.noise(0.09, low * 1.6, high * 1.4, grit_decay * 0.8, attack=0.003), roll * vary, 0.55 * grit)


def step_stone(b): return step(b).drive(1.5).alley(0.14, 0.6, 4500)


def step_metal(b):
    """鉄の板や格子: 薄い板が低く鳴り、すぐ止まる。"""
    step(b, thud=140, low=500, high=4200, grit=0.7)
    pitch = 310 * (0.9 + 0.2 * b.random.random())
    b.add(b.ring(0.28, [(pitch, 1), (pitch * 1.62, 0.7), (pitch * 2.74, 0.45), (pitch * 4.3, 0.2)], 0.05), 0.001, 0.6)
    return b.drive(1.5).alley(0.2, 0.7, 5000)


def step_wet(b):
    """雨の路面: 靴底の打音に、薄い水がはねる音。"""
    step(b, low=300, high=2200, grit=0.7)
    b.add(b.noise(0.16, 1500, 8500, 0.035, attack=0.008), 0.004, 0.7)
    for _ in range(4):
        pitch = 900 + 1500 * b.random.random()
        b.add(b.sweep(0.04, pitch, pitch * 1.7, 0.012, 0.01), 0.03 + 0.09 * b.random.random(), 0.12)
    return b.drive(1.4).alley(0.12, 0.6, 6000)


def step_dirt(b):
    """土と砂利: 打音はこもり、細かい粒が崩れる。"""
    step(b, thud=85, thud_gain=0.9, low=180, high=1300, grit=1.0, grit_decay=0.024)
    for _ in range(9):
        b.add(b.noise(0.02, 1200, 6000, 0.003), 0.004 + 0.1 * b.random.random(), 0.1 + 0.25 * b.random.random())
    return b.drive(1.4).alley(0.08, 0.5, 4000)


def land(b):
    """高い所から着く: 両足の重い打音と、装備の鳴り。"""
    b.add(b.sweep(0.22, 190, 56, 0.018, 0.055, shape=2.0), 0, 1.6)
    b.add(b.noise(0.14, 180, 2200, 0.026), 0, 1.4)
    b.add(b.noise(0.1, 300, 2600, 0.018), 0.03, 0.8)
    return clank(b, 0.045, 1500, 0.2, 0.06).drive(1.9).alley(0.18, 0.7, 4000)


def slide_floor(b):
    """床を滑る: 服と靴底がこすれ、遅くなるにつれてこもる。"""
    t = b.time(0.6)
    rub = b.random.standard_normal(len(t))
    b.add((b.band(rub, 900, 5000) * np.exp(-t / 0.18) + b.band(rub, 200, 1100) * 1.2) * np.minimum(t / 0.03, 1) * np.exp(-t / 0.28), 0, 1.2)
    return b.drive(1.4).alley(0.12, 0.6, 5000)


STEPS = {f"step_{surface}_{i}": maker for surface, maker in (("stone", step_stone), ("metal", step_metal), ("wet", step_wet), ("dirt", step_dirt)) for i in (1, 2, 3)}


SECONDS = {"shoot_handgun": 0.7, "shoot_smg": 0.45, "shoot_rifle": 0.85, "shoot_lmg": 0.9, "shoot_shotgun": 1.4, "shoot_sniper": 2.0, "shoot_laser": 0.25, "shoot_ricochet": 0.55, "shoot_cutter": 0.18, "turret_shot": 0.3,
           "hit": 0.08, "headshot": 0.35, "down": 0.6, "wall": 0.25, "player_hurt": 0.28, "empty": 0.1, "punch": 0.28, "kick": 0.45, "bounce": 0.45,
           "mag_out": 0.28, "mag_in": 0.25, "mag_out_rifle": 0.36, "mag_in_rifle": 0.3, "mag_out_lmg": 0.5, "mag_in_lmg": 0.4, "rack_pistol": 0.42, "rack_rifle": 0.5, "bolt": 0.65, "pump": 0.5, "shell_in": 0.22,
           "reload_start": 0.14, "reload_end": 0.16, "overheat": 0.9, "spin_loop": 0.5,
           "barrier": 0.6, "break": 0.45, "dash": 0.3, "heal": 0.6, "pulse": 0.95, "ram": 0.42, "slash": 0.34, "ult": 0.95, "shock": 0.8, "cloak": 0.8, "frost_burst": 0.85, "supply": 0.55,
           "shoot_rocket": 1.3, "rocket_in": 0.4, "blast": 2.2, "smoke_burst": 1.6, "fire_burst": 1.0, "fire_loop": 2.0, "emp_burst": 0.9, "throw": 0.32, "grenade_bounce": 0.2,
           "shoot_revolver": 1.1, "shoot_burst": 0.6, "shoot_marksman": 1.2, "shoot_autoshotgun": 1.0, "shoot_launcher": 0.6, "shoot_railgun": 1.5, "shoot_omen": 1.4, "omen_burst": 1.3, "charge_railgun": 0.7, "land": 0.35, "slide": 0.65,
           **{name: 0.32 for name in STEPS}}
# くり返して鳴らす音。頭と終わりを絞らず、響きも足さない。
LOOPS = {"spin_loop", "fire_loop"}
# Python の言葉と重なる名前。
MAKERS = {"break": break_, "slide": slide_floor, **STEPS}
# 大きさ (dB、synth.loudness で測る)。2026-12-29 に Godot 版の音を測って写した。Godot 版を消しても作り直せるように、ここに持つ。
GOAL = {"shoot_handgun": -13.3, "shoot_smg": -14.5, "shoot_rifle": -11.8, "shoot_lmg": -11.8, "shoot_shotgun": -12.1, "shoot_sniper": -10.7, "shoot_laser": -9.1, "shoot_ricochet": -9.3, "shoot_cutter": -14.0, "turret_shot": -16.6,
        "hit": -10.2, "headshot": -9.8, "down": -8.6, "wall": -17.8, "player_hurt": -15.0, "empty": -21.1, "punch": -20.9, "kick": -21.1, "bounce": -11.7,
        "mag_out": -16.9, "mag_in": -16.0, "mag_out_rifle": -16.7, "mag_in_rifle": -15.9, "mag_out_lmg": -16.9, "mag_in_lmg": -15.9, "rack_pistol": -15.1, "rack_rifle": -16.1, "bolt": -17.0, "pump": -16.2, "shell_in": -16.7,
        "reload_start": -18.1, "reload_end": -13.6, "overheat": -8.1, "spin_loop": -16.9,
        "barrier": -14.1, "break": -7.6, "dash": -9.6, "heal": -12.2, "pulse": -10.4, "ram": -15.2, "slash": -9.1, "ult": -13.3,
        # ここから下は Godot 版にない音。近い役割の音に合わせた仮の値で、遊んで決める
        "shoot_rocket": -11.5, "rocket_in": -15.9, "blast": -12.0, "smoke_burst": -14.0, "fire_burst": -11.0, "fire_loop": -17.0, "emp_burst": -10.5, "throw": -20.0, "grenade_bounce": -14.0,
        "shock": -11.0, "cloak": -14.0, "frost_burst": -12.0, "supply": -14.0,
        "shoot_revolver": -11.6, "shoot_burst": -13.0, "shoot_marksman": -11.3, "shoot_autoshotgun": -12.1, "shoot_launcher": -13.0, "shoot_railgun": -10.7, "shoot_omen": -11.5, "omen_burst": -11.0, "charge_railgun": -17.0, "land": -17.0, "slide": -20.0,
        **{name: -19.0 for name in STEPS}}


def main():
    for name in sys.argv[1:] or SECONDS:
        bench = Bench(SECONDS[name], seed=sum(map(ord, name)))
        sound = MAKERS.get(name, globals().get(name))(bench).out
        goal = GOAL[name] + LOUDER.get(name, 0.0)
        sound = sound * 10 ** ((goal - loudness(sound, bench.rate)) / 20)
        peak = np.max(np.abs(sound))
        if peak > 0.97:
            # 大きさをそろえると頭が出る分は、丸めて収める。
            sound = np.tanh(sound / 0.97 * 1.1) * 0.97
        loop = name in LOOPS
        if not loop:
            # 頭が 0 から始まらないと、ぷつっと鳴る。
            start = int(0.0003 * bench.rate)
            sound[:start] *= np.linspace(0, 1, start)
            sound = fade_out(sound, bench.rate)
        save("Audio", name, sound, bench.rate, loop, ORIGIN)
        share = np.abs(np.fft.rfft(sound)) ** 2
        f = np.fft.rfftfreq(len(sound), 1 / bench.rate)
        print(f"{name:15s} 大きさ {loudness(sound, bench.rate):6.1f} dB (元 {goal:6.1f})  頭 {peak:4.2f}  長さ {len(sound) / bench.rate:.2f} 秒  重心 {np.sum(f * share) / np.sum(share):5.0f} Hz")


if __name__ == "__main__":
    main()
