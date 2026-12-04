"""타이틀 로고 '스폰지밥 / 게살버거 러시'를 만든다.
두 줄 글자(주아체, tools/fonts/Jua-Regular.ttf, OFL)를 한 글자씩 기울이고 높낮이를 달리해 통통 튀게 놓고,
첫 줄 오른쪽 위에 버거 그림과 반짝 선을 얹는다. 버거(tools/logo_src/burger.png)는 Hugging Face의
Qwen-Image로 글자 없이 생성한 그림이고, 이 스크립트가 검은 배경을 투명하게 지운다.
글자는 배경 일러스트에 맞춰 왼쪽 위에서 빛을 받는 둥근 명암·광택·굵은 갈색 테두리로 칠한다.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_title_logo.py
결과: CGFP/ui/title_logo.png
"""
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'logo_src', 'burger.png')
OUT = os.path.join(HERE, '..', 'CGFP', 'ui', 'title_logo.png')
FONT = os.path.join(HERE, 'fonts', 'Jua-Regular.ttf')

OUTLINE = (58, 26, 8)
YELLOW = ((255, 228, 80), (246, 150, 24))  # 위, 아래
ORANGE = ((255, 176, 60), (232, 84, 20))


def gradient(size, top, bottom):
    g = Image.new('RGB', (1, 256))
    for y in range(256):
        t = y / 255
        g.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)))
    return g.resize(size, Image.BILINEAR)


def dilate(mask, r):
    """mask를 r픽셀만큼 둥글게 키운다"""
    m = mask.filter(ImageFilter.GaussianBlur(r * 0.5)).point(lambda v: 255 if v > 8 else 0)
    return m.filter(ImageFilter.GaussianBlur(1.2))


