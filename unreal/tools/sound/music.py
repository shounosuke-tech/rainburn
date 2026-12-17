"""音楽を作る。できた wav は unreal/Art/Music/<名前>/ に入る。その後に art build Music/<名前>。入れ方と動かし方は make.py の先頭。

曲は輪になっていて、終わりの響きは頭へ回り込む。つなぎ目なしにくり返せる。
高さは半音の番号 (60 が真ん中のド)。3曲ともニ短調にそろえ、入れ替わっても濁らないようにする。
"""
import sys

import numpy as np

from synth import loudness, save

RATE = 32000
ORIGIN = "自作 (AI が書いた unreal/tools/sound/music.py で作曲、合成)。録音や既存の曲は使っていない"
# 和音: 根の音と、上に重ねる音
CHORDS = {"Dm": (38, (62, 65, 69)), "Bb": (34, (62, 65, 70)), "C": (36, (60, 64, 67)), "F": (41, (60, 65, 69)), "Gm": (31, (62, 67, 70)), "Am": (33, (60, 64, 69)), "A": (33, (61, 64, 69)),
          "Dm9": (38, (60, 64, 65, 69)), "Bbmaj7": (34, (57, 62, 65, 70)), "Gm9": (31, (58, 62, 65, 69)), "Am7": (33, (60, 64, 67, 72)), "Fmaj7": (41, (57, 60, 64, 69))}


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12)


