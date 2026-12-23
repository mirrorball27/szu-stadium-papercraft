#include "Mesh.h"

#include <cmath>
#include <vector>

// ===============================================================
//  Mesh 的 GPU 上传与绘制
// ===============================================================
void Mesh::upload()
{
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    vertexCount = (int)points.size();
    // 位置、法向、纹理坐标依次拼接在同一块显存里，用偏移量区分
    glBufferData(GL_ARRAY_BUFFER,
                 points.size() * sizeof(glm::vec3) +
                 normals.size() * sizeof(glm::vec3) +
                 uvs.size() * sizeof(glm::vec2),
                 NULL, GL_STATIC_DRAW);

    glBufferSubData(GL_ARRAY_BUFFER, 0, points.size() * sizeof(glm::vec3), points.data());
    glBufferSubData(GL_ARRAY_BUFFER, points.size() * sizeof(glm::vec3),
                    normals.size() * sizeof(glm::vec3), normals.data());
    glBufferSubData(GL_ARRAY_BUFFER, (points.size() + normals.size()) * sizeof(glm::vec3),
                    uvs.size() * sizeof(glm::vec2), uvs.data());

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(points.size() * sizeof(glm::vec3)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0,
                          BUFFER_OFFSET((points.size() + normals.size()) * sizeof(glm::vec3)));

    glBindVertexArray(0);
}

void Mesh::draw() const
{
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vertexCount);
    glBindVertexArray(0);
}

void Mesh::release()
{
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vbo = vao = 0;
}

// ===============================================================
//  三角形/四边形的拼装辅助函数
//  a、b、c、d 必须按“从外部看逆时针”的顺序给出
// ===============================================================
static void addTri(Mesh* m, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 n,
                   glm::vec2 ta, glm::vec2 tb, glm::vec2 tc)
{
    m->points.push_back(a); m->normals.push_back(n); m->uvs.push_back(ta);
    m->points.push_back(b); m->normals.push_back(n); m->uvs.push_back(tb);
    m->points.push_back(c); m->normals.push_back(n); m->uvs.push_back(tc);
}

static void addQuad(Mesh* m, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 n,
                    glm::vec2 uvScale = glm::vec2(1.0f))
{
    addTri(m, a, b, c, n, glm::vec2(0, 0) * uvScale, glm::vec2(1, 0) * uvScale, glm::vec2(1, 1) * uvScale);
    addTri(m, a, c, d, n, glm::vec2(0, 0) * uvScale, glm::vec2(1, 1) * uvScale, glm::vec2(0, 1) * uvScale);
}

// ===============================================================
//  长方体：中心在原点
// ===============================================================
Mesh* makeBox(float w, float h, float d, float uvMeters)
{
    Mesh* m = new Mesh();
    float x = w / 2, y = h / 2, z = d / 2;

    // uvMeters > 0 时按“面的实际尺寸 / 每贴图米数”算平铺次数，
    // 两个轴分别算，长条盒子上的贴图不会被拉成色块
    glm::vec2 uvTop  = (uvMeters > 0.0f) ? glm::vec2(w / uvMeters, d / uvMeters) : glm::vec2(1.0f); // 上下面
    glm::vec2 uvSide = (uvMeters > 0.0f) ? glm::vec2(w / uvMeters, h / uvMeters) : glm::vec2(1.0f); // 前后面
    glm::vec2 uvEnd  = (uvMeters > 0.0f) ? glm::vec2(d / uvMeters, h / uvMeters) : glm::vec2(1.0f); // 左右面

    addQuad(m, glm::vec3(-x,  y,  z), glm::vec3( x,  y,  z), glm::vec3( x,  y, -z), glm::vec3(-x,  y, -z), glm::vec3(0, 1, 0), uvTop);
    addQuad(m, glm::vec3(-x, -y,  z), glm::vec3(-x, -y, -z), glm::vec3( x, -y, -z), glm::vec3( x, -y,  z), glm::vec3(0, -1, 0), uvTop);
    addQuad(m, glm::vec3(-x, -y,  z), glm::vec3( x, -y,  z), glm::vec3( x,  y,  z), glm::vec3(-x,  y,  z), glm::vec3(0, 0, 1), uvSide);
    addQuad(m, glm::vec3( x, -y, -z), glm::vec3(-x, -y, -z), glm::vec3(-x,  y, -z), glm::vec3( x,  y, -z), glm::vec3(0, 0, -1), uvSide);
    addQuad(m, glm::vec3( x, -y,  z), glm::vec3( x, -y, -z), glm::vec3( x,  y, -z), glm::vec3( x,  y,  z), glm::vec3(1, 0, 0), uvEnd);
    addQuad(m, glm::vec3(-x, -y, -z), glm::vec3(-x, -y,  z), glm::vec3(-x,  y,  z), glm::vec3(-x,  y, -z), glm::vec3(-1, 0, 0), uvEnd);

    m->upload();
    return m;
}

// ===============================================================
//  xOz 平面（地面用），法向 +y，uvRepeat 控制纹理重复次数
// ===============================================================
Mesh* makePlane(float w, float d, float uvRepeat)
{
    Mesh* m = new Mesh();
    float x = w / 2, z = d / 2;
    addQuad(m, glm::vec3(-x, 0,  z), glm::vec3( x, 0,  z), glm::vec3( x, 0, -z), glm::vec3(-x, 0, -z),
            glm::vec3(0, 1, 0), glm::vec2(uvRepeat));
    m->upload();
    return m;
}

