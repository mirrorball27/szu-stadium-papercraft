#ifndef MESH_H
#define MESH_H

#include "Angel.h"

#include <vector>
#include <utility>

// ---------------------------------------------------------------
//  Mesh：把一组顶点（位置 + 法向 + 纹理坐标）打包成 VAO/VBO
//  与实验四的 TriMesh 作用相同，只是本作业的几何体全部由程序生成，
//  不需要读取 obj 文件（这样提交的可执行文件不带 assets 也能跑）。
// ---------------------------------------------------------------
class Mesh
{
public:
    std::vector<glm::vec3> points;   // 顶点位置
    std::vector<glm::vec3> normals;  // 顶点法向
    std::vector<glm::vec2> uvs;      // 纹理坐标

    GLuint vao = 0;
    GLuint vbo = 0;
    int vertexCount = 0;

    void upload();    // 创建 VAO/VBO 并把上面的数据上传到 GPU
    void draw() const;
    void release();
};

// ---------------- 程序化几何体生成 ----------------
// 约定：1 个单位 = 1 米，y 轴向上
// uvMeters：每张贴图覆盖的米数。0 = 每个面一张整贴图（0..1，旧行为）；
// >0 时按各面的实际尺寸平铺（每 uvMeters 米重复一次），长盒子贴图不会被拉长
Mesh* makeBox(float w, float h, float d, float uvMeters = 0.0f);      // 长方体，中心在原点
Mesh* makePlane(float w, float d, float uvRepeat);               // xOz 平面，y=0，法向 +y
Mesh* makeTreeFoldHalf(bool rightSide);                          // 剪纸树对折半板（有厚度的薄纸板）
Mesh* makeTreeTopDisc();                                         // 剪纸树顶视圆片（水平薄纸板）
// 双层弯带（树板构型的通用化，看台核心积木）：照 makeTreeFoldHalf 的
// 构造——只有两张平行皮（前皮印色面、后皮采贴图里的纸芯米白区），
// 上下长边与两端全部开放不封口。厚度感来自两张皮之间的真实深度与
// 视差：相机移动时能"看进"剪口，露出的米白内皮就是纸芯截面，
// 和真实瓦楞纸"两张面皮夹空心层"的生产方式一致。
// edgePts    = 前皮底缘的弧线点（坐标由调用方算好，逐点沿弧）；
// faceNrm    = 每点面法线（朝球场、微微朝上）；
// radialDir  = 每点水平外向单位向量（面斜方向的水平分量）；
// slantRadial / slantUp：面斜方向 = radialDir*slantRadial + (0,1,0)*slantUp；
// thickness  = 皮间距（空心厚度）；coreUV = 后皮采样的纸芯贴图区；
// uTile      = 贴图 u 沿弧每多少米重复一次（0 = 整段 0..1 不重复）
Mesh* makeBentBand(const std::vector<glm::vec3>& edgePts,
                   const std::vector<glm::vec3>& faceNrm,
                   const std::vector<glm::vec3>& radialDir,
                   float slantRadial, float slantUp,
                   float thickness, glm::vec2 coreUV, float uTile);
Mesh* makeCylinder(float r, int seg, float y0, float y1,
                   float uRep = 1.0f, float vRep = 1.0f);          // 圆柱，竖直方向占 [y0, y1]，必须 y0 < y1
Mesh* makeCone(float r0, float r1, int seg, float y0, float y1,
               float uRep = 1.0f, float vRep = 1.0f);              // 圆台/圆锥：下底 r0、上底 r1（r1=0 即圆锥）
Mesh* makeSphere(float r, int segU, int segV,
                 float uRep = 1.0f, float vRep = 1.0f);            // 球，中心在原点

// 超椭圆（跑道/草坪用的“椭圆”）：|x/a|^k + |z/b|^k = 1
// k = 2 是标准椭圆，k 越大越接近圆角矩形；跑道用 k≈3 视觉上最接近真实操场
Mesh* makeOval(float a, float b, float k, int seg, float uvScale);            // 填充的椭圆面，y=0，法向 +y
Mesh* makeOvalRing(float a1, float b1, float a2, float b2, float k, int seg); // 内外两个椭圆之间的环带，y=0，法向 +y
// 波浪环带：边界 = 超椭圆 + 径向扇贝偏移（树冠剪影的通用化）。
// 偏移 = base + wave·max(0,sin(t·waveN+phase))^0.75；waveN 必须是整数
//（绕一圈整周期无缝）。多条环带共用 waveN/phase = 平行套边
Mesh* makeWavyRing(float a1, float b1, float k, int seg,
                   float inBase, float inWave, float outBase, float outWave,
                   float waveN, float wavePhase);
// 纸带网格：专给"撕纸条"白线用。uv.x = 横截面参数（0=内/左长边 1=外/右长边），
// uv.y = 沿条方向弧长（米）——着色器靠这两个坐标把长边撕成波浪毛边
Mesh* makeTapeRing(float a1, float b1, float a2, float b2, float k, int seg);  // 椭圆环纸带
Mesh* makeTapeStrip(float length, float width);                                // 直纸带（沿 z 铺开）

Mesh* makeSideNet(float h, float hb, float d);  // 侧网：yOz 平面上的直角梯形（前沿高 h、后沿高 hb）
Mesh* makeBackNet(float wTop, float wBottom, float h);        // 后网：竖直的梯形面

// ---------------- 程序化纹理 ----------------
// 全部用代码画出像素再上传，避免依赖外部图片资源
GLuint createTexture(int w, int h, const unsigned char* rgba, bool repeat);
GLuint loadBMPTexture(const char* path, bool repeat);   // 从 textures/ 下的 BMP 加载，失败返回 0
GLuint makeBallTexture(int size);    // 足球：白底黑块
GLuint makeNetTexture(int size);     // 球网：透明白线网格（alpha = 0 处会被丢弃）
GLuint makeFoliageTexture(int size);  // 卡通树冠：深浅绿叶团平铺（替代树叶照片图集）

#endif
