# -*- coding: utf-8 -*-
"""通过 GitHub REST API（api.github.com）上传仓库内容。

这台机器的网络：api.github.com 走代理可达，github.com 主域被代理拦截、
直连又被墙，所以 git push 不可用。改用 Git Data API 把 blob → tree →
commit → ref 一条龙建出来，效果与 push 等价。
"""
import base64
import json
import os
import subprocess
import sys
import time
import urllib.request

REPO = "mirrorball27/szu-stadium-papercraft"
MESSAGE = """纸雕风格的深圳大学粤海校区体育场（图形学期末大作业）

- 纸雕着色器：哑光纸面 + 纸颗粒 + 纸边泛白 + 暖光 + 淡紫投影 + 提饱和/对比
- 深大粤海校区体育场：椭圆连续看台（内低外高）、西看台张拉膜、剪纸城市天际线
- 树木/灌木：交叉纸板剪影 + 顶视纸片（32 位带 alpha BMP，割线+白芯+水彩斑点）
- 远景楼：立体贺卡式对折薄纸板
- 程序化纸质贴图生成脚本 out/paper_run/make_paper_textures.py"""


def token():
    out = subprocess.check_output(
        ["git", "credential", "fill"], input="protocol=https\nhost=github.com\n\n",
        text=True, encoding="utf-8")
    for line in out.splitlines():
        if line.startswith("password="):
            return line.split("=", 1)[1]
    raise RuntimeError("未找到 GitHub 凭据")


TOKEN = token()
OPENER = urllib.request.build_opener()          # 遵循环境代理设置


def api(path, payload=None, tries=5, method=None):
    url = "https://api.github.com/repos/%s/%s" % (REPO, path)
    data = json.dumps(payload).encode() if payload is not None else None
    for k in range(tries):
        m = method or ("POST" if payload is not None else "GET")
        req = urllib.request.Request(url, data=data, method=m)
        req.add_header("Authorization", "token " + TOKEN)
        req.add_header("Accept", "application/vnd.github+json")
        req.add_header("Content-Type", "application/json")
        req.add_header("User-Agent", "paper-upload")
        try:
            with OPENER.open(req, timeout=120) as r:
                return json.loads(r.read().decode())
        except Exception as e:
            print("  retry %d: %s" % (k + 1, e))
            time.sleep(3 * (k + 1))
    raise RuntimeError("API 失败: " + path)


def main():
    # 1) 空仓库不能用 Git Data API（409），先用 Contents API 建一个
    #    README 拿到初始提交和 main 引用（Contents API 单文件限 1MB，
    #    只用来放这一个引导文件）
    readme = base64.b64encode((
        "# szu-stadium-papercraft\n\n纸雕风格的深圳大学粤海校区体育场——图形学期末大作业。\n构建：CMake + OpenGL/GLFW（vcpkg），详见 CMakeLists.txt。\n"
    ).encode("utf-8"))
    init = api("contents/README.md",
               {"message": "init: 添加 README", "content": readme.decode()},
               method="PUT")
    print("init commit:", init["commit"]["sha"])
    head = init["commit"]["sha"]

    files = subprocess.check_output(["git", "ls-files", "-z"]).decode("utf-8", "surrogateescape").split("\0")
    files = [f for f in files if f and os.path.isfile(f) and f != "README.md"]
    files.sort()
    print("files:", len(files))

    entries = []
    for i, f in enumerate(files):
        with open(f, "rb") as fp:
            b64 = base64.b64encode(fp.read()).decode()
        sha = api("git/blobs", {"content": b64, "encoding": "base64"})["sha"]
        entries.append({"path": f.replace("\\", "/"), "mode": "100644",
                        "type": "blob", "sha": sha})
        print("[%d/%d] %s -> %s" % (i + 1, len(files), f, sha[:8]))

    entries.append({"path": "README.md", "mode": "100644",
                    "type": "blob", "sha": init["content"]["sha"]})
    tree = api("git/trees", {"tree": entries})["sha"]
    print("tree:", tree)
    commit = api("git/commits",
                 {"message": MESSAGE, "tree": tree, "parents": [head]})["sha"]
    print("commit:", commit)
    ref = api("git/refs/heads/main", {"sha": commit, "force": True}, method="PATCH")
    print("ref ->", ref.get("object", {}).get("sha"))
    print("ALL_OK")


if __name__ == "__main__":
    main()
