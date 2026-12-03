"""게임 배경음악과 효과음을 합성해 CGFP/sound/*.wav로 저장한다.

외부 음원 없이 numpy로 직접 만든다 (저작권 걱정 없음, 다시 실행하면 같은 파일이 나온다).
- 배경음악: 우쿨렐레(카플러스-스트롱 현 합성) 반주 + 마림바/스틸기타 멜로디 + 베이스 + 셰이커.
  끝에 남는 잔향을 앞으로 접어 넣어 반복 재생 이음새가 매끄럽다.
- 효과음: 사인파·노이즈·종소리(비정수배 배음)를 조합한 짧은 소리.

실행 (CGFP 폴더에서):
    python tools/make_sounds.py
소리를 바꾸고 싶으면 이 파일을 고쳐 다시 실행하거나, 같은 이름의 wav(16비트 PCM)로 바꿔 넣으면 된다.
"""
import os
import wave

import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "CGFP", "sound")
rng = np.random.default_rng(7)


# ---------------------------------------------------------------- 공용
def midi_hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def t_axis(sec):
    return np.arange(int(sec * SR)) / SR


def env_ad(n, attack, decay_tau):
    """attack 초 동안 올라가고 decay_tau 시정수로 줄어드는 포락선."""
    t = np.arange(n) / SR
    a = np.clip(t / max(attack, 1e-4), 0, 1)
    return a * np.exp(-np.maximum(t - attack, 0) / decay_tau)


def fade_tail(x, sec=0.01):
    n = min(len(x), int(sec * SR))
    if n:
        x[-n:] *= np.linspace(1, 0, n)
    return x


def lowpass(x, cutoff):
    """1차 저역 통과 (cutoff는 상수 또는 샘플별 배열)."""
    cutoff = np.broadcast_to(np.asarray(cutoff, dtype=float), x.shape)
    a = 1 - np.exp(-2 * np.pi * cutoff / SR)
    y = np.empty_like(x)
    acc = 0.0
    for i in range(len(x)):
        acc += a[i] * (x[i] - acc)
        y[i] = acc
    return y