class Song:
    def __init__(self, bpm, bars, seed):
        self.beat = 60.0 / bpm
        self.size = int(round(bars * 4 * self.beat * RATE))
        self.tracks, self.made, self.random = {}, {}, np.random.default_rng(seed)

    def put(self, track, sound, beat, gain=1.0, pan=0.0):
        """beat 拍目に置く。はみ出した分は頭へ回る。pan は -1 が左、1 が右。"""
        line = self.tracks.setdefault(track, np.zeros((self.size, 2)))
        where = (int(round(beat * self.beat * RATE)) + np.arange(len(sound))) % self.size
        line[where, 0] += sound * gain * np.cos((pan + 1) * np.pi / 4)
        line[where, 1] += sound * gain * np.sin((pan + 1) * np.pi / 4)

    def voice(self, note, beats, bright=2400, bite=0.0, bite_speed=0.12, attack=0.004, release=0.06, detune=0.0, square=False, limit=32):
        """のこぎりか四角の波。倍音を1つずつ足すので、濁らない。bright は明るさ、bite は頭だけ明るくする量 (Hz)。"""
        key = (note, beats, bright, bite, bite_speed, attack, release, detune, square, limit)
        if key not in self.made:
            length = beats * self.beat
            t = np.arange(int((length + release * 4) * RATE)) / RATE
            cut = bright + bite * np.exp(-t / bite_speed)
            out = np.zeros(len(t))
            for cents in ((-detune, detune) if detune else (0.0,)):
                base = hz(note + cents / 100)
                for k in range(1, min(limit, int(13000 / base)) + 1, 2 if square else 1):
                    out += np.sin(2 * np.pi * base * k * t + k * 0.7 + cents) / k / (1 + (base * k / cut) ** 4)
            out *= np.minimum(t / attack, 1) * np.where(t < length, 1, np.exp(-(t - length) / release))
            self.made[key] = out * np.minimum(1, (len(t) - np.arange(len(t))) / 200)
        return self.made[key]

    def hiss(self, seconds, low, high, decay, attack=0.001):
        count = int(seconds * RATE)
        f = np.fft.rfftfreq(count * 2, 1 / RATE)
        shape = 1 / (1 + (low / np.maximum(f, 1)) ** 6) / (1 + (f / high) ** 6)
        t = np.arange(count) / RATE
        return np.fft.irfft(np.fft.rfft(self.random.standard_normal(count), count * 2) * shape, count * 2)[:count] * np.minimum(t / attack, 1) * np.exp(-t / decay)

    def drop(self, seconds, start, end, speed, decay):
        t = np.arange(int(seconds * RATE)) / RATE
        return np.sin(2 * np.pi * np.cumsum(end + (start - end) * np.exp(-t / speed)) / RATE) * np.exp(-t / decay) * np.minimum(t / 0.001, 1)

    def kit(self):
        self.kick = np.tanh(2.0 * self.drop(0.4, 210, 46, 0.028, 0.13)) + 0.0
        self.kick[:600] += self.hiss(600 / RATE, 1500, 9000, 0.003) * 0.5
        body = self.drop(0.3, 280, 185, 0.02, 0.07)
        self.snare = body * 0.8 + self.hiss(0.3, 1200, 9000, 0.075) * 1.1
        self.clap = sum(np.pad(self.hiss(0.22, 900, 5200, 0.045 if i == 2 else 0.008), (int(i * 0.011 * RATE), int((2 - i) * 0.011 * RATE))) for i in range(3))
        self.hat = self.hiss(0.06, 7000, 15000, 0.014)
        self.open_hat = self.hiss(0.3, 6000, 15000, 0.08)
        self.crash = self.hiss(2.4, 3500, 14000, 0.6)
        self.tom = np.tanh(1.5 * self.drop(0.4, 190, 92, 0.05, 0.12))
        return self

    def rise(self, bars):
        count = int(bars * 4 * self.beat * RATE)
        ramp = np.linspace(0, 1, count)
        return self.hiss(count / RATE, 1800, 12000, 1e9) * ramp ** 2.5

    def duck(self, names, beats, depth=0.6, length=0.22):
        """太鼓が鳴る間、ほかの音を引っ込める。"""
        gain = np.ones(self.size)
        t = np.arange(int(length * RATE)) / RATE / length
        dip = 1 - depth * (1 - t) ** 1.5
        for beat in beats:
            where = (int(round(beat * self.beat * RATE)) + np.arange(len(dip))) % self.size
            gain[where] = np.minimum(gain[where], dip)
        for name in names:
            if name in self.tracks: self.tracks[name] *= gain[:, None]

    def echo(self, name, beats, gain, times=4):
        dry, step = self.tracks[name].copy(), int(round(beats * self.beat * RATE))
        for i in range(1, times + 1):
            part = np.roll(dry, step * i, axis=0) * gain ** i
            self.tracks[name] += part[:, ::-1] if i % 2 else part

    def hall(self, sends, seconds=1.6, dark=3800):
        """広い残響。sends は (音の列, 送る量)。"""
        sent = sum(self.tracks[name] * amount for name, amount in sends.items() if name in self.tracks)
        count = min(self.size, int(seconds * 3 * RATE))
        t = np.arange(count) / RATE
        f = np.fft.rfftfreq(self.size, 1 / RATE)
        shape = 1 / (1 + (180 / np.maximum(f, 1)) ** 4) / (1 + (f / dark) ** 4)
        wet = np.zeros_like(sent)
        for side in (0, 1):
            tail = self.random.standard_normal(count) * np.exp(-t / (seconds / 3)) * np.minimum(t / 0.02, 1)
            tail /= np.sqrt(np.sum(tail ** 2))
            wet[:, side] = np.fft.irfft(np.fft.rfft(sent[:, side]) * np.fft.rfft(tail, self.size) * shape, self.size)
        self.tracks["hall"] = wet

    def mix(self, levels, goal=-17.5):
        out = sum(self.tracks[name] * level for name, level in levels.items() if name in self.tracks)
        # 大きい所だけを抑えて、そろえる (輪なので端も続いている)
        window = int(0.03 * RATE)
        kernel = np.zeros(self.size)
        kernel[:window] = 1.0 / window
        power = np.fft.irfft(np.fft.rfft(np.mean(out ** 2, axis=1)) * np.fft.rfft(kernel), self.size)
        level = np.sqrt(np.maximum(power, 1e-12))
        middle = np.sqrt(np.mean(out ** 2))
        out *= (np.maximum(level / (middle * 1.2), 1) ** -0.45)[:, None]
        out *= 10 ** (goal / 20) / np.sqrt(np.mean(out ** 2))
        return np.tanh(out * 1.05) / 1.05


def play(song, track, line, start, make, gain=1.0, pan=0.0):
    """line は (高さ, 拍) の並び。高さが None なら休み。"""
    at = start
    for note, beats in line:
        if note is not None:
            song.put(track, make(note, beats), at, gain, pan)
        at += beats


