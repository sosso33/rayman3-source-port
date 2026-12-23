/*
 * port/render/gxm/r3_gxm_shaders.c — nuanceurs Cg du dorsal GXM : écriture selon la clé, compilation sur la
 * console (libshacccg.suprx), cache sur la carte mémoire. Voir r3_gxm.h.
 *
 * Conventions des uniformes (remplis par r3_render_gxm.c) :
 *   sommets : uWVP[4], uWV[4] (monde × vue × projection, monde × vue : lignes, vecteur ligne comme Direct3D),
 *             uNrm[3] (lignes de l'inverse transposée de monde × vue 3×3), uPix (1/largeur, −1/hauteur de la
 *             fenêtre d'affichage, facteur des abscisses, 0), uVp (x, y, largeur, hauteur de la fenêtre),
 *             uTMs[4] (matrice de texture de l'étage s), uMat[5] (diffuse, ambiante, spéculaire (w : puissance),
 *             émise, ambiante globale), uL[7 × n] (par lumière : diffuse, spéculaire, ambiante, position dans
 *             l'espace caméra, direction (projecteur : normalisée, vers l'avant ; directionnelle : vers la lumière)
 *             et portée en w, atténuations 0, 1, 2, (cos θ/2, cos φ/2, décroissance)), uFog (début, fin, densité) ;
 *   points  : uTF (facteur de texture), uFogC (couleur du brouillard), uFogP (début, fin, densité, référence du
 *             test alpha 0 à 255), uClip (bornes gauche et droite en points de la bande gardée, clé bClipX),
 *             échantillonneurs uTex0 à uTex3 (TEXUNIT0 à 3).
 *
 * EN: port/render/gxm/r3_gxm_shaders.c — Cg shaders of the GXM backend: writing according to the key, compilation on
 * the console (libshacccg.suprx), cache on the memory card. See r3_gxm.h.
 *
 * Uniform conventions (filled in by r3_render_gxm.c):
 *   vertices: uWVP[4], uWV[4] (world × view × projection, world × view: rows, row vector like Direct3D),
 *             uNrm[3] (rows of the inverse transpose of world × view 3×3), uPix (1/width, −1/height of the
 *             viewport, abscissa factor, 0), uVp (x, y, width, height of the viewport),
 *             uTMs[4] (texture matrix of stage s), uMat[5] (diffuse, ambient, specular (w: power),
 *             emissive, global ambient), uL[7 × n] (per light: diffuse, specular, ambient, position in camera
 *             space, direction (spot: normalized, forward; directional: toward the light)
 *             and range in w, attenuations 0, 1, 2, (cos θ/2, cos φ/2, falloff)), uFog (start, end, density);
 *   pixels  : uTF (texture factor), uFogC (fog color), uFogP (start, end, density, alpha test reference 0 to
 *             255), uClip (left and right bounds in pixels of the kept band, key bClipX), samplers uTex0 to
 *             uTex3 (TEXUNIT0 to 3).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r3_gxm.h"
#include "../r3_render.h"
#include "../../sys/r3_sys.h"

#include <psp2/kernel/modulemgr.h>
#include <psp2/shacccg.h>

/* ---- écriture du source ---- | EN: ---- writing the source ---- */
typedef struct {
    char *p;
    size_t n, cap;
} r3g_tdstText;

static void r3g_vPut(r3g_tdstText *t, const char *szFormat, ...)
{
    va_list v;
    int r;
    if (t->n >= t->cap)
        return;
    va_start(v, szFormat);
    r = vsnprintf(t->p + t->n, t->cap - t->n, szFormat, v);
    va_end(v);
    if (r > 0)
        t->n = t->n + (size_t)r < t->cap ? t->n + (size_t)r : t->cap - 1;
}

static int r3g_lDims(uint8_t eType)
{
    return (eType >= R3REN_TYPE_FLOAT1 && eType <= R3REN_TYPE_FLOAT4) ? eType - R3REN_TYPE_FLOAT1 + 1
         : eType == R3REN_TYPE_COLOR ? 4 : 0;
}

/* Jeu de coordonnées n complété comme Direct3D avant une matrice : (u, 1, 0, 0), (u, v, 1, 0), (u, v, w, 1)
 * EN: Coordinate set n completed like Direct3D before a matrix: (u, 1, 0, 0), (u, v, 1, 0), (u, v, w, 1) */
