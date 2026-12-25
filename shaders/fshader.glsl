#version 330 core

// ---------------- 光源（与实验 3.3/3.4 的结构体一致）----------------
struct Light {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;

    vec3 position;

    float constant;
    float linear;
    float quadratic;
};

// ---------------- 材质 ----------------
struct Material {
    vec4 specular;
    float shininess;
};

in vec3 position;
in vec3 normal;
in vec2 texCoord;

uniform vec3 eye_position;      // 相机位置，算镜面反射用
uniform Light light;
uniform Material material;

uniform int isShadow;           // 0 正常绘制 / 1 画影子 / 2 粒子和 HUD / 3 天空渐变
uniform int useTexture;         // 1 表示这个物体有贴图
uniform sampler2D texture;
uniform vec4 objectColor;       // 物体固有色
uniform vec3 fogColor;          // 距离雾颜色（与天空地平线颜色同步）

// ---------------- 纸雕风格 ----------------
// paperStyle = 0：原来的写实光照；1：纸雕风格（哑光纸面 + 纸颗粒 + 纸边泛白 + 暖光）
uniform int paperStyle;
uniform float shadowStrength;   // 这个物体的影子画多深（云影很淡）
uniform int unlit;              // 1 = 平面剪纸（云），不做光照
uniform float uOutline;         // >0 时在物体轮廓处压深色剪纸割边（树冠/树干）
uniform float uTorn;            // >0 时按 Worley 噪声画"撕纸缝"（大片地面用）
uniform float uTornScale;       // 撕纸缝的分块密度（每米多少块）
uniform float uConfetti;        // >0 时表面撒彩色纸屑（看台座椅条带用）
uniform float uNoise;           // 表面噪声总开关：0 = 完全干净的卡纸（书页用）
uniform float uWhiten;          // 提白：管线末端把颜色向纸白拉（书页用，抵消整体提暖提饱和的黄移）

// ---------------- M3 阴影贴图 ----------------
uniform sampler2D shadowMap;        // 光源视角的深度图（2048²，单元 1）
uniform mat4 lightSpaceMat;         // 光源 view * projection
uniform int enableShadowMap;        // 渲染进离屏 G-buffer 时 = 1

layout(location = 0) out vec4 fColor;
layout(location = 1) out vec4 normalOut;   // 世界法线（后处理 Sobel 描边用）

// 卡纸的本色：偏暖的米白。所有颜色都当作"印在这张纸上的墨色"
const vec3 PAPER_WHITE = vec3(0.972, 0.945, 0.890);

// ---------------- 噪声：用来生成纸的颗粒 ----------------
// hash31：把一个三维坐标打乱成 0~1 的随机数
float hash31(vec3 p)
{
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// vnoise：值噪声。整数格点各有一个随机数，格点之间用平滑插值连起来，
// 这样得到的噪声是连续的，不会像逐像素随机那样变成雪花点
float vnoise(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);      // 平滑插值曲线

    float n000 = hash31(i + vec3(0, 0, 0));
    float n100 = hash31(i + vec3(1, 0, 0));
    float n010 = hash31(i + vec3(0, 1, 0));
    float n110 = hash31(i + vec3(1, 1, 0));
    float n001 = hash31(i + vec3(0, 0, 1));
    float n101 = hash31(i + vec3(1, 0, 1));
    float n011 = hash31(i + vec3(0, 1, 1));
    float n111 = hash31(i + vec3(1, 1, 1));

    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    float nxy0 = mix(nx00, nx10, u.y);
    float nxy1 = mix(nx01, nx11, u.y);
    return mix(nxy0, nxy1, u.z);
}

// ---------------- 撕纸缝：Worley（细胞）噪声 ----------------
// hash22：把平面坐标打乱成两个 0~1 的随机数（每个细胞里放一个随机点）
vec2 hash22(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.xx + q.yz) * q.zy);
}

// worleyEdge：算 F2 - F1（次近点距离 - 最近点距离）。
// 细胞与细胞的"边界"就在 F2-F1 接近 0 的地方，
// 拿它当撕纸的裂缝位置：每一块纸的边缘都自然连成不规则的网络
float worleyEdge(vec2 p)
{
    vec2 n = floor(p);
    vec2 f = fract(p);
    float F1 = 8.0, F2 = 8.0;
    for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++)
    {
        vec2 g = vec2(float(i), float(j));
        vec2 r = g + hash22(n + g) - f;    // 邻居细胞随机点到本像素的向量
        float d = dot(r, r);
        if (d < F1) { F2 = F1; F1 = d; }
        else if (d < F2) { F2 = d; }
    }
    return sqrt(F2) - sqrt(F1);
}