def combat():
    """戦闘: 150 BPM、36 小節、57.6 秒。走り続ける低音、鋭い分散和音、4小節ごとに動く主旋律。"""
    s = Song(150, 36, 11).kit()
    loop = ["Dm", "Dm", "Bb", "C", "Dm", "Dm", "F", "A"]
    slow = ["Bb", "C", "Dm", "Dm", "Gm", "Bb", "A", "A"]
    plan = loop + loop + slow + ["Dm"] * 4 + loop
    hits = []
    bass = lambda n, b: s.voice(n, b * 0.8, bright=420, bite=1500, bite_speed=0.05, detune=7, release=0.02, limit=26)
    arp = lambda n, b: s.voice(n, b * 0.5, bright=900, bite=4200, bite_speed=0.05, release=0.05, square=True, limit=24)
    lead = lambda n, b: s.voice(n, b * 0.92, bright=2600, bite=2200, detune=9, attack=0.008, release=0.09, limit=24)
    for bar, name in enumerate(plan):
        root, notes = CHORDS[name]
        at, half, gap = bar * 4, 16 <= bar < 24, 24 <= bar < 28
        # 低音: 16分で走る。3と7の刻みで上へ跳ぶ
        for i in range(16):
            if half and i % 4 in (1, 3): continue
            jump = 12 if i % 8 in (3, 6) else 0
            s.put("bass", bass(root + jump, 0.25), at + i * 0.25, 1.0 if i % 4 else 0.8)
        # 太鼓
        if half:
            beats = [0, 2.75] if bar < 23 else [0, 1, 2, 2.5, 3, 3.25, 3.5, 3.75]
            snares = [2]
        else:
            beats, snares = [0, 1, 2, 3], ([] if gap and bar < 26 else [1, 3])
        for b in beats: s.put("kick", s.kick, at + b); hits.append(at + b)
        for b in snares: s.put("snare", s.snare, at + b); s.put("snare", s.clap, at + b, 0.6)
        if bar % 8 == 7:
            for i, b in enumerate((3, 3.25, 3.5, 3.75)): s.put("snare", s.tom, at + b, 0.6 + i * 0.12, -0.5 + i * 0.33)
        for i in range(16):
            if half and i % 2: continue
            s.put("hat", s.hat, at + i * 0.25, (0.9, 0.4, 0.65, 0.45)[i % 4], 0.25 if i % 2 else -0.2)
        if not half:
            for i in range(4): s.put("hat", s.open_hat, at + i + 0.5, 0.5, 0.15)
        # 分散和音
        if not gap:
            run = [notes[0] + 12, notes[1] + 12, notes[2] + 12, notes[0] + 24, notes[2] + 12, notes[1] + 12]
            for i in range(16):
                if half and i % 2: continue
                s.put("arp", arp(run[(i + bar * 4) % 6], 0.25), at + i * 0.25, 0.9 if i % 3 == 0 else 0.6, 0.55 if i % 2 else -0.55)
        if half or bar >= 28:
            for i, n in enumerate(notes):
                s.put("pad", s.voice(n, 4, bright=1300, detune=12, attack=0.12, release=0.25, limit=12), at, 0.6, -0.6 + i * 0.6)
    tune = [(69, 1.5), (67, 0.5), (65, 1), (62, 1), (None, 0.5), (65, 0.5), (67, 0.5), (69, 1.5), (72, 1),
            (70, 1.5), (69, 0.5), (65, 2), (67, 1.5), (64, 0.5), (60, 1), (64, 1),
            (69, 1.5), (67, 0.5), (65, 1), (69, 1), (74, 2), (72, 1), (69, 1),
            (72, 1.5), (70, 0.5), (69, 1), (65, 1), (64, 1), (61, 1), (64, 1), (69, 1)]
    play(s, "lead", tune, 32, lead)
    play(s, "lead", tune, 28 * 4, lead)
    play(s, "lead", [(n + 12 if n else None, b) for n, b in tune], 28 * 4, lead, 0.4, 0.3)
    play(s, "lead", [(74, 3), (72, 1), (72, 2), (76, 2), (77, 4), (None, 2), (74, 1), (77, 1), (79, 3), (77, 1), (77, 2), (74, 2), (73, 4), (None, 4)], 64, lead, 0.7)
    for bar in (0, 8, 16, 28): s.put("crash", s.crash, bar * 4)
    for bar in (14, 26): s.put("crash", s.rise(2), bar * 4, 0.7)
    s.duck(("bass", "arp", "pad", "lead"), hits, 0.55, 0.2)
    s.echo("arp", 0.75, 0.35, 3)
    s.echo("lead", 0.75, 0.3, 3)
    s.hall({"snare": 0.35, "lead": 0.35, "arp": 0.25, "pad": 0.3, "crash": 0.2}, 1.3)
    return s.mix({"kick": 1.0, "snare": 0.62, "hat": 0.5, "crash": 0.35, "bass": 0.55, "arp": 0.3, "lead": 0.5, "pad": 0.22, "hall": 0.85})


