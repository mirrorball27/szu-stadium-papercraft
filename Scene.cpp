#include "Scene.h"

#include <cmath>

// ===============================================================
//  场景尺寸约定（1 个单位 = 1 米）
//  布局参照校园操场照片：中央矩形球场，四周一圈椭圆形跑道，
//  跑道外是带红/黄/蓝分色座椅的看台，南北两端各一座球门
// ===============================================================
const float FIELD_W = 28.0f;             // 矩形球场宽（x 方向）
const float FIELD_L = 48.0f;             // 矩形球场长（z 方向）
const float GOAL_Z = 24.0f;              // 球门线：z = ±GOAL_Z
const float GOAL_W = 5.0f;               // 球门宽
const float GOAL_H = 2.0f;               // 球门高
const float GOAL_NET_D = 2.0f;           // 球网纵深
const float GOAL_BACK_H = 1.0f;          // 球网后沿高度（盒式球门）
const float POST_R = 0.08f;              // 门柱半径

static const float OVAL_A = 19.0f;       // 跑道内圈（草坪椭圆）半宽
static const float OVAL_B = 29.0f;       // 跑道内圈半长
static const float OVAL_K = 3.0f;        // 超椭圆指数：2=标准椭圆，越大越方
static const int   LANES = 8;            // 跑道分道数
static const float LANE_W = 1.22f;       // 每道宽

// ---------------- 全局节点（main.cpp 也要用） ----------------
Node* g_root = nullptr;
Node* g_player = nullptr;
Node* g_thighL = nullptr, *g_shinL = nullptr;
Node* g_thighR = nullptr, *g_shinR = nullptr;
Node* g_armL = nullptr, *g_armR = nullptr;    // 肩关节，供摆臂动画使用
Node* g_elbowL = nullptr, *g_elbowR = nullptr; // 肘关节
Node* g_torso = nullptr;                       // 躯干容器（跑步前倾用）
Node* g_ball = nullptr;
Node* g_keeper = nullptr;                      // 守门员（镇守北门）
HumanoidRig g_playerRig;
HumanoidRig g_keeperRig;

// 人物不能穿过的障碍物（圆柱近似）：(x, z, 半径)，场景搭建时填充
std::vector<glm::vec3> g_obstacleCircles;
// 障碍物矩形碰撞盒（薄墙类，如广告牌）：(cx, cz, halfW, halfD)
std::vector<glm::vec4> g_obstacleRects;

// 人物活动边界：整个椭圆操场（草坪 + 跑道），按超椭圆 |x/a|^3 + |z/b|^3 = 1
const float PLAYER_BOUND_A = OVAL_A + LANES * LANE_W - 1.5f;   // ≈ 26.3
const float PLAYER_BOUND_B = OVAL_B + LANES * LANE_W - 1.5f;   // ≈ 36.3

// ---------------- 共用的几何体与纹理 ----------------
static Mesh* g_box = nullptr;        // 单位立方体
static Mesh* g_cyl = nullptr;        // 单位圆柱，y 从 0 到 1
static Mesh* g_cylDown = nullptr;    // 单位圆柱，y 从 -1 到 0（四肢用）
static Mesh* g_sphere = nullptr;     // 单位球，半径 0.5
static Mesh* g_cone = nullptr;       // 单位圆锥，底半径 0.5、高 1
static Mesh* g_torsoM = nullptr;     // 躯干：上宽下窄的圆台（球衣）
static Mesh* g_shortsM = nullptr;    // 短裤：圆台
static Mesh* g_grassOval = nullptr;  // 椭圆草坪
static Mesh* g_trackBase = nullptr;  // 跑道基色环
static Mesh* g_laneLine[LANES + 1];  // 9 条白色分道线
static Mesh* g_centerCircle = nullptr;  // 中圈
static Mesh* g_netRoof = nullptr;   // 顶网：从横梁斜落到后沿横杆的斜面
static Mesh* g_netSide = nullptr;   // 侧网：yOz 平面上的直角梯形（左右共用同一块平面网）
static Mesh* g_netBack = nullptr;   // 后网：竖直矩形面

static GLuint g_ballTex = 0;
static GLuint g_netTex = 0;
static GLuint g_trackTex = 0;        // 跑道：砖红手绘色块纸面（track_paper.bmp）
static GLuint g_fieldTex = 0;        // 球场：黄绿手绘色块纸面（field_paper.bmp）
static GLuint g_leafTex = 0;         // 卡通树冠（程序化叶团纹理，或 textures/foliage.bmp）
static GLuint g_cardBroad = 0;        // 剪纸树剪影：阔叶
static GLuint g_cardPine = 0;         // 剪纸树剪影：松柏
static GLuint g_cardPoplar = 0;       // 剪纸树剪影：杨树
static GLuint g_treeTop = 0;          // 顶视树冠纸片（水平纸板用）
static GLuint g_cardTex = 0;         // 白卡纸（paperAsserts：看台台阶 / 裙墙 / 基座）
static GLuint g_corrTex = 0;         // 撕纹瓦楞纸（paperAsserts：纸板底座侧面）
static GLuint g_tapeTex = 0;         // 白色纸带（程序化水彩：撕口毛边 + 描边都画在贴图里）
static GLuint g_trackLineTex = 0;    // 分道线专用：干净连续的米白细纸带（无撕口断线）
static GLuint g_wallTex = 0;         // 手绘马克笔卡纸（横向笔触深浅变化，靠固有色染色）
static GLuint g_tierRedTex = 0;      // 座带印刷面·砖红（平涂+马克笔斑+勾线+剪口三层边）
static GLuint g_tierBlueTex = 0;     // 座带印刷面·雾霾蓝
static GLuint g_tierCreamTex = 0;    // 座带印刷面·米白（封边带/栏杆用）
static GLuint g_shellTex = 0;        // 外墙卡纸（门洞/窗带/板缝全在贴图里）
static GLuint g_cloudTex = 0;        // 剪纸云（白卡纸 + 深灰描边，alpha 剪影）
static GLuint g_crowdTex = 0;        // 人形纸片剪影（圆头圆肩，颜色靠固有色染）
static GLuint g_stairTex = 0;        // 楼梯踏步带（踏步横线印在贴图里）

// 树专用平铺网格（与普通几何体的区别只是 UV 重复次数不同）
static Mesh* g_barkCyl = nullptr;    // 树干：高度方向重复 2 次树皮
static Mesh* g_leafSphere = nullptr; // 阔叶/杨树树冠：叶团纹理重复 2 次
static Mesh* g_leafCone = nullptr;   // 松冠：叶团纹理重复 2 次
static Mesh* g_treeHalfR = nullptr;  // 剪纸树对折半板（右半，有厚度）
static Mesh* g_treeHalfL = nullptr;  // 剪纸树对折半板（左半）
static Mesh* g_treeTopDisc = nullptr; // 顶视圆片（水平薄纸板，侧面被剔掉）
static Mesh* g_hillSphere = nullptr; // 远山：贴植被纹理（UV 多重复几次，坡面有斑驳）

// ===============================================================
//  建节点的小工具
// ===============================================================
static glm::mat4 TRS(const glm::vec3& t, const glm::vec3& rotDeg, const glm::vec3& s)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), t);
    if (rotDeg.x != 0.0f) m = glm::rotate(m, glm::radians(rotDeg.x), glm::vec3(1, 0, 0));
    if (rotDeg.y != 0.0f) m = glm::rotate(m, glm::radians(rotDeg.y), glm::vec3(0, 1, 0));
    if (rotDeg.z != 0.0f) m = glm::rotate(m, glm::radians(rotDeg.z), glm::vec3(0, 0, 1));
    return glm::scale(m, s);
}

static Node* add(Node* parent, const std::string& name, Mesh* mesh,
                 const glm::vec3& t = glm::vec3(0.0f),
                 const glm::vec3& rotDeg = glm::vec3(0.0f),
                 const glm::vec3& s = glm::vec3(1.0f),
                 const glm::vec4& color = glm::vec4(1.0f),
                 GLuint tex = 0, bool castShadow = true)
{
    Node* n = new Node();
    n->name = name;
    n->mesh = mesh;
    n->color = color;
    n->tex = tex;
    n->castShadow = castShadow;
    n->local = TRS(t, rotDeg, s);
    n->pivot = t;
    n->restScale = s;
    parent->add(n);
    return n;
}

// ===============================================================
//  几何体与纹理的初始化（必须在窗口创建之后调用）
// ===============================================================
void initSceneAssets()
{
    g_box = makeBox(1.0f, 1.0f, 1.0f);
    g_cyl = makeCylinder(0.5f, 20, 0.0f, 1.0f);
    g_cylDown = makeCylinder(0.5f, 16, -1.0f, 0.0f);
    g_sphere = makeSphere(0.5f, 20, 14);
    g_cone = makeCone(0.5f, 0.0f, 12, 0.0f, 1.0f);   // 单位圆锥：底半径 0.5、高 1，松树冠用
    g_treeHalfR = makeTreeFoldHalf(true);              // 对折半板：中缝在 x=0，右半
    g_treeHalfL = makeTreeFoldHalf(false);             // 左半，贴"半棵树"贴图
    g_treeTopDisc = makeTreeTopDisc();                 // 顶视圆片：顶面印树冠、侧面被剔掉

    // 躯干与短裤的圆台：替换原来的方盒，球衣下摆窄、肩胸宽，短裤上口藏在球衣里
    g_torsoM  = makeCone(0.50f, 0.58f, 48, -0.29f, 0.29f);   // 下摆略窄、肩胸略宽（分段多，明暗过渡平滑）
    g_shortsM = makeCone(0.50f, 0.45f, 32, -0.40f, -0.12f);

    // 椭圆场地与跑道
    float outerA = OVAL_A + LANES * LANE_W;
    float outerB = OVAL_B + LANES * LANE_W;
    g_grassOval  = makeOval(OVAL_A, OVAL_B, OVAL_K, 96, 0.05f);   // 手绘色块纸面：每约 20 米重复一次，色块才是"大块马克笔"的尺度
    g_trackBase  = makeOvalRing(OVAL_A, OVAL_B, outerA, outerB, OVAL_K, 96);
    for (int i = 0; i <= LANES; i++)
    {
        float a = OVAL_A + i * LANE_W, b = OVAL_B + i * LANE_W;
        g_laneLine[i] = makeTapeRing(a - 0.05f, b - 0.05f, a + 0.05f, b + 0.05f, OVAL_K, 96);
    }
    g_centerCircle = makeTapeRing(3.9f, 3.9f, 4.1f, 4.1f, 2.0f, 48);

    // 盒式球门的网：顶网从横梁斜落到后沿横杆（高度 GOAL_BACK_H），
    // 侧网是同一块平面梯形网（左右各一块），后面一块竖直的矩形后网
    float drop = GOAL_H - GOAL_BACK_H;
    float netLen = sqrtf(drop * drop + GOAL_NET_D * GOAL_NET_D);
    g_netRoof = makePlane(GOAL_W, netLen, 4.0f);
    g_netSide = makeSideNet(GOAL_H, GOAL_BACK_H, GOAL_NET_D);
    g_netBack = makeBackNet(GOAL_W, GOAL_W, GOAL_BACK_H);   // 竖直的矩形后网

    // 纹理：优先读 textures/ 文件夹里的 BMP，找不到就回退到程序生成的纹理。
    // 纸艺规范：只用"纸"家族贴图（卡纸/瓦楞/水彩/手绘色块），
    // 水泥、草地噪点、砖墙噪点这类写实材质一律不用
    g_ballTex = loadBMPTexture("textures/ball.bmp", true);
    if (!g_ballTex) g_ballTex = makeBallTexture(512);      // 分辨率高一点，补丁边缘更平滑
    g_netTex = loadBMPTexture("textures/net.bmp", true);
    if (!g_netTex) g_netTex = makeNetTexture(128);
    g_trackTex = loadBMPTexture("textures/track_paper.bmp", true);   // 砖红手绘色块纸面
    g_fieldTex = loadBMPTexture("textures/field_paper.bmp", true);   // 黄绿手绘色块纸面

    // 卡通树冠、卡通塑料椅、远景草地、教学楼立面：asserts 里没有对应素材
    // （只有一张真实树叶的 4x4 图集，贴到球壳上就是之前的“波点树”），
    // 所以用代码画几张卡通贴图；如果有同名 BMP 素材优先用 BMP
    g_leafTex = loadBMPTexture("textures/foliage.bmp", true);
    // 剪纸树剪影贴图（带 alpha，程序生成在 paper_textures/，随运行目录映射到 textures/）
    g_cardBroad  = loadBMPTexture("textures/tree_broad.bmp", false);
    g_cardPine   = loadBMPTexture("textures/tree_pine.bmp", false);
    g_cardPoplar = loadBMPTexture("textures/tree_poplar.bmp", false);
    g_treeTop = loadBMPTexture("textures/tree_top.bmp", false);
    if (!g_cardBroad || !g_cardPine || !g_cardPoplar || !g_treeTop)
        printf("paper tree cards missing: broad=%d pine=%d poplar=%d top=%d\n",
               g_cardBroad != 0, g_cardPine != 0, g_cardPoplar != 0, g_treeTop != 0);
    if (!g_leafTex) g_leafTex = makeFoliageTexture(256);
    // paperAsserts 的卡纸家族：地面底座、看台台阶、跑道纸面、瓦楞基座
    g_cardTex = loadBMPTexture("textures/cardboard.bmp", true);
    g_corrTex = loadBMPTexture("textures/corrugated.bmp", true);
    // 白线纸带：竖向（uv.y 方向）1 米一格无缝平铺，撕口波形在贴图里画好
    g_tapeTex = loadBMPTexture("textures/line_tape.bmp", true);
    // 分道线：干净连续的米白细纸带（轻微手绘宽窄起伏，无撕口断线）
    g_trackLineTex = loadBMPTexture("textures/track_line.bmp", true);
    // 墙面卡纸：横向手绘笔触深浅变化，固有色染色后就是"画在卡纸上"的墙
    g_wallTex = loadBMPTexture("textures/wall_card.bmp", true);
    // 看台叠带的印刷面（make_paper_textures.py 的 tier_band()/shell_wall() 生成，
    // 颜色直接烘进贴图，红蓝/米白各一张，固有色不再染色）
    g_tierRedTex = loadBMPTexture("textures/tier_band_red.bmp", true);
    g_tierBlueTex = loadBMPTexture("textures/tier_band_blue.bmp", true);
    g_tierCreamTex = loadBMPTexture("textures/tier_band_cream.bmp", true);
    g_shellTex = loadBMPTexture("textures/shell_wall.bmp", true);
    g_stairTex = loadBMPTexture("textures/aisle_stair.bmp", true);
    g_cloudTex = loadBMPTexture("textures/cloud_paper.bmp", false);   // 剪影贴图不平铺
    g_crowdTex = loadBMPTexture("textures/crowd_person.bmp", false);  // 人形剪影同样不平铺
    if (!g_tierRedTex) printf("tier_band_red.bmp missing - grandstand will be unprinted!\n");

    // 树用的平铺网格：与普通几何体同形状，只是 UV 重复次数不同
    g_barkCyl = makeCylinder(0.5f, 20, 0.0f, 1.0f, 1.0f, 2.0f);
    g_leafSphere = makeSphere(0.5f, 20, 14, 2.0f, 2.0f);
    g_leafCone = makeCone(0.5f, 0.0f, 12, 0.0f, 1.0f, 2.0f, 1.5f);
    g_hillSphere = makeSphere(0.5f, 24, 12, 10.0f, 5.0f);
}