static void r3g_vTexSet(r3g_tdstText *t, const R3G_VsKey *k, int n)
{
    int d = n < 4 ? r3g_lDims(k->a8_ucAttr[R3REN_ATTR_TEXCOORD0 + n]) : 0;
    switch (d) {
    case 1: r3g_vPut(t, "float4(aTex%d, 1.0, 0.0, 0.0)", n); break;
    case 2: r3g_vPut(t, "float4(aTex%d, 1.0, 0.0)", n); break;
    case 3: r3g_vPut(t, "float4(aTex%d, 1.0)", n); break;
    case 4: r3g_vPut(t, "aTex%d", n); break;
    default: r3g_vPut(t, "float4(0.0, 0.0, 1.0, 0.0)"); break;
    }
}

/* Couleur de matériau : couleur du sommet si COLORVERTEX et la source la désigne (et le sommet l'a)
 * EN: Material color: vertex color if COLORVERTEX and the source designates it (and the vertex has it) */
static const char *r3g_szMat(const R3G_VsKey *k, int iWhich, const char *szMat)
{
    int src = k->a4_ucMatSrc[iWhich];
    if (k->ucFlags & R3G_VS_COLORVERTEX) {
        if (src == 1 && k->a8_ucAttr[R3REN_ATTR_DIFFUSE])
            return "vd";
        if (src == 2 && k->a8_ucAttr[R3REN_ATTR_SPECULAR])
            return "vs";
    }
    return szMat;
}