def explore():
    """探索、待合室: 96 BPM、24 小節、60 秒。広い和音、遠くの鐘、ゆるい拍。"""
    s = Song(96, 24, 23).kit()
    plan = ["Dm9", "Dm9", "Bbmaj7", "Bbmaj7", "Gm9", "Gm9", "Am7", "Am7"] * 2 + ["Fmaj7", "Fmaj7", "Bbmaj7", "Bbmaj7", "Gm9", "Gm9", "Am7", "Am7"]
    hits = []
    for bar, name in enumerate(plan):
        root, notes = CHORDS[name]
        at = bar * 4
        if bar % 2 == 0:
            for i, n in enumerate(notes):
                s.put("pad", s.voice(n, 8, bright=750, detune=9, attack=1.3, release=0.8, limit=14), at, 0.8, -0.75 + i * 0.5)
        for b, long in ((0, 1.5), (2.5, 1.0)) if bar % 2 == 0 else ((0, 1.0), (1.5, 0.5), (2.5, 1.25)):
            s.put("bass", s.voice(root, long, bright=240, bite=400, attack=0.012, release=0.12, limit=10), at + b)
        if bar >= 4:
            for b in (0, 2.5) if bar % 2 else (0,): s.put("kick", s.kick, at + b, 0.8); hits.append(at + b)
            s.put("snare", s.clap, at + 2, 0.55)
            for i in range(8): s.put("hat", s.hat, at + i * 0.5 + (0.04 if i % 2 else 0), (0.35, 0.8)[i % 2], 0.3)
        if bar >= 8:
            run = [notes[0], notes[2], notes[1] + 12, notes[3], notes[2], notes[3] + 12, notes[1], notes[2]]
            for i in range(8): s.put("arp", s.voice(run[i] + 12, 0.2, bright=700, bite=2200, bite_speed=0.06, release=0.12, square=True, limit=16), at + i * 0.5, 0.5 + 0.2 * (i % 3 == 0), 0.6 * (-1) ** i)
    bell = lambda n, b: np.sin(2 * np.pi * hz(n) * (t := np.arange(int(2.2 * RATE)) / RATE) + 1.6 * np.exp(-t / 0.25) * np.sin(2 * np.pi * hz(n) * 3.5 * t)) * np.exp(-t / 0.6) * np.minimum(t / 0.003, 1)
    far = [(81, 3), (77, 1), (76, 4), (None, 4), (74, 2), (77, 2), (82, 3), (81, 1), (77, 4), (None, 4), (76, 4)]
    for start in (0, 32): play(s, "bell", far, start, bell, 0.7, 0.2)
    play(s, "bell", [(84, 3), (81, 1), (79, 2), (76, 2), (77, 4), (74, 4), (82, 3), (81, 1), (77, 2), (74, 2), (79, 4), (76, 4)], 64, bell, 0.7, -0.2)
    s.duck(("pad", "bass", "arp"), hits, 0.35, 0.3)
    s.echo("bell", 1.5, 0.45, 4)
    s.echo("arp", 0.75, 0.45, 4)
    s.hall({"bell": 0.8, "pad": 0.5, "arp": 0.5, "snare": 0.4}, 2.6, 3000)
    return s.mix({"pad": 0.3, "bass": 0.62, "kick": 0.65, "snare": 0.2, "hat": 0.24, "bell": 0.4, "arp": 0.2, "hall": 0.95}, -20.0)