// ===============================================================
//  地面：远景地面 + 椭圆跑道 + 椭圆草坪 + 场地线
// ===============================================================
static Node* buildGround(Node* root)
{
    // 最外面的大平面是给远处的影子“兜底”的：阴影是无限延伸的，
    // 没有地面接住的部分会直接画到天空背景上，看起来像悬空的条纹。
    // 纸艺版：这张大平面是“桌面”——铺一张很浅的水彩纸，什么都压平。
    // 纸板底座厚 2.4 米，桌面在底座下面一层
    {
        Node* far = add(root, "远景桌面", makePlane(600.0f, 600.0f, 12.0f), glm::vec3(0.0f, -2.45f, 0.0f),
            glm::vec3(0.0f), glm::vec3(1.0f), glm::vec4(0.90f, 0.89f, 0.80f, 1.0f), 0, false);
        far->castShadow = false;
    }

    // 纸板底座：一块圆角（超椭圆）厚卡纸板，像沙盘的基座。
    // 顶面 = 填充超椭圆（牛皮卡纸），侧壁 = 竖直弯带（瓦楞纸纹理）——
    // 与树同一套"双层皮 + 空心层"的纸板做法，剪口处能看到纸的厚度
    {
        const float BASE_A = 64.0f, BASE_B = 76.0f, BASE_K = 2.4f, BASE_H = 2.4f;
        const float PI2 = 6.2831853f;

        Node* top = add(root, "底座顶面", makeOval(BASE_A, BASE_B, BASE_K, 96, 0.06f),
            glm::vec3(0.0f, -0.02f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
            glm::vec4(0.82f, 0.71f, 0.55f, 1.0f), g_cardTex, false);
        top->castShadow = false;

        // 侧壁：底缘沿超椭圆一圈，面法线水平向外，向上挤出 BASE_H
        const int NP = 96;
        std::vector<glm::vec3> pts(NP), nrm(NP), rad(NP);
        for (int i = 0; i < NP; i++)
        {
            float t = PI2 * i / (NP - 1);
            float c = cosf(t), s = sinf(t);
            glm::vec2 p((c < 0 ? -1.0f : 1.0f) * BASE_A * powf(fabsf(c), 2.0f / BASE_K),
                        (s < 0 ? -1.0f : 1.0f) * BASE_B * powf(fabsf(s), 2.0f / BASE_K));
            glm::vec2 r = p / (glm::length(p) + 1e-5f);
            pts[i] = glm::vec3(p.x, -BASE_H, p.y);
            nrm[i] = glm::vec3(r.x, 0.0f, r.y);
            rad[i] = nrm[i];
        }
        Node* side = add(root, "底座瓦楞侧壁",
            makeBentBand(pts, nrm, rad, 0.0f, BASE_H, 0.06f, glm::vec2(0.5f, 0.5f), 6.0f),
            glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
            glm::vec4(0.93f, 0.88f, 0.78f, 1.0f), g_corrTex, false);
        side->castShadow = false;
    }

    // 跑道外侧一圈米白走道环（参考纸雕效果图：跑道和第一条座带之间的
    // 牛皮米白纸边），一直铺到看台内沿
    float outerA = OVAL_A + LANES * LANE_W;
    float outerB = OVAL_B + LANES * LANE_W;
    Mesh* ring = makeOvalRing(outerA, outerB, outerA + 3.0f, outerB + 3.0f, OVAL_K, 96);
    add(root, "场边走道环", ring, glm::vec3(0.0f, -0.005f, 0.0f), glm::vec3(0.0f),
        glm::vec3(1.0f), glm::vec4(0.90f, 0.87f, 0.80f, 1.0f), 0, false);

    // 跑道：一整圈砖红哑光手绘色块纸面（低频噪声 + posterize 打散纯色，
    // 马克笔晕染感，绝无塑胶噪点）
    add(root, "跑道", g_trackBase, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
        glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), g_trackTex, false);

    // 白色分道线（比跑道基色高一点，避免 z-fighting）
    // 所有白线统一做成"水彩纸带"：贴图里直接画出撕口波浪毛边、纸芯白边
    // 和一条淡描边（像手工剪纸后描的线），几何上只是一张平铺的条/环，
    // 撕边完全由贴图 alpha 表现——不再用 shader discard 几何裁剪
    glm::vec4 white(0.97f, 0.95f, 0.90f, 1.0f);
    // 直线段的纸带网格（宽 0.12 米，长度按需）
    Mesh* tapeL    = makeTapeStrip(FIELD_L, 0.12f);
    Mesh* tapeW    = makeTapeStrip(FIELD_W, 0.12f);
    Mesh* tapeArea = makeTapeStrip(5.0f, 0.12f);
    Mesh* tapeFront= makeTapeStrip(14.0f, 0.12f);
    auto tornLine = [&](const char* name, Mesh* mesh, const glm::vec3& p,
                        const glm::vec3& r, const glm::vec3& s) {
        Node* n = add(root, name, mesh, p, r, s, white, 0, false);
        n->tex = g_tapeTex;       // 水彩纸带贴图：撕口/描边画在贴图里
        n->torn = 0.0f;           // 不再做几何撕边（由贴图负责）
        return n;
    };
    for (int i = 0; i <= LANES; i++)
    {
        Node* ln = tornLine(("分道线" + std::to_string(i)).c_str(), g_laneLine[i],
                            glm::vec3(0, 0.045f, 0), glm::vec3(0), glm::vec3(1.0f));
        ln->tex = g_trackLineTex;   // 分道线用干净实线纸带（跑道线不断成虚线）
    }

    // 椭圆球场：一整块黄绿手绘色块卡纸（参考效果图的草地：柠檬绿偏黄，
    // 低频噪声 + posterize 打散出马克笔深浅色块），绝无草皮噪点
    add(root, "球场卡纸", g_grassOval, glm::vec3(0.0f, 0.02f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
        glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), g_fieldTex, false);

    // 草坪剪纸边界：像一整张绿卡纸剪出来铺在跑道上的——
    // 先垫一圈米白切口边（纸的白色切口），再压一条深色手绘轮廓线
    {
        Node* cut = add(root, "草坪切口边", makeOvalRing(OVAL_A - 0.05f, OVAL_B - 0.05f,
                        OVAL_A + 0.34f, OVAL_B + 0.34f, OVAL_K, 96),
            glm::vec3(0.0f, 0.012f, 0.0f), glm::vec3(0), glm::vec3(1.0f),
            glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), g_cardTex, false);
        cut->castShadow = false;
        Node* ol = add(root, "草坪轮廓线", makeOvalRing(OVAL_A - 0.03f, OVAL_B - 0.03f,
                       OVAL_A + 0.12f, OVAL_B + 0.12f, OVAL_K, 96),
            glm::vec3(0.0f, 0.03f, 0.0f), glm::vec3(0), glm::vec3(1.0f),
            glm::vec4(0.40f, 0.33f, 0.27f, 1.0f), g_cardTex, false);
        ol->castShadow = false;
    }

    // 矩形球场线（草坪上再画一圈比赛用线），抬高避免与草坪 z-fighting
    float y = 0.055f;
    float hw = FIELD_W / 2, hl = FIELD_L / 2;
    tornLine("边线_左", tapeL, glm::vec3(-hw, y, 0), glm::vec3(0), glm::vec3(1.0f));
    tornLine("边线_右", tapeL, glm::vec3(hw, y, 0), glm::vec3(0), glm::vec3(1.0f));
    tornLine("底线_上", tapeW, glm::vec3(0, y, -hl), glm::vec3(0, 90, 0), glm::vec3(1.0f));
    tornLine("底线_下", tapeW, glm::vec3(0, y, hl), glm::vec3(0, 90, 0), glm::vec3(1.0f));
    tornLine("中线", tapeW, glm::vec3(0, y, 0), glm::vec3(0, 90, 0), glm::vec3(1.0f));
    tornLine("中圈", g_centerCircle, glm::vec3(0, y + 0.005f, 0), glm::vec3(0), glm::vec3(1.0f));

    // 两端的罚球区（三根线围一个矩形）
    for (int s = 0; s < 2; s++)
    {
        float sg = (s == 0) ? -1.0f : 1.0f;         // 北门 / 南门
        float areaFrontZ = sg * (hl - 5.0f);
        std::string tag = (s == 0) ? "北" : "南";
        tornLine(("罚球区_" + tag + "_左").c_str(), tapeArea, glm::vec3(-7.0f, y, sg * (hl - 2.5f)),
            glm::vec3(0), glm::vec3(1.0f));
        tornLine(("罚球区_" + tag + "_右").c_str(), tapeArea, glm::vec3(7.0f, y, sg * (hl - 2.5f)),
            glm::vec3(0), glm::vec3(1.0f));
        tornLine(("罚球区_" + tag + "_前").c_str(), tapeFront, glm::vec3(0, y, areaFrontZ),
            glm::vec3(0, 90, 0), glm::vec3(1.0f));
    }

    return root;
}