size_t R3G_ulWriteVertexSource(const R3G_VsKey *k, char *szOut, size_t ulSize)
{
    static const char *const a8_szSem[8] = {"POSITION", "NORMAL", "COLOR0", "COLOR1",
                                            "TEXCOORD0", "TEXCOORD1", "TEXCOORD2", "TEXCOORD3"};
    static const char *const a8_szName[8] = {"aPos", "aNrm", "aDif", "aSpe", "aTex0", "aTex1", "aTex2", "aTex3"};
    r3g_tdstText t = {szOut, 0, ulSize};
    int bHasD = k->a8_ucAttr[R3REN_ATTR_DIFFUSE] != 0, bHasS = k->a8_ucAttr[R3REN_ATTR_SPECULAR] != 0;
    int bHasN = k->a8_ucAttr[R3REN_ATTR_NORMAL] != 0, bNeedEye = 0, bNeedN = 0;
    szOut[0] = '\0';
    for (int s = 0; s < 4; s++)
        if (k->ucTexOut & (1 << s)) {
            if (k->a4_ucTexGen[s] >= 2)
                bNeedEye = 1;
            if (k->a4_ucTexGen[s] == 1 || k->a4_ucTexGen[s] == 3)
                bNeedN = 1;
        }
    if (k->bLight || k->eFog >= R3G_VFOG_DISTANCE)
        bNeedEye = 1;
    if (k->bLight)
        bNeedN = 1;
    if (k->bPre)
        bNeedEye = bNeedN = 0;

    r3g_vPut(&t, "void main(\n");
    for (int a = 0; a < 8; a++) {
        int d = r3g_lDims(k->a8_ucAttr[a]);
        if (d == 0)
            continue;
        if (a == R3REN_ATTR_NORMAL)
            d = 3;
        r3g_vPut(&t, "    float%d %s : %s,\n", d, a8_szName[a], a8_szSem[a]);
    }
    r3g_vPut(&t, "    uniform float4 uWVP[4], uniform float4 uWV[4], uniform float4 uNrm[3], uniform float4 uPix,\n"
                 "    uniform float4 uVp, uniform float4 uMat[5], uniform float4 uFog,\n");
    for (int s = 0; s < 4; s++)
        if ((k->ucTexOut & (1 << s)) && k->a4_ucTexXf[s])
            r3g_vPut(&t, "    uniform float4 uTM%d[4],\n", s);
    if (k->bLight && k->ucNbLights)
        r3g_vPut(&t, "    uniform float4 uL[%d],\n", 7 * k->ucNbLights);
    r3g_vPut(&t, "    out float4 oPos : POSITION, out float4 oDif : COLOR0, out float4 oSpe : COLOR1");
    for (int s = 0; s < 4; s++)
        if (k->ucTexOut & (1 << s))
            r3g_vPut(&t, ",\n    out float%d oT%d : TEXCOORD%d", (k->ucTexOut & (16 << s)) ? 4 : 2, s, s);
    if (k->eFog)
        r3g_vPut(&t, ",\n    out float oFog : TEXCOORD4");
    r3g_vPut(&t, ")\n{\n");

    r3g_vPut(&t, "    float4 vd = %s;\n", bHasD ? "aDif.zyxw" : "float4(1.0, 1.0, 1.0, 1.0)");
    r3g_vPut(&t, "    float4 vs = %s;\n", bHasS ? "aSpe.zyxw" : "float4(0.0, 0.0, 0.0, 0.0)");
    r3g_vPut(&t, "    float4 dif = vd, spe = vs;\n");
    r3g_vPut(&t, "    float3 ep = float3(0.0, 0.0, 0.0), en = float3(0.0, 0.0, 0.0);\n");
    if (k->bPre) {
        /* x, y en points de la cible (centres aux coordonnées entières), z dans [0, 1], 1/w
         * EN: x, y in target pixels (centers at integer coordinates), z in [0, 1], 1/w */
        if (r3g_lDims(k->a8_ucAttr[R3REN_ATTR_POSITION]) >= 4)
            r3g_vPut(&t, "    float w = aPos.w != 0.0 ? 1.0 / aPos.w : 1.0;\n");
        else
            r3g_vPut(&t, "    float w = 1.0;\n");
        r3g_vPut(&t, "    float2 nd = (aPos.xy + 0.5 - uVp.xy) / uVp.zw * 2.0 - 1.0;\n"
                     "    nd.y = -nd.y;\n"
                     "    oPos = float4(nd * w, aPos.z * w, w);\n");
    } else {
        /* toujours la même expression : les passes multiples du jeu (ZFUNC EQUAL) redessinent la même géométrie
         * EN: always the same expression: the game's multiple passes (ZFUNC EQUAL) redraw the same geometry */
        r3g_vPut(&t, "    float4 p = float4(aPos.xyz, 1.0);\n"
                     "    oPos = p.x * uWVP[0] + p.y * uWVP[1] + p.z * uWVP[2] + uWVP[3];\n"
                     "    oPos.xy += oPos.w * uPix.xy;\n");
        if (bNeedEye)
            r3g_vPut(&t, "    ep = (p.x * uWV[0] + p.y * uWV[1] + p.z * uWV[2] + uWV[3]).xyz;\n");
        if (bNeedN && bHasN) {
            r3g_vPut(&t, "    en = aNrm.x * uNrm[0].xyz + aNrm.y * uNrm[1].xyz + aNrm.z * uNrm[2].xyz;\n");
            if (k->ucFlags & R3G_VS_NORMALIZE)
                r3g_vPut(&t, "    en = normalize(en);\n");
        }
    }
    r3g_vPut(&t, "    oPos.x *= uPix.z;\n");

    if (k->bLight && !k->bPre) {
        r3g_vPut(&t, "    float4 mD = %s, mS = %s, mA = %s, mE = %s;\n", r3g_szMat(k, 0, "uMat[0]"),
                 r3g_szMat(k, 1, "float4(uMat[2].rgb, 1.0)"), r3g_szMat(k, 2, "uMat[1]"), r3g_szMat(k, 3, "uMat[3]"));
        r3g_vPut(&t, "    float3 dA = float3(0.0, 0.0, 0.0), aA = dA, sA = dA;\n");
        if (k->ucFlags & R3G_VS_SPECULAR)
            r3g_vPut(&t, "    float3 V = %s;\n", (k->ucFlags & R3G_VS_LOCALVIEWER) ? "normalize(-ep)" : "float3(0.0, 0.0, -1.0)");
        for (int i = 0; i < k->ucNbLights; i++) {
            int iType = (k->uwLightTypes >> (2 * i)) & 3, b = 7 * i;
            r3g_vPut(&t, "    {\n        float3 L;\n        float att = 1.0;\n");
            if (iType == 3)
                r3g_vPut(&t, "        L = uL[%d].xyz;\n", b + 4);
            else {
                r3g_vPut(&t, "        float3 lp = uL[%d].xyz - ep;\n"
                             "        float d = length(lp);\n"
                             "        L = lp / max(d, 1e-6);\n"
                             "        att = d <= uL[%d].w ? 1.0 / max(uL[%d].x + uL[%d].y * d + uL[%d].z * d * d, 1e-6) : 0.0;\n",
                         b + 3, b + 4, b + 5, b + 5, b + 5);
                if (iType == 2)
                    r3g_vPut(&t, "        float rho = dot(-L, uL[%d].xyz);\n"
                                 "        float4 sp = uL[%d];\n"
                                 "        att *= rho <= sp.y ? 0.0 : (rho < sp.x ? pow(saturate((rho - sp.y) / max(sp.x - sp.y, 1e-6)), sp.z) : 1.0);\n",
                             b + 4, b + 6);
            }
            r3g_vPut(&t, "        float nl = max(dot(en, L), 0.0);\n"
                         "        dA += att * nl * uL[%d].rgb;\n"
                         "        aA += att * uL[%d].rgb;\n", b, b + 2);
            if (k->ucFlags & R3G_VS_SPECULAR)
                r3g_vPut(&t, "        if (nl > 0.0)\n"
                             "            sA += att * pow(max(dot(en, normalize(L + V)), 0.0), uMat[2].w) * uL[%d].rgb;\n",
                         b + 1);
            r3g_vPut(&t, "    }\n");
        }
        r3g_vPut(&t, "    dif = float4(saturate(mE.rgb + mA.rgb * (uMat[4].rgb + aA) + mD.rgb * dA), saturate(mD.a));\n"
                     "    spe = float4(saturate(mS.rgb * sA), 0.0);\n");
    }

    switch (k->eFog) {
    case R3G_VFOG_ONE: r3g_vPut(&t, "    oFog = 1.0;\n"); break;
    case R3G_VFOG_SPECALPHA: r3g_vPut(&t, "    oFog = vs.a;\n"); break;
    case R3G_VFOG_DISTANCE: case R3G_VFOG_EXP: case R3G_VFOG_EXP2: case R3G_VFOG_LINEAR:
        r3g_vPut(&t, "    float dist = %s;\n", (k->ucFlags & R3G_VS_RANGEFOG) ? "length(ep)" : "abs(ep.z)");
        if (k->eFog == R3G_VFOG_DISTANCE)
            r3g_vPut(&t, "    oFog = dist;\n");
        else if (k->eFog == R3G_VFOG_LINEAR)
            r3g_vPut(&t, "    oFog = saturate((uFog.y - dist) / max(uFog.y - uFog.x, 1e-6));\n");
        else if (k->eFog == R3G_VFOG_EXP)
            r3g_vPut(&t, "    oFog = saturate(exp(-dist * uFog.z));\n");
        else
            r3g_vPut(&t, "    oFog = saturate(exp(-(dist * uFog.z) * (dist * uFog.z)));\n");
        break;
    default: break;
    }

    for (int s = 0; s < 4; s++) {
        if (!(k->ucTexOut & (1 << s)))
            continue;
        r3g_vPut(&t, "    {\n        float4 tc = ");
        switch (k->bPre ? 0 : k->a4_ucTexGen[s]) {
        case 1: r3g_vPut(&t, "float4(en, 1.0)"); break;
        case 2: r3g_vPut(&t, "float4(ep, 1.0)"); break;
        case 3: r3g_vPut(&t, "float4(reflect(normalize(ep), en), 1.0)"); break;
        default: r3g_vTexSet(&t, k, k->a4_ucTexIdx[s]); break;
        }
        r3g_vPut(&t, ";\n");
        if (k->a4_ucTexXf[s])
            r3g_vPut(&t, "        tc = tc.x * uTM%d[0] + tc.y * uTM%d[1] + tc.z * uTM%d[2] + tc.w * uTM%d[3];\n", s, s, s, s);
        r3g_vPut(&t, "        oT%d = tc%s;\n    }\n", s, (k->ucTexOut & (16 << s)) ? "" : ".xy");
    }
    r3g_vPut(&t, "    oDif = dif;\n    oSpe = spe;\n}\n");
    return t.n;
}

