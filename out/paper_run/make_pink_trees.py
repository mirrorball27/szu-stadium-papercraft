# 粉叶树贴图：把 tree_*.bmp 里的绿色系像素转成樱花粉，
# 其余一切保持原样——白纸芯亮带、墨线、棕色树干、alpha 抠形都不动。
# 32 位 BMP（含 alpha），按原始 BGRA 行读写，保证格式和原文件一致。
import os, colorsys

SRC = ["tree_broad", "tree_pine", "tree_poplar", "tree_top"]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

def bmp_path(name):
    return os.path.join(ROOT, "textures", name + ".bmp")

def read_bmp(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:2] == b"BM"
    offset = int.from_bytes(data[10:14], "little")
    w = int.from_bytes(data[18:22], "little")
    h = int.from_bytes(data[22:26], "little")
    bpp = int.from_bytes(data[28:30], "little")
    assert bpp == 32, f"{path}: 需要 32 位 BMP，实际 {bpp}"
    row_size = (w * 4 + 3) // 4 * 4
    rows = []
    for yy in range(h):
        row = data[offset + yy * row_size: offset + (yy + 1) * row_size]
        rows.append(row[:w * 4])          # BGRA
    return w, h, rows, data[:offset]

def write_bmp(path, w, h, header, rows):
    row_size = (w * 4 + 3) // 4 * 4
    pad = b"\x00" * (row_size - w * 4)
    with open(path, "wb") as f:
        f.write(header)
        for row in rows:
            f.write(row + pad)

for name in SRC:
    w, h, rows, header = read_bmp(bmp_path(name))
    out_rows = []
    n_green = 0
    for row in rows:
        out = bytearray(row)
        for x in range(w):
            b, g, r, a = row[x * 4], row[x * 4 + 1], row[x * 4 + 2], row[x * 4 + 3]
            if a == 0:
                continue
            rf, gf, bf = r / 255.0, g / 255.0, b / 255.0
            hh, ss, vv = colorsys.rgb_to_hsv(rf, gf, bf)
            hue_deg = hh * 360.0
            # 绿色系印刷色（黄绿到青绿）→ 樱花粉；纸芯白带/墨线/棕树干不动
            if 55.0 <= hue_deg <= 190.0 and ss > 0.18 and vv > 0.15:
                # 明度越深的绿转出来的粉也略深（保持套色层次）
                pink_h = 336.0 / 360.0
                s2 = ss * 0.82
                v2 = min(1.0, vv * 1.12 + 0.04)
                r2, g2, b2 = colorsys.hsv_to_rgb(pink_h, s2, v2)
                out[x * 4] = int(b2 * 255 + 0.5)          # B
                out[x * 4 + 1] = int(g2 * 255 + 0.5)      # G
                out[x * 4 + 2] = int(r2 * 255 + 0.5)      # R
                # alpha 保持原值
                n_green += 1
        out_rows.append(bytes(out))
    dst = bmp_path(name + "_pink")
    write_bmp(dst, w, h, header, out_rows)
    print("saved", dst, f"(recolored {n_green} px)")
