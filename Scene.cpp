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

static GLuint g_grassTex = 0;
static GLuint g_ballTex = 0;
static GLuint g_netTex = 0;
static GLuint g_trackTex = 0;        // 跑道塑胶（textures/track.bmp）
static GLuint g_barkTex = 0;         // 树皮照片（树皮照片作备用）
static GLuint g_leafTex = 0;         // 卡通树冠（程序化叶团纹理，或 textures/foliage.bmp）
static GLuint g_cardBroad = 0;        // 剪纸树剪影：阔叶
static GLuint g_cardPine = 0;         // 剪纸树剪影：松柏
static GLuint g_cardPoplar = 0;       // 剪纸树剪影：杨树
static GLuint g_treeTop = 0;          // 顶视树冠纸片（水平纸板用）
static GLuint g_woodTex = 0;         // 卡通木纹（textures/wood.bmp，Neon 材质包）
static GLuint g_stoneTex = 0;        // 卡通石面（textures/stone.bmp，看台台阶）
static GLuint g_fabricTex = 0;       // 卡通编织布（textures/fabric.bmp，看台顶棚）
static GLuint g_plasterTex = 0;      // 卡通灰泥（textures/plaster.bmp，场边铺装 / 楼体）
static GLuint g_shingleTex = 0;      // 卡通瓦片（textures/shingle.bmp，教学楼屋顶）
static GLuint g_seatTex = 0;         // 卡通塑料座椅（程序化：高光 + 模压筋条）
static GLuint g_lawnTex = 0;         // 远景草地（程序化卡通草坪）
static GLuint g_buildTex = 0;        // 教学楼立面（程序化窗格墙面）

// 树专用平铺网格（与普通几何体的区别只是 UV 重复次数不同）
static Mesh* g_barkCyl = nullptr;    // 树干：高度方向重复 2 次树皮
static Mesh* g_leafSphere = nullptr; // 阔叶/杨树树冠：叶团纹理重复 2 次
static Mesh* g_leafCone = nullptr;   // 松冠：叶团纹理重复 2 次
static Mesh* g_treeCard = nullptr;    // 剪纸树：单位竖直纸板（XZ 平面立起来用）
static Mesh* g_seatMesh = nullptr;   // 一体式座椅（全场每把椅子只占 1 次绘制）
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
    g_treeCard = makePlane(1.0f, 1.0f, 1.0f);          // 单位纸板：x 宽 / z 高，绕 x 转 90° 立起来

    // 躯干与短裤的圆台：替换原来的方盒，球衣下摆窄、肩胸宽，短裤上口藏在球衣里
    g_torsoM  = makeCone(0.50f, 0.58f, 48, -0.29f, 0.29f);   // 下摆略窄、肩胸略宽（分段多，明暗过渡平滑）
    g_shortsM = makeCone(0.50f, 0.45f, 32, -0.40f, -0.12f);

    // 椭圆场地与跑道
    float outerA = OVAL_A + LANES * LANE_W;
    float outerB = OVAL_B + LANES * LANE_W;
    g_grassOval  = makeOval(OVAL_A, OVAL_B, OVAL_K, 96, 0.45f);   // 每约 2.2 米重复一次草纹
    g_trackBase  = makeOvalRing(OVAL_A, OVAL_B, outerA, outerB, OVAL_K, 96);
    for (int i = 0; i <= LANES; i++)
    {
        float a = OVAL_A + i * LANE_W, b = OVAL_B + i * LANE_W;
        g_laneLine[i] = makeOvalRing(a - 0.05f, b - 0.05f, a + 0.05f, b + 0.05f, OVAL_K, 96);
    }
    g_centerCircle = makeOvalRing(3.9f, 3.9f, 4.1f, 4.1f, 2.0f, 48);

    // 盒式球门的网：顶网从横梁斜落到后沿横杆（高度 GOAL_BACK_H），
    // 侧网是同一块平面梯形网（左右各一块），后面一块竖直的矩形后网
    float drop = GOAL_H - GOAL_BACK_H;
    float netLen = sqrtf(drop * drop + GOAL_NET_D * GOAL_NET_D);
    g_netRoof = makePlane(GOAL_W, netLen, 4.0f);
    g_netSide = makeSideNet(GOAL_H, GOAL_BACK_H, GOAL_NET_D);
    g_netBack = makeBackNet(GOAL_W, GOAL_W, GOAL_BACK_H);   // 竖直的矩形后网

    // 纹理：优先读 textures/ 文件夹里的 BMP（找来的图片素材转 BMP 放这里即可生效），
    // 文件不存在就回退到程序生成的纹理
    g_grassTex = loadBMPTexture("textures/grass.bmp", true);
    if (!g_grassTex) g_grassTex = makeGrassTexture(256);
    g_ballTex = loadBMPTexture("textures/ball.bmp", true);
    if (!g_ballTex) g_ballTex = makeBallTexture(512);      // 分辨率高一点，补丁边缘更平滑
    g_netTex = loadBMPTexture("textures/net.bmp", true);
    if (!g_netTex) g_netTex = makeNetTexture(128);
    g_trackTex = loadBMPTexture("textures/track.bmp", true);   // 找不到文件就保持 0，用砖红固有色
    g_barkTex = loadBMPTexture("textures/bark.bmp", true);
    g_woodTex = loadBMPTexture("textures/wood.bmp", true);     // Neon 卡通材质包（优先于树皮照片）
    g_stoneTex = loadBMPTexture("textures/stone.bmp", true);
    g_fabricTex = loadBMPTexture("textures/fabric.bmp", true);
    g_plasterTex = loadBMPTexture("textures/plaster.bmp", true);
    g_shingleTex = loadBMPTexture("textures/shingle.bmp", true);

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
    g_seatTex = loadBMPTexture("textures/seat.bmp", true);
    if (!g_seatTex) g_seatTex = makeSeatTexture(256);
    g_lawnTex = loadBMPTexture("textures/lawn.bmp", true);
    if (!g_lawnTex) g_lawnTex = makeLawnTexture(256);
    g_buildTex = loadBMPTexture("textures/building.bmp", true);
    if (!g_buildTex) g_buildTex = makeBuildingTexture(256);

    // 树用的平铺网格：与普通几何体同形状，只是 UV 重复次数不同
    g_barkCyl = makeCylinder(0.5f, 20, 0.0f, 1.0f, 1.0f, 2.0f);
    g_leafSphere = makeSphere(0.5f, 20, 14, 2.0f, 2.0f);
    g_leafCone = makeCone(0.5f, 0.0f, 12, 0.0f, 1.0f, 2.0f, 1.5f);
    g_seatMesh = makeStadiumSeat(0.48f);
    g_hillSphere = makeSphere(0.5f, 24, 12, 10.0f, 5.0f);
}

