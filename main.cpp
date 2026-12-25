/*
 *        Computer Graphics Course - Shenzhen University
 *    期末大作业 Demo —— 操场 · 射门练习场
 * ============================================================
 *  这是一个“灰模 + 功能”版本，用来先验证整体框架能不能跑：
 *    1) 层级建模：操场 → 球员 → 骨盆 → 大腿 → 小腿 → 球鞋（最深 6 层）
 *    2) 程序化生成几何体，不依赖 obj 模型文件
 *    3) 两种视角：自由环绕（鼠标/滚轮）与第三人称跟随（键盘控制球员）
 *    4) Phong 光照 + 平面投影阴影（实验 3.2 的做法）
 *    5) 踢球：简化物理（速度 + 重力 + 落地弹跳 + 进球判定）
 * ============================================================
 */

#include "Angel.h"
#include "Camera.h"
#include "Scene.h"

#include <cstdio>
#include <cstring>
#include <vector>
#include <cmath>

#ifdef _WIN32
#include <windows.h>
#endif

// 窗口标题必须写成“学号_姓名_期末大作业”
#define TITLE "2024150155_李安娜_期末大作业"

const int WIDTH = 1280;
const int HEIGHT = 720;

// ---------------- 视角模式 ----------------
enum ViewMode
{
    MODE_FREE = 0,    // 自由环绕：鼠标旋转、滚轮缩放、WASD 平移
    MODE_FOLLOW = 1   // 第三人称：键盘控制球员，相机跟在身后
};

static GLFWwindow* g_window = nullptr;
static Camera g_camera;
static ShaderLocs g_loc;
static ViewMode g_mode = MODE_FREE;
static bool g_keys[1024] = { false };

// ---------------- 自由环绕相机的参数 ----------------
static float g_yaw = 0.0f;         // 方位角（度），0 表示在 +z 方向看过去
static float g_pitch = 30.0f;      // 仰角（度）
static float g_dist = 58.0f;       // 相机到目标的距离
static glm::vec3 g_target(0.0f, 0.5f, -4.0f);
static bool g_dragging = false;
static double g_lastX = 0.0, g_lastY = 0.0;

// ---------------- 球员状态 ----------------
static glm::vec3 g_playerPos(0.0f, 0.0f, -8.0f);
static float g_playerYaw = 180.0f;     // 度，180 表示朝 -z（朝球门）
static float g_playerSpeed = 0.0f;     // 当前移动速度，供摆腿动画用
static glm::vec3 g_playerMove(0.0f);   // 本帧的移动方向*速度（带球推动足球时用）

// ---------------- 足球状态 ----------------
static glm::vec3 g_ballPos(0.4f, 0.2f, -9.6f);   // 起步时就放在球员脚边
static glm::vec3 g_ballPrev(0.4f, 0.2f, -9.6f);  // 上一帧的球位置（进球判定用）
static glm::vec3 g_ballVel(0.0f);
static float g_ballSpin = 0.0f;
const float BALL_R = 0.2f;

// 球是否已经在网兜里（从正面门框范围内越过了球门线才置位）。
// 从侧面绕进球网区域的球不在网兜状态里，会被侧网弹开、也不算进球
static bool g_inNetBox[2] = { false, false };

// ---------------- 碰撞检测参数 ----------------
const float PLAYER_R = 0.42f;          // 球员的水平碰撞半径
const float DRIBBLE_DIST = 0.72f;      // 球心距球员中心小于此值时被视为“带着走”

// ---------------- 玩法状态 ----------------
static float g_kickTimer = 0.0f;       // 射门动画计时
static int g_scoreN = 0;               // 打进北门（-z）的球数
static int g_scoreS = 0;               // 打进南门（+z）的球数
static int g_shots = 0;                // 射门总次数（屏幕右上角显示）
static bool g_scored = false;
static double g_scoredTime = 0.0;

// ---------------- 连击系统 ----------------
static int g_combo = 0;                // 当前连击数（连续进球，被扑/打飞清零）
static int g_bestCombo = 0;            // 本次运行的最佳连击
static bool g_shotPending = false;     // 上一脚还没定性（进了 or 没进）
static float g_comboFlash = 0.0f;      // 连击数字的高亮闪烁计时
static float g_ballStill = 0.0f;       // 球静止计时（判“这脚打飞了”用）

// ---------------- 限时挑战 ----------------
const float CHALLENGE_TIME = 60.0f;    // 每轮挑战 60 秒
static bool g_challengeOn = false;
static float g_challengeLeft = 0.0f;
static int g_challengeScore = 0;       // 本轮挑战的进球数
static int g_challengeBest = 0;        // 本次运行的最佳纪录
static bool g_gameOver = false;        // 挑战结束后的定格帧（GAME OVER 画面）
static bool g_paused = false;          // 按 P 暂停/继续（画面和倒计时全部冻结）

// ---------------- 守门员 ----------------
static glm::vec3 g_keeperPos(0.0f, 0.0f, -(GOAL_Z - 1.3f));
static float g_keeperVelX = 0.0f;      // 本帧横移速度（供扑救动画判断）
static float g_saveTimer = 0.0f;       // 扑救动作的剩余时间
static float g_saveDir = 0.0f;         // 扑救方向（+1 向右 / -1 向左）
static float g_keeperY = 0.0f;         // 守门员扑救跳跃的离地高度
static float g_keeperYVel = 0.0f;      // 扑救跳跃的竖直速度
static const float KEEPER_R = 0.50f;   // 守门员的水平碰撞半径

// 人物跳跃：竖直方向的速度和离地高度（1 单位 = 1 米）
static float g_playerVelY = 0.0f;
static float g_playerY = 0.0f;

// ---------------- 射门粒子 ----------------
struct Particle
{
    glm::vec3 pos;
    glm::vec3 vel;
    glm::vec3 color;  // 粒子颜色（进球庆祝用彩色，踢球碎屑用白色）
    float life;      // 剩余寿命（秒）
    float life0;     // 初始寿命，算透明度用
};
static const int MAX_PARTICLES = 512;
static std::vector<Particle> g_particles;
static GLuint g_particleVAO = 0, g_particleVBO = 0;

// ---------------- 光照 ----------------
static glm::vec3 g_lightPos(45.0f, 90.0f, 60.0f);   // 高处偏一侧的光源，相当于正午偏斜的太阳

// ---------------- 光照三档切换（1 强度 / 2 方向 / 3 颜色）----------------
// 基准值 = 默认的自然白光；颜色档位以"色调乘子"的形式叠加在基准上，
// 强度档位整体缩放（高光按平方弱化，暗处高光不应刺眼）
static const glm::vec3 LIGHT_BASE_AMB(0.55f, 0.58f, 0.62f);
static const glm::vec3 LIGHT_BASE_DIF(0.85f, 0.82f, 0.75f);
static const glm::vec3 LIGHT_BASE_SPEC(0.90f, 0.90f, 0.90f);
static glm::vec4 g_lightAmbient(0.55f, 0.58f, 0.62f, 1.0f);
static glm::vec4 g_lightDiffuse(0.85f, 0.82f, 0.75f, 1.0f);
static glm::vec4 g_lightSpecular(0.90f, 0.90f, 0.90f, 1.0f);
static glm::vec3 g_skyColor(0.72f, 0.80f, 0.88f);   // 干净暖蓝背景色，随光色档位变化
static int g_lightIntensityIdx = 0;                 // 1 键循环：0 明亮 1 柔和 2 昏暗
static int g_lightDirIdx = 0;                       // 2 键循环：0 上午 1 正午 2 黄昏
static int g_lightColorIdx = 0;                     // 3 键循环：0 白光 1 暖橙 2 冷蓝

struct LightColorPreset { const char* name; glm::vec3 ambTint, difTint, specTint, sky; };
static const LightColorPreset LIGHT_COLORS[3] = {
    { "自然白光", glm::vec3(1.00f, 1.00f, 1.00f), glm::vec3(1.00f, 1.00f, 1.00f),
      glm::vec3(1.00f, 1.00f, 1.00f), glm::vec3(0.72f, 0.80f, 0.88f) },   // 干净暖蓝
    { "暖橙夕照", glm::vec3(1.08f, 0.88f, 0.76f), glm::vec3(1.15f, 0.80f, 0.55f),
      glm::vec3(1.05f, 0.85f, 0.65f), glm::vec3(0.80f, 0.72f, 0.62f) },   // 暖蓝偏夕照
    { "冷蓝月光", glm::vec3(0.62f, 0.74f, 1.05f), glm::vec3(0.55f, 0.68f, 1.05f),
      glm::vec3(0.60f, 0.72f, 1.05f), glm::vec3(0.34f, 0.40f, 0.52f) },   // 深蓝暗背景
};
static const float LIGHT_INTENSITY_K[3] = { 1.0f, 0.72f, 0.48f };
static const char* LIGHT_INTENSITY_NAME[3] = { "明亮", "柔和", "昏暗" };
static const glm::vec3 LIGHT_DIRS[3] = {
    glm::vec3(45.0f, 90.0f, 60.0f),    // 上午：东南上方，影子斜向一侧
    glm::vec3(0.0f, 115.0f, 15.0f),    // 正午：几乎头顶，影子缩到脚边
    glm::vec3(85.0f, 45.0f, -55.0f),   // 黄昏：低角度斜射，影子拉得很长
};
static const char* LIGHT_DIR_NAME[3] = { "上午斜射", "正午顶光", "黄昏侧射" };

// 由强度档位 + 颜色档位混合出最终的光颜色（写进全局，供上传 uniform）
static void refreshLightMix()
{
    float k = LIGHT_INTENSITY_K[g_lightIntensityIdx];
    const LightColorPreset& c = LIGHT_COLORS[g_lightColorIdx];
    g_lightAmbient  = glm::vec4(LIGHT_BASE_AMB * k * c.ambTint, 1.0f);
    g_lightDiffuse  = glm::vec4(LIGHT_BASE_DIF * k * c.difTint, 1.0f);
    g_lightSpecular = glm::vec4(LIGHT_BASE_SPEC * (k * k) * c.specTint, 1.0f);
    g_skyColor = c.sky;
}

// 把当前光照状态上传给着色器（天空色同步给 glClearColor 和雾色）
static void applyLightPreset()
{
    glUseProgram(g_loc.program);
    glUniform4fv(g_loc.lightAmbient, 1, glm::value_ptr(g_lightAmbient));
    glUniform4fv(g_loc.lightDiffuse, 1, glm::value_ptr(g_lightDiffuse));
    glUniform4fv(g_loc.lightSpecular, 1, glm::value_ptr(g_lightSpecular));
    glUniform3fv(g_loc.lightPosition, 1, glm::value_ptr(g_lightPos));
    glUniform3fv(g_loc.fogColor, 1, glm::value_ptr(g_skyColor));
    glClearColor(g_skyColor.r, g_skyColor.g, g_skyColor.b, 1.0f);
    glUseProgram(0);
}

// 三个循环开关：强度 / 方向 / 颜色
static void cycleLightIntensity()
{
    g_lightIntensityIdx = (g_lightIntensityIdx + 1) % 3;
    refreshLightMix();
    applyLightPreset();
    printf("光照强度: %s\n", LIGHT_INTENSITY_NAME[g_lightIntensityIdx]);
}

static void cycleLightDirection()
{
    g_lightDirIdx = (g_lightDirIdx + 1) % 3;
    g_lightPos = LIGHT_DIRS[g_lightDirIdx];
    applyLightPreset();
    printf("光照方向: %s（阴影方向同步变化）\n", LIGHT_DIR_NAME[g_lightDirIdx]);
}

static void cycleLightColor()
{
    g_lightColorIdx = (g_lightColorIdx + 1) % 3;
    refreshLightMix();
    applyLightPreset();
    printf("光照颜色: %s（天空色同步）\n", LIGHT_COLORS[g_lightColorIdx].name);
}

static double g_lastTime = 0.0;
static double g_time = 0.0;

// ===============================================================
//  小工具
// ===============================================================
static glm::vec3 forwardVec(float yawDeg)
{
    // 球员/相机的水平朝前方向
    float y = glm::radians(yawDeg);
    return glm::vec3(sinf(y), 0.0f, cosf(y));
}

// 把球员从门柱、球网里推出去（人也不能穿模）
static void collidePlayerWithGoals()
{
    for (int s = 0; s < 2; s++)
    {
        float sg = (s == 0) ? -1.0f : 1.0f;    // 北门 sg=-1，南门 sg=+1
        float gz = sg * GOAL_Z;

        // 两根门柱：当作竖直圆柱，水平方向把人推开
        for (int p = 0; p < 2; p++)
        {
            float px = (p == 0) ? -GOAL_W / 2 : GOAL_W / 2;
            glm::vec2 d(g_playerPos.x - px, g_playerPos.z - gz);
            float dist = glm::length(d);
            float minDist = PLAYER_R + POST_R;
            if (dist < minDist && dist > 1e-4f && g_playerPos.y < GOAL_H + 1.0f)
            {
                glm::vec2 n = d / dist;
                g_playerPos.x = px + n.x * minDist;
                g_playerPos.z = gz + n.y * minDist;
            }
        }

        // 球网区域：网内不许进人，从门线方向挡回去
        if (fabsf(g_playerPos.x) < GOAL_W / 2 + 0.4f &&
            g_playerPos.z * sg > GOAL_Z - 0.5f &&
            g_playerPos.z * sg < GOAL_Z + GOAL_NET_D + 0.5f)
        {
            g_playerPos.z = sg * (GOAL_Z - 0.5f);
        }
    }
}

// 人不能穿过角旗、灯柱（Scene 搭建时把它们的碰撞圆填进了列表）。
// 注意：圆形推挤允许人贴着杆“滑”过去，这对细杆是合理的
static void collidePlayerWithObstacles()
{
    for (size_t i = 0; i < g_obstacleCircles.size(); i++)
    {
        const glm::vec3& o = g_obstacleCircles[i];
        glm::vec2 d(g_playerPos.x - o.x, g_playerPos.z - o.y);
        float dist = glm::length(d);
        float minDist = o.z + PLAYER_R;
        if (dist < minDist && dist > 1e-4f)
        {
            glm::vec2 n = d / dist;
            g_playerPos.x = o.x + n.x * minDist;
            g_playerPos.z = o.y + n.y * minDist;
        }
    }
}