def bandpass_fft(x, lo, hi):
    spec = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    spec[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(spec, len(x))


def noise(sec):
    return rng.uniform(-1, 1, int(sec * SR))


def sweep(f0, f1, sec, curve="exp"):
    n = int(sec * SR)
    if curve == "exp":
        f = f0 * (f1 / f0) ** np.linspace(0, 1, n)
    else:
        f = np.linspace(f0, f1, n)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def bell(freq, sec, partials=((1, 1, 1.0), (2.76, 0.45, 0.5), (5.4, 0.25, 0.3), (8.93, 0.12, 0.2)), tau=0.5):
    """종소리: (배수, 크기, 감쇠 비율) 목록으로 비정수배 배음을 겹친다."""
    t = t_axis(sec)
    out = np.zeros_like(t)
    for mul, amp, k in partials:
        out += amp * np.sin(2 * np.pi * freq * mul * t) * np.exp(-t / (tau * k))
    out *= np.clip(t / 0.002, 0, 1)
    return out


def place(buf, x, start_sec, gain=1.0):
    s = int(start_sec * SR)
    e = min(len(buf), s + len(x))
    if e > s:
        buf[s:e] += x[: e - s] * gain


def normalize(x, peak=0.9):
    m = np.max(np.abs(x))
    return x * (peak / m) if m > 0 else x


def write_wav(name, x, stereo=False):
    os.makedirs(OUT, exist_ok=True)
    if not name.startswith("bgm") and "loop" not in name:
        x = fade_tail(np.array(x, dtype=float), 0.015)  # 끝이 뚝 끊겨 틱 소리가 나지 않게
    data = np.clip(x, -1, 1)
    if stereo and data.ndim == 1:
        data = np.stack([data, data], axis=1)
    pcm = (data * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(2 if pcm.ndim == 2 else 1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    print(f"{name}.wav  {len(pcm) / SR:.2f}s")


# ---------------------------------------------------------------- 악기
def pluck(freq, sec, bright=0.5, decay=0.996):
    """카플러스-스트롱 현 (우쿨렐레·베이스)."""
    n = int(sec * SR)
    period = max(2, int(round(SR / freq)))
    buf = rng.uniform(-1, 1, period)
    buf = lowpass(buf, 2000 + 8000 * bright)  # 너무 까칠하지 않게
    out = np.empty(n)
    idx = 0
    for i in range(n):
        out[i] = buf[idx]
        nxt = (idx + 1) % period
        buf[idx] = decay * 0.5 * (buf[idx] + buf[nxt])
        idx = nxt
    out *= np.clip(np.arange(n) / (0.002 * SR), 0, 1)
    return fade_tail(out, 0.02)


def marimba(freq, sec):
    t = t_axis(sec)
    out = np.sin(2 * np.pi * freq * t) * np.exp(-t / 0.45)
    out += 0.35 * np.sin(2 * np.pi * freq * 4 * t) * np.exp(-t / 0.07)
    out += 0.15 * np.sin(2 * np.pi * freq * 10 * t) * np.exp(-t / 0.02)
    out *= np.clip(t / 0.003, 0, 1)
    return fade_tail(out, 0.03)


def steel(freq, sec, prev_freq=None):
    """스틸기타 느낌: 앞 음에서 미끄러져 들어오고 비브라토가 걸린다."""
    t = t_axis(sec)
    f = np.full_like(t, freq)
    if prev_freq:
        slide = np.exp(-t / 0.05)
        f = freq * (prev_freq / freq) ** slide
    f = f * (1 + 0.006 * np.sin(2 * np.pi * 5.5 * t) * np.clip((t - 0.15) / 0.3, 0, 1))
    ph = 2 * np.pi * np.cumsum(f) / SR
    tone = np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sin(3 * ph) + 0.05 * np.sin(4 * ph)
    env = np.clip(t / 0.01, 0, 1) * np.exp(-t / 1.6)
    return fade_tail(tone * env, 0.05)


def shaker(sec=0.07):
    x = bandpass_fft(noise(sec), 5000, 12000)
    return x * env_ad(len(x), 0.008, 0.02)


def kick():
    t = t_axis(0.25)
    f = 50 + 80 * np.exp(-t / 0.03)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.08)


def woodblock(freq=900):
    t = t_axis(0.12)
    return (np.sin(2 * np.pi * freq * t) + 0.4 * np.sin(2 * np.pi * freq * 2.3 * t)) * np.exp(-t / 0.025)


def reverb(x, sec=1.2, wet=0.18):
    n = int(sec * SR)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / SR / (sec / 5))
    ir = lowpass(ir, 4000)
    ir /= np.sqrt(np.sum(ir ** 2))
    size = 1 << int(np.ceil(np.log2(len(x) + n)))
    y = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[: len(x) + n]
    out = np.zeros(len(x) + n)
    out[: len(x)] += x * (1 - wet)
    out += y * wet
    return out


# ---------------------------------------------------------------- 화음
NOTE = {"C": 0, "C#": 1, "Db": 1, "D": 2, "Eb": 3, "E": 4, "F": 5, "F#": 6, "Gb": 6,
        "G": 7, "Ab": 8, "A": 9, "Bb": 10, "B": 11}
QUALITY = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10), "6": (0, 4, 7, 9)}


def chord_notes(name):
    root = name[:2] if len(name) > 1 and name[1] in "#b" else name[:1]
    tones = QUALITY[name[len(root):]]
    pcs = [(NOTE[root] + i) % 12 for i in tones]
    # 우쿨렐레 음역(G4~A5 근처)에 들어오게 펼친다
    voiced = sorted(60 + ((pc - 7) % 12) + 7 for pc in pcs)
    return NOTE[root], voiced


