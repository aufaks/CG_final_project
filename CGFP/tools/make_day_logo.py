"""컷신이 끝나거나 새 날이 시작될 때 띄우는 'N일차 시작!' 글자 이미지를 만든다 (1~7일차).
'영업 시작!'(make_start_logo.py)과 같은 그림체: 앞말은 노랑(구멍 없이), '시작!'은 주황, 뒤에 청록 물결 받침.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_day_logo.py
결과: CGFP/ui/day_logo_1.png ~ day_logo_7.png
"""
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from make_title_logo import ORANGE, YELLOW, dilate, paint, text_mask

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, '..', 'CGFP', 'ui')
LAST_DAY = 7


def make(day):
    W, H = 1700, 560
    canvas = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    cy = 290
    word1 = text_mask((W, H), [(str(day), 250, cy + 8, 6, 1.0), ('일', 430, cy - 10, -5, 1.0),
                               ('차', 640, cy + 10, 4, 1.0)], 230, 0.028)
    word2 = text_mask((W, H), [('시', 930, cy + 10, 5, 1.0), ('작', 1145, cy - 12, -4, 1.0),
                               ('!', 1320, cy + 2, 8, 1.0)], 230, 0.028)
    letters = ImageChops.lighter(word1, word2)

    # 청록 물결 받침
    blob = dilate(letters, 46).filter(ImageFilter.GaussianBlur(30)).point(lambda v: 255 if v > 110 else 0)
    yy, xx = np.mgrid[0:H, 0:W]
    wave = 22 * np.sin(xx / 70.0) + 14 * np.sin(yy / 45.0 + 1.3)
    shifted = np.asarray(blob.filter(ImageFilter.GaussianBlur(28)), dtype=np.float32)
    plate = Image.fromarray(((shifted + wave * 3.2) > 128).astype(np.uint8) * 255, 'L').filter(ImageFilter.GaussianBlur(2))
    paint(canvas, plate, ((120, 222, 236), (28, 140, 176)), 10, 26, gloss=0.55, ambient=0.8,
          outline_color=(16, 70, 96), depth=10)

    # 양옆 반짝 선
    burst = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(burst)
    for (x0, y0, x1, y1) in [(1430, 130, 1485, 70), (1460, 215, 1540, 195), (1385, 95, 1405, 35),
                             (140, 130, 85, 70), (110, 215, 30, 195), (185, 95, 165, 35)]:
        d.line([(x0, y0), (x1, y1)], fill=255, width=22)
        for x, y in ((x0, y0), (x1, y1)):
            d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=255)
    paint(canvas, burst, YELLOW, 8, 6, gloss=0.5, ambient=0.85)

    paint(canvas, word1, YELLOW, 18, 16, gloss=0.85, ambient=0.85, depth=12)
    paint(canvas, word2, ORANGE, 18, 16, gloss=0.85, ambient=0.85, depth=12)

    canvas = canvas.crop(canvas.getbbox())
    name = f'day_logo_{day}.png'
    canvas.save(os.path.join(OUT_DIR, name))
    print(name, canvas.size)


def main():
    for day in range(1, LAST_DAY + 1):
        make(day)


if __name__ == '__main__':
    main()
