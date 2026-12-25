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
static GLuint g_cardBroadPink = 0;    // 粉叶树剪影：阔叶（樱花粉印花卡纸）
static GLuint g_cardPinePink = 0;     // 粉叶树剪影：松柏
static GLuint g_cardPoplarPink = 0;   // 粉叶树剪影：杨树
static GLuint g_treeTopPink = 0;      // 粉叶树顶视树冠纸片
static GLuint g_treeTop = 0;          // 顶视树冠纸片（水平纸板用）
static GLuint g_cardTex = 0;
static GLuint g_coverTex = 0;         // 封面/书脊用：几乎无纹理的平滑厚卡纸         // 白卡纸（paperAsserts：看台台阶 / 裙墙 / 基座）
static GLuint g_corrTex = 0;         // 撕纹瓦楞纸（paperAsserts：纸板底座侧面）
static GLuint g_tapeTex = 0;         // 白色纸带（程序化水彩：撕口毛边 + 描边都画在贴图里）
static GLuint g_trackLineTex = 0;    // 分道线专用：干净连续的米白细纸带（无撕口断线）
static GLuint g_wallTex = 0;         // 手绘马克笔卡纸（横向笔触深浅变化，靠固有色染色）
static GLuint g_tierRedTex = 0;      // 座带印刷面·砖红（平涂+马克笔斑+勾线+剪口三层边）
static GLuint g_tierBlueTex = 0;     // 座带印刷面·雾霾蓝
static GLuint g_tierCreamTex = 0;    // 座带印刷面·米白（封边带/栏杆用）
static GLuint g_flagTex = 0;         // 纸板旗印刷面（树式套边，右缘白芯列供后皮采样）
static GLuint g_adTex[4] = {0};      // 场边挡板印刷面·红黄蓝绿（背面采右缘白芯列 → 米白）
static GLuint g_shellTex = 0;        // 外墙卡纸（门洞/窗带/板缝全在贴图里）
static GLuint g_cloudTex = 0;        // 剪纸云（白卡纸 + 深灰描边，alpha 剪影）
static GLuint g_crowdTex = 0;        // 人形纸片剪影（圆头圆肩，颜色靠固有色染）
static GLuint g_pageTex = 0;         // 书页顶面：极淡手绘地图线（干净暖米白底）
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
        g_laneLine[i] = makeTapeRing(a - 0.08f, b - 0.08f, a + 0.08f, b + 0.08f, OVAL_K, 96);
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
    // 球网：纸板化——三块网面贴"水彩画的细网格"卡纸，unlit 印刷模式
    //（网格是画在纸板上的，不吃灯光染色）
    g_netTex = loadBMPTexture("textures/net_card.bmp", true);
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
    // 粉叶树贴图（樱花粉印花卡纸，树形/纸芯/墨线与绿版完全同构；
    // 文件缺失就保持 0——那几棵树自动回退成绿色，不报错）
    g_cardBroadPink  = loadBMPTexture("textures/tree_broad_pink.bmp", false);
    g_cardPinePink   = loadBMPTexture("textures/tree_pine_pink.bmp", false);
    g_cardPoplarPink = loadBMPTexture("textures/tree_poplar_pink.bmp", false);
    g_treeTopPink    = loadBMPTexture("textures/tree_top_pink.bmp", false);
    if (!g_leafTex) g_leafTex = makeFoliageTexture(256);
    // paperAsserts 的卡纸家族：地面底座、看台台阶、跑道纸面、瓦楞基座
    g_cardTex = loadBMPTexture("textures/cardboard.bmp", true);
    g_coverTex = loadBMPTexture("textures/cover_card.bmp", true);
    if (!g_coverTex) printf("cover_card.bmp missing\n");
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
    g_flagTex = loadBMPTexture("textures/flag_card.bmp", true);
    const char* adFiles[4] = { "textures/ad_board_red.bmp", "textures/ad_board_yellow.bmp",
                               "textures/ad_board_blue.bmp", "textures/ad_board_green.bmp" };
    for (int i = 0; i < 4; i++)
        g_adTex[i] = loadBMPTexture(adFiles[i], true);
    g_shellTex = loadBMPTexture("textures/shell_wall.bmp", true);
    g_stairTex = loadBMPTexture("textures/aisle_stair.bmp", true);
    g_cloudTex = loadBMPTexture("textures/cloud_paper.bmp", false);   // 剪影贴图不平铺
    g_crowdTex = loadBMPTexture("textures/crowd_person.bmp", false);  // 人形剪影同样不平铺
    g_pageTex = loadBMPTexture("textures/page_map.bmp", true);        // 书页地图线平铺
    if (!g_tierRedTex) printf("tier_band_red.bmp missing - grandstand will be unprinted!\n");

    // 树用的平铺网格：与普通几何体同形状，只是 UV 重复次数不同
    g_barkCyl = makeCylinder(0.5f, 20, 0.0f, 1.0f, 1.0f, 2.0f);
    g_leafSphere = makeSphere(0.5f, 20, 14, 2.0f, 2.0f);
    g_leafCone = makeCone(0.5f, 0.0f, 12, 0.0f, 1.0f, 2.0f, 1.5f);
    g_hillSphere = makeSphere(0.5f, 24, 12, 10.0f, 5.0f);
}

// ===============================================================
//  摊开的厚绘本（M4 构图骨架 v3）：整个体育场沙盘放在书页中央。
//  书页平区顶面 y = -0.02，接替原纸板底座成为"地面"——
//  上面的跑道/草坪/看台一行坐标都不用改。
//  结构从上到下：
//   ① 页面弯板：每页 4 块斜板拼出"略向书脊弯曲"的顶面，
//      书脊处最低、16 米内渐渐抬平；贴极淡手绘地图线，
//      noiseScale=0 —— 完全干净的暖米白卡纸
//   ② 阶梯纸页：页面外侧垫 5 层、一层比一层收进，
//      书页前缘和右侧露出浅米色纸页厚度
//   ③ V 形书脊凹槽：两块深棕斜板相抵，页内缘之间一个明显的 V 谷
//   ④ 深棕硬壳封面：比书页宽出一圈的硬边托板
//  整本摊平摆在干净暖蓝背景前（背景由天空分支直接给色，无地面）
// ===============================================================
static Node* buildBook(Node* root)
{
    // 书页半宽/半长要罩住整个操场：看台外墙 ≈ 46.5/56.5，
    // 散树最远 ±52/±64，四角再留出书边。
    // 长宽比压到 1.17（原来 1.24）：书的比例更像真实摊开的绘本，
    // 南北两端仍留出 4 米以上的树冠余量
    const float PAGE_HW = 58.0f;     // 书页半宽（x，左右方向）
    const float PAGE_HL = 68.0f;     // 书页半长（z，顺着书脊方向）
    const float GUTTER  = 0.55f;     // 页内缘离书脊中线的半宽
    const float PAGE_T  = 0.30f;     // 页面弯板厚
    const int   PAGES   = 10;        // 阶梯纸页层数（翻倍，书芯更厚实）
    const float LAYER_T = 0.30f;     // 每层纸页厚
    const float LAYER_INSET = 0.16f; // 每层往里收的距离
    const float COVER_T = 0.60f;     // 深棕封面厚
    const float OVERHANG= 1.8f;      // 封面比书页宽出的一圈

    const float yTop = -0.02f;                     // 页面平区高度 = 原底座顶面
    const float yDip = -0.30f;                     // 书脊处页面的最低点（略弯）
    const float yStackTop = yDip - 0.10f;          // 阶梯页叠顶（藏在弯板之下）
    const float yCoverTop = yStackTop - PAGES * LAYER_T;

    const glm::vec4 pageCream (0.97f, 0.95f, 0.92f, 1.0f);   // 页面：干净暖米白（偏白，别发黄）
    const glm::vec4 layerA(0.95f, 0.93f, 0.89f, 1.0f);       // 阶梯纸页·浅米
    const glm::vec4 layerB(0.90f, 0.88f, 0.83f, 1.0f);       // 阶梯纸页·深一档
    const glm::vec4 spineDark (0.33f, 0.26f, 0.20f, 1.0f);   // V 形凹槽深棕
    const glm::vec4 spineWhite(1.00f, 0.99f, 0.97f, 1.0f);   // 书脊条：纯白，和页面的米白拉开差
    const glm::vec4 coverBrown(0.38f, 0.28f, 0.21f, 1.0f);   // 封面深棕

    // 页面纵向弯折的截面折点：书脊处最低，16 米内渐渐抬平。
    // 平区（|x|>14）正好罩住体育场占地，场上坐标不受弯曲影响；
    // 弯曲区（|x|<14）只会在书页四边的空白边距区露出来
    const float profX[5] = { GUTTER, 3.0f, 8.0f, 14.0f, PAGE_HW };
    const float profY[5] = { yDip, -0.22f, -0.10f, -0.04f, yTop };

    // ① + ② 左右页
    for (int s = 0; s < 2; s++)
    {
        float sgn = (s == 0) ? -1.0f : 1.0f;
        const char* tag = (s == 0) ? "左页" : "右页";

        // 页面弯板：4 块斜板拼出向书脊微弯的顶面（拼缝处法线突变，
        // 会被后处理勾成折痕线——正好像折出来的书页）
        for (int f = 0; f < 4; f++)
        {
            float x0 = profX[f], x1 = profX[f + 1];
            float y0 = profY[f], y1 = profY[f + 1];
            // 斜板绕 z 转的角度：外缘高、书脊端低（右页 +，左页镜像）
            float angDeg = glm::degrees(atan2f(y1 - y0, x1 - x0)) * sgn;
            Node* slab = add(root, std::string(tag) + "弯板" + std::to_string(f), g_box,
                glm::vec3(sgn * (x0 + x1) * 0.5f, (y0 + y1) * 0.5f - PAGE_T * 0.5f, 0.0f),
                glm::vec3(0.0f, 0.0f, angDeg),
                glm::vec3(x1 - x0, PAGE_T, PAGE_HL * 2.0f), pageCream, g_pageTex, false);
            slab->castShadow = false;
            slab->noiseScale = 0.0f;      // 干净卡纸：纸颗粒/水彩/马克笔全关
            slab->whiten = 0.72f;         // 管线末端拉回纸白（抵消提暖提饱和的黄移）
        }

        // 阶梯纸页：页面外侧垫 5 层、一层比一层收进，两种浅米交替——
        // 书页前缘和右侧立刻读出"一页一页"的厚度。
        // 只铺在平区（|x|>3），避免顶进弯曲的页面弯板
        for (int i = 0; i < PAGES; i++)
        {
            float inset = LAYER_INSET * (i + 1);
            float y = yStackTop - LAYER_T * (i + 0.5f);
            Node* layer = add(root, std::string(tag) + "页层" + std::to_string(i), g_box,
                glm::vec3(sgn * (3.0f + PAGE_HW - inset) * 0.5f, y, 0.0f),
                glm::vec3(0.0f),
                glm::vec3(PAGE_HW - inset - 3.0f, LAYER_T, PAGE_HL * 2.0f - inset * 1.4f),
                (i % 2 == 0) ? layerA : layerB, g_wallTex, false);
            layer->castShadow = false;
            layer->noiseScale = 0.0f;
            layer->whiten = 0.55f;        // 浅米色纸页：白一档但保留层次差
        }
    }

    // ③ V 形书脊凹槽：两块深棕斜板相抵，顶端压在页面最低点之下
    //    （绝不能高出页面，否则会从覆盖中缝的草坪里戳出来），
    //    底端伸进封面里，V 谷底部由深棕封面顶面自然封口。
    //    中缝在球场正下方被跑道/草坪盖住，只在书页四边的
    //    空白边距区露出来——正是摊开的绘本该有的样子
    const float lean   = 20.0f * 0.0174533f;
        const float vTopY  = yDip - 0.10f;                 // top edge: just under the page dip (same as before)
        const float vDrop  = vTopY - (yCoverTop - COVER_T * 0.5f); // vertical drop: reaches halfway into the cover
        const float vH     = vDrop / cosf(lean);           // board length along its axis, scales with page-stack thickness
        for (int s = 0; s < 2; s++)
        {
            float sgn = (s == 0) ? -1.0f : 1.0f;
            // keep the top edge at its original world position: center = top - (h/2)*axis
            glm::vec2 dirS(-sgn * sinf(lean), cosf(lean)); // board "up" direction (mirrored)
            glm::vec2 topPos(sgn * (0.55f - 0.65f * sinf(lean)), vTopY);
            glm::vec2 c2 = topPos - dirS * (vH * 0.5f);
            Node* wall = add(root, s == 0 ? "book spine wall L" : "book spine wall R", g_box,
                glm::vec3(c2.x, c2.y, 0.0f),
                glm::vec3(0.0f, 0.0f, sgn * 20.0f),
                glm::vec3(0.20f, vH, PAGE_HL * 2.0f), spineDark, 0, false);
            wall->castShadow = false;
            wall->noiseScale = 0.0f;
    }

    // ④ 深棕硬壳封面：整本最底下的硬边托板，四周宽出一圈，
    //    从任何角度看书页底下都压着一条深棕硬边
    // 封面分两块：前封板、后封板各罩一半，中间书脊条稍凹下——
    // 摊开的硬壳书封在书脊处折过去，顶面留一条折痕，
    // 侧面看也能读出封是两块硬板夹一条软脊
    const float boardW  = PAGE_HW + OVERHANG;  // 每块封板外缘（原整块的半宽）
    const float spineW  = 0.70f;               // 书脊条半宽（盖住两板接缝，不漏背景）
    const float spineDip = 0.05f;              // 脊顶比板顶凹下的深度 = 折痕
    for (int s = 0; s < 2; s++)
    {
        float sgn = (s == 0) ? -1.0f : 1.0f;
        Node* board = add(root, s == 0 ? "后封板" : "前封板", g_box,
            glm::vec3(sgn * (spineW + boardW) * 0.5f,
                      yCoverTop - COVER_T * 0.5f, 0.0f),
            glm::vec3(0.0f),
            glm::vec3(boardW - spineW, COVER_T, (PAGE_HL + OVERHANG) * 2.0f),
            coverBrown, g_coverTex, false);
        board->castShadow = false;
        board->noiseScale = 0.0f;
    }
    // 书脊条：两板之间，顶面凹 5cm 形成折痕；纯白色和深棕封面、米白页面都拉开差，好认
    Node* spineStrip = add(root, "书脊条", g_box,
        glm::vec3(0.0f, yCoverTop - COVER_T * 0.5f - spineDip * 0.5f, 0.0f),
        glm::vec3(0.0f),
        glm::vec3(spineW * 2.0f, COVER_T - spineDip, (PAGE_HL + OVERHANG) * 2.0f),
        spineWhite, g_coverTex, false);
    spineStrip->castShadow = false;
    spineStrip->noiseScale = 0.0f;

    return root;
}

