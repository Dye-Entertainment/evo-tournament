#!/usr/bin/env python3
import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 22050
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "resources" / "sounds"
rng = random.Random(1337)


def samples(duration):
    return int(RATE * duration)


def envelope(i, n, attack=0.005, release=None, curve=4.0):
    t = i / RATE
    a = min(1.0, t / attack) if attack > 0 else 1.0
    if release is None:
        r = math.exp(-curve * i / n)
    else:
        r = max(0.0, 1.0 - max(0, i - (n - samples(release))) / max(1, samples(release)))
    return a * r


def sweep(f0, f1, i, n):
    return f0 + (f1 - f0) * (i / n)


class Osc:
    def __init__(self):
        self.phase = 0.0

    def sine(self, freq):
        self.phase += 2 * math.pi * freq / RATE
        return math.sin(self.phase)

    def square(self, freq):
        self.phase += 2 * math.pi * freq / RATE
        return 1.0 if math.sin(self.phase) >= 0 else -1.0

    def saw(self, freq):
        self.phase += freq / RATE
        return 2.0 * (self.phase % 1.0) - 1.0


class LowPass:
    def __init__(self, cutoff):
        self.value = 0.0
        self.set(cutoff)

    def set(self, cutoff):
        rc = 1.0 / (2 * math.pi * cutoff)
        self.alpha = (1.0 / RATE) / (rc + 1.0 / RATE)

    def __call__(self, x):
        self.value += self.alpha * (x - self.value)
        return self.value


def noise():
    return rng.uniform(-1.0, 1.0)


def write(name, data, gain=0.8):
    peak = max(1e-6, max(abs(x) for x in data))
    scale = gain / peak
    OUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(RATE)
        frames = bytearray()
        for x in data:
            frames += struct.pack("<h", int(max(-1.0, min(1.0, x * scale)) * 32767))
        handle.writeframes(bytes(frames))


def rifle():
    n = samples(0.11)
    o, lp = Osc(), LowPass(5000)
    return [envelope(i, n, curve=5) * (0.7 * o.saw(sweep(1400, 380, i, n)) + 0.35 * lp(noise())) for i in range(n)]


def nova_fire():
    n = samples(0.4)
    o, lp = Osc(), LowPass(1200)
    out = []
    for i in range(n):
        lp.set(300 + 2500 * (1 - i / n))
        out.append(envelope(i, n, attack=0.01, curve=3.5) * (0.6 * o.sine(sweep(260, 70, i, n)) + 0.6 * lp(noise())))
    return out


def explosion():
    n = samples(1.1)
    lp, rumble, o = LowPass(900), LowPass(120), Osc()
    out = []
    for i in range(n):
        lp.set(150 + 2200 * math.exp(-5 * i / n))
        out.append(envelope(i, n, attack=0.002, curve=4.5) * (0.9 * lp(noise()) + 0.8 * rumble(noise()) + 0.4 * o.sine(sweep(70, 35, i, n))))
    return out


def rail():
    n = samples(0.55)
    a, b, lp = Osc(), Osc(), LowPass(7000)
    out = []
    for i in range(n):
        crack = math.exp(-60 * i / n) * noise()
        tone = 0.5 * a.sine(sweep(3200, 500, i, n)) + 0.3 * b.sine(sweep(1600, 900, i, n) * (1 + 0.02 * math.sin(i * 0.02)))
        out.append(envelope(i, n, attack=0.001, curve=3.2) * (tone + 0.9 * lp(crack)))
    return out


def jump():
    n = samples(0.1)
    o = Osc()
    return [envelope(i, n, curve=6) * o.sine(sweep(260, 520, i, n)) for i in range(n)]


def land():
    n = samples(0.12)
    lp = LowPass(400)
    return [envelope(i, n, attack=0.001, curve=7) * lp(noise()) for i in range(n)]


def pad():
    n = samples(0.5)
    o = Osc()
    return [envelope(i, n, curve=3) * o.sine(sweep(180, 900, i, n) * (1 + 0.05 * math.sin(2 * math.pi * 18 * i / RATE))) for i in range(n)]


def dodge():
    n = samples(0.22)
    lp = LowPass(2000)
    out = []
    for i in range(n):
        lp.set(400 + 3000 * math.sin(math.pi * i / n))
        out.append(math.sin(math.pi * i / n) * lp(noise()))
    return out


def chime(freqs, step, length, curve=5):
    total = samples(step * (len(freqs) - 1) + length)
    out = [0.0] * total
    for k, f in enumerate(freqs):
        o, o2 = Osc(), Osc()
        start = samples(step * k)
        n = samples(length)
        for i in range(n):
            if start + i < total:
                out[start + i] += envelope(i, n, curve=curve) * (0.7 * o.sine(f) + 0.2 * o2.sine(f * 2.01))
    return out


def pickup_health():
    return chime([523, 659, 784], 0.06, 0.25)


def pickup_armor():
    return chime([392, 494, 587, 784], 0.04, 0.4, curve=4)


def pickup_weapon():
    n = samples(0.08)
    lp = LowPass(3000)
    clack = [envelope(i, n, attack=0.001, curve=8) * lp(noise()) for i in range(n)]
    tones = chime([330, 660], 0.05, 0.3)
    out = [0.0] * max(len(clack), len(tones))
    for i, x in enumerate(clack):
        out[i] += x
    for i, x in enumerate(tones):
        out[i] += 0.8 * x
    return out


def pickup_ammo():
    return chime([440, 554], 0.04, 0.15, curve=6)


def hit():
    n = samples(0.05)
    o = Osc()
    return [envelope(i, n, attack=0.001, curve=6) * o.square(1900) * 0.6 for i in range(n)]


def hurt():
    n = samples(0.18)
    o, lp = Osc(), LowPass(900)
    return [envelope(i, n, curve=4) * lp(math.tanh(3 * o.saw(sweep(170, 110, i, n)))) for i in range(n)]


