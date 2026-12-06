"""물건 집기(pickup) / 내려놓기(drop) 효과음을 직접 합성해 CGFP/sound/에 .wav로 넣는다.
녹음 소리 대신 짧고 깔끔한 물방울 '쏙'(집기)과 말랑한 '톡'(내려놓기)을 만든다.
게임에서 매번 음높이를 조금씩 흔들어 재생하므로 여기서는 한 가지 소리만 만든다.

실행:
    python tools/make_grab_sounds.py
(make_sounds.py도 마지막에 이 스크립트를 불러 같은 파일을 다시 만든다)
"""
import os
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'sound')
RATE = 44100


def _t(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def _sweep(f0, f1, t, tau):
    """f0 -> f1로 지수적으로 미끄러지는 사인파 (tau초 만에 대부분 도달)"""
    freq = f1 + (f0 - f1) * np.exp(-t / tau)
    return np.sin(2 * np.pi * np.cumsum(freq) / RATE)


def _env(t, attack, decay):
    return np.minimum(1.0, t / attack) * np.exp(-t / decay)


def _lowpass(a, cutoff):
    """한 극 저역 통과 (두 번 걸어 부드럽게)"""
    k = np.exp(-2 * np.pi * cutoff / RATE)
    for _ in range(2):
        out = np.empty_like(a)
        y = 0.0
        for i, x in enumerate(a):
            y = (1 - k) * x + k * y
            out[i] = y
        a = out
    return a


def _finish(a, peak, tail=0.02):
    n = int(tail * RATE)
    a = a.copy()
    a[-n:] *= np.linspace(1, 0, n)
    return a * (peak / np.abs(a).max())


def pickup():
    """쏙: 위로 튀어 오르는 짧은 물방울 소리 + 아주 옅은 바람 소리"""
    t = _t(0.16)
    body = _sweep(380, 1150, t, 0.018) * _env(t, 0.002, 0.035)
    sparkle = _sweep(760, 2300, t, 0.018) * _env(t, 0.002, 0.018) * 0.18
    rng = np.random.default_rng(7)
    air = _lowpass(rng.standard_normal(len(t)), 3500) * _env(t, 0.004, 0.02) * 0.35
    return _finish(body + sparkle + air, 0.6)


def _hit(t, strength, seed):
    """조리대에 물건이 닿는 한 번: 나무판 울림(어긋난 몇 개의 감쇠 사인) + 아주 짧은 닿는 잡음"""
    modes = [(190, 0.045, 1.0), (430, 0.03, 0.55), (810, 0.018, 0.35), (1370, 0.010, 0.22), (2100, 0.006, 0.12)]
    a = sum(np.sin(2 * np.pi * f * t + i) * _env(t, 0.0008, d) * g for i, (f, d, g) in enumerate(modes))
    rng = np.random.default_rng(seed)
    a += _lowpass(rng.standard_normal(len(t)), 4000) * _env(t, 0.0004, 0.004) * 0.9
    return a * strength


def drop():
    """탁·톡: 조리대에 살짝 내려놓는 나무 두드림, 뒤에 아주 작게 한 번 더 닿는다"""
    t = _t(0.16)
    a = _hit(t, 1.0, 11)
    delay = int(0.028 * RATE)
    a[delay:] += _hit(t[:-delay], 0.25, 12)
    return _finish(a, 0.6)


def spatula_lift():
    """슥-치익: 뒤집개가 불판을 긁고 들어 올리는 쇳소리 + 패티에서 짧게 남는 지글 소리"""
    t = _t(0.45)
    rng = np.random.default_rng(21)
    noise = rng.standard_normal(len(t))
    # 긁는 소리: 1.2~5 kHz 띠 잡음, 0.09초 동안 밀었다가 끝에서 들어 올린다
    band = _lowpass(noise, 5000) - _lowpass(noise, 1200)
    scrape_env = np.clip(t / 0.01, 0, 1) * np.clip((0.09 - t) / 0.03, 0, 1)
    scrape = band * scrape_env * (1 + 0.5 * np.sin(2 * np.pi * 55 * t)) * 0.9
    # 들어 올릴 때 얇은 쇠판이 짧게 울린다
    lift = np.clip(t - 0.075, 0, None)
    ring = sum(np.sin(2 * np.pi * f * lift) * g for f, g in [(1870, 1.0), (2960, 0.6), (4410, 0.35)])
    ring *= (t >= 0.075) * np.exp(-lift / 0.05) * 0.3
    # 패티에서 남는 지글 소리: sizzle.wav 뒷부분을 짧게 잘라 작게 깐다
    sizzle_path = os.path.join(OUT, 'sizzle.wav')
    tail = np.zeros_like(t)
    if os.path.exists(sizzle_path):
        with wave.open(sizzle_path) as w:
            s = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, w.getnchannels()).mean(1) / 32768.0
            rate = w.getframerate()
        s = s[int(0.6 * rate):]
        s = np.interp(np.arange(len(t)) * rate / RATE, np.arange(len(s)), s)
        tail = s / max(1e-6, np.abs(s).max()) * np.clip(t / 0.04, 0, 1) * np.exp(-t / 0.15) * 0.35
    return _finish(scrape + ring + tail, 0.65, tail=0.08)