/* Argument d'un étage (D3DTA_… et modificateurs) | EN: Argument of a stage (D3DTA_… and modifiers) */
static void r3g_vArg(r3g_tdstText *t, int a)
{
    static const char *const a6_sz[6] = {"vDif", "cur", "tex", "uTF", "vSpe", "temp"};
    int k = a & 0xf;
    const char *sz = a6_sz[k <= 5 ? k : 0];
    if (a & 0x10)
        r3g_vPut(t, "(1.0 - ");
    r3g_vPut(t, (a & 0x20) ? "%s.aaaa" : "%s", sz);
    if (a & 0x10)
        r3g_vPut(t, ")");
}

/* Résultat d'une opération D3DTOP_… sur A1, A2, A0 (déjà déclarés)
 * EN: Result of a D3DTOP_… operation on A1, A2, A0 (already declared) */
static void r3g_vOp(r3g_tdstText *t, int o)
{
    switch (o) {
    case 2: r3g_vPut(t, "A1"); break;
    case 3: r3g_vPut(t, "A2"); break;
    case 4: r3g_vPut(t, "A1 * A2"); break;
    case 5: r3g_vPut(t, "A1 * A2 * 2.0"); break;
    case 6: r3g_vPut(t, "A1 * A2 * 4.0"); break;
    case 7: r3g_vPut(t, "A1 + A2"); break;
    case 8: r3g_vPut(t, "A1 + A2 - 0.5"); break;
    case 9: r3g_vPut(t, "(A1 + A2 - 0.5) * 2.0"); break;
    case 10: r3g_vPut(t, "A1 - A2"); break;
    case 11: r3g_vPut(t, "A1 + A2 - A1 * A2"); break;
    case 12: r3g_vPut(t, "lerp(A2, A1, vDif.a)"); break;
    case 13: r3g_vPut(t, "lerp(A2, A1, tex.a)"); break;
    case 14: r3g_vPut(t, "lerp(A2, A1, uTF.a)"); break;
    case 15: r3g_vPut(t, "A1 + A2 * (1.0 - tex.a)"); break;
    case 16: r3g_vPut(t, "lerp(A2, A1, cur.a)"); break;
    case 18: r3g_vPut(t, "float4(A1.rgb + A1.a * A2.rgb, A1.a)"); break;
    case 19: r3g_vPut(t, "float4(A1.rgb * A2.rgb + A1.a, A1.a * A2.a)"); break;
    case 20: r3g_vPut(t, "float4((1.0 - A1.a) * A2.rgb + A1.rgb, A1.a)"); break;
    case 21: r3g_vPut(t, "float4((1.0 - A1.rgb) * A2.rgb + A1.a, A1.a)"); break;
    case 24: r3g_vPut(t, "saturate(4.0 * dot(A1.rgb - 0.5, A2.rgb - 0.5)).xxxx"); break;
    case 25: r3g_vPut(t, "A0 + A1 * A2"); break;
    case 26: r3g_vPut(t, "lerp(A2, A1, A0)"); break;
    default: r3g_vPut(t, "A1"); break;   /* PREMODULATE, BUMPENVMAP… : jamais demandées par le jeu
                                          * EN: PREMODULATE, BUMPENVMAP…: never requested by the game */
    }
}

