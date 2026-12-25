# M1 手绘色块贴图：球场（黄绿）与跑道（砖红）
# 配方遵守 papercraft 风格规范：柔和纸色底 + 低频噪声 + posterize 打散纯色，
# 大块马克笔色斑，绝无写实噪点。输出 24 位 BMP（loadBMPTexture 兼容）。
import os, math, random, shutil
from PIL import Image, ImageDraw, ImageMath, ImageChops, ImageOps, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
DEMO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(DEMO, "paper_textures")
RUNTIME = os.path.join(DEMO, "textures")
S = 512


def noise(cells, seed):
    """无缝平滑噪声：低分辨率随机图 3x3 平铺后双三次放大，裁中间一块"""
    rnd = random.Random(seed)
    small = Image.new("F", (cells, cells))
    small.putdata([rnd.random() for _ in range(cells * cells)])
    big = Image.new("F", (cells * 3, cells * 3))
    for i in range(3):
        for j in range(3):
            big.paste(small, (i * cells, j * cells))
    k = S // cells
    up = big.resize((cells * 3 * k, cells * 3 * k), Image.BICUBIC)
    return up.crop((S, S, S + S, S + S))


def paper(base, layers):
    """base: (r,g,b)；layers: [(格数, 种子, 强度)] → 亮度起伏的纸面底色"""
    ns = [noise(cells, seed) for cells, seed, _ in layers]
    amps = [amp for _, _, amp in layers]

    def modulation(args):
        return 1.0 + sum((args["n%d" % i] - 0.5) * amps[i] for i in range(len(amps)))

    kw = {"n%d" % i: v for i, v in enumerate(ns)}
    m = ImageMath.lambda_eval(modulation, **kw).convert("F")
    # 用亮度系数乘 base（与 make_paper_textures.paper 同思路）
    im = Image.new("RGB", (S, S))
    px = m.load()
    im_px = im.load()
    for y in range(S):
        for x in range(S):
            f = px[x, y]
            im_px[x, y] = tuple(max(0, min(255, int(base[c] * f))) for c in range(3))
    return im


def wrap(dot):
    """把多边形画笔的每个顶点环绕到画布内，保证平铺无缝"""
    def f(pts, **kw):
        return dot([(x % S, y % S) for (x, y) in pts], **kw)
    return f


def blobs(im, seed, shades, n, rmin, rmax, squish=0.6, blur=14, alpha=0.45):
    """叠马克笔色斑：先在 3x3 平铺画布上画（保证无缝），高斯模糊出柔边，
    再按 alpha 叠回原图——大色块晕染感，没有硬边"""
    rnd = random.Random(seed)
    ov = Image.new("RGB", (S * 3, S * 3), (127, 127, 127))
    d = ImageDraw.Draw(ov)
    for _ in range(n):
        x, y = rnd.uniform(0, S) + S, rnd.uniform(0, S) + S   # 画在中间一块，周围平铺保证接缝
        rx, ry = rnd.uniform(rmin, rmax), rnd.uniform(rmin, rmax) * squish
        a = rnd.uniform(0, math.pi)
        pts = []
        for t in range(12):
            th = 2 * math.pi * t / 12
            ex, ey = rx * math.cos(th), ry * math.sin(th)
            pts.append((x + ex * math.cos(a) - ey * math.sin(a),
                        y + ex * math.sin(a) + ey * math.cos(a)))
        d.polygon(pts, fill=rnd.choice(shades))
    ov = ov.filter(ImageFilter.GaussianBlur(blur)).crop((S, S, S + S, S + S))
    # 中灰(127)是中性色：亮斑按 alpha 提亮、暗斑按 alpha 压暗，柔合成晕染
    gray = Image.new("RGB", (S, S), (127, 127, 127))
    k = Image.new("RGB", (S, S), (int(255 * alpha),) * 3)
    pd = ImageChops.multiply(ImageChops.subtract(ov, gray), k)     # 亮斑贡献
    nd = ImageChops.multiply(ImageChops.subtract(gray, ov), k)     # 暗斑贡献
    return ImageChops.subtract(ImageChops.add(im, pd), nd)