// ===============================================================
//  球门：门框（第 3~4 层）+ 三面球网（第 4~5 层）
//  zLine：球门线所在 z；yawDeg 决定球网朝哪边张开（永远背对球场中心）
// ===============================================================
static Node* buildGoal(Node* root, float zLine, float yawDeg, const std::string& tag)
{
    glm::vec4 postColor(0.95f, 0.95f, 0.95f, 1.0f);

    Node* goal = add(root, "足球门_" + tag, nullptr, glm::vec3(0, 0, zLine),
                     glm::vec3(0, yawDeg, 0));                        // 第 2 层

    Node* frame = add(goal, "门框", nullptr);                         // 第 3 层
    Node* p1 = add(frame, "立柱_左", g_cyl, glm::vec3(-GOAL_W / 2, 0, 0), glm::vec3(0),
                   glm::vec3(POST_R * 2.0f, GOAL_H, POST_R * 2.0f), postColor);   // 第 4 层
    Node* p2 = add(frame, "立柱_右", g_cyl, glm::vec3(GOAL_W / 2, 0, 0), glm::vec3(0),
                   glm::vec3(POST_R * 2.0f, GOAL_H, POST_R * 2.0f), postColor);
    p1->specular = glm::vec4(0.6f); p1->shininess = 64.0f;
    p2->specular = glm::vec4(0.6f); p2->shininess = 64.0f;

    // 横梁：把圆柱绕 z 轴转 90 度，让它沿 x 方向躺下
    add(frame, "横梁", g_cyl, glm::vec3(GOAL_W / 2, GOAL_H, 0), glm::vec3(0, 0, 90),
        glm::vec3(POST_R * 2.0f, GOAL_W, POST_R * 2.0f), postColor);

    // 球网：盒式造型 —— 顶网从横梁斜落到后沿横杆，两侧是同一块
    // 平面梯形侧网（左右各一片），最后面一块竖直的后网。
    // 侧网保持纯平面（与碰撞盒完全一致，视觉和物理对得上）
    float hd = GOAL_NET_D;
    float hb = GOAL_BACK_H;
    Node* net = add(frame, "球网", nullptr);                          // 第 4 层
    float drop = GOAL_H - hb;
    float slope = glm::degrees(atan2f(drop, hd));     // 顶网相对水平面的倾角
    Node* nr = add(net, "网_顶", g_netRoof, glm::vec3(0, (GOAL_H + hb) / 2, -hd / 2),
                   glm::vec3(-slope, 0, 0), glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);   // 第 5 层
    nr->specular = glm::vec4(0.0f);
    add(net, "网_左", g_netSide, glm::vec3(-GOAL_W / 2, 0, 0), glm::vec3(0),
        glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    add(net, "网_右", g_netSide, glm::vec3(GOAL_W / 2, 0, 0), glm::vec3(0),
        glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    Node* nb = add(net, "网_后", g_netBack, glm::vec3(0, hb / 2, -hd), glm::vec3(0),
                   glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    nb->specular = glm::vec4(0.0f);

    // 尾部框架：后横杆 + 两根竖直的后立柱（撑起顶网的后沿）
    add(frame, "后横杆", g_cyl, glm::vec3(GOAL_W / 2, hb, -hd), glm::vec3(0, 0, 90),
        glm::vec3(POST_R * 1.2f, GOAL_W, POST_R * 1.2f), postColor);
    add(frame, "后立柱_左", g_cyl, glm::vec3(-GOAL_W / 2, 0, -hd), glm::vec3(0),
        glm::vec3(POST_R * 1.2f, hb, POST_R * 1.2f), postColor);
    add(frame, "后立柱_右", g_cyl, glm::vec3(GOAL_W / 2, 0, -hd), glm::vec3(0),
        glm::vec3(POST_R * 1.2f, hb, POST_R * 1.2f), postColor);

    return goal;
}

// ===============================================================
// 观众（小纸片人，定义在 plantRand 之后）：按颜色分组合并成 6 张网格
static void buildCrowd(Node* root, float standA, float standB, float y0,
                       float rise, float treadD, int tiers,
                       const float* aisleT, float aisleHalf);

// ===============================================================
//  看台（叠带版）：4 大层同心环形纸带，一层压一层地叠上去——
//  每层 = 一条连续的踏板弯带 + 一条立板弯带（makeBentBand 双层皮，
//  与树同一套物理），印刷面（平涂色 + 马克笔斑 + 勾线）在 tier_band
//  贴图里。观众是独立的小纸片人（buildCrowd），不画进贴图。
//  楼梯豁口两侧白色矮栏；顶上米白收口带；外圈一整面双层皮围墙。
// ===============================================================
static Node* buildStands(Node* root)
{
    const float PI2 = 6.2831853f;
    float outerA = OVAL_A + LANES * LANE_W;
    float outerB = OVAL_B + LANES * LANE_W;
    const float standA = outerA + 2.4f + 0.6f;      // 看台内沿（走道环外侧）
    const float standB = outerB + 2.4f + 0.6f;

    // 叠带参数：4 大层，每层一大步（层高/踏深都是旧台阶的 2 倍，
    // 最外圈半径与旧 8 级版一致，不影响底座/跑道的外包络）
    const float RISE    = 0.64f;                    // 每层升高
    const float TREAD_D = 1.20f;                    // 踏面径向深
    const float BOARD_T = 0.045f;                   // 弯带的双层皮间距（板厚）
    const int   TIERS   = 4;
    const float Y0      = 0.32f;                    // 第一层踏面高度（首层立板从地面起）
    const float AISLE_W = 0.55f;                    // 楼梯豁口半宽（弧长米）

    // 超椭圆参数化（与跑道同一条曲线族）
    auto superPt = [](float t, float a, float b) {
        float c = cosf(t), sn = sinf(t);
        return glm::vec2((c < 0 ? -1.0f : 1.0f) * a * powf(fabsf(c), 2.0f / 3.0f),
                         (sn < 0 ? -1.0f : 1.0f) * b * powf(fabsf(sn), 2.0f / 3.0f));
    };

    // 通用弯带拼装：phi=0 横放（踏板，面朝上）/ phi=90° 竖放（立板，面朝球场）
    // slant = 板的径向深或高度；jit = 手绘亮度微差
    auto bandArc = [&](float t0, float t1, float ra, float rb, float y0,
                       float phi, float slant, float uTile,
                       GLuint tex, const glm::vec4& tint, float jit,
                       const std::string& name, int np = 96)
    {
        std::vector<glm::vec3> pts(np), nrm(np), rad(np);
        for (int i = 0; i < np; i++)
        {
            float t = t0 + (t1 - t0) * i / (np - 1);
            glm::vec2 p = superPt(t, ra, rb);
            glm::vec2 r = p / (glm::length(p) + 1e-5f);          // 水平外向
            nrm[i] = glm::vec3(-r.x * sinf(phi), cosf(phi), -r.y * sinf(phi));
            pts[i] = glm::vec3(p.x, y0, p.y);
            rad[i] = glm::vec3(r.x, 0.0f, r.y);
        }
        Mesh* mesh = makeBentBand(pts, nrm, rad, slant * cosf(phi), slant * sinf(phi),
                                  BOARD_T, glm::vec2(0.5f, 0.5f), uTile);
        Node* nd = add(root, name, mesh, glm::vec3(0.0f), glm::vec3(0.0f),
                       glm::vec3(1.0f),
                       glm::vec4(tint.r * jit, tint.g * jit, tint.b * jit, 1.0f), tex);
        return nd;
    };

    // 4 个楼梯豁口的中心角（椭圆四角）
    float aisleT[4] = { PI2 * 0.125f, PI2 * 0.375f, PI2 * 0.625f, PI2 * 0.875f };

    // 层色：印刷面直接用 tier_band 贴图（颜色烘在贴图里，固有色不染色），
    // 砖红 → 雾霾蓝 → 米灰 → 砖红 交替，大色块节奏参考效果图
    // 配色分工（对照参考效果图）：踏面 = 大块红/蓝宽色带（俯视是醒目的宽条纹），
    // 立面 = 米白牛皮纸（浅色立板托住色带）——和参考图"红蓝宽带 + 浅色台阶面"一致
    const GLuint treadTex[4] = { g_tierRedTex, g_tierBlueTex, g_tierRedTex, g_tierBlueTex };

    // ---- 叠带：4 层，每层踏板弯带 + 立板弯带整圈连续（豁口下方照常通过）----
    for (int i = 0; i < TIERS; i++)
    {
        float ra = standA + i * TREAD_D;                // 本层前沿半径（a 轴）
        float rb = standB + i * TREAD_D;                // 本层前沿半径（b 轴）
        float y  = Y0 + i * RISE;                       // 本层踏面高度
        float jit = 1.0f + 0.030f * sinf(i * 2.3f);     // 每层手绘微差

        // 踏带：横放环带，径向 TREAD_D 深，顶面 y（板厚向下）——整条红/蓝大色块
        bandArc(0.0f, PI2, ra, rb, y, 0.0f, TREAD_D, 10.0f,
                treadTex[i], glm::vec4(1.0f), jit, "踏带" + std::to_string(i));
        // 立带：竖放环带，在本层前沿，米白牛皮纸
        bandArc(0.0f, PI2, ra - 0.03f, rb - 0.03f, y - RISE, 1.5707963f, RISE, 10.0f,
                g_tierCreamTex, glm::vec4(1.0f), jit, "立带" + std::to_string(i));

        // 层缘：踏面前沿一圈米白切口边（纸的白色纸芯露出来）。
        // 只放这一条环——深色层缝交给 Sobel 折痕线和层间阴影，
        // 深色细环带在掠射角会亚像素混叠，被描边放大成锯齿（实测踩坑）
        bandArc(0.0f, PI2, ra, rb, y + 0.024f, 0.0f, 0.16f, 8.0f,
                g_cardTex, glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), 1.0f,
                "层缘切边" + std::to_string(i));
    }

    // ---- 观众：小纸片人（独立几何，按颜色分组合并）----
    buildCrowd(root, standA, standB, Y0, RISE, TREAD_D, TIERS, aisleT, AISLE_W);

    float topR = standA + TIERS * TREAD_D;              // 最上一层的后沿半径（a 轴）
    float topRb = standB + TIERS * TREAD_D;             // 最上一层的后沿半径（b 轴）
    float topY = Y0 + (TIERS - 1) * RISE;               // 看台最上层踏面高度

    // ---- 楼梯豁口：两侧白色矮栏（沿叠带大坡面立起的细纸板）----
    for (int k = 0; k < 4; k++)
    {
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            float rMid = standA + TIERS * TREAD_D * 0.5f;
            float tr = aisleT[k] + sgn * (AISLE_W + 0.10f) / rMid;
            const int NP = 9;
            std::vector<glm::vec3> pts(NP), nrm(NP), rad(NP);
            for (int j = 0; j < NP; j++)
            {
                float u = (float)j / (NP - 1);
                float r = standA + u * TIERS * TREAD_D;         // 沿叠带坡面从内爬到外
                glm::vec2 p = superPt(tr, r, standB + u * TIERS * TREAD_D);
                glm::vec2 rd = p / (glm::length(p) + 1e-5f);
                pts[j] = glm::vec3(p.x, Y0 + u * TIERS * RISE, p.y);
                nrm[j] = glm::vec3(-rd.y, 0.0f, rd.x); // 面朝豁口（切向）
                rad[j] = glm::vec3(rd.x, 0.0f, rd.y);
            }
            Mesh* rail = makeBentBand(pts, nrm, rad, 0.0f, 0.85f,
                                      0.035f, glm::vec2(0.5f, 0.5f), 2.0f);
            add(root, "楼梯栏" + std::to_string(k) + "_" + std::to_string(sgn),
                rail, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
                glm::vec4(0.94f, 0.94f, 0.92f, 1.0f), g_cardTex);
        }
    }

    // ---- 顶收口带：米白，压住最上一级的背脊（微微外仰收口）----
    bandArc(0.0f, PI2, topR - 0.10f, topRb - 0.10f,
            topY - BOARD_T, 0.32f, 0.75f, 6.0f,
            g_cardTex, glm::vec4(0.96f, 0.94f, 0.89f, 1.0f), 1.0f, "顶收口带");

    // ---- 外墙：一整面竖直双层皮围墙（场外看是实心建筑，重量感兜底）----
    bandArc(0.0f, PI2, topR + 0.06f, topRb + 0.06f,
            0.05f, 1.5707963f, topY + 0.10f, 12.0f,
            g_shellTex, glm::vec4(1.0f), 1.0f, "看台外墙");

    // ---- 顶棚：帐篷式折纸棚（参考实拍纸模，尊重物理）----
    // 不是整圈悬空环：棚只罩两条长边看台的中段，是一段一段带拱形
    // 波浪的折纸棚；波谷处一根细纸棍从最高一级台面竖直撑到棚底
    // （纸模里的竹签/纸棍结构），前缘朝球场悬挑——纸的刚度挑得住
    auto roofSegment = [&](float t0, float t1, int arches)
    {
        const float PI_ = 3.1415926f;
        const int NP = 48;
        const float rFront = topR - 1.4f;            // 前缘半径（朝球场悬挑）
        const float rFrontB = topRb - 1.4f;
        const float yBase  = topY + 2.55f;           // 前缘基准高
        const float wave   = 0.55f;                  // 拱形波浪起伏（要一眼读出帐篷感）
        const float phi    = 0.55f;                  // 棚面坡向：前缘低、后缘高
        std::vector<glm::vec3> pts(NP), nrm(NP), rad(NP);
        for (int j = 0; j < NP; j++)
        {
            float u = (float)j / (NP - 1);
            float t = t0 + (t1 - t0) * u;
            // 前缘拱形波浪：波谷正好落在撑杆位置
            float y = yBase + wave * fabsf(sinf(PI_ * arches * u));
            glm::vec2 p = superPt(t, rFront, rFrontB);
            glm::vec2 r = p / (glm::length(p) + 1e-5f);
            pts[j] = glm::vec3(p.x, y, p.y);
            nrm[j] = glm::vec3(-r.x * sinf(phi), cosf(phi), -r.y * sinf(phi));
            rad[j] = glm::vec3(r.x, 0.0f, r.y);
        }
        // 棚面：从前缘向后延伸 2.2m 并爬升（双层皮带厚度）
        Mesh* seg = makeBentBand(pts, nrm, rad,
                                 2.2f * cosf(phi), 2.2f * sinf(phi),
                                 BOARD_T, glm::vec2(0.5f, 0.5f), 6.0f);
        Node* segNode = add(root, "顶棚段", seg, glm::vec3(0.0f), glm::vec3(0.0f),
                            glm::vec3(1.0f), glm::vec4(0.97f, 0.95f, 0.90f, 1.0f), g_wallTex);
        segNode->castShadow = true;                  // M3 阴影贴图：棚影落在看台上，方向随光源档位变
        // 细纸棍撑杆：从最高一级踏面竖直顶到棚底（kraft 竹签色）
        const float rPole = topR - 0.35f, rPoleB = topRb - 0.35f;
        const float slope = tanf(phi);
        for (int k = 0; k <= arches; k++)
        {
            float u = (float)k / arches;
            float t = t0 + (t1 - t0) * u;
            float yF = yBase + wave * fabsf(sinf(PI_ * arches * u));
            float yTop = yF + (rPole - rFront) * slope;
            glm::vec2 p = superPt(t, rPole, rPoleB);
            float h = yTop - topY;
            Node* pole = add(root, "顶棚撑杆", g_cyl, glm::vec3(p.x, topY, p.y),
                glm::vec3(0.0f), glm::vec3(0.13f, h, 0.13f),
                glm::vec4(0.82f, 0.66f, 0.46f, 1.0f), 0);
            pole->castShadow = true;                 // 撑杆的细影子是“纸模被竹签撑着”的关键证据
        }
    };
    const float segSpan = 1.40f;                     // 每段棚的角跨度（罩长边中段）
    roofSegment(-segSpan * 0.5f, segSpan * 0.5f, 4);
    roofSegment(3.1415926f - segSpan * 0.5f, 3.1415926f + segSpan * 0.5f, 4);

    // 广告牌：矮矮地立在两座球门后面的场边（不挡球门和看台）。
    // 不再是一块薄板：厚板面 + 上下深色包边 + 白色字条 + 后面两根支腿
    glm::vec4 adColors[4] = {
        glm::vec4(0.94f, 0.55f, 0.50f, 1.0f), glm::vec4(0.98f, 0.86f, 0.55f, 1.0f),
        glm::vec4(0.58f, 0.74f, 0.92f, 1.0f), glm::vec4(0.62f, 0.84f, 0.66f, 1.0f)
    };
    glm::vec4 adFrame(0.42f, 0.38f, 0.42f, 1.0f);
    glm::vec4 adLeg(0.91f, 0.87f, 0.79f, 1.0f);    // 支腿也是米白卡纸卷
    for (int s = 0; s < 2; s++)
    {
        float sg = (s == 0) ? -1.0f : 1.0f;
        std::string tag = (s == 0) ? "北" : "南";
        for (int i = 0; i < 4; i++)
        {
            float bx = -8.25f + i * 5.5f;
            float bz = sg * (GOAL_Z + GOAL_NET_D + 1.2f);
            Node* board = add(root, "广告牌_" + tag, nullptr, glm::vec3(bx, 0, bz),
                              glm::vec3(0, sg < 0 ? 0.0f : 180.0f, 0));
            add(board, "板面", g_box, glm::vec3(0, 0.55f, 0), glm::vec3(0),
                glm::vec3(5.5f, 1.0f, 0.24f), adColors[i]);
            add(board, "上沿", g_box, glm::vec3(0, 1.09f, 0), glm::vec3(0),
                glm::vec3(5.6f, 0.10f, 0.34f), adFrame);
            add(board, "下沿", g_box, glm::vec3(0, 0.05f, 0), glm::vec3(0),
                glm::vec3(5.6f, 0.10f, 0.34f), adFrame);
            add(board, "字条一", g_box, glm::vec3(0, 0.68f, 0.13f), glm::vec3(0),
                glm::vec3(3.4f, 0.16f, 0.02f), glm::vec4(0.99f, 0.97f, 0.93f, 1.0f));
            add(board, "字条二", g_box, glm::vec3(-0.5f, 0.44f, 0.13f), glm::vec3(0),
                glm::vec3(2.2f, 0.12f, 0.02f), glm::vec4(0.99f, 0.97f, 0.93f, 1.0f));
            add(board, "支腿_左", g_cyl, glm::vec3(-2.0f, 0, 0.20f), glm::vec3(0),
                glm::vec3(0.09f, 1.0f, 0.09f), adLeg);
            add(board, "支腿_右", g_cyl, glm::vec3(2.0f, 0, 0.20f), glm::vec3(0),
                glm::vec3(0.09f, 1.0f, 0.09f), adLeg);

            // 人物不能穿过广告牌：板是 5.5m 宽的薄墙，圆形碰撞圆会被
            // 人“绕”过去，所以用矩形碰撞盒（沿薄的方向推人）
            g_obstacleRects.push_back(glm::vec4(bx, bz, 2.8f, 0.35f));
        }
    }

    return root;
}

static Node* buildFieldProps(Node* root)
{
    // 角旗：球场四角各一根旗杆加一面小旗
    float cx = FIELD_W / 2 - 0.3f, cz = FIELD_L / 2 - 0.3f;
    float xs[4] = { -cx, cx, -cx, cx };
    float zs[4] = { -cz, -cz, cz, cz };
    for (int i = 0; i < 4; i++)
    {
        Node* flag = add(root, "角旗", nullptr, glm::vec3(xs[i], 0, zs[i]));
        add(flag, "旗杆", g_cyl, glm::vec3(0), glm::vec3(0), glm::vec3(0.06f, 1.5f, 0.06f),
            glm::vec4(0.9f, 0.9f, 0.9f, 1.0f));
        Node* cloth = add(flag, "旗面", g_box, glm::vec3(0.28f, 1.35f, 0), glm::vec3(0),
                          glm::vec3(0.55f, 0.34f, 0.02f), glm::vec4(0.93f, 0.45f, 0.42f, 1.0f));
        cloth->specular = glm::vec4(0.0f);

        // 旗杆也是障碍物，人物不能穿过去
        g_obstacleCircles.push_back(glm::vec3(xs[i], zs[i], 0.25f));
    }

    // 大纸旗：西北角一根旗杆挂一面大红旗（视觉焦点之一，替代原来的灯柱群）
    {
        float fx = -(OVAL_A + LANES * LANE_W + 12.0f);
        float fz = OVAL_B + LANES * LANE_W + 12.0f;
        Node* flagpole = add(root, "大旗杆", nullptr, glm::vec3(fx, 0, fz));
        add(flagpole, "杆", g_cyl, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.10f, 7.5f, 0.10f), glm::vec4(0.92f, 0.90f, 0.86f, 1.0f), 0);
        add(flagpole, "旗", g_box, glm::vec3(1.5f, 6.8f, 0), glm::vec3(0),
            glm::vec3(2.6f, 1.6f, 0.03f), glm::vec4(0.90f, 0.32f, 0.30f, 1.0f), 0);
        g_obstacleCircles.push_back(glm::vec3(fx, fz, 0.45f));
    }

    // 跳远设施：放在东侧直道正中的绿色环道里（z=0 处超椭圆切线正好
    // 笔直指北，沙坑和助跑道贴上去就是齐的，不会再歪）。
    // 环道带 x ∈ [28.76, 31.06]（跑道外沿 → 看台裙墙），布局参考俯视照片：
    //   靠跑道一侧是米色助跑道，紧挨着是牛皮纸沙坑，长轴都顺着跑道方向。
    // 整个单元用 yaw=90 建在 (29.9, 0, 0)：本地 +x = 世界 -z（沿跑道），
    // 本地 +z = 世界 +x（从跑道指向看台），局部 z 就是“离跑道的距离”
    {
        Node* jump = add(root, "跳远设施", nullptr, glm::vec3(29.9f, 0.02f, 0.0f),
                         glm::vec3(0, 90.0f, 0));
        // 助跑道：米色长纸带（世界 x 28.85 → 30.05，长 9m）
        add(jump, "助跑道", g_box, glm::vec3(0, 0.015f, -0.45f), glm::vec3(0),
            glm::vec3(9.0f, 0.05f, 1.3f), glm::vec4(0.90f, 0.82f, 0.62f, 1.0f), 0, false);
        // 起跳板：助跑道靠沙坑一侧的白色小纸条
        add(jump, "起跳板", g_box, glm::vec3(1.2f, 0.045f, 0.22f), glm::vec3(0),
            glm::vec3(0.40f, 0.06f, 0.22f), glm::vec4(0.97f, 0.95f, 0.90f, 1.0f), 0, false);
        // 沙坑沿（世界 x 30.0 → 31.0）
        add(jump, "沙坑沿", g_box, glm::vec3(0, 0.02f, 0.62f), glm::vec3(0),
            glm::vec3(6.6f, 0.06f, 1.05f), glm::vec4(0.84f, 0.77f, 0.63f, 1.0f), 0, false);
        // 沙面：牛皮纸 × 沙黄 tint
        add(jump, "沙坑", g_box, glm::vec3(0, 0.055f, 0.62f), glm::vec3(0),
            glm::vec3(6.3f, 0.06f, 0.82f),
            glm::vec4(0.95f, 0.85f, 0.62f, 1.0f), 0, false);
    }

    return root;
}