// ===============================================================
//  圆柱：沿 y 轴，占 [y0, y1]；y0 > y1 时相当于“从上往下挂”
//  用于门柱、旗杆、灯柱、四肢
// ===============================================================
Mesh* makeCylinder(float r, int seg, float y0, float y1, float uRep, float vRep)
{
    Mesh* m = new Mesh();
    for (int i = 0; i < seg; i++)
    {
        float a0 = 2.0f * (float)M_PI * i / seg;
        float a1 = 2.0f * (float)M_PI * (i + 1) / seg;
        glm::vec3 n0(cosf(a0), 0.0f, sinf(a0));
        glm::vec3 n1(cosf(a1), 0.0f, sinf(a1));
        glm::vec3 b0(r * n0.x, y0, r * n0.z), b1(r * n1.x, y0, r * n1.z);
        glm::vec3 t0(r * n0.x, y1, r * n0.z), t1(r * n1.x, y1, r * n1.z);

        // 侧面：每段两个三角形，法向取该段的平均外法向。
        // uRep/vRep 控制纹理在环向/高度方向的重复次数（树皮等平铺材质用）
        glm::vec3 nAvg = glm::normalize(n0 + n1);
        addTri(m, b0, t0, t1, nAvg,
               glm::vec2(i / (float)seg * uRep, 0),
               glm::vec2(i / (float)seg * uRep, vRep),
               glm::vec2((i + 1) / (float)seg * uRep, vRep));
        addTri(m, b0, t1, b1, nAvg,
               glm::vec2(i / (float)seg * uRep, 0),
               glm::vec2((i + 1) / (float)seg * uRep, vRep),
               glm::vec2((i + 1) / (float)seg * uRep, 0));

        // 上下端盖（三角形绕序与侧面一致，法向朝外）
        glm::vec3 c0(0, y0, 0), c1(0, y1, 0);
        addTri(m, c0, b0, b1, glm::vec3(0, -1, 0), glm::vec2(0.5f), glm::vec2(0.5f), glm::vec2(0.5f));
        addTri(m, c1, t1, t0, glm::vec3(0, 1, 0), glm::vec2(0.5f), glm::vec2(0.5f), glm::vec2(0.5f));
    }
    m->upload();
    return m;
}

// ===============================================================
//  圆台/圆锥：沿 y 轴占 [y0, y1]，下底半径 r0、上底半径 r1
//  r1 = 0 时就是圆锥（松树冠用）
// ===============================================================
Mesh* makeCone(float r0, float r1, int seg, float y0, float y1, float uRep, float vRep)
{
    Mesh* m = new Mesh();
    for (int i = 0; i < seg; i++)
    {
        float a0 = 2.0f * (float)M_PI * i / seg;
        float a1 = 2.0f * (float)M_PI * (i + 1) / seg;
        glm::vec3 n0(cosf(a0), 0.0f, sinf(a0));
        glm::vec3 n1(cosf(a1), 0.0f, sinf(a1));
        glm::vec3 b0(r0 * n0.x, y0, r0 * n0.z), b1(r0 * n1.x, y0, r0 * n1.z);
        glm::vec3 t0(r1 * n0.x, y1, r1 * n0.z), t1(r1 * n1.x, y1, r1 * n1.z);

        // 侧面法向带一点上倾（斜率由 r0-r1 与高度决定）
        float slope = atan2f(r0 - r1, y1 - y0);
        glm::vec3 nAvg0 = glm::normalize(glm::vec3(n0.x * cosf(slope), sinf(slope), n0.z * cosf(slope)));
        glm::vec3 nAvg1 = glm::normalize(glm::vec3(n1.x * cosf(slope), sinf(slope), n1.z * cosf(slope)));
        addTri(m, b0, t0, t1, nAvg0,
               glm::vec2(i / (float)seg * uRep, 0),
               glm::vec2(i / (float)seg * uRep, vRep),
               glm::vec2((i + 1) / (float)seg * uRep, vRep));
        addTri(m, b0, t1, b1, nAvg1,
               glm::vec2(i / (float)seg * uRep, 0),
               glm::vec2((i + 1) / (float)seg * uRep, vRep),
               glm::vec2((i + 1) / (float)seg * uRep, 0));

        // 下底盖（上底半径为 0 时不需要）
        glm::vec3 c0(0, y0, 0);
        addTri(m, c0, b0, b1, glm::vec3(0, -1, 0), glm::vec2(0.5f), glm::vec2(0.5f), glm::vec2(0.5f));
        if (r1 > 1e-4f)
        {
            glm::vec3 c1(0, y1, 0);
            addTri(m, c1, t1, t0, glm::vec3(0, 1, 0), glm::vec2(0.5f), glm::vec2(0.5f), glm::vec2(0.5f));
        }
    }
    m->upload();
    return m;
}

// ===============================================================
//  球：UV 球，中心在原点
// ===============================================================
Mesh* makeSphere(float r, int segU, int segV, float uRep, float vRep)
{
    Mesh* m = new Mesh();
    for (int i = 0; i < segU; i++)
    {
        for (int j = 0; j < segV; j++)
        {
            float p0 = 2.0f * (float)M_PI * i / segU;
            float p1 = 2.0f * (float)M_PI * (i + 1) / segU;
            float t0 = (float)M_PI * j / segV;
            float t1 = (float)M_PI * (j + 1) / segV;

            glm::vec3 v00(r * sinf(t0) * cosf(p0), r * cosf(t0), r * sinf(t0) * sinf(p0));
            glm::vec3 v10(r * sinf(t0) * cosf(p1), r * cosf(t0), r * sinf(t0) * sinf(p1));
            glm::vec3 v11(r * sinf(t1) * cosf(p1), r * cosf(t1), r * sinf(t1) * sinf(p1));
            glm::vec3 v01(r * sinf(t1) * cosf(p0), r * cosf(t1), r * sinf(t1) * sinf(p0));

            glm::vec2 uv00(i / (float)segU * uRep, (1.0f - j / (float)segV) * vRep);
            glm::vec2 uv10((i + 1) / (float)segU * uRep, (1.0f - j / (float)segV) * vRep);
            glm::vec2 uv11((i + 1) / (float)segU * uRep, (1.0f - (j + 1) / (float)segV) * vRep);
            glm::vec2 uv01(i / (float)segU * uRep, (1.0f - (j + 1) / (float)segV) * vRep);

            addTri(m, v00, v10, v11, glm::normalize(v00), uv00, uv10, uv11);
            addTri(m, v00, v11, v01, glm::normalize(v00), uv00, uv11, uv01);
        }
    }
    m->upload();
    return m;
}