// 人不能穿过广告牌这类“薄墙”：矩形碰撞盒，从穿透量最小的方向推出去。
// 圆形碰撞对宽板会失效——人贴着端头的圆滑绕半圈就溜过去了
static void collidePlayerWithRects()
{
    for (size_t i = 0; i < g_obstacleRects.size(); i++)
    {
        const glm::vec4& r = g_obstacleRects[i];
        float dx = g_playerPos.x - r.x;
        float dz = g_playerPos.z - r.y;
        float px = (r.z + PLAYER_R) - fabsf(dx);   // x 方向的重叠深度
        float pz = (r.w + PLAYER_R) - fabsf(dz);   // z 方向的重叠深度
        if (px > 0.0f && pz > 0.0f)
        {
            if (pz <= px)   // 薄方向先顶住，就像撞墙
                g_playerPos.z = r.y + ((dz >= 0.0f) ? (r.w + PLAYER_R) : -(r.w + PLAYER_R));
            else
                g_playerPos.x = r.x + ((dx >= 0.0f) ? (r.z + PLAYER_R) : -(r.z + PLAYER_R));
        }
    }
}

// 球不能穿过广告牌（挡板）：和人物共用 g_obstacleRects 的矩形碰撞盒。
// 撞上薄方向（板面）就反弹，撞上端头沿 x 方向弹开；飞得比板面高的球直接越过
static void collideBallWithRects()
{
    for (size_t i = 0; i < g_obstacleRects.size(); i++)
    {
        const glm::vec4& r = g_obstacleRects[i];
        if (g_ballPos.y > 1.25f) continue;      // 板面高约 1.1m，高球飞过去

        float dx = g_ballPos.x - r.x;
        float dz = g_ballPos.z - r.y;
        float px = (r.z + BALL_R) - fabsf(dx);  // x 方向的重叠深度
        float pz = (r.w + BALL_R) - fabsf(dz);  // z 方向（薄方向）的重叠深度
        if (px <= 0.0f || pz <= 0.0f) continue;

        if (pz <= px)   // 撞的是板面：沿 z 方向顶出去并反弹
        {
            float s = (dz >= 0.0f) ? 1.0f : -1.0f;
            g_ballPos.z = r.y + s * (r.w + BALL_R);
            if (g_ballVel.z * s < 0.0f) g_ballVel.z = -g_ballVel.z * 0.55f;
        }
        else            // 撞的是板的端头：沿 x 方向弹开
        {
            float s = (dx >= 0.0f) ? 1.0f : -1.0f;
            g_ballPos.x = r.x + s * (r.z + BALL_R);
            if (g_ballVel.x * s < 0.0f) g_ballVel.x = -g_ballVel.x * 0.55f;
        }
    }
}

// 带球：人和球靠得太近时，把球往前推；人不动时球也会被人挡住
static void collidePlayerWithBall()
{
    glm::vec2 d(g_ballPos.x - g_playerPos.x, g_ballPos.z - g_playerPos.z);
    float dist = glm::length(d);
    float minDist = PLAYER_R + BALL_R;

    if (dist < minDist && dist > 1e-4f)
    {
        // 沿连线方向把球推到刚好不重叠的位置
        glm::vec2 n = d / dist;
        g_ballPos.x = g_playerPos.x + n.x * minDist;
        g_ballPos.z = g_playerPos.z + n.y * minDist;

        // 球员在移动 → 球被“带”着走，速度跟人一致并稍快一点
        if (g_playerSpeed > 0.1f)
        {
            g_ballVel.x = g_playerMove.x * 1.25f;
            g_ballVel.z = g_playerMove.z * 1.25f;
        }
        else
        {
            // 静止时球撞到人会被挡回来一点
            glm::vec2 bv(g_ballVel.x, g_ballVel.z);
            float into = glm::dot(bv, n);
            if (into < 0.0f)
            {
                g_ballVel.x -= n.x * into * 1.5f;
                g_ballVel.z -= n.y * into * 1.5f;
            }
        }
    }
}

static void resetBall()
{
    g_ballPos = glm::vec3(0.4f, BALL_R, -9.6f);
    g_ballVel = glm::vec3(0.0f);
    g_scored = false;
    g_inNetBox[0] = g_inNetBox[1] = false;
}

// 上一脚没有转化为进球（被扑出 / 打飞 / 球停了）→ 连击清零
static void onShotMissed()
{
    if (g_shotPending)
    {
        g_combo = 0;
        g_shotPending = false;
    }
}

// ===============================================================
//  射门粒子：踢球瞬间从球的位置爆开一圈白色碎屑，1 秒内渐隐
// ===============================================================
static float prand(int& seed)          // 0~1 的伪随机数（确定性，便于复现）
{
    seed = seed * 1103515245 + 12345;
    return ((seed >> 8) & 0xFFFF) / 65535.0f;
}

static void spawnKickParticles()
{
    int seed = (int)(g_time * 1000) + g_shots * 131;
    for (int i = 0; i < 50 && (int)g_particles.size() < MAX_PARTICLES; i++)
    {
        float a = prand(seed) * 6.2831853f;
        float up = 0.35f + prand(seed) * 0.9f;
        float sp = 1.6f + prand(seed) * 2.4f;
        Particle p;
        p.pos = g_ballPos + glm::vec3(0.0f, 0.05f, 0.0f);
        p.vel = glm::vec3(cosf(a), up, sinf(a)) * sp;
        p.color = glm::vec3(0.94f, 0.95f, 0.97f);   // 踢球碎屑保持白色
        p.life = p.life0 = 0.55f + prand(seed) * 0.45f;
        g_particles.push_back(p);
    }
}

// ===============================================================
//  进球庆祝粒子：从球的位置喷出一圈彩色纸屑（红橙黄绿蓝紫轮转），
//  向上抛洒后慢慢飘落，1.4 秒内渐隐
// ===============================================================
static void spawnGoalParticles()
{
    int seed = (int)(g_time * 1000) + g_scoreN * 17 + g_scoreS * 31;
    for (int i = 0; i < 140 && (int)g_particles.size() < MAX_PARTICLES; i++)
    {
        float a = prand(seed) * 6.2831853f;       // 水平方向随机
        float r = prand(seed);
        float up = 2.0f + prand(seed) * 4.0f;     // 明显向上喷，像庆祝礼花
        float sp = 1.2f + prand(seed) * 2.8f;
        Particle p;
        p.pos = g_ballPos + glm::vec3(cosf(a) * r * 0.4f, 0.2f, sinf(a) * r * 0.4f);
        p.vel = glm::vec3(cosf(a) * sp, up, sinf(a) * sp);
        // 彩色纸屑：六种庆祝色循环 + 少量随机明暗变化
        static const glm::vec3 confetti[6] = {
            glm::vec3(0.95f, 0.25f, 0.25f),    // 红
            glm::vec3(1.00f, 0.60f, 0.15f),    // 橙
            glm::vec3(1.00f, 0.85f, 0.20f),    // 黄
            glm::vec3(0.30f, 0.85f, 0.35f),    // 绿
            glm::vec3(0.25f, 0.55f, 0.95f),    // 蓝
            glm::vec3(0.80f, 0.40f, 0.90f)     // 紫
        };
        p.color = confetti[i % 6] * (0.85f + prand(seed) * 0.15f);
        p.life = p.life0 = 0.9f + prand(seed) * 0.5f;
        g_particles.push_back(p);
    }
}

static void updateParticles(float dt)
{
    for (size_t i = 0; i < g_particles.size(); i++)
    {
        Particle& p = g_particles[i];
        p.vel.y -= 5.5f * dt;                    // 碎屑也受一点重力
        p.vel.x *= (1.0f - 1.2f * dt);           // 空气阻力，让纸屑飘得慢一点
        p.vel.z *= (1.0f - 1.2f * dt);
        p.pos += p.vel * dt;
        p.life -= dt;
    }
    // 删掉寿命耗尽的
    size_t w = 0;
    for (size_t i = 0; i < g_particles.size(); i++)
        if (g_particles[i].life > 0.0f) g_particles[w++] = g_particles[i];
    g_particles.resize(w);
}

// ===============================================================
//  扑救粒子：守门员碰到球时的一小圈白色火花，提示“这球被扑了”
// ===============================================================
static void spawnSaveParticles()
{
    int seed = (int)(g_time * 1000) + 77;
    for (int i = 0; i < 30 && (int)g_particles.size() < MAX_PARTICLES; i++)
    {
        float a = prand(seed) * 6.2831853f;
        float sp = 1.0f + prand(seed) * 1.8f;
        Particle p;
        p.pos = g_ballPos;
        p.vel = glm::vec3(cosf(a) * sp, 1.2f + prand(seed) * 1.5f, sinf(a) * sp);
        p.color = glm::vec3(1.0f, 0.85f, 0.25f);   // 门将同款黄色火花
        p.life = p.life0 = 0.4f + prand(seed) * 0.3f;
        g_particles.push_back(p);
    }
}

// ===============================================================
//  守门员 AI：镇守北门
//  检测到射门（球高速朝北门飞）后先有 0.22 秒反应延时，
//  然后预测球的过门点并“承诺”扑向那里（预测天生带 ±0.8 米误差）。
//  所以射向门柱附近的死角比较稳，射向中路是赌博，
//  带球到近前再射门守门员来不及反应——这就是可玩性所在
// ===============================================================
static bool g_keeperCommitted = false;   // 已经锁定扑救目标
static float g_keeperTargetX = 0.0f;     // 承诺的扑救落点
static float g_keeperReact = 0.0f;       // 反应延时计时
static float g_noThreatTime = 0.0f;      // 连续没有威胁的时间
static bool g_keeperEnabled = true;      // --shot 的进球演示镜头里会临时关闭

static void updateKeeper(float dt)
{
    HumanoidRig& k = g_keeperRig;

    // 判断威胁：球正高速朝北门飞（排除已进球正在庆祝的状态）
    bool threat = g_keeperEnabled &&
                  g_ballVel.z < -5.0f &&
                  g_ballPos.z < -GOAL_Z + 15.0f &&
                  !g_scored;

    if (threat && !g_keeperCommitted)
    {
        g_keeperReact += dt;
        if (g_keeperReact > 0.22f)                     // 反应延时过后才出手
        {
            // 预测球的过门点：当前位置 + 横向速度 × 到门线的飞行时间
            float tHit = (g_ballVel.z < -0.5f)
                       ? (g_keeperPos.z - g_ballPos.z) / (-g_ballVel.z) : 0.5f;
            float predX = g_ballPos.x + g_ballVel.x * tHit * 0.9f;
            // 预测误差：守门员不是神（±0.8 米），死角才有得打
            int seed = (int)(g_time * 977.0f) + g_shots * 37 + 5;
            float err = (prand(seed) - 0.5f) * 1.6f;
            g_keeperTargetX = glm::clamp(predX + err,
                                         -(GOAL_W / 2 - 0.6f), GOAL_W / 2 - 0.6f);
            g_keeperCommitted = true;
        }
    }
    if (!threat)
    {
        g_noThreatTime += dt;
        if (g_noThreatTime > 0.8f)                     // 威胁解除，回到巡逻状态
        {
            g_keeperCommitted = false;
            g_keeperReact = 0.0f;
        }
    }
    else
    {
        g_noThreatTime = 0.0f;
    }

    float targetX;
    float maxSpd;
    if (g_keeperCommitted)
    {
        targetX = g_keeperTargetX;
        maxSpd = 5.5f;                                 // 扑救冲刺速度
    }
    else
    {
        // 待机巡逻：门前左右缓动
        targetX = sinf((float)g_time * 0.7f) * (GOAL_W * 0.26f);
        maxSpd = 2.0f;
    }

    float step = glm::clamp(targetX - g_keeperPos.x, -maxSpd * dt, maxSpd * dt);
    g_keeperPos.x += step;
    g_keeperVelX = (dt > 1e-4f) ? step / dt : 0.0f;

    // ---- 动画 ----
    // 扑救跳跃：起跳后受重力落回地面（之前的侧身扑救把躯干绕自身中心转，
    // 上半身和骨盆脱开了，看着像散架；改成整体跳跃就没有轴心问题）
    if (g_keeperY > 0.0f || g_keeperYVel > 0.0f)
    {
        g_keeperYVel -= 11.0f * dt;
        g_keeperY += g_keeperYVel * dt;
        if (g_keeperY <= 0.0f) { g_keeperY = 0.0f; g_keeperYVel = 0.0f; }
    }

    if (g_saveTimer > 0.0f)
    {
        g_saveTimer -= dt;
        // 扑救跳跃：整个人跃起，双腿收起、双臂朝球的方向上举伸展
        float air = glm::clamp(g_keeperY / 0.45f, 0.0f, 1.0f);   // 离地程度 0→1
        poseJoint(k.thighL, -0.85f * air);
        poseJoint(k.thighR, -0.55f * air);
        poseJoint(k.shinL, 1.15f * air);
        poseJoint(k.shinR, 0.90f * air);
        poseJoint(k.armL, -1.55f * air);                 // 双臂向前上方伸展
        poseJoint(k.armR, -1.55f * air);
        poseJoint(k.elbowL, -0.2f);
        poseJoint(k.elbowR, -0.2f);
        k.torso->local = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.36f, 0));
    }
    else if (fabsf(g_keeperVelX) > 0.15f)
    {
        // 横移小碎步：轻微的摆腿摆臂
        float sf = glm::min(fabsf(g_keeperVelX) / 6.5f, 1.0f);
        float p = (float)g_time * 9.0f;
        float amp = 0.25f + 0.30f * sf;
        poseJoint(k.thighL, sinf(p) * amp);
        poseJoint(k.thighR, -sinf(p) * amp);
        poseJoint(k.shinL, 0.35f * glm::max(-cosf(p), 0.0f));
        poseJoint(k.shinR, 0.35f * glm::max(cosf(p), 0.0f));
        // 门将随时准备扑救的姿势：手肘弯起、双臂略张
        poseJoint(k.armL, -0.45f);
        poseJoint(k.armR, 0.45f);
        poseJoint(k.elbowL, -0.9f);
        poseJoint(k.elbowR, -0.9f);
        k.torso->local = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.36f, 0));
    }
    else
    {
        // 待机：半蹲准备姿势，双臂微张
        poseJoint(k.thighL, -0.18f);
        poseJoint(k.thighR, -0.18f);
        poseJoint(k.shinL, 0.35f);
        poseJoint(k.shinR, 0.35f);
        poseJoint(k.armL, -0.5f);
        poseJoint(k.armR, 0.5f);
        poseJoint(k.elbowL, -1.0f);
        poseJoint(k.elbowR, -1.0f);
        k.torso->local = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.36f, 0));
    }

    k.root->local = glm::translate(glm::mat4(1.0f), g_keeperPos + glm::vec3(0.0f, g_keeperY, 0.0f)) *
                    glm::rotate(glm::mat4(1.0f), 0.0f, glm::vec3(0, 1, 0));
}