// ===============================================================
//  植物：不再沿椭圆等间距种一圈，而是模拟“校园绿化”的自然分布：
//    1) 四角的树丛（同种成丛、大小从中心向外递减，株距随机）
//    2) 少量随机散树
//    3) 贴地的灌木丛（点缀在跑道外侧铺装边）
//    4) 远处的树带（围着校园一圈，作为地平线前的背景林）
//  树在人物活动范围之外，不需要碰撞检测
// ===============================================================
// 固定种子的线性同余随机数：每次运行分布一致，方便截图/答辩复现
static unsigned int g_plantRng = 2024150155u;
static float plantRand()
{
    g_plantRng = g_plantRng * 1664525u + 1013904223u;
    return (float)((g_plantRng >> 8) & 0xFFFFFFu) / 16777216.0f;
}
static float plantRand(float a, float b) { return a + (b - a) * plantRand(); }

// ===============================================================
//  观众：人形纸片。每片观众是一张人形剪影卡纸（圆头圆肩小人，
//  剪影形状烘在 crowd_person.bmp 的 alpha 里，与树的剪影卡同一工艺），
//  站在看台踏面上朝向球场；固有色按 6 个色组染色（马克笔色块）。
//  全部是真实几何（绝不画进贴图）：按颜色合并成 6 张网格（1 次绘制/组）。
// ===============================================================
struct CrowdChip { glm::vec3 pos; glm::vec2 fwd; float w, h; };

