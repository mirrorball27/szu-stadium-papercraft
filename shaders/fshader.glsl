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

out vec4 fColor;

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

void main()
{
    // ---------------- 天空渐变 ----------------
    // 一个盖住全屏的大三角形，texCoord.x 从画面底边的 -1 变到顶边的 +1
    // （顶点 NDC 的 y）。纸雕风格的天空：地平线是暖米色（和纸面衔接），
    // 越往头顶越蓝，蓝色也要掺一点灰，像印在纸上的水彩
    if (isShadow == 3) {
        float t = clamp(texCoord.x * 0.5 + 0.5, 0.0, 1.0);
        vec3 horizon = mix(fogColor, vec3(0.93, 0.90, 0.82), 0.45);   // 地平线偏暖纸色
        vec3 skyTop = mix(vec3(0.46, 0.57, 0.80), fogColor, 0.30);
        float k = smoothstep(0.30, 1.0, t);
        fColor = vec4(mix(horizon, skyTop, k), 1.0);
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
    vec3 L = normalize(light.position - position);
    vec3 V = normalize(eye_position - position);
    vec3 H = normalize(L + V);

    // 光源随距离衰减
    float dist = length(light.position - position);
    float att = 1.0 / (light.constant + light.linear * dist + light.quadratic * dist * dist);

    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), material.shininess);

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

        // 2) 纸颗粒：几层不同大小的噪声叠在一起
        //    - 细颗粒（约 1.5 厘米）：纸的纤维。远处一个像素盖住好几个颗粒，
        //      会闪烁成噪点，所以按距离淡出
        //    - 中颗粒：纸面受压不均留下的起伏
        //    - 粗颗粒：整张纸的轻微色斑
        //    细颗粒的强度给得很低：再大就会在人身上看出一圈圈的纹路
        float fade = 1.0 - smoothstep(12.0, 55.0, fogDist);
        float grain = (vnoise(position * 70.0) - 0.5) * 0.050 * fade
                    + (vnoise(position * 23.0 + vec3(5.0)) - 0.5) * 0.055 * fade
                    + (vnoise(position * 4.5 + vec3(9.0)) - 0.5) * 0.055
                    + (vnoise(position * 1.3 + vec3(11.0)) - 0.5) * 0.075;
        paper *= 1.0 + grain;

        // 平面剪纸（云）：不做光照，只让朝下的面稍微暗一点，保留一点体积感
        if (unlit == 1) {
            float up0 = clamp(normal.y * 0.5 + 0.5, 0.0, 1.0);
            vec3 flat0 = paper * (0.84 + 0.16 * up0);
            flat0 = mix(flat0, fogColor, fog);
            fColor = vec4(clamp(flat0, 0.0, 1.0), 1.0);
            return;
        }

        // 3) 光照：纸是不反光的，所以只有很弱的高光
        //    明暗交界线用 wrap 揉软：背光面不会一下子黑掉，像纸片被环境光托着
        float wrap = clamp(dot(N, L) * 0.55 + 0.45, 0.0, 1.0);
        vec3 ambient = paper * light.ambient.rgb * 0.42;
        vec3 diffuse = paper * light.diffuse.rgb * wrap * att * 0.72;
        // 来自天空的淡紫色补光：朝上的面得到的多一点
        float up = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
        vec3 fill = paper * vec3(0.80, 0.72, 0.92) * (0.06 + 0.06 * up);
        // 镜面反射项保留（作业要求的 Blinn-Phong），只是压到纸面的哑光程度
        vec3 sheen = material.specular.rgb * light.specular.rgb * spec * att * 0.10;
        vec3 lit = ambient + diffuse + fill + sheen;

        // 4) 纸边泛白：视线越贴着表面（N 和 V 越垂直），越像看到纸被剪开的毛边
        float rim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
        rim *= 1.0 - smoothstep(25.0, 90.0, fogDist) * 0.7;    // 远处减弱，免得整片发白
        lit = mix(lit, PAPER_WHITE * (0.55 + 0.45 * wrap), rim * 0.35 * (1.0 - 0.85 * uOutline));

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
        lit *= vec3(1.02, 1.00, 0.97);
        lit = lit * 0.97 + 0.03;
        float lum2 = dot(lit, vec3(0.299, 0.587, 0.114));
        lit = clamp(mix(vec3(lum2), lit, 1.22), 0.0, 1.0);   // 饱和度 +22%
        lit = clamp((lit - 0.5) * 1.10 + 0.5, 0.0, 1.0);     // 对比度 +10%（S 曲线）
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