// 球撞守门员：把球反弹回去（扑救），本轮射门定性为“没进”
static void collideBallWithKeeper()
{
    glm::vec2 d(g_ballPos.x - g_keeperPos.x, g_ballPos.z - g_keeperPos.z);
    float dist = glm::length(d);
    float minDist = KEEPER_R + BALL_R;

    // 守门员的“身高”：大概能碰到 1.9 米以下的球（起跳扑救按地面球近似）
    if (dist < minDist && dist > 1e-4f && g_ballPos.y < 1.9f)
    {
        glm::vec2 n = d / dist;
        g_ballPos.x = g_keeperPos.x + n.x * minDist;
        g_ballPos.z = g_keeperPos.z + n.y * minDist;

        glm::vec2 bv(g_ballVel.x, g_ballVel.z);
        float into = glm::dot(bv, n);
        if (into < 0.0f)                            // 球正朝守门员飞 → 扑救
        {
            bv -= n * into * 1.7f;                  // 反弹并保留一部分速度
            g_ballVel.x = bv.x;
            g_ballVel.z = bv.y;
            g_ballVel.y = glm::max(g_ballVel.y, 2.2f);   // 稍微托起来，像真实扑救
            g_saveTimer = 0.6f;
            g_keeperYVel = 3.4f;                    // 触发扑救跳跃（约跳 0.5m 高）
            g_saveDir = (n.x >= 0.0f) ? 1.0f : -1.0f;
            spawnSaveParticles();
            onShotMissed();                         // 被扑出 = 连击清零
        }
    }
}

// 人物不能穿过守门员
static void collidePlayerWithKeeper()
{
    glm::vec2 d(g_playerPos.x - g_keeperPos.x, g_playerPos.z - g_keeperPos.z);
    float dist = glm::length(d);
    float minDist = PLAYER_R + KEEPER_R;
    if (dist < minDist && dist > 1e-4f)
    {
        glm::vec2 n = d / dist;
        g_playerPos.x = g_keeperPos.x + n.x * minDist;
        g_playerPos.z = g_keeperPos.z + n.y * minDist;
    }
}

static void setDefaultFreeCamera()
{
    g_yaw = 0.0f;
    g_pitch = 36.0f;
    g_dist = 95.0f;
    g_target = glm::vec3(0.0f, 0.5f, -2.0f);
}

// ===============================================================
//  M3 渲染管线：光源深度 FBO + 场景 G-buffer + 后处理
// ===============================================================
static const int   SHADOW_RES = 2048;       // 阴影贴图分辨率
static GLuint g_shadowFBO = 0;
static GLuint g_shadowDepthTex = 0;
static GLuint g_sceneFBO = 0;               // 离屏 G-buffer：颜色 + 法线 + 深度
static GLuint g_sceneColorTex = 0;
static GLuint g_sceneNormalTex = 0;
static GLuint g_sceneDepthTex = 0;
static int   g_sceneW = 0, g_sceneH = 0;
static GLuint g_postProgram = 0;            // 后处理程序
static GLuint g_postVAO = 0, g_postVBO = 0;
static ShaderLocs g_shadowLoc;              // 深度 pass 的程序槽位（复用结构）
static struct PostLocs {
    GLint colorTex = -1, normalTex = -1, depthTex = -1;
    GLint texel = -1, camNear = -1, camFar = -1;
} g_postLoc;
static glm::mat4 g_lightSpaceMat(1.0f);     // 光源 view * projection（每帧更新）

// 建/重建场景 G-buffer（窗口尺寸变化时调用；正常只建一次）
static void ensureSceneFBO(int w, int h)
{
    if (g_sceneFBO && w == g_sceneW && h == g_sceneH) return;
    if (g_sceneColorTex) glDeleteTextures(1, &g_sceneColorTex);
    if (g_sceneNormalTex) glDeleteTextures(1, &g_sceneNormalTex);
    if (g_sceneDepthTex) glDeleteTextures(1, &g_sceneDepthTex);
    if (g_sceneFBO) glDeleteFramebuffers(1, &g_sceneFBO);
    g_sceneW = w; g_sceneH = h;

    auto makeTex = [&](GLuint* tex, GLenum internal, GLenum format, GLenum type) {
        glGenTextures(1, tex);
        glBindTexture(GL_TEXTURE_2D, *tex);
        glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    makeTex(&g_sceneColorTex,  GL_RGBA8,  GL_RGBA, GL_UNSIGNED_BYTE);
    makeTex(&g_sceneNormalTex, GL_RGBA8,  GL_RGBA, GL_UNSIGNED_BYTE);
    makeTex(&g_sceneDepthTex,  GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT);

    glGenFramebuffers(1, &g_sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, g_sceneFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_sceneColorTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, g_sceneNormalTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,  GL_TEXTURE_2D, g_sceneDepthTex, 0);
    GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, bufs);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        printf("scene FBO incomplete!\n");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ===============================================================
//  初始化
// ===============================================================
static void init()
{
    // ---- 着色器 ----
    GLuint program = InitShader("shaders/vshader.glsl", "shaders/fshader.glsl");
    glUseProgram(program);

    g_loc.program = program;
    g_loc.model = glGetUniformLocation(program, "model");
    g_loc.view = glGetUniformLocation(program, "view");
    g_loc.projection = glGetUniformLocation(program, "projection");
    g_loc.isShadow = glGetUniformLocation(program, "isShadow");
    g_loc.useTexture = glGetUniformLocation(program, "useTexture");
    g_loc.eye = glGetUniformLocation(program, "eye_position");
    g_loc.lightAmbient = glGetUniformLocation(program, "light.ambient");
    g_loc.lightDiffuse = glGetUniformLocation(program, "light.diffuse");
    g_loc.lightSpecular = glGetUniformLocation(program, "light.specular");
    g_loc.lightPosition = glGetUniformLocation(program, "light.position");
    g_loc.lightConstant = glGetUniformLocation(program, "light.constant");
    g_loc.lightLinear = glGetUniformLocation(program, "light.linear");
    g_loc.lightQuadratic = glGetUniformLocation(program, "light.quadratic");
    g_loc.materialSpecular = glGetUniformLocation(program, "material.specular");
    g_loc.materialShininess = glGetUniformLocation(program, "material.shininess");
    g_loc.objectColor = glGetUniformLocation(program, "objectColor");
    g_loc.texture = glGetUniformLocation(program, "texture");
    g_loc.pointSize = glGetUniformLocation(program, "pointSize");
    g_loc.fogColor = glGetUniformLocation(program, "fogColor");
    g_loc.paperStyle = glGetUniformLocation(program, "paperStyle");
    g_loc.unlit = glGetUniformLocation(program, "unlit");
    g_loc.shadowStrength = glGetUniformLocation(program, "shadowStrength");
    g_loc.outline = glGetUniformLocation(program, "uOutline");
    g_loc.torn = glGetUniformLocation(program, "uTorn");
    g_loc.tornScale = glGetUniformLocation(program, "uTornScale");
    g_loc.confetti = glGetUniformLocation(program, "uConfetti");
    g_loc.noiseScale = glGetUniformLocation(program, "uNoise");
    g_loc.whiten = glGetUniformLocation(program, "uWhiten");
    g_loc.shadowMap = glGetUniformLocation(program, "shadowMap");
    g_loc.lightSpaceMat = glGetUniformLocation(program, "lightSpaceMat");
    g_loc.enableShadowMap = glGetUniformLocation(program, "enableShadowMap");
    glUniform1i(g_loc.shadowMap, 1);          // 阴影贴图固定在纹理单元 1（模型贴图占单元 0）
    glUniform1i(g_loc.enableShadowMap, 1);    // 场景渲进离屏 G-buffer 时启用阴影贴图
    glUniform1i(g_loc.paperStyle, 1);     // 默认进入纸雕风格（写实风格留作对比档）
    glUniform1f(g_loc.pointSize, 1.0f);   // 普通绘制点大小无意义，设为 1

    // ---- 光源（初始档位：明亮 / 上午斜射 / 自然白光）----
    glUniform1f(g_loc.lightConstant, 1.0f);
    glUniform1f(g_loc.lightLinear, 0.0004f);   // 衰减很弱，否则远处地面会黑成一片
    glUniform1f(g_loc.lightQuadratic, 0.0f);
    refreshLightMix();
    applyLightPreset();

    // ---- 几何体、纹理与场景 ----
    initSceneAssets();
    buildScene();

    // ---- 渲染状态 ----
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // ---- 粒子缓冲：每粒子 6 顶点 × 8 float（位置3 + 颜色3 + 透明度1 + 占位1）----
    glGenVertexArrays(1, &g_particleVAO);
    glGenBuffers(1, &g_particleVBO);
    glBindVertexArray(g_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, g_particleVBO);
    glBufferData(GL_ARRAY_BUFFER, MAX_PARTICLES * 6 * 8 * sizeof(float), NULL, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glBindVertexArray(0);

    // ---- M3：阴影深度程序（顶点复用 vshader，view/projection 放光源矩阵）----
    {
        GLuint sp = InitShader("shaders/vshader.glsl", "shaders/shadow_depth.frag");
        g_shadowLoc.program = sp;
        g_shadowLoc.model = glGetUniformLocation(sp, "model");
        g_shadowLoc.view = glGetUniformLocation(sp, "view");
        g_shadowLoc.projection = glGetUniformLocation(sp, "projection");
        g_shadowLoc.useTexture = glGetUniformLocation(sp, "useTexture");
        g_shadowLoc.texture = glGetUniformLocation(sp, "texture");

        // 光源深度 FBO（2048²，只挂深度附件；采样出界返回 1 = 照亮）
        glGenTextures(1, &g_shadowDepthTex);
        glBindTexture(GL_TEXTURE_2D, g_shadowDepthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_RES, SHADOW_RES, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        GLfloat border[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
        glGenFramebuffers(1, &g_shadowFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, g_shadowFBO);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g_shadowDepthTex, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            printf("shadow FBO incomplete!\n");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    // ---- M3：后处理程序 + 全屏三角形 ----
    {
        g_postProgram = InitShader("shaders/post.vert", "shaders/post.frag");
        g_postLoc.colorTex  = glGetUniformLocation(g_postProgram, "colorTex");
        g_postLoc.normalTex = glGetUniformLocation(g_postProgram, "normalTex");
        g_postLoc.depthTex  = glGetUniformLocation(g_postProgram, "depthTex");
        g_postLoc.texel     = glGetUniformLocation(g_postProgram, "texel");
        g_postLoc.camNear   = glGetUniformLocation(g_postProgram, "camNear");
        g_postLoc.camFar    = glGetUniformLocation(g_postProgram, "camFar");
        glUseProgram(g_postProgram);
        glUniform1i(g_postLoc.colorTex, 0);
        glUniform1i(g_postLoc.normalTex, 1);
        glUniform1i(g_postLoc.depthTex, 2);
    glUniform1f(g_postLoc.camNear, 0.1f);    // 与 Camera.h 的 nearZ/farZ 一致
    glUniform1f(g_postLoc.camFar, 400.0f);

    static const float quad[6 * 2] = {            -1.0f, -1.0f,   1.0f, -1.0f,   1.0f, 1.0f,
            -1.0f, -1.0f,   1.0f,  1.0f,  -1.0f, 1.0f,
        };
        glGenVertexArrays(1, &g_postVAO);
        glGenBuffers(1, &g_postVBO);
        glBindVertexArray(g_postVAO);
        glBindBuffer(GL_ARRAY_BUFFER, g_postVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glBindVertexArray(0);
    }

    glUseProgram(0);

    setDefaultFreeCamera();

    printf("操作说明：\n");
    printf("  Tab      切换视角模式（自由环绕 / 第三人称）\n");
    printf("  自由环绕：鼠标左键拖动旋转，滚轮缩放，WASD 平移视点，0 复位机位\n");
    printf("  1/2/3 切换光照强度 / 方向 / 颜色（颜色档位会联动天空和雾的颜色）\n");
    printf("  第三人称：W/S 前后跑，A/D 左右移动，J/K 转身，空格射门（球不在脚边就跳跃），R 复位球，按住左 Ctrl 加速\n");
    printf("  P 暂停/继续（人物、球、倒计时全部冻结，可环绕视角观看）\n");
    printf("  Q 退出本轮挑战回到普通模式（挑战进行中或 GAME OVER 时有效）\n");
    printf("  G 开始 60 秒限时挑战；开始后右上角才计分（本轮进球数，从 0 起）\n");
    printf("  挑战结束后画面定格并弹出 GAME OVER 计分板，按 G 再来一轮\n");
    printf("  射门时球的位置会有粒子特效；平时不计分，随便踢\n");
}

// ===============================================================
//  每帧更新
// ===============================================================
static void updatePlayer(float dt)
{
    glm::vec3 fwd = forwardVec(g_playerYaw);
    // 屏幕右侧 = forward 叉乘 up：looking +z 时右方是 -x，所以取 (-fz, 0, fx)。
    // 之前写反成 (fz, 0, -fx)，导致 D 按下去往左跑，不符合直觉
    glm::vec3 right = glm::vec3(-fwd.z, 0.0f, fwd.x);

    glm::vec3 move(0.0f);
    if (g_keys[GLFW_KEY_W]) move += fwd;
    if (g_keys[GLFW_KEY_S]) move -= fwd;
    if (g_keys[GLFW_KEY_D]) move += right;
    if (g_keys[GLFW_KEY_A]) move -= right;

    if (g_keys[GLFW_KEY_J]) g_playerYaw += 90.0f * dt;
    if (g_keys[GLFW_KEY_K]) g_playerYaw -= 90.0f * dt;

    // 加速键用左 Ctrl：Shift 会被 Windows 输入法截走当“中英文切换”，
    // 按完加速键输入法状态就变了，后续按键容易失效，所以换到 Ctrl
    float runSpeed = g_keys[GLFW_KEY_LEFT_CONTROL] ? 8.0f : 4.5f;

    if (glm::length(move) > 0.001f)
    {
        move = glm::normalize(move);
        g_playerMove = move * runSpeed;
        g_playerPos += g_playerMove * dt;
        g_playerSpeed = runSpeed;
    }
    else
    {
        g_playerMove = glm::vec3(0.0f);
        g_playerSpeed = 0.0f;
    }

    // 活动范围：整个椭圆操场（草坪 + 跑道），按超椭圆边界约束。
    // 超出边界时把位置沿径向拉回边界上（保持 1 单位 = 1 米的走动比例）
    float bx = fabsf(g_playerPos.x) / PLAYER_BOUND_A;
    float bz = fabsf(g_playerPos.z) / PLAYER_BOUND_B;
    float ovalVal = bx * bx * bx + bz * bz * bz;
    if (ovalVal > 1.0f)
    {
        float s = 1.0f / powf(ovalVal, 1.0f / 3.0f);
        g_playerPos.x *= s;
        g_playerPos.z *= s;
    }

    // 人和门柱、球网、角旗、灯柱、广告牌、守门员之间都要做碰撞检测
    collidePlayerWithGoals();
    collidePlayerWithObstacles();
    collidePlayerWithRects();
    collidePlayerWithKeeper();
    collidePlayerWithBall();

    // 整体变换：平移（含跳跃高度）+ 绕 y 轴旋转（朝向）
    g_player->local = glm::translate(glm::mat4(1.0f), g_playerPos + glm::vec3(0.0f, g_playerY, 0.0f)) *
                      glm::rotate(glm::mat4(1.0f), glm::radians(g_playerYaw), glm::vec3(0, 1, 0));
}

static void updateAnimation(float dt)
{
    // 关节角度符号约定（实测标定）：大腿/上臂 +角度=向后摆；
    // 小腿 +角度=膝盖弯曲（脚跟向后折）；前臂 -角度=手向前弯（肘部弯曲）；
    // 躯干 +角度=前倾。
    if (g_kickTimer > 0.0f)
    {
        // 踢球：大腿先向后摆（蓄力）再向前扫出（击球），小腿同步先收后弹直
        g_kickTimer -= dt;
        float p = 1.0f - glm::max(g_kickTimer, 0.0f) / 0.35f;     // 0 → 1
        float cyc = sinf(p * 2.0f * (float)M_PI);                 // 一个完整摆动周期
        poseJoint(g_thighR, 0.45f * cyc);                         // 后摆蓄力 → 前摆击球
        poseJoint(g_shinR, 0.85f * cyc);                          // 收腿 → 弹直抽射
        poseJoint(g_thighL, 0.12f);                               // 支撑腿微弯
        poseJoint(g_shinL, 0.25f);
        poseJoint(g_armL, -0.55f * cyc);                          // 左臂与右腿反相甩开
        poseJoint(g_armR, 0.45f * cyc);
        poseJoint(g_elbowL, -0.4f);
        poseJoint(g_elbowR, -0.4f);
    }
    else if (g_playerY > 0.02f)
    {
        // 空中收腿姿势：大腿前抬、膝盖弯起、手臂张开保持平衡
        poseJoint(g_thighL, -0.55f); poseJoint(g_shinL, 0.9f);
        poseJoint(g_thighR, -0.35f); poseJoint(g_shinR, 0.7f);
        poseJoint(g_armL, -0.4f);  poseJoint(g_armR, 0.4f);
        poseJoint(g_elbowL, -0.5f); poseJoint(g_elbowR, -0.5f);
    }
    else if (g_playerSpeed > 0.1f)
    {
        // 走/跑循环：步频、步幅、膝盖弯曲、摆臂、躯干前倾都随速度连续变化，
        // 按住 Ctrl 全速奔跑时就是明显的大步幅跑步姿态
        float sf = glm::min(g_playerSpeed / 8.0f, 1.0f);          // 0=走路 1=全速跑
        float freq = 6.5f + 5.0f * sf;                            // 步频 6.5 → 11.5 rad/s
        float p = (float)g_time * freq;
        float thighAmp = 0.40f + 0.42f * sf;                      // 步幅 0.40 → 0.82 rad
        float kneeAmp  = 0.55f + 0.65f * sf;                      // 跑步时脚跟几乎踢到臀部
        float armAmp   = 0.45f + 0.45f * sf;

        float sL = sinf(p), sR = sinf(p + 3.14159265f);
        poseJoint(g_thighL, sL * thighAmp);
        poseJoint(g_thighR, sR * thighAmp);
        // 膝盖：弯曲峰值滞后大腿约 1/4 周期——腿前摆过程中收腿、
        // 落地前伸直蹬地，这才是真实的人类步态
        poseJoint(g_shinL, kneeAmp * glm::max(-cosf(p), 0.0f));
        poseJoint(g_shinR, kneeAmp * glm::max(cosf(p), 0.0f));
        // 手臂与同侧腿反相（腿向后摆时臂向前甩）；肘部弯起，跑得越快弯得越多。
        // 之前写成 -sR/-sL，等于手臂和同侧腿同相，看起来就是顺拐
        poseJoint(g_armL, -sL * armAmp);
        poseJoint(g_armR, -sR * armAmp);
        poseJoint(g_elbowL, -(0.35f + 0.85f * sf));
        poseJoint(g_elbowR, -(0.35f + 0.85f * sf));
        // 躯干前倾（最多 14°）：跑步时重心前压
        float lean = 14.0f * sf;
        g_torso->local = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.36f, 0)) *
                         glm::rotate(glm::mat4(1.0f), glm::radians(lean), glm::vec3(1, 0, 0));
        // 身体上下起伏（每步两次，跑步更明显），加在整体位置上
        float bob = 0.05f * sf * fabsf(sinf(p));
        g_player->local = glm::translate(glm::mat4(1.0f), g_playerPos + glm::vec3(0.0f, g_playerY + bob, 0.0f)) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(g_playerYaw), glm::vec3(0, 1, 0));
    }
    else
    {
        poseJoint(g_thighL, 0.0f);
        poseJoint(g_thighR, 0.0f);
        poseJoint(g_shinL, 0.0f);
        poseJoint(g_shinR, 0.0f);
        poseJoint(g_armL, 0.0f);
        poseJoint(g_armR, 0.0f);
        poseJoint(g_elbowL, 0.0f);
        poseJoint(g_elbowR, 0.0f);
        g_torso->local = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.36f, 0));
        // 自由视角下也要刷新根节点位置（落地过程才看得见）
        g_player->local = glm::translate(glm::mat4(1.0f), g_playerPos + glm::vec3(0.0f, g_playerY, 0.0f)) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(g_playerYaw), glm::vec3(0, 1, 0));
    }
}

