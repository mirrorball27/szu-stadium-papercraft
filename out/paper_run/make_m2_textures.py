# -*- coding: utf-8 -*-
# M2 贴图：cloud_paper.bmp —— 剪纸云（白卡纸 + 深灰描边，alpha 剪影）
# 用法：python make_m2_textures.py
# 输出：../../textures/cloud_paper.bmp（运行目录）与 ../../paper_textures/（母本 + 预览图）
import math
import os

from PIL import Image, ImageDraw, ImageFilter

S_W, S_H = 1024, 512          # 云是横向的（宽:高 = 2:1，与云纸片 quad 匹配）
SS = 2                        # 2x 超采样抗锯齿
W, H = S_W * SS, S_H * SS

OUT_RUNTIME = os.path.join("..", "..", "textures", "cloud_paper.bmp")
OUT_MASTER = os.path.join("..", "..", "paper_textures", "cloud_paper.bmp")
OUT_PREVIEW = os.path.join("..", "..", "paper_textures", "_preview_cloud_paper.png")

OUT_P_RUNTIME = os.path.join("..", "..", "textures", "crowd_person.bmp")
OUT_P_MASTER = os.path.join("..", "..", "paper_textures", "crowd_person.bmp")
OUT_P_PREVIEW = os.path.join("..", "..", "paper_textures", "_preview_crowd_person.png")


def cloud_mask():
    """云剪影：几个错落的圆 + 平底，边缘波浪扇贝感"""
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    # 主体鼓包（x, y, rx, ry）——平底盘子在下面统一画
    bumps = [
        (0.50, 0.52, 0.30, 0.30),   # 主峰
        (0.30, 0.60, 0.20, 0.22),   # 左鼓包
        (0.68, 0.60, 0.22, 0.22),   # 右鼓包
        (0.14, 0.68, 0.12, 0.14),   # 左小包
        (0.86, 0.70, 0.12, 0.13),   # 右小包
        (0.44, 0.40, 0.14, 0.16),   # 顶上小尖
    ]
    for bx, by, rx, ry in bumps:
        d.ellipse([(bx - rx) * W, (by - ry) * H, (bx + rx) * W, (by + ry) * H], fill=255)
    # 平底：一个大矩形从 y=0.62 到底边盖住（云底是水平直线，剪纸感）
    d.rectangle([0.05 * W, 0.66 * H, 0.95 * W, 0.84 * H], fill=255)
    return m


