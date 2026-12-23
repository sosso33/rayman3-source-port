#version 450
// port/render/vulkan/r3_fixed.frag — étape des points du pipeline fixe de Direct3D 8 : étages de texture
// (D3DTOP_…, D3DTA_…), spéculaire, brouillard, test alpha.
// EN: port/render/vulkan/r3_fixed.frag — pixel stage of the Direct3D 8 fixed pipeline: texture stages
// (D3DTOP_…, D3DTA_…), specular, fog, alpha test.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_control_flow_attributes : require
#include "r3_fixed.glsl"

// Spécialisation par pipeline (r3v_vFragSpec, r3_render_vulkan.c) : avec SC_SPEC non nul, les étages, le spéculaire
// et le brouillard sont des constantes, et le compilateur ne garde que le chemin utile ; sinon (SC_SPEC = 0,
// R3_VK_NOSPEC=1), lus dans le bloc de constantes à chaque point comme avant.
// SC_Cn, SC_An : opération | argument 1 << 8 | argument 2 << 16 | argument 0 << 24 ;
// SC_Tn : drapeaux de transformation | argument résultat << 8 | texture liée << 16 ;
// SC_F : spéculaire 1, brouillard 2, brouillard de table 4, mode du brouillard << 8.
// EN: Per-pipeline specialization (r3v_vFragSpec, r3_render_vulkan.c): with SC_SPEC non-zero, the stages, specular
// and fog are constants, and the compiler only keeps the useful path; otherwise (SC_SPEC = 0,
// R3_VK_NOSPEC=1), read from the constant block at each pixel as before.
// SC_Cn, SC_An: operation | argument 1 << 8 | argument 2 << 16 | argument 0 << 24;
// SC_Tn: transform flags | result argument << 8 | bound texture << 16;
// SC_F: specular 1, fog 2, table fog 4, fog mode << 8.
layout(constant_id = 0) const int SC_SPEC = 0;
layout(constant_id = 1) const int SC_C0 = 0;
layout(constant_id = 2) const int SC_C1 = 0;
layout(constant_id = 3) const int SC_C2 = 0;
layout(constant_id = 4) const int SC_C3 = 0;
layout(constant_id = 5) const int SC_A0 = 0;
layout(constant_id = 6) const int SC_A1 = 0;
layout(constant_id = 7) const int SC_A2 = 0;
layout(constant_id = 8) const int SC_A3 = 0;
layout(constant_id = 9) const int SC_T0 = 0;
layout(constant_id = 10) const int SC_T1 = 0;
layout(constant_id = 11) const int SC_T2 = 0;
layout(constant_id = 12) const int SC_T3 = 0;
layout(constant_id = 13) const int SC_F = 0;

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

ivec4 unpack4(int v)
{
    return ivec4(v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, (v >> 24) & 0xff);
}

ivec4 cfgColor(int s)
{
    if (SC_SPEC == 0) return u.stageColor[s];
    return unpack4(s == 0 ? SC_C0 : s == 1 ? SC_C1 : s == 2 ? SC_C2 : SC_C3);
}

ivec4 cfgAlpha(int s)
{
    if (SC_SPEC == 0) return u.stageAlpha[s];
    return unpack4(s == 0 ? SC_A0 : s == 1 ? SC_A1 : s == 2 ? SC_A2 : SC_A3);
}

ivec4 cfgTex(int s)                            // .z drapeaux de transformation, .w argument résultat | texture << 8 | EN: .z transform flags, .w result argument | texture << 8
{
    if (SC_SPEC == 0) return u.stageTex[s];
    int v = s == 0 ? SC_T0 : s == 1 ? SC_T1 : s == 2 ? SC_T2 : SC_T3;
    return ivec4(0, 0, v & 0xff, ((v >> 8) & 0xff) | (((v >> 16) & 1) << 8));
}

int cfgFlags()                                 // bits R3F_SPECULAR, R3F_FOG, R3F_TABLEFOG de u.flags.x | EN: bits R3F_SPECULAR, R3F_FOG, R3F_TABLEFOG of u.flags.x
{
    if (SC_SPEC == 0) return u.flags.x;
    return ((SC_F & 1) != 0 ? R3F_SPECULAR : 0) | ((SC_F & 2) != 0 ? R3F_FOG : 0) | ((SC_F & 4) != 0 ? R3F_TABLEFOG : 0);
}

int cfgFogMode()
{
    return SC_SPEC == 0 ? u.flags.z : (SC_F >> 8) & 0xff;
}