// ===============================================================
//  超椭圆：|x/a|^k + |z/b|^k = 1
//  参数式：x = a * sign(cos t)*|cos t|^(2/k)，z 同理
// ===============================================================
static glm::vec2 superPt(float a, float b, float k, float t)
{
    float c = cosf(t), s = sinf(t);
    float p = 2.0f / k;
    float x = a * ((c >= 0.0f) ? powf(c, p) : -powf(-c, p));
    float z = b * ((s >= 0.0f) ? powf(s, p) : -powf(-s, p));
    return glm::vec2(x, z);
}

// 填充的椭圆面：从圆心向边缘做三角扇
Mesh* makeOval(float a, float b, float k, int seg, float uvScale)
{
    Mesh* m = new Mesh();
    glm::vec3 n(0, 1, 0);
    m->points.push_back(glm::vec3(0, 0, 0));
    m->normals.push_back(n);
    m->uvs.push_back(glm::vec2(0.0f));

    std::vector<glm::vec2> rim;
    for (int i = 0; i <= seg; i++)
        rim.push_back(superPt(a, b, k, 2.0f * (float)M_PI * i / seg));

    for (int i = 0; i < seg; i++)
    {
        glm::vec2 p0 = rim[i], p1 = rim[i + 1];
        // 绕序保证法向朝 +y（推导见 makeOvalRing）
        addTri(m, glm::vec3(0, 0, 0), glm::vec3(p1.x, 0, p1.y), glm::vec3(p0.x, 0, p0.y),
               n, glm::vec2(0.0f),
               glm::vec2(p1.x * uvScale, p1.y * uvScale),
               glm::vec2(p0.x * uvScale, p0.y * uvScale));
    }
    m->upload();
    return m;
}

// 椭圆环带：内椭圆 (a1,b1) 与外椭圆 (a2,b2) 之间的部分
Mesh* makeOvalRing(float a1, float b1, float a2, float b2, float k, int seg)
{
    Mesh* m = new Mesh();
    glm::vec3 n(0, 1, 0);

    std::vector<glm::vec2> in, out;
    for (int i = 0; i <= seg; i++)
    {
        float t = 2.0f * (float)M_PI * i / seg;
        in.push_back(superPt(a1, b1, k, t));
        out.push_back(superPt(a2, b2, k, t));
    }

    // UV 以米为单位、随位置连续变化（跑道等平铺材质用）：
    // u 沿环向按弧长累计、v 沿径向，每 3 米重复一次贴图。
    // 之前每段都是 0..1 的整张贴图，平铺材质会被拉成一大团色块
    std::vector<float> uu(seg + 1);
    float acc = 0.0f;
    for (int i = 0; i <= seg; i++)
    {
        uu[i] = acc / 3.0f;
        if (i < seg) acc += glm::length(in[i + 1] - in[i]);
    }
    float vOut = glm::length(out[0] - in[0]) / 3.0f;   // 环宽（米）换算成 v

    for (int i = 0; i < seg; i++)
    {
        glm::vec2 A = in[i], B = in[i + 1], C = out[i + 1], D = out[i];
        // t 增大方向下，(A,C,D) 与 (A,B,C) 的叉积 y 分量恒为正 → 法向 +y
        addTri(m, glm::vec3(A.x, 0, A.y), glm::vec3(C.x, 0, C.y), glm::vec3(D.x, 0, D.y), n,
               glm::vec2(uu[i], 0), glm::vec2(uu[i + 1], vOut), glm::vec2(uu[i], vOut));
        addTri(m, glm::vec3(A.x, 0, A.y), glm::vec3(B.x, 0, B.y), glm::vec3(C.x, 0, C.y), n,
               glm::vec2(uu[i], 0), glm::vec2(uu[i + 1], 0), glm::vec2(uu[i + 1], vOut));
    }
    m->upload();
    return m;
}

