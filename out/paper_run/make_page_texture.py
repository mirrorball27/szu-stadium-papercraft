# 书页顶面贴图：干净暖米白 + 极淡手绘元素（波浪线草地 / 少量等高线 / 圆点 / 虚线）。
# 贴图会乘进物体固有色：底色接近纯白（不改变页色），线条只压暗 5%~8%——
# 远看几乎察觉不到，凑近才像绘本页面上印的浅浅铅笔画。
# 这版刻意多留白：手绘元素总量减半、彼此离得远，
# 让人一眼记得"这是一本摊开的书页"，草地只是页面上画出来的插画。
# 平铺无缝：波浪线用整数周期保证左右接缝对齐，短笔触/圆点离边缘留距弱化接缝。
import math, os, random
from PIL import Image, ImageDraw

W = H = 512
im = Image.new("RGB", (W, H), (252, 248, 238))
d = ImageDraw.Draw(im)
random.seed(7)
line_col = (241, 234, 220)   # 波浪等高线（压暗 ~4%）
dot_col  = (238, 230, 214)   # 圆点与虚线（压暗 ~5%）
grass_col = (194, 207, 156)  # 草地波浪线（压暗 ~15%；场景里 whiten 会拉白一档，
                             # 落到页面上正好是"淡淡的铅笔草绿"）

# 草地：一小簇一小簇的波浪短线，像小朋友用铅笔排线画的草坪。
# 每簇 = 4~7 条 2 整数周期的正弦短笔触，笔触彼此错开、微微重叠。
# 笔触 3px、簇做得比较大（贴图上一簇 90~200px 宽），
# 才能在中距离也读出"页面上画着草地"；簇与簇之间仍留大片空白。
# 整簇缩在离边 26px 以内，不碰接缝。
MARGIN = 26
def grass_patch(cx, cy, pw, ph):
    n = random.randint(4, 7)
    for j in range(n):
        y0 = cy - ph / 2 + ph * (j + 0.5) / n + random.randint(-4, 4)
        x0 = cx - pw / 2 + random.randint(-8, 8)
        wseg = pw * random.uniform(0.62, 1.0)
        amp = random.uniform(3.5, 7.0)
        per = random.choice([1, 2])
        ph0 = random.random() * 6.28
        pts = []
        for x in range(int(x0), int(x0 + wseg) + 1, 4):
            pts.append((x, y0 + amp * math.sin(2 * math.pi * per * (x - x0) / wseg + ph0)))
        d.line(pts, fill=grass_col, width=4)

for i in range(12):
    pw = random.randint(110, 240)
    ph = random.randint(36, 76)
    cx = random.randint(MARGIN + pw // 2, W - MARGIN - pw // 2)
    cy = random.randint(MARGIN + ph // 2, H - MARGIN - ph // 2)
    grass_patch(cx, cy, pw, ph)

# 手绘等高线：减到 4 条（原来 6 条），振幅不变——页面大部分地方是干净的纸面
for i in range(4):
    y0 = 60 + i * 128 + random.randint(-16, 16)
    amp = random.randint(6, 12)
    per = random.choice([1, 2])
    ph = random.random() * 6.28
    pts = []
    for x in range(0, W + 8, 8):
        y = y0 + amp * math.sin(2 * math.pi * per * x / W + ph)
        pts.append((x, y))
    d.line(pts, fill=line_col, width=2)

# 小圆点：地图上的"地点"标记（10 个 → 4 个，散得更开）
for i in range(4):
    x, y = random.randint(34, W - 34), random.randint(34, H - 34)
    r = random.randint(4, 8)
    d.ellipse([x - r, y - r, x + r, y + r], outline=dot_col, width=2)

# 极淡虚线："路线"（3 条 → 1 条，短一些）
x0, y0 = random.randint(60, W - 60), random.randint(60, H - 60)
x1, y1 = x0 + random.randint(-160, 160), y0 + random.randint(-160, 160)
x1, y1 = max(34, min(W - 34, x1)), max(34, min(H - 34, y1))
steps = 28
for s in range(steps):
    if s % 2 == 0:
        t0, t1 = s / steps, (s + 0.5) / steps
        d.line([(x0 + (x1 - x0) * t0, y0 + (y1 - y0) * t0),
                (x0 + (x1 - x0) * t1, y0 + (y1 - y0) * t1)], fill=dot_col, width=2)

out = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                   "textures", "page_map.bmp")
im.save(out)
print("saved", out)