def death():
    n = samples(0.7)
    o, lp = Osc(), LowPass(1500)
    return [envelope(i, n, attack=0.005, curve=3) * (0.6 * o.saw(sweep(300, 60, i, n)) + 0.5 * lp(noise())) for i in range(n)]


def frag():
    return chime([880, 1318], 0.07, 0.5, curve=4)


def spawn():
    n = samples(0.6)
    o, o2 = Osc(), Osc()
    return [math.sin(math.pi * i / n) * (0.5 * o.sine(sweep(300, 1200, i, n)) + 0.3 * o2.sine(sweep(450, 1800, i, n))) for i in range(n)]


def match_end():
    return chime([392, 523, 659, 784, 1046], 0.16, 0.9, curve=3)


def empty():
    n = samples(0.05)
    lp = LowPass(2500)
    return [envelope(i, n, attack=0.001, curve=10) * lp(noise()) for i in range(n)]


def switch():
    n = samples(0.07)
    o, lp = Osc(), LowPass(2000)
    return [envelope(i, n, attack=0.001, curve=7) * (0.5 * lp(noise()) + 0.4 * o.square(240)) for i in range(n)]


def projectile_hum():
    n = samples(0.3)
    o = Osc()
    return [math.sin(math.pi * i / n) * o.sine(110 + 20 * math.sin(i * 0.004)) for i in range(n)]


def scatter():
    n = samples(0.5)
    lp, body, o = LowPass(6000), LowPass(400), Osc()
    out = []
    for i in range(n):
        lp.set(600 + 6000 * math.exp(-9 * i / n))
        crack = lp(noise())
        out.append(envelope(i, n, attack=0.001, curve=5.5) * (0.9 * crack + 0.7 * body(noise()) + 0.35 * o.sine(sweep(110, 45, i, n))))
    # A pump-action clack near the end.
    start = int(n * 0.62)
    for i in range(start, min(n, start + samples(0.03))):
        out[i] += 0.35 * noise() * (1 - (i - start) / samples(0.03))
    return out


class BandPass:
    """Two-pole resonator, used for vowel formants."""

    def __init__(self, freq, q=6.0):
        self.y1 = self.y2 = 0.0
        self.set(freq, q)

    def set(self, freq, q=6.0):
        w = 2 * math.pi * freq / RATE
        r = 1.0 - w / (2 * q)
        self.a1 = 2 * r * math.cos(w)
        self.a2 = -r * r
        self.g = 1 - r

    def __call__(self, x):
        y = self.g * x + self.a1 * self.y1 + self.a2 * self.y2
        self.y2, self.y1 = self.y1, y
        return y


def mix_into(out, start, data, gain=1.0):
    for i, x in enumerate(data):
        if 0 <= start + i < len(out):
            out[start + i] += gain * x


def kick(length=0.25):
    n = samples(length)
    o = Osc()
    return [math.exp(-8 * i / n) * math.tanh(2.5 * o.sine(40 + 110 * math.exp(-30 * i / n))) for i in range(n)]


def snare(length=0.2):
    n = samples(length)
    o, lp = Osc(), LowPass(5000)
    return [math.exp(-14 * i / n) * (0.7 * lp(noise()) + 0.4 * o.sine(190)) for i in range(n)]


def hat(length=0.05):
    n = samples(length)
    hp = LowPass(9000)
    prev = [0.0]

    def tick(i):
        x = noise()
        y = x - hp(x)
        return math.exp(-40 * i / n) * y

    return [tick(i) for i in range(n)]


def wobble_bass(duration, freq, rates, gain=1.0):
    """A detuned saw bass through a low-pass whose cutoff swings with an LFO; `rates` lists
    (seconds, wobbles per second) segments."""
    n = samples(duration)
    o1, o2, o3 = Osc(), Osc(), Osc()
    lp1, lp2 = LowPass(400), LowPass(400)
    out = []
    lfo_phase = 0.0
    segment_end = 0.0
    rate = rates[0][1]
    queue = list(rates)
    for i in range(n):
        t = i / RATE
        if t >= segment_end and queue:
            length, rate = queue.pop(0)
            segment_end = t + length
            lfo_phase = 0.0
        lfo_phase += rate / RATE
        lfo = 0.5 - 0.5 * math.cos(2 * math.pi * lfo_phase)
        cutoff = 120 + 2600 * lfo ** 1.5
        lp1.set(cutoff)
        lp2.set(cutoff)
        raw = 0.5 * o1.saw(freq) + 0.5 * o2.saw(freq * 1.007) + 0.6 * o3.square(freq * 0.5)
        out.append(gain * math.tanh(2.2 * lp2(lp1(raw))))
    return out


def dubstep_fire():
    # A short "wub" with a laser zap on top.
    out = wobble_bass(0.45, 55, [(0.45, 9.0)])
    n = len(out)
    zap = Osc()
    for i in range(n):
        out[i] = envelope(i, n, attack=0.003, curve=3.0) * (out[i] + 0.35 * zap.square(sweep(1800, 300, i, n)) * math.exp(-10 * i / n))
    return out


def wub():
    # The dance a Dubstep Gun victim is forced into: half-time drums and a wobble bass whose
    # rate speeds up towards the end.
    duration = 2.45
    beat = 60.0 / 140.0
    out = wobble_bass(duration, 49, [(beat * 2, 140 / 60 * 1), (beat * 2, 140 / 60 * 2), (beat, 140 / 60 * 3), (duration, 140 / 60 * 4)], 0.8)
    for k in range(6):
        t = k * beat
        if k % 4 == 0:
            mix_into(out, samples(t), kick(), 0.9)
        if k % 4 == 2:
            mix_into(out, samples(t), snare(), 0.8)
        mix_into(out, samples(t + beat * 0.5), hat(), 0.25)
    # Rising sweep into the drop.
    n = len(out)
    riser = Osc()
    for i in range(n):
        t = i / RATE
        if t > duration - 1.0:
            k = (t - (duration - 1.0)) / 1.0
            out[i] += 0.25 * k * (riser.saw(200 + 1800 * k * k) * 0.5 + noise() * 0.5)
    return out