// 球 vs 门柱/横梁/球网：门柱和横梁反弹，球网把球兜住不让它穿过去
static void collideBallWithGoals()
{
    for (int s = 0; s < 2; s++)
    {
        float sg = (s == 0) ? -1.0f : 1.0f;    // 北门 sg=-1，南门 sg=+1
        float gz = sg * GOAL_Z;
        bool insideMouth = fabsf(g_ballPos.x) < GOAL_W / 2 + 0.2f &&
                           g_ballPos.y < GOAL_H + 0.3f;

        // ---- 门柱：竖直圆柱，在水平面内做圆-圆碰撞 ----
        for (int p = 0; p < 2; p++)
        {
            float px = (p == 0) ? -GOAL_W / 2 : GOAL_W / 2;
            if (g_ballPos.y > GOAL_H + BALL_R) continue;   // 飞得比横梁高就不碰柱子

            glm::vec2 d(g_ballPos.x - px, g_ballPos.z - gz);
            float dist = glm::length(d);
            float minDist = BALL_R + POST_R;
            if (dist < minDist && dist > 1e-4f)
            {
                glm::vec2 n = d / dist;
                g_ballPos.x = px + n.x * minDist;
                g_ballPos.z = gz + n.y * minDist;

                glm::vec2 bv(g_ballVel.x, g_ballVel.z);
                float into = glm::dot(bv, n);
                if (into < 0.0f)
                {
                    bv -= n * into * 1.65f;                // 恢复系数 0.65
                    g_ballVel.x = bv.x;
                    g_ballVel.z = bv.y;
                }
            }
        }

        // ---- 横梁：沿 x 轴的圆柱，在 yOz 平面内做圆-圆碰撞 ----
        if (insideMouth || fabsf(g_ballPos.z - gz) < 0.5f)
        {
            glm::vec2 d(g_ballPos.y - GOAL_H, g_ballPos.z - gz);
            float dist = glm::length(d);
            float minDist = BALL_R + POST_R;
            if (dist < minDist && dist > 1e-4f && fabsf(g_ballPos.x) < GOAL_W / 2 + POST_R)
            {
                glm::vec2 n = d / dist;
                g_ballPos.y = GOAL_H + n.x * minDist;
                g_ballPos.z = gz + n.y * minDist;

                glm::vec2 bv(g_ballVel.y, g_ballVel.z);
                float into = glm::dot(bv, n);
                if (into < 0.0f)
                {
                    bv -= n * into * 1.65f;
                    g_ballVel.y = bv.x;
                    g_ballVel.z = bv.y;
                }
            }
        }

        // ---- 球网：只在门线后方的网兜里起作用，把球兜住并快速消耗它的动能 ----
        // g_inNetBox 只在 updateBall 检测到“球从正面越过球门线”时置位——
        // 从侧面绕进球网区域的球不会有这个状态，会被下面的侧网外反弹挡回去，
        // 也就不会出现“侧网射门也算进球”的问题
        if (g_inNetBox[s] && g_ballPos.z * sg < GOAL_Z - 0.4f)
            g_inNetBox[s] = false;                       // 球弹回了场内

        float depth = fabsf(g_ballPos.z) - GOAL_Z;       // 0 ~ GOAL_NET_D
        float roofY = GOAL_BACK_H +
                      (GOAL_H - GOAL_BACK_H) * (1.0f - glm::clamp(depth / GOAL_NET_D, 0.0f, 1.0f));

        if (g_inNetBox[s])
        {
            bool inNet = fabsf(g_ballPos.x) < GOAL_W / 2 &&
                         g_ballPos.y < GOAL_H &&
                         g_ballPos.z * sg > GOAL_Z + 0.05f &&
                         g_ballPos.z * sg < GOAL_Z + GOAL_NET_D + 0.5f;
            if (inNet)
            {
                // 后网
                float backZ = sg * (GOAL_Z + GOAL_NET_D - 0.12f);
                if (g_ballPos.z * sg > GOAL_Z + GOAL_NET_D - 0.12f)
                {
                    g_ballPos.z = backZ;
                    if (g_ballVel.z * sg > 0.0f) g_ballVel.z = -g_ballVel.z * 0.25f;
                }
                // 侧网
                float sideX = GOAL_W / 2 - BALL_R;
                if (fabsf(g_ballPos.x) > sideX)
                {
                    g_ballPos.x = (g_ballPos.x > 0.0f) ? sideX : -sideX;
                    if (g_ballVel.x * g_ballPos.x > 0.0f) g_ballVel.x = -g_ballVel.x * 0.25f;
                }
                // 斜顶网：高度随纵深线性下降（横梁 → 后沿横杆），
                // 球顶着斜面就会被压回来，不会从网后上方漏出去
                if (g_ballPos.y > roofY - 0.12f)
                {
                    g_ballPos.y = roofY - 0.12f;
                    if (g_ballVel.y > 0.0f) g_ballVel.y = -g_ballVel.y * 0.25f;
                }
                // 网兜的阻尼：球进网后很快就停下来
                g_ballVel.x *= (1.0f - 3.0f * 0.016f);
                g_ballVel.z *= (1.0f - 3.0f * 0.016f);
            }
        }
        else if (g_ballPos.z * sg > GOAL_Z + 0.05f &&
                 g_ballPos.z * sg < GOAL_Z + GOAL_NET_D + BALL_R)
        {
            // ---- 从外面撞上网兜：侧网是一块竖直平面，从侧面把球挡回去 ----
            if (g_ballPos.y < roofY + BALL_R &&
                fabsf(g_ballPos.x) > GOAL_W / 2 - BALL_R &&
                fabsf(g_ballPos.x) < GOAL_W / 2 + BALL_R)
            {
                float sideX = (g_ballPos.x > 0.0f) ? GOAL_W / 2 + BALL_R : -(GOAL_W / 2 + BALL_R);
                g_ballPos.x = sideX;
                if (g_ballVel.x * g_ballPos.x < 0.0f) g_ballVel.x = -g_ballVel.x * 0.55f;
            }
            // 从球门正后方撞上后网（球在网后滚过来也会被挡住）
            if (g_ballPos.z * sg > GOAL_Z + GOAL_NET_D - BALL_R &&
                g_ballPos.z * sg < GOAL_Z + GOAL_NET_D + BALL_R &&
                fabsf(g_ballPos.x) < GOAL_W / 2 + 0.3f &&
                g_ballPos.y < GOAL_BACK_H + BALL_R &&
                g_ballVel.z * sg > 0.0f)
            {
                g_ballPos.z = sg * (GOAL_Z + GOAL_NET_D + BALL_R);
                g_ballVel.z = -g_ballVel.z * 0.55f;
            }
        }
    }
}

