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

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'obj', 'imported', 'burger-ingredients')
S = 512          # 그림 크기
C = S / 2        # 가운데


def octagon_r(r, a):
    """정팔각형(꼭짓점이 0°, 45°, ...에 있고 꼭짓점이 r=1)에 맞춘 거리: 팔각형 테두리에서 1이 된다"""
    half = math.pi / 8
    local = (a % (math.pi / 4)) - half
    return r * math.cos(local) / math.cos(half)


def radial(fill_at, size=S, octagon=False):
    """중심에서의 거리 비율 r(0~1, 가장자리 = 1)과 각도로 색을 정하는 그림.
    octagon이면 r을 팔각형 모델 모양에 맞춰 잰다 (테두리가 팔각형 변을 따라간다)"""
    img = Image.new('RGB', (size, size))
    px = img.load()
    for y in range(size):
        for x in range(size):
            dx, dy = (x + 0.5 - C) / C, (y + 0.5 - C) / C
            r, a = math.hypot(dx, dy), math.atan2(dy, dx)
            px[x, y] = fill_at(octagon_r(r, a) if octagon else r, a)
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


def cartoon_patty(center, edge, side, dots, seed):
    """만화풍 패티 (스폰지밥 게살버거 패티처럼): 윗면은 단색에 가운데만 살짝 밝게 (외곽선 없음),
    작고 납작한 점 몇 개. 팔각형 바깥(그림 네 귀퉁이)은 옆면 색: Patty.obj의 옆면 UV가 귀퉁이를 가리킨다
    (Blender에서 옆면 UV를 (0.95, 0.95)로 모아 두었다). 옆면을 윗면보다 어둡게 해 그림자처럼 보이게 한다"""
    def color(r, a):
        if r > 1.0:
            return side
        return mix(center, edge, (r - 0.35) / 0.65)

    img = radial(color, octagon=True)
    rnd = random.Random(seed)
    d = ImageDraw.Draw(img)
    for _ in range(46):  # 납작하고 불규칙한 점
        r = math.sqrt(rnd.random()) * 0.75 * C
        a = rnd.random() * math.tau
        x, y = C + r * math.cos(a), C + r * math.sin(a)
        w, h = rnd.uniform(4, 9), rnd.uniform(3, 6)
        d.ellipse([x - w, y - h, x + w, y + h], fill=rnd.choice(dots))
    return img.filter(ImageFilter.GaussianBlur(1.5))


def patty_raw():
    """안 익은 패티: 윗면 #D46737, 옆면 #9E3714"""
    return cartoon_patty((212, 103, 55), (202, 96, 50), (158, 55, 20), [(184, 82, 40), (228, 128, 84)], 11)


def patty_cooked():
    """익은 패티: 윗면 #A33922. 옆면은 안 익은 패티의 윗면:옆면 밝기 비율을 따라 어둡게"""
    return cartoon_patty((163, 57, 34), (155, 53, 31), (121, 30, 12), [(138, 44, 24), (184, 80, 54)], 21)


def patty_burnt():
    """탄 고기: 거의 검은 갈색"""
    return cartoon_patty((52, 38, 30), (42, 30, 24), (16, 12, 10), [(20, 15, 12), (74, 56, 44)], 31)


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
