#version 330 core

// 顶点着色器
layout(location = 0) in vec3 vPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vTexture;

out vec3 position;      // 世界坐标（片元着色器算光照用）
out vec3 normal;        // 世界坐标下的法向
out vec2 texCoord;

uniform mat4 model;         // 可能是普通模型矩阵，也可能是阴影矩阵
uniform mat4 view;
uniform mat4 projection;
uniform float pointSize;    // 画粒子（GL_POINTS）时的点大小，普通绘制传 1

void main()
{
    vec4 v1 = model * vec4(vPosition, 1.0);
    // 阴影矩阵会产生不同的 w，为了拿到真正的位置需要做一次透视除法
    vec4 v2 = vec4(v1.xyz / v1.w, 1.0);

    gl_Position = projection * view * v2;
    gl_PointSize = pointSize;

    position = v2.xyz;
    normal = normalize(mat3(model) * vNormal);
    texCoord = vTexture;
}
