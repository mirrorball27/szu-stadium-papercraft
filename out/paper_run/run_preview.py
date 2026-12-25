# 纸雕版预览流程：同步最新 exe / 着色器 / 贴图 -> 跑离线截图 -> 转成 PNG 拼图
# 用法：python run_preview.py [标签]   （标签用于区分每一轮，默认 v）
#       加 --paper-tex 时用 paper_textures/ 里的纸质贴图，否则用工程自带 textures/
import os, shutil, subprocess, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(os.path.dirname(HERE))          # final_project/
BUILD = os.path.join(PROJ, "out", "build", "paper")
TEX = os.path.join(PROJ, "paper_textures") if "--paper-tex" in sys.argv else os.path.join(PROJ, "textures")
TAG = [a for a in sys.argv[1:] if not a.startswith("--")]
TAG = TAG[0] if TAG else "v"
SHOTS = os.path.join(HERE, "shots")
os.makedirs(SHOTS, exist_ok=True)

# 1) 同步运行所需文件（程序按相对路径读 shaders/ 和 textures/）
shutil.copy(os.path.join(BUILD, "demo.exe"), HERE)
for d in ("shaders", "textures"):
    dst = os.path.join(HERE, d)
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(os.path.join(BUILD, d) if d == "shaders" else TEX, dst)

# 2) 跑离线截图
r = subprocess.run([os.path.join(HERE, "demo.exe"), "--shot"], cwd=HERE,
                   capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=180)
sys.stdout.write(r.stdout[-1500:])
if r.returncode != 0:
    print("exit", r.returncode, r.stderr[-800:])

# 3) 挑几个有代表性的机位转 PNG
pick = [("shot6_aerial", "俯视全景"), ("shot27_west", "主看台张拉膜"), ("shot28_west_close", "张拉膜近景"),
        ("shot1_free", "默认机位"), ("shot19_dusk", "黄昏"), ("shot3_kick", "人物近景")]
out = []
for name, label in pick:
    bmp = os.path.join(HERE, name + ".bmp")
    if not os.path.exists(bmp):
        continue
    im = Image.open(bmp).convert("RGB")
    png = os.path.join(SHOTS, "%s_%s.png" % (name, TAG))
    im.save(png)
    out.append((png, label))

# 4) 拼成一张 2 列的对照图，方便一眼看整体
if out:
    W = 800
    tiles = []
    for png, label in out:
        im = Image.open(png)
        im = im.resize((W, int(im.height * W / im.width)), Image.LANCZOS)
        tiles.append((im, label))
    cols = 2
    rows = (len(tiles) + 1) // 2
    th = tiles[0][0].height
    sheet = Image.new("RGB", (cols * W, rows * (th + 22)), (250, 246, 238))
    d = ImageDraw.Draw(sheet)
    for i, (im, label) in enumerate(tiles):
        x, y = (i % cols) * W, (i // cols) * (th + 22)
        d.text((x + 6, y + 4), label, fill=(60, 50, 50))
        sheet.paste(im, (x, y + 22))
    sp = os.path.join(SHOTS, "sheet_%s.jpg" % TAG)
    sheet.save(sp, quality=88)
    print("sheet:", sp, sheet.size)