// ===============================================================
//  球门侧网：非平面的四边形（盒式球门 + 底部外撒）
//  前边贴门柱（x=0，高 h），顶边沿斜顶网落到后沿高度 hb，
//  底边向后同时向外撒开 flare 距离——真实球门的网兜就是这种
//  “上窄下宽”的形状，正对球门时也能看到侧面网片
//  flareX 带符号：左网向外撒为负，右网为正
// ===============================================================
// ===============================================================
//  球门侧网：yOz 平面上的直角梯形（一个纯平面，不向外撒开）
//  前沿 (z=0) 高 h（贴着门柱），后沿 (z=-d) 高 hb（贴着后横杆），
//  顶边斜线与斜顶网拼合。正反两面各画一次，场内外都能看到网
// ===============================================================
Mesh* makeSideNet(float h, float hb, float d)
{
    Mesh* m = new Mesh();
    const float UV = 2.0f;                      // 纹理密度加倍，网格更细密醒目
    glm::vec3 A(0, 0, 0);                       // 门柱脚
    glm::vec3 B(0, h, 0);                       // 门柱顶（贴横梁）
    glm::vec3 C(0, hb, -d);                     // 后沿横杆顶（贴顶网后边）
    glm::vec3 D(0, 0, -d);                      // 后立柱脚
    // 梯形 = 两个三角形，正反两面各画一次（无背面剔除，两面都可见）
    addTri(m, A, B, C, glm::vec3(1, 0, 0),
           glm::vec2(0, 0), glm::vec2(0, h * UV), glm::vec2(d * UV, hb * UV));
    addTri(m, A, C, D, glm::vec3(1, 0, 0),
           glm::vec2(0, 0), glm::vec2(d * UV, hb * UV), glm::vec2(d * UV, 0));
    addTri(m, A, C, B, glm::vec3(-1, 0, 0),
           glm::vec2(0, 0), glm::vec2(d * UV, hb * UV), glm::vec2(0, h * UV));
    addTri(m, A, D, C, glm::vec3(-1, 0, 0),
           glm::vec2(0, 0), glm::vec2(d * UV, 0), glm::vec2(d * UV, hb * UV));
    m->upload();
    return m;
}

// ===============================================================
//  球门后网：xOy 平面上的等腰梯形（顶部窄、底部宽，与侧网外撒对应）
//  直接建成竖直面（法向 ±z），节点平移到球门正后方即可
// ===============================================================
Mesh* makeBackNet(float wTop, float wBottom, float h)
{
    Mesh* m = new Mesh();
    glm::vec3 A(-wTop / 2, h / 2, 0), B(wTop / 2, h / 2, 0);        // 顶边
    glm::vec3 C(wBottom / 2, -h / 2, 0), D(-wBottom / 2, -h / 2, 0); // 底边
    glm::vec3 n(0, 0, 1);
    addTri(m, A, B, C, n, glm::vec2(0, h), glm::vec2(wTop, h), glm::vec2(wBottom, 0));
    addTri(m, A, C, D, n, glm::vec2(0, h), glm::vec2(wBottom, 0), glm::vec2(0, 0));
    addTri(m, A, C, B, -n, glm::vec2(0, h), glm::vec2(wBottom, 0), glm::vec2(wTop, h));
    addTri(m, A, D, C, -n, glm::vec2(0, h), glm::vec2(0, 0), glm::vec2(wBottom, 0));
    m->upload();
    return m;
}

// ===============================================================
//  纹理：直接用 CPU 端生成的像素创建，不读图片文件
// ===============================================================
GLuint createTexture(int w, int h, const unsigned char* rgba, bool repeat)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// 从 BMP 文件加载纹理（只支持 24/32 位非压缩格式），文件不存在或格式不对返回 0。
// 为接入外部图片素材准备的通道：把找来的 jpg/png 转成 BMP 放进 textures/ 文件夹，
// 程序启动时优先读文件，读不到再回退到程序生成的纹理。
// 注意：BMP 自底向上存储，第一行是图片底边——这正好和 GL 的 v=0 在下一致，
// 直接按存储顺序拷贝，贴出来就是正的
GLuint loadBMPTexture(const char* path, bool repeat)
{
    FILE* fp = fopen(path, "rb");
    if (!fp) return 0;

    unsigned char hdr[54];
    if (fread(hdr, 1, 54, fp) != 54 || hdr[0] != 'B' || hdr[1] != 'M')
    {
        fclose(fp);
        return 0;
    }
    int dataOffset = *(int*)&hdr[10];
    int w = *(int*)&hdr[18];
    int h = *(int*)&hdr[22];
    short bpp = *(short*)&hdr[28];
    int compression = *(int*)&hdr[30];
    if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32) || compression != 0)
    {
        fclose(fp);
        printf("texture %s: unsupported BMP format (bpp=%d compression=%d)\n", path, bpp, compression);
        fclose(fp);
        return 0;
    }

    int rowSize = ((w * (bpp / 8) + 3) / 4) * 4;   // 行按 4 字节对齐
    std::vector<unsigned char> rgba((size_t)w * h * 4);
    std::vector<unsigned char> row(rowSize);
    fseek(fp, dataOffset, SEEK_SET);
    for (int yy = 0; yy < h; yy++)
    {
        if (fread(row.data(), 1, rowSize, fp) != (size_t)rowSize)
        {
            fclose(fp);
            return 0;
        }
        int y = h - 1 - yy;                        // 翻到 GL 的行序（v=0 在图片底边）
        for (int x = 0; x < w; x++)
        {
            const unsigned char* s = &row[x * (bpp / 8)];
            unsigned char* d = &rgba[((size_t)y * w + x) * 4];
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; // BGR → RGB
            d[3] = (bpp == 32) ? s[3] : 255;
        }
    }
    fclose(fp);
    printf("texture %s: loaded %dx%d from file\n", path, w, h);
    return createTexture(w, h, rgba.data(), repeat);
}