static Mesh* makeCrowdGroup(const std::vector<CrowdChip>& chips)
{
    Mesh* m = new Mesh();
    for (const CrowdChip& c : chips)
    {
        glm::vec3 f(c.fwd.x, 0.0f, c.fwd.y);            // 朝球场（水平向内）
        glm::vec3 s(f.z, 0.0f, -f.x);                   // 侧向
        float hw = c.w * 0.5f;
        // 单张平面剪纸卡（alpha 抠出人形），卡片平面垂直于朝向（正面朝球场）。
        // 底边向下延伸 5.5cm——插进踏面里（pos 在踏面上方 2cm，净插入 3.5cm），
        // 和树插进底座是同一套“剪缝插纸”的物理，不再是浮在台阶上
        const float INSERT = 0.055f;
        glm::vec3 bl = c.pos - s * hw - glm::vec3(0, INSERT, 0);
        glm::vec3 br = c.pos + s * hw - glm::vec3(0, INSERT, 0);
        glm::vec3 tl = bl + glm::vec3(0, c.h + INSERT, 0);
        glm::vec3 tr = br + glm::vec3(0, c.h + INSERT, 0);
        glm::vec3 n = f;
        auto tri = [&](const glm::vec3& A, const glm::vec3& B, const glm::vec3& C,
                       const glm::vec2& ta, const glm::vec2& tb, const glm::vec2& tc)
        {
            m->points.push_back(A); m->points.push_back(B); m->points.push_back(C);
            for (int i = 0; i < 3; i++) m->normals.push_back(n);
            m->uvs.push_back(ta); m->uvs.push_back(tb); m->uvs.push_back(tc);
        };
        // UV：加载器会翻转 BMP（树卡片同款约定，v=1 是图片底边=脚），
        // 卡片底边取 v=1、顶边 v=0，人形才不会头朝下；
        // u 也对调：从场内（正面）看时 br 在画面左侧，u=0（图片左）落在
        // 画面左才不镜像——正面背面两个方向读起来都是端正的小人
        tri(bl, br, tr, glm::vec2(1, 1), glm::vec2(0, 1), glm::vec2(0, 0));
        tri(bl, tr, tl, glm::vec2(1, 1), glm::vec2(0, 0), glm::vec2(1, 0));
    }
    m->upload();
    return m;
}

static void buildCrowd(Node* root, float standA, float standB, float y0,
                       float rise, float treadD, int tiers,
                       const float* aisleT, float aisleHalf)
{
    const float PI2 = 6.2831853f;
    auto superPt = [](float t, float a, float b) {
        float c = cosf(t), sn = sinf(t);
        return glm::vec2((c < 0 ? -1.0f : 1.0f) * a * powf(fabsf(c), 2.0f / 3.0f),
                         (sn < 0 ? -1.0f : 1.0f) * b * powf(fabsf(sn), 2.0f / 3.0f));
    };

    // 观众色板：鲜亮干净的纸片色（红/姜黄/雾霾蓝/米白/草绿），
    // 比看台层色亮一档——远景看是撒在台阶上的彩色纸屑
    static const glm::vec4 CROWD_COLORS[5] = {
        glm::vec4(0.90f, 0.32f, 0.28f, 1.0f),   // 亮红
        glm::vec4(0.97f, 0.73f, 0.27f, 1.0f),   // 姜黄
        glm::vec4(0.50f, 0.66f, 0.84f, 1.0f),   // 雾霾蓝（提亮）
        glm::vec4(0.97f, 0.94f, 0.88f, 1.0f),   // 米白
        glm::vec4(0.58f, 0.76f, 0.44f, 1.0f),   // 草绿
    };
    std::vector<CrowdChip> groups[5];

    for (int i = 0; i < tiers; i++)
    {
        float ra = standA + i * treadD, rb = standB + i * treadD;
        float y = y0 + i * rise;
        float rMid = ra + treadD * 0.5f;
        // 成簇布点：每层若干"人群簇"（3~7 人挤在一起），簇与簇之间留空——
        // 参考实拍纸模的观众是几簇几簇的彩纸群，不是均匀撒点
        float peri = PI2 * rMid * 1.06f;                // 椭圆周长的近似（打折系数）
        int nClusters = (int)(peri / 9.0f) + 2;         // 每约 9 米一簇
        for (int cIdx = 0; cIdx < nClusters; cIdx++)
        {
            float tC = PI2 * (cIdx + plantRand() * 0.7f) / nClusters;
            int nIn = 3 + (int)(plantRand() * 4.0f);    // 每簇 3~6 人
            float d0 = treadD * (0.22f + 0.50f * plantRand());   // 全簇同一排深浅
            for (int j = 0; j < nIn; j++)
            {
                if (plantRand() > 0.92f) continue;      // 簇内也偶尔空一个座
                // 簇内间距约 0.62 米 + 抖动
                float t = tC + (j - (nIn - 1) * 0.5f) * (0.62f / rMid)
                        + (0.62f / rMid) * plantRand(-0.3f, 0.3f);
                bool inAisle = false;
                for (int k = 0; k < 4; k++)
                {
                    float dt = fabsf(t - aisleT[k]);
                    if (dt > PI2 * 0.5f) dt = PI2 - dt;
                    if (dt * rMid < aisleHalf + 0.45f) { inAisle = true; break; }
                }
                if (inAisle) continue;

                float d = d0 + treadD * 0.12f * plantRand(-1.0f, 1.0f);
                glm::vec2 p = superPt(t, ra + d, rb + d);
                glm::vec2 inw = -p / (glm::length(p) + 1e-5f);      // 朝球场
                // 朝向随机偏一点（±12°），人群才不像仪仗队
                float ya = plantRand(-0.21f, 0.21f);
                glm::vec2 fwd(inw.x * cosf(ya) - inw.y * sinf(ya),
                              inw.x * sinf(ya) + inw.y * cosf(ya));
                CrowdChip chip;
                chip.pos = glm::vec3(p.x, y + 0.02f, p.y);
                chip.fwd = fwd;
                // 尺寸放大：远看也能读出人形剪影（0.34 × 0.55 米基准，
                // 大人小孩 0.8~1.3 倍错落，宽高独立抖）
                chip.w = 0.34f * (0.80f + 0.50f * plantRand());
                chip.h = 0.55f * (0.80f + 0.50f * plantRand());
                groups[(int)(plantRand() * 4.999f)].push_back(chip);
            }
        }
    }

    // 插缝：每张人形卡插进踏面的地方一道细深色缝条（合并 1 张网格，1 次绘制），
    // 像剪刀在踏面上剪开的口子——小人从缝里插进去，不再是浮着的一片影子
    {
        Mesh* sm = new Mesh();
        for (int g = 0; g < 5; g++)
            for (const CrowdChip& c : groups[g])
            {
                glm::vec3 f(c.fwd.x, 0.0f, c.fwd.y);
                glm::vec3 s(f.z, 0.0f, -f.x);
                float sw = c.w * 0.62f, sd2 = 0.05f;         // 半宽 × 半深（细缝）
                glm::vec3 o = c.pos;                          // 就在人形脚下
                o.y -= 0.008f;                                // 贴住踏面防 z-fight
                glm::vec3 v0 = o - s * sw - f * sd2;
                glm::vec3 v1 = o + s * sw - f * sd2;
                glm::vec3 v2 = o + s * sw + f * sd2;
                glm::vec3 v3 = o - s * sw + f * sd2;
                glm::vec3 n(0.0f, 1.0f, 0.0f);
                glm::vec2 uv(0.1f, 0.1f);
                auto tri = [&](const glm::vec3& A, const glm::vec3& B, const glm::vec3& C)
                {
                    sm->points.push_back(A); sm->points.push_back(B); sm->points.push_back(C);
                    for (int i = 0; i < 3; i++) { sm->normals.push_back(n); sm->uvs.push_back(uv); }
                };
                tri(v0, v1, v2); tri(v0, v2, v3);
            }
        sm->upload();
        Node* cs = add(root, "观众插缝", sm, glm::vec3(0.0f), glm::vec3(0.0f),
                       glm::vec3(1.0f), glm::vec4(0.38f, 0.33f, 0.29f, 1.0f), g_cardTex, false);
        cs->castShadow = false;
    }

    for (int g = 0; g < 5; g++)
    {
        if (groups[g].empty()) continue;
        Mesh* mesh = makeCrowdGroup(groups[g]);
        // M3 阴影贴图下人形纸片投出真实的小影子（贴图 alpha 剔除透明区）
        add(root, "观众组" + std::to_string(g), mesh, glm::vec3(0.0f), glm::vec3(0.0f),
            glm::vec3(1.0f), CROWD_COLORS[g], g_crowdTex, true);
    }
}

// 某个位置是不是在“不能种树”的地方：跑道+铺装内、看台占地、灯柱旁
// 场景范围收缩到“露天体育馆 + 操场”本身，周围的普通校园楼不再建模，
// 远景换成一圈剪纸风格的城市高楼轮廓（见 buildBackground）
static bool inStandFootprint(float x, float z, float margin)
{
    // 椭圆看台：内沿 31.76/41.76（跑道铺装外侧），往外延伸约 10.5 米
    // （7 排台阶 + 后墙，含张拉膜的桅杆）。比跑道圈更靠内的情况不用管，
    // plantSpotValid 已经先排除了铺装圈以内
    const float a1 = 31.76f - margin, b1 = 41.76f - margin;
    const float a2 = 42.3f + margin,  b2 = 52.3f + margin;
    float sx1 = fabsf(x) / a1, sz1 = fabsf(z) / b1;
    if (sx1 * sx1 * sx1 + sz1 * sz1 * sz1 < 1.0f) return false;
    float sx2 = fabsf(x) / a2, sz2 = fabsf(z) / b2;
    return sx2 * sx2 * sx2 + sz2 * sz2 * sz2 < 1.0f;
}

static bool plantSpotValid(float x, float z, float margin)
{
    // 跑道外沿 + 铺装圈之外（超椭圆 |x/a|^3 + |z/b|^3 > 1）
    float a = 19.0f + 8 * 1.22f + 2.4f + 0.8f;   // ≈ 31.96
    float b = 29.0f + 8 * 1.22f + 2.4f + 0.8f;   // ≈ 41.96
    float sx = fabsf(x) / a, sz = fabsf(z) / b;
    if (sx * sx * sx + sz * sz * sz < 1.0f) return false;
    if (inStandFootprint(x, z, margin)) return false;
    // 高杆灯四角
    const float lx = 42.3f, lz = 52.3f;
    if ((fabsf(x) - lx) * (fabsf(x) - lx) + (fabsf(z) - lz) * (fabsf(z) - lz) < 9.0f) return false;
    return true;
}

// 树的落地高度：底座（超椭圆 a=64/b=76/k=2.4，与 buildGround 同参数）
// 以内的树站在底座顶面 y=0，以外的远景树站在“桌面” y=-2.44——
// 沙盘外面的背景林直接贴着桌面长，层次像立体贺卡的里外两页
static float groundY(float x, float z)
{
    const float a = 64.0f, b = 76.0f, k = 2.4f;
    float v = powf(fabsf(x) / a, k) + powf(fabsf(z) / b, k);
    return (v < 1.0f) ? 0.0f : -2.44f;
}

