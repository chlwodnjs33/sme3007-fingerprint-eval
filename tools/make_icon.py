"""FpEval 아이콘(eval/gui/FpEval.ico)을 만든다: 남색 둥근 사각형 위에 지문 융선 모양의 호.

    python tools/make_icon.py
"""
import math
import os

from PIL import Image, ImageDraw

SIZE = 1024  # 크게 그린 뒤 줄여서 계단 현상을 없앤다
NAVY = (22, 35, 61, 255)       # GUI 사이드바 색 (#16233d)
BLUE = (91, 141, 239, 255)     # GUI 강조 색 (#5b8def)
WHITE = (255, 255, 255, 255)


def draw(size: int) -> Image.Image:
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    s = size / 1024
    d.rounded_rectangle([40 * s, 40 * s, 984 * s, 984 * s], radius=200 * s, fill=NAVY)

    # 지문 융선: 손가락 끝 모양 안에 중심이 같은 타원 호를 그리고, 호마다 끊긴 곳(특징점)을 둔다
    ridges = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    r = ImageDraw.Draw(ridges)
    cx, cy = 512 * s, 540 * s
    width = int(34 * s)
    gaps = [None, (60, 120), (300, 330), (20, 50), (230, 260), (110, 140), (330, 350)]
    for i, gap in enumerate(gaps):
        rx, ry = (40 + i * 62) * s, (70 + i * 66) * s
        box = [cx - rx, cy - ry, cx + rx, cy + ry]
        color = BLUE if i == 2 else WHITE
        if gap is None:
            r.arc(box, start=0, end=360, fill=color, width=width)
        else:
            r.arc(box, start=gap[1], end=gap[0] + 360, fill=color, width=width)

    # 손가락 끝 모양(위는 둥글고 아래는 평평)으로 잘라 낸다
    mask = Image.new("L", (size, size), 0)
    m = ImageDraw.Draw(mask)
    m.ellipse([180 * s, 130 * s, 844 * s, 980 * s], fill=255)
    m.rectangle([0, 860 * s, size, size], fill=0)
    img.paste(ridges, (0, 0), Image.composite(ridges, Image.new("RGBA", (size, size)), mask))
    return img


def main() -> None:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = os.path.join(root, "eval", "gui", "FpEval.ico")
    big = draw(SIZE)
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    big.resize((256, 256), Image.LANCZOS).save(out, sizes=[(n, n) for n in sizes])
    print("wrote", out)


if __name__ == "__main__":
    main()