// 草坪：深浅两色条纹 + 细密噪声 + 缓慢的明暗起伏，模拟真实草坪的割草痕迹
GLuint makeGrassTexture(int size)
{
    std::vector<unsigned char> pix(size * size * 4);
    int band = size / 4;
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            bool dark = ((x / band) % 2) == 0;
            // 两层不同频率的伪随机噪声：一层模拟草叶的细碎质感，
            // 一层让条纹之间过渡不那么死板
            float n1 = (float)((x * 7 + y * 13) % 11) / 11.0f - 0.5f;
            float n2 = (float)((x * 31 + y * 17) % 7) / 7.0f - 0.5f;
            float wob = sinf((float)y / (float)size * 6.2831853f * 2.0f) * 0.02f;
            float g = (dark ? 0.47f : 0.35f) + n1 * 0.07f + n2 * 0.05f + wob;
            unsigned char* p = &pix[(y * size + x) * 4];
            p[0] = (unsigned char)(26 + n1 * 30);             // r
            p[1] = (unsigned char)(glm::clamp(g, 0.2f, 0.6f) * 255);   // g
            p[2] = (unsigned char)(38 + n2 * 30);             // b
            p[3] = 255;
        }
    }
    return createTexture(size, size, pix.data(), true);
}

// 足球：标准的“黑五边形 + 白六边形”皮块。
// 原理：足球就是截角二十面体——把二十面体的每条边三等分，
// 每个三角形面的角上 1/3 小三角属于该顶点处的黑色五边形，
// 面中央剩下的是白色六边形。逐纹素求出球面方向落在哪个面、
// 重心坐标最大值是否超过 2/3，就能精确画出 12 块五边形。
GLuint makeBallTexture(int size)
{
    int h = size / 2;
    std::vector<unsigned char> pix(size * h * 4);

    // 二十面体 12 个顶点（黄金比例）
    const float gr = (1.0f + sqrtf(5.0f)) * 0.5f;
    glm::vec3 V[12] = {
        glm::vec3(-1,  gr, 0), glm::vec3(1,  gr, 0), glm::vec3(-1, -gr, 0), glm::vec3(1, -gr, 0),
        glm::vec3(0, -1,  gr), glm::vec3(0,  1, gr), glm::vec3(0, -1, -gr), glm::vec3(0,  1, -gr),
        glm::vec3( gr, 0, -1), glm::vec3(gr, 0,  1), glm::vec3(-gr, 0, -1), glm::vec3(-gr, 0, 1)
    };
    for (int i = 0; i < 12; i++) V[i] = glm::normalize(V[i]);

    // 绕 x 轴整体转一下，让北极正好对准一个顶点：
    // 两极各是一块完整的黑色五边形，画面上更好看
    float th = atan2f(gr, 1.0f);
    for (int i = 0; i < 12; i++)
    {
        glm::vec3 v = V[i];
        V[i] = glm::vec3(v.x, v.y * cosf(th) + v.z * sinf(th), -v.y * sinf(th) + v.z * cosf(th));
    }

    // 二十面体的 20 个三角形面
    static const int F[20][3] = {
        {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},
        {1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
        {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},
        {4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}
    };

    for (int y = 0; y < h; y++)
    {
        for (int x = 0; x < size; x++)
        {
            // 等距柱状投影方向（与 makeSphere 的 UV 约定一致）
            float vv = (y + 0.5f) / h;
            float phi = (1.0f - vv) * (float)M_PI;      // 与北极的夹角
            float p = (x + 0.5f) / size * 2.0f * (float)M_PI;
            glm::vec3 dir(sinf(phi) * cosf(p), cosf(phi), sinf(phi) * sinf(p));

            // 找到包含该方向的二十面体面：射线与面平面求交，
            // 交点的重心坐标全部非负说明方向落在该面的立体角内
            //（注意不能直接拿单位方向向量算重心坐标，它不在面平面上，
            //  投影畸变会把五边形切出楔形裂缝）
            float maxBary = -1.0f, bestNd = 0.0f;
            for (int f = 0; f < 20; f++)
            {
                glm::vec3 A = V[F[f][0]], B = V[F[f][1]], C = V[F[f][2]];
                glm::vec3 n = glm::cross(B - A, C - A);      // 未归一化，模长 = 2*面积
                float nd = glm::dot(n, dir);
                if (nd <= 0.0f) continue;                    // 背对着的面
                float tt = glm::dot(n, A) / nd;              // 射线 origin+t*dir 与平面 n·x=n·A
                glm::vec3 P = dir * tt;                      // 交点
                glm::vec3 v0 = B - A, v1 = C - A, v2 = P - A;
                float d00 = glm::dot(v0, v0), d01 = glm::dot(v0, v1);
                float d11 = glm::dot(v1, v1), d20 = glm::dot(v2, v0), d21 = glm::dot(v2, v1);
                float den = d00 * d11 - d01 * d01;
                float beta  = (d11 * d20 - d01 * d21) / den;
                float gamma = (d00 * d21 - d01 * d20) / den;
                float alpha = 1.0f - beta - gamma;
                if (alpha > -1e-4f && beta > -1e-4f && gamma > -1e-4f && nd > bestNd)
                {
                    bestNd = nd;
                    maxBary = glm::max(alpha, glm::max(beta, gamma));
                }
            }

            unsigned char* q = &pix[(y * size + x) * 4];
            if (maxBary > 2.0f / 3.0f + 0.015f)           // 角上 1/3：黑色五边形
            {
                q[0] = 30; q[1] = 32; q[2] = 36;
            }
            else if (maxBary > 2.0f / 3.0f - 0.015f)      // 皮块接缝：深灰细线
            {
                q[0] = 128; q[1] = 130; q[2] = 134;
            }
            else                                          // 面中央：白色六边形
            {
                q[0] = 242; q[1] = 242; q[2] = 236;
            }
            q[3] = 255;
        }
    }
    return createTexture(size, h, pix.data(), true);
}

// ===============================================================
//  一体式塑料看台座椅：把底座/座板/前唇/靠背/侧颊合并成一个 Mesh
//  局部原点在座椅底面中心，朝本地 -z（面向球场），靠背在 +z 一侧
//  合并后每把椅子只占 1 次绘制调用（原来 3 个节点，全场多出 3000 次绘制）
// ===============================================================
static void appendBoxXf(Mesh* m, const glm::vec3& size, const glm::mat4& xf)
{
    float x = size.x * 0.5f, y = size.y * 0.5f, z = size.z * 0.5f;
    glm::mat3 R(xf);
    auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 n) {
        glm::vec3 nn = glm::normalize(R * n);
        glm::vec3 A(xf * glm::vec4(a, 1.0f));
        glm::vec3 B(xf * glm::vec4(b, 1.0f));
        glm::vec3 C(xf * glm::vec4(c, 1.0f));
        glm::vec3 D(xf * glm::vec4(d, 1.0f));
        addTri(m, A, B, C, nn, glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1));
        addTri(m, A, C, D, nn, glm::vec2(0, 0), glm::vec2(1, 1), glm::vec2(0, 1));
    };
    // 与 makeBox 相同的六个面、相同绕序（法向朝外）
    quad(glm::vec3(-x,  y,  z), glm::vec3( x,  y,  z), glm::vec3( x,  y, -z), glm::vec3(-x,  y, -z), glm::vec3(0, 1, 0));
    quad(glm::vec3(-x, -y,  z), glm::vec3(-x, -y, -z), glm::vec3( x, -y, -z), glm::vec3( x, -y,  z), glm::vec3(0, -1, 0));
    quad(glm::vec3(-x, -y,  z), glm::vec3( x, -y,  z), glm::vec3( x,  y,  z), glm::vec3(-x,  y,  z), glm::vec3(0, 0, 1));
    quad(glm::vec3( x, -y, -z), glm::vec3(-x, -y, -z), glm::vec3(-x,  y, -z), glm::vec3( x,  y, -z), glm::vec3(0, 0, -1));
    quad(glm::vec3( x, -y,  z), glm::vec3( x, -y, -z), glm::vec3( x,  y, -z), glm::vec3( x,  y,  z), glm::vec3(1, 0, 0));
    quad(glm::vec3(-x, -y, -z), glm::vec3(-x, -y,  z), glm::vec3(-x,  y,  z), glm::vec3(-x,  y, -z), glm::vec3(-1, 0, 0));
}