def drop():
    # The bass drops and the dancer goes off: a huge sub boom under a noise blast.
    n = samples(1.3)
    o, lp, sub = Osc(), LowPass(2500), Osc()
    out = []
    for i in range(n):
        lp.set(200 + 4000 * math.exp(-5 * i / n))
        boom = math.tanh(3.0 * o.sine(30 + 80 * math.exp(-6 * i / n)))
        out.append(envelope(i, n, attack=0.002, curve=3.0) * (0.9 * boom + 0.6 * lp(noise()) + 0.3 * sub.saw(41)))
    return out


def disco():
    duration = 3.4
    beat = 0.5
    out = [0.0] * samples(duration)
    bass = Osc()
    lp = LowPass(900)
    notes = [110, 220, 110, 220, 98, 196, 98, 196]
    for i in range(len(out)):
        t = i / RATE
        eighth = int(t / (beat / 2))
        f = notes[eighth % len(notes)]
        within = (t % (beat / 2)) / (beat / 2)
        out[i] += 0.35 * math.exp(-3 * within) * lp(bass.square(f))
    for k in range(int(duration / beat)):
        t = k * beat
        mix_into(out, samples(t), kick(0.2), 0.8)
        mix_into(out, samples(t + beat / 2), hat(0.12), 0.35)
        if k % 2 == 1:
            mix_into(out, samples(t), snare(0.15), 0.4)
    # Chord stabs on the off-beats of every other bar.
    for k in range(0, int(duration / beat), 2):
        t = k * beat + beat * 0.75
        stab = [0.0] * samples(0.15)
        for f in (440, 554, 659):
            o = Osc()
            for i in range(len(stab)):
                stab[i] += math.exp(-12 * i / len(stab)) * o.saw(f) * 0.2
        mix_into(out, samples(t), stab)
    n = len(out)
    return [x * min(1.0, (n - i) / samples(0.1)) for i, x in enumerate(out)]


def vowel(duration, pitch_from, pitch_to, formants, breath=0.0, vibrato=0.0):
    n = samples(duration)
    o = Osc()
    filters = [BandPass(f, q) for f, q, _ in formants]
    out = []
    for i in range(n):
        t = i / RATE
        pitch = sweep(pitch_from, pitch_to, i, n) * (1 + vibrato * math.sin(2 * math.pi * 6 * t))
        source = o.saw(pitch) + breath * noise()
        out.append(sum(g * f(source) for f, (_, _, g) in zip(filters, formants)))
    return out


def cluck():
    # "buk buk buk... ba-KAWK!"
    out = [0.0] * samples(3.0)
    hen = [(650, 5, 1.0), (1700, 8, 0.5), (2800, 10, 0.2)]
    t = 0.0
    for k in range(4):
        syllable = vowel(0.09, 520, 380, hen, breath=0.3)
        n = len(syllable)
        mix_into(out, samples(t), [x * envelope(i, n, attack=0.004, curve=5) for i, x in enumerate(syllable)])
        t += 0.17 + 0.04 * (k % 2)
    t += 0.15
    ba = vowel(0.08, 480, 520, hen, breath=0.3)
    mix_into(out, samples(t), [x * envelope(i, len(ba), attack=0.004, curve=3) for i, x in enumerate(ba)])
    kawk = vowel(0.42, 760, 520, [(800, 5, 1.0), (1500, 8, 0.6), (2900, 10, 0.25)], breath=0.4, vibrato=0.02)
    n = len(kawk)
    mix_into(out, samples(t + 0.1), [x * math.sin(math.pi * i / n) ** 0.5 for i, x in enumerate(kawk)], 1.2)
    t += 0.75
    for k in range(3):
        syllable = vowel(0.08, 500, 390, hen, breath=0.3)
        n = len(syllable)
        mix_into(out, samples(t), [x * envelope(i, n, attack=0.004, curve=5) for i, x in enumerate(syllable)])
        t += 0.18
    return out


def airhorn():
    out = []
    for length, gap in ((0.16, 0.06), (0.16, 0.06), (0.95, 0.0)):
        n = samples(length)
        oscs = [Osc() for _ in range(4)]
        lp = LowPass(3200)
        for i in range(n):
            dip = 1.0 - 0.06 * math.exp(-40 * i / n)
            raw = sum(o.saw(f * dip) for o, f in zip(oscs, (415, 419, 554, 559)))
            a = min(1.0, i / samples(0.01)) * min(1.0, (n - i) / samples(0.03))
            out.append(a * math.tanh(1.5 * lp(raw) * 0.4))
        out.extend([0.0] * samples(gap))
    return out


def laugh():
    # "ha ha ha ha ha", each a little lower and quicker.
    out = [0.0] * samples(2.1)
    a_vowel = [(800, 5, 1.0), (1200, 7, 0.7), (2600, 10, 0.2)]
    t = 0.0
    for k in range(9):
        pitch = 270 - 10 * k
        h = [noise() * 0.25 * math.sin(math.pi * i / samples(0.03)) for i in range(samples(0.03))]
        mix_into(out, samples(t), h)
        syllable = vowel(0.13, pitch * 1.08, pitch * 0.92, a_vowel, breath=0.25)
        n = len(syllable)
        mix_into(out, samples(t + 0.025), [x * math.sin(math.pi * i / n) for i, x in enumerate(syllable)])
        t += 0.2 - 0.006 * k
    return out


def whistle():
    # A cheeky two-part whistle: up, then up-and-down.
    out = []
    o = Osc()
    for f0, f1, f2, length in ((1100, 2500, 2500, 0.28), (1300, 2700, 1200, 0.62)):
        n = samples(length)
        for i in range(n):
            k = i / n
            f = f0 + (f1 - f0) * min(1.0, k * 2.5) if f2 == f1 else (f0 + (f1 - f0) * min(1.0, k * 3)) if k < 0.33 else f1 + (f2 - f1) * (k - 0.33) / 0.67
            out.append(math.sin(math.pi * k) ** 0.6 * (o.sine(f * (1 + 0.004 * math.sin(i * 0.02))) + 0.05 * noise()))
        out.extend([0.0] * samples(0.14))
    return out