static void r3g_vStageOp(r3g_tdstText *t, const uint8_t *a4_uc)
{
    r3g_vPut(t, "        {\n            float4 A1 = ");
    r3g_vArg(t, a4_uc[1]);
    r3g_vPut(t, ", A2 = ");
    r3g_vArg(t, a4_uc[2]);
    r3g_vPut(t, ", A0 = ");
    r3g_vArg(t, a4_uc[3]);
    r3g_vPut(t, ";\n            r = ");
    r3g_vOp(t, a4_uc[0]);
    r3g_vPut(t, ";\n        }\n");
}

size_t R3G_ulWriteFragmentSource(const R3G_FsKey *k, char *szOut, size_t ulSize)
{
    static const char *const a8_szCmp[9] = {"", "", "<", "==", "<=", ">", "!=", ">=", ""};
    r3g_tdstText t = {szOut, 0, ulSize};
    szOut[0] = '\0';
    r3g_vPut(&t, "float4 main(float4 vDif : COLOR0, float4 vSpe : COLOR1");
    for (int s = 0; s < 4; s++)
        if (k->ucTexOut & (1 << s))
            r3g_vPut(&t, ", float%d vT%d : TEXCOORD%d", (k->ucTexOut & (16 << s)) ? 4 : 2, s, s);
    if (k->eFog)
        r3g_vPut(&t, ", float vFog : TEXCOORD4");
    if (k->bClipX)
        r3g_vPut(&t, ", float4 vWpos : WPOS");
    for (int s = 0; s < 4; s++)
        if (k->ucTexOut & (1 << s))
            r3g_vPut(&t, ",\n    uniform sampler2D uTex%d : TEXUNIT%d", s, s);
    if (k->bClipX)
        r3g_vPut(&t, ",\n    uniform float4 uClip");
    r3g_vPut(&t, ",\n    uniform float4 uTF, uniform float4 uFogC, uniform float4 uFogP) : COLOR\n{\n");
    if (k->bClipX)   /* découpe précise au point (celle du matériel va par carrés de 32)
                      * EN: pixel-precise clipping (the hardware one works in squares of 32) */
        r3g_vPut(&t, "    if (vWpos.x < uClip.x || vWpos.x >= uClip.y)\n        discard;\n");
    if (k->ucNbStages > 0 && k->a4_4_ucColor[0][0] >= R3REN_TOP_XBOX_EDGE2 &&
        k->a4_4_ucColor[0][0] <= R3REN_TOP_XBOX_NEGATIVE) {
        /* Filtres d'écran de la Xbox (opérations du portage 200 à 203 sur l'étage 0, r3_render.h ; même calcul que
         * r3_fixed.frag) : les 4 étages lisent la même image ; luminance 0,3 / 0,59 / 0,11, intermédiaires bornés à
         * [-1, 1] comme les registres du ps.1.1
         * EN: Xbox screen filters (port operations 200 to 203 on stage 0, r3_render.h; same computation as
         * r3_fixed.frag): the 4 stages read the same image; luminance 0.3 / 0.59 / 0.11, intermediates clamped to
         * [-1, 1] like the ps.1.1 registers */
        int f = k->a4_4_ucColor[0][0];
        for (int s = 0; s < 4; s++)
            if (k->ucTexOut & (1 << s))
                r3g_vPut(&t, "    float4 t%d = tex2D(uTex%d, vT%d.xy);\n", s, s, s);
            else
                r3g_vPut(&t, "    float4 t%d = %s;\n", s, s ? "t0" : "float4(0.0, 0.0, 0.0, 1.0)");
        r3g_vPut(&t, "    float3 kL = float3(0.3, 0.59, 0.11);\n");
        if (f == R3REN_TOP_XBOX_GREY)
            r3g_vPut(&t, "    return float4(dot(t0.rgb, kL).xxx, 1.0);\n}\n");
        else if (f == R3REN_TOP_XBOX_BW)
            r3g_vPut(&t, "    return float4((dot(t0.rgb, kL) >= 0.5 ? 1.0 : 0.0).xxx, 1.0);\n}\n");
        else if (f == R3REN_TOP_XBOX_NEGATIVE)
            r3g_vPut(&t, "    return float4(1.0 - t0.rgb, 1.0);\n}\n");
        else
            r3g_vPut(&t, "    float l2 = dot(t2.rgb, kL);\n"
                         "    float d1 = clamp(4.0 * (dot(t1.rgb, kL) - l2), -1.0, 1.0);\n"
                         "    float d3 = clamp(4.0 * (dot(t3.rgb, kL) - l2), -1.0, 1.0);\n"
                         "    float e = clamp(1.0 - min(4.0 * d1 * d1, 1.0) - min(4.0 * d3 * d3, 1.0), -1.0, 1.0);\n"
                         "    float3 base = clamp(2.0 * l2.xxx + 0.35 * t0.rgb, -1.0, 1.0);\n"
                         "    return float4(saturate(e * base), 1.0);\n}\n");
        return t.n;
    }
    r3g_vPut(&t, "    float4 cur = vDif, temp = float4(0.0, 0.0, 0.0, 0.0), tex, r;\n");
    for (int s = 0; s < k->ucNbStages; s++) {
        r3g_vPut(&t, "    {\n");
        if (k->ucTexOut & (1 << s)) {
            int n = k->a4_ucProjN[s];
            if (n > 1)   /* D3DTTFF_PROJECTED : division par la dernière coordonnée
                          * EN: D3DTTFF_PROJECTED: division by the last coordinate */
                r3g_vPut(&t, "        float q = vT%d.%c;\n        tex = tex2D(uTex%d, vT%d.xy / (q != 0.0 ? q : 1.0));\n",
                         s, n == 2 ? 'y' : n == 3 ? 'z' : 'w', s, s);
            else
                r3g_vPut(&t, "        tex = tex2D(uTex%d, vT%d.xy);\n", s, s);
        } else
            r3g_vPut(&t, "        tex = float4(1.0, 1.0, 1.0, 1.0);\n");
        r3g_vStageOp(&t, k->a4_4_ucColor[s]);
        r3g_vPut(&t, "        float3 rgb = saturate(r.rgb);\n        float al = cur.a;\n");
        if (k->a4_4_ucAlpha[s][0] > 1) {
            r3g_vStageOp(&t, k->a4_4_ucAlpha[s]);
            r3g_vPut(&t, "        al = saturate(r.a);\n");
        }
        r3g_vPut(&t, k->a4_ucResult[s] == 5 ? "        temp = float4(rgb, al);\n" : "        cur = float4(rgb, al);\n");
        r3g_vPut(&t, "    }\n");
    }
    if (k->bSpecular)
        r3g_vPut(&t, "    cur.rgb = saturate(cur.rgb + vSpe.rgb);\n");
    if (k->eFog == 1)
        r3g_vPut(&t, "    cur.rgb = lerp(uFogC.rgb, cur.rgb, saturate(vFog));\n");
    else if (k->eFog == 2) {
        if (k->eFogMode == 3)
            r3g_vPut(&t, "    float f = (uFogP.y - vFog) / max(uFogP.y - uFogP.x, 1e-6);\n");
        else if (k->eFogMode == 1)
            r3g_vPut(&t, "    float f = exp(-vFog * uFogP.z);\n");
        else if (k->eFogMode == 2)
            r3g_vPut(&t, "    float f = exp(-(vFog * uFogP.z) * (vFog * uFogP.z));\n");
        else
            r3g_vPut(&t, "    float f = 1.0;\n");
        r3g_vPut(&t, "    cur.rgb = lerp(uFogC.rgb, cur.rgb, saturate(f));\n");
    }
    if (k->eAlphaFunc == 1)
        r3g_vPut(&t, "    discard;\n");
    else if (k->eAlphaFunc >= 2 && k->eAlphaFunc <= 7)
        r3g_vPut(&t, "    if (!(floor(cur.a * 255.0 + 0.5) %s uFogP.w))\n        discard;\n", a8_szCmp[k->eAlphaFunc]);
    r3g_vPut(&t, "    return cur;\n}\n");
    return t.n;
}

