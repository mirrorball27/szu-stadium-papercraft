#version 330 core

// ===============================================================
//  M3 后处理 pass：把离屏 G-buffer（颜色 + 世界法线 + 深度）
//  合成最终的“纸艺照片”。四件事：
//    1) 深度/法线 Sobel 描边——深棕/墨绿的剪纸割线，
//       物体与天空的剪影处、纸板的棱线处都会压出一条
//    2) 内侧米白切口边——贴着描边里侧的一条提亮带，
//       像卡纸剪裁后露出的白色纸芯
//    3) 纸纤维叠加（约 10~15%）——横向拉长的细纤维纹，
//       盖在整张“照片”上
//    4) 轻微暗角——四角压暗一点点（偏冷），像拍纸模的照片
// ===============================================================

in vec2 uv;
out vec4 fColor;

uniform sampler2D colorTex;    // 单元 0：场景颜色
uniform sampler2D normalTex;   // 单元 1：世界法线（n * 0.5 + 0.5）
uniform sampler2D depthTex;    // 单元 2：场景深度
uniform vec2 texel;            // 1/宽, 1/高
uniform float camNear;
uniform float camFar;

// 描边色：深棕 × 墨绿（剪纸作品垫底的深色纸边）
const vec3 OUTLINE_BROWN = vec3(0.21, 0.155, 0.095);
const vec3 OUTLINE_GREEN = vec3(0.10, 0.165, 0.115);
const vec3 PAPER_WHITE   = vec3(0.972, 0.945, 0.890);

// ---------------- 噪声：纸纤维 ----------------
float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float vnoise2(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i),               hash12(i + vec2(1, 0)), u.x),
               mix(hash12(i + vec2(0, 1)),  hash12(i + vec2(1, 1)), u.x), u.y);
}

// 透视深度 -> 视线距离（米）
float linearDepth(vec2 p)
{
    float ndc = texture(depthTex, p).r * 2.0 - 1.0;
    return 2.0 * camNear * camFar / (camFar + camNear - ndc * (camFar - camNear));
}