def trombone():
    # Sad "wah wah wah waaah".
    out = []
    o, lp = Osc(), LowPass(500)
    for freq, length in ((233, 0.42), (220, 0.42), (208, 0.42), (196, 1.3)):
        n = samples(length)
        for i in range(n):
            k = i / n
            wah = math.sin(math.pi * min(1.0, k * (1.0 if length < 1 else 3.0)))
            lp.set(250 + 1500 * wah)
            vib = 1 + (0.025 * math.sin(2 * math.pi * 5.5 * i / RATE) * k if length > 1 else 0.0)
            a = min(1.0, i / samples(0.03)) * min(1.0, (n - i) / samples(0.06))
            out.append(a * math.tanh(2.0 * lp(o.saw(freq * vib))))
        out.extend([0.0] * samples(0.04))
    return out


def cricket():
    # A tiny chirp, then a thump far too big for the gun that made it.
    n = samples(0.9)
    chirp, boom, lp = Osc(), Osc(), LowPass(1800)
    out = []
    for i in range(n):
        t = i / RATE
        x = 0.0
        if t < 0.05:
            x += 0.5 * chirp.sine(4200 + 1500 * math.sin(t * 900)) * (1 - t / 0.05)
        if t > 0.035:
            k = i - samples(0.035)
            m = n - samples(0.035)
            x += envelope(k, m, attack=0.002, curve=4.5) * (math.tanh(3.0 * boom.sine(38 + 90 * math.exp(-9 * k / m))) + 0.5 * lp(noise()))
        out.append(x)
    return out


def ripper():
    n = samples(0.22)
    a, b, lp = Osc(), Osc(), LowPass(4000)
    out = []
    for i in range(n):
        whine = 0.5 * a.saw(sweep(900, 1500, i, n)) + 0.3 * b.square(sweep(450, 760, i, n))
        out.append(envelope(i, n, attack=0.003, curve=3.0) * (lp(whine) + 0.25 * noise() * math.exp(-30 * i / n)))
    return out


def bounce():
    n = samples(0.12)
    o, lp = Osc(), LowPass(2500)
    return [envelope(i, n, attack=0.001, curve=7) * (0.7 * o.sine(sweep(520, 300, i, n)) + 0.5 * lp(noise())) for i in range(n)]


def throw():
    n = samples(0.25)
    lp = LowPass(800)
    out = []
    for i in range(n):
        lp.set(400 + 2200 * math.sin(math.pi * i / n))
        out.append(math.sin(math.pi * i / n) ** 2 * lp(noise()))
    return out


def mine_arm():
    out = []
    for k, freq in enumerate((1250, 1250, 1870)):
        n = samples(0.07)
        o = Osc()
        out += [envelope(i, n, attack=0.002, curve=3) * o.square(freq) * 0.6 for i in range(n)]
        out += [0.0] * samples(0.05)
    return out


def ricochet():
    n = samples(0.3)
    o, lp = Osc(), LowPass(6000)
    out = []
    for i in range(n):
        out.append(envelope(i, n, attack=0.001, curve=4) * (0.5 * o.sine(sweep(2600, 1700, i, n)) + 0.4 * lp(noise()) * math.exp(-20 * i / n)))
    return out


def growl():
    n = samples(0.6)
    a, b, lp = Osc(), Osc(), LowPass(700)
    out = []
    for i in range(n):
        wobble = 1 + 0.15 * math.sin(i * 0.0025) + 0.08 * math.sin(i * 0.011)
        tone = 0.6 * a.saw(70 * wobble) + 0.4 * b.saw(105 * wobble)
        out.append(math.sin(math.pi * min(1, i / (n * 0.85))) ** 0.5 * (lp(tone) + 0.3 * lp(noise())))
    return out


def chomp():
    n = samples(0.35)
    o, lp, wet = Osc(), LowPass(2500), LowPass(500)
    out = []
    for i in range(n):
        crunch = math.exp(-25 * i / n) * lp(noise())
        thud = o.sine(sweep(140, 50, i, n)) * math.exp(-8 * i / n)
        out.append(0.9 * crunch + 0.8 * thud + 0.5 * wet(noise()) * math.exp(-4 * i / n))
    return out


def spikes():
    n = samples(0.3)
    a, b, lp = Osc(), Osc(), LowPass(8000)
    out = []
    for i in range(n):
        ring = 0.4 * a.sine(1850) + 0.3 * b.sine(2730)
        out.append(envelope(i, n, attack=0.001, curve=6) * (ring + 0.7 * lp(noise()) * math.exp(-30 * i / n)))
    return out


def sizzle():
    n = samples(0.4)
    hp = LowPass(9000)
    out = []
    for i in range(n):
        crackle = noise() * (1.0 if rng.random() < 0.08 else 0.25)
        out.append(math.sin(math.pi * i / n) * hp(crackle))
    return out


def grav_fire():
    # A rising, warbling bloop.
    n = samples(0.45)
    a, b = Osc(), Osc()
    out = []
    for i in range(n):
        t = i / n
        f = 220 * (1 + 2.5 * t * t)
        out.append(envelope(i, n, attack=0.01, curve=3) * (0.6 * a.sine(f * (1 + 0.05 * math.sin(i * 0.02))) + 0.3 * b.sine(f * 1.5)))
    return out


def float_up():
    # Floaty shimmer that slowly climbs.
    n = samples(0.9)
    oscs = [Osc() for _ in range(4)]
    out = []
    for i in range(n):
        t = i / n
        x = sum(o.sine(f * (1 + 0.6 * t) * (1 + 0.01 * math.sin(i * 0.004 * (k + 1)))) for k, (o, f) in enumerate(zip(oscs, (440, 660, 880, 1320))))
        out.append(math.sin(math.pi * t) * 0.25 * x)
    return out


def slam():
    # A heavy body hitting the floor.
    n = samples(0.5)
    o, lp = Osc(), LowPass(600)
    return [envelope(i, n, attack=0.001, curve=6) * (0.9 * math.tanh(2 * o.sine(sweep(90, 30, i, n))) + 0.7 * lp(noise())) for i in range(n)]


