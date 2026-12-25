#ifndef SCENE_H
#define SCENE_H

#include "Angel.h"
#include "Mesh.h"

#include <string>
#include <vector>

// ---------------------------------------------------------------
//  Node：层级建模的一个节点
//  local 是相对父节点的变换（平移 * 旋转 * 缩放），
//  子节点的世界矩阵 = 父节点世界矩阵 * 自己的 local，
//  这就是实验补充 1、2 里层级建模的做法。
// ---------------------------------------------------------------
struct Node
{
    std::string name;

    glm::mat4 local = glm::mat4(1.0f);
    glm::vec3 pivot = glm::vec3(0.0f);   // 关节的支点（相对父节点），供摆腿动画使用
    glm::vec3 restScale = glm::vec3(1.0f); // 关节节点的固定缩放（摆角变化时保持）

    Mesh*  mesh = nullptr;               // 空节点只做变换，不画东西
    GLuint tex = 0;                      // 0 表示不采样纹理
    glm::vec4 color = glm::vec4(1.0f);   // 物体固有色
    glm::vec4 specular = glm::vec4(0.12f, 0.12f, 0.12f, 1.0f);
    float shininess = 32.0f;
    bool castShadow = true;              // 地面这类“接收阴影”的物体不投影
    float shadowStrength = 1.0f;         // 纸雕风格：这个物体的影子画多深（云影很淡）
    bool unlit = false;                  // 纸雕风格：1 = 平面剪纸（云），不做光照
    float outline = 0.0f;                // 纸雕风格：>0 时轮廓处压深色剪纸割边（树冠/树干用）
    float torn = 0.0f;                   // 纸雕风格：>0 时大片表面画撕纸缝（草坪/跑道）
    float tornScale = 0.25f;             // 撕纸缝分块密度（每米多少块）
    float confetti = 0.0f;               // 纸雕风格：>0 时表面撒彩色纸屑（看台座椅条带用）
    float noiseScale = 1.0f;             // 表面噪声总开关：0 = 完全干净的卡纸（书页用）
    float whiten = 0.0f;                 // 提白：>0 时管线末端向纸白拉（书页抵消黄移）

    std::vector<Node*> children;
    Node* add(Node* child) { children.push_back(child); return child; }
};

// 着色器里需要用到的 uniform 位置
struct ShaderLocs
{
    GLuint program = 0;
    GLint model = -1, view = -1, projection = -1;
    GLint isShadow = -1, useTexture = -1;
    GLint eye = -1;
    GLint lightAmbient = -1, lightDiffuse = -1, lightSpecular = -1, lightPosition = -1;
    GLint lightConstant = -1, lightLinear = -1, lightQuadratic = -1;
    GLint materialSpecular = -1, materialShininess = -1;
    GLint objectColor = -1, texture = -1;
    GLint pointSize = -1;          // 粒子的点大小（普通绘制传 1）
    GLint fogColor = -1;           // 距离雾颜色（与天空色保持一致）
    GLint paperStyle = -1;         // 纸雕风格开关：0 写实 / 1 纸雕
    GLint unlit = -1;              // 平面剪纸标记（云）
    GLint shadowStrength = -1;     // 影子深浅（云影淡）
    GLint outline = -1;            // 剪纸割边强度（树叶/树干）
    GLint torn = -1;               // 撕纸缝强度（大片地面）
    GLint tornScale = -1;          // 撕纸缝分块密度
    GLint confetti = -1;           // 彩色纸屑强度（看台条带）
    GLint noiseScale = -1;         // 表面噪声总开关（书页干净卡纸用）
    GLint whiten = -1;             // 提白强度（书页用）
    // M3 阴影贴图
    GLint shadowMap = -1;          // 光源深度图采样器（单元 1）
    GLint lightSpaceMat = -1;      // 光源 view * projection
    GLint enableShadowMap = -1;    // 离屏渲染时 = 1
};

// 场景尺寸约定（1 个单位 = 1 米），main.cpp 里判断边界和进球时也要用
extern const float FIELD_W;      // 草坪（椭圆场地内）矩形球场宽（x）
extern const float FIELD_L;      // 矩形球场长（z）
extern const float GOAL_Z;       // 球门线所在 z 的绝对值，两端各一个门：z = ±GOAL_Z
extern const float GOAL_W;       // 球门宽
extern const float GOAL_H;       // 球门高
extern const float GOAL_NET_D;   // 球网纵深（门线向后）
extern const float GOAL_BACK_H;  // 球网后沿高度（盒式球门：顶网从横梁斜落到后沿横杆）
extern const float POST_R;       // 门柱半径（碰撞检测用）

extern Node* g_root;extern Node* g_player;                       // 球员根节点
extern Node* g_thighL, *g_shinL;
extern Node* g_thighR, *g_shinR;
extern Node* g_armL, *g_armR;                // 肩关节，供摆臂动画使用
extern Node* g_elbowL, *g_elbowR;            // 肘关节，跑步时前臂弯起
extern Node* g_torso;                        // 躯干容器，跑步时前倾
extern Node* g_ball;                         // 足球节点

// 守门员：镇守北门（z = -GOAL_Z 一侧）的 NPC
extern Node* g_keeper;

// ---------------------------------------------------------------
//  人形角色的全部关节引用。球员和守门员共用同一套骨架结构，
//  动画代码（poseJoint）可以对任意一个角色独立驱动
// ---------------------------------------------------------------
struct HumanoidRig
{
    Node* root = nullptr;        // 整体位置与朝向的容器节点
    Node* torso = nullptr;       // 躯干容器（前倾用）
    Node* thighL = nullptr, *shinL = nullptr;
    Node* thighR = nullptr, *shinR = nullptr;
    Node* armL = nullptr, *armR = nullptr;
    Node* elbowL = nullptr, *elbowR = nullptr;
};
extern HumanoidRig g_playerRig;
extern HumanoidRig g_keeperRig;

// 人物不能穿过的障碍物（圆柱近似）：(x, z, 半径)，场景搭建时填充
extern std::vector<glm::vec3> g_obstacleCircles;
// 障碍物矩形碰撞盒（薄墙类，如广告牌）：(cx, cz, halfW, halfD)
extern std::vector<glm::vec4> g_obstacleRects;

// 人物活动边界：椭圆操场（草坪+跑道）的超椭圆半轴
extern const float PLAYER_BOUND_A;
extern const float PLAYER_BOUND_B;

void initSceneAssets();                      // 创建几何体与纹理
Node* buildScene();                          // 搭出整棵层级树
void updateClouds(float time);               // 云按规律飘动（随风平移，超出边界绕回）
HumanoidRig buildHumanoid(Node* parent, const std::string& name, const glm::vec3& pos,
                          float yawDeg, const glm::vec4& jersey, const glm::vec4& shorts,
                          const glm::vec4& sock, bool bobHair = false);   // 通用人形角色（球员/守门员共用，bobHair=true 为齐肩短发）

// 递归绘制：world = parent * node->local
void drawNode(Node* n, const glm::mat4& parent, const glm::mat4& shadowMatrix,
              bool shadowPass, const ShaderLocs& loc);

// 从根节点开始画（shadowPass = true 时画的是影子）
void drawScene(const glm::mat4& shadowMatrix, bool shadowPass, const ShaderLocs& loc);

// 由光源位置推出投影到 y=0 平面的阴影矩阵（实验 3.2 的做法）
glm::mat4 getShadowMatrix(const glm::vec3& lightPos);

// 设置某个关节的摆角（绕 x 轴，单位：弧度）
void poseJoint(Node* n, float angleX);

#endif
