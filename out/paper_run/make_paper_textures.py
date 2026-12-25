# 生成纸雕风格的贴图（无缝平铺），输出到 demo/paper_textures/
# 思路：每种贴图 = 一个柔和的纸色底 + 几层大小不同的纸面起伏 + 很淡的"印刷"笔触
# 用法：python make_paper_textures.py
import os
import random, random, math, shutil
from PIL import Image, ImageDraw, ImageMath, ImageChops, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
DEMO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(DEMO, "paper_textures")
SRC = os.path.join(DEMO, "textures")
os.makedirs(OUT, exist_ok=True)
S = 512


def noise(cells, seed):
    """无缝的平滑噪声：低分辨率随机图放大 3x3 再双三次插值，裁中间一块"""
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
    """base: (r,g,b)；layers: [(格数, 种子, 强度)]，强度是相对亮度的起伏比例"""
    ns = [noise(cells, seed) for cells, seed, _ in layers]
    amps = [amp for _, _, amp in layers]

    def modulation(args):                       # 各层噪声减 0.5 后按强度相加，得到约 1.0 的亮度系数
        return 1.0 + sum((args["n%d" % i] - 0.5) * amps[i] for i in range(len(amps)))

    kw = {"n%d" % i: v for i, v in enumerate(ns)}
    m = ImageMath.lambda_eval(modulation, **kw).convert("F")
    chans = []
    for c in base:
        chans.append(ImageMath.lambda_eval(lambda args: min(255.0, float(c) * args["m"]), m=m).convert("L"))
    return Image.merge("RGB", chans)


def shift(p, dx, dy):
    """把一个点（或一组点）整体平移"""
    if isinstance(p[0], (tuple, list)):
        return [shift(q, dx, dy) for q in p]
    if len(p) == 4:                             # 外接框 (x0, y0, x1, y1)
        return (p[0] + dx, p[1] + dy, p[2] + dx, p[3] + dy)
    return (p[0] + dx, p[1] + dy)


def wrap(dot):
    """在 9 个平移位置各画一次，让笔触越过边界时也能无缝拼接"""
    def fn(*pts, **k):
        for dx in (-S, 0, S):
            for dy in (-S, 0, S):
                dot(*[shift(p, dx, dy) for p in pts], **k)
    return fn


def grass():
    im = paper((148, 184, 102), [(3, 1, 0.10), (14, 2, 0.07), (128, 3, 0.05)])
    d = ImageDraw.Draw(im)
    rnd = random.Random(7)
    dot = wrap(d.line)
    dark, light = (124, 166, 92), (184, 216, 144)
    for _ in range(1500):                       # 印上去的小草叶
        x, y = rnd.uniform(0, S), rnd.uniform(0, S)
        h, lean = rnd.uniform(3, 7), rnd.uniform(-2, 2)
        dot([(x, y), (x + lean, y - h)], fill=rnd.choice((dark, light)), width=1)
    dot = wrap(d.ellipse)
    for _ in range(46):                         # 零星的小花点
        x, y = rnd.uniform(0, S), rnd.uniform(0, S)
        r = rnd.uniform(1.2, 2.0)
        dot((x - r, y - r, x + r, y + r), fill=rnd.choice(((250, 242, 218), (247, 222, 160), (246, 214, 212))))
    return im


def track():
    return paper((212, 112, 92), [(3, 11, 0.07), (16, 12, 0.04), (256, 13, 0.06)])


def leaf():
    im = paper((170, 199, 130), [(3, 21, 0.09), (20, 22, 0.06)])
    d = ImageDraw.Draw(im)
    rnd = random.Random(23)
    dot = wrap(d.polygon)
    shades = [(150, 182, 110), (156, 188, 116), (190, 214, 150), (198, 220, 158)]
    for _ in range(620):                        # 印在纸上的叶片，对比很低
        x, y = rnd.uniform(0, S), rnd.uniform(0, S)
        w, h, a = rnd.uniform(3, 6), rnd.uniform(7, 13), rnd.uniform(0, math.pi)
        pts = []
        for t in range(8):
            th = 2 * math.pi * t / 8
            ex, ey = w * math.cos(th), h * math.sin(th) * 0.5
            pts.append((x + ex * math.cos(a) - ey * math.sin(a), y + ex * math.sin(a) + ey * math.cos(a)))
        dot(pts, fill=rnd.choice(shades))
    return im


def wood():
    im = paper((196, 154, 120), [(3, 31, 0.07), (64, 32, 0.04)])
    d = ImageDraw.Draw(im)
    rnd = random.Random(33)
    dot = wrap(d.line)
    for _ in range(70):                         # 竖向的纸纤维
        x = rnd.uniform(0, S)
        y0, y1 = rnd.uniform(0, S), rnd.uniform(0, S)
        c = rnd.choice(((176, 134, 102), (214, 174, 140)))
        dot([(x, y0), (x + rnd.uniform(-3, 3), y0 + rnd.uniform(40, 160))], fill=c, width=1)
    return im


def stone():
    return paper((228, 216, 196), [(3, 41, 0.07), (24, 42, 0.04), (128, 43, 0.035)])


def fabric():
    im = paper((248, 243, 234), [(3, 51, 0.04), (128, 52, 0.03)])
    d = ImageDraw.Draw(im)
    line = wrap(d.line)
    for i in range(0, S, 10):                   # 很淡的织纹
        line([(i, 0), (i, S)], fill=(238, 232, 222), width=1)
        line([(0, i), (S, i)], fill=(252, 249, 243), width=1)
    return im


made = {"grass.bmp": grass(), "track.bmp": track(), "foliage.bmp": leaf(),
        "lawn.bmp": leaf(), "wood.bmp": wood(), "stone.bmp": stone(),
        "fabric.bmp": fabric(), "plaster.bmp": stone(), "seat.bmp": fabric()}
for name in sorted(os.listdir(SRC)):
    src = os.path.join(SRC, name)
    dst = os.path.join(OUT, name)
    if name in made:
        made[name].save(dst)
    elif not os.path.exists(dst):
        shutil.copy(src, dst)
for name, im in made.items():
    im.save(os.path.join(OUT, "_preview_" + name.replace(".bmp", ".png")))
print("done:", sorted(os.listdir(OUT)))

# ============================================================
#  剪纸树贴图：整棵树（树干+树冠）画成带 alpha 的剪影，
#  贴到两片交叉的竖直纸板上（立体贺卡的做法）。
#  边缘三层：深色割线 → 白纸芯细线 → 固有色填充
# ============================================================
def save_bmp32_tree(im, path):
    """手工写 32 位 BI_RGB BMP：PIL 存 BMP 会丢 alpha，而游戏的加载器
    按第 4 个字节读透明度，所以必须自己写文件头"""
    import struct
    w, h = im.size
    rgba = im.convert("RGBA").tobytes()
    rowsz = w * 4
    datasz = rowsz * h
    hdr = struct.pack("<2sIHHIIiiHHIIiiII", b"BM", 54 + datasz, 0, 0, 54, 40,
                      w, h, 1, 32, 0, datasz, 2835, 2835, 0, 0)
    px = bytearray(54 + datasz)
    px[:54] = hdr
    for yy in range(h):
        row = bytearray(rgba[(h - 1 - yy) * rowsz:(h - yy) * rowsz])  # 底行优先
        for x in range(w):                                            # RGBA→BGRA
            i = x * 4
            row[i], row[i + 2] = row[i + 2], row[i]
        px[54 + yy * rowsz:54 + (yy + 1) * rowsz] = row
    open(path, "wb").write(px)