const char R3G_szClearVertex[] =
    "void main(float2 aPos : POSITION, uniform float4 uClear, out float4 oPos : POSITION)\n"
    "{\n    oPos = float4(aPos, uClear.x, 1.0);\n}\n";
const char R3G_szClearFragment[] =
    "float4 main(uniform float4 uColor) : COLOR\n{\n    return uColor;\n}\n";
/* Recopie de l'image (R3REN_CopyBackbuffer) : position normalisée et coordonnées de texture, lecture au point
 * EN: Image copy (R3REN_CopyBackbuffer): normalized position and texture coordinates, point sampling */
const char R3G_szCopyVertex[] =
    "void main(float2 aPos : POSITION, float2 aTex : TEXCOORD0, out float4 oPos : POSITION, out float2 oTex : TEXCOORD0)\n"
    "{\n    oPos = float4(aPos, 0.5, 1.0);\n    oTex = aTex;\n}\n";
const char R3G_szCopyFragment[] =
    "float4 main(float2 vTex : TEXCOORD0, uniform sampler2D uTex : TEXUNIT0) : COLOR\n{\n    return tex2D(uTex, vTex);\n}\n";

/* ---- compilation et cache ---- | EN: ---- compilation and cache ---- */
static int r3g_iCompiler = -1;   /* -1 inconnu, 0 absent, 1 chargé | EN: -1 unknown, 0 absent, 1 loaded */
static uint32_t r3g_ulCompiled, r3g_ulFromCache;
static double r3g_dCompileMs;

