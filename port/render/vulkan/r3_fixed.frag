#version 450
// port/render/vulkan/r3_fixed.frag — étape des points du pipeline fixe de Direct3D 8 : étages de texture
// (D3DTOP_…, D3DTA_…), spéculaire, brouillard, test alpha.
#extension GL_GOOGLE_include_directive : require
#include "r3_fixed.glsl"

layout(set = 1, binding = 0) uniform sampler2D uTex0;
layout(set = 1, binding = 1) uniform sampler2D uTex1;
layout(set = 1, binding = 2) uniform sampler2D uTex2;
layout(set = 1, binding = 3) uniform sampler2D uTex3;

layout(location = 0) in vec4 vDiffuse;
layout(location = 1) in vec4 vSpecular;
layout(location = 2) in vec4 vTex0;
layout(location = 3) in vec4 vTex1;
layout(location = 4) in vec4 vTex2;
layout(location = 5) in vec4 vTex3;
layout(location = 6) in float vFog;

layout(location = 0) out vec4 outColor;

vec2 coord(int s, vec4 tc)
{
    int fl = u.stageTex[s].z;
    int n = fl & 0x7f;
    if ((fl & 0x80) != 0 && n > 1) {           // D3DTTFF_PROJECTED : division par la dernière coordonnée
        float q = n == 2 ? tc.y : n == 3 ? tc.z : tc.w;
        return tc.xy / (q != 0.0 ? q : 1.0);
    }
    return tc.xy;
}

vec4 arg(int a, vec4 diff, vec4 cur, vec4 tex, vec4 temp)
{
    int k = a & 0xf;
    vec4 v = k == 0 ? diff : k == 1 ? cur : k == 2 ? tex : k == 3 ? u.tfactor : k == 4 ? vSpecular : temp;
    if ((a & 0x20) != 0) v = v.aaaa;           // D3DTA_ALPHAREPLICATE
    if ((a & 0x10) != 0) v = 1.0 - v;          // D3DTA_COMPLEMENT
    return v;
}

vec4 op(int o, vec4 a1, vec4 a2, vec4 a0, vec4 diff, vec4 cur, vec4 tex)
{
    switch (o) {
    case 2: return a1;                                         // SELECTARG1
    case 3: return a2;                                         // SELECTARG2
    case 4: return a1 * a2;                                    // MODULATE
    case 5: return a1 * a2 * 2.0;                              // MODULATE2X
    case 6: return a1 * a2 * 4.0;                              // MODULATE4X
    case 7: return a1 + a2;                                    // ADD
    case 8: return a1 + a2 - 0.5;                              // ADDSIGNED
    case 9: return (a1 + a2 - 0.5) * 2.0;                      // ADDSIGNED2X
    case 10: return a1 - a2;                                   // SUBTRACT
    case 11: return a1 + a2 - a1 * a2;                         // ADDSMOOTH
    case 12: return mix(a2, a1, diff.a);                       // BLENDDIFFUSEALPHA
    case 13: return mix(a2, a1, tex.a);                        // BLENDTEXTUREALPHA
    case 14: return mix(a2, a1, u.tfactor.a);                  // BLENDFACTORALPHA
    case 15: return a1 + a2 * (1.0 - tex.a);                   // BLENDTEXTUREALPHAPM
    case 16: return mix(a2, a1, cur.a);                        // BLENDCURRENTALPHA
    case 18: return vec4(a1.rgb + a1.a * a2.rgb, a1.a);        // MODULATEALPHA_ADDCOLOR
    case 19: return vec4(a1.rgb * a2.rgb + a1.a, a1.a * a2.a); // MODULATECOLOR_ADDALPHA
    case 20: return vec4((1.0 - a1.a) * a2.rgb + a1.rgb, a1.a);   // MODULATEINVALPHA_ADDCOLOR
    case 21: return vec4((1.0 - a1.rgb) * a2.rgb + a1.a, a1.a);   // MODULATEINVCOLOR_ADDALPHA
    case 24: return vec4(clamp(4.0 * dot(a1.rgb - 0.5, a2.rgb - 0.5), 0.0, 1.0));   // DOTPRODUCT3
    case 25: return a0 + a1 * a2;                              // MULTIPLYADD
    case 26: return mix(a2, a1, a0);                           // LERP
    default: return a1;                                        // PREMODULATE, BUMPENVMAP… : jamais demandées
                                                               // (le jeu n'emploie que 1 à 5, 7 et 16)
    }
}

bool alphaPass(float a)
{
    float v = floor(a * 255.0 + 0.5), r = u.alphaRef.x;
    switch (u.flags.w) {
    case 1: return false;                      // NEVER
    case 2: return v < r;
    case 3: return v == r;
    case 4: return v <= r;
    case 5: return v > r;
    case 6: return v != r;
    case 7: return v >= r;
    default: return true;                      // ALWAYS (ou test inactif)
    }
}

void main()
{
    vec4 diff = vDiffuse, cur = vDiffuse, temp = vec4(0.0);
    for (int s = 0; s < 4; s++) {
        ivec4 c = u.stageColor[s], a = u.stageAlpha[s], t = u.stageTex[s];
        if (c.x <= 1)                          // D3DTOP_DISABLE : fin des étages
            break;
        vec4 tex = vec4(1.0);
        if ((t.w & 0x100) != 0) {
            if (s == 0) tex = texture(uTex0, coord(0, vTex0));
            else if (s == 1) tex = texture(uTex1, coord(1, vTex1));
            else if (s == 2) tex = texture(uTex2, coord(2, vTex2));
            else tex = texture(uTex3, coord(3, vTex3));
        }
        vec3 rgb = clamp(op(c.x, arg(c.y, diff, cur, tex, temp), arg(c.z, diff, cur, tex, temp),
                            arg(c.w, diff, cur, tex, temp), diff, cur, tex).rgb, 0.0, 1.0);
        float al = cur.a;
        if (a.x > 1)
            al = clamp(op(a.x, arg(a.y, diff, cur, tex, temp), arg(a.z, diff, cur, tex, temp),
                          arg(a.w, diff, cur, tex, temp), diff, cur, tex).a, 0.0, 1.0);
        if ((t.w & 0xff) == 5) temp = vec4(rgb, al);   // D3DTA_TEMP
        else cur = vec4(rgb, al);
    }
    if ((u.flags.x & R3F_SPECULAR) != 0)
        cur.rgb = clamp(cur.rgb + vSpecular.rgb, 0.0, 1.0);
    if ((u.flags.x & R3F_FOG) != 0) {
        float f = vFog;
        if ((u.flags.x & R3F_TABLEFOG) != 0) {
            float d = vFog;
            if (u.flags.z == 3) f = (u.fog.y - d) / max(u.fog.y - u.fog.x, 1e-6);
            else if (u.flags.z == 1) f = exp(-d * u.fog.z);
            else if (u.flags.z == 2) f = exp(-(d * u.fog.z) * (d * u.fog.z));
            else f = 1.0;
        }
        cur.rgb = mix(u.fogColor.rgb, cur.rgb, clamp(f, 0.0, 1.0));
    }
#ifndef R3_NO_DISCARD
    if (!alphaPass(cur.a))                     // variante sans discard (R3_NO_DISCARD) : test alpha inactif ou
        discard;                               // toujours vrai ; sur GPU à tuiles, garde l'élimination des surfaces cachées
#endif
    outColor = cur;
}
