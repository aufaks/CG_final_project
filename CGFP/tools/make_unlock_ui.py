"""메뉴 해금 창(P 키) 그림을 게임 안 창(일시정지·세이브 슬롯, make_slot_ui)과 같은 느낌으로 만든다.
노란 반짝이 테두리 + 반투명 갈색 안쪽 + 크림색 카드 + 노란 버튼, 주아체 글자. 값(가격·잔액)은 게임이 숫자 글꼴(ui/money_digits.png)로 그린다.

  - unlock_panel.png        창 판 (900x580, 720p 기준 화면 크기와 1:1). 위 '메뉴 해금' 글자, 오른쪽 위 잔액 칸
  - unlock_card_cola.png    콜라 카드 (480x580, 화면에선 절반 크기)
  - unlock_card_fries.png   감자 튀김 카드 (480x580, 화면에선 절반 크기). 빈 접시 + 이름 + 가격 칸.
                            배지 위에는 게임이 실제 모델(Render/MenuIconView.h)을 그린다
  - unlock_card_coral.png   산호 튀김 카드
  - unlock_card_pretty.png  이쁜이 버거 카드
  - unlock_buy.png          노란 '해금' 버튼
  - unlock_done.png         초록 '해금 완료' 표시
  - unlock_close.png        노란 '닫기' 버튼
  - ticket_dot.png          주문표 왼쪽 위 이쁜이 버거 표시 동그라미 (흰 원 + 갈색 테두리, 게임이 색을 곱한다)

위치는 Scene/UnlockMenu.h의 상수와 맞춘다.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_unlock_ui.py
"""
import os

from PIL import Image, ImageDraw, ImageFilter

from make_slot_ui import CREAM, OUTLINE, SS, YELLOW, bubbles, glossy
from make_title_ui import BROWN_TEXT, recolor_outline, rounded, text_layer, vgrad

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'ui')

GREEN = ((170, 238, 120), (86, 192, 64), (54, 150, 46))
WHITE = (255, 255, 255, 255)
CARD = ((255, 248, 224), (246, 228, 186), (246, 228, 186))  # 아래 띠 없이 위에서 아래로 은은하게


def panel():
    """일시정지·세이브 슬롯 창과 같은 노란 반짝이 테두리 + 반투명 갈색 안쪽"""
    W, H = 900, 580
    k = SS
    big = glossy(W, H, 56, YELLOW, border=9, with_bubbles=False).resize((W * k, H * k), Image.LANCZOS)
    inner = [24 * k, 90 * k, (W - 24) * k, (H - 24) * k]
    big.paste((0, 0, 0, 0), mask=rounded((W * k, H * k), inner, 28 * k, WHITE).getchannel('A'))
    big.alpha_composite(rounded((W * k, H * k), inner, 28 * k, (86, 44, 14, 232), OUTLINE, 5 * k))
    # 오른쪽 위 잔액 칸 (게임이 "$123"을 그린다)
    pill = glossy(188, 48, 24, CREAM, border=5, with_bubbles=False).resize((188 * k, 48 * k), Image.LANCZOS)
    big.alpha_composite(pill, (686 * k, 22 * k))
    overlay = Image.new('RGBA', big.size, (0, 0, 0, 0))
    bubbles(ImageDraw.Draw(overlay), [(52 * k, 40 * k, 11 * k), (74 * k, 58 * k, 6 * k),
                                      (W * k - 46 * k, H * k - 13 * k, 7 * k), (40 * k, H * k - 13 * k, 6 * k)], 1.0)
    big.alpha_composite(overlay)
    img = big.resize((W, H), Image.LANCZOS)
    img.alpha_composite(text_layer((W, 90), '메뉴 해금', 54, WHITE, OUTLINE, 7, dy=2))
    img.alpha_composite(text_layer((80, 48), '보유', 24, BROWN_TEXT, shadow=False), (692, 22))  # 작은 글씨는 그림자가 획에 붙어 잘려 보인다
    return img