// ===============================================================
//  种一棵树：立体折纸树——整棵树的剪纸剪影从中缝切成左右两半，
//  分别印在两块有厚度（约 3.5cm）的薄纸板上，绕中缝对折成 V 字；
//  两组折角十字排布，任何方向看都是带折痕的立体纸板，
//  不再是两张平面贴图交叉的"广告板"。
//  type：0 阔叶 / 1 塔形松柏 / 2 高瘦杨树
// ===============================================================
static void plantTree(Node* root, int& count, const glm::vec3& pos, int type, float s,
                      const glm::vec3& rotDeg, bool detailed, bool shadow)
{
    Node* tree = add(root, "树" + std::to_string(++count), nullptr, pos, rotDeg);

    // 每棵树轻微的明暗变化，像两批同色卡纸剪出来的
    float v = plantRand(0.90f, 1.10f);
    glm::vec4 tint(v, v, v * 0.98f, 1.0f);

    // 卡片尺寸（整树宽 x 高，米）与贴图
    float w, h;
    GLuint tex;
    if (type == 1)      { w = 4.2f; h = 5.6f; tex = g_cardPine; }
    else if (type == 2) { w = 3.2f; h = 6.6f; tex = g_cardPoplar; }
    else                { w = 5.0f; h = 5.2f; tex = g_cardBroad; }

    glm::vec3 t(0, h * s * 0.5f - 0.15f * s, 0);      // 底边略埋进草地

    // 四块折板：两组对折（半角 foldA）十字排布。
    // 右半板印贴图右半、左半板印左半，中缝处拼回整棵树；
    // 树卡用"平面印刷"模式（unlit），剪影像印在卡纸上的墨色
    const float foldA = 25.0f;
    const float yaws[4] = { foldA, -foldA, 90.0f + foldA, 90.0f - foldA };
    for (int i = 0; i < 4; i++)
    {
        // 层级建模：臂节点先绕世界竖轴转向（yaw），纸板子节点再绕 x 轴立起——
        // 直接写 rot(90, yaw, 0) 受旋转顺序影响会把纸板转倒
        Node* arm = add(tree, "折板臂" + std::to_string(i), nullptr,
                        glm::vec3(0, 0, 0), glm::vec3(0, yaws[i], 0));
        Node* half = add(arm, "折板" + std::to_string(i),
                         (i % 2 == 0) ? g_treeHalfR : g_treeHalfL,
                         t, glm::vec3(90, 0, 0),
                         glm::vec3(w * 0.5f * s, 1.0f, h * s), tint, tex, shadow);
        half->unlit = true;
    }

    // 顶视纸片：俯瞰时补出树冠的一片圆纸（水平薄纸板，侧面被剔掉）
    Node* cardT = add(tree, "顶视纸片", g_treeTopDisc, glm::vec3(0, h * s * 0.55f, 0),
        glm::vec3(0), glm::vec3(w * s * 0.45f, 1.0f, w * s * 0.45f),
        tint, g_treeTop, shadow);
    cardT->unlit = true;
}

static Node* buildPlants(Node* root)
{
    int count = 0;
    std::vector<glm::vec2> placed;   // 已种下的树的位置：用于保证最小株距

    auto farFromTrees = [&](float x, float z, float minD) {
        for (size_t i = 0; i < placed.size(); i++)
        {
            float dx = placed[i].x - x, dz = placed[i].y - z;
            if (dx * dx + dz * dz < minD * minD) return false;
        }
        return true;
    };

    // ---- 1) 四角绿化丛：同种成丛，中心大、外圈小，株距随机 ----
    struct Grove { float x, z; int type; int n; float spread; };
    const Grove groves[] = {
        // 东北角 / 西北角
        {  36.0f, -51.0f, 0, 5, 6.5f }, {  24.0f, -53.5f, 1, 3, 4.5f }, {  44.0f, -36.0f, 2, 3, 4.0f },
        { -37.0f, -50.0f, 0, 5, 6.5f }, { -24.0f, -54.0f, 2, 3, 4.5f }, { -44.5f, -36.0f, 1, 3, 4.0f },
        // 东南角 / 西南角
        {  37.5f,  48.5f, 0, 5, 6.5f }, {  23.5f,  53.0f, 1, 3, 4.5f }, {  44.5f,  36.5f, 2, 3, 4.0f },
        { -37.5f,  48.0f, 0, 5, 6.5f }, { -23.0f,  52.5f, 2, 3, 4.5f }, { -44.5f,  36.0f, 1, 3, 4.0f },
        // 东西两侧看台南北两端外侧，各补两棵
        {  33.0f, -31.5f, 2, 2, 3.0f }, { -32.5f,  31.5f, 2, 2, 3.0f },
    };
    const int nGroves = (int)(sizeof(groves) / sizeof(groves[0]));
    for (int g = 0; g < nGroves; g++)
    {
        int got = 0;
        for (int attempt = 0; attempt < groves[g].n * 14 && got < groves[g].n; attempt++)
        {
            float ang = plantRand(0.0f, 6.2831853f);
            float rr = groves[g].spread * sqrtf(plantRand(0.0f, 1.0f));
            float x = groves[g].x + rr * cosf(ang);
            float z = groves[g].z + rr * sinf(ang);
            if (!plantSpotValid(x, z, 1.4f)) continue;
            if (!farFromTrees(x, z, 2.6f)) continue;

            // 中心树略高、边缘树略矮，再加一点随机起伏
            float s = (0.92f + 0.28f * (1.0f - rr / groves[g].spread)) * plantRand(0.90f, 1.06f);
            glm::vec3 rot(plantRand(-3.0f, 3.0f), plantRand(0.0f, 360.0f), plantRand(-3.0f, 3.0f));
            plantTree(root, count, glm::vec3(x, 0, z), groves[g].type, s, rot, true, true);
            placed.push_back(glm::vec2(x, z));
            got++;
        }
    }

    // ---- 2) 随机散树：不强求均匀，避开看台和已种的树 ----
    for (int k = 0, got = 0; k < 120 && got < 7; k++)
    {
        float x = plantRand(-52.0f, 52.0f), z = plantRand(-64.0f, 64.0f);
        if (!plantSpotValid(x, z, 2.2f)) continue;
        if (!farFromTrees(x, z, 4.2f)) continue;
        int type = (int)plantRand(0.0f, 2.999f);
        float s = plantRand(0.82f, 1.15f);
        glm::vec3 rot(plantRand(-3.0f, 3.0f), plantRand(0.0f, 360.0f), plantRand(-3.0f, 3.0f));
        plantTree(root, count, glm::vec3(x, groundY(x, z), z), type, s, rot, true, true);
        placed.push_back(glm::vec2(x, z));
        got++;
    }

    // ---- 3) 灌木丛：贴地的叶团，点缀在跑道外侧铺装边 ----
    for (int k = 0, got = 0; k < 150 && got < 14; k++)
    {
        float x = plantRand(-38.0f, 38.0f), z = plantRand(-48.0f, 48.0f);
        if (!plantSpotValid(x, z, 0.3f)) continue;
        if (!farFromTrees(x, z, 2.6f)) continue;
        float s = plantRand(0.85f, 1.35f);
        float bc = 0.78f + 0.18f * plantRand(0.0f, 1.0f);
        Node* bush = add(root, "灌木" + std::to_string(++count), nullptr,
                         glm::vec3(x, 0.30f * s, z), glm::vec3(0, plantRand(0.0f, 360.0f), 0));
        Node* blob = add(bush, "灌木球", g_leafSphere, glm::vec3(0), glm::vec3(0),
                         glm::vec3(1.7f * s, 0.95f * s, 1.5f * s),
                         glm::vec4(bc * 0.94f, bc, bc * 0.90f, 1.0f), g_leafTex);
        blob->castShadow = false;
        blob->outline = 1.0f;   // 灌木的深色割纸边
        blob->unlit = true;     // 平面印刷模式：灌木也是印好墨色的纸片
        placed.push_back(glm::vec2(x, z));
        got++;
    }

    // ---- 4) 远景树带：围校园一圈，分段的同种小群，作为地平线前的背景林 ----
    // 内圈半径留在底座外 12 米开外：贴太近会像“树种在看台顶上”
    int beltLeft = 0, beltType = 0;
    for (int i = 0; i < 58; i++)
    {
        float t = (i + 0.5f) / 58.0f * 6.2831853f + plantRand(-0.035f, 0.035f);
        float rf = plantRand(1.12f, 1.34f);
        float x = 70.0f * rf * cosf(t);
        float z = 84.0f * rf * sinf(t);
        if (beltLeft <= 0)
        {
            beltType = (int)plantRand(0.0f, 2.999f);
            beltLeft = 4 + (int)plantRand(0.0f, 4.0f);
        }
        beltLeft--;
        float s = plantRand(1.0f, 1.4f);
        glm::vec3 rot(0.0f, plantRand(0.0f, 360.0f), 0.0f);
        // 远景树不投影（影子落不到操场上，还省一遍阴影绘制）
        plantTree(root, count, glm::vec3(x, groundY(x, z), z), beltType, s, rot, false, false);
    }

    return root;
}

// ===============================================================
//  校园远景：教学楼 + 远山
//  操场外面不再是一片空白，而是“草坪 → 树带 → 教学楼 → 雾里的远山”
//  配上渐变天空，整个地平线就有了前后层次
// ===============================================================
// ===============================================================
//  场景远景：剪纸城市天际线
//  深大粤海校区体育场被城市高楼环抱（参考照片），场景范围收缩到
//  “露天体育馆 + 操场”之后，普通校园教学楼和远山不再建模，
//  远景只留一圈高低错落的“纸片高楼”剪影，雾会把它们洗成淡淡的轮廓
// ===============================================================
static Node* buildBackground(Node* root)
{
    struct TowerDef { float angDeg, dist, w, h, d; float g; };
    const TowerDef towers[] = {
        {  12.0f, 150.0f, 14.0f, 34.0f, 12.0f, 0.96f },
        {  28.0f, 168.0f, 10.0f, 58.0f, 10.0f, 0.88f },   // 最高的一栋（照片里的超高层）
        {  45.0f, 155.0f, 16.0f, 26.0f, 12.0f, 1.02f },
        {  95.0f, 160.0f, 14.0f, 30.0f, 12.0f, 0.94f },
        { 115.0f, 172.0f, 10.0f, 44.0f, 10.0f, 0.86f },
        { 150.0f, 158.0f, 18.0f, 22.0f, 12.0f, 1.00f },
        { 205.0f, 165.0f, 14.0f, 28.0f, 12.0f, 0.95f },
        { 235.0f, 172.0f, 10.0f, 40.0f, 10.0f, 0.88f },
        { 265.0f, 155.0f, 16.0f, 24.0f, 12.0f, 1.00f },
        { 315.0f, 160.0f, 14.0f, 36.0f, 12.0f, 0.92f },
        { 340.0f, 170.0f, 12.0f, 30.0f, 10.0f, 0.97f },
    };
    const int nTowers = (int)(sizeof(towers) / sizeof(towers[0]));
    for (int i = 0; i < nTowers; i++)
    {
        const TowerDef& t = towers[i];
        float rad = glm::radians(t.angDeg);
        float x = t.dist * cosf(rad), z = t.dist * sinf(rad);
        Node* node = add(root, "远景楼" + std::to_string(i), nullptr,
                         glm::vec3(x, 0, z), glm::vec3(0, t.angDeg + 90.0f, 0));

        // 立体贺卡式的楼：两片薄纸板从中间折开，像打开的贺卡立在桌上，
        // 顶边压一条白纸芯（剪开后露出的纸边）。楼不再是实心盒子，
        // 而是有"纸的厚度感"的剪片。
        // 纸艺规范：不再用灰蓝噪声盒——三色明亮卡纸轮换（雾霾蓝/米白/浅砖红），
        // t.g 做每栋的深浅手绘微差，雾会把它们统一洗成柔和的远景
        static const glm::vec3 towerPal[3] = {
            glm::vec3(0.74f, 0.81f, 0.89f),   // 雾霾蓝
            glm::vec3(0.94f, 0.91f, 0.85f),   // 米白
            glm::vec3(0.88f, 0.64f, 0.57f),   // 浅砖红
        };
        glm::vec3 tc = towerPal[i % 3] * t.g;
        glm::vec4 bodyC(tc.r, tc.g, tc.b, 1.0f);
        const float fold = 9.0f;                          // 每边折角（度）
        for (int hf = 0; hf < 2; hf++)
        {
            float sgn = (hf == 0) ? -1.0f : 1.0f;
            Node* half = add(node, "楼身折页" + std::to_string(hf), nullptr,
                             glm::vec3(0, 0, 0), glm::vec3(0, sgn * fold, 0));
            Mesh* faceMesh = makeBox(t.w * 0.5f, t.h, 0.7f, 6.0f);
            add(half, "纸板楼面", faceMesh, glm::vec3(sgn * t.w * 0.26f, t.h * 0.5f, 0),
                glm::vec3(0), glm::vec3(1.0f), bodyC, 0, false);
            Node* cap = add(half, "顶边白纸芯", g_box,
                            glm::vec3(sgn * t.w * 0.26f, t.h + 0.12f, 0), glm::vec3(0),
                            glm::vec3(t.w * 0.5f + 0.16f, 0.24f, 0.82f),
                            glm::vec4(0.97f, 0.95f, 0.90f, 1.0f), 0, false);
            cap->unlit = true;
        }

        // 屋顶：两片斜卡纸在屋脊相碰（浅坡折纸屋顶，比楼身深一档，
        // 阳面/阴面各一片，远看就是剪出来的纸房子）
        {
            glm::vec4 roofC(glm::min(tc.r * 0.80f, 1.0f), glm::min(tc.g * 0.80f, 1.0f),
                            glm::min(tc.b * 0.80f, 1.0f), 1.0f);
            Node* roof = add(node, "屋顶", nullptr, glm::vec3(0, t.h + 0.14f, 0));
            add(roof, "左坡", g_box, glm::vec3(0, 0.14f, -0.30f), glm::vec3(-15, 0, 0),
                glm::vec3(t.w * 0.70f, 0.08f, 0.80f), roofC, 0, false);
            add(roof, "右坡", g_box, glm::vec3(0, 0.14f, 0.30f), glm::vec3(15, 0, 0),
                glm::vec3(t.w * 0.70f, 0.08f, 0.80f), roofC, 0, false);
        }
    }
    return root;
}

