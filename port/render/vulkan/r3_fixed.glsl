// port/render/vulkan/r3_fixed.glsl — bloc commun aux nuanceurs du pipeline fixe de Direct3D 8 (inclus par
// r3_fixed.vert et r3_fixed.frag). Disposition std140, identique à r3v_tdstUniforms (r3_render_vulkan.c).

struct R3Light {
    vec4 diffuse, specular, ambient;
    vec4 position;          // xyz (espace du monde), w : type (1 point, 2 projecteur, 3 directionnelle)
    vec4 direction;         // xyz, w : portée
    vec4 atten;             // atténuations 0, 1, 2, décroissance du projecteur
    vec4 spot;              // cos(theta / 2), cos(phi / 2)
};

layout(set = 0, binding = 0, std140) uniform R3Uniforms {
    mat4 world, view, proj;
    mat4 texMat[4];
    vec4 viewport;          // x, y, largeur, hauteur (points de la cible)
    vec4 target;            // largeur, hauteur de la cible, facteur des abscisses (2D sur écran large)
    vec4 ambient;           // D3DRS_AMBIENT
    vec4 matDiffuse, matAmbient, matSpecular, matEmissive;   // matSpecular.w : puissance
    vec4 fog;               // début, fin, densité
    vec4 fogColor;
    vec4 tfactor;
    vec4 alphaRef;          // x : référence (0 à 255)
    ivec4 flags;            // x : bits R3F_…, y : nombre de lumières, z : mode de brouillard, w : fonction du test alpha
    ivec4 matSrc;           // sources diffuse, spéculaire, ambiante, émise (D3DMCS_…)
    ivec4 texDims;          // composantes des jeux de coordonnées 0 à 3 (0 : absent)
    ivec4 stageColor[4];    // opération, arguments 1, 2, 0
    ivec4 stageAlpha[4];
    ivec4 stageTex[4];      // jeu, génération, drapeaux de transformation, argument résultat | texture liée << 8
    R3Light lights[8];
} u;

#define R3F_PRETRANSFORMED  1
#define R3F_LIGHTING        2
#define R3F_COLORVERTEX     4
#define R3F_NORMALIZE       8
#define R3F_SPECULAR        16
#define R3F_FOG             32
#define R3F_HAS_DIFFUSE     64
#define R3F_HAS_SPECULAR    128
#define R3F_HAS_NORMAL      256
#define R3F_LOCALVIEWER     512
#define R3F_TABLEFOG        1024
#define R3F_RANGEFOG        2048
