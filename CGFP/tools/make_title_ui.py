"""타이틀 화면 버튼 그림을 만든다. 일시정지 메뉴·슬롯 화면과 같은 반짝이 판(make_slot_ui.glossy) 위에
주아체(tools/fonts/Jua-Regular.ttf)로 글자를 그려 넣는다.

  - title_start.png         노란 큰 버튼 '게임 시작 ▶' (진한 갈색 글자)
  - title_settings.png      청록 버튼 '설정' (흰 글자, 양옆 거품)
  - title_quit.png          청록 버튼 '종료'
  - title_settings_panel.png 설정 창 판 (불투명, '설정' 글자와 음량·감도 줄 바탕 포함)
  - title_label_*.png       설정 창 줄 이름 '배경음악' / '효과음' / '감도'
  - title_close.png         설정 창 '닫기' 버튼
  - title_slider_*.png      음량 막대 (홈 / 노란 채움 / 흰 손잡이)
  - title_music(_off).png   설정 창 동그란 음표 아이콘 (끔: 빨간 빗금)
  - title_sound(_off).png   설정 창 동그란 스피커 아이콘 (끔: 빨간 빗금)
  - title_mouse.png         설정 창 동그란 마우스 아이콘 (마우스 감도 줄)

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_title_ui.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from make_slot_ui import OUTLINE, SS, YELLOW, bubbles, glossy

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'ui')
FONT = os.path.join(HERE, 'fonts', 'Jua-Regular.ttf')

TEAL = ((120, 226, 232), (36, 170, 190), (22, 126, 150))  # 위, 아래, 아래쪽 띠
TEAL_OUTLINE = (14, 64, 84, 255)
BROWN_TEXT = (74, 34, 10, 255)


def recolor_outline(img, color):
    """glossy()의 갈색 테두리를 다른 색으로 바꾼다 (청록 버튼용)"""
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a and abs(r - OUTLINE[0]) < 40 and abs(g - OUTLINE[1]) < 30 and abs(b - OUTLINE[2]) < 30:
                px[x, y] = color[:3] + (a,)
    return img


def text_layer(size, text, font_size, fill, outline=None, outline_width=0, dy=0, shadow=True):
    """판 가운데에 글자를 그린 투명 레이어 (테두리·아래 그림자 포함, 작은 글씨는 shadow=False로 그림자를 뺀다)"""
    W, H = size
    layer = Image.new('RGBA', (W * SS, H * SS), (0, 0, 0, 0))
    font = ImageFont.truetype(FONT, font_size * SS)
    d = ImageDraw.Draw(layer)
    l, t, r, b = d.textbbox((0, 0), text, font=font, stroke_width=outline_width * SS)
    x = (W * SS - (r - l)) / 2 - l
    y = (H * SS - (b - t)) / 2 - t + dy * SS
    if outline:
        d.text((x, y + 4 * SS), text, font=font, fill=outline, stroke_width=outline_width * SS, stroke_fill=outline)
        d.text((x, y), text, font=font, fill=fill, stroke_width=outline_width * SS, stroke_fill=outline)
    else:
        if shadow:
            d.text((x, y + 3 * SS), text, font=font, fill=(0, 0, 0, 60))
        d.text((x, y), text, font=font, fill=fill)
    return layer.resize(size, Image.LANCZOS)


def start_button():
    W, H = 840, 200
    img = glossy(W, H, 100, YELLOW, border=10, with_bubbles=False)
    # 양끝 작은 동그라미 장식 (못 박은 느낌)
    d = ImageDraw.Draw(img)
    for x in (62, W - 62):
        d.ellipse([x - 15, H / 2 - 15, x + 15, H / 2 + 15], fill=(255, 238, 150, 255), outline=OUTLINE, width=4)
    # 글자는 왼쪽으로 조금 비키고, 주아체에 없는 ▶는 삼각형으로 직접 그린다
    img.alpha_composite(text_layer((W - 70, H), '게임 시작', 92, BROWN_TEXT, dy=-4), (0, 0))
    tri = Image.new('RGBA', (W * SS, H * SS), (0, 0, 0, 0))
    td = ImageDraw.Draw(tri)
    tx, ty, ts = 612 * SS, (H / 2 - 4) * SS, 30 * SS
    pts = [(tx - ts * 0.8, ty - ts), (tx + ts * 0.9, ty), (tx - ts * 0.8, ty + ts)]
    td.polygon([(x, y + 3 * SS) for x, y in pts], fill=(0, 0, 0, 60))
    td.polygon(pts, fill=BROWN_TEXT)
    img.alpha_composite(tri.resize((W, H), Image.LANCZOS))
    return img


def menu_button(text, W=700, H=150, font_size=66, with_bubbles=True):
    img = recolor_outline(glossy(W, H, 75, TEAL, border=9, with_bubbles=False), TEAL_OUTLINE)
    over = Image.new('RGBA', (W * SS, H * SS), (0, 0, 0, 0))
    s = SS
    if with_bubbles:
        bubbles(ImageDraw.Draw(over), [(110 * s, 80 * s, 26 * s), (150 * s, 52 * s, 11 * s),
                                        ((W - 110) * s, 80 * s, 26 * s), ((W - 150) * s, 108 * s, 11 * s)], 1.0)
    img.alpha_composite(over.resize((W, H), Image.LANCZOS))
    img.alpha_composite(text_layer((W, H), text, font_size, (255, 255, 255, 255), TEAL_OUTLINE, 6, dy=-3))
    return img


def icon_badge(icon, off):
    """설정 창 줄 앞 동그란 아이콘 (128x128, 화면에선 절반 크기). 청록 원 + 흰 음표/스피커, 끔이면 빨간 빗금"""
    S, k = 128, SS
    img = Image.new('RGBA', (S * k, S * k), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    P = lambda *v: [c * k for c in v]
    # 원: 테두리 → 청록 그러데이션 → 위쪽 반달 광택
    d.ellipse(P(2, 2, S - 2, S - 2), fill=TEAL_OUTLINE)
    disc = Image.new('L', img.size, 0)
    ImageDraw.Draw(disc).ellipse(P(9, 9, S - 9, S - 9), fill=255)
    img.paste(vgrad(img.size, TEAL[0], TEAL[2]), (0, 0), disc)
    gloss = Image.new('L', img.size, 0)
    ImageDraw.Draw(gloss).ellipse(P(22, 14, S - 22, 58), fill=90)
    img.paste((255, 255, 255), (0, 0), gloss.filter(ImageFilter.GaussianBlur(3 * k)))

    glyph = Image.new('L', img.size, 0)
    g = ImageDraw.Draw(glyph)
    if icon == 'music':
        # 들보로 이은 두 음표: 기울어진 머리 두 개 + 머리 오른쪽에서 올라가는 기둥 + 기둥 끝을 잇는 굵은 들보
        t = np.linspace(0, 2 * np.pi, 72)
        ang = np.radians(-22)
        for cx, cy in ((40, 92), (86, 82)):
            ex, ey = 15.5 * np.cos(t), 11 * np.sin(t)
            g.polygon([((cx + x * np.cos(ang) - y * np.sin(ang)) * k, (cy + x * np.sin(ang) + y * np.cos(ang)) * k)
                       for x, y in zip(ex, ey)], fill=255)
        stem = 8
        x1, x2 = 46, 92           # 기둥 왼쪽 x (머리 오른쪽 끝에 붙는다)
        top1, top2 = 38, 28       # 기둥 위 끝 (들보 기울기와 같다)
        g.rectangle(P(x1, top1, x1 + stem, 90), fill=255)
        g.rectangle(P(x2, top2, x2 + stem, 80), fill=255)
        beam = 14
        # 들보: 왼쪽 기둥 바깥선부터 오른쪽 기둥 바깥선까지, 기둥과 같은 기울기로
        slope = (top2 - top1) / (x2 - x1)
        L, R = x1, x2 + stem
        g.polygon(P(L, top1, R, top1 + slope * (R - L), R, top1 + slope * (R - L) + beam, L, top1 + beam), fill=255)
    elif icon == 'mouse':
        # 마우스: 세로로 긴 둥근 몸통 + 가운데 세로 홈과 버튼 경계선 (글리프에서 지워 낸다)
        g.rounded_rectangle(P(42, 26, 86, 104), radius=22 * k, fill=255)
        g.line(P(64, 26, 64, 58), fill=0, width=5 * k)
        g.line(P(42, 58, 86, 58), fill=0, width=5 * k)
    else:
        g.rounded_rectangle(P(24, 50, 46, 78), radius=4 * k, fill=255)
        g.polygon(P(42, 50, 66, 30, 66, 98, 42, 78), fill=255)
        for r in (20, 34):
            box = P(70 - r, 64 - r, 70 + r, 64 + r)
            g.arc(box, -45, 45, fill=255, width=8 * k)  # 굵기는 상자 안쪽으로 들어간다
            for ang in (-45, 45):  # 둥근 끝 (선 가운데 반지름 r-4에 맞춘다)
                x, y = 70 + (r - 4) * np.cos(np.radians(ang)), 64 + (r - 4) * np.sin(np.radians(ang))
                g.ellipse(P(x - 4, y - 4, x + 4, y + 4), fill=255)
    # 흰 글리프 아래 살짝 그림자
    img.paste((14, 64, 84), (0, 0), ImageChops.offset(glyph, 0, 3 * k).point(lambda v: v * 0.5))
    img.paste((255, 255, 255), (0, 0), glyph)
    if off:
        img.putalpha(img.getchannel('A'))
        dim = Image.new('RGBA', img.size, (40, 60, 70, 0))
        dim.putalpha(disc.point(lambda v: v * 0.35))
        img.alpha_composite(dim)
        for c, w in ((TEAL_OUTLINE, 18), ((236, 64, 52, 255), 10)):
            d = ImageDraw.Draw(img)
            d.line(P(34, 34, 94, 94), fill=c, width=w * k)
            for x, y in ((34, 34), (94, 94)):
                d.ellipse(P(x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=c)
    return img.resize((S, S), Image.LANCZOS)


CREAM_IN = ((255, 250, 232), (250, 232, 192))
ROW = (255, 240, 200, 255)
ROW_LINE = (222, 186, 120, 255)


def rounded(size, box, radius, fill, outline=None, width=0):
    layer = Image.new('RGBA', size, (0, 0, 0, 0))
    ImageDraw.Draw(layer).rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)
    return layer


def vgrad(size, top, bottom):
    w, h = size
    g = Image.new('RGBA', (1, 256))
    for y in range(256):
        t = y / 255
        g.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))
    return g.resize(size, Image.BILINEAR)


def settings_panel():
    """설정 창 판 (불투명): 청록 반짝이 테두리 + 크림색 안쪽 + 위 '설정' 글자 + 줄 세 칸 (배경음악·효과음·감도).
    760x530 (720p 기준 화면 크기와 1:1). 줄 위치는 TitleScene의 kSliderRow1/2/3과 맞춘다"""
    W, H = 760, 530
    img = recolor_outline(glossy(W, H, 48, TEAL, border=9, with_bubbles=False), TEAL_OUTLINE)
    big = img.resize((W * SS, H * SS), Image.LANCZOS)
    k = SS
    inner = [26 * k, 92 * k, (W - 26) * k, (H - 26) * k]
    mask = rounded((W * k, H * k), inner, 30 * k, (255, 255, 255, 255)).getchannel('A')
    big.paste(vgrad((W * k, H * k), *CREAM_IN), (0, 0), mask)
    big.alpha_composite(rounded((W * k, H * k), inner, 30 * k, None, TEAL_OUTLINE, 5 * k))
    # 줄 바탕 (가운데 y = 160, 250, 340)
    for cy in (160, 250, 340):
        box = [52 * k, (cy - 36) * k, (W - 52) * k, (cy + 36) * k]
        big.alpha_composite(rounded((W * k, H * k), box, 36 * k, ROW, ROW_LINE, 3 * k))
    img = big.resize((W, H), Image.LANCZOS)
    img.alpha_composite(text_layer((W, 92), '설정', 56, (255, 255, 255, 255), TEAL_OUTLINE, 6, dy=4))
    return img


def label(text):
    """설정 창 줄 이름 (주아체, 진한 갈색)"""
    W, H = 240, 72
    return text_layer((W, H), text, 58, BROWN_TEXT)


def slider_parts():
    """음량 막대: 움푹한 홈, 노란 채움, 흰 손잡이 (720p 기준 크기의 2배로 그린다)"""
    W, H, k = 640, 56, SS
    size = (W * k, H * k)
    box = [0, 0, W * k - 1, H * k - 1]
    # 홈: 진한 베이지 + 위쪽 안 그림자
    groove = rounded(size, box, H * k // 2, (196, 160, 104, 255), (120, 84, 40, 255), 4 * k)
    shade = rounded(size, [4 * k, 4 * k, W * k - 4 * k, H * k * 0.55], H * k // 2, (90, 60, 20, 70))
    groove.alpha_composite(shade.filter(ImageFilter.GaussianBlur(3 * k)))
    # 채움: 노랑→주황 + 갈색 테두리 + 위 하이라이트
    fill_mask = rounded(size, box, H * k // 2, (255, 255, 255, 255)).getchannel('A')
    fill = Image.new('RGBA', size, (0, 0, 0, 0))
    fill.paste(vgrad(size, (255, 226, 92), (242, 150, 30)), (0, 0), fill_mask)
    fill.alpha_composite(rounded(size, box, H * k // 2, None, (120, 60, 14, 255), 4 * k))
    fill.alpha_composite(rounded(size, [18 * k, 9 * k, W * k - 18 * k, 21 * k], 6 * k, (255, 255, 255, 150)))
    # 손잡이: 흰 공 + 청록 테두리 + 반짝임
    S = 120
    ks = (S * k, S * k)
    knob = Image.new('RGBA', ks, (0, 0, 0, 0))
    d = ImageDraw.Draw(knob)
    d.ellipse([4 * k, 8 * k, (S - 4) * k, S * k - 1], fill=(20, 40, 50, 90))  # 아래 그림자
    knob.alpha_composite(knob.filter(ImageFilter.GaussianBlur(4 * k)))
    ball = Image.new('L', ks, 0)
    ImageDraw.Draw(ball).ellipse([6 * k, 4 * k, (S - 6) * k, (S - 8) * k], fill=255)
    knob.paste(vgrad(ks, (255, 255, 255), (206, 236, 240)), (0, 0), ball)
    ImageDraw.Draw(knob).ellipse([6 * k, 4 * k, (S - 6) * k, (S - 8) * k], outline=TEAL_OUTLINE, width=8 * k)
    ImageDraw.Draw(knob).ellipse([30 * k, 20 * k, 58 * k, 40 * k], fill=(255, 255, 255, 230))
    return (groove.resize((W, H), Image.LANCZOS), fill.resize((W, H), Image.LANCZOS),
            knob.resize((S, S), Image.LANCZOS))


def main():
    os.makedirs(OUT, exist_ok=True)
    outputs = {
        'title_start.png': start_button(),
        'title_settings.png': menu_button('설정'),
        'title_quit.png': menu_button('종료'),
        'title_music.png': icon_badge('music', False),
        'title_music_off.png': icon_badge('music', True),
        'title_sound.png': icon_badge('sound', False),
        'title_sound_off.png': icon_badge('sound', True),
        'title_mouse.png': icon_badge('mouse', False),
    }
    groove, fill, knob = slider_parts()
    outputs.update({'title_slider_groove.png': groove, 'title_slider_fill.png': fill, 'title_slider_knob.png': knob,
                    'title_settings_panel.png': settings_panel(), 'title_label_music.png': label('배경음악'),
                    'title_label_sound.png': label('효과음'),
                    'title_label_sensitivity.png': label('감도'), 'title_close.png': menu_button('닫기', 440, 120, 72, with_bubbles=False)})
    for name, img in outputs.items():
        img.save(os.path.join(OUT, name))
        print(name, img.size)


if __name__ == '__main__':
    main()
