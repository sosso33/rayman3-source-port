#version 450
// port/render/vulkan/r3_fixed.vert — étape des sommets du pipeline fixe de Direct3D 8 : transformations
// (ou sommets déjà transformés), éclairage par sommet, génération et transformation des coordonnées de texture,
// brouillard par sommet.
// EN: port/render/vulkan/r3_fixed.vert — vertex stage of the Direct3D 8 fixed pipeline: transforms (or already
// transformed vertices), per-vertex lighting, texture coordinate generation and transform, per-vertex fog.
#extension GL_GOOGLE_include_directive : require
#include "r3_fixed.glsl"

layout(location = 0) in vec4 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inDiffuse;
layout(location = 3) in vec4 inSpecular;
layout(location = 4) in vec4 inTex0;
layout(location = 5) in vec4 inTex1;
layout(location = 6) in vec4 inTex2;
layout(location = 7) in vec4 inTex3;

layout(location = 0) out vec4 vDiffuse;
layout(location = 1) out vec4 vSpecular;
layout(location = 2) out vec4 vTex0;
layout(location = 3) out vec4 vTex1;
layout(location = 4) out vec4 vTex2;
layout(location = 5) out vec4 vTex3;
layout(location = 6) out float vFog;
// Position identique d'un pipeline à l'autre : les passes multiples du jeu (texture, étage suivant, carte
// d'éclairage) redessinent la même géométrie avec ZFUNC LESSEQUAL ou EQUAL ; sans « invariant », MoltenVK
// (Metal, calcul rapide) peut compiler la transformation différemment selon le pipeline et les passes se battent.
// EN: Position identical from one pipeline to another: the game's multiple passes (texture, next stage, light map)
// redraw the same geometry with ZFUNC LESSEQUAL or EQUAL; without "invariant", MoltenVK (Metal, fast math) may
// compile the transform differently depending on the pipeline and the passes fight each other.
invariant gl_Position;

// Jeu de coordonnées n, complété comme Direct3D avant une matrice de texture : (u, 1, 0, 0), (u, v, 1, 0), (u, v, w, 1)
// EN: Coordinate set n, completed like Direct3D before a texture matrix: (u, 1, 0, 0), (u, v, 1, 0), (u, v, w, 1)
vec4 texSet(int n)
{
    vec4 t = n == 0 ? inTex0 : n == 1 ? inTex1 : n == 2 ? inTex2 : inTex3;
    int d = n < 4 ? u.texDims[n] : 0;
    if (d == 1) return vec4(t.x, 1.0, 0.0, 0.0);
    if (d == 2) return vec4(t.xy, 1.0, 0.0);
    if (d == 3) return vec4(t.xyz, 1.0);
    if (d == 4) return t;
    return vec4(0.0, 0.0, 1.0, 0.0);
}

vec4 stageCoord(int s, vec3 eyePos, vec3 eyeN)
{
    ivec4 st = u.stageTex[s];
    vec4 tc;
    if (st.y == 1) tc = vec4(eyeN, 1.0);                                // D3DTSS_TCI_CAMERASPACENORMAL
    else if (st.y == 2) tc = vec4(eyePos, 1.0);                         // CAMERASPACEPOSITION
    else if (st.y == 3) tc = vec4(reflect(normalize(eyePos), eyeN), 1.0);   // CAMERASPACEREFLECTIONVECTOR
    else tc = texSet(st.x);
    if ((st.z & 0x7f) != 0)
        tc = u.texMat[s] * tc;
    return tc;
}

vec4 matColor(int src, vec4 mat, vec4 diff, vec4 spec, bool hasD, bool hasS)
{
    if ((u.flags.x & R3F_COLORVERTEX) != 0) {
        if (src == 1 && hasD) return diff;
        if (src == 2 && hasS) return spec;
    }
    return mat;
}