// ===============================================================
//  地面：远景地面 + 椭圆跑道 + 椭圆草坪 + 场地线
// ===============================================================
static Node* buildGround(Node* root)
{
    // 最外面的大平面是给远处的影子“兜底”的：阴影是无限延伸的，
    // 没有地面接住的部分会直接画到天空背景上，看起来像悬空的条纹。
    // 现在铺上卡通草坪贴图（6 米一张循环平铺），远处再靠雾化过渡到地平线
    add(root, "远景地面", makePlane(600.0f, 600.0f, 100.0f), glm::vec3(0.0f, -0.02f, 0.0f),
        glm::vec3(0.0f), glm::vec3(1.0f), glm::vec4(0.64f, 0.72f, 0.52f, 1.0f), g_lawnTex, false);

    // 跑道外侧一圈硬化铺装（石面/灰泥质感），把跑道和看台、草地衔接起来
    float outerA = OVAL_A + LANES * LANE_W;
    float outerB = OVAL_B + LANES * LANE_W;
    Mesh* apron = makeOvalRing(outerA, outerB, outerA + 2.4f, outerB + 2.4f, OVAL_K, 96);
    add(root, "场边铺装", apron, glm::vec3(0.0f, -0.005f, 0.0f), glm::vec3(0.0f),
        glm::vec3(1.0f), g_plasterTex ? glm::vec4(0.82f, 0.80f, 0.74f, 1.0f)
                                      : glm::vec4(0.60f, 0.58f, 0.54f, 1.0f),
        g_plasterTex, false);

    // 跑道：有塑胶贴图就按真实纹理显示（固有色调淡作轻微染色），
    // 文件不存在则退回砖红基色
    add(root, "跑道", g_trackBase, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
        g_trackTex ? glm::vec4(1.0f) : glm::vec4(0.42f, 0.16f, 0.13f, 1.0f),
        g_trackTex, false);

    // 白色分道线（比跑道基色高一点，避免 z-fighting）
    glm::vec4 white(0.97f, 0.95f, 0.90f, 1.0f);
    for (int i = 0; i <= LANES; i++)
        add(root, "分道线" + std::to_string(i), g_laneLine[i], glm::vec3(0, 0.045f, 0),
            glm::vec3(0), glm::vec3(1.0f), white, 0, false);

    // 椭圆草坪
    add(root, "草坪", g_grassOval, glm::vec3(0.0f, 0.02f, 0.0f), glm::vec3(0.0f), glm::vec3(1.0f),
        glm::vec4(1.0f), g_grassTex, false);

    // 矩形球场线（草坪上再画一圈比赛用线），抬高避免与草坪 z-fighting
    float y = 0.055f;
    float hw = FIELD_W / 2, hl = FIELD_L / 2;
    add(root, "边线_左", g_box, glm::vec3(-hw, y, 0), glm::vec3(0), glm::vec3(0.12f, 0.01f, FIELD_L), white, 0, false);
    add(root, "边线_右", g_box, glm::vec3(hw, y, 0), glm::vec3(0), glm::vec3(0.12f, 0.01f, FIELD_L), white, 0, false);
    add(root, "底线_上", g_box, glm::vec3(0, y, -hl), glm::vec3(0), glm::vec3(FIELD_W, 0.01f, 0.12f), white, 0, false);
    add(root, "底线_下", g_box, glm::vec3(0, y, hl), glm::vec3(0), glm::vec3(FIELD_W, 0.01f, 0.12f), white, 0, false);
    add(root, "中线", g_box, glm::vec3(0, y, 0), glm::vec3(0), glm::vec3(FIELD_W, 0.01f, 0.12f), white, 0, false);
    add(root, "中圈", g_centerCircle, glm::vec3(0, y + 0.005f, 0), glm::vec3(0),
        glm::vec3(1.0f), white, 0, false);

    // 两端的罚球区（三根线围一个矩形）
    for (int s = 0; s < 2; s++)
    {
        float sg = (s == 0) ? -1.0f : 1.0f;         // 北门 / 南门
        float lineZ = sg * hl;
        float areaFrontZ = sg * (hl - 5.0f);
        std::string tag = (s == 0) ? "北" : "南";
        add(root, "罚球区_" + tag + "_左", g_box, glm::vec3(-7.0f, y, sg * (hl - 2.5f)),
            glm::vec3(0), glm::vec3(0.12f, 0.01f, 5.0f), white, 0, false);
        add(root, "罚球区_" + tag + "_右", g_box, glm::vec3(7.0f, y, sg * (hl - 2.5f)),
            glm::vec3(0), glm::vec3(0.12f, 0.01f, 5.0f), white, 0, false);
        add(root, "罚球区_" + tag + "_前", g_box, glm::vec3(0, y, areaFrontZ),
            glm::vec3(0), glm::vec3(14.0f, 0.01f, 0.12f), white, 0, false);
        (void)lineZ;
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
//  看台：台阶 + 一排排座椅，座椅按参考照片分成红/黄/蓝色块
//  局部坐标约定：+z 指向“远离球场”的方向，yawDeg 决定它面向哪边
// ===============================================================
static Node* buildGrandstand(Node* root, const std::string& tag, const glm::vec3& pos,
                             float yawDeg, int rows, float length, bool hasRoof, int seatStyle)
{
    glm::vec4 concrete(0.62f, 0.62f, 0.60f, 1.0f);
    glm::vec4 concrete2(0.50f, 0.50f, 0.48f, 1.0f);
    // 有石面贴图时固有色调淡（贴图 × 固有色相乘），保留两排之间的深浅交替
    glm::vec4 stepC0 = g_stoneTex ? glm::vec4(0.84f, 0.84f, 0.84f, 1.0f) : concrete;
    glm::vec4 stepC1 = g_stoneTex ? glm::vec4(0.72f, 0.72f, 0.72f, 1.0f) : concrete2;

    // 台阶是 30~44 米的长盒子：专属网格按实际尺寸平铺 UV（每 2.2 米一张石面），
    // 否则共享单位盒会把贴图沿长度拉成色块
    Mesh* stepMesh = makeBox(length, 0.45f, 1.2f, 2.2f);
    // 座椅配色按看台分别指定（参考深圳大学粤海校区体育场的照片）：
    // 每 10 个座位划成一个大色块，整片铺开，不再每 4 个座位一切换。
    // 颜色全部压成纸感的粉彩（略微提亮抵消座椅贴图的灰阶明暗）
    const glm::vec4 SEAT_RED(0.93f, 0.30f, 0.28f, 1.0f);
    const glm::vec4 SEAT_WHITE(0.97f, 0.94f, 0.88f, 1.0f);
    const glm::vec4 SEAT_BLUE(0.52f, 0.66f, 0.86f, 1.0f);
    const glm::vec4 SEAT_YELLOW(0.98f, 0.84f, 0.52f, 1.0f);
    glm::vec4 seatBlocks[4];
    int nSeatBlocks = 1;
    if (seatStyle == 0)          // 西主看台：大片红 + 白/蓝色块（照片里主看台的分区）
    {
        seatBlocks[0] = SEAT_RED;  seatBlocks[1] = SEAT_RED;
        seatBlocks[2] = SEAT_WHITE; seatBlocks[3] = SEAT_BLUE;
        nSeatBlocks = 4;
    }
    else if (seatStyle == 1)     // 北看台：红白蓝黄相间
    {
        seatBlocks[0] = SEAT_RED;   seatBlocks[1] = SEAT_WHITE;
        seatBlocks[2] = SEAT_BLUE;  seatBlocks[3] = SEAT_YELLOW;
        nSeatBlocks = 4;
    }
    else if (seatStyle == 2)     // 东看台：整片红（照片里东侧看台一水儿的红）
    {
        seatBlocks[0] = SEAT_RED;
        nSeatBlocks = 1;
    }
    else                         // 南看台：蓝为主 + 一段红
    {
        seatBlocks[0] = SEAT_BLUE; seatBlocks[1] = SEAT_BLUE; seatBlocks[2] = SEAT_RED;
        nSeatBlocks = 3;
    }

    Node* stand = add(root, "看台_" + tag, nullptr, pos, glm::vec3(0, yawDeg, 0));   // 第 2 层

    // 座椅按真实体育场的密度排布（间距约 0.65 米），每 4 个换一种颜色。
    // 座椅是合并好的一体式网格（1 个节点 = 1 次绘制），贴卡通塑料纹理
    int seatsPerRow = (int)(length / 0.65f);
    float x0 = -(seatsPerRow - 1) * 0.65f / 2.0f;

    for (int i = 0; i < rows; i++)
    {
        // 第 3 层：一层台阶（只做平移，缩放放在叶子节点上，
        // 否则缩放会沿层级传下去，把座椅间距放大几十倍）
        Node* step = add(stand, "台阶" + std::to_string(i), nullptr,
                         glm::vec3(0, 0.225f + i * 0.45f, i * 1.2f));
        add(step, "台阶体", stepMesh, glm::vec3(0), glm::vec3(0),
            glm::vec3(1.0f), (i % 2 == 0) ? stepC0 : stepC1, g_stoneTex);

        // 第 4 层：台阶上的座椅（座面高度 0.225 正好是台阶顶面）
        for (int j = 0; j < seatsPerRow; j++)
        {
            Node* seat = add(step, "座椅", g_seatMesh, glm::vec3(x0 + j * 0.65f, 0.225f, 0),
                             glm::vec3(0), glm::vec3(1.0f), seatBlocks[(j / 10) % nSeatBlocks], g_seatTex);
            seat->specular = glm::vec4(0.30f, 0.30f, 0.30f, 1.0f);
            seat->shininess = 42.0f;
            // 座椅很小，投影出来的阴影看不清，跳过阴影遍历省一半开销
            seat->castShadow = false;
        }
    }

    // 看台后墙：把台阶背面封起来，从场外/高空看是一整块实体，不是悬空的板
    Mesh* backWallMesh = makeBox(length, 3.15f, 0.25f, 2.2f);
    add(stand, "看台后墙", backWallMesh,
        glm::vec3(0, 1.575f, (rows - 1) * 1.2f + 0.6f + 0.125f), glm::vec3(0),
        glm::vec3(1.0f), stepC1, g_stoneTex);

    // 张拉膜顶棚：前低后高的斜板 + 前后两排立柱 + 横梁 + 屋面檩条
    // 关键：立柱高度由屋面板在该处的下表面反推，柱顶正好顶到屋面，不再悬空
    if (hasRoof)
    {
        const float roofFrontZ = -1.5f;                         // 前檐（悬挑到第一排座位前）
        const float roofBackZ  = (rows - 1) * 1.2f + 2.6f;      // 后檐（盖过最后一排）
        const float roofFrontY = 5.55f;                         // 前檐高度
        const float roofAngleD = 8.0f;                          // 屋面坡度（前低后高）
        const float roofTan = tanf(glm::radians(roofAngleD));
        const float roofBackY = roofFrontY + (roofBackZ - roofFrontZ) * roofTan;
        const float roofDepth = roofBackZ - roofFrontZ;
        const float roofMidZ = (roofFrontZ + roofBackZ) * 0.5f;
        const float roofMidY = (roofFrontY + roofBackY) * 0.5f;
        const float halfT = 0.06f / cosf(glm::radians(roofAngleD));   // 屋面板半厚对应的竖向偏移
        // 某个 z 处屋面板下表面的高度
        auto roofUnderY = [&](float z) { return roofMidY + (z - roofMidZ) * roofTan - halfT; };

        // 顶棚薄板同样用专属网格（编织布纹按 1.6 米平铺），模拟张拉膜的布面质感
        Mesh* roofMesh = makeBox(length + 2.4f, 0.12f, roofDepth, 1.6f);
        Node* roof = add(stand, "顶棚", roofMesh, glm::vec3(0, roofMidY, roofMidZ),
                         glm::vec3(-roofAngleD, 0, 0), glm::vec3(1.0f),
                         glm::vec4(0.97f, 0.94f, 0.89f, 1.0f), g_fabricTex);
        roof->specular = glm::vec4(0.05f);

        // 前檐封边：一条稍微深一点的蓝灰压边，交代屋面板的厚度和边界
        Node* fascia = add(roof, "顶棚前檐", g_box,
                           glm::vec3(0, -0.02f, -roofDepth * 0.5f + 0.06f), glm::vec3(0),
                           glm::vec3(length + 2.5f, 0.22f, 0.12f),
                           glm::vec4(0.80f, 0.76f, 0.72f, 1.0f));
        fascia->castShadow = false;

        // 屋面板下面的纵向檩条（作为顶棚节点的子节点，跟着屋面一起倾斜）
        glm::vec4 steel(0.78f, 0.74f, 0.70f, 1.0f);
        glm::vec4 rafterC(0.68f, 0.64f, 0.62f, 1.0f);
        const int rafters = 7;
        for (int r = 0; r < rafters; r++)
        {
            float rx = -(length + 2.4f) * 0.5f + 0.6f + r * ((length + 2.4f) - 1.2f) / (rafters - 1);
            Node* rafter = add(roof, "顶棚檩条", g_box, glm::vec3(rx, -0.15f, 0.0f), glm::vec3(0),
                               glm::vec3(0.14f, 0.18f, roofDepth - 0.4f), rafterC);
            rafter->castShadow = false;
        }

        // 后排立柱：5 根，落在最后一排台阶后面，柱顶正好顶到后檐屋面下表面
        const int nBack = 5;
        float zb = roofBackZ - 0.55f;
        float hb = roofUnderY(zb) + 0.02f;                     // 往上多插 2cm 埋进屋面
        for (int p = 0; p < nBack; p++)
        {
            float px = -(length / 2 - 0.5f) + p * ((length - 1.0f) / (nBack - 1));
            add(stand, "顶棚柱_后", g_cyl, glm::vec3(px, 0, zb), glm::vec3(0),
                glm::vec3(0.18f, hb, 0.18f), steel);
        }

        // 前排立柱：3 根，立在看台最前一排台阶前的地面上（铺装边缘）
        const float zf = roofFrontZ + 0.55f;
        const float hf = roofUnderY(zf) + 0.02f;
        for (int p = 0; p < 3; p++)
        {
            float px = (p == 1) ? 0.0f : ((p == 0) ? -(length * 0.36f) : (length * 0.36f));
            add(stand, "顶棚柱_前", g_cyl, glm::vec3(px, 0, zf), glm::vec3(0),
                glm::vec3(0.16f, hf, 0.16f), steel);
        }

        // 前后横梁：把一排柱子的柱头连成一条，视觉上“柱—梁—屋面”连成整体
        add(stand, "顶棚横梁_后", g_box, glm::vec3(0, roofUnderY(zb) - 0.05f, zb), glm::vec3(0),
            glm::vec3(length + 1.0f, 0.18f, 0.16f), steel);
        add(stand, "顶棚横梁_前", g_box, glm::vec3(0, roofUnderY(zf) - 0.05f, zf), glm::vec3(0),
            glm::vec3(length + 1.0f, 0.18f, 0.16f), steel);
    }

    return stand;
}

// ===============================================================
//  西主看台的白色张拉膜顶棚（深大体育场的标志性造型，参考照片）：
//  6 片前后向的膜板沿长度方向排开，相邻两片朝相反方向微微侧倾，
//  形成波浪状的起伏轮廓；后面两根桅杆 + 斜拉索把膜“吊”起来。
//  传入 standX（看台中心的 x）和 rows（台阶排数），局部坐标约定与
//  buildGrandstand 一致：+z 指向远离球场（朝西），绕 y 转 -90 度
// ===============================================================
static Node* buildWestMembrane(Node* root, float standX, int rows)
{
    const float frontZ = -2.2f;                       // 前檐（悬挑到第一排座位前）
    const float backZ  = (rows - 1) * 1.2f + 2.6f;    // 后檐（盖过最后一排）
    const float frontY = 7.5f;
    const float backY  = 10.8f;
    const float depth  = backZ - frontZ;
    const float midZ   = (frontZ + backZ) * 0.5f;
    const float midY   = (frontY + backY) * 0.5f;

    Node* membrane = add(root, "主看台张拉膜", nullptr,
                         glm::vec3(standX, 0, 0), glm::vec3(0, -90.0f, 0));

    // 膜面：前后两段主板在中脊处相接（照片里前低—中脊—后高的柔和拱形），
    // 每段绕 x 轴微微倾斜。绕 x 转 θ 时端点高度变化 = ∓(len/2)sinθ，
    // 所以 θ = asin((y0 - y1) / len) 正好让 z0 端落在 y0、z1 端落在 y1
    const float ridgeZ = frontZ + depth * 0.45f;
    const float ridgeY = midY + 1.0f;
    auto slab = [&](float z0, float z1, float y0, float y1) {
        float len = z1 - z0;
        float angD = glm::degrees(asinf((y0 - y1) / len));
        Node* slabN = add(membrane, "膜板", makeBox(46.4f, 0.12f, len + 0.25f, 1.6f),
                          glm::vec3(0, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f),
                          glm::vec3(angD, 0, 0),
                          glm::vec3(1.0f), glm::vec4(0.98f, 0.96f, 0.92f, 1.0f), g_fabricTex);
        slabN->specular = glm::vec4(0.06f);
    };
    slab(frontZ, ridgeZ, frontY, ridgeY);
    slab(ridgeZ, backZ, ridgeY, backY);

    // 中脊压边：盖住前后两段膜的接缝，避免缝隙里透出下面的桁架
    add(membrane, "中脊压边", g_box, glm::vec3(0, ridgeY - 0.02f, ridgeZ),
        glm::vec3(0), glm::vec3(46.4f, 0.16f, 1.3f),
        glm::vec4(0.98f, 0.96f, 0.92f, 1.0f), g_fabricTex);

    // 前檐波浪边：沿前檐挂一排压扁的白圆球，像张拉膜剪出来的波浪边
    Mesh* scallopM = makeSphere(0.5f, 16, 10);
    for (int i = 0; i < 12; i++)
    {
        Node* sc = add(membrane, "膜边波浪" + std::to_string(i), scallopM,
                       glm::vec3(-20.7f + i * 3.76f, frontY - 0.05f, frontZ + 0.05f),
                       glm::vec3(0), glm::vec3(2.1f, 0.55f, 0.8f),
                       glm::vec4(0.98f, 0.96f, 0.92f, 1.0f), g_fabricTex);
        sc->specular = glm::vec4(0.06f);
        sc->castShadow = false;
    }


    // 后面两根桅杆 + 从桅杆顶斜拉到前檐的拉索（照片里最显眼的杆件）
    glm::vec4 mastC(0.72f, 0.68f, 0.64f, 1.0f);
    const float mastX = 21.5f, mastZ = backZ + 0.4f, mastH = 14.5f;
    for (int m = 0; m < 2; m++)
    {
        float mx = (m == 0) ? -mastX : mastX;
        add(membrane, "桅杆" + std::to_string(m), g_cyl, glm::vec3(mx, 0, mastZ),
            glm::vec3(0), glm::vec3(0.28f, mastH, 0.28f), mastC);
        // 拉索：细圆柱，从桅杆顶斜到前檐。圆柱默认沿 +y，
        // 绕 x 轴转 atan2(dz, dy) 就指向斜下方的前檐点
        float y0 = frontY + 0.05f, z0 = frontZ + 0.05f;
        float dy = mastH - 0.2f - y0, dz = mastZ - z0;
        float len = sqrtf(dy * dy + dz * dz);
        add(membrane, "拉索" + std::to_string(m), g_cyl, glm::vec3(mx, y0, z0),
            glm::vec3(glm::degrees(atan2f(dz, dy)), 0, 0),
            glm::vec3(0.05f, len, 0.05f), mastC);
    }

    // 后墙上的校徽：两片叠起来的圆纸片（白底 + 红圈），照片里后墙正中有一枚校徽
    float wallZ = (rows - 1) * 1.2f + 0.725f;
    add(membrane, "校徽底", g_cyl, glm::vec3(0, 2.5f, wallZ + 0.16f), glm::vec3(90, 0, 0),
        glm::vec3(2.0f, 0.06f, 2.0f), glm::vec4(0.98f, 0.95f, 0.90f, 1.0f));
    add(membrane, "校徽环", g_cyl, glm::vec3(0, 2.5f, wallZ + 0.22f), glm::vec3(90, 0, 0),
        glm::vec3(1.35f, 0.06f, 1.35f), glm::vec4(0.90f, 0.64f, 0.58f, 1.0f));
    add(membrane, "校徽芯", g_cyl, glm::vec3(0, 2.5f, wallZ + 0.28f), glm::vec3(90, 0, 0),
        glm::vec3(0.70f, 0.06f, 0.70f), glm::vec4(0.98f, 0.95f, 0.90f, 1.0f));

    return membrane;
}

static Node* buildStands(Node* root)
{
    float outerA = OVAL_A + LANES * LANE_W;     // 28.76
    float outerB = OVAL_B + LANES * LANE_W;     // 38.76

    // ============================================================
    //  连续的椭圆形看台（参考深大照片）：整座体育场是一个围住跑道的
    //  椭圆建筑，看台座位铺在它的坡顶上，内低外高，像一圈屋顶。
    //  做法：沿跑道同一条超椭圆均分 N 段，每段调用一次 buildGrandstand
    //  （台阶沿本地 +z 升高），把本地 +z 对准椭圆的外法线，
    //  座位自然形成内低外高的碗状；段与段相互搭住，不留缝
    // ============================================================
    const float standA = outerA + 2.4f + 0.6f;   // 看台内沿（铺装圈外侧）
    const float standB = outerB + 2.4f + 0.6f;
    const int   N_SEG  = 32;                     // 椭圆一圈的分段数
    const int   ROWS   = 7;                      // 每段台阶排数（内低外高）

    // 超椭圆 |x/a|^3 + |z/b|^3 = 1 的参数化（与跑道/铺装同一条曲线）
    auto superPt = [](float t, float a, float b) {
        float c = cosf(t), sn = sinf(t);
        return glm::vec2((c < 0 ? -1.0f : 1.0f) * a * powf(fabsf(c), 2.0f / 3.0f),
                         (sn < 0 ? -1.0f : 1.0f) * b * powf(fabsf(sn), 2.0f / 3.0f));
    };

    for (int i = 0; i < N_SEG; i++)
    {
        float t0 = (float)i / N_SEG * 6.2831853f;
        float t1 = (float)(i + 1) / N_SEG * 6.2831853f;
        float tm = 0.5f * (t0 + t1);
        glm::vec2 p0 = superPt(t0, standA, standB);
        glm::vec2 p1 = superPt(t1, standA, standB);
        glm::vec2 pm = superPt(tm, standA, standB);

        // 段长：两端点弦长 ×1.10，相邻段互相搭住，外缘不露缝
        float segLen = glm::length(p1 - p0) * 1.10f;

        // 外法线：用相邻两点连线转 90° 得到，再统一指向外侧
        glm::vec2 tang = p1 - p0;
        glm::vec2 nrm = glm::normalize(glm::vec2(tang.y, -tang.x));
        if (nrm.x * pm.x + nrm.y * pm.y < 0.0f) nrm = -nrm;
        float yaw = glm::degrees(atan2f(nrm.x, nrm.y));   // 本地 +z 对准外法线

        // 座椅配色按方位分大区（参照深大照片）：西主看台红+白/蓝，
        // 东整片红，北红白蓝黄相间，南蓝为主
        int zone;
        if (fabsf(pm.x) > fabsf(pm.y)) zone = (pm.x < 0) ? 0 : 2;   // 西 / 东
        else                           zone = (pm.y < 0) ? 1 : 3;   // 北 / 南

        buildGrandstand(root, "段" + std::to_string(i),
                        glm::vec3(pm.x, 0, pm.y), yaw, ROWS, segLen, false, zone);

        // 裙墙：封住这段看台底部的悬空感，连成"椭圆建筑"的基座
        glm::vec2 base = pm - nrm * 0.62f;
        Node* skirt = add(root, "看台裙墙" + std::to_string(i), g_box,
                          glm::vec3(base.x, 0.85f, base.y), glm::vec3(0, yaw, 0),
                          glm::vec3(segLen, 1.7f, 0.16f),
                          glm::vec4(0.82f, 0.78f, 0.74f, 1.0f), g_stoneTex);
        skirt->castShadow = false;
    }

    // 西主看台的张拉膜顶棚（深大体育场的标志性造型）盖在椭圆碗上方
    buildWestMembrane(root, -standA, ROWS);

    // 东侧看台后墙的红色横幅（照片里东侧一整条红底白字横幅）：
    // 红底 + 几段白色短条暗示文字，纸片拼贴的感觉。
    // 后墙外沿 = 看台内沿 + (ROWS-1)*1.2 + 墙厚，横幅贴在墙外 8cm
    float eastX = standA + (ROWS - 1) * 1.2f + 0.725f + 0.08f;
    Node* eastBack = add(root, "东看台横幅", nullptr, glm::vec3(eastX, 0, 0),
                         glm::vec3(0, 90.0f, 0));
    add(eastBack, "横幅底", g_box, glm::vec3(0, 2.30f, 0), glm::vec3(0),
        glm::vec3(40.0f, 1.30f, 0.10f), glm::vec4(0.85f, 0.34f, 0.32f, 1.0f));
    for (int t = 0; t < 9; t++)
    {
        add(eastBack, "横幅字" + std::to_string(t), g_box,
            glm::vec3(-16.5f + t * 4.1f, 2.30f, 0.08f), glm::vec3(0),
            glm::vec3(2.6f, 0.44f, 0.02f), glm::vec4(0.98f, 0.95f, 0.90f, 1.0f));
    }

    // 广告牌：矮矮地立在两座球门后面的场边（不挡球门和看台）。
    // 不再是一块薄板：厚板面 + 上下深色包边 + 白色字条 + 后面两根支腿
    glm::vec4 adColors[4] = {
        glm::vec4(0.94f, 0.55f, 0.50f, 1.0f), glm::vec4(0.98f, 0.86f, 0.55f, 1.0f),
        glm::vec4(0.58f, 0.74f, 0.92f, 1.0f), glm::vec4(0.62f, 0.84f, 0.66f, 1.0f)
    };
    glm::vec4 adFrame(0.42f, 0.38f, 0.42f, 1.0f);
    glm::vec4 adLeg(0.70f, 0.66f, 0.64f, 1.0f);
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

    // 高杆灯：跑道外侧四个角
    glm::vec4 pole(0.74f, 0.72f, 0.70f, 1.0f);
    float lx = OVAL_A + LANES * LANE_W + 13.5f;
    float lz = OVAL_B + LANES * LANE_W + 13.5f;
    for (int i = 0; i < 4; i++)
    {
        float x = (i % 2 == 0) ? -lx : lx;
        float z = (i < 2) ? -lz : lz;
        Node* lamp = add(root, "灯柱", nullptr, glm::vec3(x, 0, z));
        add(lamp, "灯杆", g_cyl, glm::vec3(0), glm::vec3(0), glm::vec3(0.32f, 12.0f, 0.32f), pole);
        Node* head = add(lamp, "灯头", g_box, glm::vec3(0, 12.2f, 0), glm::vec3(0, 15, 0),
                         glm::vec3(2.8f, 0.6f, 0.45f), glm::vec4(0.97f, 0.95f, 0.90f, 1.0f));
        head->specular = glm::vec4(0.5f);

        g_obstacleCircles.push_back(glm::vec3(x, z, 0.55f));
    }

    // 跳远沙坑：南弯道跑道内侧一块浅色沙地（参考照片 3 的沙坑）
    Node* sand = add(root, "跳远沙坑", nullptr, glm::vec3(-8.0f, 0.02f, 27.0f));
    add(sand, "沙坑沿", g_box, glm::vec3(0, 0.02f, 0), glm::vec3(0),
        glm::vec3(8.0f, 0.05f, 4.6f), glm::vec4(0.80f, 0.74f, 0.62f, 1.0f), 0, false);
    add(sand, "沙坑", g_box, glm::vec3(0, 0.06f, 0), glm::vec3(0),
        glm::vec3(7.6f, 0.05f, 4.2f), glm::vec4(0.93f, 0.85f, 0.66f, 1.0f), 0, false);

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

// ===============================================================
//  种一棵树：立体贺卡式的"交叉纸板剪影"——两片互相垂直的竖直
//  纸板，每片印着整棵树（树干+树冠）的剪纸剪影（带 alpha）。
//  深色割线和白纸芯直接画在贴图里，这是平面纸片该有的双层边；
//  交叉叠放让树从任何角度看都有一片正对面，纸片感立体贺卡感兼得。
//  type：0 阔叶 / 1 塔形松柏 / 2 高瘦杨树
//  detailed 参数保留（旧的叶团树用），现在两种档位画同样的纸板
// ===============================================================
static void plantTree(Node* root, int& count, const glm::vec3& pos, int type, float s,
                      const glm::vec3& rotDeg, bool detailed, bool shadow)
{
    Node* tree = add(root, "树" + std::to_string(++count), nullptr, pos, rotDeg);

    // 每棵树轻微的明暗变化，像两批同色卡纸剪出来的
    float v = plantRand(0.90f, 1.10f);
    glm::vec4 tint(v, v, v * 0.98f, 1.0f);

    // 卡片尺寸（宽 x 高，米）与贴图
    float w, h;
    GLuint tex;
    if (type == 1)      { w = 4.2f; h = 5.6f; tex = g_cardPine; }
    else if (type == 2) { w = 3.2f; h = 6.6f; tex = g_cardPoplar; }
    else                { w = 5.0f; h = 5.2f; tex = g_cardBroad; }

    // 纸板：单位 XZ 平面，绕 x 转 90° 立起来（z 方向变竖直），
    // 先缩放（w 沿 x、h 沿 z）再旋转，所以缩放的 z 分量对应高度
    glm::vec3 scl(w * s, 1.0f, h * s);
    glm::vec3 t(0, h * s * 0.5f - 0.15f * s, 0);      // 底边略埋进草地
    // 树卡用"平面印刷"模式（unlit）：剪影是印在纸上的墨色，
    // 不按受光面计算明暗（竖直纸板按漫反射只能拿到一半光，会发闷），
    // 只保留轻微的朝向明暗，像剪纸成品本身
    Node* cardA = add(tree, "纸板A", g_treeCard, t, glm::vec3(90, 0, 0), scl, tint, tex, shadow);
    Node* cardB = add(tree, "纸板B", g_treeCard, t, glm::vec3(90, 90, 0), scl, tint, tex, shadow);
    Node* cardT = add(tree, "顶视纸片", g_treeCard, glm::vec3(0, h * s * 0.58f, 0),
        glm::vec3(0, 0, 0), glm::vec3(w * s * 0.72f, 1.0f, w * s * 0.72f),
        tint, g_treeTop, shadow);
    cardA->unlit = true;
    cardB->unlit = true;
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
        plantTree(root, count, glm::vec3(x, 0, z), type, s, rot, true, true);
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
    int beltLeft = 0, beltType = 0;
    for (int i = 0; i < 58; i++)
    {
        float t = (i + 0.5f) / 58.0f * 6.2831853f + plantRand(-0.035f, 0.035f);
        float rf = plantRand(1.0f, 1.28f);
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
        plantTree(root, count, glm::vec3(x, 0, z), beltType, s, rot, false, false);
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
        // 而是有"纸的厚度感"的剪片
        glm::vec4 bodyC(0.80f * t.g, 0.83f * t.g, 0.86f * t.g, 1.0f);
        const float fold = 9.0f;                          // 每边折角（度）
        for (int hf = 0; hf < 2; hf++)
        {
            float sgn = (hf == 0) ? -1.0f : 1.0f;
            Node* half = add(node, "楼身折页" + std::to_string(hf), nullptr,
                             glm::vec3(0, 0, 0), glm::vec3(0, sgn * fold, 0));
            Mesh* faceMesh = makeBox(t.w * 0.5f, t.h, 0.7f, 6.0f);
            add(half, "纸板楼面", faceMesh, glm::vec3(sgn * t.w * 0.26f, t.h * 0.5f, 0),
                glm::vec3(0), glm::vec3(1.0f), bodyC, g_plasterTex, false);
            Node* cap = add(half, "顶边白纸芯", g_box,
                            glm::vec3(sgn * t.w * 0.26f, t.h + 0.12f, 0), glm::vec3(0),
                            glm::vec3(t.w * 0.5f + 0.16f, 0.24f, 0.82f),
                            glm::vec4(0.97f, 0.95f, 0.90f, 1.0f), 0, false);
            cap->unlit = true;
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
    // 小云团：12 朵，每朵只有 3~4 个云球、尺寸是原来的一半左右，
    // 云影大约 8~11 米宽，飘过操场时是一块块小阴影，不再一整片压在半个场地上。
    // 位置不直接写：先给定“影子落点”，再按光源方向 (45,90,60) 反推云的高度位置。
    // 平行光下影子的水平偏移 = (-0.5*y, -0.667*y)，反过来：
    //     云位置 = (shadowX + 0.5*y, y, shadowZ + 0.667*y)
    struct CloudDef { float shadowX, shadowZ, y, speed, scale; };
    const CloudDef defs[12] = {
        { -26.0f,   8.0f, 40.0f, 3.0f, 0.24f },
        { -10.0f, -14.0f, 42.0f, 2.6f, 0.27f },
        {   4.0f,  12.0f, 39.0f, 3.5f, 0.23f },
        {  18.0f,  -4.0f, 41.0f, 3.1f, 0.26f },
        {  32.0f,  10.0f, 43.0f, 2.8f, 0.25f },
        { -44.0f,   2.0f, 40.0f, 3.3f, 0.23f },
        {  46.0f, -10.0f, 42.0f, 2.9f, 0.26f },
        { -62.0f,  14.0f, 41.0f, 3.6f, 0.24f },
        {  62.0f,   6.0f, 40.0f, 2.7f, 0.25f },
        { -82.0f,  -6.0f, 43.0f, 3.2f, 0.24f },
        {  82.0f,  12.0f, 41.0f, 3.4f, 0.23f },
        {   0.0f,  22.0f, 44.0f, 3.0f, 0.25f },
    };
    glm::vec4 cloudColor(0.99f, 0.975f, 0.95f, 1.0f);
    // 云团的形状模板：相对中心的 (dx, dy, 半径)
    const float puffs[4][3] = {
        { -8.0f, -1.5f, 11.0f }, { 0.0f, 1.2f, 14.0f }, { 8.5f, -1.2f, 11.5f }, { 2.0f, 3.5f, 9.0f }
    };
    for (int c = 0; c < 12; c++)
    {
        const CloudDef& d = defs[c];
        glm::vec3 pos(d.shadowX + 0.5f * d.y, d.y, d.shadowZ + 0.667f * d.y);
        Node* cloud = add(root, "云" + std::to_string(c), nullptr, pos);   // 第 2 层
        int nPuffs = 3 + (c % 2);
        float S = d.scale;
        float dir = (c % 3 == 1) ? -1.0f : 1.0f;     // 左右镜像，避免每朵云一个模样
        for (int p = 0; p < nPuffs; p++)
        {
            float r = puffs[p][2] * (0.9f + 0.1f * ((c + p) % 3));
            Node* puff = add(cloud, "云团", g_sphere,
                glm::vec3(puffs[p][0] * S * dir, puffs[p][1] * S, puffs[p][2] * S * 0.4f),
                glm::vec3(0),
                glm::vec3(r * 1.6f * S, r * 0.45f * S, r * S),
                cloudColor, 0, false);
            // 纸雕风：云是几片剪出来的白卡纸——不做光照、不投影
            //（写实的“云影扫过操场”在纸面风格里会像一块块脏污）
            puff->unlit = true;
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
    buildBackground(g_root);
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
