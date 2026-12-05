"""버거 재료 텍스처를 그린다 (obj/imported/burger-ingredients/tex_*.png).

재료 모델은 위에서 내려다본 평면 투영으로 UV를 편다 (UV = 모델 XZ 범위를 0~1로).
그래서 그림은 위에서 본 모습이고, 가운데 원이 재료 윗면, 원 가장자리 색이 옆면에 늘어나 보인다.

  - 모두 색까지 그린 그림이고 MTL의 Kd는 1로 둔다
  - 패티는 굽기 상태마다 한 장씩 (핏빛 생고기 / 구운 고기 / 탄 고기). 게임이 상태가 바뀔 때 텍스처를 바꿔 끼운다

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_ingredient_textures.py
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'obj', 'imported', 'burger-ingredients')
S = 512          # 그림 크기
C = S / 2        # 가운데


def radial(fill_at, size=S):
    """중심에서의 거리 비율 r(0~1, 원 가장자리 = 1)과 각도로 색을 정하는 그림"""
    img = Image.new('RGB', (size, size))
    px = img.load()
    for y in range(size):
        for x in range(size):
            dx, dy = (x + 0.5 - C) / C, (y + 0.5 - C) / C
            px[x, y] = fill_at(math.hypot(dx, dy), math.atan2(dy, dx))
    return img


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(round(p + (q - p) * t)) for p, q in zip(a, b))


def speckle(img, count, colors, radius, seed, r_max=0.95):
    """작은 점을 흩뿌린다 (원 안쪽만)"""
    rnd = random.Random(seed)
    d = ImageDraw.Draw(img)
    for _ in range(count):
        r = math.sqrt(rnd.random()) * r_max * C
        a = rnd.random() * math.tau
        x, y = C + r * math.cos(a), C + r * math.sin(a)
        rr = rnd.uniform(*radius)
        d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=rnd.choice(colors))
    return img


def bun(top):
    """빵: 가운데는 밝은 황금색, 가장자리로 갈수록 진한 갈색. 위 빵에는 참깨"""
    light, mid, dark = (250, 196, 104), (226, 142, 50), (168, 92, 30)

    def color(r, a):
        if r < 0.55:
            return mix(light, mid, r / 0.55)
        return mix(mid, dark, (r - 0.55) / 0.45)

    img = radial(color)
    if not top:
        # 아래 빵 윗면(자른 면)은 크림색 속살이 보인다
        crumb = radial(lambda r, a: mix((252, 232, 180), (240, 206, 140), r / 0.85))
        mask = Image.new('L', (S, S), 0)
        ImageDraw.Draw(mask).ellipse([C - 0.82 * C, C - 0.82 * C, C + 0.82 * C, C + 0.82 * C], fill=255)
        img.paste(crumb, (0, 0), mask.filter(ImageFilter.GaussianBlur(6)))
        speckle(img, 260, [(232, 196, 130), (245, 220, 160)], (1.5, 3.0), 3, 0.78)
        return img
    # 참깨: 가운데 쪽에 흩어진 길쭉한 씨앗
    rnd = random.Random(7)
    seeds = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for _ in range(42):
        r = math.sqrt(rnd.random()) * 0.62 * C
        a = rnd.random() * math.tau
        x, y = C + r * math.cos(a), C + r * math.sin(a)
        seed = Image.new('RGBA', (40, 40), (0, 0, 0, 0))
        sd = ImageDraw.Draw(seed)
        sd.ellipse([12, 15, 29, 26], fill=(150, 90, 30, 90))         # 그림자
        sd.ellipse([11, 13, 28, 23], fill=(255, 246, 214, 255))      # 씨앗
        sd.ellipse([15, 14, 21, 17], fill=(255, 255, 255, 200))      # 반짝임
        seed = seed.rotate(rnd.uniform(0, 360), resample=Image.BICUBIC)
        seeds.alpha_composite(seed, (int(x - 20), int(y - 20)))
    img = img.convert('RGBA')
    img.alpha_composite(seeds)
    return img.convert('RGB')


def lumps(img, base_dark, base_light, count, seed, size=(10, 20), strength=(70, 70)):
    """다진 고기 덩어리: 작은 알갱이마다 왼쪽 위는 밝게, 오른쪽 아래는 어둡게 칠해 오돌토돌한 입체감을 낸다"""
    rnd = random.Random(seed)
    light = Image.new('L', (S, S), 0)
    dark = Image.new('L', (S, S), 0)
    ld, dd = ImageDraw.Draw(light), ImageDraw.Draw(dark)
    for _ in range(count):
        x, y, rr = rnd.uniform(0, S), rnd.uniform(0, S), rnd.uniform(*size)
        o = rr * 0.35
        dd.ellipse([x - rr + o, y - rr + o, x + rr + o, y + rr + o], fill=strength[0])
        ld.ellipse([x - rr * 0.8 - o, y - rr * 0.8 - o, x + rr * 0.5 - o, y + rr * 0.5 - o], fill=strength[1])
    img.paste(base_dark, (0, 0), dark.filter(ImageFilter.GaussianBlur(5)))
    img.paste(base_light, (0, 0), light.filter(ImageFilter.GaussianBlur(5)))


def patty_raw():
    """핏빛 생고기: 선홍색 다진 고기 결, 드문드문 연분홍 지방 알갱이"""
    img = radial(lambda r, a: mix((200, 52, 62), (160, 34, 44), (r - 0.6) / 0.4))
    lumps(img, (120, 18, 30), (236, 108, 116), 380, 11)
    speckle(img, 70, [(244, 172, 176), (236, 156, 162)], (3.0, 6.0), 12)  # 지방 알갱이
    return img.filter(ImageFilter.GaussianBlur(0.8))


def patty_cooked():
    """구운 고기: 갈색 알갱이 질감, 가장자리는 더 진한 겉면, 진한 그릴 자국"""
    img = radial(lambda r, a: mix((128, 70, 36), (84, 42, 20), (r - 0.55) / 0.45))
    lumps(img, (62, 30, 13), (172, 108, 60), 380, 21)
    marks = Image.new('L', (S, S), 0)
    d = ImageDraw.Draw(marks)
    for i in range(-2, 3):  # 그릴 자국: 굵고 끝이 둥근 대각선, 흐리게 번진다
        off = i * 0.34 * C
        d.line([(C + off - 0.62 * C, C - off - 0.62 * C), (C + off + 0.62 * C, C - off + 0.62 * C)], fill=210, width=20)
    img.paste((40, 18, 8), (0, 0), marks.filter(ImageFilter.GaussianBlur(4)))
    return img.filter(ImageFilter.GaussianBlur(0.8))


def patty_burnt():
    """탄 고기: 거의 검은 숯 알갱이, 갈라진 틈, 잿빛 얼룩"""
    img = radial(lambda r, a: mix((42, 32, 26), (20, 16, 14), (r - 0.5) / 0.5))
    lumps(img, (8, 7, 6), (72, 62, 56), 380, 31)
    rnd = random.Random(33)
    d = ImageDraw.Draw(img)
    for _ in range(14):  # 갈라진 틈: 꺾인 선
        x, y = C + rnd.uniform(-0.7, 0.7) * C, C + rnd.uniform(-0.7, 0.7) * C
        a = rnd.uniform(0, math.tau)
        pts = [(x, y)]
        for _ in range(4):
            a += rnd.uniform(-0.8, 0.8)
            x, y = x + math.cos(a) * 22, y + math.sin(a) * 22
            pts.append((x, y))
        d.line(pts, fill=(4, 3, 3), width=3)
    return img.filter(ImageFilter.GaussianBlur(0.8))


def cheese():
    """치즈: 노란 판에 살짝 진한 가장자리와 잔잔한 얼룩"""
    img = radial(lambda r, a: mix((255, 212, 64), (240, 168, 24), (r - 0.6) / 0.4))
    speckle(img, 40, [(255, 222, 96), (250, 196, 50)], (10, 26), 5)
    return img.filter(ImageFilter.GaussianBlur(4))


def lettuce():
    """양상추: 밝은 연두 가운데에서 진한 초록 가장자리로, 가운데에서 뻗는 잎맥"""
    def color(r, a):
        wave = 0.06 * math.sin(a * 9)
        return mix((206, 244, 130), (64, 168, 40), (r + wave - 0.15) / 0.8)

    img = radial(color)
    d = ImageDraw.Draw(img)
    for i in range(9):
        a = i * math.tau / 9 + 0.2
        pts = []
        for k in range(16):
            t = k / 15
            bend = 0.08 * math.sin(t * 3 + i)
            pts.append((C + math.cos(a + bend) * t * 0.95 * C, C + math.sin(a + bend) * t * 0.95 * C))
        d.line(pts, fill=(228, 252, 176), width=7)
        for k in range(1, 4):  # 곁가지 잎맥
            t = k / 4.5
            bx, by = C + math.cos(a) * t * C, C + math.sin(a) * t * C
            for s in (-1, 1):
                d.line([(bx, by), (bx + math.cos(a + s * 0.7) * 0.18 * C, by + math.sin(a + s * 0.7) * 0.18 * C)],
                       fill=(196, 238, 138), width=4)
    return img.filter(ImageFilter.GaussianBlur(1.2))


def tomato():
    """토마토 슬라이스: 빨간 껍질 테두리, 안쪽 과육, 씨방 칸과 노란 씨"""
    img = radial(lambda r, a: (214, 40, 30) if r > 0.86 else mix((236, 70, 52), (226, 58, 44), r))
    d = ImageDraw.Draw(img)
    rnd = random.Random(21)
    chambers = 5
    for i in range(chambers):  # 씨방: 젤리 같은 주황빛 칸
        a = i * math.tau / chambers + 0.3
        cx, cy = C + math.cos(a) * 0.5 * C, C + math.sin(a) * 0.5 * C
        d.ellipse([cx - 0.24 * C, cy - 0.17 * C, cx + 0.24 * C, cy + 0.17 * C], fill=(250, 120, 76))
        for _ in range(7):
            sx, sy = cx + rnd.uniform(-0.15, 0.15) * C, cy + rnd.uniform(-0.09, 0.09) * C
            d.ellipse([sx - 6, sy - 4, sx + 6, sy + 4], fill=(252, 214, 120))
    d.ellipse([C - 0.14 * C, C - 0.14 * C, C + 0.14 * C, C + 0.14 * C], fill=(246, 150, 120))  # 가운데 심
    return img.filter(ImageFilter.GaussianBlur(2))


def onion():
    """양파 링: 보라 껍질과 하얀 속 링이 번갈아 (모델은 안쪽 반지름 0.66인 고리)"""
    def color(r, a):
        if r > 0.93:
            return (128, 50, 128)
        band = (r - 0.6) / 0.33
        stripe = math.sin(band * math.pi * 3) > 0.55
        return (196, 110, 196) if stripe else mix((246, 226, 246), (222, 180, 226), band)

    return radial(color).filter(ImageFilter.GaussianBlur(2))


def pickle():
    """피클 슬라이스: 식초에 절인 누런 올리브색, 주름진 가장자리(크링클 컷), 가운데 흐릿한 씨"""
    def color(r, a):
        edge = 0.84 + 0.05 * math.sin(a * 16)  # 물결 모양 가장자리
        if r > edge:
            return (70, 82, 22)
        ridge = 0.5 + 0.5 * math.sin(a * 16)  # 가장자리에서 안쪽으로 뻗는 주름
        base = mix((176, 170, 66), (132, 132, 40), r)
        return mix(base, (100, 104, 26), ridge * max(0.0, (r - 0.45) / 0.35))

    img = radial(color)
    d = ImageDraw.Draw(img)
    for i in range(7):  # 가운데 씨: 흐릿한 연노랑
        a = i * math.tau / 7
        x, y = C + math.cos(a) * 0.3 * C, C + math.sin(a) * 0.3 * C
        d.ellipse([x - 13, y - 8, x + 13, y + 8], fill=(204, 196, 110))
    return img.filter(ImageFilter.GaussianBlur(2.5))


def main():
    outputs = {
        'tex_top_bun.png': bun(True),
        'tex_bottom_bun.png': bun(False),
        'tex_patty_raw.png': patty_raw(),
        'tex_patty_cooked.png': patty_cooked(),
        'tex_patty_burnt.png': patty_burnt(),
        'tex_cheese.png': cheese(),
        'tex_lettuce.png': lettuce(),
        'tex_tomato.png': tomato(),
        'tex_onion.png': onion(),
        'tex_pickle.png': pickle(),
    }
    for name, img in outputs.items():
        img.save(os.path.join(OUT, name))
        print(name, img.size)


if __name__ == '__main__':
    main()