def shrink():
    # Descending cartoon zap.
    n = samples(0.4)
    a, b = Osc(), Osc()
    out = []
    for i in range(n):
        f = sweep(1800, 300, i, n)
        out.append(envelope(i, n, attack=0.003, curve=2.5) * (0.5 * a.square(f) * 0.4 + 0.5 * b.sine(f * 1.01 + 30 * math.sin(i * 0.05))))
    return out


def swap():
    # Two whooshes passing each other with a ding.
    n = samples(0.45)
    lp1, lp2, o = LowPass(800), LowPass(800), Osc()
    out = []
    for i in range(n):
        t = i / n
        lp1.set(300 + 3000 * t)
        lp2.set(3300 - 3000 * t)
        x = math.sin(math.pi * t) * (lp1(noise()) + lp2(noise()))
        if t > 0.45:
            x += 0.5 * o.sine(1560) * math.exp(-8 * (t - 0.45))
        out.append(x)
    return out


def singularity():
    # A deep, sucking drone that falls in pitch.
    n = samples(1.6)
    a, b, lp = Osc(), Osc(), LowPass(400)
    out = []
    for i in range(n):
        t = i / n
        lp.set(200 + 1200 * (1 - t))
        tone = a.saw(sweep(110, 40, i, n)) + 0.6 * b.saw(sweep(113, 41, i, n))
        out.append(math.sin(math.pi * min(1.0, t * 1.2)) ** 0.6 * (lp(tone) + 0.4 * lp(noise())))
    return out


def freeze():
    # Crackling ice with a glassy shimmer.
    n = samples(0.5)
    a, b, hp = Osc(), Osc(), LowPass(9000)
    out = []
    for i in range(n):
        crack = noise() * (1.0 if rng.random() < 0.05 else 0.15)
        ring = 0.3 * a.sine(2900 + 400 * math.sin(i * 0.002)) + 0.2 * b.sine(4100)
        out.append(envelope(i, n, attack=0.005, curve=3) * (hp(crack) + ring))
    return out


def shatter():
    # Glass breaking: a sharp crack and a shower of tinkling bits.
    n = samples(0.8)
    out = [0.0] * n
    lp = LowPass(7000)
    for i in range(n):
        out[i] += math.exp(-30 * i / n) * lp(noise())
    for _ in range(26):
        start = rng.randint(0, n - samples(0.1))
        freq = rng.uniform(2500, 6000)
        o = Osc()
        m = samples(rng.uniform(0.03, 0.09))
        for i in range(m):
            out[start + i] += 0.25 * envelope(i, m, attack=0.001, curve=6) * o.sine(freq)
    return out


def cluck_fire():
    # A startled squawk and a launch thump.
    n = samples(0.35)
    o, th = Osc(), Osc()
    out = []
    for i in range(n):
        t = i / n
        f = 900 + 500 * math.sin(t * 40) * (1 - t)
        x = 0.6 * math.tanh(3 * o.saw(f)) * envelope(i, n, attack=0.004, curve=5)
        x += 0.6 * th.sine(sweep(120, 50, i, n)) * math.exp(-12 * t)
        out.append(x)
    return out


def swing():
    # Blade whoosh with an electric buzz.
    n = samples(0.3)
    lp, o = LowPass(800), Osc()
    out = []
    for i in range(n):
        t = i / n
        lp.set(300 + 4000 * math.sin(math.pi * t))
        out.append(math.sin(math.pi * t) ** 1.5 * (lp(noise()) + 0.25 * o.saw(sweep(180, 260, i, n))))
    return out


def slash():
    # The blade connecting: a wet slice and a sizzle.
    n = samples(0.4)
    lp, hp = LowPass(1500), LowPass(8000)
    o = Osc()
    out = []
    for i in range(n):
        t = i / n
        out.append(math.exp(-10 * t) * (0.8 * lp(noise()) + 0.4 * o.sine(sweep(600, 200, i, n))) + 0.3 * math.exp(-4 * t) * hp(noise()) * (1.0 if rng.random() < 0.3 else 0.2))
    return out


def squish():
    # Cartoon splat.
    n = samples(0.3)
    o, lp = Osc(), LowPass(900)
    return [envelope(i, n, attack=0.002, curve=5) * (0.8 * o.sine(sweep(400, 90, i, n)) + 0.6 * lp(noise())) for i in range(n)]


def teleport():
    # Short sparkly blip.
    n = samples(0.25)
    a = Osc()
    return [envelope(i, n, attack=0.002, curve=4) * a.sine(sweep(600, 2400, i, n)) for i in range(n)]


def buzz():
    # An angry swarm leaving the hive.
    n = samples(0.6)
    oscs = [Osc() for _ in range(5)]
    lp = LowPass(3000)
    out = []
    for i in range(n):
        t = i / n
        x = sum(o.saw(f * (1 + 0.04 * math.sin(i * 0.01 * (k + 1)))) for k, (o, f) in enumerate(zip(oscs, (210, 233, 251, 270, 305))))
        out.append(math.sin(math.pi * min(1.0, t * 3)) * math.exp(-1.5 * t) * lp(x * 0.25 + 0.2 * noise()))
    return out


def anvil():
    # A heavy anvil hitting the ground: clang and thud.
    n = samples(0.9)
    oscs = [Osc() for _ in range(4)]
    th, lp = Osc(), LowPass(500)
    out = []
    for i in range(n):
        t = i / n
        ring = sum(o.sine(f) * a for o, f, a in zip(oscs, (523, 1307, 2213, 3311), (0.5, 0.35, 0.25, 0.15)))
        out.append(math.exp(-5 * t) * ring + math.exp(-14 * t) * (0.9 * th.sine(sweep(110, 40, i, n)) + 0.7 * lp(noise())))
    return out


def whistle_fall():
    # The cartoon whistle of something falling from the sky.
    n = samples(0.9)
    o = Osc()
    return [math.sin(math.pi * min(1.0, i / n * 1.1)) * 0.6 * o.sine(sweep(2200, 700, i, n)) for i in range(n)]