static void updateBall(float dt)
{
    // 简化物理：重力 + 空气阻力 + 落地弹跳 + 地面摩擦
    g_ballVel.y -= 9.8f * dt;
    g_ballVel *= (1.0f - 0.12f * dt);                       // 空气阻力
    g_ballPrev = g_ballPos;                                 // 进球判定要用“上一帧”位置
    g_ballPos += g_ballVel * dt;

    if (g_ballPos.y <= BALL_R)
    {
        g_ballPos.y = BALL_R;
        if (g_ballVel.y < 0.0f)
        {
            g_ballVel.y = -g_ballVel.y * 0.55f;
            if (g_ballVel.y < 0.6f) g_ballVel.y = 0.0f;     // 弹不动了就贴地滚动
        }
        g_ballVel.x *= (1.0f - 1.4f * dt);                   // 草地摩擦
        g_ballVel.z *= (1.0f - 1.4f * dt);
    }

    // 与两座球门的门柱/横梁/球网做碰撞（先碰撞，再判定进球）
    collideBallWithGoals();
    collideBallWithKeeper();
    collideBallWithRects();      // 广告牌挡板：球撞上去会反弹

    // 滚动的视觉效果：按前进距离旋转球体
    float speed = glm::length(glm::vec2(g_ballVel.x, g_ballVel.z));
    g_ballSpin += speed * dt / BALL_R;
    if (g_ballSpin > 1e6f) g_ballSpin = 0.0f;

    g_ball->local = glm::translate(glm::mat4(1.0f), g_ballPos) *
                    glm::rotate(glm::mat4(1.0f), g_ballSpin, glm::vec3(1, 0, 0)) *
                    glm::scale(glm::mat4(1.0f), glm::vec3(BALL_R * 2.0f));

    // 进球判定：只认“从场内一侧正面越过球门线”的球——
    // 用上一帧位置判断是否真的穿过了门线平面，且穿线瞬间在门框范围内。
    // 之前只看“球现在在门后且 |x| 不超宽”，从侧面绕进网兜的球也会被误判成进球
    if (!g_scored)
    {
        // 北门：z 从 > -GOAL_Z 跨到 <= -GOAL_Z（朝北门飞）
        bool crossN = g_ballPrev.z > -GOAL_Z && g_ballPos.z <= -GOAL_Z;
        // 南门：z 从 < +GOAL_Z 跨到 >= +GOAL_Z（朝南门飞）
        bool crossS = g_ballPrev.z < GOAL_Z && g_ballPos.z >= GOAL_Z;

        if (crossN || crossS)
        {
            int s = crossN ? 0 : 1;
            float t = (crossN)
                ? (-GOAL_Z - g_ballPrev.z) / glm::max(g_ballPos.z - g_ballPrev.z, -1e-4f)
                : (GOAL_Z - g_ballPrev.z) / glm::max(g_ballPos.z - g_ballPrev.z, 1e-4f);
            t = glm::clamp(t, 0.0f, 1.0f);
            float cx = g_ballPrev.x + (g_ballPos.x - g_ballPrev.x) * t;   // 穿线瞬间的横坐标
            float cy = g_ballPrev.y + (g_ballPos.y - g_ballPrev.y) * t;   // 与高度

            if (fabsf(cx) < GOAL_W * 0.5f - BALL_R * 0.5f && cy < GOAL_H - 0.05f)
            {
                g_scored = true;
                g_inNetBox[crossN ? 0 : 1] = true;      // 球在网兜里（碰撞用）
                if (crossN) g_scoreN++; else g_scoreS++;
                g_scoredTime = g_time;
                g_combo++;                              // 连击 +1
                g_bestCombo = glm::max(g_bestCombo, g_combo);
                g_comboFlash = 1.6f;
                g_shotPending = false;                  // 这脚定性为“进了”
                if (g_challengeOn) g_challengeScore++;  // 限时挑战计分
                spawnGoalParticles();                   // 进球庆祝彩色纸屑
            }
        }
    }

    // “打飞”判定：射门后球落地滚停了还没进 → 连击清零
    float hSpeed = glm::length(glm::vec2(g_ballVel.x, g_ballVel.z));
    if (!g_scored && g_shotPending &&
        g_ballPos.y <= BALL_R + 0.02f && hSpeed < 0.5f)
    {
        g_ballStill += dt;
        if (g_ballStill > 1.0f)
        {
            onShotMissed();
            g_ballStill = 0.0f;
        }
    }
    else
    {
        g_ballStill = 0.0f;
    }

    // 进球 1.5 秒后把球放回原处；球出界也放回原处
    if (g_scored && g_time - g_scoredTime > 1.5)
        resetBall();

    if (fabsf(g_ballPos.x) > 34.0f || fabsf(g_ballPos.z) > 45.0f)
    {
        onShotMissed();            // 出界 = 这脚没进，连击清零
        resetBall();
    }
}

static void updateCamera(float dt)
{
    if (g_mode == MODE_FREE)
    {
        // 视点平移（相机局部坐标下；右方向 = forward 叉乘 up，与人物移动一致）
        glm::vec3 fwd = forwardVec(g_yaw);
        glm::vec3 right = glm::vec3(-fwd.z, 0.0f, fwd.x);
        glm::vec3 move(0.0f);
        if (g_keys[GLFW_KEY_W]) move += fwd;
        if (g_keys[GLFW_KEY_S]) move -= fwd;
        if (g_keys[GLFW_KEY_D]) move += right;
        if (g_keys[GLFW_KEY_A]) move -= right;
        if (glm::length(move) > 0.001f)
            g_target += glm::normalize(move) * 18.0f * dt;

        // 球坐标算相机位置
        float ry = glm::radians(g_yaw);
        float rp = glm::radians(g_pitch);
        glm::vec3 offset(g_dist * cosf(rp) * sinf(ry),
                         g_dist * sinf(rp),
                         g_dist * cosf(rp) * cosf(ry));

        glm::vec3 eye = g_target + offset;
        g_camera.eye = eye;                    // 自由模式不做平滑，手感更直接
        g_camera.at = g_target;
    }
    else
    {
        // 第三人称：相机吊在球员后上方（跟随跳跃高度），位置做平滑避免抖动
        glm::vec3 fwd = forwardVec(g_playerYaw);
        glm::vec3 base = g_playerPos + glm::vec3(0.0f, g_playerY, 0.0f);
        glm::vec3 wantEye = base - fwd * 6.0f + glm::vec3(0.0f, 3.2f, 0.0f);
        glm::vec3 wantAt = base + glm::vec3(0.0f, 1.4f, 0.0f);

        float k = 1.0f - expf(-12.0f * dt);
        g_camera.eye = glm::mix(g_camera.eye, wantEye, k);
        g_camera.at = glm::mix(g_camera.at, wantAt, k);
    }

    int fw = WIDTH, fh = HEIGHT;
    glfwGetFramebufferSize(g_window, &fw, &fh);
    g_camera.aspect = (fh > 0) ? (float)fw / (float)fh : (float)WIDTH / (float)HEIGHT;
}

static void updateTitle()
{
    static char last[256] = "";
    char buf[256];
    if (g_paused)
        snprintf(buf, sizeof(buf), "%s  |  已暂停，按 P 继续 / Q 退出本轮  |  %s (Tab)",
                 TITLE, g_mode == MODE_FREE ? "自由环绕" : "第三人称");
    else if (g_gameOver)
        snprintf(buf, sizeof(buf), "%s  |  挑战结束！按 G 再来一轮 / Q 退出  |  %s (Tab)",
                 TITLE, g_mode == MODE_FREE ? "自由环绕" : "第三人称");
    else if (g_challengeOn)
        snprintf(buf, sizeof(buf), "%s  |  挑战剩余 %ds  本轮 %d 分  连击 x%d  按 Q 退出  |  %s (Tab)",
                 TITLE, (int)ceilf(g_challengeLeft), g_challengeScore, g_combo,
                 g_mode == MODE_FREE ? "自由环绕" : "第三人称");
    else
        snprintf(buf, sizeof(buf), "%s  |  %s (Tab)",
                 TITLE, g_mode == MODE_FREE ? "自由环绕" : "第三人称");
    if (strcmp(buf, last) != 0)
    {
        glfwSetWindowTitle(g_window, buf);
        strcpy(last, buf);
    }
}

static void update(float dt)
{
    // ---- 暂停：必须最先判断（放在倒计时和 g_time 之前），
    //      否则挑战倒计时会趁暂停偷偷继续走 ----
    if (g_paused)
    {
        updateCamera(dt);
        updateTitle();
        return;
    }

    g_time += dt;

    // ---- 跳跃竖直物理：放在 update 顶层而不是第三人称移动里，
    //      否则跳跃中切到自由视角，人物会永远悬在半空 ----
    g_playerVelY -= 14.0f * dt;                 // 比真实重力稍大，手感更利落
    g_playerY += g_playerVelY * dt;
    if (g_playerY <= 0.0f)
    {
        g_playerY = 0.0f;
        g_playerVelY = 0.0f;
    }

    // ---- 限时挑战倒计时 ----
    if (g_challengeOn)
    {
        g_challengeLeft -= dt;
        if (g_challengeLeft <= 0.0f)
        {
            g_challengeLeft = 0.0f;
            g_challengeOn = false;
            g_gameOver = true;                  // 计时结束 → GAME OVER 定格帧
            if (g_challengeScore > g_challengeBest)
                g_challengeBest = g_challengeScore;
            onShotMissed();                     // 挑战结束，未定性的射门清掉
        }
    }
    if (g_comboFlash > 0.0f) g_comboFlash -= dt;

    // ---- GAME OVER 定格帧：比赛结束，人和球全部冻结在原地，
    //      只保留相机环绕（可以绕着定格的画面看），按 G 再来一轮 ----
    if (g_gameOver)
    {
        updateCamera(dt);
        updateTitle();
        return;
    }

    if (g_mode == MODE_FOLLOW)
        updatePlayer(dt);

    updateKeeper(dt);           // 守门员 AI 与动画
    updateAnimation(dt);
    updateBall(dt);
    updateParticles(dt);
    updateClouds(g_time);       // 云随风飘动，云影也跟着在操场上移动
    updateCamera(dt);
    updateTitle();
}

// ===============================================================
//  屏幕右上角的射门次数：7 段数码管风格，用小四边形拼出数字
//  （OpenGL 里画字很麻烦，数码管正好和球场记分牌的观感一致）
// ===============================================================
static const unsigned char SEG7[10] = {        // 位0=A(上) 1=B(右上) 2=C(右下)
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};                                             // 3=D(下) 4=E(左下) 5=F(左上) 6=G(中)

static void hudVert(std::vector<float>& buf, float x, float y,
                    const glm::vec3& color, float alpha)
{
    buf.push_back(x); buf.push_back(y); buf.push_back(0.0f);   // 位置
    buf.push_back(color.r); buf.push_back(color.g); buf.push_back(color.b);  // 颜色借法向槽位
    buf.push_back(alpha); buf.push_back(0);                    // uv.x=透明度
}

static void hudRect(std::vector<float>& buf, float x, float y, float w, float h,
                    const glm::vec3& color, float alpha)
{
    hudVert(buf, x, y, color, alpha);         hudVert(buf, x + w, y, color, alpha);
    hudVert(buf, x + w, y + h, color, alpha); hudVert(buf, x, y, color, alpha);
    hudVert(buf, x + w, y + h, color, alpha); hudVert(buf, x, y + h, color, alpha);
}

// 把一个非负整数按 7 段数码管画进缓冲：xRight 是最右那位数字的右边缘
static void hudDigits(std::vector<float>& buf, int value, float xRight, float y0,
                      float dw, float dh, const glm::vec3& color, float alpha)
{
    if (value < 0) value = 0;
    std::vector<int> digits;
    int n = value;
    do { digits.push_back(n % 10); n /= 10; } while (n > 0);

    const float t = dw * 0.27f, gap = dw * 0.38f;
    for (int i = 0; i < (int)digits.size(); i++)
    {
        float x0 = xRight - dw - (float)i * (dw + gap);
        unsigned char seg = SEG7[digits[i]];
        if (seg & 0x01) hudRect(buf, x0 + t * 0.5f, y0 + dh - t, dw - t, t, color, alpha);           // A 上
        if (seg & 0x02) hudRect(buf, x0 + dw - t, y0 + dh * 0.5f + 1.0f, t, dh * 0.5f - t * 0.5f - 1.0f, color, alpha);  // B 右上
        if (seg & 0x04) hudRect(buf, x0 + dw - t, y0 + 1.0f, t, dh * 0.5f - t * 0.5f - 1.0f, color, alpha);              // C 右下
        if (seg & 0x08) hudRect(buf, x0 + t * 0.5f, y0, dw - t, t, color, alpha);                    // D 下
        if (seg & 0x10) hudRect(buf, x0, y0 + 1.0f, t, dh * 0.5f - t * 0.5f - 1.0f, color, alpha);   // E 左下
        if (seg & 0x20) hudRect(buf, x0, y0 + dh * 0.5f + 1.0f, t, dh * 0.5f - t * 0.5f - 1.0f, color, alpha);           // F 左上
        if (seg & 0x40) hudRect(buf, x0 + t * 0.5f, y0 + dh * 0.5f - t * 0.5f, dw - t, t, color, alpha);                 // G 中
    }
}

// 一排数码管的左边缘（用于居中摆放）
static float hudLeftEdge(int value, float dw, float cx)
{
    int nd = (value <= 0) ? 1 : 0;
    for (int v = value; v > 0; v /= 10) nd++;
    float gap = dw * 0.38f;
    float width = nd * dw + (nd - 1) * gap;
    return cx - width / 2.0f + dw;    // 返回“右边缘”位置，供 hudDigits 使用
}

// 5x7 像素点阵字库，下标 = 字母 - 'A'（未用到的字母填 0），
// 每行 5 位、高位在左
static const unsigned char PIXFONT[26][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},  // A
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},  // B
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // C
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},  // D
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},  // E
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // F
    {0x0E,0x11,0x10,0x13,0x11,0x11,0x0F},  // G
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // H
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},  // I
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // J
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // K
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // L
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},  // M
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // N
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},  // O
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},  // P
    {0x0E,0x11,0x11,0x11,0x15,0x0D,0x03},  // Q
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},  // R
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},  // S
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},  // T
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},  // U
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},  // V
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // W
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},  // X
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},  // Y
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},  // Z
};

// 一段像素文字：xLeft 是整行左边缘，yTop 是文字顶部（GL 坐标 y 向上）
static void hudText(std::vector<float>& buf, const char* text, float xLeft, float yTop,
                    float cell, const glm::vec3& color, float alpha)
{
    float x = xLeft;
    for (const char* p = text; *p; p++)
    {
        if (*p == ' ') { x += 3.0f * cell; continue; }
        int ch = (*p >= 'a' && *p <= 'z') ? (*p - 'a') : (*p - 'A');
        if (ch < 0 || ch > 25) { x += 6.0f * cell; continue; }
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (PIXFONT[ch][r] & (0x10 >> c))
                    hudRect(buf, x + c * cell, yTop - (r + 1) * cell, cell, cell, color, alpha);
        x += 6.0f * cell;
    }
}

