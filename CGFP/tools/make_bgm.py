"""집게리아 장면별 오리지널 반복 배경음악을 표준 라이브러리로 만든다."""
from array import array
from functools import lru_cache
from math import exp, pi, sin
from pathlib import Path
import random
import wave

RATE = 22050
OUTPUT = Path(__file__).resolve().parents[1] / "CGFP" / "sound"

# 각 숫자는 C장조 음계의 음이며 -1은 쉼표다. 기존 곡을 사용하지 않은 멜로디다.
SCALE = (60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79, 81)
CHORDS = ((60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62),
          (53, 57, 60), (60, 64, 67), (62, 65, 69), (55, 59, 62))

TITLE = (
    (4, 7, 6, -1, 4, 2, 4, -1), (5, 7, 9, -1, 7, 5, 4, -1),
    (3, 5, 7, -1, 6, 5, 3, -1), (4, 6, 7, 9, 7, 6, 4, -1),
    (5, 7, 5, 3, 2, 3, 5, -1), (4, 7, 9, -1, 7, 4, 2, -1),
    (3, 5, 8, -1, 7, 5, 3, -1), (4, 6, 7, 4, 2, 1, 0, -1),
)
KITCHEN = (
    (4, -1, 7, 6, -1, 4, 2, 4), (5, -1, 7, 9, -1, 7, 5, 4),
    (3, -1, 5, 7, -1, 5, 3, 2), (4, 6, -1, 7, 9, -1, 7, 6),
    (3, 5, -1, 7, 5, -1, 3, 2), (4, -1, 7, 9, -1, 7, 4, 2),
    (3, 5, -1, 8, 7, -1, 5, 3), (4, 6, 7, -1, 4, 2, 1, -1),
)
INTRO = (
    (4, -1, -1, 2, -1, -1, 4, -1), (5, -1, -1, 7, -1, -1, 4, -1),
    (3, -1, -1, 5, -1, -1, 3, -1), (2, -1, -1, 1, -1, -1, 2, -1),
    (3, -1, -1, 5, -1, -1, 7, -1), (4, -1, -1, 2, -1, -1, 4, -1),
    (3, -1, -1, 1, -1, -1, 2, -1), (4, -1, -1, 2, -1, -1, 0, -1),
)


@lru_cache(maxsize=None)
def tone(note, samples, voice):
    """가벼운 말렛, 뜯는 현, 베이스 음색을 합성한다."""
    frequency = 440.0 * 2.0 ** ((note - 69) / 12.0)
    result = array('f')
    for i in range(samples):
        t = i / RATE
        attack = min(1.0, t / 0.012)
        release = min(1.0, (samples - i) / (RATE * 0.035))
        if voice == 'mallet':
            envelope = exp(-4.1 * t)
            sample = sin(2*pi*frequency*t) + 0.28*sin(2*pi*frequency*2.01*t)*exp(-3*t)
        elif voice == 'pluck':
            envelope = exp(-5.2 * t)
            sample = sin(2*pi*frequency*t) + 0.30*sin(2*pi*frequency*2*t) + 0.12*sin(2*pi*frequency*3*t)
        else:
            envelope = exp(-2.5 * t)
            sample = sin(2*pi*frequency*t) + 0.18*sin(2*pi*frequency*2*t)
        result.append(sample * envelope * attack * release)
    return result


def add(buffer, data, start, volume):
    """반복 경계 너머로 남는 소리도 처음에 이어 붙인다."""
    size = len(buffer)
    for i, sample in enumerate(data):
        buffer[(start + i) % size] += sample * volume


def make_track(name, bpm, melody, mood):
    beat = 60.0 / bpm
    bars = 16
    frames = round(RATE * beat * 4 * bars)
    audio = array('f', [0.0]) * frames
    randomizer = random.Random(144 + bpm)
    for bar in range(bars):
        chord = CHORDS[bar % len(CHORDS)]
        start = bar * 4 * beat
        for eighth, degree in enumerate(melody[bar % len(melody)]):
            if degree < 0:
                continue
            note = SCALE[degree] + (12 if mood == 'title' else 0)
            duration = 0.42 if mood == 'intro' else 0.32
            add(audio, tone(note, round(RATE * duration), 'mallet'),
                round((start + eighth * beat / 2) * RATE), 0.12 if mood == 'intro' else 0.19)
        for beat_index in range(4):
            bass = chord[0] - 24 + (7 if beat_index in (1, 3) else 0)
            add(audio, tone(bass, round(RATE * beat * 0.78), 'bass'),
                round((start + beat_index * beat) * RATE), 0.14 if mood == 'intro' else 0.21)
            if beat_index in (1, 3):
                for chord_note in chord:
                    add(audio, tone(chord_note, round(RATE * 0.28), 'pluck'),
                        round((start + beat_index * beat) * RATE), 0.040 if mood == 'intro' else 0.075)
        if mood != 'intro':
            # 가볍게 흔드는 셰이커로 리듬만 더한다.
            for eighth in range(8):
                noise = array('f')
                count = round(RATE * 0.035)
                for i in range(count):
                    noise.append((randomizer.random() * 2 - 1) * min(1.0, i / (RATE * 0.004)) * (1 - i / count) ** 3)
                add(audio, noise, round((start + eighth * beat / 2) * RATE), 0.025 if eighth % 2 else 0.015)
    peak = max(abs(sample) for sample in audio) or 1.0
    gain = 0.65 / peak
    pcm = array('h', (round(max(-1.0, min(1.0, sample * gain)) * 32767) for sample in audio))
    path = OUTPUT / (name + '.wav')
    with wave.open(str(path), 'wb') as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(pcm.tobytes())
    print(f'{path.name}: {frames / RATE:.1f}초, 최대 진폭 {peak * gain:.2f}')


if __name__ == '__main__':
    OUTPUT.mkdir(parents=True, exist_ok=True)
    make_track('bgm_title', 112, TITLE, 'title')
    make_track('bgm_intro', 88, INTRO, 'intro')
    make_track('bgm_kitchen', 124, KITCHEN, 'kitchen')