def strike():
    # A bowling ball crashing into pins.
    n = samples(0.8)
    out = [0.0] * n
    th, lp = Osc(), LowPass(400)
    for i in range(n):
        out[i] += math.exp(-10 * i / n) * (0.8 * th.sine(sweep(90, 45, i, n)) + 0.4 * lp(noise()))
    for _ in range(14):
        start = rng.randint(0, samples(0.35))
        m = samples(rng.uniform(0.05, 0.12))
        o, o2 = Osc(), Osc()
        freq = rng.uniform(700, 1400)
        for i in range(m):
            out[start + i] += 0.35 * envelope(i, m, attack=0.001, curve=7) * (o.sine(freq) + 0.6 * o2.sine(freq * 2.7) + 0.5 * noise())
    return out


def bowl():
    # A heavy ball launched with a deep thunk and a roll.
    n = samples(0.5)
    o, lp = Osc(), LowPass(300)
    return [envelope(i, n, attack=0.001, curve=4) * (0.8 * o.sine(sweep(150, 60, i, n)) + 0.6 * lp(noise())) for i in range(n)]


def polymorph():
    # Sparkly magic that ends in a surprised cluck.
    n = samples(0.6)
    a, b, c = Osc(), Osc(), Osc()
    out = []
    for i in range(n):
        t = i / n
        x = 0.4 * a.sine(sweep(400, 1600, i, n) * (1 + 0.1 * math.sin(i * 0.05))) + 0.25 * b.sine(2400 + 600 * math.sin(i * 0.03))
        if t > 0.6:
            x += 0.6 * math.tanh(3 * c.saw(900 + 400 * math.sin((t - 0.6) * 60))) * math.exp(-8 * (t - 0.6))
        out.append(math.sin(math.pi * min(1.0, t * 2)) * x)
    return out


def gate():
    # A portal tearing open: a swirling, rising whoosh.
    n = samples(1.2)
    lp, o, o2 = LowPass(500), Osc(), Osc()
    out = []
    for i in range(n):
        t = i / n
        lp.set(200 + 2500 * math.sin(math.pi * t))
        x = lp(noise()) + 0.3 * o.sine(sweep(80, 160, i, n) * (1 + 0.2 * math.sin(i * 0.004))) + 0.15 * o2.saw(sweep(60, 120, i, n))
        out.append(math.sin(math.pi * t) * x)
    return out


def poof():
    # A puff of smoke.
    n = samples(0.4)
    lp, o = LowPass(1200), Osc()
    return [envelope(i, n, attack=0.004, curve=6) * (lp(noise()) + 0.3 * o.sine(sweep(500, 1500, i, n))) for i in range(n)]


def charge():
    # A rising whine, building to a shot.
    n = samples(1.0)
    a, b = Osc(), Osc()
    out = []
    for i in range(n):
        t = i / n
        f = 200 + 1600 * t * t
        out.append(min(1.0, t * 4) * (0.5 * a.sine(f) + 0.3 * b.square(f * 0.5) * 0.3 + 0.1 * noise() * t))
    return out


def zap():
    # A crackling death ray.
    n = samples(0.5)
    a, hp = Osc(), LowPass(7000)
    out = []
    for i in range(n):
        t = i / n
        crack = noise() * (1.0 if rng.random() < 0.2 else 0.3)
        out.append(envelope(i, n, attack=0.001, curve=4) * (0.6 * math.tanh(4 * a.saw(sweep(900, 120, i, n))) + 0.6 * hp(crack)))
    return out


def hiss():
    # A lit fuse sputtering.
    n = samples(0.6)
    hp = LowPass(9000)
    out = []
    for i in range(n):
        t = i / n
        out.append(min(1.0, t * 8) * hp(noise() * (1.0 if rng.random() < 0.3 else 0.4)))
    return out


def thump():
    # A huge jelly landing hard.
    n = samples(0.7)
    o, wob, lp = Osc(), Osc(), LowPass(400)
    out = []
    for i in range(n):
        t = i / n
        x = 1.0 * math.tanh(3 * o.sine(sweep(70, 28, i, n))) * math.exp(-5 * t)
        x += 0.5 * wob.sine(180 + 60 * math.sin(t * 50)) * math.exp(-7 * t) + 0.6 * lp(noise()) * math.exp(-9 * t)
        out.append(x)
    return out


def boing():
    # A springy leap.
    n = samples(0.45)
    o = Osc()
    return [envelope(i, n, attack=0.002, curve=3) * o.sine(sweep(140, 420, i, n) * (1 + 0.15 * math.sin(i * 0.02))) for i in range(n)]


def thunder():
    # A lightning strike: crack, then a rumble.
    n = samples(1.0)
    hp, lp = LowPass(9000), LowPass(250)
    out = []
    for i in range(n):
        t = i / n
        out.append(math.exp(-40 * t) * hp(noise()) + 0.9 * math.exp(-3 * t) * lp(noise()) * (1 + 0.5 * math.sin(t * 30)))
    return out


def powerup():
    # A triumphant rising arpeggio.
    return chime([523, 659, 784, 1047, 1319], 0.07, 0.6, curve=3)


def gulp():
    # A big wet swallow.
    n = samples(0.45)
    o, lp = Osc(), LowPass(700)
    out = []
    for i in range(n):
        t = i / n
        f = 300 - 220 * t + 80 * math.sin(t * 25)
        out.append(math.sin(math.pi * t) * (0.8 * o.sine(f) + 0.5 * lp(noise())))
    return out


def crate():
    # A wooden crate thudding down.
    n = samples(0.35)
    o, lp = Osc(), LowPass(1200)
    return [envelope(i, n, attack=0.001, curve=9) * (0.8 * o.sine(sweep(160, 70, i, n)) + 0.7 * lp(noise())) for i in range(n)]