static void *r3g_p_vAlloc(unsigned int ulSize) { return malloc(ulSize); }

int R3G_bCompilerReady(void)
{
    static const char *const a2_szPath[2] = {"ur0:data/libshacccg.suprx", "ur0:data/external/libshacccg.suprx"};
    if (r3g_iCompiler >= 0)
        return r3g_iCompiler;
    r3g_iCompiler = 0;
    for (int i = 0; i < 2 && !r3g_iCompiler; i++) {
        SceUID uid = sceKernelLoadStartModule(a2_szPath[i], 0, NULL, 0, NULL, NULL);
        if (uid >= 0) {
            r3g_iCompiler = 1;
            sceShaccCgSetDefaultAllocator(r3g_p_vAlloc, free);
            fprintf(stderr, "[gxm] compilateur de nuanceurs : %s (%s)\n", a2_szPath[i], sceShaccCgGetVersionString());
        }
    }
    if (!r3g_iCompiler)
        fprintf(stderr, "[gxm] libshacccg.suprx introuvable dans ur0:data : seuls les nuanceurs déjà en cache "
                        "serviront (voir docs/portage_natif.md, « PS Vita »)\n");
    return r3g_iCompiler;
}

void R3G_vCompileStats(uint32_t *p_ulCompiled, uint32_t *p_ulFromCache, double *p_dMs)
{
    *p_ulCompiled = r3g_ulCompiled;
    *p_ulFromCache = r3g_ulFromCache;
    *p_dMs = r3g_dCompileMs;
}

static uint64_t r3g_ullHash(const char *p, size_t n, uint64_t h)
{
    for (size_t i = 0; i < n; i++)
        h = (h ^ (uint8_t)p[i]) * 0x100000001b3ull;
    return h;
}

/* Source unique d'une compilation : le compilateur le demande par son nom
 * EN: Single source of a compilation: the compiler requests it by its name */
static SceShaccCgSourceFile r3g_stSource;
static SceShaccCgSourceFile *r3g_p_stOpen(const char *szName, const SceShaccCgSourceLocation *p_stFrom,
                                          const SceShaccCgCompileOptions *p_stOptions, const char **p_szError)
{
    (void)szName; (void)p_stFrom; (void)p_stOptions; (void)p_szError;
    return &r3g_stSource;
}

static void r3g_vCachePath(char *szPath, size_t ulSize, uint64_t ullHash, int bMakeDir)
{
    snprintf(szPath, ulSize, "%s%cshaders", R3SYS_UserDir(), R3SYS_PathSeparator());
    if (bMakeDir)
        R3SYS_PathMakeDir(szPath);
    snprintf(szPath + strlen(szPath), ulSize - strlen(szPath), "%c%016llx.gxp", R3SYS_PathSeparator(),
             (unsigned long long)ullHash);
}