def tree_card(kind, path):
    """重做版：参考立体贺卡纸树的照片——
    1) 云朵形树冠：一圈圆叠出扇贝波浪边（不再是一整块椭圆"墓碑"）
    2) 瘦长树干：占卡片下 1/3，上端插进树冠里，只露棕色一段
    3) 中缝折痕：整卡水平亮度从中间向两边变暗，模拟对折纸的立体感
    4) 冠内细节：深绿波浪线 + 深浅斑块，像手绘的剪纸成品
    边缘仍是三层：深色割线 → 白纸芯 → 固有色"""
    import math
    S = 512
    cx = S // 2
    dark = (58, 66, 46)          # 深色割线（剪纸压痕）
    white = (250, 246, 236)      # 白纸芯
    trunk_c = (112, 80, 54)      # 树干棕
    trunk_d = (70, 50, 36)       # 树干割边
    leaf = (124, 172, 88)        # 叶色（比旧版更饱和）

    if kind == "broad":
        # 云朵形阔叶冠：主球 + 一圈小球叠出波浪边
        crown = [(cx, 205, 118), (168, 258, 70), (348, 252, 72),
                 (188, 138, 68), (330, 142, 66), (cx, 112, 62),
                 (140, 196, 52), (376, 192, 50)]
        trunk_top = 300
    elif kind == "pine":
        # 塔形松柏：三层越往上越窄，每层是扁云朵
        crown = [(cx, 120, 92), (cx, 232, 116), (cx, 336, 130),
                 (150, 240, 58), (362, 236, 58), (166, 132, 52), (350, 130, 52)]
        trunk_top = 430
    else:  # poplar 高瘦杨树
        crown = [(cx, 118, 62), (cx, 205, 80), (cx, 295, 82), (cx, 382, 68),
                 (208, 250, 52), (306, 246, 52)]
        trunk_top = 430

    col = Image.new("RGB", (S, S), (120, 150, 90))
    al = Image.new("L", (S, S), 0)
    dc = ImageDraw.Draw(col)
    da = ImageDraw.Draw(al)

    def blobs(off):
        """off>0 外扩：画割线层/纸芯层/填充层，树冠 + 树干一起"""
        for (bx, by, r) in crown:
            box = [(bx - r - off, by - r - off), (bx + r + off, by + r + off)]
            dc.ellipse(box, fill=fill_c[0]); da.ellipse(box, fill=255)
        # 树干：略微收腰的长梯形，上端插进树冠
        tw0, tw1 = 30, 20
        pts = [(cx - tw0, S - 6), (cx - tw1, trunk_top + off),
               (cx + tw1, trunk_top + off), (cx + tw0, S - 6)]
        dc.polygon(pts, fill=fill_c[0]); da.polygon(pts, fill=255)

    fill_c = [dark];   blobs(9)      # 最外：深色割线
    fill_c = [white];  blobs(4)      # 中间：白纸芯细线
    fill_c = [leaf];   blobs(0)      # 里面：叶色填充

    # 树干固有色 + 深色割边盖回去
    dc.polygon([(cx - 26, S - 6), (cx - 18, trunk_top), (cx + 18, trunk_top), (cx + 26, S - 6)],
               fill=trunk_c)
    dc.line([(cx - 26, S - 6), (cx - 18, trunk_top)], fill=trunk_d, width=4)
    dc.line([(cx + 26, S - 6), (cx + 18, trunk_top)], fill=trunk_d, width=4)

    # 冠内水彩斑块：深浅两档，让叶色不平
    rnd2 = random.Random(7)
    top = min(b[1] - b[2] for b in crown)
    for k in range(110):
        bx = rnd2.randint(cx - 190, cx + 190)
        by = rnd2.randint(max(60, top), trunk_top + 20)
        rr = rnd2.randint(10, 38)
        shade = rnd2.choice([(104, 150, 70), (146, 192, 106), (114, 160, 78), (158, 200, 118)])
        dc.ellipse([(bx - rr, by - rr // 2), (bx + rr, by + rr // 2)], fill=shade)

    # 手绘波浪线（参考照片里树冠上的墨线）
    for k in range(4):
        bx = cx + rnd2.randint(-110, 110)
        by = 170 + k * 38
        pts = []
        for t in range(0, 26, 2):
            pts.append((bx + t * 4, by + (6 if t % 8 < 4 else -6)))
        dc.line(pts, fill=(70, 112, 54), width=3)

    # 中缝折痕：中间亮、两边暗（对折纸被光打亮的样子）。
    # 纯 PIL 实现：一条水平渐变带，整图相乘（环境里没有 numpy）
    gradL = Image.new("L", (S, 1))
    _gd = ImageDraw.Draw(gradL)
    for x in range(S):
        f = 1.0 - 0.18 * (abs(x - cx) / float(cx)) ** 1.5
        _gd.point((x, 0), fill=int(255 * f))
    col = ImageChops.multiply(col, gradL.resize((S, S)).convert("RGB"))

    # 透明区的 RGB 填成深草绿：远处 mipmap 把整板压扁采样时，
    # 平均色接近草地/纸板侧面阴影，不会出现亮绿细线或发白鬼影
    inv = ImageOps.invert(al)
    col.paste(Image.new("RGB", (S, S), (40, 52, 30)), (0, 0), inv)
    out = col.convert("RGBA")
    out.putalpha(al)
    save_bmp32_tree(out, path)
    print("tree card:", kind, path)

tree_card("broad", os.path.join(OUT, "tree_broad.bmp"))
tree_card("pine",  os.path.join(OUT, "tree_pine.bmp"))
tree_card("poplar", os.path.join(OUT, "tree_poplar.bmp"))


def tree_top(path):
    """顶视树冠纸片：水平纸板用。俯瞰时交叉竖纸板只剩一条线，
    补一片水平剪纸让俯视图里树冠仍是完整的一片纸（云朵边）"""
    import struct
    S = 256
    cx = S // 2
    im = Image.new("RGB", (S, S), (0, 0, 0))
    d = ImageDraw.Draw(im)
    al = Image.new("L", (S, S), 0)
    da = ImageDraw.Draw(al)
    dark = (58, 66, 46)
    white = (250, 246, 236)
    leaf = (124, 172, 88)
    # 一圈圆叠出云朵形（不再是正圆）
    rings = [(cx, cx, 92), (cx - 62, cx - 40, 44), (cx + 60, cx - 44, 44),
             (cx - 66, cx + 42, 42), (cx + 64, cx + 40, 42), (cx, cx - 78, 42), (cx, cx + 78, 42)]
    def ring(off, fillc, target_a=None):
        for (bx, by, r) in rings:
            box = [(bx - r - off, by - r - off), (bx + r + off, by + r + off)]
            d.ellipse(box, fill=fillc)
            (target_a or da).ellipse(box, fill=255)
    ring(9, dark); ring(4, white); ring(0, leaf)
    rnd3 = random.Random(11)
    for k in range(70):
        bx = rnd3.randint(cx - 80, cx + 80); by = rnd3.randint(cx - 80, cx + 80)
        rr = rnd3.randint(10, 34)
        shade = rnd3.choice([(106, 152, 72), (148, 194, 108), (128, 176, 92)])
        d.ellipse([(bx - rr, by - rr), (bx + rr, by + rr)], fill=shade)
    gradL = Image.new("L", (S, 1))
    _gd = ImageDraw.Draw(gradL)
    for x in range(S):
        f = 1.0 - 0.18 * (abs(x - cx) / float(cx)) ** 1.5
        _gd.point((x, 0), fill=int(255 * f))
    im = ImageChops.multiply(im, gradL.resize((S, S)).convert("RGB"))
    inv = ImageOps.invert(al)
    im.paste(Image.new("RGB", (S, S), (40, 52, 30)), (0, 0), inv)
    out = im.convert("RGBA")
    out.putalpha(al)
    save_bmp32_tree(out, path)
    print("tree top:", path)

tree_top(os.path.join(OUT, "tree_top.bmp"))

# ============================================================
#  白线纸带贴图：把撕口、纸芯、描边直接"画"在贴图里
#  - u 横跨纸条宽度；v 沿条方向 1 米一格，波形用整周期格点 → 无缝平铺
#  - 两条长边 = 撕出来的波浪毛边（低频波 + 撕齿 + 纤维，两边相位独立）
#  - 撕口内侧：白纸芯亮带 → 一条淡描边（手工剪纸描线的感觉）
#  - 内部：暖白水彩底 + 大块明暗/冷暖晕染 + 细颗粒
# ============================================================
def line_tape(path):
    W, H = 192, 384

    def pnoise(cells, seed):
        """v 方向整周期的一维值噪声（首尾相接，平铺无缝）"""
        r = random.Random(seed)
        lat = [r.random() for _ in range(cells)]
        arr = []
        for y in range(H):
            t = y / H * cells
            i = int(t); f = t - i
            a = lat[i % cells]; b = lat[(i + 1) % cells]
            s = f * f * (3 - 2 * f)
            arr.append(a + (b - a) * s)
        return arr

    def edge_wave(seed):
        """一条长边的撕口深度（占半宽的比例）：四层波形叠加，永不为 0（纸条不断）"""
        n1 = pnoise(1, seed); n2 = pnoise(4, seed + 1)
        n3 = pnoise(12, seed + 2); n4 = pnoise(40, seed + 3)
        arr = []
        for y in range(H):
            d = 0.10 + 0.10 * n1[y] + 0.09 * n2[y] + 0.07 * n3[y] + 0.05 * n4[y]
            arr.append(min(0.30, d))
        return arr

    eL = edge_wave(11)     # 左长边
    eR = edge_wave(77)     # 右长边（相位独立）

    def lat2d(cu, cv, seed):
        """2D 值噪声（v 方向周期 wrap），给内部水彩晕染用"""
        r = random.Random(seed)
        g = [[r.random() for _ in range(cv)] for _ in range(cu)]
        def smp(u01, v01):
            fu, fv = u01 * cu, v01 * cv
            iu, ju = int(fu) % cu, int(fv) % cv
            du, dv = fu - int(fu), fv - int(fv)
            su = du * du * (3 - 2 * du); sv = dv * dv * (3 - 2 * dv)
            a = g[iu][ju]; b = g[(iu + 1) % cu][ju]
            c = g[iu][(ju + 1) % cv]; d = g[(iu + 1) % cu][(ju + 1) % cv]
            return (a * (1 - su) + b * su) * (1 - sv) + (c * (1 - su) + d * su) * sv
        return smp

    wc  = lat2d(3, 8, 5)     # 约 12cm 一片的明暗晕染
    wc2 = lat2d(6, 16, 9)    # 冷暖偏色
    gr  = lat2d(24, 48, 13)  # 纸面细颗粒

    core   = (252, 250, 244)   # 撕口白纸芯（纸撕开后最亮的毛边）
    stroke = (154, 142, 128)   # 描边：撕口内侧的淡墨线，像剪纸描线
    base   = (247, 243, 231)   # 暖白水彩底
    clear  = (170, 164, 155)   # 透明区的填充色（mip 溢色兜底）

    im = Image.new("RGBA", (W, H), clear + (0,))
    px = im.load()
    for y in range(H):
        v01 = y / H
        wl = eL[y] * (W * 0.5)      # 左长边被撕掉的像素宽
        wr = eR[y] * (W * 0.5)
        for x in range(W):
            u01 = x / W
            dl = x - wl              # 距左撕口的距离（像素）
            dr = (W - wr) - x        # 距右撕口的距离
            d = min(dl, dr)
            if d < -0.5:
                continue             # 撕口外：完全透明
            a = 255 if d >= 0.5 else int(255 * (d + 0.5))
            m  = wc(u01, v01) - 0.5
            m2 = wc2(u01, v01) - 0.5
            g5 = (gr(u01, v01) - 0.5) * 10
            r_ = base[0] + m * 9 + m2 * 6 + g5
            g_ = base[1] + m * 9 + m2 * 2 + g5
            b_ = base[2] + m * 9 - m2 * 4 + g5
            sw = 3 + int(2 * wc(v01 * 0.13, v01))   # 描边宽 3~5px 微颤
            if d < sw + 2:           # 白纸芯带
                t = max(0.0, 1.0 - (d - 1.5) / 6.0)
                r_ = r_ * (1 - t) + core[0] * t
                g_ = g_ * (1 - t) + core[1] * t
                b_ = b_ * (1 - t) + core[2] * t
            if d < sw + 1.5:         # 描边墨线
                t = max(0.0, 1.0 - abs(d - sw * 0.5) / (sw * 0.5 + 0.8)) * 0.8
                r_ = r_ * (1 - t) + stroke[0] * t
                g_ = g_ * (1 - t) + stroke[1] * t
                b_ = b_ * (1 - t) + stroke[2] * t
            px[x, y] = (int(r_), int(g_), int(b_), a)
    save_bmp32_tree(im, path)
    im.save(os.path.join(OUT, "_preview_line_tape.png"))
    print("line_tape ->", path)

line_tape(os.path.join(SRC, "line_tape.bmp"))
shutil.copy(os.path.join(SRC, "line_tape.bmp"), os.path.join(OUT, "line_tape.bmp"))

# ============================================================
#  墙面/看台用的"手绘马克笔卡纸"贴图（无 alpha，靠 objectColor 染色）
#  - 近白底：任意固有色乘上去都保持明亮卡纸感
#  - 横向拉长的笔触深浅变化：u 方向低频、v 方向高频 → 沿墙长的横笔触
#  - 双向整周期格点，无缝平铺
# ============================================================
def wall_card(path):
    S = 256
    def lat2d(cu, cv, seed):
        r = random.Random(seed)
        g = [[r.random() for _ in range(cv)] for _ in range(cu)]
        def smp(u01, v01):
            fu, fv = u01 * cu, v01 * cv
            iu, ju = int(fu) % cu, int(fv) % cv
            du, dv = fu - int(fu), fv - int(fv)
            su = du * du * (3 - 2 * du); sv = dv * dv * (3 - 2 * dv)
            a = g[iu][ju]; b = g[(iu + 1) % cu][ju]
            c = g[iu][(ju + 1) % cv]; d = g[(iu + 1) % cu][(ju + 1) % cv]
            return (a * (1 - su) + b * su) * (1 - sv) + (c * (1 - su) + d * su) * sv
        return smp
    big  = lat2d(6, 20, 21)    # 大笔触：横着拉长的明暗带
    mid  = lat2d(14, 40, 22)   # 中等笔触
    fine = lat2d(40, 40, 23)   # 纸面细颗粒（各向同性）
    im = Image.new("RGB", (S, S), (255, 253, 249))
    px = im.load()
    for y in range(S):
        v = y / S
        for x in range(S):
            u = x / S
            d = (big(u, v) - 0.5) * 9 + (mid(u, v) - 0.5) * 7 + (fine(u, v) - 0.5) * 5
            px[x, y] = (min(255, max(0, int(255 + d))), min(255, max(0, int(253 + d))),
                        min(255, max(0, int(249 + d))))
    im.save(path)
    im.save(os.path.join(OUT, "_preview_wall_card.png"))
    print("wall_card ->", path)

wall_card(os.path.join(SRC, "wall_card.bmp"))
shutil.copy(os.path.join(SRC, "wall_card.bmp"), os.path.join(OUT, "wall_card.bmp"))

# ============================================================
#  看台折纸卡条印刷贴图 stand_bay（v38 看台纸板化的核心）：
#  一张贴图 = 一整段看台卡纸的"印刷面"。
#  u（0..1）= 卡纸整段宽度：两端印深色割线 + 白纸芯（剪切边），
#            中间是座位色块 + 彩点纸屑 + 手绘亮度微差
#  v（0..1）= 剖面弧长（与 Mesh.cpp makeFoldedCard 的展开一致）：
#    v0.000-0.129 前沿踢面（v0 是底缘割线，最底一行深色）
#    v0.129       第一道折痕：白纸芯亮线 + 折影
#    v0.129-0.695 座椅坡面：3 红排 → 白走道 → 3 蓝排 + 彩点
#    v0.695       第二道折痕：白纸芯亮线 + 折影
#    v0.695-1.000 后墙米白卡纸，最顶白纸芯 + 深色割线
#  剖面折点必须与 Scene.cpp 的 bayProfile / Mesh.cpp 的弧长算法一致！
#  （P0(0,0) P1(0.55,0) P2(1.75,2.10) P3(3.05,2.20)，总弧长 4.273）
# ============================================================
def stand_bay(path):
    W, H = 1024, 1024
    TOTAL_ARC = 0.55 + 2.6926 + 1.5075          # ≈ 4.75（与 Scene.cpp bayProfile 一致）
    def vy(meters):                              # 剖面弧长(米) → v 占比
        return meters / TOTAL_ARC
    def yv(v):                                   # v → PIL 像素行（PIL 底行 = v1）
        return int(round(v * (H - 1)))

    cut  = (60, 54, 46)        # 深色割线
    core = (250, 246, 236)     # 白纸芯
    riser= (181, 176, 166)     # 踢面：浅暖灰（垂直面比坡面暗一档）
    red  = (216, 96, 88)       # 砖红座位排
    walk = (234, 231, 222)     # 米白走道
    blue = (112, 140, 184)     # 雾霾蓝座位排
    back = (240, 236, 226)     # 后墙米白卡纸
    sepl = (86, 76, 64)        # 排间分割线
    conf = [(248, 244, 232), (246, 210, 112), (152, 188, 228),
            (228, 152, 142), (152, 206, 162)]   # 彩点纸屑色板

    im = Image.new("RGB", (W, H), (230, 226, 216))
    d = ImageDraw.Draw(im)

    # ---- 1) 剖面分段底色 ----
    v_riser0, v_fold1 = 0.0, vy(0.55)
    v_fold2, v_top    = vy(0.55 + 2.4189), 1.0
    d.rectangle([0, yv(v_riser0), W - 1, yv(v_fold1)], fill=riser)
    d.rectangle([0, yv(v_fold1), W - 1, yv(v_fold2)], fill=back)   # 坡面底色（后墙同色，行块再盖）
    d.rectangle([0, yv(v_fold2), W - 1, yv(1.0)], fill=back)

    # ---- 2) 座位排：每排一块色 + ±4% 手绘深浅差 + 排间分割线 ----
    rnd = random.Random(20261224)
    def band_rows(v0, v1, col, n):
        for k in range(n):
            a = v0 + (v1 - v0) * k / n
            b = v0 + (v1 - v0) * (k + 1) / n
            j = 1.0 + rnd.uniform(-0.04, 0.04)     # 每排手绘微差
            c = tuple(min(255, int(ch * j)) for ch in col)
            d.rectangle([34, yv(a), W - 34, yv(b)], fill=c)
            d.line([(34, yv(a)), (W - 34, yv(a))], fill=sepl, width=2)
    band_rows(v_fold1, vy(0.55 + 0.90), red, 3)          # 3 红排（每排 0.30m 弧长）
    band_rows(vy(0.55 + 0.90), vy(0.55 + 1.40), walk, 1) # 白走道 0.50m
    band_rows(vy(0.55 + 1.40), vy(0.55 + 2.30), blue, 3) # 3 蓝排

    # ---- 3) 彩点纸屑：红蓝排上密、走道上稀疏几粒 ----
    def confetti(v0, v1, n):
        for _ in range(n):
            cx = rnd.randint(44, W - 44)
            cy = yv(rnd.uniform(v0 + 0.006, v1 - 0.006))
            r = rnd.randint(4, 9)
            c = conf[rnd.randrange(len(conf))]
            j = rnd.uniform(0.85, 1.1)
            c = tuple(min(255, int(ch * j)) for ch in c)
            d.ellipse([cx - r, cy - int(r * 0.8), cx + r, cy + int(r * 0.8)], fill=c)
    confetti(v_fold1, vy(0.55 + 0.90), 130)
    confetti(vy(0.55 + 1.40), vy(0.55 + 2.30), 130)
    confetti(vy(0.55 + 0.90), vy(0.55 + 1.40), 10)

    # ---- 4) 两道折痕：白纸芯亮线（凸折受光）+ 下侧折影暗带 ----
    for vf in (v_fold1, v_fold2):
        d.rectangle([0, yv(vf - 0.004), W - 1, yv(vf + 0.004)], fill=core)   # 折棱亮线
        d.rectangle([0, yv(vf + 0.004), W - 1, yv(vf + 0.020)], fill=tuple(int(c * 0.82) for c in core))

    # ---- 5) 四条剪切边：u 两端 + v 底/顶，割线 + 纸芯 ----
    d.rectangle([0, 0, 10, H - 1], fill=cut); d.rectangle([11, 0, 34, H - 1], fill=core)
    d.rectangle([W - 11, 0, W - 1, H - 1], fill=cut); d.rectangle([W - 34, 0, W - 12, H - 1], fill=core)
    d.rectangle([0, 0, W - 1, 8], fill=cut)                              # 底缘（踢面脚）割线
    d.rectangle([0, H - 12, W - 1, H - 4], fill=core)                    # 顶缘纸芯
    d.rectangle([0, H - 5, W - 1, H - 1], fill=cut)                      # 顶缘割线

    # ---- 6) 手绘感：整列亮度微差（印在两批卡纸上的色差）+ 大块水彩斑驳 ----
    wob = Image.new("L", (W, 1))
    dw = ImageDraw.Draw(wob)
    ph = [rnd.uniform(0, 6.28) for _ in range(3)]
    for x in range(W):
        t = x / W
        f = 1.0 + 0.03 * (math.sin(t * 7.3 + ph[0]) + 0.6 * math.sin(t * 17.1 + ph[1])
                          + 0.35 * math.sin(t * 31.7 + ph[2])) / 1.95
        dw.point((x, 0), fill=max(0, min(255, int(255 * f))))
    im = ImageChops.multiply(im, wob.resize((W, H)).convert("RGB"))

    blotch = Image.new("L", (96, 96), 255)
    dbl = ImageDraw.Draw(blotch)
    for _ in range(26):
        bx, by, rr = rnd.randint(0, 95), rnd.randint(0, 95), rnd.randint(12, 34)
        g = rnd.randint(205, 245)                      # 205=压暗 2 成的软斑，255=不变
        dbl.ellipse([bx - rr, by - rr // 2, bx + rr, by + rr // 2], fill=g)
    im = ImageChops.multiply(im, blotch.resize((W, H)).convert("RGB"))

    out = im.convert("RGBA")
    out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_stand_bay.png"))
    print("stand_bay ->", path)

stand_bay(os.path.join(SRC, "stand_bay.bmp"))

# ============================================================
#  v44 叠纸带贴图家族（树的配方：平涂色斑 + 波浪勾线 + 三层套边，
#  只画马克笔+剪刀物理上能生产的东西，无渐变无高光无细节纹理）
# ============================================================

def _hwave(rnd, W, amp, k1, k2):
    """横向波形函数（频率取整数周期，横向平铺无缝）：返回 f(x)"""
    ph1, ph2 = rnd.uniform(0, 6.28), rnd.uniform(0, 6.28)
    def f(x):
        return amp * (0.65 * math.sin(x * 6.2832 * k1 / W + ph1)
                      + 0.35 * math.sin(x * 6.2832 * k2 / W + ph2))
    return f


def tier_band(base, path, name, style="tread"):
    """座带印刷面（树的贴图思路搬到看台）：
    u 沿弧平铺（踏面每 10m 重复一次），v=0 底缘 → 1 顶缘（PIL 底行 = v0）。
    配方 = 固有色平涂 + 大块深浅斑 + 手绘波浪勾线 + 折痕渐变，
    v=0 前缘烘"树的边"：深色割线 → 白纸芯带（剪纸切口的发白截面）。
    中心像素保持纯底色——弯带后皮固定采样 (0.5,0.5) 作纸芯色，
    套边只烘在底缘，不碰中心区。
    style="tread" 踏带（水平面）：横向波浪勾线；
    style="riser" 立带（竖直面）：垂直纤维条纹 + 底缘接触阴影"""
    W, H = 512, 256
    rnd = random.Random(hash(name) & 0xffff)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)

    dk = tuple(int(ch * 0.86) for ch in base)              # 斑块深档
    lt = tuple(min(255, int(ch * 1.09)) for ch in base)    # 斑块浅档

    # 大块深浅斑（树冠斑块语言：扁椭圆，横向 3 位移画保证无缝）
    for _ in range(46):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(20, H - 1), rnd.randint(18, 55)
        c = dk if rnd.random() < 0.5 else lt
        for dx in (-W, 0, W):
            d.ellipse([cx + dx - r, cy - r // 2, cx + dx + r, cy + r // 2], fill=c)

    if style == "dot":
        # 波点款（卡通包点卡纸）：稀疏彩色圆点，上下两条长边深色压边。
        # 圆点避开中心区（弯带后皮固定采样 (0.5,0.5) 作纸芯色）
        pal = [(226, 96, 90), (248, 194, 86), (98, 158, 206),
               (112, 178, 120), (234, 152, 176)]
        for _ in range(24):
            cx = rnd.randint(24, W - 25)
            cy = rnd.randint(30, H - 34)
            if abs(cx - W // 2) < 30 and abs(cy - H // 2) < 22:
                continue                                  # 让开中心纸芯采样点
            r = rnd.randint(8, 15)
            c = pal[rnd.randrange(len(pal))]
            dk = tuple(int(ch * 0.70) for ch in c)
            for dx in (-W, 0, W):
                d.ellipse([cx + dx - r, cy - r, cx + dx + r, cy + r],
                          fill=c, outline=dk, width=3)    # 卡通描边
        # 顶缘深色压边（低频波浪，横向平铺无缝）；底缘已有树的套边深割线
        topC = tuple(int(ch * 0.44) for ch in base)
        fT = _hwave(rnd, W, 2.0, 2, 6)
        for x in range(W):
            d.line([(x, 0), (x, 12 + int(fT(x)))], fill=topC)

    elif style == "tread":
        # 手绘波浪勾线（树冠墨线的放大版：宽 8px，低频摆动）
        sq = tuple(int(ch * 0.62) for ch in base)
        for _ in range(5):
            y0 = rnd.randint(30, H - 40)
            f1 = _hwave(rnd, W, rnd.uniform(3, 6),
                        rnd.choice([1, 2]), rnd.choice([5, 7, 9]))
            pts = [(x, int(y0 + f1(x))) for x in range(0, W + 8, 8)]
            for dx in (-W, 0, W):
                d.line([(px + dx, py) for (px, py) in pts],
                       fill=sq, width=8, joint="curve")
    else:
        # 立带：垂直纤维条纹（纸的帘纹）+ 极淡的横向折痕亮线
        fb = tuple(int(ch * 0.90) for ch in base)
        for _ in range(26):
            x0 = rnd.randint(0, W - 1)
            f1 = _hwave(rnd, W, rnd.uniform(1.5, 3.0),
                        rnd.choice([2, 3]), rnd.choice([6, 9]))
            d.line([(x0 + f1(y), y) for y in range(0, H, 4)],
                   fill=fb, width=rnd.choice([3, 4]), joint="curve")
        hl = tuple(min(255, int(ch * 1.06)) for ch in base)
        y0 = rnd.randint(H // 3, H // 2)
        f1 = _hwave(rnd, W, 2.0, 1, 5)
        d.line([(x, int(y0 + f1(x))) for x in range(0, W + 8, 8)],
               fill=hl, width=5, joint="curve")

    # 折痕渐变：顶缘（v=1）稍暗、底缘亮——纸带向外翻的背光面
    grad = Image.new("L", (1, H))
    gd = ImageDraw.Draw(grad)
    for y in range(H):
        t = y / (H - 1)                       # y=0 顶行 = v1
        gd.point((0, y), fill=int(255 * (1.0 - 0.10 * (1.0 - t) ** 1.3)))
    im = ImageChops.multiply(im, grad.resize((W, H)).convert("RGB"))
    d = ImageDraw.Draw(im)

    if style == "riser":
        # 立带底缘接触阴影（压在纸芯套边上方，插进踏带缝里的落影）
        f0 = _hwave(rnd, W, 2.5, 2, 7)
        for x in range(W):
            y0 = H - 36 + int(f0(x))
            for y in range(y0, H - 19):
                t = (y - y0) / max(1, (H - 19) - y0)
                f = 1.0 - 0.20 * t
                r_, g_, b_ = im.getpixel((x, y))
                d.point((x, y), fill=(int(r_ * f), int(g_ * f), int(b_ * f)))

    # v=0 前缘三层套边（树的边，同波形平行）：深割线 → 白纸芯 → 固有色
    cut = tuple(int(ch * 0.42) for ch in base)
    core = (250, 246, 236)
    fC = _hwave(rnd, W, 2.0, 3, 8)            # 割线/纸芯界面的波浪
    fW = _hwave(rnd, W, 2.5, 2, 6)            # 纸芯/固有色界面的波浪
    for x in range(W):
        yCut0 = min(H - 3, max(H - 9, H - 6 + int(fC(x))))
        yCore0 = min(yCut0 - 6, H - 20 + int(fW(x)))
        d.line([(x, yCut0), (x, H - 1)], fill=cut)
        d.line([(x, yCore0), (x, yCut0 - 1)], fill=core)

    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_%s.png" % name))
    print(name, "->", path)

tier_band((206, 92, 84), os.path.join(SRC, "tier_band_red.bmp"), "tier_band_red")
tier_band((116, 144, 188), os.path.join(SRC, "tier_band_blue.bmp"), "tier_band_blue")
tier_band((240, 236, 226), os.path.join(SRC, "tier_band_cream.bmp"), "tier_band_cream",
          style="dot")

def shell_wall(path):
    """外墙牛皮纸卡纸（树的贴图思路 + 牛皮纸配色）：
    瓦楞纸底色 + 横向瓦楞条纹；门洞 = 剪出来的洞——洞口一圈白纸芯 +
    手绘波浪墨线；顶缘割线下面垫白纸芯带；板缝是波浪手绘线。
    u 沿弧每 12m 重复（横向无缝），v 跨墙全高约 2.7m（PIL 顶行 = v1 墙顶）"""
    W, H = 1024, 256
    base = (208, 178, 136)          # 牛皮纸/瓦楞纸底色
    CUT = (82, 62, 44)
    CORE = (250, 246, 236)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)
    rnd = random.Random(20261225)

    def hline_w(x0, x1, y, amp, fill, width):
        """手绘波浪横线（微颤）"""
        ph = rnd.uniform(0, 6.28)
        pts = [(x, y + amp * math.sin(x * 0.05 + ph)
                   + amp * 0.5 * math.sin(x * 0.017 + ph * 2.0))
               for x in range(x0, x1 + 1, 4)]
        d.line(pts, fill=fill, width=width, joint="curve")

    def vline_w(y0, y1, x, amp, fill, width):
        ph = rnd.uniform(0, 6.28)
        pts = [(x + amp * math.sin(y * 0.06 + ph), y) for y in range(y0, y1 + 1, 4)]
        d.line(pts, fill=fill, width=width, joint="curve")

    # 大块深浅斑（低对比，横向 3 位移画无缝）
    for _ in range(90):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(0, H - 1), rnd.randint(20, 70)
        f = rnd.uniform(0.93, 1.04)
        c = tuple(min(255, int(ch * f)) for ch in base)
        for dx in (-W, 0, W):
            d.ellipse([cx + dx - r, cy - r // 2, cx + dx + r, cy + r // 2], fill=c)

    # 横向瓦楞条纹：牛皮纸的瓦楞芯一层一层的横纹（低对比波浪线，
    # 微颤不平直，横向 3 位移画保证无缝）
    for yy in range(28, H - 26, 22):
        f = rnd.uniform(0.90, 0.96)
        c = tuple(int(ch * f) for ch in base)
        hline_w(-4, W + 4, yy, 2.0, c, 3)

    # 竖向板缝：波浪手绘线（不再尺子直画）
    for x in (0, 340, 680):
        vline_w(0, H - 1, x, 2.2, tuple(int(ch * 0.82) for ch in base), 3)

    # 顶部一排小窗（牛皮纸上的深色开窗：窗洞内是暗牛皮纸色，框手绘波浪线）
    for wx in range(30, W - 60, 96):
        d.rectangle([wx, 34, wx + 58, 62], fill=(150, 120, 88))
        hline_w(wx - 2, wx + 60, 34, 1.5, (84, 64, 46), 2)
        hline_w(wx - 2, wx + 60, 62, 1.5, (84, 64, 46), 2)
        vline_w(34, 62, wx, 1.5, (84, 64, 46), 2)
        vline_w(34, 62, wx + 58, 1.5, (84, 64, 46), 2)

    # 门洞 ×3（约 1.8m 高，跨到踢脚）：剪出来的洞——
    # 白纸芯圈 → 洞内深色 → 洞口波浪墨线（树的边配方围一圈）
    for mx in (110, 460, 810):
        d.rectangle([mx - 10, H - 180, mx + 84, H - 12], fill=CORE)      # 白纸芯圈
        d.rectangle([mx, H - 170, mx + 74, H - 22], fill=(110, 84, 58))  # 洞内深色（暗牛皮纸）
        hline_w(mx - 3, mx + 77, H - 170, 2.0, (60, 54, 46), 3)          # 洞口波浪墨线
        hline_w(mx - 3, mx + 77, H - 22, 2.0, (60, 54, 46), 3)
        vline_w(H - 172, H - 20, mx, 2.0, (60, 54, 46), 3)
        vline_w(H - 172, H - 20, mx + 74, 2.0, (60, 54, 46), 3)
        hline_w(mx - 12, mx + 86, H - 182, 2.5, (60, 54, 46), 3)         # 门楣线

    # 底部牛皮踢脚（更深一档的牛皮纸）+ 顶缘割线 → 白纸芯带（墙顶是剪出来的纸边）
    d.rectangle([0, H - 22, W - 1, H - 1], fill=(178, 146, 104))
    fC = _hwave(rnd, W, 2.0, 3, 8)
    fW = _hwave(rnd, W, 2.5, 2, 6)
    for x in range(W):
        yCut = min(14, max(6, 10 + int(fC(x))))
        yCore = min(yCut - 4, 26 + int(fW(x)))
        d.line([(x, 0), (x, yCut)], fill=CUT)
        d.line([(x, yCut + 1), (x, yCore)], fill=CORE)

    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_shell_wall.png"))
    print("shell_wall ->", path)

shell_wall(os.path.join(SRC, "shell_wall.bmp"))

def flag_card(path):
    """纸板旗印刷面（树的贴图思路）：
    u 沿旗宽（0=杆侧 → 1=外缘），v=0 底缘 → 1 顶缘（PIL 底行 = v0）。
    固有红平涂 + 深浅斑 + 手绘波浪勾线 + 折痕渐变；
    四边烘"树的边"：深割线 → 白纸芯带；右缘的白芯列同时是旗面后皮的
    采样区（Scene 里 coreUV=(0.985,0.5) → 后皮 = 米白纸芯，像树的背皮）"""
    W, H = 512, 256
    base = (226, 78, 70)
    rnd = random.Random(20261226)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)

    dk = tuple(int(ch * 0.86) for ch in base)
    lt = tuple(min(255, int(ch * 1.10)) for ch in base)
    for _ in range(30):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(0, H - 1), rnd.randint(16, 48)
        c = dk if rnd.random() < 0.5 else lt
        for dx in (-W, 0, W):
            d.ellipse([cx + dx - r, cy - r // 2, cx + dx + r, cy + r // 2], fill=c)

    sq = tuple(int(ch * 0.58) for ch in base)
    for _ in range(4):
        y0 = rnd.randint(28, H - 28)
        f1 = _hwave(rnd, W, rnd.uniform(3, 6), rnd.choice([1, 2]), rnd.choice([5, 7]))
        pts = [(x, int(y0 + f1(x))) for x in range(0, W + 8, 8)]
        for dx in (-W, 0, W):
            d.line([(px + dx, py) for (px, py) in pts], fill=sq, width=7, joint="curve")

    # 折痕：顶缘稍暗（旗面微微向外翻的背光）
    grad = Image.new("L", (1, H))
    gd = ImageDraw.Draw(grad)
    for y in range(H):
        t = y / (H - 1)
        gd.point((0, y), fill=int(255 * (1.0 - 0.12 * (1.0 - t) ** 1.3)))
    im = ImageChops.multiply(im, grad.resize((W, H)).convert("RGB"))
    d = ImageDraw.Draw(im)

    cut = tuple(int(ch * 0.42) for ch in base)
    core = (250, 246, 236)
    fA = _hwave(rnd, W, 2.0, 3, 8)
    fB = _hwave(rnd, W, 2.5, 2, 6)
    # 上下边（v=0/1）：割线 + 白纸芯，同波形平行
    for x in range(W):
        yC0 = min(H - 3, max(H - 8, H - 5 + int(fA(x))))
        yK0 = min(yC0 - 5, H - 17 + int(fB(x)))
        d.line([(x, yC0), (x, H - 1)], fill=cut)
        d.line([(x, yK0), (x, yC0 - 1)], fill=core)
        yC1 = max(2, min(7, 4 + int(fA(x))))
        yK1 = max(yC1 + 5, 16 + int(fB(x)))
        d.line([(x, 0), (x, yC1)], fill=cut)
        d.line([(x, yC1 + 1), (x, yK1)], fill=core)
    # 左缘（u=0 杆侧，藏在杆后）：只压割线
    for y in range(H):
        d.line([(0, y), (4, y)], fill=cut)
    # 右缘（u=1 外缘）：割线 + 白纸芯列（W-14..W-5，不再作后皮采样）
    for y in range(H):
        d.line([(W - 4, y), (W - 1, y)], fill=cut)
        d.line([(W - 14, y), (W - 5, y)], fill=core)

    # 中心像素固定为纯底色：旗面后皮固定采样 (0.5,0.5)（两面同色红，
    # 正面该像素只是斑块里的一个点，看不出来）
    px = im.load()
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            px[W // 2 + dx, H // 2 + dy] = base

    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_flag_card.png"))
    print("flag_card ->", path)

flag_card(os.path.join(SRC, "flag_card.bmp"))

def net_card(path):
    """纸板球网印刷面：水彩画的细网格。
    白卡纸底 + 淡蓝灰水彩网格线——每条线两遍画（先宽淡铺水，再细深勾线），
    线有水彩的歪斜和深浅不匀；网格横竖都取整周期，平铺无缝。
    网格是"画上去"的纸板，不是真织出来的网"""
    W = H = 512
    base = (243, 240, 231)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)
    rnd = random.Random(20261227)

    # 淡水彩底晕（大块极淡的蓝灰洗底，像纸上没铺满的水）
    for _ in range(14):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(0, H - 1), rnd.randint(60, 150)
        c = (232, 234, 230)
        for dx in (-W, 0, W):
            for dy in (-H, 0, H):
                d.ellipse([cx + dx - r, cy + dy - r, cx + dx + r, cy + dy + r],
                          fill=c)

    CELL = 32                       # 细网格间距（512/32 = 16 格，整周期无缝）
    LIGHT = (168, 176, 190)         # 水彩铺水的淡线
    DARK = (116, 126, 148)          # 勾线的深色

    def wobble(i, seed):
        """水彩线的歪斜：两个整数周期正弦 + 微抖（保证首尾相接无缝）"""
        ph = (seed * 1.7) % 6.28
        return (3.0 * math.sin(i * 2 * math.pi / 8 + ph)
                + 1.6 * math.sin(i * 2 * math.pi / 4 + ph * 1.9)
                + rnd.uniform(-0.8, 0.8))

    # 竖线（u 方向）
    for gx in range(0, W, CELL):
        pts1, pts2 = [], []
        for y in range(0, H + 8, 8):
            x = gx + wobble(y / 8.0, gx)
            pts1.append((x - 1.6, y)); pts2.append((x + 1.6, y))
        d.line(pts1 + pts2[::-1], fill=LIGHT, width=1)          # 宽淡铺水
        pts = [(gx + wobble(y / 8.0, gx), y) for y in range(0, H + 8, 6)]
        d.line(pts, fill=DARK, width=2, joint="curve")          # 细深勾线
    # 横线（v 方向）
    for gy in range(0, H, CELL):
        pts1, pts2 = [], []
        for x in range(0, W + 8, 8):
            y = gy + wobble(x / 8.0, gy + 7)
            pts1.append((x, y - 1.6)); pts2.append((x, y + 1.6))
        d.line(pts1 + pts2[::-1], fill=LIGHT, width=1)
        pts = [(x, gy + wobble(x / 8.0, gy + 7)) for x in range(0, W + 8, 6)]
        d.line(pts, fill=DARK, width=2, joint="curve")

    # 交叉点偶尔积墨（水彩在格点处颜色攒深）
    for gx in range(0, W, CELL):
        for gy in range(0, H, CELL):
            if rnd.random() < 0.3:
                r = rnd.randint(2, 4)
                d.ellipse([gx - r, gy - r, gx + r, gy + r],
                          fill=tuple(int(ch * 0.82) for ch in DARK))

    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_net_card.png"))
    print("net_card ->", path)

net_card(os.path.join(SRC, "net_card.bmp"))

def crowd_person(path):
    """人形剪纸剪影（树的贴图同工艺，BMP32 alpha 通道）：
    圆头 + 窄肩 + 微梯形身体，无手脚细节；深灰描边烘在贴图边缘（树式割线）；
    底部中央一个窄矩形插脚（插进踏面缝里）。
    固有填色接近纯白——颜色由 Scene 的 tint 低饱和纸板色染色。
    4 倍超采样画轮廓再缩小，边缘平滑不锯齿"""
    W, H = 256, 512
    SS = 4
    m = Image.new("L", (W * SS, H * SS), 0)
    d = ImageDraw.Draw(m)
    cx = W * SS // 2
    # 插脚：底部窄矩形（宽 28%、高 88px/512），插进踏面缝
    tabW = int(0.28 * W * SS)
    tabTop = (H - 88) * SS
    d.rectangle([cx - tabW // 2, tabTop, cx + tabW // 2, H * SS], fill=255)
    # 身体：微梯形（底宽 62% → 肩宽 40%）
    bodyTopY = int(196 * SS)
    bodyTopW = int(0.40 * W * SS)
    bodyBotW = int(0.62 * W * SS)
    d.polygon([(cx - bodyBotW // 2, tabTop), (cx + bodyBotW // 2, tabTop),
               (cx + bodyTopW // 2, bodyTopY), (cx - bodyTopW // 2, bodyTopY)],
              fill=255)
    # 圆头 + 短脖衔接
    hr = int(0.20 * W * SS)
    hy = int(120 * SS)
    d.ellipse([cx - hr, hy - hr, cx + hr, hy + hr], fill=255)
    d.rectangle([cx - int(0.09 * W * SS), hy + hr // 2,
                 cx + int(0.09 * W * SS), bodyTopY + 8 * SS], fill=255)
    m = m.resize((W, H), Image.LANCZOS)

    # 深灰描边（树式割线）：alpha 蒙版向内腐蚀一圈，差集就是描边带
    from PIL import ImageFilter, ImageChops
    inner = m.filter(ImageFilter.MinFilter(17))
    dark = ImageChops.subtract(m, inner)
    out = Image.new("RGBA", (W, H), (250, 247, 240, 0))
    white = Image.new("RGBA", (W, H), (250, 247, 240, 255))
    dk = Image.new("RGBA", (W, H), (60, 58, 56, 255))
    out = Image.composite(white, out, m)      # 剪影内填白
    out.paste(dk, (0, 0), dark)               # 边缘描边
    out.putalpha(m)                           # alpha = 剪影蒙版
    save_bmp32_tree(out, path)
    out.convert("RGB").save(os.path.join(OUT, "_preview_crowd_person.png"))
    print("crowd_person ->", path)

crowd_person(os.path.join(SRC, "crowd_person.bmp"))

def ad_card(base, path, name):
    """场边挡板印刷面（树的贴图思路）：
    u 沿板宽（5.5m 一张整铺），v=0 底缘 → 1 顶缘（PIL 底行 = v0）。
    固有色平涂 + 深浅斑 + 波浪勾线 + 白色"手写字条"印刷内容；
    四边烘树的边：深割线 → 白纸芯；右缘白芯列 = 后皮采样区
    （Scene 里 coreUV=(0.99,0.5) → 挡板背面 = 米白纸芯）"""
    W, H = 1024, 192
    rnd = random.Random(hash(name) & 0xffff)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)

    dk = tuple(int(ch * 0.86) for ch in base)
    lt = tuple(min(255, int(ch * 1.10)) for ch in base)
    for _ in range(26):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(10, H - 1), rnd.randint(14, 44)
        c = dk if rnd.random() < 0.5 else lt
        for dx in (-W, 0, W):
            d.ellipse([cx + dx - r, cy - r // 2, cx + dx + r, cy + r // 2], fill=c)

    sq = tuple(int(ch * 0.62) for ch in base)
    for _ in range(3):
        y0 = rnd.randint(20, H - 20)
        f1 = _hwave(rnd, W, rnd.uniform(2, 4), rnd.choice([1, 2]), rnd.choice([5, 7]))
        pts = [(x, int(y0 + f1(x))) for x in range(0, W + 8, 8)]
        for dx in (-W, 0, W):
            d.line([(px + dx, py) for (px, py) in pts], fill=sq, width=6, joint="curve")

    # 白色字条 ×2（手绘边缘）+ 灰色"手写字"短线（印刷的标语）
    paper_w = (247, 243, 231)
    ink = (122, 114, 102)
    for (bx0, bx1, by0, by1) in [(190, 834, 48, 80), (330, 694, 104, 124)]:
        fT = _hwave(rnd, W, 2.0, 2, 6)
        fB = _hwave(rnd, W, 2.0, 3, 7)
        for x in range(bx0, bx1):
            d.line([(x, by0 + int(fT(x))), (x, by1 + int(fB(x)))], fill=paper_w)
        # 字条里的"字"：一排长短不一的手绘短线
        x = bx0 + 14
        while x < bx1 - 24:
            ln = rnd.randint(18, 62)
            yy = rnd.randint(by0 + 6, by1 - 8)
            d.line([(x, yy), (min(x + ln, bx1 - 10), yy + rnd.randint(-2, 2))],
                   fill=ink, width=3)
            x += ln + rnd.randint(6, 14)

    # 四边套边（树的边，同波形平行）：深割线 → 白纸芯
    cut = tuple(int(ch * 0.40) for ch in base)
    core = (250, 246, 236)
    fA = _hwave(rnd, W, 2.0, 3, 8)
    fB = _hwave(rnd, W, 2.5, 2, 6)
    for x in range(W):
        yC0 = min(H - 3, max(H - 8, H - 5 + int(fA(x))))
        yK0 = min(yC0 - 5, H - 17 + int(fB(x)))
        d.line([(x, yC0), (x, H - 1)], fill=cut)
        d.line([(x, yK0), (x, yC0 - 1)], fill=core)
        yC1 = max(2, min(7, 4 + int(fA(x))))
        yK1 = max(yC1 + 5, 16 + int(fB(x)))
        d.line([(x, 0), (x, yC1)], fill=cut)
        d.line([(x, yC1 + 1), (x, yK1)], fill=core)
    for y in range(H):
        d.line([(0, y), (4, y)], fill=cut)
        d.line([(W - 4, y), (W - 1, y)], fill=cut)
        d.line([(W - 14, y), (W - 5, y)], fill=core)

    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_%s.png" % name))
    print(name, "->", path)

ad_card((240, 140, 128), os.path.join(SRC, "ad_board_red.bmp"), "ad_board_red")
ad_card((250, 219, 140), os.path.join(SRC, "ad_board_yellow.bmp"), "ad_board_yellow")
ad_card((148, 189, 235), os.path.join(SRC, "ad_board_blue.bmp"), "ad_board_blue")
ad_card((158, 214, 168), os.path.join(SRC, "ad_board_green.bmp"), "ad_board_green")

def aisle_stair(path):
    """楼梯踏步带：米白卡纸 + 踏步横线（v 跨斜长 2.6m，约每 0.3m 一级）"""
    W, H = 256, 512
    base = (240, 236, 226)
    CUT = (72, 64, 54)
    im = Image.new("RGB", (W, H), base)
    d = ImageDraw.Draw(im)
    rnd = random.Random(20261226)
    for _ in range(60):
        cx, cy, r = rnd.randint(0, W - 1), rnd.randint(0, H - 1), rnd.randint(10, 40)
        f = rnd.uniform(0.93, 1.03)
        c = tuple(min(255, int(ch * f)) for ch in base)
        d.ellipse([cx - r, cy - r // 2, cx + r, cy + r // 2], fill=c)
    # 踏步线：每级一条深线 + 下缘一条亮线（踏面受光）
    for k in range(1, 10):
        yy = int(H * k / 10.0)
        d.line([(0, yy), (W - 1, yy)], fill=(150, 142, 128), width=3)
        d.line([(0, yy + 3), (W - 1, yy + 3)], fill=(214, 206, 192), width=2)
    d.rectangle([0, 0, W - 1, 8], fill=CUT)
    d.rectangle([0, H - 7, W - 1, H - 1], fill=CUT)
    out = im.convert("RGBA"); out.putalpha(255)
    save_bmp32_tree(out, path)
    im.save(os.path.join(OUT, "_preview_aisle_stair.png"))
    print("aisle_stair ->", path)

aisle_stair(os.path.join(SRC, "aisle_stair.bmp"))
