"""컷신이 끝나고 띄우는 '영업 시작!' 글자 이미지를 만든다.
타이틀 로고(make_title_logo.py)와 같은 그림체: 주아체 글자를 통통 튀게 놓고, 갈색 테두리·광택을 입히고,
뒤에 청록 물결 받침을 깐다.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/make_start_logo.py
결과: CGFP/ui/start_logo.png
"""
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from make_title_logo import ORANGE, YELLOW, dilate, paint, sponge_holes, text_mask

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'CGFP', 'ui', 'start_logo.png')


def main():
    W, H = 1500, 560
    canvas = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    cy = 290
    word1 = text_mask((W, H), [('영', 260, cy + 12, 6, 1.0), ('업', 470, cy - 10, -5, 1.0)], 230, 0.028)
    word2 = text_mask((W, H), [('시', 760, cy + 10, 5, 1.0), ('작', 975, cy - 12, -4, 1.0),
                               ('!', 1150, cy + 2, 8, 1.0)], 230, 0.028)
    letters = ImageChops.lighter(word1, word2)

    # 청록 물결 받침
    blob = dilate(letters, 46).filter(ImageFilter.GaussianBlur(30)).point(lambda v: 255 if v > 110 else 0)
    yy, xx = np.mgrid[0:H, 0:W]
    wave = 22 * np.sin(xx / 70.0) + 14 * np.sin(yy / 45.0 + 1.3)
    shifted = np.asarray(blob.filter(ImageFilter.GaussianBlur(28)), dtype=np.float32)
    plate = Image.fromarray(((shifted + wave * 3.2) > 128).astype(np.uint8) * 255, 'L').filter(ImageFilter.GaussianBlur(2))
    paint(canvas, plate, ((120, 222, 236), (28, 140, 176)), 10, 26, gloss=0.55, ambient=0.8,
          outline_color=(16, 70, 96), depth=10)

    # 양옆 반짝 선 (느낌표 오른쪽 위, '영' 왼쪽 위)
    burst = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(burst)
    for (x0, y0, x1, y1) in [(1260, 130, 1315, 70), (1290, 215, 1370, 195), (1215, 95, 1235, 35),
                             (150, 130, 95, 70), (120, 215, 40, 195), (195, 95, 175, 35)]:
        d.line([(x0, y0), (x1, y1)], fill=255, width=22)
        for x, y in ((x0, y0), (x1, y1)):
            d.ellipse([x - 11, y - 11, x + 11, y + 11], fill=255)
    paint(canvas, burst, YELLOW, 8, 6, gloss=0.5, ambient=0.85)

    paint(canvas, word1, YELLOW, 18, 16, gloss=0.85, ambient=0.85, depth=12,
          holes=sponge_holes(word1, 11, 8, 15, 8), hole_color=(236, 168, 30))
    paint(canvas, word2, ORANGE, 18, 16, gloss=0.85, ambient=0.85, depth=12)

    canvas = canvas.crop(canvas.getbbox())
    canvas.save(OUT)
    print('start_logo.png', canvas.size)


if __name__ == '__main__':
    main()