void *R3G_p_vCompile(const char *szSource, size_t ulLen, int bFragment)
{
    char szPath[600];
    uint64_t ullHash = r3g_ullHash(szSource, ulLen, 0xcbf29ce484222325ull ^ (uint64_t)bFragment);
    R3SYS_File *f;
    void *p_vProgram = NULL;
    uint64_t t0;
    /* cache : le nom est le hachage du source (et du profil)
     * EN: cache: the name is the hash of the source (and of the profile) */
    r3g_vCachePath(szPath, sizeof szPath, ullHash, getenv("R3_GXM_SRC") != NULL);
    if (getenv("R3_GXM_SRC") != NULL) {        /* mise au point : source à côté du programme (<hachage>.gxp.cg)
                                                * EN: debugging: source next to the program (<hash>.gxp.cg) */
        char szSrc[620];
        R3SYS_File *o;
        snprintf(szSrc, sizeof szSrc, "%s.cg", szPath);
        if ((o = R3SYS_FileOpen(szSrc, "wb")) != NULL) {
            R3SYS_FileWrite(o, szSource, ulLen);
            R3SYS_FileClose(o);
        }
    }
    f = R3SYS_FileOpen(szPath, "rb");
    if (f != NULL) {
        int64_t llSize;
        R3SYS_FileSeek(f, 0, 2);
        llSize = R3SYS_FileTell(f);
        R3SYS_FileSeek(f, 0, 0);
        if (llSize > 16 && llSize < (1 << 20) && (p_vProgram = malloc((size_t)llSize)) != NULL &&
            R3SYS_FileRead(f, p_vProgram, (size_t)llSize) != (size_t)llSize) {
            free(p_vProgram);
            p_vProgram = NULL;
        }
        R3SYS_FileClose(f);
        if (p_vProgram != NULL) {
            r3g_ulFromCache++;
            return p_vProgram;
        }
    }
    if (!R3G_bCompilerReady())
        return NULL;
    t0 = R3SYS_TimeMonotonicUs();
    {
        SceShaccCgCompileOptions stOptions;
        SceShaccCgCallbackList stCallbacks;
        const SceShaccCgCompileOutput *p_stOut;
        r3g_stSource.fileName = bFragment ? "r3_fragment.cg" : "r3_vertex.cg";
        r3g_stSource.text = szSource;
        r3g_stSource.size = (SceUInt32)ulLen;
        sceShaccCgInitializeCompileOptions(&stOptions);
        stOptions.mainSourceFile = r3g_stSource.fileName;
        stOptions.targetProfile = bFragment ? SCE_SHACCCG_PROFILE_FP : SCE_SHACCCG_PROFILE_VP;
        stOptions.entryFunctionName = "main";
        stOptions.locale = SCE_SHACCCG_ENGLISH;
        stOptions.optimizationLevel = 3;
        stOptions.useFastmath = 1;
        stOptions.useFastint = 1;
        sceShaccCgInitializeCallbackList(&stCallbacks, SCE_SHACCCG_TRIVIAL);
        stCallbacks.openFile = r3g_p_stOpen;
        p_stOut = sceShaccCgCompileProgram(&stOptions, &stCallbacks, 0);
        if (p_stOut != NULL && p_stOut->programData != NULL && p_stOut->programSize > 0) {
            p_vProgram = malloc(p_stOut->programSize);
            if (p_vProgram != NULL) {
                memcpy(p_vProgram, p_stOut->programData, p_stOut->programSize);
                r3g_vCachePath(szPath, sizeof szPath, ullHash, 1);
                f = R3SYS_FileOpen(szPath, "wb");
                if (f != NULL) {
                    R3SYS_FileWrite(f, p_vProgram, p_stOut->programSize);
                    R3SYS_FileClose(f);
                }
            }
        } else {
            static int lSaid;
            if (lSaid++ < 8) {
                fprintf(stderr, "[gxm] échec de compilation du nuanceur %s :\n%.*s\n", r3g_stSource.fileName,
                        (int)ulLen, szSource);
                for (int i = 0; p_stOut != NULL && i < p_stOut->diagnosticCount; i++)
                    fprintf(stderr, "[gxm]   ligne %u : %s\n",
                            p_stOut->diagnostics[i].location ? p_stOut->diagnostics[i].location->lineNumber : 0u,
                            p_stOut->diagnostics[i].message);
            }
        }
        if (p_stOut != NULL)
            sceShaccCgDestroyCompileOutput(p_stOut);
    }
    r3g_ulCompiled++;
    r3g_dCompileMs += (double)(R3SYS_TimeMonotonicUs() - t0) / 1000.0;
    return p_vProgram;
}
