#version 330 core

// 后处理全屏三角形：顶点直接给裁剪空间坐标，uv 顺带算出来
layout(location = 0) in vec2 vPos;

out vec2 uv;

void main()
{
    uv = vPos * 0.5 + 0.5;
    gl_Position = vec4(vPos, 0.0, 1.0);
}