void main()
{
    vec3 col = texture(colorTex, uv).rgb;
    vec3 Nc  = texture(normalTex, uv).rgb * 2.0 - 1.0;
    vec2 o = texel;

    // ---------------- 1) Sobel 描边 ----------------
    // 深度：中心 + 4 邻域 + 4 对角，梯度按深度归一（近处深 1 米是棱、
    // 远处深 1 米只是斜坡），再 smoothstep 出二值的边
    float dc  = linearDepth(uv);
    float dl  = linearDepth(uv - vec2(o.x, 0.0));
    float dr  = linearDepth(uv + vec2(o.x, 0.0));
    float du  = linearDepth(uv + vec2(0.0, o.y));
    float dd  = linearDepth(uv - vec2(0.0, o.y));
    float d1  = linearDepth(uv + o);
    float d2  = linearDepth(uv - o);
    float d3  = linearDepth(uv + vec2(o.x, -o.y));
    float d4  = linearDepth(uv + vec2(-o.x, o.y));
    float gD  = abs(dl - dc) + abs(dr - dc) + abs(du - dc) + abs(dd - dc)
              + 0.7f * (abs(d1 - dc) + abs(d2 - dc) + abs(d3 - dc) + abs(d4 - dc));
    float edgeD = smoothstep(0.10, 0.24, gD / max(dc, 2.0));   // 阈值抬高：掠射面的深度量化噪声不再锯齿

    // 法线：同样的一圈邻居。天空像素法线是中性值 (0,0,0)，
    // 与物体的真实法线一比就是剪影边；纸板棱线两侧法线突变也压边
    vec3 nl = texture(normalTex, uv - vec2(o.x, 0.0)).rgb * 2.0 - 1.0;
    vec3 nr = texture(normalTex, uv + vec2(o.x, 0.0)).rgb * 2.0 - 1.0;
    vec3 nu = texture(normalTex, uv + vec2(0.0, o.y)).rgb * 2.0 - 1.0;
    vec3 nd = texture(normalTex, uv - vec2(0.0, o.y)).rgb * 2.0 - 1.0;
    vec3 gN = (nl - nr) + (nd - nu);
    float edgeN = smoothstep(0.40, 0.85, length(gN));

    float edge = clamp(edgeD + edgeN, 0.0, 1.0);
    // 凹折痕压弱：折痕两侧都是可见表面且深度连续（不是剪影）时，
    // 描边减半——掠射角下折痕边界像素交错覆盖，全强度描边会锯齿。
    // 折痕的立体感交给阴影和明暗差去读
    float validC = step(0.15, length(Nc));
    float validL = step(0.15, length(nl)), validR = step(0.15, length(nr));
    float validU = step(0.15, length(nu)), validD2 = step(0.15, length(nd));
    float anyValid = max(max(validL, validR), max(validU, validD2));
    float depthCont = 1.0 - smoothstep(0.03, 0.10, gD / max(dc, 2.0));
    float crease = validC * anyValid * depthCont;
    edge *= mix(1.0, 0.42, crease);
    // 远处描边变淡（纸上远景本来就被空气“洗淡”）
    edge *= 1.0 - 0.45 * smoothstep(60.0, 160.0, max(dc, 0.5));
    col = mix(col, mix(OUTLINE_BROWN, OUTLINE_GREEN, 0.42), edge * 0.82);

    // ---------------- 2) 内侧米白切口边 ----------------
    // 用 2 倍半径再测一遍深度边：粗边带里“本身没有压到描边”的那一圈，
    // 就是贴着割线里侧的纸芯切口；只要物体像素（法线非中性）才提亮，
    // 这样描边外侧（天空）不会长出白晕
    vec2 o2 = o * 2.0;
    float dl2 = linearDepth(uv - vec2(o2.x, 0.0));
    float dr2 = linearDepth(uv + vec2(o2.x, 0.0));
    float du2 = linearDepth(uv + vec2(0.0, o2.y));
    float dd2 = linearDepth(uv - vec2(0.0, o2.y));
    float gD2 = abs(dl2 - dc) + abs(dr2 - dc) + abs(du2 - dc) + abs(dd2 - dc);
    float edgeD2 = smoothstep(0.10, 0.24, gD2 / max(dc, 2.0));
    float inside = step(0.15, length(Nc));
    float inner = clamp(edgeD2 - edge * 1.4, 0.0, 1.0) * inside;
    col = mix(col, PAPER_WHITE, inner * 0.42);

    // ---------------- 3) 纸纤维（只叠在物体上）----------------
    // 两组横向拉长的细纤维（x 频率低、y 频率高 = 横向纹理）。
    // 只对"物体像素"生效：天空/背景像素的法线缓冲是中性值 (0,0,0)，
    // 据此生成物体掩码——背景保持纯色干净，纸的质感只属于书内建模
    float fx = gl_FragCoord.x, fy = gl_FragCoord.y;
    float fib  = vnoise2(vec2(fx * 0.35, fy * 2.6));
    float fib2 = vnoise2(vec2(fx * 1.7,  fy * 9.0) + vec2(31.7, 12.3));
    col *= mix(1.0, 1.0 + (fib - 0.5) * 0.085 + (fib2 - 0.5) * 0.055, inside);

    // ---------------- 4) 轻微暗角（只压物体）----------------
    // 与纸纤维同一份物体掩码：背景保持纯色不参与暗角，
    // 否则大面积渐变在 8 位色深下会产生色带，看起来像背景发脏
    float vig = smoothstep(0.38, 0.98, length(uv - 0.5) * 1.75);
    col *= mix(vec3(1.0), 1.0 - vig * vec3(0.10, 0.12, 0.16), inside);

    fColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