void main()
{
    int f = u.flags.x;
    bool hasD = (f & R3F_HAS_DIFFUSE) != 0, hasS = (f & R3F_HAS_SPECULAR) != 0;
    vec4 diff = hasD ? inDiffuse : vec4(1.0);
    vec4 spec = hasS ? inSpecular : vec4(0.0);
    vec3 eyePos = vec3(0.0), eyeN = vec3(0.0);   // sans normale dans le sommet : (0, 0, 0) comme Direct3D | EN: without a normal in the vertex: (0, 0, 0) like Direct3D
    vFog = 1.0;
    if ((f & R3F_PRETRANSFORMED) != 0) {
        // x, y en points de la cible (centres aux coordonnées entières), z dans [0, 1], 1/w ; la fenêtre d'affichage
        // de Vulkan étant celle de Direct3D, les coordonnées lui sont rapportées
        // EN: x, y in target pixels (centers at integer coordinates), z in [0, 1], 1/w; since the Vulkan viewport is
        // that
        // of Direct3D, the coordinates are expressed relative to it
        float w = inPos.w != 0.0 ? 1.0 / inPos.w : 1.0;
        vec2 ndc = (inPos.xy + 0.5 - u.viewport.xy) / u.viewport.zw * 2.0 - 1.0;
        gl_Position = vec4(ndc * w, inPos.z * w, w);
        if ((f & R3F_FOG) != 0 && (f & R3F_TABLEFOG) == 0 && hasS)
            vFog = spec.a;
    } else {
        mat4 wv = u.view * u.world;
        vec4 ep = wv * vec4(inPos.xyz, 1.0);
        eyePos = ep.xyz;
        vec4 cp = u.proj * ep;
        // Direct3D : y vers le haut en coordonnées normalisées ; Vulkan : vers le bas. Demi-point de Direct3D.
        // EN: Direct3D: y upward in normalized coordinates; Vulkan: downward. Direct3D half-pixel.
        cp.y = -cp.y;
        cp.xy += cp.w / u.viewport.zw;
        gl_Position = cp;
        if ((f & R3F_HAS_NORMAL) != 0) {
            // Direct3D (et l'OpenGL d'IndirectX) transforment les normales par l'inverse transposée de vue × monde ; le
            // jeu ne les renormalise pas (NORMALIZENORMALS coupé) et compense l'échelle de l'objet en multipliant la
            // couleur des lumières par l'échelle maximale (GLI_vSendObjectToLights). Avec mat3(wv), un objet agrandi
            // d'un facteur s était éclairé s² fois trop fort (docs/shaders_hd.md).
            // EN: Direct3D (and the OpenGL of IndirectX) transform normals by the inverse transpose of view × world;
            // the game
            // does not renormalize them (NORMALIZENORMALS off) and compensates for the object's scale by multiplying
            // the
            // light colors by the maximum scale (GLI_vSendObjectToLights). With mat3(wv), an object enlarged by a
            // factor s
            // was lit s² times too strongly (docs/shaders_hd.md).
            eyeN = transpose(inverse(mat3(wv))) * inNormal;
            if ((f & R3F_NORMALIZE) != 0)
                eyeN = normalize(eyeN);
        }
        if ((f & R3F_LIGHTING) != 0) {
            vec4 mD = matColor(u.matSrc.x, u.matDiffuse, diff, spec, hasD, hasS);
            vec4 mS = matColor(u.matSrc.y, vec4(u.matSpecular.rgb, 1.0), diff, spec, hasD, hasS);
            vec4 mA = matColor(u.matSrc.z, u.matAmbient, diff, spec, hasD, hasS);
            vec4 mE = matColor(u.matSrc.w, u.matEmissive, diff, spec, hasD, hasS);
            vec3 dAcc = vec3(0.0), aAcc = vec3(0.0), sAcc = vec3(0.0);
            vec3 V = (f & R3F_LOCALVIEWER) != 0 ? normalize(-eyePos) : vec3(0.0, 0.0, -1.0);
            for (int i = 0; i < u.flags.y; i++) {
                R3Light l = u.lights[i];
                int type = int(l.position.w);
                vec3 L;
                float att = 1.0;
                if (type == 3) {
                    L = normalize(-(mat3(u.view) * l.direction.xyz));
                } else {
                    vec3 lp = (u.view * vec4(l.position.xyz, 1.0)).xyz - eyePos;
                    float d = length(lp);
                    if (d > l.direction.w)
                        continue;
                    L = lp / max(d, 1e-6);
                    att = 1.0 / max(l.atten.x + l.atten.y * d + l.atten.z * d * d, 1e-6);
                    if (type == 2) {
                        float rho = dot(-L, normalize(mat3(u.view) * l.direction.xyz));
                        if (rho <= l.spot.y) att = 0.0;
                        else if (rho < l.spot.x) att *= pow(clamp((rho - l.spot.y) / max(l.spot.x - l.spot.y, 1e-6), 0.0, 1.0), l.atten.w);
                    }
                }
                float nl = max(dot(eyeN, L), 0.0);
                dAcc += att * nl * l.diffuse.rgb;
                aAcc += att * l.ambient.rgb;
                if ((f & R3F_SPECULAR) != 0 && nl > 0.0)
                    sAcc += att * pow(max(dot(eyeN, normalize(L + V)), 0.0), u.matSpecular.w) * l.specular.rgb;
            }
            diff = vec4(clamp(mE.rgb + mA.rgb * (u.ambient.rgb + aAcc) + mD.rgb * dAcc, 0.0, 1.0), clamp(mD.a, 0.0, 1.0));
            spec = vec4(clamp(mS.rgb * sAcc, 0.0, 1.0), 0.0);
        }
        if ((f & R3F_FOG) != 0) {
            float dist = (f & R3F_RANGEFOG) != 0 ? length(eyePos) : abs(eyePos.z);
            if ((f & R3F_TABLEFOG) != 0)
                vFog = dist;               // facteur calculé par point | EN: factor computed per pixel
            else if (u.flags.z == 3)
                vFog = clamp((u.fog.y - dist) / max(u.fog.y - u.fog.x, 1e-6), 0.0, 1.0);
            else if (u.flags.z == 1)
                vFog = clamp(exp(-dist * u.fog.z), 0.0, 1.0);
            else if (u.flags.z == 2)
                vFog = clamp(exp(-(dist * u.fog.z) * (dist * u.fog.z)), 0.0, 1.0);
        }
    }
    // abscisses ramenées vers le centre de la cible (2D et objets superposés gardés en 4:3 sur écran large,
    // R3REN_State.fScreenXScale) ; 1 sinon
    // EN: abscissas brought toward the center of the target (2D and overlaid objects kept in 4:3 on widescreen,
    // R3REN_State.fScreenXScale); 1 otherwise
    gl_Position.x *= u.target.z;
    vDiffuse = diff;
    vSpecular = spec;
    vTex0 = stageCoord(0, eyePos, eyeN);
    vTex1 = stageCoord(1, eyePos, eyeN);
    vTex2 = stageCoord(2, eyePos, eyeN);
    vTex3 = stageCoord(3, eyePos, eyeN);
}