// ===============================================================
//  通用人形角色：球员和守门员共用同一套骨架（第 2~6 层）。
//  球衣/短裤/球袜颜色由调用者传入，关节引用全部写进 rig，
//  main.cpp 可以对每个角色独立驱动动画
// ===============================================================
HumanoidRig buildHumanoid(Node* parent, const std::string& name, const glm::vec3& pos,
                          float yawDeg, const glm::vec4& jersey, const glm::vec4& shorts,
                          const glm::vec4& sock, bool bobHair)
{
    HumanoidRig rig;
    glm::vec4 skin(0.95f, 0.79f, 0.64f, 1.0f);
    glm::vec4 skinDark(0.90f, 0.73f, 0.58f, 1.0f);
    glm::vec4 hair(0.15f, 0.11f, 0.08f, 1.0f);
    glm::vec4 dark(0.27f, 0.23f, 0.27f, 1.0f);
    glm::vec4 white(0.98f, 0.96f, 0.91f, 1.0f);
    glm::vec4 boots(0.30f, 0.26f, 0.28f, 1.0f);

    // 第 2 层：角色根节点（整体位置与朝向由 main.cpp 每帧修改）
    Node* root = add(parent, name, nullptr, pos, glm::vec3(0, yawDeg, 0));
    rig.root = root;

    // 第 3 层：骨盆，所有肢体都挂在它下面
    Node* pelvis = add(root, "骨盆", nullptr, glm::vec3(0, 0.96f, 0));

    // 第 4 层：躯干（容器节点不带缩放，躯体的尺寸交给叶子节点）
    Node* torso = add(pelvis, "躯干", nullptr, glm::vec3(0, 0.36f, 0));
    rig.torso = torso;
    // 躯干体：上宽下窄的圆台（球衣），替换原来的方盒
    add(torso, "躯干体", g_torsoM, glm::vec3(0), glm::vec3(0),
        glm::vec3(0.40f, 1.0f, 0.24f), jersey);
    // 球衣元素：领口白环 + 肩头圆球（把圆台顶面边缘盖住，肩线更像人）+ 背后号码布
    add(torso, "领口", g_cyl, glm::vec3(0, 0.295f, 0), glm::vec3(0),
        glm::vec3(0.162f, 0.028f, 0.162f), white);
    add(torso, "肩头_左", g_sphere, glm::vec3(0.205f, 0.235f, 0), glm::vec3(0),
        glm::vec3(0.165f, 0.16f, 0.19f), jersey);
    add(torso, "肩头_右", g_sphere, glm::vec3(-0.205f, 0.235f, 0), glm::vec3(0),
        glm::vec3(0.165f, 0.16f, 0.19f), jersey);
    // 圆台背面是弧面（中段最靠后约 z=-0.134），号码牌整体外移到 z=-0.138，
    // 内侧面埋进球衣 6mm，避免原来的 -0.125 与弧面重叠产生穿模
    add(torso, "号码牌", g_box, glm::vec3(0, 0.14f, -0.138f), glm::vec3(0),
        glm::vec3(0.20f, 0.17f, 0.02f), white);
    add(torso, "号码条左", g_box, glm::vec3(0.030f, 0.14f, -0.150f), glm::vec3(0),
        glm::vec3(0.036f, 0.13f, 0.01f), dark);
    add(torso, "号码条右", g_box, glm::vec3(-0.030f, 0.14f, -0.150f), glm::vec3(0),
        glm::vec3(0.036f, 0.13f, 0.01f), dark);
    // 短裤：同样用圆台，上口藏在球衣下摆里面
    add(torso, "短裤", g_shortsM, glm::vec3(0), glm::vec3(0),
        glm::vec3(0.39f, 1.0f, 0.235f), shorts);

    // 第 5 层：脖子 + 头（叶子节点，可以安全地缩放）
    add(torso, "脖子", g_cyl, glm::vec3(0, 0.31f, 0), glm::vec3(0),
        glm::vec3(0.125f, 0.10f, 0.125f), skin);
    Node* head = add(torso, "头", g_sphere, glm::vec3(0, 0.52f, 0), glm::vec3(0),
                     glm::vec3(0.30f), skin);
    head->specular = glm::vec4(0.22f);

    if (bobHair)
    {
        // 齐肩短发：发帽 + 后脑发帘 + 两侧垂到肩头的发片 + 齐刘海
        Node* hairTop = add(torso, "头发", g_sphere, glm::vec3(0, 0.558f, -0.045f), glm::vec3(0),
                            glm::vec3(0.330f, 0.300f, 0.345f), hair);
        hairTop->specular = glm::vec4(0.08f);
        // 后脑发帘：一个竖向椭球，从头顶包到后脑、发尾圆润地垂到肩线（y≈0.29）
        add(torso, "头发_后", g_sphere, glm::vec3(0, 0.490f, -0.058f), glm::vec3(0),
            glm::vec3(0.328f, 0.400f, 0.245f), hair);
        // 两侧发片：贴着脸颊垂到肩头的发束，上端融进发帽、下端圆润收在肩线
        for (int side = 0; side < 2; side++)
        {
            float sx = (side == 0) ? 0.135f : -0.135f;
            add(torso, side == 0 ? "头发_侧左" : "头发_侧右", g_sphere,
                glm::vec3(sx, 0.475f, 0.005f), glm::vec3(0),
                glm::vec3(0.088f, 0.360f, 0.190f), hair);
        }
        // 齐刘海：横盖在额头，下沿停在眉毛上方
        Node* fringe = add(torso, "刘海", g_sphere, glm::vec3(0.0f, 0.650f, 0.082f), glm::vec3(0),
                           glm::vec3(0.235f, 0.100f, 0.150f), hair);
        fringe->specular = glm::vec4(0.06f);
    }
    else
    {
        // 短发：压扁、后移的球壳当发顶 + 一道齐刘海
        Node* hairTop = add(torso, "头发", g_sphere, glm::vec3(0, 0.555f, -0.052f), glm::vec3(0),
                            glm::vec3(0.312f, 0.270f, 0.312f), hair);
        hairTop->specular = glm::vec4(0.08f);
        Node* fringe = add(torso, "刘海", g_sphere, glm::vec3(0.0f, 0.645f, 0.078f), glm::vec3(0, 0, 0),
                           glm::vec3(0.21f, 0.085f, 0.15f), hair);
        fringe->specular = glm::vec4(0.06f);
    }

    // 五官：耳朵、眉毛、眼睛、鼻子、嘴（保持原样）
    add(torso, "耳_左", g_sphere, glm::vec3(0.150f, 0.515f, 0.0f), glm::vec3(0),
        glm::vec3(0.055f, 0.075f, 0.050f), skinDark);
    add(torso, "耳_右", g_sphere, glm::vec3(-0.150f, 0.515f, 0.0f), glm::vec3(0),
        glm::vec3(0.055f, 0.075f, 0.050f), skinDark);
    add(torso, "眉毛_左", g_box, glm::vec3(0.060f, 0.590f, 0.123f), glm::vec3(0, 0, -7),
        glm::vec3(0.085f, 0.020f, 0.022f), hair);
    add(torso, "眉毛_右", g_box, glm::vec3(-0.060f, 0.590f, 0.123f), glm::vec3(0, 0, 7),
        glm::vec3(0.085f, 0.020f, 0.022f), hair);
    add(torso, "眼睛_左", g_sphere, glm::vec3(0.060f, 0.553f, 0.130f), glm::vec3(0),
        glm::vec3(0.042f, 0.050f, 0.040f), dark);
    add(torso, "眼睛_右", g_sphere, glm::vec3(-0.060f, 0.553f, 0.130f), glm::vec3(0),
        glm::vec3(0.042f, 0.050f, 0.040f), dark);
    add(torso, "鼻子", g_sphere, glm::vec3(0, 0.515f, 0.146f), glm::vec3(0),
        glm::vec3(0.050f, 0.060f, 0.048f), skinDark);
    add(torso, "嘴", g_box, glm::vec3(0, 0.457f, 0.134f), glm::vec3(0),
        glm::vec3(0.075f, 0.018f, 0.020f), glm::vec4(0.58f, 0.27f, 0.24f, 1.0f));

    // 手臂：肩（关节节点） → 短袖袖筒 + 上臂皮肤 → 肘（带肘球） → 前臂 → 手
    for (int side = 0; side < 2; side++)
    {
        float sx = (side == 0) ? 0.245f : -0.245f;
        Node* shoulder = add(torso, side == 0 ? "肩_左" : "肩_右", nullptr,
                             glm::vec3(sx, 0.230f, 0));

        // 张开角写在子节点上（肩节点每帧会被 poseJoint 覆盖成摆臂角）
        Node* upper = add(shoulder, "上臂", nullptr, glm::vec3(0),
                          glm::vec3(0, 0, side == 0 ? 8.0f : -8.0f));
        add(upper, "袖筒", g_cylDown, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.168f, 0.155f, 0.168f), jersey);
        add(upper, "袖口", g_cylDown, glm::vec3(0, -0.150f, 0), glm::vec3(0),
            glm::vec3(0.174f, 0.040f, 0.174f), white);
        add(upper, "上臂体", g_cylDown, glm::vec3(0, -0.10f, 0), glm::vec3(0),
            glm::vec3(0.118f, 0.24f, 0.118f), skin);

        // 肘关节：前臂和手挂在它下面，跑步时前臂弯起更自然
        Node* elbow = add(upper, "肘", nullptr, glm::vec3(0, -0.30f, 0));
        add(elbow, "肘球", g_sphere, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.12f), skin);
        add(elbow, "前臂", g_cylDown, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.105f, 0.23f, 0.105f), skin);
        add(elbow, "手", g_sphere, glm::vec3(0, -0.265f, 0.01f), glm::vec3(0),
            glm::vec3(0.10f, 0.115f, 0.08f), skin);

        if (side == 0) { rig.armL = shoulder; rig.elbowL = elbow; }
        else           { rig.armR = shoulder; rig.elbowR = elbow; }
    }

    // 腿：髋关节 → 短裤腿 + 大腿 → 膝盖 → 球袜小腿 → 球鞋（鞋面 + 鞋底 + 鞋头）
    for (int side = 0; side < 2; side++)
    {
        float sx = (side == 0) ? 0.10f : -0.10f;

        Node* thigh = add(pelvis, side == 0 ? "大腿_左" : "大腿_右", nullptr,
                          glm::vec3(sx, 0, 0));
        add(thigh, "短裤腿", g_cylDown, glm::vec3(0, 0.02f, 0), glm::vec3(0),
            glm::vec3(0.205f, 0.19f, 0.205f), shorts);
        add(thigh, "大腿体", g_cylDown, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.165f, 0.44f, 0.165f), skin);

        Node* shin = add(thigh, "小腿", nullptr, glm::vec3(0, -0.44f, 0));
        add(shin, "膝盖", g_sphere, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.15f), skin);
        add(shin, "小腿体", g_cylDown, glm::vec3(0, -0.02f, 0), glm::vec3(0),
            glm::vec3(0.14f, 0.44f, 0.14f), sock);
        add(shin, "袜口", g_cylDown, glm::vec3(0), glm::vec3(0),
            glm::vec3(0.152f, 0.06f, 0.152f), sock);

        add(shin, "球鞋", g_box, glm::vec3(0, -0.455f, 0.06f), glm::vec3(0),
            glm::vec3(0.145f, 0.09f, 0.30f), boots);
        add(shin, "鞋底", g_box, glm::vec3(0, -0.503f, 0.06f), glm::vec3(0),
            glm::vec3(0.155f, 0.035f, 0.32f), white);
        add(shin, "鞋头", g_sphere, glm::vec3(0, -0.455f, 0.19f), glm::vec3(0),
            glm::vec3(0.14f, 0.09f, 0.10f), boots);

        if (side == 0) { rig.thighL = thigh; rig.shinL = shin; }
        else           { rig.thighR = thigh; rig.shinR = shin; }
    }

    return rig;
}