// ---------------- M3 阴影贴图采样：PCF 3×3 软边 ----------------
// 在光源深度图上取 3×3 邻域平均，0 = 全影 1 = 全光。
// 超出阴影图覆盖范围（远景桌面/天空）直接返回 1（照亮），
// 深度偏移取很小的常数（正交投影深度是线性的，0.0006 ≈ 0.13 米）
float calcShadow(vec3 P, vec3 Nn)
{
    // 法线偏移：采样点沿表面法线抬起约一个阴影纹素的世界尺寸（190m/2048 ≈ 9cm），
    // 立面/掠射面上的阴影痤疮（逐纹素明暗条纹）就此消失，影子也不脱底
    vec4 ls = lightSpaceMat * vec4(P + Nn * 0.12, 1.0);
    vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
    if (p.x < 0.002 || p.x > 0.998 || p.y < 0.002 || p.y > 0.998 || p.z > 1.0)
        return 1.0;
    const float BIAS = 0.0006;
    float sum = 0.0;
    for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++)
    {
        // 采样间距放宽到 2.2 格：接触影边缘要明显糊开（纸模照片的影子本来就软）
        float d = texture(shadowMap, p.xy + vec2(float(i), float(j)) * (0.7 / 2048.0)).r;
        sum += (p.z - BIAS > d) ? 0.0 : 1.0;
    }
    return sum / 9.0;
}