def person():
    """人形纸片剪影：圆头 + 圆肩身形（白色卡纸，alpha 抠形）。
    观众纸片的颜色靠固有色染色（6 个色组各染一遍），贴图只管形状"""
    S = 256
    W, H = S * SS, S * SS
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    # 圆头
    d.ellipse([0.34 * W, 0.03 * H, 0.66 * W, 0.35 * H], fill=255)
    # 身体：圆肩梯形（两块肩圆 + 下摆外扩的躯干）
    d.ellipse([0.20 * W, 0.34 * H, 0.56 * W, 0.70 * H], fill=255)
    d.ellipse([0.44 * W, 0.34 * H, 0.80 * W, 0.70 * H], fill=255)
    d.polygon([(0.20 * W, 0.98 * H), (0.80 * W, 0.98 * H),
               (0.68 * W, 0.50 * H), (0.32 * W, 0.50 * H)], fill=255)
    mask = m.filter(ImageFilter.GaussianBlur(SS * 1.5))
    mask = mask.point(lambda v: 255 if v > 120 else 0)
    alpha = mask.filter(ImageFilter.GaussianBlur(SS))

    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    card = Image.new("RGBA", (W, H), (250, 248, 242, 255))
    im.paste(card, (0, 0), alpha)
    # 身体两侧一点同色系深色投影（纸的折影感），染色后依然保层次
    shade = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    sd.polygon([(0.20 * W, 0.98 * H), (0.34 * W, 0.98 * H),
                (0.28 * W, 0.52 * H), (0.20 * W, 0.52 * H)], fill=(0, 0, 0, 70))
    sd.polygon([(0.80 * W, 0.98 * H), (0.66 * W, 0.98 * H),
                (0.72 * W, 0.52 * H), (0.80 * W, 0.52 * H)], fill=(0, 0, 0, 70))
    # 内部手绘线条（同树冠波浪线的马克笔勾法，染色后 = 深一档的同色线）：
    # 领口弧线（头下巴下面一道浅弧）+ 两条手臂分界线（微弯的竖线）+ 下摆线
    # 线要粗——观众纸片只有 0.26 米宽，256 贴图里 12px 线在屏幕上才 1~2 像素
    lw = 6 * SS                                  # 线宽（马克笔粗线）
    sd.arc([0.26 * W, 0.18 * H, 0.74 * W, 0.50 * H], start=25, end=155,
           fill=(0, 0, 0, 170), width=lw)        # 领口
    sd.line([(0.31 * W, 0.40 * H), (0.25 * W, 0.72 * H), (0.28 * W, 0.95 * H)],
            fill=(0, 0, 0, 145), width=lw, joint="curve")         # 左臂
    sd.line([(0.69 * W, 0.40 * H), (0.75 * W, 0.72 * H), (0.72 * W, 0.95 * H)],
            fill=(0, 0, 0, 145), width=lw, joint="curve")         # 右臂
    sd.arc([0.30 * W, 0.84 * H, 0.70 * W, 1.14 * H], start=190, end=350,
           fill=(0, 0, 0, 120), width=lw)        # 下摆（浅弧收底）
    im.alpha_composite(shade)
    im.putalpha(alpha)

    im = im.resize((S, S), Image.LANCZOS)
    for path in (OUT_P_RUNTIME, OUT_P_MASTER):
        im.save(path)
    bg = Image.new("RGB", (S, S), (150, 150, 150))
    bg.paste(im, (0, 0), im)
    bg.save(OUT_P_PREVIEW)
    print("crowd_person.bmp:", os.path.abspath(OUT_P_RUNTIME))


def cloud():
    """剪纸云：白卡纸 + 深灰描边 + 平底剪影（alpha 抠形）"""
    mask = cloud_mask()
    # 缩边抗锯齿 + 轻微收缩描边内缩，让边缘像剪刀剪出来的
    mask = mask.filter(ImageFilter.GaussianBlur(SS * 1.2))
    mask = mask.point(lambda v: 255 if v > 128 else 0)
    edge = mask.filter(ImageFilter.MaxFilter(15)).filter(ImageFilter.GaussianBlur(SS))
    inner = mask.filter(ImageFilter.GaussianBlur(SS))

    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    white = Image.new("RGBA", (W, H), (250, 248, 242, 255))
    grey = Image.new("RGBA", (W, H), (72, 70, 74, 255))     # 深灰描边（墨灰）

    im.paste(grey, (0, 0), edge)                             # 描边层（外圈）
    im.paste(white, (0, 0), inner)                           # 白卡纸本体盖在描边内侧
    # 底部一点淡蓝灰影（纸的投影感），只染本体下半截
    shade = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    sd.rectangle([0, 0.70 * H, W, 0.86 * H], fill=(188, 196, 208, 110))
    im.alpha_composite(shade, (0, 0))
    im.putalpha(edge)        # alpha 用外圈描边掩码：灰色描边环保留，内部白纸不透明

    # 落回 1x 并保存 32 位 BMP（行序从底往上，PIL save 已按 BMP 规范）
    im = im.resize((S_W, S_H), Image.LANCZOS)
    for path in (OUT_RUNTIME, OUT_MASTER):
        im.save(path)
    # 预览图（衬灰底方便人眼看剪影）
    bg = Image.new("RGB", (S_W, S_H), (140, 160, 150))
    bg.paste(im, (0, 0), im)
    bg.save(OUT_PREVIEW)
    print("cloud_paper.bmp:", os.path.abspath(OUT_RUNTIME))


if __name__ == "__main__":
    cloud()
    person()
