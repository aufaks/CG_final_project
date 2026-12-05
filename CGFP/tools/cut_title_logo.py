"""타이틀 로고 그림(tools/logo_src/title_logo_src.webp)에서 배경 체크무늬를 지워 투명 PNG로 만든다.
원본 그림은 투명 배경 대신 회색·흰색 체크무늬나 흰 바탕이 픽셀로 박혀 있다(네 귀퉁이 색으로 어느 쪽인지 고른다).
무채색이면서 배경 밝기 범위에 드는 픽셀 덩어리 중 큰 것(가장자리에 닿거나 넓은 것)을 배경으로 보고 지운 뒤,
남은 그림 둘레로 잘라낸다.

실행 (CGFP 폴더, tools가 있는 곳에서):
    python tools/cut_title_logo.py
결과: CGFP/ui/title_logo.png
(예전 글자 조합 로고는 tools/make_title_logo.py가 만들었다)
"""
import os

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'logo_src', 'title_logo_src.webp')
OUT = os.path.join(HERE, '..', 'CGFP', 'ui', 'title_logo.png')

MIN_AREA = 400  # 이보다 작은 무채색 덩어리는 그림 속 하이라이트로 보고 남긴다


def main():
    img = np.asarray(Image.open(SRC).convert('RGB')).astype(np.int16)
    h, w, _ = img.shape
    hi = img.max(axis=2)
    lo = img.min(axis=2)
    corners = np.concatenate([img[:8, :8], img[:8, -8:], img[-8:, :8], img[-8:, -8:]]).reshape(-1, 3)
    white = corners.min() >= 240  # 흰 바탕이면 체크무늬보다 밝은 쪽만 배경으로 본다
    if white:
        # 흰 바탕: 아주 밝은 무채색. 그림 속 흰 광택을 지우지 않게 넓이 기준을 크게 잡는다
        bg_like = (hi - lo <= 12) & (lo >= 232)
        min_area = 3000
    else:
        # 체크무늬 칸은 약 198, 232 밝기의 회색. 살짝 번진 가장자리까지 넉넉히 잡는다
        bg_like = (hi - lo <= 10) & (lo >= 180) & (hi <= 245)
        min_area = MIN_AREA

    labels, n = ndimage.label(bg_like)
    areas = ndimage.sum(np.ones_like(labels), labels, index=np.arange(1, n + 1))
    edge = set(np.unique(np.concatenate([labels[0], labels[-1], labels[:, 0], labels[:, -1]]))) - {0}
    keep_bg = np.zeros(n + 1, dtype=bool)
    for i, a in enumerate(areas, start=1):
        if a >= min_area or i in edge:
            keep_bg[i] = True
    bg = keep_bg[labels]

    # 그림 둘레의 흐린 그림자도 어두워진 체크무늬다. 더 어두운 무채색까지 잡되, 위에서 찾은 배경과
    # 이어진 덩어리만 배경으로 넓힌다 (간판 못 같은 그림 속 회색은 배경과 떨어져 있어 남는다)
    shade_like = (hi - lo <= 14) & (lo >= 90) & (hi <= (255 if white else 245))
    labels2, n2 = ndimage.label(shade_like)
    touching = np.unique(labels2[bg & shade_like])
    grow = np.zeros(n2 + 1, dtype=bool)
    grow[touching] = True
    grow[0] = False
    bg |= grow[labels2]

    # 오른쪽 아래 구석의 생성기 워터마크(반짝 별)도 지운다
    bg[int(h * 0.8):, int(w * 0.95):] = True

    # 배경 사이에 홀로 남은 작은 무채색 조각(밝은 체크무늬 칸 찌꺼기)도 지운다
    labels3, n3 = ndimage.label(~bg)
    for i, sl in enumerate(ndimage.find_objects(labels3), start=1):
        part = labels3[sl] == i
        if part.sum() < MIN_AREA:
            px = img[sl][part]
            if (px.max(axis=1) - px.min(axis=1)).mean() <= 6 and px.min(axis=1).mean() >= 180:
                bg[sl][part] = True

    # 경계의 체크무늬 번짐을 1px 먹고 부드럽게
    bg = ndimage.binary_dilation(bg, iterations=1)
    alpha = Image.fromarray(np.where(bg, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8))

    out = Image.fromarray(img.astype(np.uint8)).convert('RGBA')
    out.putalpha(alpha)
    bbox = out.getchannel('A').point(lambda v: 255 if v > 16 else 0).getbbox()
    out = out.crop(bbox)
    out.save(OUT)
    print('saved', OUT, out.size)


if __name__ == '__main__':
    main()