static float hudTextWidth(const char* text, float cell)
{
    float w = 0.0f;
    for (const char* p = text; *p; p++)
        w += (*p == ' ') ? 3.0f * cell : 6.0f * cell;
    return w - cell;   // 去掉最后一个字符的空隙
}

static void drawHUD()
{
    const float dw = 26.0f, dh = 40.0f;
    std::vector<float> buf;

    // 1) 普通模式不计分，屏幕上没有任何数字；
    //    限时挑战开始后右上角显示本轮进球数（从 0 开始）
    if (g_challengeOn)
        hudDigits(buf, g_challengeScore, (float)WIDTH - 30.0f, (float)HEIGHT - 90.0f, dw, dh,
                  glm::vec3(0.90f, 0.91f, 0.94f), 1.0f);

    // 2) 连击：只在挑战进行时显示，进球计数下方，橙色，刚加分时闪烁提亮
    if (g_challengeOn && g_combo >= 2)
    {
        float pulse = (g_comboFlash > 0.0f) ? (0.6f + 0.4f * fabsf(sinf(g_comboFlash * 9.0f))) : 0.8f;
        hudDigits(buf, g_combo, (float)WIDTH - 30.0f, (float)HEIGHT - 150.0f, dw * 0.85f, dh * 0.85f,
                  glm::vec3(1.0f, 0.62f, 0.10f), pulse);
    }

    // 3) 限时挑战：倒计时挂屏幕顶部中央，最后 10 秒变红
    if (g_challengeOn)
    {
        int secs = (int)ceilf(g_challengeLeft);
        glm::vec3 c = (secs <= 10) ? glm::vec3(0.95f, 0.25f, 0.20f) : glm::vec3(0.35f, 0.85f, 0.45f);
        float a = (secs <= 10 && secs % 2 == 0) ? 0.55f : 1.0f;   // 最后 10 秒一闪一闪
        hudDigits(buf, secs, hudLeftEdge(secs, dw * 0.9f, (float)WIDTH * 0.5f),
                  (float)HEIGHT - 64.0f, dw * 0.9f, dh * 0.9f, c, a);
    }

    // 4) GAME OVER 定格帧：加粗黑框 + 像素字 + 本轮成绩（直到按 G 才消失）
    if (g_gameOver)
    {
        float cx = WIDTH * 0.5f, cy = HEIGHT * 0.52f;
        float bw = 540.0f, bh = 300.0f;
        float px0 = cx - bw / 2.0f, py0 = cy - bh / 2.0f;

        // 背板（深色）+ 加粗黑框（16px 厚）
        hudRect(buf, px0, py0, bw, bh, glm::vec3(0.06f, 0.07f, 0.11f), 0.80f);
        const float ft = 16.0f;
        glm::vec3 black(0.0f);
        hudRect(buf, px0, py0 + bh - ft, bw, ft, black, 1.0f);   // 上边
        hudRect(buf, px0, py0, bw, ft, black, 1.0f);             // 下边
        hudRect(buf, px0, py0, ft, bh, black, 1.0f);             // 左边
        hudRect(buf, px0 + bw - ft, py0, ft, bh, black, 1.0f);   // 右边

        // 像素字 GAME OVER（红色，居中）
        const char* msg = "GAME OVER";
        float mc = 10.0f;
        hudText(buf, msg, cx - hudTextWidth(msg, mc) / 2.0f, cy + bh / 2.0f - ft - 18.0f,
                mc, glm::vec3(0.95f, 0.25f, 0.20f), 1.0f);

        // 本轮进球数（金色大数码管，居中）
        hudDigits(buf, g_challengeScore, hudLeftEdge(g_challengeScore, dw * 1.5f, cx),
                  cy - 60.0f, dw * 1.5f, dh * 1.5f, glm::vec3(1.0f, 0.82f, 0.15f), 1.0f);

        // 最佳纪录（BEST + 小号灰白数字）
        const char* bl = "BEST";
        float bc = 6.0f;
        float bdw = dw * 0.7f, bdh = dh * 0.7f, bgap = bdw * 0.38f;
        int nd = (g_challengeBest <= 0) ? 1 : 0;
        for (int v = g_challengeBest; v > 0; v /= 10) nd++;
        float total = hudTextWidth(bl, bc) + 14.0f + nd * bdw + (nd - 1) * bgap;
        float bx = cx - total / 2.0f;
        hudText(buf, bl, bx, py0 + ft + 42.0f, bc, glm::vec3(0.80f, 0.82f, 0.88f), 0.95f);
        hudDigits(buf, g_challengeBest, bx + total, py0 + ft + 28.0f, bdw, bdh,
                  glm::vec3(0.80f, 0.82f, 0.88f), 0.95f);

        // 按键提示（灰白小字，居中在标题和成绩之间；
        // hudDigits 的 y0 是数字底部，大数字顶到 cy，提示要放在它上面）
        const char* hint2 = "G RETRY   Q EXIT";
        float hc2 = 5.0f;
        hudText(buf, hint2, cx - hudTextWidth(hint2, hc2) / 2.0f, cy + 32.0f,
                hc2, glm::vec3(0.65f, 0.68f, 0.76f), 0.9f);
    }

    // 5) 暂停面板：加粗黑框 + 像素字 PAUSED + 提示（按 P 继续）
    if (g_paused && !g_gameOver)
    {
        float cx = WIDTH * 0.5f, cy = HEIGHT * 0.52f;
        float bw = 560.0f, bh = 200.0f;
        float px0 = cx - bw / 2.0f, py0 = cy - bh / 2.0f;

        // 背板 + 加粗黑框（与 GAME OVER 同款，16px 厚）
        hudRect(buf, px0, py0, bw, bh, glm::vec3(0.06f, 0.07f, 0.11f), 0.80f);
        const float ft = 16.0f;
        glm::vec3 black(0.0f);
        hudRect(buf, px0, py0 + bh - ft, bw, ft, black, 1.0f);   // 上边
        hudRect(buf, px0, py0, bw, ft, black, 1.0f);             // 下边
        hudRect(buf, px0, py0, ft, bh, black, 1.0f);             // 左边
        hudRect(buf, px0 + bw - ft, py0, ft, bh, black, 1.0f);   // 右边

        // 像素字 PAUSED（白色，居中）
        const char* msg = "PAUSED";
        float mc = 12.0f;
        hudText(buf, msg, cx - hudTextWidth(msg, mc) / 2.0f, cy + 52.0f,
                mc, glm::vec3(0.92f, 0.93f, 0.97f), 1.0f);

        // 提示（灰白小字）：按 P 继续
        const char* hint = "PRESS P";
        float hc = 6.0f;
        hudText(buf, hint, cx - hudTextWidth(hint, hc) / 2.0f, py0 + ft + 52.0f,
                hc, glm::vec3(0.65f, 0.68f, 0.76f), 0.9f);
    }

    if (buf.empty()) return;

    glBindVertexArray(g_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, g_particleVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, buf.size() * sizeof(float), buf.data());

    glDisable(GL_DEPTH_TEST);
    glm::mat4 ortho = glm::ortho(0.0f, (float)WIDTH, 0.0f, (float)HEIGHT);
    glUniformMatrix4fv(g_loc.projection, 1, GL_FALSE, glm::value_ptr(ortho));
    glUniformMatrix4fv(g_loc.view, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniformMatrix4fv(g_loc.model, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniform1i(g_loc.isShadow, 2);
    glDrawArrays(GL_TRIANGLES, 0, (int)buf.size() / 8);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

static void drawParticles()
{
    if (g_particles.empty()) return;

    // 每个粒子画成一个面向相机的小方块（两个三角形，6 个顶点）。
    // 之所以不用 GL_POINTS：部分显卡驱动在核心 profile 下会把
    // gl_PointSize 钳制到 1 像素，粒子就小得看不见了；
    // 世界坐标大小的方块在任何驱动下都能正确显示，且近大远小更自然。
    glm::mat4 view = g_camera.getViewMatrix();
    glm::vec3 camRight(view[0][0], view[1][0], view[2][0]);   // 取视图矩阵的行
    glm::vec3 camUp  (view[0][1], view[1][1], view[2][1]);

    static float buf[MAX_PARTICLES * 6 * 8];
    int v = 0;
    const float s = 0.09f;                                   // 方块半边长（米）
    for (const Particle& p : g_particles)
    {
        glm::vec3 r = camRight * s, u = camUp * s;
        glm::vec3 pos = p.pos;
        float alpha = glm::clamp(p.life / p.life0, 0.0f, 1.0f);
        // 两个三角形拼成的方块，颜色和透明度塞进法向 / 纹理坐标槽位
        const glm::vec3 corners[4] = {
            pos - r - u, pos + r - u, pos + r + u, pos - r + u
        };
        const int idx[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++)
        {
            float* q = &buf[v * 8];
            const glm::vec3& c = corners[idx[i]];
            q[0] = c.x; q[1] = c.y; q[2] = c.z;
            q[3] = p.color.r; q[4] = p.color.g; q[5] = p.color.b;
            q[6] = alpha; q[7] = 0.0f;
            v++;
        }
    }

    glBindVertexArray(g_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, g_particleVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, v * 8 * sizeof(float), buf);

    glDepthMask(GL_FALSE);                                  // 半透明粒子不写深度
    glUniformMatrix4fv(g_loc.model, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniform1i(g_loc.isShadow, 2);
    glDrawArrays(GL_TRIANGLES, 0, v);
    glDepthMask(GL_TRUE);
    glBindVertexArray(0);
}

// ===============================================================
//  天空：一个覆盖全屏的大三角形，交给片元着色器的 isShadow==3 分支画竖向渐变
//  （地平线 = 雾色 fogColor，头顶 = 偏深的天空蓝）。不写深度，先画它再画场景
// ===============================================================
static void drawSky()
{
    // 复用粒子 VAO/VBO 的顶点布局：位置3 + 法向3 + 纹理坐标2
    // 纹理坐标的 x 槽位存顶点 NDC 的 y，片元里拿来做渐变
    static const float tri[3 * 8] = {
        -1.0f, -1.0f, 0.0f,   0.0f, 0.0f, 0.0f,   -1.0f, 0.0f,
         3.0f, -1.0f, 0.0f,   0.0f, 0.0f, 0.0f,   -1.0f, 0.0f,
        -1.0f,  3.0f, 0.0f,   0.0f, 0.0f, 0.0f,    3.0f, 0.0f
    };
    glBindVertexArray(g_particleVAO);
    glBindBuffer(GL_ARRAY_BUFFER, g_particleVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);

    glm::mat4 ident(1.0f);
    glUniformMatrix4fv(g_loc.model, 1, GL_FALSE, glm::value_ptr(ident));
    glUniformMatrix4fv(g_loc.view, 1, GL_FALSE, glm::value_ptr(ident));
    glUniformMatrix4fv(g_loc.projection, 1, GL_FALSE, glm::value_ptr(ident));
    glUniform1i(g_loc.isShadow, 3);

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

// ===============================================================
//  渲染
// ===============================================================
static void display()
{
    int fbw = WIDTH, fbh = HEIGHT;
    glfwGetFramebufferSize(g_window, &fbw, &fbh);

    // ================= Pass 0：光源深度（阴影贴图）=================
    // 正交光源相机罩住整个沙盘（±95 米），从 g_lightPos 看向原点。
    // 光源档位（2 键）改变 g_lightPos 时，阴影方向自动跟着变
    {
        glm::mat4 lightView = glm::lookAt(g_lightPos, glm::vec3(0.0f), glm::vec3(0, 1, 0));
        const float HALF = 95.0f;
        glm::mat4 lightProj = glm::ortho(-HALF, HALF, -HALF, HALF, 5.0f, 300.0f);
        g_lightSpaceMat = lightProj * lightView;

        glBindFramebuffer(GL_FRAMEBUFFER, g_shadowFBO);
        glViewport(0, 0, SHADOW_RES, SHADOW_RES);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(g_shadowLoc.program);
        glUniformMatrix4fv(g_shadowLoc.view, 1, GL_FALSE, glm::value_ptr(lightView));
        glUniformMatrix4fv(g_shadowLoc.projection, 1, GL_FALSE, glm::value_ptr(lightProj));
        drawScene(glm::mat4(1.0f), true, g_shadowLoc);   // 只画 castShadow 的节点
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    // ================= Pass 1：场景 → 离屏 G-buffer =================
    ensureSceneFBO(fbw, fbh);
    glBindFramebuffer(GL_FRAMEBUFFER, g_sceneFBO);
    {
        GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, bufs);
    }
    glViewport(0, 0, fbw, fbh);

    glClearColor(g_skyColor.r, g_skyColor.g, g_skyColor.b, 1.0f);   // 天空色（随光照颜色档位变化）
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // glClear 会把法线附件也清成天空色——后处理靠"法线是中性值"识别背景，
    // 所以单独把附件 1 清成中性 (0.5,0.5,0.5)，保证背景掩码恒为 0
    {
        const GLfloat neutralN[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
        glClearBufferfv(GL_COLOR, 1, neutralN);
    }

    glm::mat4 view = g_camera.getViewMatrix();
    glm::mat4 proj = g_camera.getProjectionMatrix();

    glUseProgram(g_loc.program);
    glUniformMatrix4fv(g_loc.view, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(g_loc.projection, 1, GL_FALSE, glm::value_ptr(proj));
    glUniform3fv(g_loc.eye, 1, glm::value_ptr(g_camera.eye));
    glUniformMatrix4fv(g_loc.lightSpaceMat, 1, GL_FALSE, glm::value_ptr(g_lightSpaceMat));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g_shadowDepthTex);

    // 天空渐变铺满（不写深度），再画整个场景（颜色 + 法线同时写入附件）
    drawSky();

    glUniformMatrix4fv(g_loc.view, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(g_loc.projection, 1, GL_FALSE, glm::value_ptr(proj));
    drawScene(glm::mat4(1.0f), false, g_loc);

    // ================= Pass 2：后处理 → 默认帧缓冲 =================
    // 深度/法线 Sobel 描边 + 米白切口边 + 纸纤维 + 暗角，合成“纸艺照片”
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDrawBuffer(GL_BACK);
    glViewport(0, 0, fbw, fbh);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(g_postProgram);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_sceneColorTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, g_sceneNormalTex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, g_sceneDepthTex);
    glUniform2f(g_postLoc.texel, 1.0f / fbw, 1.0f / fbh);
    glBindVertexArray(g_postVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);

    // ================= Pass 3：粒子 + HUD =================
    // UI 直接画在最终画面上，不做纸纹后处理（保证数字清晰）
    glUseProgram(g_loc.program);
    drawParticles();
    drawHUD();

    glUseProgram(0);
}

// ===============================================================
//  输入回调
// ===============================================================
static void keyboard(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (key < 0 || key >= 1024) return;

    if (action == GLFW_PRESS || action == GLFW_RELEASE)
        g_keys[key] = (action == GLFW_PRESS);

    if (action != GLFW_PRESS) return;

    if (key == GLFW_KEY_ESCAPE)
        glfwSetWindowShouldClose(window, GLFW_TRUE);

    if (key == GLFW_KEY_TAB)
    {
        g_mode = (g_mode == MODE_FREE) ? MODE_FOLLOW : MODE_FREE;
        if (g_mode == MODE_FOLLOW)
        {
            // 切到第三人称时，把相机直接放到球员身后，避免第一帧从很远飞过来
            glm::vec3 fwd = forwardVec(g_playerYaw);
            g_camera.eye = g_playerPos - fwd * 6.0f + glm::vec3(0.0f, 3.2f, 0.0f);
            g_camera.at = g_playerPos + glm::vec3(0.0f, 1.4f, 0.0f);
        }
    }

    // P：暂停/继续。GAME OVER 定格帧本身就是冻结的，暂停没意义
    if (key == GLFW_KEY_P && !g_gameOver)
        g_paused = !g_paused;

    // Q：退出本轮挑战（进行中或 GAME OVER 都可以），回到普通模式，
    // 不开始新的一局——想玩再按 G
    if (key == GLFW_KEY_Q && (g_challengeOn || g_gameOver))
    {
        g_challengeOn = false;
        g_gameOver = false;
        g_paused = false;
        g_combo = 0;
        g_shotPending = false;
        g_ballStill = 0.0f;
        resetBall();
        g_playerPos = glm::vec3(0.0f, 0.0f, -8.0f);
        g_playerYaw = 180.0f;
        return;
    }

    // 暂停期间屏蔽其他操作键（P 恢复，Q 退出本轮）
    if (g_paused && key != GLFW_KEY_P && key != GLFW_KEY_Q) return;

    // GAME OVER 定格帧期间只响应 G（再来一轮），其他按键忽略，
    // 防止冻结的画面被 R/空格改变
    if (g_gameOver && key != GLFW_KEY_G) return;

    // 1/2/3：切换光照强度 / 方向 / 颜色（颜色档位联动天空和雾的颜色）
    if (key == GLFW_KEY_1)
        cycleLightIntensity();
    if (key == GLFW_KEY_2)
        cycleLightDirection();
    if (key == GLFW_KEY_3)
        cycleLightColor();

    if (key == GLFW_KEY_0 && g_mode == MODE_FREE)
        setDefaultFreeCamera();

    if (key == GLFW_KEY_R)
    {
        resetBall();
        g_playerPos = glm::vec3(0.0f, 0.0f, -8.0f);
        g_playerYaw = 180.0f;
    }

    // G：开始一轮 60 秒限时挑战（进行中再按 G 重新开始）
    if (key == GLFW_KEY_G)
    {
        g_challengeOn = true;
        g_challengeLeft = CHALLENGE_TIME;
        g_challengeScore = 0;
        g_gameOver = false;                    // 清掉上一轮的 GAME OVER 定格
        g_paused = false;                      // 新一轮开始时也顺带解除暂停
        g_combo = 0;
        g_shotPending = false;
        g_ballStill = 0.0f;
        resetBall();
        g_playerPos = glm::vec3(0.0f, 0.0f, -8.0f);
        g_playerYaw = 180.0f;
    }

    // 空格：球在脚边就射门，否则跳起来
    if (key == GLFW_KEY_SPACE)
    {
        glm::vec3 fwd = forwardVec(g_playerYaw);
        glm::vec3 toBall = g_ballPos - g_playerPos;
        toBall.y = 0.0f;

        if (glm::length(toBall) < 2.0f && g_kickTimer <= 0.0f)
        {
            g_ballVel = fwd * 13.0f + glm::vec3(0.0f, 4.5f, 0.0f);
            g_kickTimer = 0.35f;
            g_shots++;
            g_shotPending = true;          // 这脚到底进不进，等球给答案
            g_ballStill = 0.0f;
            spawnKickParticles();          // 踢球瞬间在球的位置爆开一圈碎屑
        }
        else if (g_playerY <= 0.0f && g_mode == MODE_FOLLOW)
        {
            g_playerVelY = 5.2f;           // 起跳速度，大约跳 1 米高
        }
    }
}

static void mouseButton(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT)
    {
        g_dragging = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &g_lastX, &g_lastY);
    }
}

static void cursorPos(GLFWwindow* window, double x, double y)
{
    if (!g_dragging || g_mode != MODE_FREE) return;

    float dx = (float)(x - g_lastX);
    float dy = (float)(y - g_lastY);
    g_lastX = x;
    g_lastY = y;

    g_yaw -= dx * 0.25f;
    g_pitch = glm::clamp(g_pitch + dy * 0.25f, -3.0f, 80.0f);
}

static void scroll(GLFWwindow* window, double dx, double dy)
{
    if (g_mode != MODE_FREE) return;
    g_dist = glm::clamp(g_dist * (float)(1.0 - dy * 0.08), 8.0f, 140.0f);
}

static void framebufferSize(GLFWwindow* window, int w, int h)
{
    glViewport(0, 0, w, h);
}

// ===============================================================
//  截图工具：把当前帧的可视区域存成 BMP（写报告时可以批量出图）
// ===============================================================
static void saveBMP(const char* path)
{
    int w = WIDTH, h = HEIGHT;
    glfwGetFramebufferSize(g_window, &w, &h);

    std::vector<unsigned char> pix((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pix.data());

    int rowSize = (w * 3 + 3) & ~3;
    int dataSize = rowSize * h;

    unsigned char head[54] = { 0 };
    head[0] = 'B'; head[1] = 'M';
    int fileSize = 54 + dataSize, offset = 54, infoSize = 40;
    short planes = 1, bpp = 24;
    memcpy(head + 2, &fileSize, 4);
    memcpy(head + 10, &offset, 4);
    memcpy(head + 14, &infoSize, 4);
    memcpy(head + 18, &w, 4);
    memcpy(head + 22, &h, 4);
    memcpy(head + 26, &planes, 2);
    memcpy(head + 28, &bpp, 2);
    memcpy(head + 34, &dataSize, 4);

    FILE* fp = fopen(path, "wb");
    if (!fp) return;
    fwrite(head, 1, 54, fp);

    std::vector<unsigned char> row(rowSize);
    for (int y = 0; y < h; y++)          // OpenGL 的像素本来就是自下而上，与 BMP 一致
    {
        for (int x = 0; x < w; x++)
        {
            const unsigned char* s = &pix[((size_t)y * w + x) * 3];
            row[x * 3 + 0] = s[2];       // BMP 是 BGR 顺序
            row[x * 3 + 1] = s[1];
            row[x * 3 + 2] = s[0];
        }
        fwrite(row.data(), 1, rowSize, fp);
    }
    fclose(fp);
}

// ===============================================================
//  主函数
// ===============================================================
int main(int argc, char** argv)
{
#ifdef _WIN32
    // 源码是 UTF-8 编码，把控制台输出码页也切到 UTF-8，
    // 否则 GBK 控制台会把中文提示打印成乱码
    SetConsoleOutputCP(65001);
#endif

    if (!glfwInit())
    {
        printf("glfwInit failed\n");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_STENCIL_BITS, 8);         // 影子去重叠需要模板缓冲
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);   // 固定窗口，保证 aspect 与常量一致

    g_window = glfwCreateWindow(WIDTH, HEIGHT, TITLE, NULL, NULL);
    if (!g_window)
    {
        printf("glfwCreateWindow failed\n");
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(g_window);
    glfwSetKeyCallback(g_window, keyboard);
    glfwSetMouseButtonCallback(g_window, mouseButton);
    glfwSetCursorPosCallback(g_window, cursorPos);
    glfwSetScrollCallback(g_window, scroll);
    glfwSetFramebufferSizeCallback(g_window, framebufferSize);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        printf("glad load failed\n");
        return -1;
    }

    init();

    // ---- 自测模式：demo.exe --test 会模拟人走向各种障碍物，验证碰撞 ----
    if (argc > 1 && strcmp(argv[1], "--test") == 0)
    {
        g_mode = MODE_FOLLOW;
        g_keys[GLFW_KEY_W] = true;

        // 1) 广告牌正中（北端 x=6.0 那块，z=-27.2；避开球网区域）
        g_playerPos = glm::vec3(6.0f, 0.0f, -20.0f);
        g_playerYaw = 180.0f;
        g_keys[GLFW_KEY_A] = false; g_keys[GLFW_KEY_D] = false;
        for (int i = 0; i < 400; i++) update(1.0f / 60.0f);
        printf("billboard center: z=%.2f (blocked if z > -26.5)\n", g_playerPos.z);

        // 2) 广告牌边缘（板端 x=11.0 附近，以前这里能穿过去）
        g_playerPos = glm::vec3(10.5f, 0.0f, -20.0f);
        g_playerYaw = 180.0f;
        for (int i = 0; i < 400; i++) update(1.0f / 60.0f);
        printf("billboard edge:   (%.2f, %.2f) blocked if z > -26.5\n", g_playerPos.x, g_playerPos.z);

        // 3) 角旗（东南角 x=13.7, z=23.7，正对旗杆走过去）
        g_playerPos = glm::vec3(13.7f, 0.0f, 12.0f);
        g_playerYaw = 0.0f;
        for (int i = 0; i < 400; i++) update(1.0f / 60.0f);
        printf("corner flag:      z=%.2f (blocked if z < 23.0)\n", g_playerPos.z);

        // 4) 门柱（北门右柱 x=2.5, z=-24）
        g_playerPos = glm::vec3(2.5f, 0.0f, -20.0f);
        g_playerYaw = 180.0f;
        for (int i = 0; i < 400; i++) update(1.0f / 60.0f);
        printf("goal post:        z=%.2f (blocked if z > -23.4)\n", g_playerPos.z);

        // 5) 球撞广告牌挡板：贴地滚向北侧挡板（x=7 在球门外、挡板范围内），
        //    应被反弹回来，z 不会小于 -26.9
        resetBall(); g_shots = 0;
        g_ballPos = glm::vec3(7.0f, BALL_R, -20.0f);
        g_ballVel = glm::vec3(0.0f, 0.0f, -8.0f);
        for (int i = 0; i < 300; i++) update(1.0f / 60.0f);
        printf("ball vs board:    z=%.2f (bounced if z > -26.9)\n", g_ballPos.z);
        printf("                  vel z=%.2f (bounced if > 0)\n", g_ballVel.z);

        // 6) 暂停：置位 g_paused 后 update 只更新相机，人和球应完全冻结；
        //    解除后恢复运动
        resetBall();
        g_ballPos = glm::vec3(0.0f, BALL_R, -10.0f);
        g_ballVel = glm::vec3(0.0f, 0.0f, 6.0f);
        g_playerPos = glm::vec3(1.0f, 0.0f, -8.0f);
        g_paused = true;
        glm::vec3 ball0 = g_ballPos, plr0 = g_playerPos;
        for (int i = 0; i < 120; i++) update(1.0f / 60.0f);
        printf("pause test:       moved=%.3f (frozen if 0.000)\n",
               glm::length(g_ballPos - ball0) + glm::length(g_playerPos - plr0));
        g_paused = false;
        for (int i = 0; i < 60; i++) update(1.0f / 60.0f);
        printf("                  resumed moved=%.3f (alive if > 0.001)\n",
               glm::length(g_ballPos - ball0));

        // 7) 暂停时挑战倒计时必须一起冻结；Q 能退出本轮回到普通模式
        keyboard(g_window, GLFW_KEY_G, 0, GLFW_PRESS, 0);    // 开一轮挑战（会解除暂停）
        for (int i = 0; i < 10; i++) update(1.0f / 60.0f);
        float left0 = g_challengeLeft;
        g_paused = true;
        for (int i = 0; i < 60; i++) update(1.0f / 60.0f);
        printf("pause countdown:  left=%.2f (frozen if == %.2f)\n", g_challengeLeft, left0);
        keyboard(g_window, GLFW_KEY_Q, 0, GLFW_PRESS, 0);    // Q 退出本轮
        for (int i = 0; i < 10; i++) update(1.0f / 60.0f);
        printf("quit challenge:   on=%d over=%d (back to normal if 0 0)\n",
               g_challengeOn ? 1 : 0, g_gameOver ? 1 : 0);

        glfwTerminate();
        return 0;
    }

    // ---- 离线截图模式：demo.exe --shot 会依次渲染几个固定视角并存图 ----
    if (argc > 1 && strcmp(argv[1], "--shot") == 0)
    {
        printf("camera eye(%.2f %.2f %.2f) at(%.2f %.2f %.2f) yaw=%.1f pitch=%.1f dist=%.1f aspect=%.3f\n",
               g_camera.eye.x, g_camera.eye.y, g_camera.eye.z,
               g_camera.at.x, g_camera.at.y, g_camera.at.z,
               g_yaw, g_pitch, g_dist, g_camera.aspect);

        update(1.0f / 60.0f); display(); saveBMP("shot1_free.bmp");
        // DEBUG: 回读阴影深度图的范围（1.0..1.0 = 深度 pass 没画上）
        {
            std::vector<float> db((size_t)SHADOW_RES * SHADOW_RES);
            glBindTexture(GL_TEXTURE_2D, g_shadowDepthTex);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, db.data());
            float mn = 1.0f, mx = 0.0f;
            for (size_t i = 0; i < db.size(); i += 7) { mn = glm::min(mn, db[i]); mx = glm::max(mx, db[i]); }
            printf("shadow depth range (sampled): %.4f .. %.4f\n", mn, mx);
            GLenum err = glGetError();
            printf("glGetError after depth readback: 0x%x\n", err);
        }

        keyboard(g_window, GLFW_KEY_TAB, 0, GLFW_PRESS, 0);      // 切第三人称
        for (int i = 0; i < 12; i++) update(1.0f / 60.0f);
        display(); saveBMP("shot2_follow.bmp");

        // 跳跃姿势特写：给一个起跳速度，升到半空时拍一张
        g_playerVelY = 5.2f;
        for (int i = 0; i < 10; i++) update(1.0f / 60.0f);
        display(); saveBMP("shot10_jump.bmp");
        printf("jump height=%.2f\n", g_playerY);

        // 跑步姿态特写（报告用）：全速奔跑的两个关键相位，侧面拍
        g_playerYaw = -90.0f;              // 人物面朝 -x（画面左）
        g_playerSpeed = 8.0f;
        g_mode = MODE_FREE;
        g_target = g_playerPos + glm::vec3(0.0f, 0.9f, 0.0f);
        g_yaw = 0.0f; g_pitch = 5.0f; g_dist = 4.0f;
        for (int i = 0; i < 80; i++) update(1.0f / 60.0f);   // 先落地（前面是跳跃镜头）
        float runFreq = 11.5f;
        g_time = (float)M_PI / runFreq;    // 相位：收腿过弯（膝盖弯曲峰值）
        update(1.0f / 60.0f);
        display(); saveBMP("shot12_run_fold.bmp");
        g_time = 1.5f * (float)M_PI / runFreq;   // 相位：前脚落地（大跨步）
        update(1.0f / 60.0f);
        display(); saveBMP("shot13_run_stride.bmp");
        g_playerSpeed = 0.0f;
        g_playerYaw = 180.0f;              // 恢复面朝球（北门），保证后面的射门镜头照常进门
        for (int i = 0; i < 5; i++) update(1.0f / 60.0f);

        g_keeperEnabled = false;           // 进球演示镜头临时关闭守门员（现实演示进球效果）
        keyboard(g_window, GLFW_KEY_SPACE, 0, GLFW_PRESS, 0);    // 射门
        for (int i = 0; i < 8; i++) update(1.0f / 60.0f);
        display(); saveBMP("shot3_kick.bmp");
        for (int i = 0; i < 130; i++) update(1.0f / 60.0f);
        display(); saveBMP("shot4_after.bmp");
        printf("score %d:%d ballpos=(%.2f %.2f %.2f)\n", g_scoreN, g_scoreS, g_ballPos.x, g_ballPos.y, g_ballPos.z);
        g_keeperEnabled = true;

        // 球门特写（北门，正面看盒式网兜：后网正对视线，天空带里能拍到白云）
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 1.2f, -GOAL_Z + 1.0f);
        g_yaw = 4.0f; g_pitch = 8.0f; g_dist = 10.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot5_goal.bmp");

        // DEBUG: 看台观众近景（北看台内侧，从场内直拍）
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 0.6f, -42.0f);
        g_yaw = 0.0f; g_pitch = 6.0f; g_dist = 6.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot99_crowd_debug.bmp");

        // 球门侧网特写（从正西侧正对侧网看，检查两侧的三角形球网）
        g_mode = MODE_FREE;
        g_target = glm::vec3(-GOAL_W / 2 - 0.3f, 1.2f, -GOAL_Z - 1.0f);
        g_yaw = -90.0f; g_pitch = 10.0f; g_dist = 7.5f;
        update(1.0f / 60.0f); display(); saveBMP("shot8_sidenet.bmp");

        // 球门侧网特写（从西南 45° 斜看过去，左片侧网正对镜头，
        // 是检查“网兜三面齐全”的最佳角度）
        g_mode = MODE_FREE;
        g_target = glm::vec3(-1.0f, 1.0f, -GOAL_Z + 0.5f);
        g_yaw = -40.0f; g_pitch = 12.0f; g_dist = 9.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot11_goal45.bmp");

        // 进球庆祝粒子特写（球摆在球门线前方一点，粒子不被顶网挡住；
        // 让粒子飞散十几帧后再拍，礼花感更强）
        g_mode = MODE_FREE;
        g_ballPos = glm::vec3(0.5f, BALL_R + 0.3f, -(GOAL_Z - 0.6f));
        g_ballVel = glm::vec3(0.0f);
        spawnGoalParticles();
        for (int i = 0; i < 14; i++) update(1.0f / 60.0f);
        g_target = glm::vec3(0.5f, 1.6f, -(GOAL_Z - 1.0f));
        g_yaw = 8.0f; g_pitch = 10.0f; g_dist = 9.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot9_celebrate.bmp");

        // 足球特写（贴近看贴图，报告里展示五边形/六边形纹理用）
        g_mode = MODE_FREE;
        g_target = g_ballPos + glm::vec3(0.0f, 0.05f, 0.0f);
        g_yaw = 20.0f; g_pitch = 12.0f; g_dist = 1.1f;
        update(1.0f / 60.0f); display(); saveBMP("shot7_ball.bmp");

        // 椭圆操场全景（高机位俯视）
        g_target = glm::vec3(0.0f, 0.0f, 0.0f);
        g_yaw = 0.0f; g_pitch = 62.0f; g_dist = 105.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot6_aerial.bmp");

        // 守门员特写（正面看北门，绿衣门将在门前待命）
        g_particles.clear();               // 清掉上一镜头残留的庆祝纸屑
        g_saveTimer = 0.0f;                // 让守门员回到待命姿势
        g_keeperY = 0.0f; g_keeperYVel = 0.0f;
        resetBall();
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 1.1f, -GOAL_Z + 1.3f);
        g_yaw = 2.0f; g_pitch = 7.0f; g_dist = 9.0f;
        for (int i = 0; i < 30; i++) update(1.0f / 60.0f);   // 让守门员走几步巡逻
        display(); saveBMP("shot14_keeper.bmp");

        // 扑救演示：球从正面射向球门，守门员反应后侧身把球扑出
        resetBall();
        g_ballPos = glm::vec3(0.0f, BALL_R, -14.0f);
        g_ballVel = glm::vec3(0.0f, 3.0f, -12.0f);
        int guard = 0;
        while (g_saveTimer <= 0.0f && guard++ < 120) update(1.0f / 60.0f);
        for (int i = 0; i < 6; i++) update(1.0f / 60.0f);    // 扑救动作展开中
        g_target = g_ballPos + glm::vec3(0.8f, 0.6f, 3.0f);
        g_yaw = 5.0f; g_pitch = 9.0f; g_dist = 6.5f;
        update(1.0f / 60.0f); display(); saveBMP("shot15_save.bmp");
        printf("save test: saved=%d keeperX=%.2f ball=(%.2f %.2f %.2f)\n",
               guard < 120 ? 1 : 0, g_keeperPos.x, g_ballPos.x, g_ballPos.y, g_ballPos.z);

        // 限时挑战 HUD（顶部倒计时 + 右上角本轮进球 + 连击同屏）
        g_particles.clear();
        keyboard(g_window, GLFW_KEY_G, 0, GLFW_PRESS, 0);    // 开始挑战（会重置球和球员）
        g_saveTimer = 0.0f;
        g_keeperY = 0.0f; g_keeperYVel = 0.0f;
        for (int i = 0; i < 50; i++) update(1.0f / 60.0f);   // 倒计时走过约 0.8 秒，守门员回待命
        g_challengeScore = 7;
        g_combo = 4;
        g_comboFlash = 1.2f;
        setDefaultFreeCamera();
        display(); saveBMP("shot16_challenge.bmp");

        // GAME OVER 定格帧（黑框像素字 + 本轮成绩 + 最佳纪录）
        g_challengeOn = false;
        g_challengeLeft = 0.0f;
        g_gameOver = true;
        if (g_challengeScore > g_challengeBest) g_challengeBest = g_challengeScore;
        display(); saveBMP("shot17_result.bmp");
        g_gameOver = false;                                  // 后面的自测恢复正常运行

        // 黄昏光照演示：方向切到黄昏、颜色切到暖橙，看影子拉长 + 天空变暖
        keyboard(g_window, GLFW_KEY_2, 0, GLFW_PRESS, 0);    // 上午 → 正午
        keyboard(g_window, GLFW_KEY_2, 0, GLFW_PRESS, 0);    // 正午 → 黄昏
        keyboard(g_window, GLFW_KEY_3, 0, GLFW_PRESS, 0);    // 白光 → 暖橙夕照
        g_particles.clear();
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 0.5f, -10.0f);
        g_yaw = 30.0f; g_pitch = 12.0f; g_dist = 34.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot19_dusk.bmp");
        printf("dusk shot: light=(%.0f %.0f %.0f) sky=(%.2f %.2f %.2f)\n",
               g_lightPos.x, g_lightPos.y, g_lightPos.z, g_skyColor.r, g_skyColor.g, g_skyColor.b);
        keyboard(g_window, GLFW_KEY_2, 0, GLFW_PRESS, 0);    // 黄昏 → 上午（恢复）
        keyboard(g_window, GLFW_KEY_3, 0, GLFW_PRESS, 0);    // 暖橙 → 冷蓝
        keyboard(g_window, GLFW_KEY_3, 0, GLFW_PRESS, 0);    // 冷蓝 → 白光（恢复）
        g_lightIntensityIdx = 0; refreshLightMix(); applyLightPreset();
        g_lightDirIdx = 0; g_lightPos = LIGHT_DIRS[0]; applyLightPreset();
        g_mode = MODE_FREE; setDefaultFreeCamera();

        // 暂停面板（黑框 + 像素字 PAUSED + PRESS P 提示）
        g_paused = true;
        display(); saveBMP("shot18_paused.bmp");
        g_paused = false;

        // ---- 新增镜头：检查本轮的场景改造 ----
        // 顶棚与立柱：从场内斜看北看台，柱顶要正好顶住屋面、梁把柱子连成排
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 5.2f, -41.5f);
        g_yaw = 26.0f; g_pitch = 8.0f; g_dist = 34.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot20_roof.bmp");

        // 树丛分布：从场内看东北角绿化 + 远处教学楼
        g_target = glm::vec3(28.0f, 2.4f, -44.0f);
        g_yaw = 32.0f; g_pitch = 10.0f; g_dist = 44.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot21_trees.bmp");

        // 人物近景（正面）：头到鞋全身入镜，能看清头发、五官、球衣短袖、球袜球鞋
        g_target = g_playerPos + glm::vec3(0.0f, 1.00f, 0.0f);
        g_yaw = 180.0f; g_pitch = 5.0f; g_dist = 3.5f;
        update(1.0f / 60.0f); display(); saveBMP("shot22_player.bmp");

        // 人物近景（背面/侧面）：检查齐肩短发、圆台球衣背面和号码布
        g_yaw = 35.0f; g_pitch = 7.0f; g_dist = 3.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot25_player_back.bmp");

        // 俯视操场：检查小云团在小尺度下的云影分布
        g_mode = MODE_FREE;
        g_target = glm::vec3(0.0f, 0.0f, 0.0f);
        g_yaw = 18.0f; g_pitch = 52.0f; g_dist = 86.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot26_cloudfield.bmp");

        // 座椅特写：从东看台前方看塑料椅的模压纹理
        g_target = glm::vec3(35.0f, 1.7f, 8.0f);
        g_yaw = -86.0f; g_pitch = 12.0f; g_dist = 8.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot24_seat.bmp");

        // 高空远景：草坪、树带、教学楼、远山、渐变天空的整体关系
        g_target = glm::vec3(0.0f, 2.0f, 0.0f);
        g_yaw = 24.0f; g_pitch = 26.0f; g_dist = 128.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot23_campus.bmp");

        g_mode = MODE_FREE; setDefaultFreeCamera();

        // ---- 场景改造检查镜头：西主看台白色张拉膜 ----
        // 场内斜看：膜板波浪起伏的整体轮廓 + 桅杆拉索
        g_mode = MODE_FREE;
        g_target = glm::vec3(-30.0f, 5.5f, 0.0f);
        g_yaw = 96.0f; g_pitch = 5.0f; g_dist = 30.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot27_west.bmp");

        // 西看台斜近景：膜板接缝、桅杆和后墙校徽
        g_target = glm::vec3(-33.0f, 4.5f, -8.0f);
        g_yaw = 118.0f; g_pitch = 8.0f; g_dist = 15.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot28_west_close.bmp");

        // 诊断机位：从场内高角度看整个西看台膜面
        g_target = glm::vec3(-31.7f, 7.5f, 0.0f);
        g_yaw = 90.0f; g_pitch = 20.0f; g_dist = 42.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot29_roofdiag.bmp");

        // 诊断机位：东北角楼梯豁口（场内高角度俯拍，查封板与切面贴合）
        g_mode = MODE_FREE;
        g_target = glm::vec3(21.5f, 1.2f, 27.8f);
        g_yaw = 225.0f; g_pitch = 55.0f; g_dist = 13.0f;
        update(1.0f / 60.0f); display(); saveBMP("shot30_stair.bmp");

        // 侧网射门判定自测：从侧面滚向侧网平面（避开右门柱），
        // 应该被侧网从外面弹回来，且不算进球
        resetBall();
        g_scoreN = 0; g_scoreS = 0;                          // 清掉前面进球演示的比分
        g_ballPos = glm::vec3(5.0f, BALL_R, -23.0f);
        g_ballVel = glm::vec3(-5.0f, 0.0f, -3.0f);           // 平滚冲向右门柱外侧的侧网
        for (int i = 0; i < 150; i++) update(1.0f / 60.0f);
        printf("sidenet test: scored should be 0, got N=%d S=%d ball=(%.2f %.2f %.2f)\n",
               g_scoreN, g_scoreS, g_ballPos.x, g_ballPos.y, g_ballPos.z);

        glfwTerminate();
        return 0;
    }

    g_lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(g_window))
    {
        double now = glfwGetTime();
        float dt = (float)(now - g_lastTime);
        g_lastTime = now;
        if (dt > 0.1f) dt = 0.1f;     // 防止窗口被拖动时物理“炸掉”

        update(dt);
        display();

        glfwSwapBuffers(g_window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