static Node* buildPlayer(Node* root, const glm::vec3& pos, float yawDeg)
{
    g_playerRig = buildHumanoid(root, "球员", pos, yawDeg,
                                glm::vec4(0.92f, 0.40f, 0.36f, 1.0f),   // 珊瑚红球衣
                                glm::vec4(0.36f, 0.40f, 0.54f, 1.0f),   // 灰蓝短裤
                                glm::vec4(0.98f, 0.96f, 0.91f, 1.0f),   // 米白球袜
                                true);                                  // 主角：齐肩短发
    g_player = g_playerRig.root;
    g_torso = g_playerRig.torso;
    g_thighL = g_playerRig.thighL;  g_shinL = g_playerRig.shinL;
    g_thighR = g_playerRig.thighR;  g_shinR = g_playerRig.shinR;
    g_armL = g_playerRig.armL;      g_armR = g_playerRig.armR;
    g_elbowL = g_playerRig.elbowL;  g_elbowR = g_playerRig.elbowR;
    return g_player;
}

// ===============================================================
//  白云：几团压扁的球叠在一起，高挂在天空
//  每团云有固定的风向/风速，updateClouds() 每帧按时间平移，
//  越过边界后从另一侧绕回，让云影在操场上循环飘过
// ===============================================================
struct CloudRig { Node* node; glm::vec3 base; glm::vec3 vel; };
static std::vector<CloudRig> g_clouds;

static Node* buildClouds(Node* root)
{
    // 纸艺版：5 朵剪纸云。每朵云 = 2~3 层水平剪纸叠出来的：
    // 剪影形状（白卡纸 + 深灰描边 + 平底）烘在 cloud_paper.bmp 的 alpha 里，
    // unlit 平面印刷；底层一片染淡蓝灰当"影子纸"，错位叠放露出纸的层次
    struct CloudDef { float shadowX, shadowZ, y, speed, scale; };
    const CloudDef defs[5] = {
        { -30.0f,   6.0f, 42.0f, 2.8f, 0.40f },
        {   6.0f,  14.0f, 44.0f, 3.2f, 0.44f },
        {  34.0f,  -8.0f, 41.0f, 2.6f, 0.36f },
        { -64.0f,  10.0f, 43.0f, 3.0f, 0.34f },
        {  66.0f,   2.0f, 42.0f, 2.9f, 0.40f },
    };
    glm::vec4 cloudWhite(1.0f, 1.0f, 1.0f, 1.0f);
    glm::vec4 cloudShadow(0.82f, 0.85f, 0.90f, 1.0f);   // 底层影子纸（染白卡纸）
    // 每朵云的剪纸模板：相对中心的 (dx, dy层高, 宽, 深)，宽:深 ≈ 剪影贴图的 2:1；
    // 层高是绝对米数——剪纸平面没有厚度，全靠错位读出"叠纸"的层次
    const float layers[3][4] = {
        {  3.0f, 0.0f, 26.0f, 12.0f },      // 底层影子纸（错位 3m）
        { -4.0f, 1.5f, 19.0f, 9.0f },       // 中层白卡纸
        {  5.0f, 2.8f, 12.0f, 6.0f },       // 顶层白卡纸
    };
    static Mesh* cloudQuad = nullptr;
    if (!cloudQuad) cloudQuad = makePlane(1.0f, 1.0f, 1.0f);   // 单位剪影面（整贴图铺满）
    for (int c = 0; c < 5; c++)
    {
        const CloudDef& d = defs[c];
        glm::vec3 pos(d.shadowX + 0.5f * d.y, d.y, d.shadowZ + 0.667f * d.y);
        Node* cloud = add(root, "云" + std::to_string(c), nullptr, pos);   // 第 2 层
        float S = d.scale;
        float dir = (c % 2 == 1) ? -1.0f : 1.0f;
        int nLayers = 2 + (c % 2);          // 有的云 2 层、有的 3 层
        for (int p = 0; p < nLayers; p++)
        {
            bool bottom = (p == 0);
            // 剪纸面向上再前倾 32°：俯瞰不缩没，侧看/平视能看到完整剪影
            Node* sheet = add(cloud, "云剪纸", cloudQuad,
                glm::vec3(layers[p][0] * S * dir, layers[p][1], layers[p][0] * S * 0.3f),
                glm::vec3(32.0f, dir * 14.0f * p, 0),
                glm::vec3(layers[p][2] * S, 1.0f, layers[p][3] * S),
                bottom ? cloudShadow : cloudWhite, g_cloudTex, false);
            sheet->unlit = true;
            sheet->castShadow = true;                // M3：剪纸云的影子（alpha 剔形）飘过场地
        }
        // 风：匀速沿 +x 吹，各团速度不同（只在 x 上飘，便于循环绕回）
        g_clouds.push_back({ cloud, pos, glm::vec3(d.speed, 0.0f, 0.0f) });
    }
    return root;
}

void updateClouds(float time)
{
    const float X_MIN = -110.0f, X_MAX = 110.0f;    // 越界后绕回，形成循环
    for (CloudRig& c : g_clouds)
    {
        glm::vec3 p = c.base + c.vel * time;
        float span = X_MAX - X_MIN;
        float x = fmodf(p.x - X_MIN, span);
        if (x < 0) x += span;
        p.x = X_MIN + x;
        c.node->local = glm::translate(glm::mat4(1.0f), p);
    }
}

Node* buildScene()
{
    g_root = new Node();
    g_root->name = "操场";

    buildGround(g_root);
    buildGoal(g_root, -GOAL_Z, 0.0f, "北");        // 北门：球网朝 -z
    buildGoal(g_root, +GOAL_Z, 180.0f, "南");      // 南门：球网朝 +z
    buildStands(g_root);
    buildFieldProps(g_root);
    buildPlants(g_root);
    buildBackground(g_root);   // 远景：折纸盒子楼群（盒子身 + 双坡折纸屋顶）
                                 // 不再放城市高楼天际线（要恢复就取消这行注释）
    buildClouds(g_root);
    buildPlayer(g_root, glm::vec3(0.0f, 0.0f, -8.0f), 180.0f);

    // 守门员：镇守北门，站在门线前 1.3 米处，面朝球场中心。
    // 位置和动画由 main.cpp 的 updateKeeper() 每帧驱动
    g_keeperRig = buildHumanoid(g_root, "守门员", glm::vec3(0.0f, 0.0f, -(GOAL_Z - 1.3f)), 0.0f,
                                glm::vec4(0.52f, 0.76f, 0.58f, 1.0f),   // 鼠尾草绿门将服
                                glm::vec4(0.42f, 0.44f, 0.50f, 1.0f),   // 灰色短裤
                                glm::vec4(0.98f, 0.86f, 0.45f, 1.0f));  // 鹅黄球袜
    g_keeper = g_keeperRig.root;

    // 足球：单独一个节点，位置由 main.cpp 里的物理更新
    g_ball = add(g_root, "足球", g_sphere, glm::vec3(0.4f, 0.2f, -9.6f), glm::vec3(0),
                 glm::vec3(0.4f), glm::vec4(1.0f), g_ballTex);
    g_ball->specular = glm::vec4(0.35f);
    g_ball->shininess = 48.0f;

    return g_root;
}

// ===============================================================
//  阴影矩阵：把任意点沿“光源 → 该点”的射线投影到 y=0 平面上
//  代入 w = Ly - Py 后得到下面的矩阵（实验 3.2 的推导结果）
// ===============================================================
glm::mat4 getShadowMatrix(const glm::vec3& lightPos)
{
    float Lx = lightPos.x, Ly = lightPos.y, Lz = lightPos.z;
    const float lift = 0.05f;            // 把影子抬高一点点，避免与地面 z-fighting

    // 行向量：x' = Ly*x - Lx*y ；y' = lift*(Ly - y) ；z' = Ly*z - Lz*y ；w' = Ly - y
    glm::mat4 m(0.0f);
    m[0][0] = Ly;          // 第 0 行
    m[1][0] = -Lx;

    m[1][1] = -lift;       // 第 1 行（y 恒等于 lift）
    m[3][1] = lift * Ly;

    m[1][2] = -Lz;         // 第 2 行
    m[2][2] = Ly;

    m[1][3] = -1.0f;       // 第 3 行（w' = Ly - y，用于透视除法）
    m[3][3] = Ly;
    return m;
}

// ===============================================================
//  递归绘制
// ===============================================================
void poseJoint(Node* n, float angleX)
{
    glm::mat4 m = glm::translate(glm::mat4(1.0f), n->pivot);
    m = glm::rotate(m, angleX, glm::vec3(1, 0, 0));
    n->local = glm::scale(m, n->restScale);
}

void drawNode(Node* n, const glm::mat4& parent, const glm::mat4& shadowMatrix,
              bool shadowPass, const ShaderLocs& loc)
{
    glm::mat4 world = parent * n->local;      // 子节点的世界矩阵 = 父 * 自己

    if (n->mesh != nullptr && (!shadowPass || n->castShadow))
    {
        glm::mat4 model = shadowPass ? shadowMatrix * world : world;

        glUniformMatrix4fv(loc.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(loc.useTexture, n->tex != 0 ? 1 : 0);
        glUniform4fv(loc.objectColor, 1, glm::value_ptr(n->color));
        glUniform4fv(loc.materialSpecular, 1, glm::value_ptr(n->specular));
        glUniform1f(loc.materialShininess, n->shininess);
        // 纸雕风格的逐节点属性：云是平面剪纸（不光照、影子淡）
        glUniform1i(loc.unlit, n->unlit ? 1 : 0);
        glUniform1f(loc.shadowStrength, n->shadowStrength);
        glUniform1f(loc.outline, n->outline);
        glUniform1f(loc.torn, n->torn);
        glUniform1f(loc.tornScale, n->tornScale);
        glUniform1f(loc.confetti, n->confetti);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, n->tex);
        glUniform1i(loc.texture, 0);

        n->mesh->draw();
    }

    for (size_t i = 0; i < n->children.size(); i++)
        drawNode(n->children[i], world, shadowMatrix, shadowPass, loc);
}

void drawScene(const glm::mat4& shadowMatrix, bool shadowPass, const ShaderLocs& loc)
{
    glUniform1i(loc.isShadow, shadowPass ? 1 : 0);
    drawNode(g_root, glm::mat4(1.0f), shadowMatrix, shadowPass, loc);
}