def patty_place():
    """퍽: 말랑한 고기가 닿는 둔한 저음 + 짧고 축축한 철썩"""
    t = _t(0.2)
    thump = _sweep(170, 85, t, 0.025) * _env(t, 0.002, 0.04)
    rng = np.random.default_rng(31)
    noise = rng.standard_normal(len(t))
    slap = (_lowpass(noise, 2600) - _lowpass(noise, 350)) * _env(t, 0.0015, 0.022) * 1.6
    # 축축한 느낌: 짧게 떨리는 작은 꼬리
    wet = (_lowpass(noise, 1500) - _lowpass(noise, 600)) * np.exp(-np.clip(t - 0.02, 0, None) / 0.03) * (t > 0.02) * 0.35
    return _finish(thump + slap + wet, 0.65, tail=0.04)


def burnt():
    """탔다: 타닥타닥 튀는 소리 + 치익 연기 + 아래로 처지는 낮은 '부우웅'"""
    t = _t(0.9)
    rng = np.random.default_rng(41)
    # 타닥: 드문드문 튀는 짧은 딸깍 (처음에 몰리고 점점 줄어든다)
    clicks = np.zeros_like(t)
    for _ in range(38):
        at = int(min(0.6, rng.exponential(0.16)) * RATE)
        n = int(0.004 * RATE)
        clicks[at:at + n] += rng.standard_normal(n) * np.exp(-np.arange(n) / (0.0012 * RATE)) * rng.uniform(0.4, 1.0)
    noise = rng.standard_normal(len(t))
    crackle = (clicks - _lowpass(clicks, 900)) * 1.2
    # 치익: 확 피어오르는 연기 소리
    hiss = (noise - _lowpass(noise, 2500)) * _env(t, 0.01, 0.18) * 0.22
    # 부우웅: 실망스럽게 처지는 낮은 버즈 (톱니파를 걸러 둥글게)
    freq = 210 * np.exp(-t / 0.9) + 25
    phase = np.cumsum(freq) / RATE
    saw = 2 * (phase % 1.0) - 1
    buzz = _lowpass(saw, 900) * np.clip(t / 0.05, 0, 1) * np.clip((0.85 - t) / 0.3, 0, 1) * 0.55
    return _finish(crackle + hiss + buzz, 0.75, tail=0.06)


def basket_hang():
    """철컥: 쇠 뜰채 손잡이가 튀김기 걸이에 걸리는 소리 (철망이 짧게 찰랑이고, 한 번 더 자리 잡는다)"""
    t = _t(0.38)
    rng = np.random.default_rng(51)

    def clank(t, strength):
        modes = [(1240, 0.09, 1.0), (1985, 0.06, 0.7), (2870, 0.045, 0.5), (3720, 0.03, 0.35), (5130, 0.02, 0.25)]
        a = sum(np.sin(2 * np.pi * f * t + i * 1.7) * _env(t, 0.0005, d) * g for i, (f, d, g) in enumerate(modes))
        n = rng.standard_normal(len(t))
        a += (n - _lowpass(n, 2500)) * _env(t, 0.0003, 0.006) * 1.4  # 쇠끼리 닿는 딸깍
        thunk = np.sin(2 * np.pi * 240 * t) * _env(t, 0.001, 0.02) * 0.5  # 튀김기 몸통이 받는 둔한 소리
        return (a + thunk) * strength

    a = clank(t, 1.0)
    d = int(0.055 * RATE)
    a[d:] += clank(t[:-d], 0.45)
    # 철망이 가늘게 찰랑이는 꼬리
    n = rng.standard_normal(len(t))
    a += (n - _lowpass(n, 5000)) * np.exp(-t / 0.07) * 0.12
    return _finish(a, 0.6, tail=0.06)


def trash():
    """바스락-풉: 쓰레기가 비닐봉지에 떨어지며 구겨지는 소리"""
    t = _t(0.55)
    rng = np.random.default_rng(61)
    n = rng.standard_normal(len(t))
    hiss = n - _lowpass(n, 1800)
    # 구겨지는 소리: 크기가 들쭉날쭉한 짧은 바스락 조각을 촘촘히 겹친다 (처음에 몰리고 점점 성기게)
    crinkle = np.zeros_like(t)
    for _ in range(70):
        at = int(min(0.42, rng.exponential(0.12)) * RATE)
        length = int(rng.uniform(0.004, 0.025) * RATE)
        seg = np.hanning(length) * rng.uniform(0.3, 1.0)
        crinkle[at:at + length] += seg[:len(crinkle) - at]
    rustle = hiss * np.minimum(crinkle, 1.2) * 0.9
    # 봉지 바닥에 닿는 둔한 '풉'
    thump = _sweep(150, 80, t, 0.03) * _env(t, 0.003, 0.05) * 0.6
    noise_thump = (_lowpass(n, 700)) * _env(t, 0.002, 0.03) * 1.2
    return _finish(rustle + thump + noise_thump, 0.65, tail=0.08)


def write(name, a):
    a = np.clip(a, -1, 1)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((a * 32767).astype(np.int16).tobytes())
    print(name + '.wav', f'{len(a) / RATE:.2f}s')


def main():
    os.makedirs(OUT, exist_ok=True)
    write('pickup', pickup())
    write('drop', drop())
    write('spatula_lift', spatula_lift())  # sizzle.wav가 먼저 있어야 지글 소리가 깔린다
    write('patty_place', patty_place())
    write('burnt', burnt())
    write('basket_hang', basket_hang())
    write('trash', trash())


if __name__ == '__main__':
    main()