Mesh* makeStadiumSeat(float w)
{
    Mesh* m = new Mesh();
    float hw = w * 0.5f;

    // 底座：埋在台阶里的立柱式安装座
    appendBoxXf(m, glm::vec3(w * 0.46f, 0.26f, 0.24f), glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.13f, 0.02f)));
    // 座板：前端微微下倾，坐着不硌腿
    glm::mat4 panXf = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.285f, -0.02f))
                    * glm::rotate(glm::mat4(1.0f), glm::radians(-6.0f), glm::vec3(1, 0, 0));
    appendBoxXf(m, glm::vec3(w, 0.065f, 0.44f), panXf);
    // 前唇：座板前缘向下翻出的圆润包边（用薄盒子近似）
    glm::mat4 lipXf = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.262f, -0.226f))
                    * glm::rotate(glm::mat4(1.0f), glm::radians(-6.0f), glm::vec3(1, 0, 0));
    appendBoxXf(m, glm::vec3(w * 0.94f, 0.055f, 0.07f), lipXf);
    // 靠背：向后仰 13 度，上沿略窄一点更有塑料壳体味
    glm::mat4 backXf = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.525f, 0.195f))
                     * glm::rotate(glm::mat4(1.0f), glm::radians(13.0f), glm::vec3(1, 0, 0));
    appendBoxXf(m, glm::vec3(w, 0.44f, 0.06f), backXf);
    // 两侧颊板：把座板和靠背连成一体壳体
    appendBoxXf(m, glm::vec3(0.045f, 0.30f, 0.28f),
                glm::translate(glm::mat4(1.0f), glm::vec3( hw - 0.0225f, 0.365f, 0.06f)));
    appendBoxXf(m, glm::vec3(0.045f, 0.30f, 0.28f),
                glm::translate(glm::mat4(1.0f), glm::vec3(-(hw - 0.0225f), 0.365f, 0.06f)));

    m->upload();
    return m;
}

// ===============================================================
//  程序化卡通纹理用的小工具（固定种子，保证每次运行画面一致）
// ===============================================================
struct TexRng
{
    unsigned int s;
    explicit TexRng(unsigned int seed) : s(seed) {}
    float next()
    {
        s = s * 1664525u + 1013904223u;
        return (float)((s >> 8) & 0xFFFFFFu) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};

// 画一个带软边的旋转“叶团/色斑”（点在画布外时环绕到对边，保证平铺无缝）
// pointy：超椭圆指数，1.0 是椭圆，1.5~1.8 两头略尖更像叶片，2.5+ 更圆润
static void paintBlob(std::vector<unsigned char>& pix, int size,
                      float cx, float cy, float rx, float ry, float angRad,
                      float cr, float cg, float cb, float alpha, float pointy)
{
    float ca = cosf(angRad), sa = sinf(angRad);
    int x0 = (int)floorf(cx - rx - 2.0f), x1 = (int)ceilf(cx + rx + 2.0f);
    int y0 = (int)floorf(cy - ry - 2.0f), y1 = (int)ceilf(cy + ry + 2.0f);
    for (int oy = y0; oy <= y1; oy++)
    {
        for (int ox = x0; ox <= x1; ox++)
        {
            float dx = ox - cx, dy = oy - cy;
            float u = ( dx * ca + dy * sa) / rx;
            float v = (-dx * sa + dy * ca) / ry;
            float d = powf(fabsf(u), pointy) + powf(fabsf(v), pointy);
            if (d >= 1.0f) continue;
            float a = alpha * fminf((1.0f - d) * rx * 0.55f, 1.0f);
            if (a <= 0.0f) continue;
            int px = ((ox % size) + size) % size;
            int py = ((oy % size) + size) % size;
            unsigned char* p = &pix[((size_t)py * size + px) * 4];
            p[0] = (unsigned char)(p[0] + (cr - p[0]) * a);
            p[1] = (unsigned char)(p[1] + (cg - p[1]) * a);
            p[2] = (unsigned char)(p[2] + (cb - p[2]) * a);
            p[3] = 255;
        }
    }
}

static float hash01(int x, int y)
{
    unsigned int h = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h >> 8) & 0xFFFFu) / 65535.0f;
}

