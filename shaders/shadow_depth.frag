#version 330 core

// ===============================================================
//  M3 阴影贴图：光源深度 pass 的片元着色器（配套 vshader.glsl）
//  只输出深度：场景所有 castShadow 的物体从光源视角渲进一张
//  2048² 的深度图，主 pass 里 PCF 采样算软阴影。
//  顶点着色器复用 vshader.glsl（view/projection 槽位放光源矩阵）。
// ===============================================================

uniform int useTexture;        // drawNode 每节点设置：1 = 有贴图
uniform sampler2D texture;     // drawNode 绑在纹理单元 0

in vec2 texCoord;

void main()
{
    // 剪纸卡（观众/云）的贴图带 alpha 剪影：透明部分不投影，
    // 否则整张矩形卡都会在地面投出一个方形影
    if (useTexture == 1) {
        vec4 c = texture2D(texture, texCoord);
        if (c.a < 0.35) discard;
    }
    // 其余只写深度，无颜色输出
}