def peel_fire():
    # A hollow cartoon "thoomp" out of a tube, with a little rising pop.
    n = samples(0.32)
    o, o2, lp = Osc(), Osc(), LowPass(1200)
    out = []
    for i in range(n):
        t = i / n
        thump = math.exp(-14 * t) * o.sine(sweep(160, 70, i, n))
        pop = math.exp(-9 * t) * o2.sine(sweep(500, 1100, i, n)) * 0.45
        out.append(thump + pop + 0.25 * math.exp(-30 * t) * lp(noise()))
    return out


def slip():
    # A slide-whistle zip upward, then a flat thud on the floor.
    out = []
    o = Osc()
    n = samples(0.38)
    for i in range(n):
        t = i / n
        out.append(math.sin(math.pi * min(1.0, t * 1.3)) * o.sine(500 + 1500 * t * t + 30 * math.sin(i * 0.004)))
    lp, o2 = LowPass(300), Osc()
    n = samples(0.32)
    for i in range(n):
        t = i / n
        out.append(math.exp(-11 * t) * (0.9 * o2.sine(sweep(110, 45, i, n)) + 0.8 * lp(noise())))
    return out


def vomit():
    # A wet, gurgling "bleuargh".
    n = samples(0.75)
    o, o2, lp, lp2 = Osc(), Osc(), LowPass(900), LowPass(500)
    out = []
    for i in range(n):
        t = i / n
        lp.set(400 + 900 * math.sin(math.pi * t))
        gurgle = 1 + 0.5 * math.sin(2 * math.pi * 23 * i / RATE)
        voice = o.saw(sweep(170, 95, i, n) * gurgle) * 0.5 + 0.3 * o2.sine(sweep(90, 60, i, n))
        out.append(math.sin(math.pi * min(1.0, t * 4)) * math.exp(-1.2 * t) * (lp(voice) + 0.7 * lp2(noise()) * gurgle))
    return out


def groan():
    # A low zombie moan.
    n = samples(1.0)
    o, o2, lp = Osc(), Osc(), LowPass(700)
    out = []
    for i in range(n):
        t = i / n
        f = 105 + 25 * math.sin(math.pi * t) - 20 * t
        lp.set(300 + 500 * math.sin(math.pi * t))
        out.append(math.sin(math.pi * t) ** 0.7 * lp(o.saw(f) * 0.6 + o2.saw(f * 1.5) * 0.3 + 0.15 * noise()))
    return out


def scream():
    # A jumpscare: a slam of noise into a shrieking, warbling zombie screech.
    n = samples(1.1)
    o, o2, o3, lp, hp = Osc(), Osc(), Osc(), LowPass(5000), LowPass(300)
    formants = [BandPass(800, 5.0), BandPass(1300, 6.0), BandPass(2900, 8.0)]
    out = []
    for i in range(n):
        t = i / n
        warble = 1 + 0.06 * math.sin(2 * math.pi * 31 * i / RATE) + 0.03 * noise()
        pitch = (520 + 260 * math.sin(math.pi * min(1.0, t * 1.6))) * warble
        voice = o.saw(pitch) + 0.6 * o2.saw(pitch * 1.49) + 0.4 * o3.square(pitch * 0.5)
        shriek = sum(f(voice) for f in formants) + 0.5 * lp(noise())
        # A low thud right at the start, for the slam.
        thud = math.exp(-14 * t) * (math.sin(2 * math.pi * sweep(90, 35, i, n) * i / RATE) + 0.6 * hp(noise()))
        level = min(1.0, i / samples(0.01)) * (1 - t) ** 0.6
        out.append(level * shriek * 0.7 + thud * 1.2)
    peak = max(abs(x) for x in out) or 1.0
    return [max(-1.0, min(1.0, 1.4 * x / peak)) for x in out]


def probe():
    # The Rectifier going in: a wet squelch, a cartoon "boing" and an electric zap.
    n = samples(0.45)
    o, o2, o3, lp = Osc(), Osc(), Osc(), LowPass(900)
    out = []
    for i in range(n):
        t = i / n
        squelch = math.exp(-10 * t) * lp(noise()) * (0.6 + 0.4 * math.sin(2 * math.pi * 23 * i / RATE))
        boing = math.exp(-5 * t) * o.sine(sweep(220, 560, i, n) * (1 + 0.08 * math.sin(2 * math.pi * 14 * i / RATE)))
        zap = math.exp(-18 * t) * o2.square(1800 + 900 * math.sin(2 * math.pi * 60 * i / RATE)) * 0.25
        out.append(squelch * 1.2 + boing * 0.7 + zap + 0.2 * math.exp(-25 * t) * o3.saw(90))
    return out


def rocket():
    # A firework being lit: the fuse fizzes, then it screams up into the sky with a rising whistle.
    out = []
    hp = LowPass(4000)
    n = samples(0.5)
    for i in range(n):
        t = i / n
        crackle = noise() * (0.5 + 0.5 * (rng.random() < 0.08))
        out.append(0.45 * (0.6 + 0.4 * t) * (crackle - hp(crackle)))
    o, lp = Osc(), LowPass(2500)
    n = samples(1.7)
    for i in range(n):
        t = i / n
        whistle = o.sine(700 + 1900 * t ** 1.4 + 25 * math.sin(2 * math.pi * 9 * i / RATE))
        roar = lp(noise())
        level = min(1.0, t * 12) * (1 - t) ** 0.4
        out.append(level * (0.55 * whistle + 0.6 * roar))
    return out


def fireworks():
    # The burst: a deep boom followed by a long tail of crackling pops.
    n = samples(1.8)
    o, lp, lp2 = Osc(), LowPass(220), LowPass(3000)
    out = [0.0] * n
    for i in range(n):
        t = i / n
        boom = math.exp(-7 * t) * (o.sine(sweep(80, 30, i, n)) + 1.4 * lp(noise()))
        out[i] = boom * 1.3 + 0.25 * math.exp(-30 * t) * noise()
    pop_rng = random.Random(77)
    for _ in range(70):
        start = samples(0.12 + pop_rng.random() * 1.4)
        length = samples(0.015 + pop_rng.random() * 0.02)
        gain = 0.25 + 0.45 * pop_rng.random()
        for k in range(length):
            if start + k < n:
                out[start + k] += gain * math.exp(-8 * k / length) * lp2(noise())
    return out