def paint(canvas, mask, colors, outline, bump, gloss=0.7, ambient=0.75, shadow=True, outline_color=OUTLINE,
          depth=0, holes=None, hole_color=None):
    """그림자 → (두께) → 굵은 테두리 → 둥근 명암(왼쪽 위 빛) + 광택 순서로 mask 모양을 칠한다.
    depth: 테두리를 아래로 그만큼 밀어 쌓아 도톰한 두께를 낸다.
    holes: 표면에 움푹 파인 구멍(스펀지 구멍) 마스크. 그 자리는 hole_color로 칠하고 오목하게 명암을 넣는다"""
    ring = dilate(mask, outline)
    if shadow:
        sh = ImageChops.offset(ring, 4, 9 + depth).filter(ImageFilter.GaussianBlur(7))
        canvas.paste((20, 30, 60), (0, 0), sh.point(lambda v: int(v * 0.45)))
    if depth:
        side = Image.new('L', ring.size, 0)
        for k in range(1, depth + 1):
            side = ImageChops.lighter(side, ImageChops.offset(ring, 0, k))
        canvas.paste(tuple(int(c * 0.55) for c in outline_color), (0, 0), side)
    canvas.paste(gradient(ring.size, tuple(min(255, c + 46) for c in outline_color), outline_color), (0, 0), ring)

    h = np.asarray(mask.filter(ImageFilter.GaussianBlur(bump)), dtype=np.float32) / 255.0
    hole = None
    if holes is not None:
        hole = np.asarray(holes.filter(ImageFilter.GaussianBlur(1.5)), dtype=np.float32) / 255.0
        h = h - 0.35 * np.asarray(holes.filter(ImageFilter.GaussianBlur(4)), dtype=np.float32) / 255.0
    dy, dx = np.gradient(h)
    n = np.dstack([-dx * bump * 1.6, -dy * bump * 1.6, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    L = np.array([-0.45, -0.7, 0.55]); L /= np.linalg.norm(L)
    Hv = L + np.array([0, 0, 1.0]); Hv /= np.linalg.norm(Hv)
    diff = np.clip(n @ L, 0, 1)
    spec = np.clip(n @ Hv, 0, 1) ** 40 * gloss

    box = mask.getbbox()
    base = np.zeros(h.shape + (3,), dtype=np.float32)
    g = np.asarray(gradient((box[2] - box[0], box[3] - box[1]), *colors), dtype=np.float32) / 255.0
    base[box[1]:box[3], box[0]:box[2]] = g
    if hole is not None:
        hc = np.array(hole_color, dtype=np.float32) / 255.0
        base = base * (1 - hole[..., None]) + hc * hole[..., None]
    col =np.clip(base * (ambient + 0.5 * diff[..., None]) + spec[..., None], 0, 1)
    rgba = np.dstack([col * 255, np.asarray(mask, dtype=np.float32)]).astype(np.uint8)
    canvas.alpha_composite(Image.fromarray(rgba, 'RGBA'))


def sponge_holes(mask, seed, rmin, rmax, count):
    """글자 안쪽에 크고 작은 동그란 구멍을 흩뿌린다 (스펀지 느낌)"""
    rng = np.random.default_rng(seed)
    inner = mask.filter(ImageFilter.MinFilter(2 * int(rmax * 0.6) + 1))  # 테두리에 걸치지 않게 안쪽만
    ys, xs = np.nonzero(np.asarray(inner) > 128)
    holes = Image.new('L', mask.size, 0)
    d = ImageDraw.Draw(holes)
    placed = []
    for _ in range(count * 30):
        if len(placed) >= count or len(xs) == 0:
            break
        i = rng.integers(len(xs))
        x, y, r = int(xs[i]), int(ys[i]), float(rng.uniform(rmin, rmax))
        if any((x - px) ** 2 + (y - py) ** 2 < (r + pr + 10) ** 2 for px, py, pr in placed):
            continue
        placed.append((x, y, r))
        rx, ry = r, r * rng.uniform(0.75, 1.0)
        d.ellipse([x - rx, y - ry, x + rx, y + ry], fill=255)
    return ImageChops.multiply(holes, mask)


def text_mask(size, items, font_size, weight=0.03):
    """items: (글자, 가운데 x, 가운데 y, 각도, 크기 배율). 글자마다 기울이고 높낮이를 달리해 통통 튀게 놓는다"""
    m = Image.new('L', size, 0)
    for ch, cx, cy, ang, sc in items:
        font = ImageFont.truetype(FONT, int(font_size * sc))
        bold = max(1, int(font_size * sc * weight))  # 주아체는 가는 편이라 획을 통통하게 부풀린다
        l, t, r, b = font.getbbox(ch, stroke_width=bold)
        g = Image.new('L', (r - l + 8, b - t + 8), 0)
        ImageDraw.Draw(g).text((4 - l, 4 - t), ch, font=font, fill=255, stroke_width=bold, stroke_fill=255)
        g = g.rotate(ang, resample=Image.BICUBIC, expand=True)
        m.paste(255, (int(cx - g.width / 2), int(cy - g.height / 2)), g)
    return m


def cut_background(img):
    """가장자리에서 이어진 검은 배경을 투명하게 지운다 (그림 안의 어두운 부분은 남긴다)"""
    rgb = img.convert('RGB')
    flood = rgb.convert('L').point(lambda v: 255 if v < 46 else 0)
    w, h = flood.size
    for seed in [(0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1), (w // 2, 0), (w // 2, h - 1), (0, h // 2), (w - 1, h // 2)]:
        if flood.getpixel(seed) == 255:
            ImageDraw.floodfill(flood, seed, 128)
    bg = flood.point(lambda v: 255 if v == 128 else 0).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(1.2))
    out = rgb.convert('RGBA')
    out.putalpha(ImageChops.invert(bg))
    return out


def main():
    W, H = 1600, 820
    canvas = Image.new('RGBA', (W, H), (0, 0, 0, 0))

    # 글자 모양을 먼저 만들어 둔다 (뒤의 청록 받침 모양이 글자를 따라간다)
    cy1 = 250
    line1 = text_mask((W, H), [("스", 215, cy1 + 14, 6, 1.0), ('폰', 425, cy1 - 8, -4, 1.0),
                               ('지', 630, cy1 + 10, 5, 1.0), ('밥', 835, cy1 - 12, -5, 1.0)], 230, 0.026)
    cy2 = 565
    line2 = text_mask((W, H), [('게', 165, cy2 + 10, 5, 1.0), ('살', 370, cy2 - 10, -4, 1.0),
                               ('버', 575, cy2 + 8, 4, 1.0), ('거', 780, cy2 - 12, -5, 1.0),
                               ('러', 1030, cy2 + 6, 5, 1.0), ('시', 1235, cy2 - 10, -3, 1.0),
                               ('!', 1385, cy2 + 4, 7, 1.0)], 222, 0.026)

    # 청록 물결 받침: 두 줄 글자를 크게 부풀려 뭉친 뒤 가장자리를 출렁이게 한다
    blob = ImageChops.lighter(dilate(line1, 46), dilate(line2, 46))
    blob = blob.filter(ImageFilter.GaussianBlur(30)).point(lambda v: 255 if v > 110 else 0)
    yy, xx = np.mgrid[0:H, 0:W]
    wave = 22 * np.sin(xx / 70.0) + 14 * np.sin(yy / 45.0 + 1.3)  # 테두리를 물결처럼 밀고 당긴다
    shifted = np.asarray(blob.filter(ImageFilter.GaussianBlur(28)), dtype=np.float32)
    plate = Image.fromarray(((shifted + wave * 3.2) > 128).astype(np.uint8) * 255, 'L')
    plate = plate.filter(ImageFilter.GaussianBlur(2))
    paint(canvas, plate, ((120, 222, 236), (28, 140, 176)), 10, 26, gloss=0.55, ambient=0.8,
          outline_color=(16, 70, 96), depth=10)

    # 버거: 첫 줄 오른쪽 위에 살짝 기울여 얹는다 (뒤에 반짝 선 세 줄)
    burger = cut_background(Image.open(SRC))
    burger = burger.crop(burger.getbbox())
    bh = 360
    burger = burger.resize((int(burger.width * bh / burger.height), bh), Image.LANCZOS).rotate(-8, resample=Image.BICUBIC, expand=True)
    bx, by = 950, 40
    burst = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(burst)
    for (x0, y0, x1, y1) in [(1295, 70, 1345, 25), (1320, 140, 1390, 120), (1250, 35, 1270, -10)]:
        d.line([(x0, y0), (x1, y1)], fill=255, width=22)
        for x, y in ((x0, y0), (x1, y1)):
            d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=255)
    paint(canvas, burst, YELLOW, 8, 6, gloss=0.5, ambient=0.85)
    sh = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    sh.paste((20, 30, 60, 255), (bx + 8, by + 14), burger.getchannel('A'))
    canvas.alpha_composite(Image.fromarray(np.dstack([np.asarray(sh)[..., :3], (np.asarray(sh.filter(ImageFilter.GaussianBlur(8)))[..., 3] * 0.45)]).astype(np.uint8), 'RGBA'))
    # 버거 둘레에도 갈색 테두리를 둘러 글자와 같은 그림체로 맞춘다
    bmask = Image.new('L', (W, H), 0)
    bmask.paste(burger.getchannel('A'), (bx, by))
    canvas.paste(OUTLINE, (0, 0), dilate(bmask, 12))
    canvas.alpha_composite(burger, (bx, by))

    # 1줄: 스폰지밥 (노랑, 스펀지 구멍)
    paint(canvas, line1, YELLOW, 18, 16, gloss=0.85, ambient=0.85, depth=12,
          holes=sponge_holes(line1, 7, 8, 16, 22), hole_color=(236, 168, 30))

    # 2줄: 게살버거 러시 (주황)
    paint(canvas, line2, ORANGE, 18, 16, gloss=0.85, ambient=0.85, depth=12)

    canvas = canvas.crop(canvas.getbbox())
    canvas.save(OUT)
    print('title_logo.png', canvas.size)


if __name__ == '__main__':
    main()