// ===============================================================
//  卡通树冠纹理：深绿底 + 三层叶团（暗部 → 中间色 → 亮部）
//  观感是“一团团卡通树叶”，不是照片树叶图集贴球壳出来的波点
// ===============================================================
GLuint makeFoliageTexture(int size)
{
    std::vector<unsigned char> pix((size_t)size * size * 4);
    TexRng rng(20260928u);

    // 底色：带一点噪声的深绿
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            unsigned char* p = &pix[((size_t)y * size + x) * 4];
            float n = hash01(x, y) - 0.5f;
            p[0] = (unsigned char)(26 + n * 14);
            p[1] = (unsigned char)(68 + n * 20);
            p[2] = (unsigned char)(32 + n * 12);
            p[3] = 255;
        }
    }

    const float dark[4][3] = { {20, 60, 28}, {26, 70, 32}, {32, 80, 36}, {24, 66, 38} };
    const float mid[4][3]  = { {42, 104, 44}, {50, 116, 48}, {58, 128, 50}, {46, 112, 54} };
    const float lite[4][3] = { {80, 152, 60}, {98, 168, 66}, {114, 180, 74}, {88, 160, 72} };
    const float k = size / 256.0f;

    // 第一层：暗部大斑块
    for (int i = 0; i < 150; i++)
    {
        int c = (int)rng.range(0.0f, 4.0f) % 4;
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(12.0f, 26.0f) * k, ry = rng.range(7.0f, 14.0f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(0.0f, 3.14159f),
                  dark[c][0], dark[c][1], dark[c][2], 0.85f, 1.7f);
    }
    // 第二层：中间色叶团（两头略尖，更像一簇叶子）
    for (int i = 0; i < 210; i++)
    {
        int c = (int)rng.range(0.0f, 3.999f);
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(7.0f, 17.0f) * k, ry = rng.range(3.5f, 7.5f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(0.0f, 3.14159f),
                  mid[c][0], mid[c][1], mid[c][2], 0.82f, 1.5f);
    }
    // 第三层：亮部小叶片，受光的叶尖
    for (int i = 0; i < 110; i++)
    {
        int c = (int)rng.range(0.0f, 3.999f);
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(4.0f, 10.0f) * k, ry = rng.range(2.0f, 4.5f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(-0.6f, 0.6f) + rng.range(0, 1) * 1.57f,
                  lite[c][0], lite[c][1], lite[c][2], 0.72f, 1.5f);
    }
    return createTexture(size, size, pix.data(), true);
}

// ===============================================================
//  卡通塑料座椅纹理：灰白色模压塑料
//  v=0 是座椅底部 / 靠背下沿，v=1 是靠背上沿：下暗上亮 + 上沿高光带 +
//  两道模压横筋 + 细碎塑料颗粒，乘上红/黄/蓝固有色就是三色塑料椅
// ===============================================================
GLuint makeSeatTexture(int size)
{
    std::vector<unsigned char> pix((size_t)size * size * 4);
    for (int y = 0; y < size; y++)
    {
        float v = y / (float)(size - 1);
        float tone = 0.80f + 0.19f * v;
        // 靠背上沿的圆弧高光带
        tone += 0.11f * expf(-powf((v - 0.90f) / 0.055f, 2.0f));
        // 中段柔和反光
        tone += 0.03f * expf(-powf((v - 0.52f) / 0.20f, 2.0f));
        // 两道模压横筋（暗线 + 线下微亮边）
        float g1 = expf(-powf((v - 0.30f) / 0.016f, 2.0f));
        float g2 = expf(-powf((v - 0.64f) / 0.016f, 2.0f));
        float g1h = expf(-powf((v - 0.275f) / 0.014f, 2.0f));
        float g2h = expf(-powf((v - 0.615f) / 0.014f, 2.0f));
        tone *= 1.0f - 0.24f * (g1 + g2);
        tone += 0.07f * (g1h + g2h);
        // 底边压暗（座板与靠背交接的阴影）
        if (v < 0.035f) tone *= 0.78f;
        for (int x = 0; x < size; x++)
        {
            float u = x / (float)(size - 1);
            float nx = (u - 0.5f) * 2.0f;
            float t = tone * (1.0f + 0.04f * (1.0f - nx * nx));   // 中间略亮，边缘收暗
            t += (hash01(x, y) - 0.5f) * 0.035f;                  // 塑料颗粒
            if (t < 0.5f) t = 0.5f;
            if (t > 1.0f) t = 1.0f;
            unsigned char* p = &pix[((size_t)y * size + x) * 4];
            p[0] = (unsigned char)(t * 252.0f);
            p[1] = (unsigned char)(t * 250.0f);
            p[2] = (unsigned char)(t * 255.0f);
            p[3] = 255;
        }
    }
    return createTexture(size, size, pix.data(), true);
}