vec2 coord(int s, vec4 tc)
{
    int fl = cfgTex(s).z;
    int n = fl & 0x7f;
    if ((fl & 0x80) != 0 && n > 1) {           // D3DTTFF_PROJECTED : division par la dernière coordonnée | EN: D3DTTFF_PROJECTED: division by the last coordinate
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
    default: return a1;                                        // PREMODULATE, BUMPENVMAP… : jamais demandées | EN: PREMODULATE, BUMPENVMAP…: never requested
                                                               // (le jeu n'emploie que 1 à 5, 7 et 16)
                                                               // EN: (the game only uses 1 to 5, 7 and 16)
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
    default: return true;                      // ALWAYS (ou test inactif) | EN: ALWAYS (or test inactive)
    }
}

// Filtres d'écran de la Xbox (opérations du portage 200 à 203 sur l'étage 0, r3_render.h) : les 4 étages lisent
// la même image ; luminance 0,3 / 0,59 / 0,11, intermédiaires bornés à [-1, 1] comme les registres du ps.1.1
// EN: Xbox screen filters (port operations 200 to 203 on stage 0, r3_render.h): the 4 stages read the same image;
// luminance 0.3 / 0.59 / 0.11, intermediates clamped to [-1, 1] like the ps.1.1 registers
float lum(vec4 c) { return dot(c.rgb, vec3(0.3, 0.59, 0.11)); }
vec4 xboxFilter(int f)
{
    vec4 t0 = texture(uTex0, coord(0, vTex0));
    if (f == 201) return vec4(vec3(lum(t0)), 1.0);
    if (f == 202) return vec4(vec3(lum(t0) >= 0.5 ? 1.0 : 0.0), 1.0);
    if (f == 203) return vec4(1.0 - t0.rgb, 1.0);
    vec4 t1 = texture(uTex1, coord(1, vTex1)), t2 = texture(uTex2, coord(2, vTex2)), t3 = texture(uTex3, coord(3, vTex3));
    float l2 = lum(t2);
    float d1 = clamp(4.0 * (lum(t1) - l2), -1.0, 1.0), d3 = clamp(4.0 * (lum(t3) - l2), -1.0, 1.0);
    float e = clamp(1.0 - min(4.0 * d1 * d1, 1.0) - min(4.0 * d3 * d3, 1.0), -1.0, 1.0);
    vec3 base = clamp(vec3(2.0 * l2) + 0.35 * t0.rgb, -1.0, 1.0);
    return vec4(clamp(e * base, 0.0, 1.0), 1.0);
}

void main()
{
    vec4 diff = vDiffuse, cur = vDiffuse, temp = vec4(0.0);
    int fl = cfgFlags();
    int f0 = cfgColor(0).x;
    if (f0 >= 200 && f0 <= 203) {
        outColor = xboxFilter(f0);
        return;
    }
    [[unroll]] for (int s = 0; s < 4; s++) {
        ivec4 c = cfgColor(s), a = cfgAlpha(s), t = cfgTex(s);
        if (c.x <= 1)                          // D3DTOP_DISABLE : fin des étages | EN: D3DTOP_DISABLE: end of the stages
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
    if ((fl & R3F_SPECULAR) != 0)
        cur.rgb = clamp(cur.rgb + vSpecular.rgb, 0.0, 1.0);
    if ((fl & R3F_FOG) != 0) {
        float f = vFog;
        if ((fl & R3F_TABLEFOG) != 0) {
            float d = vFog;
            int fm = cfgFogMode();
            if (fm == 3) f = (u.fog.y - d) / max(u.fog.y - u.fog.x, 1e-6);
            else if (fm == 1) f = exp(-d * u.fog.z);
            else if (fm == 2) f = exp(-(d * u.fog.z) * (d * u.fog.z));
            else f = 1.0;
        }
        cur.rgb = mix(u.fogColor.rgb, cur.rgb, clamp(f, 0.0, 1.0));
    }
#ifndef R3_NO_DISCARD
    if (!alphaPass(cur.a))                     // variante sans discard (R3_NO_DISCARD) : test alpha inactif ou | EN: variant without discard (R3_NO_DISCARD): alpha test inactive or
        discard;                               // toujours vrai ; sur GPU à tuiles, garde l'élimination des surfaces cachées | EN: always true; on a tile-based GPU, keeps hidden surface removal
#endif
    outColor = cur;
}