def title():
    """題名: 110 BPM、28 小節、61 秒。前奏 4、A 8、B 8、A の強い形 8。"""
    s = Song(110, 28, 37).kit()
    verse, chorus = ["Dm", "Dm", "Bb", "Bb", "F", "F", "C", "A"], ["Bb", "C", "Dm", "Dm", "Bb", "C", "F", "A"]
    plan = ["Dm"] * 4 + verse + chorus + verse
    hits = []
    for bar, name in enumerate(plan):
        root, notes = CHORDS[name]
        at, full = bar * 4, bar >= 4
        for i in range(8):
            s.put("bass", s.voice(root + (12 if i % 2 else 0), 0.42, bright=330 + (500 if full else bar * 60), bite=900, bite_speed=0.08, detune=6, release=0.03, limit=24), at + i * 0.5)
        for i, n in enumerate(notes):
            s.put("pad", s.voice(n, 4, bright=1100 if full else 600, detune=12, attack=0.2, release=0.35, limit=14), at, 0.7, -0.65 + i * 0.65)
        if full:
            for b in range(4): s.put("kick", s.kick, at + b); hits.append(at + b)
            for b in (1, 3): s.put("snare", s.snare, at + b); s.put("snare", s.clap, at + b, 0.7)
            for i in range(8): s.put("hat", s.hat, at + i * 0.5, (0.5, 0.9)[i % 2], 0.2)
            if bar % 4 == 3:
                for i in range(4): s.put("snare", s.tom, at + 3 + i * 0.25, 0.8, 0.6 - i * 0.4)
        run = [notes[0], notes[1], notes[2], notes[0] + 12, notes[2], notes[1]]
        for i in range(16):
            s.put("arp", s.voice(run[i % 6] + 12, 0.14, bright=800, bite=3000, bite_speed=0.05, release=0.06, square=True, limit=20), at + i * 0.25, 0.8 if i % 4 == 0 else 0.5, 0.5 * (-1) ** i)
    lead = lambda n, b: s.voice(n, b * 0.94, bright=2300, bite=1600, detune=8, attack=0.015, release=0.12, limit=24)
    a = [(74, 3), (72, 1), (69, 4), (70, 2), (69, 1), (65, 1), (67, 4), (69, 3), (72, 1), (77, 4), (76, 2), (72, 2), (73, 4)]
    b = [(74, 1.5), (77, 1.5), (82, 1), (79, 1.5), (76, 1.5), (72, 1), (74, 4), (None, 2), (69, 1), (72, 1), (74, 1.5), (77, 1.5), (82, 1), (84, 1.5), (79, 1.5), (76, 1), (81, 3), (77, 1), (76, 2), (73, 2)]
    play(s, "lead", a, 16, lead)
    play(s, "lead", b, 48, lead)
    play(s, "lead", a, 80, lead)
    play(s, "lead", [(n + 12, x) for n, x in a], 80, lead, 0.35, 0.3)
    for bar in (4, 12, 20): s.put("crash", s.crash, bar * 4)
    s.put("crash", s.rise(2), 8, 0.6)
    s.duck(("bass", "pad", "arp", "lead"), hits, 0.5, 0.26)
    s.echo("lead", 0.75, 0.35, 4)
    s.echo("arp", 0.75, 0.35, 3)
    s.hall({"snare": 0.5, "lead": 0.45, "arp": 0.3, "pad": 0.4, "crash": 0.3}, 2.0)
    return s.mix({"kick": 0.95, "snare": 0.6, "hat": 0.4, "crash": 0.32, "bass": 0.58, "pad": 0.26, "arp": 0.24, "lead": 0.5, "hall": 0.85}, -18.5)


if __name__ == "__main__":
    for name in sys.argv[1:] or ("music_combat", "music_explore", "music_title"):
        sound = globals()[name.removeprefix("music_")]()
        save("Music", name, sound, RATE, True, ORIGIN)
        f = np.fft.rfftfreq(len(sound), 1 / RATE)
        power = np.abs(np.fft.rfft(sound.mean(axis=1))) ** 2
        share = [np.sum(power[(f >= a) & (f < b)]) / np.sum(power) * 100 for a, b in ((0, 120), (120, 500), (500, 2000), (2000, 16000))]
        print(f"{name}: {len(sound) / RATE:.1f} 秒、頭 {np.max(np.abs(sound)):.2f}、平均 {10 * np.log10(np.mean(sound ** 2)):.1f} dB、低 {share[0]:.0f}% 中低 {share[1]:.0f}% 中 {share[2]:.0f}% 高 {share[3]:.0f}%、つなぎ目の段差 {np.max(np.abs(sound[0] - sound[-1])):.3f}")