// ===============================================================
//  远景草地纹理：柔和斑驳的卡通草坪（可平铺），给操场外的地面一点层次
// ===============================================================
GLuint makeLawnTexture(int size)
{
    std::vector<unsigned char> pix((size_t)size * size * 4);
    TexRng rng(77031u);
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            unsigned char* p = &pix[((size_t)y * size + x) * 4];
            float n = hash01(x, y) - 0.5f;
            p[0] = (unsigned char)(96 + n * 12);
            p[1] = (unsigned char)(128 + n * 16);
            p[2] = (unsigned char)(68 + n * 10);
            p[3] = 255;
        }
    }
    const float k = size / 256.0f;
    // 深色草斑
    for (int i = 0; i < 110; i++)
    {
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(8.0f, 22.0f) * k, ry = rng.range(5.0f, 14.0f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(0.0f, 3.14159f),
                  78, 106, 56, 0.55f, 2.6f);
    }
    // 浅色草斑
    for (int i = 0; i < 120; i++)
    {
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(6.0f, 18.0f) * k, ry = rng.range(4.0f, 11.0f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(0.0f, 3.14159f),
                  116, 146, 82, 0.45f, 2.6f);
    }
    // 少量偏黄的枯草斑
    for (int i = 0; i < 14; i++)
    {
        float cx = rng.range(0.0f, (float)size), cy = rng.range(0.0f, (float)size);
        float rx = rng.range(5.0f, 12.0f) * k, ry = rng.range(3.0f, 8.0f) * k;
        paintBlob(pix, size, cx, cy, rx, ry, rng.range(0.0f, 3.14159f),
                  140, 150, 92, 0.35f, 2.4f);
    }
    return createTexture(size, size, pix.data(), true);
}

// ===============================================================
//  教学楼立面纹理：一张图代表 6m×6m（两层 × 两列窗）
//  浅色墙面 + 楼层分隔线 + 白窗框 + 蓝灰玻璃（带斜向反光）
// ===============================================================
GLuint makeBuildingTexture(int size)
{
    std::vector<unsigned char> pix((size_t)size * size * 4);
    for (int y = 0; y < size; y++)
    {
        float v = y / (float)(size - 1);
        float fy = fmodf(v * 2.0f, 1.0f);          // 该楼层内部的纵向位置 0 底 → 1 顶
        for (int x = 0; x < size; x++)
        {
            float u = x / (float)(size - 1);
            float fx = fmodf(u * 2.0f, 1.0f);      // 该窗列内部的横向位置 0 左 → 1 右

            float wallN = (hash01(x, y) - 0.5f) * 0.05f;
            float r = 0.90f + wallN, g = 0.87f + wallN, b = 0.80f + wallN;

            // 楼层分隔线（勒脚）
            if (fy < 0.035f || fy > 0.965f) { r *= 0.80f; g *= 0.80f; b *= 0.78f; }

            const float wx0 = 0.16f, wx1 = 0.84f, wy0 = 0.20f, wy1 = 0.80f;
            // 白色窗框（比窗洞外扩一圈）
            if (fx > wx0 - 0.035f && fx < wx1 + 0.035f && fy > wy0 - 0.035f && fy < wy1 + 0.035f)
            {
                r = 0.95f; g = 0.94f; b = 0.90f;
                if (fy < wy0 - 0.008f) { r *= 0.86f; g *= 0.86f; b *= 0.86f; }   // 窗台阴影
            }
            // 玻璃
            if (fx > wx0 && fx < wx1 && fy > wy0 && fy < wy1)
            {
                float t = (fy - wy0) / (wy1 - wy0);          // 窗内 0 底 → 1 顶
                float rr = 0.22f + 0.22f * t, gg = 0.30f + 0.26f * t, bb = 0.40f + 0.30f * t;
                // 斜向反光带：玻璃像映着天空
                float diag = (fx - wx0) / (wx1 - wx0) + (t - 0.5f) * 0.8f;
                float gl = expf(-powf((diag - 0.36f) / 0.09f, 2.0f));
                rr += 0.22f * gl; gg += 0.24f * gl; bb += 0.24f * gl;
                // 中梃（一竖一横）
                if (fabsf(fx - 0.5f) < 0.022f || fabsf(t - 0.52f) < 0.035f)
                {
                    rr = 0.90f; gg = 0.89f; bb = 0.86f;
                }
                r = rr; g = gg; b = bb;
            }

            unsigned char* p = &pix[((size_t)y * size + x) * 4];
            p[0] = (unsigned char)(glm::clamp(r, 0.0f, 1.0f) * 255.0f);
            p[1] = (unsigned char)(glm::clamp(g, 0.0f, 1.0f) * 255.0f);
            p[2] = (unsigned char)(glm::clamp(b, 0.0f, 1.0f) * 255.0f);
            p[3] = 255;
        }
    }
    return createTexture(size, size, pix.data(), true);
}

// 球网：透明底 + 白色细网格，透明度靠着色器里的 discard 丢掉。
// 网格线占一格 1/4 宽、纯白，保证侧网从侧面看也足够醒目
GLuint makeNetTexture(int size)
{
    std::vector<unsigned char> pix(size * size * 4, 0);
    int step = size / 12;
    int line = step / 3;        // 线加粗到 1/3 格：mipmap 平均后 alpha 更高，远看不容易消失
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            if ((x % step < line) || (y % step < line))
            {
                unsigned char* p = &pix[(y * size + x) * 4];
                p[0] = p[1] = p[2] = 255;
                p[3] = 255;
            }
        }
    }
    return createTexture(size, size, pix.data(), true);
}
