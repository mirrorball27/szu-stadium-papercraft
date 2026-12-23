#ifndef MESH_H
#define MESH_H

#include "Angel.h"

#include <vector>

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

Mesh* makeSideNet(float h, float hb, float d);  // 侧网：yOz 平面上的直角梯形（前沿高 h、后沿高 hb）
Mesh* makeBackNet(float wTop, float wBottom, float h);        // 后网：竖直的梯形面

// 一体式塑料看台座椅（底座 + 座板 + 前唇 + 靠背 + 侧颊）合并成一个网格：
// 每把椅子只占 1 次绘制调用，几千把座椅也不会拖慢帧率
Mesh* makeStadiumSeat(float w);

// ---------------- 程序化纹理 ----------------
// 全部用代码画出像素再上传，避免依赖外部图片资源
GLuint createTexture(int w, int h, const unsigned char* rgba, bool repeat);
GLuint loadBMPTexture(const char* path, bool repeat);   // 从 textures/ 下的 BMP 加载，失败返回 0
GLuint makeGrassTexture(int size);   // 草坪：深浅绿条纹
GLuint makeBallTexture(int size);    // 足球：白底黑块
GLuint makeNetTexture(int size);     // 球网：透明白线网格（alpha = 0 处会被丢弃）
GLuint makeFoliageTexture(int size);  // 卡通树冠：深浅绿叶团平铺（替代树叶照片图集）
GLuint makeSeatTexture(int size);     // 卡通塑料座椅：高光、模压筋条（灰白，靠固有色染色）
GLuint makeLawnTexture(int size);     // 远景草地：柔和斑驳的卡通草坪（可平铺）
GLuint makeBuildingTexture(int size); // 教学楼立面：每张贴图 6m×6m（两层两列窗格）

#endif
