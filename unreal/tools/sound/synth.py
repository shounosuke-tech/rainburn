"""音を計算で作る部品。numpy だけを使う (入れ方は make.py の先頭)。時間は秒、高さは Hz。"""
import json
import os
import wave

import numpy as np

ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art")


class Bench:
    """1つの音を重ねて作る台。乱数は名前から決まり、何度作っても同じ音になる。"""

    def __init__(self, seconds, rate=48000, seed=1):
        self.rate, self.out = rate, np.zeros(int(seconds * rate))
        self.random = np.random.default_rng(seed)

    def time(self, seconds):
        return np.arange(int(seconds * self.rate)) / self.rate

    def add(self, sound, at=0.0, gain=1.0):
        start = int(at * self.rate)
        end = min(len(self.out), start + len(sound))
        if end > start:
            self.out[start:end] += sound[:end - start] * gain
        return self

    def band(self, sound, low, high, soft=0.35):
        """low から high の高さだけを残す。端はなだらか。"""
        size = len(sound) * 2
        f = np.fft.rfftfreq(size, 1 / self.rate)
        f[0] = 1e-3
        shape = 1 / (1 + (low / f) ** (2 / soft)) if low > 0 else 1.0
        shape = shape / (1 + (f / high) ** (2 / soft))
        return np.fft.irfft(np.fft.rfft(sound, size) * shape, size)[:len(sound)]

    def noise(self, seconds, low, high, decay, attack=0.0004, power=1.0):
        """だんだん消える雑音。decay は 1/e になるまでの時間。"""
        t = self.time(seconds)
        return self.band(self.random.standard_normal(len(t)), low, high) * np.minimum(t / attack, 1) * np.exp(-(t / decay) ** power)

    def sweep(self, seconds, start, end, speed, decay, attack=0.0005, shape=1.0):
        """高さが start から end へ落ちる音。shape を上げると、角のある音になる。"""
        t = self.time(seconds)
        phase = 2 * np.pi * np.cumsum(end + (start - end) * np.exp(-t / speed)) / self.rate
        tone = np.sin(phase)
        if shape > 1:
            tone = np.tanh(tone * shape) / np.tanh(shape)
        return tone * np.minimum(t / attack, 1) * np.exp(-t / decay)

    def ring(self, seconds, partials, decay, attack=0.0003):
        """金属の鳴り。partials は (高さ, 強さ) の並び。高いほど早く消える。"""
        t = self.time(seconds)
        low = min(f for f, _ in partials)
        return sum(a * np.sin(2 * np.pi * f * t + i * 1.7) * np.exp(-t / (decay * (low / f) ** 0.6)) for i, (f, a) in enumerate(partials)) * np.minimum(t / attack, 1)

    def click(self, at, pitch=2600, gain=1.0, seconds=0.05):
        """機械のかちっという音。"""
        self.add(self.ring(seconds, [(pitch, 1), (pitch * 1.53, 0.7), (pitch * 2.31, 0.5)], 0.009), at, gain * 0.5)
        return self.add(self.noise(seconds, pitch * 0.6, pitch * 3, 0.004), at, gain * 0.35)

    def alley(self, wet=0.3, size=1.0, dark=3200):
        """狭い路地の響き。壁からの返りと、短い残響。"""
        dry = self.out.copy()
        for at, gain in ((0.021, 0.5), (0.037, 0.42), (0.058, 0.34), (0.083, 0.28), (0.121, 0.2), (0.167, 0.14)):
            self.add(self.band(dry, 180, dark), at * size, gain * wet)
        length = int(0.5 * size * self.rate)
        t = np.arange(length) / self.rate
        tail = self.random.standard_normal(length) * np.exp(-t / (0.11 * size))
        n = len(dry) + length
        wash = np.fft.irfft(np.fft.rfft(dry, n) * np.fft.rfft(tail, n), n)[:len(dry)]
        self.out += self.band(wash, 220, dark) * wet / max(1e-9, np.sqrt(np.sum(tail ** 2))) * 0.9
        return self

    def drive(self, amount):
        """つぶして厚くする。"""
        self.out = np.tanh(self.out / max(1e-9, np.max(np.abs(self.out))) * amount)
        return self


def loudness(sound, rate):
    """耳の感じ方に近い大きさ (dB)。いちばん大きい 50 ミリ秒を、低い音を割り引いて測る。"""
    size = len(sound)
    f = np.fft.rfftfreq(size, 1 / rate)
    heard = np.fft.irfft(np.fft.rfft(sound) * (f ** 2 / (f ** 2 + 180.0 ** 2)), size)
    window = max(1, int(0.05 * rate))
    power = np.convolve(heard ** 2, np.ones(window) / window, "same")
    return 10 * np.log10(np.max(power) + 1e-12)


def read_wav(path):
    with wave.open(path, "rb") as file:
        data = np.frombuffer(file.readframes(file.getnframes()), {1: np.uint8, 2: np.int16}[file.getsampwidth()]).astype(float)
        data = (data - 128) / 128 if file.getsampwidth() == 1 else data / 32768
        return data.reshape(-1, file.getnchannels()).mean(axis=1), file.getframerate()


def fade_out(sound, rate, seconds=0.02):
    count = min(len(sound), int(seconds * rate))
    sound[-count:] *= np.linspace(1, 0, count)
    return sound


def save(kind, name, sound, rate, loop, origin):
    """素材のフォルダに wav と説明を書く。sound は (長さ,) か (長さ, 2)。"""
    folder = os.path.join(ART, kind, name)
    os.makedirs(folder, exist_ok=True)
    data = np.atleast_2d(sound.T).T
    with wave.open(os.path.join(folder, name + ".wav"), "wb") as file:
        file.setnchannels(data.shape[1])
        file.setsampwidth(2)
        file.setframerate(rate)
        file.writeframes((np.clip(data, -1, 1) * 32767).astype("<i2").tobytes())
    with open(os.path.join(folder, "asset.json"), "w", encoding="utf-8", newline="\n") as file:
        file.write('{\n\t"loop": %s\n}\n' % ("true" if loop else "false"))
    about = os.path.join(folder, "about.json")
    if not os.path.exists(about):
        with open(about, "w", encoding="utf-8", newline="\n") as file:
            json.dump({"owner": "", "status": "review", "origin": origin, "license": "自社", "ai": True}, file, ensure_ascii=False, indent="\t")
            file.write("\n")