def card(name, badge):
    """메뉴 카드: 크림색 반짝이 판 + 동그란 접시(게임이 그 위에 실제 모델을 그린다) + 이름 + 가격 칸"""
    W, H = 480, 580
    k = SS
    size = (W * k, H * k)
    img = glossy(W, H, 46, CARD, border=8, with_bubbles=False).resize(size, Image.LANCZOS)
    cx, cy, r = W / 2, 214, 164
    shadow = Image.new('RGBA', size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).ellipse([(cx - r) * k, (cy - r + 8) * k, (cx + r) * k, (cy + r + 8) * k],
                                   fill=(120, 70, 20, 80))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(5 * k)))
    disc = Image.new('L', size, 0)
    ImageDraw.Draw(disc).ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], fill=255)
    img.paste(vgrad(size, *badge), (0, 0), disc)
    ImageDraw.Draw(img).ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], outline=OUTLINE, width=6 * k)
    gloss = Image.new('L', size, 0)
    ImageDraw.Draw(gloss).ellipse([(cx - r * 0.66) * k, (cy - r * 0.9) * k, (cx + r * 0.66) * k, (cy - r * 0.3) * k],
                                  fill=70)
    img.paste((255, 255, 255), (0, 0), gloss.filter(ImageFilter.GaussianBlur(5 * k)))
    # 가격 칸 (게임이 "$40"을 그린다)
    price = [128 * k, 472 * k, (W - 128) * k, 536 * k]
    img.alpha_composite(rounded(size, price, 32 * k, (255, 252, 240, 255), OUTLINE, 4 * k))
    img = img.resize((W, H), Image.LANCZOS)
    img.alpha_composite(text_layer((W, 90), name, 56, BROWN_TEXT), (0, 384))
    return img


def button(text, colors, outline, fill_text, W=400, H=124, font=58):
    img = glossy(W, H, 62, colors, border=8, with_bubbles=False)
    if outline != OUTLINE:
        img = recolor_outline(img, outline)
    img.alpha_composite(text_layer((W, H), text, font, fill_text, outline if fill_text[0] > 200 else None,
                                   5 if fill_text[0] > 200 else 0, dy=-3))
    return img


def ticket_dot():
    S, k = 64, SS
    img = Image.new('RGBA', (S * k, S * k), (0, 0, 0, 0))
    ImageDraw.Draw(img).ellipse([4 * k, 4 * k, (S - 4) * k, (S - 4) * k], fill=(255, 255, 255, 255))
    ring = Image.new('RGBA', img.size, (0, 0, 0, 0))
    ImageDraw.Draw(ring).ellipse([4 * k, 4 * k, (S - 4) * k, (S - 4) * k], outline=(90, 60, 40, 255), width=6 * k)
    img.alpha_composite(ring)
    return img.resize((S, S), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    outputs = {
        'unlock_panel.png': panel(),
        'unlock_card_cola.png': card('콜라', ((255, 232, 214), (248, 176, 150))),
        'unlock_card_fries.png': card('감자 튀김', ((255, 240, 186), (250, 204, 110))),
        'unlock_card_coral.png': card('산호 튀김', ((214, 240, 244), (140, 204, 214))),
        'unlock_card_pretty.png': card('이쁜이 버거', ((255, 228, 240), (240, 176, 212))),
        'unlock_buy.png': button('해금', YELLOW, OUTLINE, BROWN_TEXT),
        'unlock_done.png': button('해금 완료', GREEN, OUTLINE, WHITE, font=50),
        'unlock_close.png': button('닫기', YELLOW, OUTLINE, BROWN_TEXT, W=320, H=88, font=50),
        'ticket_dot.png': ticket_dot(),
    }
    for name, img in outputs.items():
        img.save(os.path.join(OUT, name))
        print(name, img.size)


if __name__ == '__main__':
    main()
