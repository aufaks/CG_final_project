"""게임 효과음을 무료 소리에서 골라 CGFP/sound/에 .wav로 넣는다.
스폰지밥 만화 느낌이 나게 물방울·뽁·뾰잉·질척 소리 위주로 고르고, 불판·튀김·계산대는 실제 녹음을 쓴다.

출처 (모두 CC0 또는 퍼블릭 도메인, sound/CREDITS.md에 정리):
  - OpenGameArt CC0: Bubble Sound Effects, bubbles 'pop', Pop sounds, Boings, BOING!, Silly Sound Effects,
    40 CC0 water/splash/slime SFX, 100 CC0 SFX
  - Kenney RPG Audio (CC0): handleCoins
  - Wikimedia Commons 퍼블릭 도메인 녹음: Frying_fries_going_in_and_out_of_oil, Zzrrrp_sizzle, Cash_register

원본(ogg·mp3·flac)은 FMOD로 16비트 wav로 먼저 풀어 한 폴더에 모아 둔다 (파일 이름 = 원본 이름).

실행:
    python tools/make_sounds.py <wav로 풀어 둔 원본 폴더>
"""
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'sound')

# 게임 이름 -> (원본 wav, 끝 초(없으면 전체), 최대 크기)
PICKS = {
    'click': ('pop1', None, 0.55),             # 물방울 뽁
    'pause_on': ('bubbles-single2', None, 0.7),  # 보글 올라오는 물방울
    'pause_off': ('bubble_02', None, 0.6),
    'bell': ('bell_01', None, 0.6),            # 손님 입장 딸랑
    'pickup': ('plup', None, 0.7),
    'drop': ('blung_0', None, 0.7),
    'thud': ('bung_01', None, 0.7),            # 바닥에 떨어지면 뿡
    'tray': ('dishes_01', None, 0.55),
    'cup': ('plop_01', None, 0.6),
    'plop': ('slime_04', None, 0.65),          # 접시에 재료 철퍽
    'squirt': ('slime_07', None, 0.6),         # 소스 찍
    'flip': ('bing_01_0', None, 0.7),          # 뒤집개 뾰잉
    'cooked': ('bell_02', None, 0.6),          # 다 익음 띵!
    'burnt': ('booleh', None, 0.8),            # 우울한 뿌웅
    'ticket': ('paper_01', None, 0.7),
    'wrong': ('blah', None, 0.75),
    'angry': ('uah', None, 0.8),
    'pour': ('bubble_03', None, 0.6),          # 콜라 보글보글
    'unlock': ('boing', 1.4, 0.6),             # 해금 뾰오옹
    'coins': ('handleCoins', None, 0.7),
}


def read(path):
    with wave.open(path) as w:
        ch, rate = w.getnchannels(), w.getframerate()
        a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, ch).mean(1) / 32768.0
    return a, rate


def write(name, a, rate):
    a = np.clip(a, -1, 1)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes((a * 32767).astype(np.int16).tobytes())
    print(name + '.wav', f'{len(a) / rate:.2f}s')


def cut(a, rate, start, end, fade_in=0.01, fade_out=0.05):
    a = a[int(start * rate):int(end * rate)].copy()
    fi, fo = int(fade_in * rate), int(fade_out * rate)
    if fi: a[:fi] *= np.linspace(0, 1, fi)
    if fo: a[-fo:] *= np.linspace(1, 0, fo)
    return a


def to_rms(a, target):
    return a * (target / max(1e-6, np.sqrt(np.mean(a ** 2))))


def to_peak(a, target):
    return a * (target / max(1e-6, np.abs(a).max()))


def seamless_loop(a, rate, cross=0.5):
    """끝 부분을 앞부분에 겹쳐 이어 붙여, 반복할 때 이음매가 들리지 않게 한다"""
    n = int(cross * rate)
    head, body, tail = a[:n], a[n:-n], a[-n:]
    t = np.linspace(0, 1, n)
    return np.concatenate([tail * (1 - t) + head * t, body])


def main():
    recorded = sys.argv[1]
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):  # 같은 이름이면 ogg가 wav보다 먼저 읽히므로 예전 파일을 지운다
        if old.endswith(('.ogg', '.mp3', '.wav')):
            os.remove(os.path.join(OUT, old))
    for name, (source, end, peak) in PICKS.items():
        a, rate = read(os.path.join(recorded, source + '.wav'))
        if end: a = cut(a, rate, 0.0, end, 0.0, 0.3)
        write(name, to_peak(a, peak), rate)

    fry, rate = read(os.path.join(recorded, 'Frying_fries_going_in_and_out_of_oil.wav'))
    # 기름에 잠겨 있는 동안 고르게 지글거리는 부분을 반복음으로
    write('sizzle_loop', np.clip(to_rms(seamless_loop(cut(fry, rate, 13.0, 23.5, 0, 0), rate), 0.07), -0.9, 0.9), rate)
    # 튀김을 기름에 넣을 때 확 끓어오르는 소리
    write('fry_in', to_peak(cut(fry, rate, 2.3, 4.6, 0.005, 0.6), 0.8), rate)

    zz, rate = read(os.path.join(recorded, 'Zzrrrp_sizzle.wav'))
    write('sizzle', to_peak(cut(zz, rate, 0.0, 2.0, 0.003, 0.8), 0.8), rate)  # 패티를 불판에 올릴 때

    reg, rate = read(os.path.join(recorded, 'Cash_register.wav'))
    write('register', to_peak(cut(reg, rate, 0.0, 1.9, 0.002, 0.3), 0.75), rate)


if __name__ == '__main__':
    main()
