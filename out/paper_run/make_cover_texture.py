# -*- coding: utf-8 -*-
# cover_card.bmp: 封面/书脊专用平滑厚卡纸。
# 几乎无颗粒（区别于 cardboard.bmp 的明显纸纹斑点），
# 只留极淡的竖向纸纤维，靠固有色 tint 染成封面深棕或书脊纯白。
import random
from PIL import Image, ImageDraw

random.seed(20261225)          # 固定种子：每次生成都一样，不会重随机
W = H = 1024
base = (247, 245, 241)
d = ImageDraw.Draw(im := Image.new('RGB', (W, H), base))

# 极淡竖向纤维：±1~2 级的明度差，肉眼几乎只见"很平的纸"
for _ in range(220):
    x = random.randint(0, W - 1)
    y0 = random.randint(0, H - 40)
    seg = random.randint(40, 160)
    dv = random.choice((-2, -1, 1, 2))
    c = tuple(max(0, min(255, ch + dv)) for ch in base)
    d.line([(x, y0), (x, y0 + seg)], fill=c, width=1)

# 横向极淡帘纹（laid paper 的痕迹），间隔 7px，±1 级
for y in range(0, H, 7):
    dv = random.choice((-1, 1))
    c = tuple(max(0, min(255, ch + dv)) for ch in base)
    d.line([(0, y), (W, y)], fill=c, width=1)

im.save(r'C:/Users/Anna/source/repos/personal/Graph/final_project/textures/cover_card.bmp')
print('cover_card.bmp written')