// ===============================================================
//  地面：摊开的厚卡纸书 + 椭圆跑道 + 椭圆草坪 + 场地线
//  （不再有"地面"：书直接摆在干净暖蓝背景前，背景由天空分支给色）
// ===============================================================
static Node* buildGround(Node* root)
{
    // 摊开的厚绘本：体育场的"沙盘底盘"（页面顶面 y=-0.02）
    buildBook(root);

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

    // 扇贝波形参数：草坪边界和跑道外沿共用同一套（同波形同相位，
    // 整个操场外围是"同一个剪刀"剪出来的）
    const float SCAL_N = 144.0f;          // 整圈 144 个扇贝（整周期无缝）
    const float SCAL_AMP = 0.38f;         // 扇贝咬合深度

    // 跑道外沿：白色扇贝贴纸边（草坪边界的同款配方，方向反过来——
    // 白纸芯贴纸咬进米白走道，上面压一道深色墨线）。三层同波形平行套边：
    // 贴纸底（亮米白，外缘扇贝撕边）→ 墨线（贴着跑道边缘的手绘勾线）
    {
        Node* sticker = add(root, "跑道外沿贴纸", makeWavyRing(outerA, outerB, OVAL_K, 720,
                        0.10f, 0.0f, 0.34f, 0.55f * SCAL_AMP, SCAL_N, 0.0f),
            glm::vec3(0.0f, 0.012f, 0.0f), glm::vec3(0), glm::vec3(1.0f),
            glm::vec4(0.96f, 0.93f, 0.86f, 1.0f), g_cardTex, false);
        sticker->castShadow = false;
        Node* tol = add(root, "跑道外沿墨线", makeWavyRing(outerA, outerB, OVAL_K, 720,
                        0.02f, 0.0f, 0.13f, 0.60f * SCAL_AMP, SCAL_N, 0.0f),
            glm::vec3(0.0f, 0.032f, 0.0f), glm::vec3(0), glm::vec3(1.0f),
            glm::vec4(0.40f, 0.33f, 0.27f, 1.0f), g_cardTex, false);
        tol->castShadow = false;
    }

    // 白色分道线（比跑道基色高一点，避免 z-fighting）
    // 所有白线统一做成"水彩纸带"：贴图里直接画出撕口波浪毛边、纸芯白边
    // 和一条淡描边（像手工剪纸后描的线），几何上只是一张平铺的条/环，
    // 撕边完全由贴图 alpha 表现——不再用 shader discard 几何裁剪
    glm::vec4 white(0.97f, 0.95f, 0.90f, 1.0f);
    // 直线段的纸带网格（宽 0.20 米——卡通粗线，长度按需）
    Mesh* tapeL    = makeTapeStrip(FIELD_L, 0.20f);
    Mesh* tapeW    = makeTapeStrip(FIELD_W, 0.20f);
    Mesh* tapeArea = makeTapeStrip(5.0f, 0.20f);
    Mesh* tapeFront= makeTapeStrip(14.0f, 0.20f);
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

    // 草坪剪纸边界（树的边配方上场地）：草坪像一张剪出云朵扇贝边的
    // 绿卡纸——深色墨线（宽窄手绘起伏）→ 米白纸芯带 → 扇贝撕边剪影。
    // 两层环共用同一扇贝波形（同 N 同相位），平行起伏不散架
    {
        Node* cut = add(root, "草坪切口边", makeWavyRing(OVAL_A, OVAL_B, OVAL_K, 720,
                        0.10f, 0.60f * SCAL_AMP, 0.30f, SCAL_AMP, SCAL_N, 0.0f),
            glm::vec3(0.0f, 0.012f, 0.0f), glm::vec3(0), glm::vec3(1.0f),
            glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), g_cardTex, false);
        cut->castShadow = false;
        Node* ol = add(root, "草坪轮廓线", makeWavyRing(OVAL_A, OVAL_B, OVAL_K, 720,
                       0.0f, 0.0f, 0.14f, 0.60f * SCAL_AMP, SCAL_N, 0.0f),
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

    // ---- 外围底座的“手工装订”细节：切割虚线、折痕、十字插槽、
    //      剪纸矮灌木——把看台外的大片空白变成“这本贺卡正在制作中”的工作台 ----
    {
        const float PI2g = 6.2831853f;
        const float wallA = outerA + 7.9f;    // 看台外墙外皮（a 轴近似）
        const float wallB = outerB + 7.9f;
        auto sPt = [](float t, float a, float b) {   // 超椭圆布点（k=3，同全局）
            float u = cosf(t), v = sinf(t);
            float su = (u < 0) ? -1.0f : 1.0f, sv = (v < 0) ? -1.0f : 1.0f;
            float uu = su * powf(fabsf(u), 2.0f / 3.0f);
            float vv = sv * powf(fabsf(v), 2.0f / 3.0f);
            return glm::vec2(a * uu, b * vv);
        };
        glm::vec4 cutCol(0.72f, 0.64f, 0.52f, 1.0f);     // 切割线：比纸面深一档
        glm::vec4 creaseCol(0.88f, 0.84f, 0.74f, 1.0f);  // 折痕：很淡
        glm::vec4 slotCol(0.68f, 0.60f, 0.48f, 1.0f);    // 十字插槽
        unsigned int rng = 20261225u;
        auto rr = [&rng]() {
            rng = rng * 1664525u + 1013904223u;
            return (float)((rng >> 8) & 0xffffff) / 16777216.0f;
        };

        // ① 剪纸植被块：大小/形状不一的波浪剪影纸片——小的还是剪纸灌木，
        //    大的直接铺成"画在书页上的草坪"（四角最大的一块约半个操场大）。
        //    每块由 2~4 层深浅不同的植物绿拼成（苔绿/草绿/黄绿/灰绿/青绿），
        //    层层缩小、错位、换波浪，像几种植物长在同一丛里。
        //    先铺草块、记下"脚印"，后面的虚线/插槽/小路才能绕开它们
        {
            const glm::vec4 plantPal[5] = {
                glm::vec4(0.33f, 0.44f, 0.28f, 1.0f),   // 深苔绿
                glm::vec4(0.46f, 0.58f, 0.34f, 1.0f),   // 草绿
                glm::vec4(0.58f, 0.68f, 0.40f, 1.0f),   // 黄绿
                glm::vec4(0.52f, 0.60f, 0.44f, 1.0f),   // 灰绿（鼠尾草）
                glm::vec4(0.40f, 0.55f, 0.42f, 1.0f),   // 青绿
            };
            struct VegFoot { glm::vec2 c; float rx, rz, yaw; };  // 底层椭圆脚印
            std::vector<VegFoot> veg;
            // 一块植被 = 底层最大最深，往上逐层缩小、错位、换色换波浪。
            // rLong/rShort：椭圆长/短半轴（形状不一）；yTier：这一档的高度起点，
            // 小块压在大块上面时不打架（每层只差 7mm，同档内不重叠）。
            // pal/palN：这一块的植物色板（草丛用绿系，花丛用粉/黄系）
            auto vegPatch = [&](glm::vec2 c, float rLong, float rShort,
                                float yawDeg, int layers, float ampK, int wnBase,
                                float yTier, const glm::vec4* pal, int palN)
            {
                for (int l = 0; l < layers; l++)
                {
                    float shrink = 1.0f - 0.30f * (float)l;      // 1 / 0.7 / 0.4 / 0.1
                    float rx = rShort * shrink;
                    float rz = rLong * shrink;
                    glm::vec2 p = c + glm::vec2(rr() - 0.5f, rr() - 0.5f)
                                    * (rLong * 0.30f * shrink);
                    int wn = wnBase + (int)(rr() * 3.0f) - 1;    // 波浪数 ±1，形状各异
                    float ph = rr() * PI2g;
                    float amp = ampK * (0.8f + rr() * 0.5f);
                    int palIdx = (l == 0) ? ((rr() < 0.5f || palN < 3) ? 0 : 1)  // 底层用深色
                                           : 2 + (int)(rr() * (palN - 2.0f));    // 内层随机浅色
                    if (palIdx >= palN) palIdx = palN - 1;
                    if (l == 0) veg.push_back({ p, rx, rz, yawDeg * 0.0174533f });
                    Node* n = add(root, "剪纸植被块", makeWavyRing(0.02f, 0.02f, OVAL_K, 72,
                                  0.0f, 0.0f, 1.0f, amp, (float)wn, ph),
                        glm::vec3(p.x, yTier + 0.004f * l, p.y),
                        glm::vec3(0, yawDeg, 0), glm::vec3(rx, 1.0f, rz),
                        pal[palIdx], g_cardTex, false);
                    n->unlit = true;
                }
            };

            // 四角的大草坪块：长半轴 9.5~12 米（约半个操场），长轴顺对角线
            // 朝外铺成椭圆，既避开看台外墙也留在书页边距内；4 层植物色
            for (int k = 0; k < 4; k++)
            {
                float t = 0.7853982f + PI2g * 0.25f * k + (rr() - 0.5f) * 0.10f;
                glm::vec2 p0 = sPt(t, wallA, wallB);
                glm::vec2 dir = glm::normalize(p0);
                float rLong = 9.5f + rr() * 2.5f;
                glm::vec2 c = p0 + dir * (rLong * 1.5f + 2.0f);
                float yaw = atan2f(dir.x, dir.y) * 57.2958f;     // 椭圆长轴朝外
                vegPatch(c, rLong, rLong * 0.72f, yaw, 4, 0.26f, 8 + k % 3, 0.005f, plantPal, 5);
            }

            // 中块 6 个：3~6 米，随机方向随机椭圆度，3 层
            for (int i = 0; i < 6; i++)
            {
                float t = PI2g * (i + 0.5f) / 6.0f + 0.9f + (rr() - 0.5f) * 0.30f;
                float off = 2.4f + rr() * 6.0f;
                glm::vec2 c = sPt(t, wallA + off, wallB + off);
                float r = 3.0f + rr() * 3.0f;
                vegPatch(c, r, r * (0.72f + rr() * 0.4f), rr() * 360.0f, 3, 0.30f,
                         6 + i % 4, 0.024f, plantPal, 5);
            }

            // 小灌木 14 个：0.9~1.9 米，还是原来那套剪刀语言，2 层
            for (int i = 0; i < 14; i++)
            {
                float t = PI2g * i / 14.0f + 0.35f + (rr() - 0.5f) * 0.30f;
                float off = 2.2f + rr() * 6.6f;
                glm::vec2 c = sPt(t, wallA + off, wallB + off);
                float r = 0.9f + rr() * 1.0f;
                vegPatch(c, r, r * (0.8f + rr() * 0.4f), rr() * 360.0f, 2, 0.35f,
                         6 + i % 3, 0.036f, plantPal, 5);
            }

            // 花丛点缀：粉/黄的小色块，像散在书页上的花朵——不用很大，
            // 2~3 层小波浪片，一半贴着大草坪块边缘（花坛）、一半随机散。
            // 也登记进 veg 脚印，小路虚线碰到花丛同样断开
            {
                const glm::vec4 pinkPal[3] = {
                    glm::vec4(0.80f, 0.44f, 0.54f, 1.0f),   // 深粉
                    glm::vec4(0.89f, 0.60f, 0.67f, 1.0f),   // 粉
                    glm::vec4(0.94f, 0.74f, 0.78f, 1.0f),   // 浅粉（花心）
                };
                const glm::vec4 goldPal[3] = {
                    glm::vec4(0.84f, 0.64f, 0.24f, 1.0f),   // 深黄
                    glm::vec4(0.91f, 0.76f, 0.35f, 1.0f),   // 黄
                    glm::vec4(0.95f, 0.85f, 0.52f, 1.0f),   // 浅黄（花心）
                };
                std::vector<glm::vec2> flowerSpots;     // 已摆的花丛中心：彼此散开
                for (int i = 0; i < 26; i++)
                {
                    const glm::vec4* pal = (i % 2 == 0) ? pinkPal : goldPal;
                    bool big = (i % 4 == 3);            // 每 4 丛 1 丛大花坛
                    glm::vec2 c;
                    if (i < 8 && veg.size() >= 4)
                    {
                        // 贴着四角大草坪块的边缘摆：像草坪边上开的一圈花
                        const VegFoot& f = veg[i];          // 前 4 个脚印就是大块
                        float ang = rr() * PI2g;
                        float rad = f.rz * (0.95f + rr() * 0.25f);
                        c = f.c + glm::vec2(cosf(ang), sinf(ang)) * rad;
                        // 摆出页边或摆进操场就退回环形带随机点
                        float ee = powf(fabsf(c.x) / (wallA + 1.5f), 3.0f)
                                 + powf(fabsf(c.y) / (wallB + 1.5f), 3.0f);
                        if (fabsf(c.x) > 54.0f || fabsf(c.y) > 64.0f || ee < 1.0f)
                            c = glm::vec2(1e9f, 0.0f);      // 标记无效，走下面的随机布点
                    }
                    if (c.x > 1e8f || !(i < 8 && veg.size() >= 4))
                    {
                        bool ok = false;
                        for (int tries = 0; tries < 20 && !ok; tries++)
                        {
                            float t = rr() * PI2g;
                            float off = 2.2f + rr() * 7.5f;
                            c = sPt(t, wallA + off, wallB + off);
                            if (fabsf(c.x) > 54.0f || fabsf(c.y) > 64.0f) continue;
                            float ee = powf(fabsf(c.x) / (wallA + 1.5f), 3.0f)
                                     + powf(fabsf(c.y) / (wallB + 1.5f), 3.0f);
                            if (ee < 1.0f) continue;        // 不摆进操场
                            for (const glm::vec2& q : flowerSpots)  // 不叠在别的花丛上
                                if (glm::length(c - q) < (big ? 5.5f : 2.8f))
                                { ok = false; break; }
                            if (ok) break;
                            ok = true;                      // 距离检查通过
                        }
                        if (!ok) continue;
                    }
                    // 小丛 0.45~1.1m；大花坛 1.1~2.1m（小丛的 2~3 倍）、
                    // 多一层花色、波数随尺寸加大（扇贝不至于太大块）
                    float r = big ? (1.1f + rr() * 1.0f) : (0.45f + rr() * 0.65f);
                    int layers = big ? 4 : ((rr() < 0.35f) ? 3 : 2);
                    vegPatch(c, r, r * (0.8f + rr() * 0.4f), rr() * 360.0f, layers,
                             big ? 0.30f : 0.42f, big ? 9 + i % 3 : 6 + i % 3,
                             0.044f, pal, 3);
                    flowerSpots.push_back(c);
                }
            }

            // 绕行测试：点落在某个草块椭圆里吗（m 是余量系数，1.3 ≈ 多留 30%）
            auto inVeg = [&](const glm::vec2& p, float m) {
                for (const VegFoot& f : veg)
                {
                    float cs = cosf(f.yaw), sn = sinf(f.yaw);
                    glm::vec2 d = p - f.c;
                    float lx = d.x * cs - d.y * sn;              // 转回草块本地坐标
                    float lz = d.x * sn + d.y * cs;
                    if (lx * lx / (f.rx * f.rx) + lz * lz / (f.rz * f.rz) < m * m)
                        return true;
                }
                return false;
            };

        // ② 两圈虚线环：外圈是“裁切参考线”（深），内圈是“对折折痕”（淡）。
        //    遇到草块就跳过——虚线像真的裁切参考线一样绕开贴好的纸片
        for (int ring = 0; ring < 2; ring++)
        {
            float off = 2.4f + ring * 1.7f;
            int nDash = (ring == 0) ? 64 : 44;
            for (int i = 0; i < nDash; i++)
            {
                float t = PI2g * (float)i / nDash;
                glm::vec2 p = sPt(t, wallA + off, wallB + off);
                glm::vec2 p2 = sPt(t + 0.02f, wallA + off, wallB + off);
                if (inVeg(p, 1.30f) || inVeg(p2, 1.30f)) continue;   // 绕开草块
                glm::vec2 tg = p2 - p;                       // 切向（虚线顺着环走）
                float yaw = atan2f(-tg.y, tg.x) * 57.2958f;
                float dl = (ring == 0) ? 1.05f : 1.45f;
                add(root, (ring == 0 ? "切割虚线" : "折痕虚线"), g_box,
                    glm::vec3(p.x, 0.006f, p.y), glm::vec3(0, yaw, 0),
                    glm::vec3(dl, 0.012f, (ring == 0) ? 0.10f : 0.07f),
                    (ring == 0) ? cutCol : creaseCol, 0, false);
            }
        }

        // ③ 十字插槽：8 个散布的“插口”，两个细条十字交叉压在纸面上
        //    （同样绕开草块，插槽是留给还没插装的零件的）
        for (int i = 0; i < 8; i++)
        {
            float t = PI2g * (i + 0.5f) / 8.0f + (rr() - 0.5f) * 0.14f;
            float off = 3.4f + rr() * 2.6f;
            glm::vec2 p = sPt(t, wallA + off, wallB + off);
            if (inVeg(p, 1.30f)) continue;
            float yaw = rr() * 180.0f;
            add(root, "十字插槽横", g_box, glm::vec3(p.x, 0.006f, p.y),
                glm::vec3(0, yaw, 0), glm::vec3(0.62f, 0.012f, 0.13f), slotCol, 0, false);
            add(root, "十字插槽纵", g_box, glm::vec3(p.x, 0.010f, p.y),
                glm::vec3(0, yaw + 90.0f, 0), glm::vec3(0.62f, 0.012f, 0.13f), slotCol, 0, false);
        }

        // ④ 黑色虚线小路：像地图上特意画出来的几条主道——弯曲的虚线，
        //    走向连续（同一条水彩纸带贴图，和跑道线/球场线一个语言）。
        //    每条路 = 一条二次贝塞尔曲线（两端在书页空白区，中点拱出去
        //    形成弯），沿弧长"画 1.15 米、空 0.85 米"铺虚线段；
        //    碰到植被块脚印就断开，绝不盖在草块上
        {
            glm::vec4 pathCol(0.16f, 0.15f, 0.13f, 1.0f);    // 近黑炭色
            Mesh* roadDash = makeTapeStrip(1.15f, 0.30f);    // 一段虚线（全部共用）
            auto onRoad = [&](const glm::vec2& p) {          // 这点能铺路吗
                if (fabsf(p.x) < 6.0f || fabsf(p.x) > 52.5f) return false;
                if (fabsf(p.y) > 62.5f) return false;        // 书页平区内
                float ee = powf(fabsf(p.x) / (wallA + 3.0f), 3.0f)
                         + powf(fabsf(p.y) / (wallB + 3.0f), 3.0f);
                return ee >= 1.0f;                           // 操场外 3 米
            };
            auto bezier = [](const glm::vec2& A, const glm::vec2& M,
                             const glm::vec2& B, float t) {
                float u = 1.0f - t;
                return u * u * A + 2.0f * u * t * M + t * t * B;
            };
            glm::vec2 roadMids[4];
            int nRoads = 0;
            for (int k = 0; k < 200 && nRoads < 4; k++)
            {
                // 端点直接取在操场外墙外的环形空白带上（两个随机角度、
                // 相隔 50°~125°），向外拱成弯——保证道路贴着页边绕行
                float tA = rr() * PI2g;
                float tB = tA + (0.9f + rr() * 1.3f) * ((rr() < 0.5f) ? 1.0f : -1.0f);
                float oA = 5.0f + rr() * 5.0f, oB = 5.0f + rr() * 5.0f;
                glm::vec2 A = sPt(tA, wallA + oA, wallB + oA);
                glm::vec2 B = sPt(tB, wallA + oB, wallB + oB);
                if (!onRoad(A) || !onRoad(B)) continue;
                glm::vec2 ab = B - A;
                float len = glm::length(ab);
                if (len < 40.0f) continue;
                glm::vec2 midPt = (A + B) * 0.5f;
                glm::vec2 M = midPt                            // 中点向外拱 → 弯曲主道
                    + glm::normalize(midPt + glm::vec2(1e-3f, 0.0f)) * len * (0.25f + rr() * 0.25f);
                bool ok = true;
                for (int s = 0; s <= 40 && ok; s++)          // 整条曲线都要能走
                    if (!onRoad(bezier(A, M, B, (float)s / 40.0f))) ok = false;
                for (int q = 0; q < nRoads && ok; q++)       // 主道之间离得开
                    if (glm::length(M - roadMids[q]) < 16.0f) ok = false;
                if (!ok) continue;
                roadMids[nRoads++] = M;

                // 沿弧长铺虚线：画 1.15 米、空 0.85 米；进草块脚印就断开、
                // 出来后重新起笔（保证虚线永远不压在植被上）
                const float dashLen = 1.15f, gapLen = 0.85f;
                float acc = 0.0f;
                bool drawing = true;
                float need = dashLen;
                glm::vec2 prev = A;
                for (int s = 1; s <= 400; s++)
                {
                    float t = (float)s / 400.0f;
                    glm::vec2 p = bezier(A, M, B, t);
                    glm::vec2 tg = 2.0f * (1.0f - t) * (M - A) + 2.0f * t * (B - M);
                    float d = glm::length(p - prev);
                    prev = p;
                    if (inVeg(p, 1.30f))                     // 碰到植被：断开重置节奏
                    {
                        acc = 0.0f; drawing = true; need = dashLen;
                        continue;
                    }
                    acc += d;
                    if (drawing && acc >= need)
                    {
                        glm::vec2 dir = tg / (glm::length(tg) + 1e-5f);
                        glm::vec2 c = p - dir * (dashLen * 0.5f); // 段中点
                        Node* dn = add(root, "小路虚线", roadDash,
                            glm::vec3(c.x, 0.020f, c.y),
                            glm::vec3(0, atan2f(dir.x, dir.y) * 57.2958f, 0),
                            glm::vec3(1.0f), pathCol, 0, false);
                        dn->tex = g_tapeTex;                 // 撕口毛边在纸带贴图里
                        dn->torn = 0.0f;
                        dn->unlit = true;
                        drawing = false; need = gapLen; acc = 0.0f;
                    }
                    else if (!drawing && acc >= need)
                    {
                        drawing = true; need = dashLen; acc = 0.0f;
                    }
                }
            }
        }
    }
    }

    return root;
}

// ===============================================================
//  球门：门框（第 3~4 层）+ 三面球网（第 4~5 层）
//  zLine：球门线所在 z；yawDeg 决定球网朝哪边张开（永远背对球场中心）
// ===============================================================
static Node* buildGoal(Node* root, float zLine, float yawDeg, const std::string& tag)
{
    // 纸板门框：和球网同一套语言——杆件全部换成双层皮卡纸板
    //（makeBentBand 两片皮分开露纸厚），宽面朝球场/球网方向，
    // 整片门框像一张剪出来立起的纸板框架
    const float PW = 0.16f;                          // 杆件板宽
    const float BT  = 0.05f;                         // 双层皮间距（纸厚）
    const float hd = GOAL_NET_D, hb = GOAL_BACK_H;
    glm::vec4 postColor(0.96f, 0.94f, 0.89f, 1.0f);  // 米白卡纸

    Node* goal = add(root, "足球门_" + tag, nullptr, glm::vec3(0, 0, zLine),
                     glm::vec3(0, yawDeg, 0));                        // 第 2 层

    Node* frame = add(goal, "门框", nullptr);                         // 第 3 层

    // 竖直纸板杆：下缘线沿 y，板宽沿 x 展开，宽面朝 ±z
    auto postBar = [&](float x, float y0, float y1, float z0, const char* name)
    {
        std::vector<glm::vec3> pts = { glm::vec3(x - PW * 0.5f, y0, z0),
                                       glm::vec3(x - PW * 0.5f, y1, z0) };
        std::vector<glm::vec3> nrm = { glm::vec3(0, 0, 1), glm::vec3(0, 0, 1) };
        std::vector<glm::vec3> rad = { glm::vec3(1, 0, 0), glm::vec3(1, 0, 0) };
        Node* n = add(frame, name,
            makeBentBand(pts, nrm, rad, PW, 0.0f, BT, glm::vec2(0.5f, 0.5f), 0.0f),
            glm::vec3(0), glm::vec3(0), glm::vec3(1.0f), postColor, g_cardTex);
        n->unlit = true;                     // 和球网一样：印刷模式不吃灯
        n->specular = glm::vec4(0.0f);
    };
    // 水平纸板杆：下缘线沿 x，板高沿 y 展开，宽面朝 ±z
    auto spanBar = [&](float y0, float z0, const char* name)
    {
        std::vector<glm::vec3> pts = { glm::vec3(-GOAL_W / 2 - PW * 0.5f, y0, z0),
                                       glm::vec3(GOAL_W / 2 + PW * 0.5f, y0, z0) };
        std::vector<glm::vec3> nrm = { glm::vec3(0, 0, 1), glm::vec3(0, 0, 1) };
        std::vector<glm::vec3> rad = { glm::vec3(1, 0, 0), glm::vec3(1, 0, 0) };
        Node* n = add(frame, name,
            makeBentBand(pts, nrm, rad, 0.0f, PW, BT, glm::vec2(0.5f, 0.5f), 0.0f),
            glm::vec3(0), glm::vec3(0), glm::vec3(1.0f), postColor, g_cardTex);
        n->unlit = true;
        n->specular = glm::vec4(0.0f);
    };

    // 前框：立柱顶到横梁下缘，横梁骑在最上（T 型搭接，无共面重叠）
    postBar(-GOAL_W / 2, 0.0f, GOAL_H - PW * 0.5f, 0.0f, "立柱_左");
    postBar( GOAL_W / 2, 0.0f, GOAL_H - PW * 0.5f, 0.0f, "立柱_右");
    spanBar(GOAL_H - PW * 0.5f, 0.0f, "横梁");

    // 球网：盒式造型 —— 顶网从横梁斜落到后沿横杆，两侧是同一块
    // 平面梯形侧网（左右各一片），最后面一块竖直的后网。
    // 侧网保持纯平面（与碰撞盒完全一致，视觉和物理对得上）
    Node* net = add(frame, "球网", nullptr);                          // 第 4 层
    float drop = GOAL_H - hb;
    float slope = glm::degrees(atan2f(drop, hd));     // 顶网相对水平面的倾角
    Node* nr = add(net, "网_顶", g_netRoof, glm::vec3(0, (GOAL_H + hb) / 2, -hd / 2),
                   glm::vec3(-slope, 0, 0), glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);   // 第 5 层
    nr->specular = glm::vec4(0.0f);
    nr->unlit = true;               // 纸板印刷模式
    Node* nl = add(net, "网_左", g_netSide, glm::vec3(-GOAL_W / 2, 0, 0), glm::vec3(0),
        glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    nl->unlit = true;
    Node* nrt = add(net, "网_右", g_netSide, glm::vec3(GOAL_W / 2, 0, 0), glm::vec3(0),
        glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    nrt->unlit = true;
    Node* nb = add(net, "网_后", g_netBack, glm::vec3(0, hb / 2, -hd), glm::vec3(0),
                   glm::vec3(1.0f), glm::vec4(1.0f), g_netTex, false);
    nb->specular = glm::vec4(0.0f);
    nb->unlit = true;

    // 尾部框架：后横杆 + 两根竖直后立柱（纸板杆，前皮略进球场侧 2cm，
    // 把后网的上/侧边缘"夹"进板厚里，像卡纸插进卡槽）
    postBar(-GOAL_W / 2, 0.0f, hb - PW * 0.5f, -hd + 0.02f, "后立柱_左");
    postBar( GOAL_W / 2, 0.0f, hb - PW * 0.5f, -hd + 0.02f, "后立柱_右");
    spanBar(hb - PW * 0.5f, -hd + 0.02f, "后横杆");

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
    const float BOARD_T = 0.068f;                   // 弯带的双层皮间距（板厚，加宽 50% 强化剪口视差）
    const int   TIERS   = 4;
    const float Y0      = 0.32f;                    // 第一层踏面高度（首层立板从地面起）
    const float AISLE_W = 0.55f;                    // 楼梯豁口半宽（弧长米）

    // 立板后仰角：立板不再竖直，而是顶缘向后仰 12° 压进上层踏板底下——
    // (1) 封死立板顶端与踏面底皮之间的开口缝（旧版竖直立板 + 内缩 3cm，
    //     顶部留 3cm×4.5cm 的口，视线能钻进板间空腔，看起来像层间镂空）；
    // (2) 面法线翘向天空，背阳的立板也能吃到天光，不再黑成一条"洞"
    // slant = RISE/sin(φ) 保证顶缘仍精确升到 RISE 高度
    const float RISER_PHI = 1.3614f;                // 78°（= 90°-12° 后仰）
    const float RISER_SLANT = 0.6546f;              // 0.64/sin78°，顶缘升满 RISE

    // 超椭圆参数化（与跑道同一条曲线族）
    auto superPt = [](float t, float a, float b) {
        float c = cosf(t), sn = sinf(t);
        return glm::vec2((c < 0 ? -1.0f : 1.0f) * a * powf(fabsf(c), 2.0f / 3.0f),
                         (sn < 0 ? -1.0f : 1.0f) * b * powf(fabsf(sn), 2.0f / 3.0f));
    };

    // 通用弯带拼装：phi=0 横放（踏板，面朝上）/ phi=90° 竖放（立板，面朝球场）
    // slant = 板的径向深或高度；jit = 手绘亮度微差
    // wave > 0 时半径叠加低频波（5 周低频起伏 + 11 周小撕齿）——
    // 把"手剪撕边"搬到弯带外轮廓上（同一函数保证同心套边波形一致）
    auto bandArc = [&](float t0, float t1, float ra, float rb, float y0,
                       float phi, float slant, float uTile,
                       GLuint tex, const glm::vec4& tint, float jit,
                       const std::string& name, int np = 96, float wave = 0.0f,
                       bool flipN = false)
    {
        std::vector<glm::vec3> pts(np), nrm(np), rad(np);
        for (int i = 0; i < np; i++)
        {
            float t = t0 + (t1 - t0) * i / (np - 1);
            float wv = (wave > 0.0f)
                ? (sinf(t * 5.0f + 1.7f) * 0.6f + sinf(t * 11.0f + 4.2f) * 0.4f) : 0.0f;
            glm::vec2 p = superPt(t, ra + wave * wv, rb + wave * wv);
            glm::vec2 r = p / (glm::length(p) + 1e-5f);          // 水平外向
            nrm[i] = flipN ? glm::vec3(r.x * sinf(phi), cosf(phi), r.y * sinf(phi))
                   : glm::vec3(-r.x * sinf(phi), cosf(phi), -r.y * sinf(phi));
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

    // 4 个楼梯豁口的中心角（椭圆四角，参数角）
    float aisleT[4] = { PI2 * 0.125f, PI2 * 0.375f, PI2 * 0.625f, PI2 * 0.875f };

    // 豁口按“几何方向角 ψ”定义：超椭圆两半轴各加等量偏移并不是沿射线
    // 平移——同一参数角在不同层上对应的几何方向会缓慢旋转（每层约
    // 0.25°），累积到外层就是十几厘米横向错位：封板一头插进座位带、
    // 另一头留出空缝（用户截图指出的穿模+空缝的根因）。
    // 改按几何方向 ψ 切，所有层的切面落在同一条真射线上，
    // 楼梯两侧与封板才严丝合缝
    float aislePsi[4], aisleHalfPsi[4];
    for (int k = 0; k < 4; k++)
    {
        glm::vec2 c = superPt(aisleT[k], standA, standB);
        aislePsi[k] = atan2f(c.y, c.x);
        aisleHalfPsi[k] = (AISLE_W + 0.10f) / glm::length(c);   // 内沿处弧宽约 1.3m
    }
    // 几何方向 ψ → 该半轴 (a,b) 下超椭圆的参数角（全象限通式）：
    // 点 (a·u, b·v) 方向为 ψ ⇒ |v|/|u| = a·|tanψ|/b，且 |u|³+|v|³=1，
    // u/v 的符号随 ψ 所在象限（u 同 cosψ，v 同 sinψ）。
    // 注意不能写成 u³+v³=1 直接解——那只对第一象限成立，其余象限
    // 会解出 |u|>1 的垃圾值，半圈看台的分段端点全错（实测踩坑）
    auto paramForDir = [](float psi, float a, float b) {
        float su = (cosf(psi) < 0.0f) ? -1.0f : 1.0f;
        float sv = (sinf(psi) < 0.0f) ? -1.0f : 1.0f;
        float ratio = (a * fabsf(sinf(psi))) / (b * fabsf(cosf(psi)) + 1e-9f);
        float U = 1.0f / cbrtf(1.0f + ratio * ratio * ratio);   // |u|
        float V = ratio * U;                                    // |v|
        return atan2f(powf(V, 1.5f) * sv, powf(U, 1.5f) * su);
    };
    // paramForDir 的 atan2 只返回 (-π, π]：弧段跨过分支线（±180°）时
    // 端点被折叠，bandArc 从 t0 到 t1 线性插值会反着绕错方向——
    // 半圈座位带凭空消失（实测踩坑）。解出的角先规整到 ψ 附近再用
    auto paramNear = [&](float psi, float a, float b) {
        float t = paramForDir(psi, a, b);
        t += PI2 * roundf((psi - t) / PI2);
        return t;
    };

    // 层色：印刷面直接用 tier_band 贴图（颜色烘在贴图里，固有色不染色），
    // 砖红 → 雾霾蓝 → 米灰 → 砖红 交替，大色块节奏参考效果图
    // 配色分工（对照参考效果图）：踏面 = 大块红/蓝宽色带（俯视是醒目的宽条纹），
    // 立面 = 米白牛皮纸（浅色立板托住色带）——和参考图"红蓝宽带 + 浅色台阶面"一致
    const GLuint treadTex[4] = { g_tierRedTex, g_tierBlueTex, g_tierRedTex, g_tierBlueTex };

    // ---- 叠带：4 层，每层踏板弯带 + 立板弯带。
    //      座位带在 4 个楼梯豁口处断开（不再连续穿过）——
    //      豁口里放真正的踏步楼梯，和普通座位保持"差一阶"关系
    for (int i = 0; i < TIERS; i++)
    {
        float ra = standA + i * TREAD_D;                // 本层前沿半径（a 轴）
        float rb = standB + i * TREAD_D;                // 本层前沿半径（b 轴）
        float y  = Y0 + i * RISE;                       // 本层踏面高度
        float jit = 1.04f + 0.030f * sinf(i * 2.3f);    // 每层手绘微差（整体提亮一档，去灰）

        // 座位带分段：相邻两个豁口之间一整段弧
        // （豁口边界 = 几何方向射线，每层解出各自的参数角）
        for (int k = 0; k < 4; k++)
        {
            int kn = (k + 1) % 4;
            float t0 = paramNear(aislePsi[k] + aisleHalfPsi[k], ra, rb);
            float t1 = paramNear(aislePsi[kn] - aisleHalfPsi[kn], ra, rb);
            if (t1 <= t0) t1 += PI2;          // 末段跨 360°：保证正向绕行
            std::string seg = std::to_string(i) + "_" + std::to_string(k);

            // 踏带：横放环带，径向 TREAD_D 深，顶面 y——整条红/蓝大色块
            bandArc(t0, t1, ra, rb, y, 0.0f, TREAD_D, 10.0f,
                    treadTex[i], glm::vec4(1.0f), jit, "踏带" + seg);
            // 立带：底缘贴齐下层踏面外缘（无缝），后仰 12° 顶缘压进
            // 本层踏板底下——既封住层间空腔，又让立板吃到天光。
            // 再加提白：立板是纸芯米白，即使背阳也要读成浅色，不能黑成"洞"
            bandArc(t0, t1, ra, rb, y - RISE, RISER_PHI, RISER_SLANT, 10.0f,
                    g_tierCreamTex, glm::vec4(1.0f), jit, "立带" + seg)->whiten = 0.55f;

            // 层缘：踏面前沿一圈米白切口边（纸的白色纸芯露出来）。
            // 只放这一条环——深色层缝交给 Sobel 折痕线和层间阴影，
            // 深色细环带在掠射角会亚像素混叠，被描边放大成锯齿（实测踩坑）
            bandArc(t0, t1, ra, rb, y + 0.024f, 0.0f, 0.16f, 8.0f,
                    g_cardTex, glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), 1.0f,
                    "层缘切边" + seg);
        }
    }

    // ---- 观众：小纸片人（独立几何，按颜色分组合并）----
    // 传入的是豁口的几何方向角 aislePsi（buildCrowd 内按方向角排除）
    buildCrowd(root, standA, standB, Y0, RISE, TREAD_D, TIERS, aislePsi, AISLE_W);

    float topR = standA + TIERS * TREAD_D;              // 最上一层的后沿半径（a 轴）
    float topRb = standB + TIERS * TREAD_D;             // 最上一层的后沿半径（b 轴）
    float topY = Y0 + (TIERS - 1) * RISE;               // 看台最上层踏面高度

    // ---- 楼梯踏步：每个豁口里一段真正的台阶，从内走道爬到顶层 ----
    // 与普通座位"低一阶"：入口平台与内走道齐平，之后每一级踏面都比
    // 同半径的座位踏面低一阶（RISE）——槽式楼梯，两侧由座位立板
    // 形成槽壁；走到背缘再登最后一步上顶层踏面。
    // 旧版的"高一块悬空板"不合物理，已废弃
    for (int k = 0; k < 4; k++)
    {
        for (int j = 0; j < TIERS; j++)
        {
            float rA = standA + j * TREAD_D;            // 本级前沿半径
            float rB = standB + j * TREAD_D;
            // 楼梯两侧与座位剪切断面同一条几何射线（每层解各自参数角，
            // 规整到 ψ 附近防分支折叠）——踏面边缘正好落在侧封板上
            float t0 = paramNear(aislePsi[k] - aisleHalfPsi[k], rA, rB);
            float t1 = paramNear(aislePsi[k] + aisleHalfPsi[k], rA, rB);
            if (t1 <= t0) t1 += PI2;
            std::string sg = std::to_string(k) + "_" + std::to_string(j);

            // 踏面高度：j=0 与内走道地面齐平（入口平台，不悬空），
            // 之后每级踏面都比同半径的座位踏面低一阶
            float yTop = (j == 0) ? 0.0f : Y0 + (j - 1) * RISE;

            bandArc(t0, t1, rA, rB, yTop, 0.0f, TREAD_D, 8.0f,
                    g_stairTex, glm::vec4(1.0f), 1.0f, "楼梯踏步" + sg);

            // 立板：本级比前一级高 RISE 时才有（j=1 从地面半步抬到首层，
            // 与座位首层立板同高；埋在地下的部分自然隐藏）
            if (j >= 1)
            {
                float t0r = paramNear(aislePsi[k] - aisleHalfPsi[k], rA, rB);
                float t1r = paramNear(aislePsi[k] + aisleHalfPsi[k], rA, rB);
                if (t1r <= t0r) t1r += PI2;
                bandArc(t0r, t1r, rA, rB, yTop - RISE, RISER_PHI, RISER_SLANT, 8.0f,
                        g_tierCreamTex, glm::vec4(1.0f), 1.0f, "楼梯立板" + sg)->whiten = 0.55f;
            }
        }

        // 背缘封步：楼梯走到头比顶层低一阶，最后立一板登上顶层踏面
        // （同样后仰，顶缘压进顶层踏板底下，露出的部分由收口带盖住）
        {
            float t0s = paramNear(aislePsi[k] - aisleHalfPsi[k], topR - 0.02f, topRb - 0.02f);
            float t1s = paramNear(aislePsi[k] + aisleHalfPsi[k], topR - 0.02f, topRb - 0.02f);
            if (t1s <= t0s) t1s += PI2;
            bandArc(t0s, t1s, topR - 0.02f, topRb - 0.02f, topY - RISE, RISER_PHI, RISER_SLANT, 8.0f,
                    g_tierCreamTex, glm::vec4(1.0f), 1.0f, "楼梯封步" + std::to_string(k))->whiten = 0.55f;
        }
    }

    // ---- 楼梯侧封板：贴着每层座位带剪切断面的矮墙（每层一块）----
    // 座位弯带是空心的，剪断后端面敞开；楼梯又比座位低一阶，两侧若不
    // 封板就能看进槽里。封板 = 切断面射线上的直段：只盖本层侧边、
    // 高度只到本层踏面——跟着看台逐层抬升，楼梯豁口保持开敞，
    // 人随时能从楼梯跨上同高的座位区（符合生活物理逻辑）。
    // 上下层封板在同一射线上首尾搭接 8cm，不留缝也不浮空
    for (int k = 0; k < 4; k++)
    {
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            float psi = aislePsi[k] + sgn * aisleHalfPsi[k];
            glm::vec2 dir(cosf(psi), sinf(psi));
            glm::vec3 tn(-dir.y, 0.0f, dir.x);              // 面朝豁口（切向）
            glm::vec3 rd(dir.x, 0.0f, dir.y);               // 径向
            for (int i = 0; i < TIERS; i++)
            {
                float ra = standA + i * TREAD_D, rb = standB + i * TREAD_D;
                float y  = Y0 + i * RISE;
                // 本层切断面 = ψ 射线上的一段：内端压进下层踏板底下、
                // 外端伸进上层踏板底下，只搭接不留缝
                float rho = glm::length(superPt(paramForDir(psi, ra, rb), ra, rb));
                float rIn = rho - 0.06f, rOut = rho + TREAD_D + 0.06f;
                std::vector<glm::vec3> pts = {
                    glm::vec3(dir.x * rIn, y - RISE - 0.05f, dir.y * rIn),
                    glm::vec3(dir.x * rOut, y - RISE - 0.05f, dir.y * rOut) };
                std::vector<glm::vec3> nrm = { tn, tn }, rad = { rd, rd };
                Mesh* wall = makeBentBand(pts, nrm, rad, 0.0f, RISE + 0.08f,
                                          0.035f, glm::vec2(0.5f, 0.5f), 2.0f);
                add(root, "楼梯封板" + std::to_string(k) + "_" +
                          std::to_string(i) + "_" + std::to_string(sgn),
                    wall, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
                    glm::vec4(0.93f, 0.91f, 0.86f, 1.0f), g_cardTex);
            }
        }
    }

    // ---- 顶收口带：米白，压住最上一级的背脊（微微外仰收口）----
    // 外轮廓加低频撕边：外缘不再是一条完美超椭圆（机器感），而是手剪出来的
    bandArc(0.0f, PI2, topR - 0.10f, topRb - 0.10f,
            topY - BOARD_T, 0.32f, 0.75f, 6.0f,
            g_cardTex, glm::vec4(0.96f, 0.94f, 0.89f, 1.0f), 1.0f, "顶收口带", 96, 0.08f);

    // ---- 外墙：一整面竖直双层皮围墙（瓦楞纸牛皮卡纸：竖向瓦楞条纹，
    //      撕破处露出芯层；贴图 v 竖跨墙高，瓦楞纹正好竖着走）----
    // 同一条撕边波形（与顶收口带同相位），整圈外轮廓浑然一体
    bandArc(0.0f, PI2, topR + 0.06f, topRb + 0.06f,
            0.05f, 1.5707963f, topY + 0.10f, 12.0f,
            g_corrTex, glm::vec4(1.0f), 1.0f, "看台外墙", 96, 0.08f, true);

    // ---- 外墙三角斜撑：立体贺卡立牌的三角撑脚，间隔布置 ----
    // 只放在楼梯豁口两侧和四段弧的中点（共 12 处），不连成一圈密栅栏。
    // 每处 = 一块双层皮米白卡纸三角板（底边踩地、顶角斜抵墙背，
    // 倾角约 38°，带深色描边）+ 底边一条牛皮纸插槽带——三角板像
    // 插进卡槽里立起来的贺卡撑脚
    {
        const float BW    = 1.30f;            // 三角板底边宽（切向）
        const float BT    = 0.09f;            // 双层皮间距（纸厚，和树/旗一致）
        const float yTopB = topY - 0.25f;     // 顶角抵墙高度（略低于墙顶）
        const float yBotB = 0.06f;            // 底边高度（插进插槽带里）
        const float dz    = (yTopB - yBotB) / 0.7813f;   // 倾角 38°（tan38°≈0.781）
        glm::vec4 cream(0.96f, 0.94f, 0.89f, 1.0f);
        glm::vec4 kraft(0.82f, 0.71f, 0.55f, 1.0f);

        // 布点：4 个豁口两侧（偏出豁口边缘 1.4m）+ 4 段弧中点 = 12 处
        float psiSpots[12];
        int nSpot = 0;
        for (int k = 0; k < 4; k++)
        {
            float arcLen = glm::length(superPt(aisleT[k], topR, topRb));
            psiSpots[nSpot++] = aislePsi[k] + aisleHalfPsi[k] + 1.4f / arcLen;
            psiSpots[nSpot++] = aislePsi[k] - aisleHalfPsi[k] - 1.4f / arcLen;
        }
        psiSpots[nSpot++] = 0.0f;
        psiSpots[nSpot++] = PI2 * 0.25f;
        psiSpots[nSpot++] = PI2 * 0.5f;
        psiSpots[nSpot++] = PI2 * 0.75f;

        for (int i = 0; i < nSpot; i++)
        {
            // 几何方向 ψ → 墙面参数角（paramNear 同款，防 ±180° 折叠）
            float t = paramForDir(psiSpots[i], topR + 0.06f, topRb + 0.06f);
            t += PI2 * roundf((psiSpots[i] - t) / PI2);
            glm::vec2 p = superPt(t, topR + 0.06f, topRb + 0.06f);
            glm::vec2 inw = -glm::normalize(p);            // 朝场内
            float yawDeg = glm::degrees(atan2f(inw.x, inw.y));
            // 局部坐标：+z 朝场内（墙体内侧）、-z 朝墙外
            Node* anchor = add(root, "墙斜撑", nullptr,
                glm::vec3(p.x, 0.0f, p.y), glm::vec3(0.0f, yawDeg, 0.0f));

            // 三角板：用 makeBentBand 的“收顶”技巧——两个底点沿各自方向
            // 滑同样的长度，顶缘两点重合成顶角，前皮就是一个三角形。
            // 面法线 = 板面真实朝向（朝外上方），背皮沿 -法线分开露纸厚
            glm::vec3 A(-BW * 0.5f, yBotB, -dz);
            glm::vec3 B( BW * 0.5f, yBotB, -dz);
            glm::vec3 apex(0.0f, yTopB, -0.02f);
            float L = glm::length(apex - A);
            glm::vec3 fn = glm::normalize(glm::cross(B - A, apex - A));  // 朝外上方
            std::vector<glm::vec3> pts = { A, B };
            std::vector<glm::vec3> nrm = { fn, fn };
            std::vector<glm::vec3> rad = { (apex - A) / L, (apex - B) / L };
            Node* br = add(anchor, "三角撑板",
                makeBentBand(pts, nrm, rad, L, 0.0f, BT,
                             glm::vec2(0.5f, 0.5f), 0.0f),
                glm::vec3(0), glm::vec3(0), glm::vec3(1.0f), cream, g_cardTex);
            br->noiseScale = 0.6f;
            br->outline = 1.0f;                   // 深色描边（树式割纸边）
            br->castShadow = true;                // 斜撑的斜影子是“纸板撑着墙”的证据

            // 底边插槽带：三角板底边插进这条牛皮纸卡槽里立稳
            add(anchor, "撑脚插槽", g_box,
                glm::vec3(0, 0.055f, -dz + 0.02f), glm::vec3(0),
                glm::vec3(BW + 0.30f, 0.11f, 0.18f), kraft, g_cardTex, false);
        }
    }

    // ---- 墙顶套边（树的边配方搬到大轮廓）：
    //      外缘深色割线条 → 内侧米白纸芯条，两层几何条压在墙顶上。
      //      与树冠贴图里的"割线→纸芯→固有色"三层完全同构——
      //      看台从此和树说同一种边缘语言
    bandArc(0.0f, PI2, topR + 0.04f, topRb + 0.04f, topY + 0.118f, 0.0f, 0.14f, 6.0f,
            g_cardTex, glm::vec4(0.40f, 0.37f, 0.33f, 1.0f), 1.0f, "墙顶割线条", 96, 0.08f);
    bandArc(0.0f, PI2, topR - 0.16f, topRb - 0.16f, topY + 0.115f, 0.0f, 0.20f, 6.0f,
            g_cardTex, glm::vec4(0.95f, 0.92f, 0.85f, 1.0f), 1.0f, "墙顶纸芯条", 96, 0.08f);

    // ---- 看台内沿割线：座区与场边走道交界处一道深色剪缝 ----
    //（走道米白本身就是纸芯，缺的只是那条深色割线）
    bandArc(0.0f, PI2, standA - 0.10f, standB - 0.10f, 0.02f, 0.0f, 0.14f, 6.0f,
            g_cardTex, glm::vec4(0.40f, 0.33f, 0.27f, 1.0f), 1.0f, "看台内沿割线");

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
    // 立体贺卡语言：板面 = 双层皮平面（前皮印树式贴图：套边 + 字条，
    // 背皮 = 米白纸芯，边缘开口露纸厚）；外侧两根斜着的牛皮纸板支撑——
    // 像贺卡立牌的斜撑脚，把"立起来的卡纸"撑在书页上
    {
        const float AD_W = 5.5f, AD_H = 1.0f;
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
                // 板面：双层皮竖板，前皮（+z，朝球场）印贴图，后皮米白
                {
                    std::vector<glm::vec3> pts, nrm, rad;
                    pts.push_back(glm::vec3(-AD_W * 0.5f, 0.05f, 0));
                    pts.push_back(glm::vec3( AD_W * 0.5f, 0.05f, 0));
                    nrm.push_back(glm::vec3(0, 0, 1));
                    nrm.push_back(glm::vec3(0, 0, 1));
                    rad.push_back(glm::vec3(1, 0, 0));
                    rad.push_back(glm::vec3(1, 0, 0));
                    Node* face = add(board, "板面",
                        makeBentBand(pts, nrm, rad, 0.0f, AD_H, 0.02f,
                                     glm::vec2(0.99f, 0.5f), AD_W),
                        glm::vec3(0), glm::vec3(0), glm::vec3(1.0f),
                        glm::vec4(1.0f), g_adTex[i]);
                    face->unlit = true;
                }
                // 外侧斜撑：两根斜着的牛皮纸细板（上端抵板背，下端踩地）
                {
                    glm::vec4 kraft(0.82f, 0.71f, 0.55f, 1.0f);
                    const float lean = 29.0f;               // 离开直立的倾角
                    const float bl = 0.93f;                 // 支撑板长度
                    const float cz = -0.25f, cy = 0.44f;    // 支撑板中心
                    for (int k = 0; k < 2; k++)
                    {
                        float lx = (k == 0) ? -1.8f : 1.8f;
                        Node* brace = add(board, "斜撑_" + std::to_string(k),
                            g_box, glm::vec3(lx, cy, cz),
                            glm::vec3(lean, 0, 0),
                            glm::vec3(0.12f, bl, 0.024f), kraft, g_cardTex);
                        brace->noiseScale = 0.6f;
                    }
                }

                // 人物不能穿过广告牌：板是 5.5m 宽的薄墙，圆形碰撞圆会被
                // 人“绕”过去，所以用矩形碰撞盒（沿薄的方向推人）
                g_obstacleRects.push_back(glm::vec4(bx, bz, 2.8f, 0.35f));
            }
        }
    }

    return root;
}

static Node* buildFieldProps(Node* root)
{
    // 纸板旗通用积木（树的同一套纸艺语言，旗面永远朝向操场中心）：
    //   旗面 = 双层皮平面（前皮印树式贴图：割线→白纸芯边；后皮 = 同色红
    //          平涂，两面都上色；边缘开口露出纸厚——和树卡剪口同一套视差）
    //   旗杆 = 两块细长纸板（双层皮竖板，厚 3cm）
    //   底座 = 牛皮纸十字脚架（树的立牌脚架同款，baseY 抬离地面避线）
    // n = 旗面法线（指向操场中心），t = 旗面从杆沿边线伸出的方向
    auto buildPaperFlag = [&](const glm::vec3& pos, float poleH, float poleW,
                              float clothW, float clothH, float clothY0,
                              float baseY, const std::string& tag,
                              glm::vec2 faceDir = glm::vec2(0.0f))
    {
        // faceDir 非零 = 旗面直接朝这个方向（如角旗朝本侧球网）；
        // 否则默认朝操场中心
        glm::vec2 n2 = (glm::dot(faceDir, faceDir) > 1e-6f)
            ? glm::normalize(faceDir)
            : -glm::normalize(glm::vec2(pos.x, pos.z));
        glm::vec2 t2 = glm::vec2(-n2.y, n2.x);                     // 沿边线伸出
        glm::vec3 n3(n2.x, 0.0f, n2.y);
        glm::vec3 t3(t2.x, 0.0f, t2.y);

        // 旗杆：两块细长纸板（双层皮竖板）
        {
            std::vector<glm::vec3> pts, nrm, rad;
            pts.push_back(pos - t3 * (poleW * 0.5f));
            pts.push_back(pos + t3 * (poleW * 0.5f));
            nrm.push_back(n3); nrm.push_back(n3);
            rad.push_back(t3); rad.push_back(t3);
            Node* pole = add(root, "旗杆纸板_" + tag,
                makeBentBand(pts, nrm, rad, 0.0f, poleH, 0.03f,
                             glm::vec2(0.5f, 0.5f), poleW),
                glm::vec3(0), glm::vec3(0), glm::vec3(1.0f),
                glm::vec4(0.93f, 0.90f, 0.84f, 1.0f), g_cardTex);
            pole->unlit = true;
        }
        // 旗面：双层皮平面，前皮印贴图，后皮米白（coreUV 采贴图右缘白芯列）
        {
            std::vector<glm::vec3> pts, nrm, rad;
            pts.push_back(pos + glm::vec3(0, clothY0, 0));
            pts.push_back(pos + t3 * clothW + glm::vec3(0, clothY0, 0));
            nrm.push_back(n3); nrm.push_back(n3);
            rad.push_back(t3); rad.push_back(t3);
            Node* cloth = add(root, "旗面_" + tag,
                makeBentBand(pts, nrm, rad, 0.0f, clothH, 0.02f,
                             glm::vec2(0.5f, 0.5f), clothW),
                glm::vec3(0), glm::vec3(0), glm::vec3(1.0f),
                glm::vec4(1.0f), g_flagTex);
            cloth->unlit = true;
        }
        // 牛皮纸十字底座（树的脚架同款）：薄板两层，baseY 抬离地面——
        // 角旗落在球场线上方，避免和 0.055 高的场地线穿模
        {
            const float baseL = clothW * 0.9f + 0.25f;
            const float bt = 0.05f;                      // 底座板厚（薄）
            glm::vec4 kraft(0.82f, 0.71f, 0.55f, 1.0f);
            Node* b1 = add(root, "旗底座横_" + tag, g_box,
                pos + glm::vec3(0, baseY + bt * 0.5f, 0), glm::vec3(0),
                glm::vec3(baseL, bt, 0.24f), kraft, g_cardTex, false);
            b1->noiseScale = 0.6f;
            Node* b2 = add(root, "旗底座纵_" + tag, g_box,
                pos + glm::vec3(0, baseY + bt * 1.5f, 0), glm::vec3(0, 90.0f, 0),
                glm::vec3(baseL, bt, 0.24f), kraft, g_cardTex, false);
            b2->noiseScale = 0.6f;
        }
    };

    // 角旗：球场四角各一面纸板小旗（旗面朝里）
    float cx = FIELD_W / 2 - 0.3f, cz = FIELD_L / 2 - 0.3f;
    float xs[4] = { -cx, cx, -cx, cx };
    float zs[4] = { -cz, -cz, cz, cz };
    for (int i = 0; i < 4; i++)
    {
        // 旗面朝向本侧球网：从旗杆指向球门中心（sg*hl, 0）
        float sg = (zs[i] > 0.0f) ? 1.0f : -1.0f;
        glm::vec2 faceDir = glm::vec2(-xs[i], sg * (FIELD_L / 2.0f) - zs[i]);
        buildPaperFlag(glm::vec3(xs[i], 0, zs[i]), 1.5f, 0.10f,
                       0.55f, 0.38f, 1.10f, 0.06f, std::to_string(i), faceDir);
        // 旗杆也是障碍物，人物不能穿过去
        g_obstacleCircles.push_back(glm::vec3(xs[i], zs[i], 0.25f));
    }

    // 大纸旗：西北角一面大旗（视觉焦点之一），纸板旗面朝向操场
    {
        float fx = -(OVAL_A + LANES * LANE_W + 12.0f);
        float fz = OVAL_B + LANES * LANE_W + 12.0f;
        buildPaperFlag(glm::vec3(fx, 0, fz), 7.5f, 0.15f,
                       2.6f, 1.7f, 5.75f, 0.0f, "大旗");
        g_obstacleCircles.push_back(glm::vec3(fx, fz, 0.45f));
    }

    // （跳远沙坑单元已按需求整体删除——沙坑 + 助跑道 + 起跳板，
    //   东侧直道外的绿色环道恢复为干净的空地）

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
struct CrowdChip { glm::vec3 pos; glm::vec2 fwd; float w, h; bool flip; };

static Mesh* makeCrowdGroup(const std::vector<CrowdChip>& chips)
{
    Mesh* m = new Mesh();
    const float SKIN = 0.015f;      // 双层皮半间距（总厚 3cm，纸板厚度视差）
    for (const CrowdChip& c : chips)
    {
        glm::vec3 f(c.fwd.x, 0.0f, c.fwd.y);            // 朝球场（水平向内）
        glm::vec3 s(f.z, 0.0f, -f.x);                   // 侧向
        float hw = c.w * 0.5f;
        // 双层皮剪纸卡：前后两片皮沿朝向分开 3cm（和树/旗同一套构型），
        // 侧面看得到纸厚缝；两片都用同一张剪影贴图（alpha 抠出人形）。
        // 底边向下延伸 9cm——插脚含在剪影底部（贴图里烘了窄矩形插脚），
        // 插进踏面缝里，和树插进底座是同一套"剪缝插纸"的物理
        const float INSERT = 0.09f;
        for (int side = 0; side < 2; side++)
        {
            float off = (side == 0) ? SKIN : -SKIN;
            glm::vec3 n = (side == 0) ? f : -f;
            glm::vec3 base = c.pos + f * off;
            glm::vec3 bl = base - s * hw - glm::vec3(0, INSERT, 0);
            glm::vec3 br = base + s * hw - glm::vec3(0, INSERT, 0);
            glm::vec3 tl = bl + glm::vec3(0, c.h + INSERT, 0);
            glm::vec3 tr = br + glm::vec3(0, c.h + INSERT, 0);
            auto tri = [&](const glm::vec3& A, const glm::vec3& B, const glm::vec3& C,
                           const glm::vec2& ta, const glm::vec2& tb, const glm::vec2& tc)
            {
                m->points.push_back(A); m->points.push_back(B); m->points.push_back(C);
                for (int i = 0; i < 3; i++) m->normals.push_back(n);
                m->uvs.push_back(ta); m->uvs.push_back(tb); m->uvs.push_back(tc);
            };
            // UV：加载器会翻转 BMP（树卡片同款约定，v=1 是图片底边=脚）；
            // u 对调保证正面读起来不镜像；flip 再交换 u（随机镜像翻转）
            float u0 = c.flip ? 1.0f : 0.0f, u1 = c.flip ? 0.0f : 1.0f;
            tri(bl, br, tr, glm::vec2(u1, 1), glm::vec2(u0, 1), glm::vec2(u0, 0));
            tri(bl, tr, tl, glm::vec2(u1, 1), glm::vec2(u0, 0), glm::vec2(u1, 0));
        }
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

    // 观众色板：低饱和纸板色（红/黄/蓝/米白），像马克笔在卡纸上平涂，
    // 无高光纯漫反射——远景看是撒在台阶上的低饱和纸片
    static const glm::vec4 CROWD_COLORS[4] = {
        glm::vec4(0.74f, 0.45f, 0.43f, 1.0f),   // 低饱和砖红
        glm::vec4(0.91f, 0.80f, 0.52f, 1.0f),   // 沙黄
        glm::vec4(0.55f, 0.63f, 0.75f, 1.0f),   // 雾霾蓝
        glm::vec4(0.93f, 0.90f, 0.84f, 1.0f),   // 米白
    };
    std::vector<CrowdChip> groups[4];

    for (int i = 0; i < tiers; i++)
    {
        float ra = standA + i * treadD, rb = standB + i * treadD;
        float y = y0 + i * rise;
        float rMid = ra + treadD * 0.5f;
        // 数量节奏：前排（近球场）稀疏，远端逐层加密——前景少而大，
        // 远端多而小，和真实看台的透视节奏一致
        float peri = PI2 * rMid * 1.06f;                // 椭圆周长的近似（打折系数）
        int nClusters = (int)(peri / (20.0f - 3.0f * i)) + 1;   // 前 20m 一簇 → 后 11m 一簇
        for (int cIdx = 0; cIdx < nClusters; cIdx++)
        {
            float tC = PI2 * (cIdx + plantRand() * 0.7f) / nClusters;
            int nIn = 2 + (int)(plantRand() * 2.0f) + i / 2;    // 每簇 2~3 人，后排再加 1~2
            float d0 = treadD * (0.22f + 0.50f * plantRand());   // 全簇同一排深浅
            for (int j = 0; j < nIn; j++)
            {
                if (plantRand() > 0.90f) continue;      // 簇内也偶尔空一个座
                // 簇内间距拉到约 1.15 米 + 抖动（稀疏化，不再人贴人）
                float t = tC + (j - (nIn - 1) * 0.5f) * (1.15f / rMid)
                        + (1.15f / rMid) * plantRand(-0.3f, 0.3f);
                // 豁口排除按几何方向角（aisleT 传入的是几何方向 ψ）：
                // 取本点方向角，与 ψ 比角距离 × 半径 ≈ 弧长
                glm::vec2 pc = superPt(t, ra, rb);
                float ang = atan2f(pc.y, pc.x);
                bool inAisle = false;
                for (int k = 0; k < 4; k++)
                {
                    float dt = fabsf(ang - aisleT[k]);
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
                // 尺寸 +1/3（0.45 × 0.73 米基准），远端逐层略小（透视节奏），
                // 随机缩放 0.8~1.25 错落
                float sT = (1.0f - 0.07f * i) * (0.80f + 0.45f * plantRand());
                chip.w = 0.45f * sT;
                chip.h = 0.73f * sT;
                chip.flip = plantRand() > 0.5f;     // 随机镜像翻转
                groups[(int)(plantRand() * 3.999f)].push_back(chip);
            }
        }
    }

    // 插缝：每张人形卡插进踏面的地方一道细深色缝条（合并 1 张网格，1 次绘制），
    // 像剪刀在踏面上剪开的口子——小人从缝里插进去，不再是浮着的一片影子
    {
        Mesh* sm = new Mesh();
        for (int g = 0; g < 4; g++)
            for (const CrowdChip& c : groups[g])
            {
                glm::vec3 f(c.fwd.x, 0.0f, c.fwd.y);
                glm::vec3 s(f.z, 0.0f, -f.x);
                float sw = c.w * 0.15f, sd2 = 0.05f;         // 半宽 × 半深（窄缝对准插脚）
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

    for (int g = 0; g < 4; g++)
    {
        if (groups[g].empty()) continue;
        Mesh* mesh = makeCrowdGroup(groups[g]);
        // M3 阴影贴图下人形纸片投出真实的小影子（贴图 alpha 剔除透明区）
        Node* cn = add(root, "观众组" + std::to_string(g), mesh, glm::vec3(0.0f), glm::vec3(0.0f),
            glm::vec3(1.0f), CROWD_COLORS[g], g_crowdTex, true);
        cn->specular = glm::vec4(0.0f);     // 纸板无高光，纯漫反射
        cn->shininess = 8.0f;
    }
}

// 某个位置是不是在“不能种树”的地方：跑道+铺装内、看台占地、灯柱旁
// （绘本构图：书外不放任何物体，体育场和纸片树都只落在书页上）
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

// 树的落地高度：绘本构图后书外没有任何地面/桌面，
// 所有树都在书页上（页面顶面 y≈0），直接落 0
static float groundY(float, float)
{
    return 0.0f;
}

// ===============================================================
//  种一棵树：立体折纸树——整棵树的剪纸剪影从中缝切成左右两半，
//  分别印在两块有厚度（约 3.5cm）的薄纸板上，绕中缝对折成 V 字；
//  两组折角十字排布，任何方向看都是带折痕的立体纸板，
//  不再是两张平面贴图交叉的"广告板"。
//  type：0 阔叶 / 1 塔形松柏 / 2 高瘦杨树
// ===============================================================
static Node* plantTree(Node* root, int& count, const glm::vec3& pos, int type, float s,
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

    // 小牛皮纸十字底座：两条细长卡纸十字交叉压在树脚下，
    // 像纸模型立牌的卡纸脚架——树的"剪影纸片"从此有了站在
    // 书页上的支座，不会像凭空插出来的
    {
        const float baseL = w * s * 0.62f;          // 十字臂长（约树冠宽的六成）
        glm::vec4 kraft(0.82f, 0.71f, 0.55f, 1.0f);  // 小牛皮纸色
        Node* b1 = add(tree, "十字底座横", g_box,
            glm::vec3(0, 0.117f, 0), glm::vec3(0),
            glm::vec3(baseL, 0.07f, 0.34f), kraft, g_cardTex, false);
        b1->noiseScale = 0.6f;                       // 底座留一点点纸感
        Node* b2 = add(tree, "十字底座纵", g_box,
            glm::vec3(0, 0.192f, 0), glm::vec3(0, 90.0f, 0),
            glm::vec3(baseL, 0.07f, 0.34f), kraft, g_cardTex, false);
        b2->noiseScale = 0.6f;
    }
    return tree;
}

// 递归换树卡贴图：把绿版剪影换成粉版（折板四块 + 顶视纸片都换）
static void swapTreeTex(Node* n, const GLuint from[4], const GLuint to[4])
{
    for (int i = 0; i < 4; i++)
        if (n->tex == from[i]) { n->tex = to[i]; break; }
    for (Node* c : n->children) swapTreeTex(c, from, to);
}

static Node* buildPlants(Node* root)
{
    int count = 0;
    std::vector<glm::vec2> placed;   // 已种下的树的位置：用于保证最小株距
    std::vector<Node*> treeRoots;    // 与 placed 一一对应的树根节点（挑粉叶树用）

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
            treeRoots.push_back(plantTree(root, count, glm::vec3(x, 0, z), groves[g].type, s, rot, true, true));
            placed.push_back(glm::vec2(x, z));
            got++;
        }
    }

    // ---- 2) 随机散树：不强求均匀，避开看台和已种的树 ----
    for (int k = 0, got = 0; k < 120 && got < 7; k++)
    {
        float x = plantRand(-52.0f, 52.0f), z = plantRand(-64.0f, 64.0f);
        if (fabsf(x) < 18.0f) continue;   // 避开书脊弯曲区（那里的页面下沉，树会悬空）
        if (!plantSpotValid(x, z, 2.2f)) continue;
        if (!farFromTrees(x, z, 4.2f)) continue;
        int type = (int)plantRand(0.0f, 2.999f);
        float s = plantRand(0.82f, 1.15f);
        glm::vec3 rot(plantRand(-3.0f, 3.0f), plantRand(0.0f, 360.0f), plantRand(-3.0f, 3.0f));
        treeRoots.push_back(plantTree(root, count, glm::vec3(x, groundY(x, z), z), type, s, rot, true, true));
        placed.push_back(glm::vec2(x, z));
        got++;
    }

    // ---- 3) 六棵粉叶树：在已种的树里贪心挑六棵彼此离得最远的，
    //         换成樱花粉印花卡纸——像绘本里特意画亮的几棵花树。
    //         最远点采样保证六棵分散在书页各角，绝不扎堆；
    //         粉版贴图缺失时自动跳过（保持绿色）
    if (g_cardBroadPink != 0 && (int)treeRoots.size() >= 6)
    {
        std::vector<int> picked;
        int first = 0;                          // 第一棵：离操场中心最远的
        float bestD = -1.0f;
        for (int i = 0; i < (int)treeRoots.size(); i++)
        {
            float d = placed[i].x * placed[i].x + placed[i].y * placed[i].y;
            if (d > bestD) { bestD = d; first = i; }
        }
        picked.push_back(first);
        while ((int)picked.size() < 6)          // 之后每棵：离已选树都尽量远
        {
            int bi = -1;
            float bestMin = -1.0f;
            for (int i = 0; i < (int)treeRoots.size(); i++)
            {
                bool taken = false;
                for (int p : picked) if (p == i) { taken = true; break; }
                if (taken) continue;
                float minD = 1e9f;
                for (int p : picked)
                {
                    float dx = placed[i].x - placed[p].x;
                    float dz = placed[i].y - placed[p].y;
                    minD = glm::min(minD, dx * dx + dz * dz);
                }
                if (minD > bestMin) { bestMin = minD; bi = i; }
            }
            picked.push_back(bi);
        }
        const GLuint fromTex[4] = { g_cardBroad, g_cardPine, g_cardPoplar, g_treeTop };
        const GLuint toTex[4]   = { g_cardBroadPink, g_cardPinePink, g_cardPoplarPink, g_treeTopPink };
        for (int idx : picked)
            if (idx >= 0) swapTreeTex(treeRoots[idx], fromTex, toTex);
    }

    // （"灌木丛"叶团整组删除——实体球几何和纸雕语言不搭，
    //   场外点缀只保留纸板树）

    // （绘本构图：原"远景树带"整圈删除——书外不放任何物体，
    //   书页上的树全部落在页面 y=0）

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
    // （绘本构图：飘空的剪纸云整组删除——书页上空不留悬浮物）
    // buildClouds(g_root);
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
        glUniform1f(loc.noiseScale, n->noiseScale);
        glUniform1f(loc.whiten, n->whiten);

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