def pump():
    # One stroke of a bicycle pump: a rubbery squeak up, then a rushing whoosh of air down.
    out = []
    o = Osc()
    n = samples(0.14)
    for i in range(n):
        t = i / n
        out.append(0.35 * math.sin(math.pi * t) * o.square(sweep(700, 1100, i, n) + 40 * math.sin(i * 0.02)))
    lp, hp = LowPass(2500), LowPass(500)
    n = samples(0.26)
    for i in range(n):
        t = i / n
        x = noise()
        air = lp(x) - hp(x)
        out.append(math.sin(math.pi * min(1.0, t * 1.4)) * air * 1.3)
    return out


def pop():
    # A balloon the size of a person going off: a sharp crack, a deep thump and a wet spatter.
    n = samples(0.9)
    o, lp, lp2 = Osc(), LowPass(180), LowPass(1500)
    out = [0.0] * n
    for i in range(n):
        t = i / n
        crack = math.exp(-60 * t) * noise() * 1.5
        thump = math.exp(-9 * t) * (o.sine(sweep(110, 35, i, n)) + 0.8 * lp(noise()))
        out[i] = crack + thump
    splat_rng = random.Random(91)
    for _ in range(25):
        start = samples(0.05 + splat_rng.random() * 0.6)
        length = samples(0.02 + splat_rng.random() * 0.04)
        gain = 0.15 + 0.3 * splat_rng.random()
        for k in range(length):
            if start + k < n:
                out[start + k] += gain * math.exp(-6 * k / length) * lp2(noise())
    return out


def saber():
    # A lightsaber igniting: a rising snap into a buzzing, wavering hum.
    n = samples(0.8)
    o, o2, o3, lp = Osc(), Osc(), Osc(), LowPass(1800)
    out = []
    for i in range(n):
        t = i / n
        pitch = 90 + 30 * math.sin(2 * math.pi * 3 * i / RATE)
        ignite = math.exp(-12 * t) * o3.saw(sweep(300, 1400, i, n))
        hum = o.saw(pitch) * 0.5 + o2.saw(pitch * 1.505) * 0.35
        level = min(1.0, t * 20) * (1 - t) ** 0.5
        out.append(level * lp(hum) * 1.2 + 0.4 * ignite)
    return out


SOUNDS = {
    "rifle": (rifle, 0.55),
    "nova_fire": (nova_fire, 0.8),
    "explosion": (explosion, 0.95),
    "rail": (rail, 0.85),
    "jump": (jump, 0.35),
    "land": (land, 0.5),
    "pad": (pad, 0.6),
    "dodge": (dodge, 0.5),
    "pickup_health": (pickup_health, 0.6),
    "pickup_armor": (pickup_armor, 0.6),
    "pickup_weapon": (pickup_weapon, 0.7),
    "pickup_ammo": (pickup_ammo, 0.5),
    "hit": (hit, 0.45),
    "hurt": (hurt, 0.6),
    "death": (death, 0.75),
    "frag": (frag, 0.6),
    "spawn": (spawn, 0.5),
    "match_end": (match_end, 0.7),
    "empty": (empty, 0.4),
    "switch": (switch, 0.45),
    "scatter": (scatter, 0.9),
    "dubstep_fire": (dubstep_fire, 0.75),
    "ripper": (ripper, 0.5),
    "bounce": (bounce, 0.45),
    "throw": (throw, 0.45),
    "mine_arm": (mine_arm, 0.4),
    "ricochet": (ricochet, 0.45),
    "growl": (growl, 0.7),
    "chomp": (chomp, 0.9),
    "spikes": (spikes, 0.55),
    "sizzle": (sizzle, 0.4),
    "wub": (wub, 0.85),
    "drop": (drop, 0.95),
    "disco": (disco, 0.7),
    "cluck": (cluck, 0.75),
    "airhorn": (airhorn, 0.7),
    "laugh": (laugh, 0.75),
    "whistle": (whistle, 0.6),
    "trombone": (trombone, 0.7),
    "cricket": (cricket, 0.95),
    "grav_fire": (grav_fire, 0.6),
    "float_up": (float_up, 0.55),
    "slam": (slam, 0.9),
    "shrink": (shrink, 0.6),
    "swap": (swap, 0.7),
    "singularity": (singularity, 0.85),
    "freeze": (freeze, 0.6),
    "shatter": (shatter, 0.9),
    "cluck_fire": (cluck_fire, 0.7),
    "swing": (swing, 0.6),
    "slash": (slash, 0.85),
    "squish": (squish, 0.8),
    "teleport": (teleport, 0.5),
    "buzz": (buzz, 0.6),
    "anvil": (anvil, 0.9),
    "whistle_fall": (whistle_fall, 0.5),
    "strike": (strike, 0.9),
    "bowl": (bowl, 0.7),
    "polymorph": (polymorph, 0.65),
    "gate": (gate, 0.75),
    "poof": (poof, 0.6),
    "charge": (charge, 0.6),
    "zap": (zap, 0.85),
    "hiss": (hiss, 0.45),
    "thump": (thump, 0.95),
    "boing": (boing, 0.6),
    "thunder": (thunder, 0.95),
    "powerup": (powerup, 0.7),
    "gulp": (gulp, 0.8),
    "crate": (crate, 0.6),
    "peel_fire": (peel_fire, 0.75),
    "slip": (slip, 0.7),
    "vomit": (vomit, 0.85),
    "groan": (groan, 0.8),
    "scream": (scream, 0.95),
    "probe": (probe, 0.8),
    "rocket": (rocket, 0.75),
    "fireworks": (fireworks, 0.95),
    "pump": (pump, 0.7),
    "pop": (pop, 0.95),
    "saber": (saber, 0.6),
}

if __name__ == "__main__":
    for name, (generator, gain) in SOUNDS.items():
        write(name, generator(), gain)
    print(f"wrote {len(SOUNDS)} sounds to {OUT}")
