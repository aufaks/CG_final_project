"""세이브 슬롯 화면·컷신 대사 상자 UI 그림을 일시정지 메뉴(ui/pause_*.png)와 같은 느낌으로 만든다.
노란 반짝이 판 + 진한 갈색 테두리 + 위쪽 하이라이트 + 거품 무늬. 글자는 게임이 따로 그린다.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_slot_ui.py
결과: CGFP/ui/slot_panel.png, slot_card.png, slot_card_empty.png, slot_delete.png, slot_button.png,
      dialog_box.png, dialog_name.png (컷신 대사 상자), start_banner.png (영업 시작 띠)
"""
import os

from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'CGFP', 'ui')
SS = 4  # 슈퍼샘플링 배율 (가장자리를 부드럽게)

OUTLINE = (74, 34, 10, 255)
YELLOW = ((255, 226, 102), (246, 170, 36), (222, 128, 24))  # 위, 아래, 아래쪽 그림자 띠
CREAM = ((255, 246, 214), (240, 214, 160), (214, 182, 124))
RED = ((255, 120, 96), (222, 58, 44), (180, 36, 28))


def gradient(size, top, bottom):
    w, h = size
    img = Image.new('RGBA', size)
    draw = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        draw.line([(0, y), (w, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))
    return img


def rounded_mask(size, box, radius):
    mask = Image.new('L', size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius=radius, fill=255)
    return mask


def bubbles(draw, centers, scale):
    for x, y, r in centers:
        r *= scale
        draw.ellipse([x - r, y - r, x + r, y + r], outline=(255, 255, 255, 200), width=max(2, int(r * 0.28)))
        draw.ellipse([x - r * 0.35, y - r * 0.75, x + r * 0.05, y - r * 0.35], fill=(255, 255, 255, 220))


def glossy(width, height, radius, colors, border=8, with_bubbles=True):
    """일시정지 메뉴 버튼과 같은 반짝이 판"""
    W, H, R, B = width * SS, height * SS, radius * SS, border * SS
    img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    img.paste(Image.new('RGBA', (W, H), OUTLINE), mask=rounded_mask((W, H), [0, 0, W - 1, H - 1], R))

    inner = [B, B, W - 1 - B, H - 1 - B]
    fill = gradient((W, H), colors[0], colors[1])
    # 아래 20%는 한 단계 진한 띠 (입체감)
    band = gradient((W, H), colors[1], colors[2])
    split = int(H * 0.78)
    fill.paste(band.crop((0, split, W, H)), (0, split))
    img.paste(fill, mask=rounded_mask((W, H), inner, max(1, R - B)))

    # 위쪽 하이라이트
    overlay = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    top = B + min(H * 0.07, 10 * SS)
    hl = [B + R * 0.45, top, W - B - R * 0.45, top + max(6 * SS, min(H * 0.12, 22 * SS))]
    draw.rounded_rectangle(hl, radius=(hl[3] - hl[1]) / 2, fill=(255, 255, 255, 150))
    if with_bubbles:
        s = min(W, H) / 180.0
        bubbles(draw, [(W * 0.06 + R * 0.2, H * 0.45, 14 * s), (W * 0.06 + R * 0.2 + 22 * s, H * 0.62, 8 * s),
                       (W * 0.94 - R * 0.2, H * 0.5, 12 * s), (W * 0.94 - R * 0.2 - 4 * s, H * 0.28, 6 * s)], 1.0)
    img = Image.alpha_composite(img, overlay)
    return img.resize((width, height), Image.LANCZOS)


def panel(width, height, frame=68, radius=70, inner_radius=34, inner_alpha=235):
    """슬롯 목록·대사를 담는 판: 반짝이 노란 테두리 + 반투명 갈색 안쪽"""
    W, H = width * SS, height * SS
    frame = frame * SS
    img = glossy(width, height, radius, YELLOW, border=12, with_bubbles=False).resize((W, H), Image.LANCZOS)
    inner = [frame, frame, W - 1 - frame, H - 1 - frame]
    # 안쪽 갈색 (게임 화면이 살짝 비치게) + 진한 테두리 한 줄
    cut = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(cut).rounded_rectangle(inner, radius=inner_radius * SS, fill=(86, 44, 14, inner_alpha), outline=OUTLINE,
                                          width=6 * SS)
    mask = rounded_mask((W, H), inner, inner_radius * SS)
    img.paste((0, 0, 0, 0), mask=mask)  # 안쪽을 비우고
    img = Image.alpha_composite(img, cut)
    overlay = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    s = SS  # 거품은 테두리 띠 안쪽 모서리에만
    m = frame * 0.5
    bubbles(draw, [(m + 30 * s, m + 4 * s, 13 * s), (m + 58 * s, m + 6 * s, 7 * s),
                   (W - m - 30 * s, m + 4 * s, 11 * s), (W - m - 30 * s, H - m - 4 * s, 13 * s),
                   (m + 30 * s, H - m - 4 * s, 10 * s), (m + 56 * s, H - m - 6 * s, 6 * s)], 1.0)
    img = Image.alpha_composite(img, overlay.filter(ImageFilter.SMOOTH))
    return img.resize((width, height), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    outputs = {
        'slot_panel.png': panel(1440, 1100),
        'slot_card.png': glossy(1200, 200, 44, YELLOW, border=9),
        'slot_card_empty.png': glossy(1200, 200, 44, CREAM, border=9),
        'slot_delete.png': glossy(240, 120, 60, RED, border=7, with_bubbles=False),
        'slot_button.png': glossy(560, 180, 90, YELLOW, border=9),
        # 컷신 대사 상자와 말하는 사람 이름표
        'dialog_box.png': panel(1880, 300, frame=30, radius=46, inner_radius=26, inner_alpha=225),
        'dialog_name.png': glossy(440, 110, 55, YELLOW, border=8, with_bubbles=False),
        'start_banner.png': glossy(1500, 230, 115, YELLOW, border=11),  # 컷신 뒤 "영업 시작!" 띠
    }
    for name, img in outputs.items():
        img.save(os.path.join(OUT, name))
        print(name, img.size)


if __name__ == '__main__':
    main()