def wavy_squiggles(im, seed, color, n, width, amp, alpha=210):
    """深色波浪曲线（树冠 squiggle 的放大版）：几条正弦叠加的波浪线，
    画在 3x3 平铺画布上裁中间一块，保证 x 方向平铺无缝"""
    rnd = random.Random(seed)
    ov = Image.new("RGBA", (S * 3, S * 3), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    for _ in range(n):
        y0 = rnd.uniform(0, S) + S
        ph = rnd.uniform(0, 2 * math.pi)
        f1, f2 = rnd.choice([(2, 5), (3, 7), (2, 9)])
        a1 = amp * rnd.uniform(0.6, 1.3)
        a2 = amp * rnd.uniform(0.2, 0.5)
        pts = []
        for x in range(0, S * 3 + 16, 16):
            y = y0 + a1 * math.sin(x * f1 * math.pi / S + ph) \
                    + a2 * math.sin(x * f2 * math.pi / S + ph * 2.0)
            pts.append((x, y))
        d.line(pts, fill=color + (alpha,), width=width, joint="curve")
    ov = ov.crop((S, S, S + S, S + S))
    return Image.alpha_composite(im.convert("RGBA"), ov).convert("RGB")


def field():
    """球场：青绿/深绿相间的水彩条纹（割草纹的手绘版）——
    条纹边界是不完全直的波浪（两个整周期正弦叠加，x 方向平铺无缝），
    深绿条纹半透明透出青绿底 wash（水彩透底），边界颜料淤积成深边；
    整体像用水彩一笔一笔刷出来的，不平整、不完全直"""
    im = paper((140, 214, 146), [(3, 101, 0.05), (6, 104, 0.04)])
    ov = Image.new("RGBA", (S * 3, S * 3), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    BAND = 64                      # 2.5 米一条（512px = 20m，整周期无缝）
    DARK = (58, 140, 72)           # 深绿条纹
    POOL = (40, 108, 54)           # 边界颜料淤积色

    def band_edge(y0, seed2, amp):
        """不完全直的条纹边界：两个整周期正弦叠加（频率取整数，
        画布宽 3S 也整周期，平铺无缝）"""
        r2 = random.Random(seed2)
        ph1, ph2 = r2.uniform(0, 6.28), r2.uniform(0, 6.28)
        k1, k2 = r2.choice([(1, 4), (2, 7), (1, 9)])
        a1 = amp * r2.uniform(0.7, 1.2)
        a2 = amp * r2.uniform(0.25, 0.5)
        pts = []
        for x in range(0, S * 3 + 16, 16):
            yy = y0 + a1 * math.sin(x * 6.2832 * k1 / S + ph1) \
                     + a2 * math.sin(x * 6.2832 * k2 / S + ph2)
            pts.append((x, yy))
        return pts

    y = -2 * BAND
    i = 0
    while y < S * 3 + 2 * BAND:
        if i % 2 == 1:
            top = band_edge(y, 200 + i, 4)
            bot = band_edge(y + BAND, 300 + i, 4)
            d.polygon(top + bot[::-1], fill=DARK + (150,))
            d.line(top, fill=POOL + (130,), width=7, joint="curve")
            d.line(bot, fill=POOL + (130,), width=7, joint="curve")
        y += BAND
        i += 1
    ov = ov.filter(ImageFilter.GaussianBlur(1.6)).transpose(Image.ROTATE_90) \
          .crop((S, S, S + S, S + S))
    im = Image.alpha_composite(im.convert("RGBA"), ov).convert("RGB")
    return ImageOps.posterize(im, 8)


def track():
    """跑道：纯砖红哑光卡纸平涂 + 少量大块深浅红笔触。
    去掉全部高频噪声——近看是均匀的红卡纸，不是颗粒地毯"""
    im = paper((190, 84, 66), [(3, 111, 0.04), (6, 114, 0.03)])
    shades = [(168, 70, 54), (178, 78, 60), (204, 98, 76), (216, 108, 84)]
    im = blobs(im, 114, shades, 18, 50, 120, squish=0.65, blur=28, alpha=0.32)
    return ImageOps.posterize(im, 8)


def track_line():
    """分道线：干净连续的米白细纸带（贴图上下不满铺，撕边只有极轻微起伏），
    512 宽横幅，v 占满——远看是连续实线，近看有轻微手绘宽窄变化"""
    S2 = 512
    W2, H2 = S2, 64
    im = Image.new("RGBA", (W2, H2), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    rnd = random.Random(61)
    # 纸带主体：中心在 32，宽 ~50px（占 78%，卡通粗线），宽度沿长度
    # 起伏加大（手绘感：低频摆动 + 随机抖动）
    top, bot = [], []
    for x in range(0, W2 + 8, 8):
        wob = 3.2 * math.sin(x * 0.045) + rnd.uniform(-2.0, 2.0)
        top.append((x, 32 - 25 + wob))
        bot.append((x, 32 + 25 + wob * 0.8))
    d.polygon(top + bot[::-1], fill=(247, 243, 232, 255))
    im = im.filter(ImageFilter.GaussianBlur(0.6))
    # 轻微纸纹亮度起伏（低频，不做白点）
    n = noise(8, 71)
    im_px = im.load()
    npx = n.load()
    for y in range(H2):
        for x in range(W2):
            r, g, b, a = im_px[x, y]
            if a:
                f = 0.94 + (npx[x % S, y % S] - 0.5) * 0.08
                im_px[x, y] = (int(r * f), int(g * f), int(b * f), a)
    return im


made = {"field_paper.bmp": field(), "track_paper.bmp": track()}
os.makedirs(OUT, exist_ok=True)
os.makedirs(RUNTIME, exist_ok=True)
for name, im in made.items():
    im.save(os.path.join(OUT, name))
    shutil.copy(os.path.join(OUT, name), os.path.join(RUNTIME, name))
    im.save(os.path.join(OUT, "_preview_" + name.replace(".bmp", ".png")))
print("m1 textures done:", list(made))

# 分道线贴图（横幅 512x64 RGBA）
tl = track_line()
for pth in (os.path.join(OUT, "track_line.bmp"), os.path.join(RUNTIME, "track_line.bmp")):
    tl.save(pth)
tl.save(os.path.join(OUT, "_preview_track_line.png"))
print("track_line.bmp done")