def render_song(bpm, chords, melody, lead, swing=0.0, strum="offbeat", bar_beats=4, lead_gain=0.55,
                perc=True, pan_seed=0):
    """chords: 마디별 화음 이름 목록 (마디를 반으로 나누려면 'G7|C' 꼴).
    melody: (마디, 박, 길이(박), midi) 목록. 반복 재생을 위해 끝 잔향을 앞으로 접는다."""
    beat = 60.0 / bpm
    bars = len(chords)
    length = bars * bar_beats * beat
    tail = 2.5
    left = np.zeros(int((length + tail) * SR))
    right = np.zeros_like(left)

    def at(bar, b):  # 8분음 스윙
        frac = b % 1
        if swing and abs(frac - 0.5) < 1e-6:
            b = b - 0.5 + 0.5 + swing
        return (bar * bar_beats + b) * beat

    def add(x, start, gain, pan):
        place(left, x, start, gain * (1 - pan) ** 0.5)
        place(right, x, start, gain * (1 + pan) ** 0.5)

    for bar, name in enumerate(chords):
        parts = name.split("|")
        for half, part in enumerate(parts):
            span = bar_beats / len(parts)
            root, voiced = chord_notes(part)
            b0 = half * span
            # 베이스: 근음과 5도를 번갈아
            bass_root = 36 + root if root < 8 else 24 + root
            for k in range(int(span // 2) or 1):
                note = bass_root if k % 2 == 0 else bass_root + 7
                add(pluck(midi_hz(note), beat * 1.9, bright=0.1, decay=0.998), at(bar, b0 + k * 2), 0.55, 0.0)
            # 우쿨렐레 스트럼
            hits = [b0 + 1, b0 + 3] if strum == "offbeat" else [b0, b0 + 1.5, b0 + 2.5, b0 + 3]
            if span < bar_beats:
                hits = [b0 + 1] if strum == "offbeat" else [b0, b0 + 1]
            for h in hits:
                for i, m in enumerate(voiced):
                    add(pluck(midi_hz(m), beat * 1.2, bright=0.55), at(bar, h) + i * 0.012, 0.16, -0.35)
        if perc:
            for k in range(bar_beats * 2):
                add(shaker(), at(bar, k * 0.5), 0.12 if k % 2 else 0.06, 0.4)
            add(kick(), at(bar, 0), 0.35, 0.0)
            add(kick(), at(bar, 2), 0.25, 0.0)
            add(woodblock(), at(bar, 3.5), 0.07, 0.5)

    prev = None
    for bar, b, dur, m in melody:
        f = midi_hz(m)
        if lead == "steel":
            x = steel(f, dur * beat + 0.6, prev if prev and abs(np.log2(prev / f)) < 0.6 else None)
            x[int(dur * beat * SR):] *= np.exp(-np.arange(len(x) - int(dur * beat * SR)) / SR / 0.12)
        else:
            x = marimba(f, dur * beat + 0.5)
        add(x, at(bar, b), lead_gain, 0.15)
        prev = f

    out = []
    for ch in (left, right):
        y = reverb(ch, 1.4, 0.2)
        n = int(length * SR)
        looped = y[:n].copy()
        rest = y[n:]
        looped[: len(rest)] += rest  # 반복 재생 때 이어지도록 꼬리를 앞으로 접는다
        out.append(looped)
    return np.stack(out, axis=1)


def parse_melody(text):
    """'마디: 박 길이 음, ...' 줄 목록 → (마디, 박, 길이, midi)."""
    names = {"C": 0, "C#": 1, "D": 2, "Eb": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "Ab": 8, "A": 9, "Bb": 10, "B": 11}
    notes = []
    for line in text.strip().splitlines():
        bar, items = line.split(":")
        for item in items.split(","):
            item = item.strip()
            if not item:
                continue
            b, d, n = item.split()
            name, octave = n[:-1], int(n[-1])
            notes.append((int(bar) - 1, float(b), float(d), 12 * (octave + 1) + names[name]))
    return notes


# ---------------------------------------------------------------- 배경음악
def make_kitchen():
    chords = ["C", "C", "A7", "A7", "D7", "D7", "G7", "G7",
              "C", "C", "A7", "A7", "D7", "G7", "C", "G7"]
    melody = parse_melody("""
1: 0 1 E5, 1 1 G5, 2 .5 A5, 2.5 .5 G5, 3 1 E5
2: 0 1.5 C5, 1.5 .5 D5, 2 2 E5
3: 0 1 C#5, 1 1 E5, 2 1 G5, 3 1 A5
4: 0 .5 G5, .5 .5 E5, 1 1 C#5, 2 2 A4
5: 0 1 D5, 1 1 F#5, 2 1 A5, 3 1 C6
6: 0 .5 B5, .5 .5 A5, 1 1 F#5, 2 2 D5
7: 0 1.5 G5, 1.5 .5 F5, 2 1 D5, 3 1 B4
8: 0 2 D5, 3 1 G4
9: 0 1 E5, 1 1 G5, 2 .5 A5, 2.5 .5 G5, 3 1 E5
10: 0 1.5 C6, 1.5 .5 B5, 2 2 G5
11: 0 1 A5, 1 .5 G5, 1.5 .5 E5, 2 1 C#5, 3 1 E5
12: 0 2 G5, 2 1 A5, 3 1 G5
13: 0 1 F#5, 1 1 A5, 2 1.5 D6, 3.5 .5 C6
14: 0 1 B5, 1 .5 A5, 1.5 .5 G5, 2 1 F5, 3 1 D5
15: 0 1 E5, 1 .5 G5, 1.5 2.5 C6
16: 2 .5 G5, 2.5 .5 F5, 3 .5 D5, 3.5 .5 B4
""")
    song = render_song(132, chords, melody, "marimba", swing=0.08, lead_gain=0.5)
    write_wav("bgm_kitchen", normalize(song, 0.6))


def make_title():
    chords = ["F", "Dm", "Bb", "C7", "F", "Dm", "Gm7", "C7",
              "Bb", "F", "Gm7", "C7", "F", "Dm", "Gm7|C7", "F"]
    melody = parse_melody("""
1: 0 1 A4, 1 1 C5, 2 2 F5
2: 0 .5 E5, .5 .5 D5, 1 1 A4, 2 2 D5
3: 0 1.5 D5, 1.5 .5 C5, 2 2 Bb4
4: 0 1 G4, 1 1 Bb4, 2 1 C5, 3 1 E5
5: 0 2.5 F5, 2.5 .5 E5, 3 1 C5
6: 0 1 D5, 1 1 F5, 2 2 A5
7: 0 1 G5, 1 .5 F5, 1.5 .5 D5, 2 2 Bb4
8: 0 3 C5
9: 0 1 D5, 1 1 F5, 2 1.5 Bb5, 3.5 .5 A5
10: 0 1 A5, 1 .5 G5, 1.5 .5 F5, 2 2 C5
11: 0 1 Bb4, 1 1 D5, 2 1 F5, 3 1 E5
12: 0 2 G5, 2 1 E5, 3 1 C5
13: 0 1 A4, 1 1 C5, 2 1.5 F5, 3.5 .5 G5
14: 0 2 A5, 2 1 F5, 3 1 D5
15: 0 1 D5, 1 1 Bb4, 2 1 E5, 3 1 G5
16: 0 3 F5
""")
    song = render_song(88, chords, melody, "steel", swing=0.0, strum="offbeat", lead_gain=0.42, perc=False)
    # 셰이커만 아주 작게
    write_wav("bgm_title", normalize(song, 0.6))


# ---------------------------------------------------------------- 효과음
def make_sfx():
    # 버튼 클릭: 짧고 맑은 톡
    t = t_axis(0.06)
    x = np.sin(2 * np.pi * (1800 - 6000 * t) * t) * np.exp(-t / 0.012)
    write_wav("click", normalize(fade_tail(x), 0.6))

    # 일시정지 열기/닫기: 두 음 내려가기/올라가기
    for name, notes in (("pause_on", (84, 77)), ("pause_off", (77, 84))):
        out = np.zeros(int(0.4 * SR))
        for i, m in enumerate(notes):
            place(out, marimba(midi_hz(m), 0.2), i * 0.08)
        write_wav(name, normalize(out, 0.5))

    # 집기: 올라가는 뽁
    x = sweep(320, 900, 0.09) * env_ad(int(0.09 * SR), 0.003, 0.03)
    write_wav("pickup", normalize(fade_tail(x), 0.55))

    # 내려놓기(Q): 내려가는 휙
    w = bandpass_fft(noise(0.18), 300, 3000) * np.sin(np.linspace(0, np.pi, int(0.18 * SR))) ** 2
    x = 0.6 * w + 0.5 * sweep(700, 250, 0.18) * env_ad(int(0.18 * SR), 0.005, 0.06)
    write_wav("drop", normalize(fade_tail(x), 0.45))

    # 바닥·탁자에 닿음: 낮은 툭
    t = t_axis(0.18)
    body = np.sin(2 * np.pi * np.cumsum(110 + 120 * np.exp(-t / 0.02)) / SR) * np.exp(-t / 0.05)
    click = bandpass_fft(noise(0.18), 800, 4000) * np.exp(-t / 0.006)
    write_wav("thud", normalize(fade_tail(body + 0.35 * click), 0.6))

    # 트레이에 재료 올림: 말랑한 퐁
    t = t_axis(0.14)
    x = sweep(650, 220, 0.14) * np.exp(-t / 0.04) + 0.2 * bandpass_fft(noise(0.14), 1000, 5000) * np.exp(-t / 0.01)
    write_wav("plop", normalize(fade_tail(x), 0.6))

    # 소스 뿌리기: 찍 (막힌 듯 끊기는 노이즈)
    n = int(0.38 * SR)
    t = np.arange(n) / SR
    gate = 0.55 + 0.45 * np.sin(2 * np.pi * 22 * t + 3 * np.sin(2 * np.pi * 5 * t))
    x = lowpass(noise(0.38), 900 + 2500 * np.exp(-t / 0.12)) * gate * env_ad(n, 0.01, 0.15)
    x += 0.25 * sweep(500, 180, 0.38) * env_ad(n, 0.01, 0.08)
    write_wav("squirt", normalize(fade_tail(x, 0.04), 0.6))

    # 지글지글 (반복용): 노이즈 바탕 + 탁탁 튀는 기름
    sec = 4.0
    n = int(sec * SR)
    base = bandpass_fft(noise(sec), 2500, 11000) * (0.5 + 0.2 * np.sin(2 * np.pi * 0.7 * np.arange(n) / SR))
    pops = np.zeros(n)
    for _ in range(int(sec * 35)):
        s = rng.integers(0, n - 2000)
        k = int(rng.uniform(0.002, 0.01) * SR)
        pops[s:s + k] += rng.uniform(0.4, 1.0) * rng.uniform(-1, 1, k) * np.exp(-np.arange(k) / (k / 4))
    pops = bandpass_fft(pops, 1500, 14000)
    x = base * 0.5 + pops
    cross = int(0.3 * SR)  # 앞뒤를 겹쳐 반복 이음새를 없앤다
    ramp = np.linspace(0, 1, cross)
    x[:cross] = x[:cross] * ramp + x[-cross:] * (1 - ramp)
    x = x[: n - cross]
    write_wav("sizzle_loop", normalize(x, 0.35))

    # 패티를 불판에 올림: 확 터지는 치익
    sec = 0.9
    n = int(sec * SR)
    x = bandpass_fft(noise(sec), 1800, 12000) * env_ad(n, 0.01, 0.3)
    write_wav("sizzle", normalize(fade_tail(x, 0.1), 0.5))

    # 다 익음: 주방 타이머 띵띵
    out = np.zeros(int(1.0 * SR))
    place(out, bell(1568, 0.8, tau=0.35), 0.0)
    place(out, bell(1568, 0.8, tau=0.35), 0.16, 0.8)
    write_wav("cooked", normalize(out, 0.5))

    # 탐: 내려가는 뿌우웅 (슬픈 트롬본)
    out = np.zeros(int(1.3 * SR))
    for i, (m, d) in enumerate(((55, 0.28), (54, 0.28), (53, 0.6))):
        t = t_axis(d + 0.05)
        f = midi_hz(m) * (1 + 0.02 * np.sin(2 * np.pi * 6 * t) * (i == 2))
        ph = 2 * np.pi * np.cumsum(f) / SR
        saw = sum(np.sin(k * ph) / k for k in range(1, 9))
        tone = lowpass(saw, 1200) * env_ad(len(t), 0.02, 0.5 if i == 2 else 0.2)
        place(out, fade_tail(tone, 0.04), (0, 0.3, 0.6)[i])
    write_wav("burnt", normalize(out, 0.5))

    # 뒤집개로 패티 뜨기: 쇠가 긁히는 스윽 + 탁
    sec = 0.25
    n = int(sec * SR)
    t = np.arange(n) / SR
    x = bandpass_fft(noise(sec), 2500, 7000) * np.sin(np.pi * np.clip(t / sec, 0, 1)) ** 2
    x += 0.5 * bell(2400, sec, partials=((1, 1, 1), (2.4, 0.5, 0.5)), tau=0.03)
    write_wav("flip", normalize(fade_tail(x), 0.45))

    # 트레이 꺼냄/내려놓음: 플라스틱 달각
    t = t_axis(0.16)
    x = (np.sin(2 * np.pi * 820 * t) + 0.7 * np.sin(2 * np.pi * 1330 * t) + 0.4 * np.sin(2 * np.pi * 2210 * t)) * np.exp(-t / 0.025)
    x += 0.4 * bandpass_fft(noise(0.16), 2000, 8000) * np.exp(-t / 0.005)
    write_wav("tray", normalize(fade_tail(x), 0.5))

    # 컵 꺼냄: 종이컵 톡
    t = t_axis(0.1)
    x = (np.sin(2 * np.pi * 1250 * t) + 0.5 * np.sin(2 * np.pi * 2700 * t)) * np.exp(-t / 0.015)
    write_wav("cup", normalize(fade_tail(x), 0.45))

    # 문 지나감: 휘익 + 문 닫히는 쿵
    sec = 0.55
    n = int(sec * SR)
    t = np.arange(n) / SR
    whoosh = lowpass(noise(sec), 400 + 2500 * np.sin(np.pi * t / sec) ** 2) * np.sin(np.pi * t / sec) ** 2
    out = np.zeros(int(0.8 * SR))
    place(out, whoosh, 0, 0.8)
    tt = t_axis(0.25)
    place(out, np.sin(2 * np.pi * np.cumsum(70 + 60 * np.exp(-tt / 0.02)) / SR) * np.exp(-tt / 0.06), 0.42, 0.9)
    write_wav("door", normalize(fade_tail(out), 0.55))

    # 손님 입장: 가게 문 종 딸랑
    out = np.zeros(int(1.2 * SR))
    for i, f in enumerate((2093, 2637, 2093, 2637)):
        place(out, bell(f, 0.9, tau=0.25), i * 0.07, 0.7 if i % 2 else 1.0)
    write_wav("bell", normalize(out, 0.4))

    # 주문표 도착: 카운터 호출벨 땡
    write_wav("ticket", normalize(bell(1975, 1.4, tau=0.6), 0.5))

    # 음식 받음: 계산대 철컥 + 동전 짤랑
    out = np.zeros(int(1.2 * SR))
    tt = t_axis(0.1)
    place(out, bandpass_fft(noise(0.1), 1000, 6000) * np.exp(-tt / 0.02), 0, 0.6)
    for i in range(6):
        place(out, bell(rng.uniform(3000, 4200), 0.5, tau=0.12), 0.12 + i * 0.035 + rng.uniform(0, 0.02), 0.5)
    place(out, bell(2349, 1.0, tau=0.4), 0.1, 0.9)
    write_wav("register", normalize(out, 0.5))

    # 손님이 화나서 나감: 낮게 투덜대는 흥
    sec = 0.6
    t = t_axis(sec)
    f = 180 * (0.75 ** (t / sec)) * (1 + 0.04 * np.sin(2 * np.pi * 9 * t))
    ph = 2 * np.pi * np.cumsum(f) / SR
    buzz = sum(np.sin(k * ph) / k for k in range(1, 12))
    x = lowpass(buzz, 900) * env_ad(len(t), 0.03, 0.3)
    write_wav("angry", normalize(fade_tail(x, 0.05), 0.5))


if __name__ == "__main__":
    make_sfx()
    make_title()
    make_kitchen()