void main()
{
    // 后处理 Sobel 描边用的法线附件：天空/HUD/影子这些分支
    // 不写真实法线，给中性值（解码后是 0 向量，与任何物体面都构成剪影边）
    normalOut = vec4(0.5, 0.5, 0.5, 1.0);
    // ---------------- 天空渐变 ----------------
    // 一个盖住全屏的大三角形，texCoord.x 从画面底边的 -1 变到顶边的 +1
    // （顶点 NDC 的 y）。纸雕风格的天空：地平线是暖米色（和纸面衔接），
    // 越往头顶越蓝，蓝色也要掺一点灰，像印在纸上的水彩
    if (isShadow == 3) {
        // 绘本构图背景：整片干净暖蓝（与雾色完全一致），
        // 书像摆在摄影棚背景纸前，没有任何地平线
        fColor = vec4(fogColor, 1.0);
        return;
    }

    // 粒子 / 屏幕数字（HUD）遍：不做光照，颜色借 normal 传过来，
    // 透明度放在 texCoord.x 里传过来
    if (isShadow == 2) {
        fColor = vec4(normal, texCoord.x);
        return;
    }

    // 取得物体表面的颜色：有贴图就乘上纹理，没有就用固有色
    vec4 texColor = vec4(1.0);
    if (useTexture == 1) {
        texColor = texture2D(texture, texCoord);
        // 球网这类纹理用透明度挖洞，透明像素直接丢弃。
        // 阈值不能太高：侧网从正面看会被压成很窄的条，
        // mipmap 平均后整片 alpha 只剩 0.2 左右，阈值过高整片网会凭空消失
        if (texColor.a < 0.15) discard;
    }

    // 画影子时不用算光照，直接输出半透明色
    if (isShadow == 1) {
        // 纸雕风格：影子是"纸片压在纸面上"的淡紫灰色（避免发死的灰黑）
        // 写实风格：原来的半透明深灰（带一点偏蓝，接近真实投影）
        fColor = (paperStyle == 1) ? vec4(0.46, 0.32, 0.42, 0.34 * shadowStrength)
                                   : vec4(0.03, 0.03, 0.06, 0.22);
        return;
    }

    vec3 albedo = texColor.rgb * objectColor.rgb;

    vec3 N = normalize(normal);
    normalOut = vec4(N * 0.5 + 0.5, 1.0);   // 后处理 Sobel 描边要读世界法线
    vec3 L = normalize(light.position - position);
    vec3 V = normalize(eye_position - position);
    vec3 H = normalize(L + V);

    // 光源随距离衰减
    float dist = length(light.position - position);
    float att = 1.0 / (light.constant + light.linear * dist + light.quadratic * dist * dist);

    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), material.shininess);

    // M3：阴影因子（0 全影 ~ 1 全光），离屏渲染时才启用
    float sh = (enableShadowMap == 1) ? calcShadow(position, N) : 1.0;

    // 距离雾：只在很远处才明显（雾色取地平线颜色，地面和天空自然衔接）
    float fogDist = length(eye_position - position);
    float fog = clamp((fogDist - 90.0) / 190.0, 0.0, 0.38);

    // ===============================================================
    //  纸雕风格
    // ===============================================================
    if (paperStyle == 1)
    {
        // 1) 印刷色：物体的颜色当作印在卡纸上的墨色。
        //    掺进一点纸的本色，颜色就不会像塑料一样"闷"；
        //    墨色本身保持高饱和（0.95），配合后面的整体提饱和
        float lum = dot(albedo, vec3(0.299, 0.587, 0.114));
        vec3 ink = mix(vec3(lum), albedo, 0.95);
        vec3 paper = mix(PAPER_WHITE, ink, 0.86);

        // 2) 纸颗粒：几层不同大小的噪声叠在一起（幅度压低，保持卡纸的干净）
        //    - 细颗粒（约 1.5 厘米）：纸的纤维。远处一个像素盖住好几个颗粒，
        //      会闪烁成噪点，所以按距离淡出
        //    - 中颗粒：纸面受压不均留下的起伏
        //    - 粗颗粒：整张纸的轻微色斑
        // 细颗粒必须在 20m 内淡完：70 周期/米的噪声在 40m 外每格只剩
        // 2~3 像素，摩尔纹会在立面上干涉成规则的锯齿行（实测踩坑）
        float fade = 1.0 - smoothstep(6.0, 20.0, fogDist);
        float grain = ((vnoise(position * 70.0) - 0.5) * 0.030 * fade
                    + (vnoise(position * 23.0 + vec3(5.0)) - 0.5) * 0.032 * fade
                    + (vnoise(position * 4.5 + vec3(9.0)) - 0.5) * 0.038
                    + (vnoise(position * 1.3 + vec3(11.0)) - 0.5) * 0.055) * uNoise;
        paper *= 1.0 + grain;

        // 2.1) 水彩斑驳：只留很淡的一层（约 2 米一片的明暗起伏），
        //      大面积地面有一点手绘的不均匀感，小物体上完全干净——
        //      斑驳一重就会像"发霉"
        float wc1 = vnoise(position * 0.55 + vec3(2.7));
        float wc2 = vnoise(position * 1.9 + vec3(7.3));
        paper *= 1.0 + (wc1 - 0.5) * 0.05 * uNoise;
        paper *= mix(vec3(1.02, 1.00, 0.97), vec3(0.98, 1.00, 1.02), wc2 * uNoise);

        // 2.3) 马克笔色块：低频值噪声量化成 3 档——档内纯平、档间跳变，
        //      跑道/台阶/看台出现"一笔一个色"的马克笔感而不是光滑渐变。
        //      幅度 ±5%：大色块允许极轻微明暗差，重了就像发霉
        float fade2 = 1.0 - smoothstep(20.0, 70.0, fogDist);
        float blk  = vnoise(position * 0.35 + vec3(13.1));
        float blkQ = floor(blk * 3.0) * 0.5 - 1.0;            // -1 / 0 / +1
        paper *= 1.0 + blkQ * 0.05 * fade2 * uNoise;

        // 2.4) 彩色纸屑：看台色块上撒的小座椅/观众点缀。
        //      世界坐标切成约 0.4 米一格，每格掷骰子：约六成格子有纸屑，
        //      颜色从 5 色粉彩色板里抽（米白/鹅黄/天蓝/橘红/草绿），
        //      圆点在格内随机略偏，网格轴随面法线选——顶面用 xz、
        //      侧面用 yz 或 xy，保证任何朝向的条带上都是圆点而不是条纹
        if (uConfetti > 0.001) {
            vec3 cp = position / 0.22;
            vec3 cell = floor(cp);
            float h1 = hash31(cell + vec3(17.0, 5.0, 9.0));
            if (h1 < 0.50 * uConfetti) {
                float h2 = hash31(cell + vec3(53.1, 91.7, 11.3));
                vec3 pal[5] = vec3[5](
                    vec3(0.98, 0.95, 0.89),   // 米白
                    vec3(0.97, 0.83, 0.44),   // 鹅黄
                    vec3(0.60, 0.76, 0.92),   // 天蓝
                    vec3(0.93, 0.62, 0.55),   // 橘红
                    vec3(0.66, 0.85, 0.68));  // 草绿
                vec3 dotC = pal[int(h2 * 4.99)];
                vec2 off = vec2(hash31(cell + vec3(3.1, 7.7, 2.2)),
                                hash31(cell + vec3(9.3, 1.1, 6.6))) - 0.5;
                vec3 an = abs(N);
                vec2 f2 = (an.y >= an.x && an.y >= an.z) ? fract(cp.xz)
                        : (an.x >= an.z)                 ? fract(cp.yz)
                                                         : fract(cp.xy);
                f2 -= 0.5 + off * 0.3;
                float m = smoothstep(0.075, 0.045, dot(f2, f2));
                paper = mix(paper, dotC * (0.90 + 0.20 * h2), m);
            }
        }

        // 2.2) 割纸棱线：纸板剪出来的边不会是笔直完美的——
        //      在几何棱边处（法线发生突变的地方，用屏幕空间导数检测）
        //      压一条深色割线，盒子、纸板、屋顶立刻有“手工剪纸”的感觉。
        //      平面内部导数接近 0，不会误伤；曲面只有轮廓处会压深，
        //      正好像远处剪纸的深色边
        float nDx = length(dFdx(normal));
        float nDy = length(dFdy(normal));
        float crease = smoothstep(0.20, 0.55, nDx + nDy)
                     * (1.0 - smoothstep(50.0, 150.0, fogDist) * 0.55)
                     * smoothstep(0.06, 0.30, abs(dot(N, V)));   // 掠射角淡出：导数逐像素振荡会把割线抖成锯齿
        vec3 cutCol = vec3(0.36, 0.32, 0.27);          // 深色割纸线（暖灰褐）

        // 2.5) 撕纸条边缘：白线是贴在跑道/草坪上的纸带。纸带网格的
        //      uv.x 是横截面参数（0=一条长边 1=另一条长边），uv.y 是
        //      沿条方向的弧长（米）。纸条保持完整不断，只把两条长边
        //      撕成波浪毛边：低频波定起伏、中频撕齿、高频纤维毛刺，
        //      两条边各自独立波形（相位错开）
        if (uTorn > 0.001) {
            float along = texCoord.y;
            float side = (texCoord.x < 0.5) ? 0.0 : 23.7;
            float w1 = vnoise(vec3(along * 0.8 + side, 3.7, 0.0));
            float w2 = vnoise(vec3(along * 5.0 + side, 9.1, 0.0));
            float w3 = vnoise(vec3(along * 22.0 + side, 5.3, 0.0));
            float eat = uTorn * (0.25 + 0.45 * w1) * (0.55 + 0.45 * w2 + 0.20 * w3);
            float dEdge = min(texCoord.x, 1.0 - texCoord.x);
            if (dEdge < eat) discard;
        }

        // 平面剪纸（云/树卡）：不做完整光照，但保留两组明暗——
        //   ① 朝上/朝下：顶面比底面亮一点
        //   ② 朝光/背光：折纸的各片折面朝向不同，亮度略有差别，
        //      这是"立体贺卡"的关键：折过之后每个面都是一整块干净的色，
        //      靠面与面之间的明暗差读出立体，不做渐变
        if (unlit == 1) {
            float up0 = clamp(normal.y * 0.5 + 0.5, 0.0, 1.0);
            float fold = clamp(dot(N, L) * 0.5 + 0.5, 0.0, 1.0);
            vec3 flat0 = paper * (0.82 + 0.14 * up0) * (0.86 + 0.16 * fold);
            // 统一光照响应：平涂纸片也吃到同一盏灯——环境光 + 方向光 +
            // 投影（sh/att 在上面已算好），只是幅度比 lit 物体轻一档，
            // 保住"整块平涂色"的剪纸感；归一化系数 1.43 让默认自然白光下
            // 顶面 ≈ 0.96，和旧版平涂亮度一致。换光照档位（1/3 键）时
            // 颜色/明暗跟着变，被影子扫过时和 lit 物体一起压暗
            float wrapU = clamp(dot(N, L) * 0.50 + 0.50, 0.0, 1.0);
            vec3 respU = light.ambient.rgb * 0.60 + light.diffuse.rgb * wrapU * att * 0.40;
            respU *= mix(0.34, 1.0, sh);                 // 影子加深：与 lit 物体同样的深浅响应
            flat0 *= respU * 1.43;
            float lum0 = dot(flat0, vec3(0.299, 0.587, 0.114));
            flat0 = clamp(mix(vec3(lum0), flat0, 1.38), 0.0, 1.0);   // 印刷色更艳
            flat0 = clamp((flat0 - 0.5) * 1.13 + 0.5, 0.0, 1.0);     // 纸片明暗更脆
            flat0 = mix(flat0, cutCol, crease * 0.50);               // 棱边割线
            flat0 = mix(flat0, fogColor, fog);
            fColor = vec4(clamp(flat0, 0.0, 1.0), 1.0);
            return;
        }

        // 3) 光照：纸完全不反光（哑光 Specular=0），只有漫反射和环境光
        //    明暗交界线用 wrap 揉软：背光面不会一下子黑掉，像纸片被环境光托着。
        //    环境光占比加大（0.56）、漫反射占比减小（0.64）、wrap 斜率放缓：
        //    和 unlit 纸片的响应幅度互相靠近，整个场景明暗统一
        float wrap = clamp(dot(N, L) * 0.50 + 0.50, 0.0, 1.0);
        vec3 ambient = paper * light.ambient.rgb * 0.56;
        vec3 diffuse = paper * light.diffuse.rgb * wrap * att * 0.64;
        // 来自天空的淡紫色补光：朝上的面得到的多一点
        float up = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 fill = paper * vec3(0.80, 0.72, 0.92) * (0.10 + 0.08 * up);

        // 3.1) M3 阴影：浅暖灰柔和接触影。
        //      影内不做死黑死灰：漫反射保留七成，只向暖灰
        //      （纸芯透出的暖色）轻压一档，边缘由 PCF 大间距揉成软过渡
        float shSoft = mix(0.26, 1.0, sh);
        vec3 lit = ambient + fill + diffuse * shSoft;
        lit *= mix(vec3(0.78, 0.71, 0.65), vec3(1.0), shSoft);

        // 4) 纸芯边：只在几何棱角（法线突变处）露出一条干净的白色纸芯线，
        //    像卡纸折痕/剪裁边。不做视线掠射泛白——弧面（手臂、球）一掠射
        //    就整片发白，加上噪声就成了"霉斑"
        float tornBand = smoothstep(0.25, 0.50, crease);

        // 4.5) 剪纸割边：树冠、树干这类要"剪纸感"的物体，轮廓一圈压深色，
        //      像剪纸作品里垫在底下的深色纸边（参考剪纸树林的效果图）
        if (uOutline > 0.001) {
            // 剪纸割边（着色器版，用于树干/灌木这类小物体）：
            // 轮廓处压一圈深色割线；树冠的割边用几何底纸（叶影）实现
            float rimO = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 1.5);
            lit = mix(lit, vec3(0.12, 0.16, 0.10),
                      smoothstep(0.25, 0.70, rimO) * uOutline);
        }

        // 5) 整体提亮、偏暖一点，再提饱和、提对比：
        //    印刷色更鲜艳，纸片明暗更"脆"，像剪纸照片而不是蒙了灰的渲染图
        lit *= vec3(1.03, 1.01, 0.98);
        lit = lit * 0.94 + 0.06;
        float lum2 = dot(lit, vec3(0.299, 0.587, 0.114));
        lit = clamp(mix(vec3(lum2), lit, 1.32), 0.0, 1.0);   // 饱和度 +32%
        lit = clamp((lit - 0.5) * 1.13 + 0.5, 0.0, 1.0);     // 对比度 +13%（S 曲线）
        // 5.1) 纸芯白边：干净的一条白线（卡纸剪裁边），不再加纤维噪声
        lit = mix(lit, PAPER_WHITE, tornBand * 0.60);
        lit = mix(lit, cutCol, crease * 0.32);               // 棱线正中一条拼接缝割线
        lit = mix(lit, PAPER_WHITE, clamp(uWhiten, 0.0, 1.0)); // 书页提白：回到干净纸色
        lit = mix(lit, fogColor, fog);
        fColor = vec4(clamp(lit, 0.0, 1.0), 1.0);
        return;
    }

    // ===============================================================
    //  写实风格（原来的光照）
    // ===============================================================

    // 大气雾化：只在很远处才明显，给地平线一点空气感；
    // 阈值要高，否则默认的高机位俯瞰整场都会发灰。
    // 雾色取天空色，切换光照颜色时地平线和天空自然衔接
    float fogReal = clamp((fogDist - 95.0) / 200.0, 0.0, 0.60);
    vec3 ambient = albedo * light.ambient.rgb * 0.55;
    vec3 diffuse = albedo * light.diffuse.rgb * diff * att;
    vec3 specular = material.specular.rgb * light.specular.rgb * spec * att;

    vec3 lit = ambient + diffuse + specular;
    lit = mix(lit, fogColor, fogReal);

    fColor = vec4(lit, 1.0);
}
