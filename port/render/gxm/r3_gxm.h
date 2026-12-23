/*
 * port/render/gxm/r3_gxm.h — interne au dorsal GXM (PS Vita) : clés des nuanceurs et leur fabrication.
 *
 * Le pipeline fixe de Direct3D 8 est rendu par des nuanceurs Cg écrits pour chaque combinaison d'état (clés
 * ci-dessous), compilés sur la console par le compilateur de Sony (libshacccg.suprx, extrait de la console par
 * l'utilisateur : ur0:data/libshacccg.suprx) et gardés en cache dans R3SYS_UserDir()/shaders : un nuanceur n'est
 * compilé qu'une fois par console. Contrairement au dorsal Vulkan (un nuanceur général et des constantes de
 * spécialisation), le GPU de la Vita paie chaque branche : tout ce que l'état fixe est écrit en dur dans le source.
 * Les calculs sont ceux de port/render/vulkan/r3_fixed.vert et r3_fixed.frag (référence).
 *
 * EN: port/render/gxm/r3_gxm.h — internal to the GXM backend (PS Vita): shader keys and their making.
 *
 * The Direct3D 8 fixed pipeline is rendered by Cg shaders written for each state combination (keys below),
 * compiled on the console by Sony's compiler (libshacccg.suprx, extracted from the console by the user:
 * ur0:data/libshacccg.suprx) and cached in R3SYS_UserDir()/shaders: a shader is only compiled once per console.
 * Unlike the Vulkan backend (one general shader and specialization constants), the Vita GPU pays for every
 * branch: everything the state fixes is hard-coded in the source. The computations are those of
 * port/render/vulkan/r3_fixed.vert and r3_fixed.frag (reference).
 */
#ifndef R3_GXM_H
#define R3_GXM_H

#include <stddef.h>
#include <stdint.h>

/* Brouillard calculé par le nuanceur de sommets (sortie TEXCOORD4)
 * EN: Fog computed by the vertex shader (output TEXCOORD4) */
enum {
    R3G_VFOG_NONE,        /* pas de brouillard | EN: no fog */
    R3G_VFOG_ONE,         /* facteur 1 (sommets transformés sans spéculaire, ou brouillard de table)
                           * EN: factor 1 (transformed vertices without specular, or table fog) */
    R3G_VFOG_SPECALPHA,   /* sommets transformés : alpha du spéculaire | EN: transformed vertices: specular alpha */
    R3G_VFOG_DISTANCE,    /* brouillard de table : distance, le facteur est calculé par point
                           * EN: table fog: distance, the factor is computed per pixel */
    R3G_VFOG_EXP, R3G_VFOG_EXP2, R3G_VFOG_LINEAR
};

/* Clé d'un nuanceur de sommets. Octets à zéro hors des champs utilisés (comparée et hachée octet par octet).
 * EN: Key of a vertex shader. Bytes zero outside the fields used (compared and hashed byte by byte). */
typedef struct R3G_VsKey {
    uint8_t bPre;                  /* sommets déjà transformés (D3DFVF_XYZRHW)
                                    * EN: already transformed vertices (D3DFVF_XYZRHW) */
    uint8_t bLight;                /* éclairage par sommet | EN: per-vertex lighting */
    uint8_t ucNbLights;            /* lumières allumées (0 à 8) | EN: lights on (0 to 8) */
    uint8_t ucFlags;               /* R3G_VS_… */
    uint16_t uwLightTypes;         /* 2 bits par lumière : 1 point, 2 projecteur, 3 directionnelle
                                    * EN: 2 bits per light: 1 point, 2 spot, 3 directional */
    uint8_t a4_ucMatSrc[4];        /* sources diffuse, spéculaire, ambiante, émise (D3DMCS_…)
                                    * EN: diffuse, specular, ambient, emissive sources (D3DMCS_…) */
    uint8_t a8_ucAttr[8];          /* R3REN_TYPE_… de chaque attribut (R3REN_ATTR_…)
                                    * EN: R3REN_TYPE_… of each attribute (R3REN_ATTR_…) */
    uint8_t eFog;                  /* R3G_VFOG_… */
    uint8_t ucTexOut;              /* bit s : coordonnées de l'étage s sorties ; bit s + 4 : sur 4 composantes
                                    * EN: bit s: coordinates of stage s output; bit s + 4: with 4 components */
    uint8_t a4_ucTexGen[4];        /* génération (0 jeu, 1 normale, 2 position, 3 reflet)
                                    * EN: generation (0 set, 1 normal, 2 position, 3 reflection) */
    uint8_t a4_ucTexIdx[4];        /* jeu de coordonnées lu | EN: coordinate set read */
    uint8_t a4_ucTexXf[4];         /* composantes de la matrice de texture (0 : aucune)
                                    * EN: components of the texture matrix (0: none) */
} R3G_VsKey;
#define R3G_VS_COLORVERTEX 1
#define R3G_VS_NORMALIZE 2
#define R3G_VS_SPECULAR 4
#define R3G_VS_LOCALVIEWER 8
#define R3G_VS_RANGEFOG 16

/* Clé d'un nuanceur de points | EN: Key of a pixel shader */
typedef struct R3G_FsKey {
    uint8_t a4_4_ucColor[4][4];    /* opération, arguments 1, 2, 0 (D3DTOP_…, D3DTA_…)
                                    * EN: operation, arguments 1, 2, 0 (D3DTOP_…, D3DTA_…) */
    uint8_t a4_4_ucAlpha[4][4];
    uint8_t a4_ucResult[4];        /* 1 courant, 5 D3DTA_TEMP | EN: 1 current, 5 D3DTA_TEMP */
    uint8_t a4_ucProjN[4];         /* coordonnées projetées : composante de division (2 à 4), 0 sinon
                                    * EN: projected coordinates: divisor component (2 to 4), 0 otherwise */
    uint8_t ucNbStages;            /* étages actifs (avant le premier D3DTOP_DISABLE)
                                    * EN: active stages (before the first D3DTOP_DISABLE) */
    uint8_t ucTexOut;              /* comme R3G_VsKey.ucTexOut : étages qui lisent leur texture
                                    * EN: like R3G_VsKey.ucTexOut: stages that read their texture */
    uint8_t bSpecular;             /* spéculaire ajouté | EN: specular added */
    uint8_t eFog;                  /* 0 aucun, 1 facteur du sommet, 2 de table (mode eFogMode)
                                    * EN: 0 none, 1 vertex factor, 2 table (mode eFogMode) */
    uint8_t eFogMode;              /* D3DFOG_EXP 1, EXP2 2, LINEAR 3 */
    uint8_t eAlphaFunc;            /* D3DCMP_… ; 0 ou 8 : aucun rejet | EN: D3DCMP_…; 0 or 8: no rejection */
    uint8_t bClipX;                /* 2D recadrée sur écran large : points hors de la bande 4:3 rejetés (uClip)
                                    * EN: reframed 2D on widescreen: pixels outside the 4:3 band rejected (uClip) */
    uint8_t ucPad;
} R3G_FsKey;

/* Source Cg d'un nuanceur (écrit dans szOut, ulSize octets) ; rend la longueur
 * EN: Cg source of a shader (written into szOut, ulSize bytes); returns the length */
size_t R3G_ulWriteVertexSource(const R3G_VsKey *k, char *szOut, size_t ulSize);
size_t R3G_ulWriteFragmentSource(const R3G_FsKey *k, char *szOut, size_t ulSize);
/* Nuanceurs d'effacement : position en coordonnées normalisées et profondeur, couleur uniforme
 * EN: Clear shaders: position in normalized coordinates and depth, uniform color */
extern const char R3G_szClearVertex[], R3G_szClearFragment[];
/* Nuanceurs de recopie de l'image : position normalisée et coordonnées de texture
 * EN: Image copy shaders: normalized position and texture coordinates */
extern const char R3G_szCopyVertex[], R3G_szCopyFragment[];

/* Programme compilé (SceGxmProgram, alloué par malloc) pour le source donné : cache sur la carte mémoire, sinon
 * compilateur de la console. NULL si impossible (message une fois). bFragment : profil des points.
 * EN: Compiled program (SceGxmProgram, allocated by malloc) for the given source: cache on the memory card,
 * otherwise the console's compiler. NULL if impossible (message once). bFragment: pixel profile. */
void *R3G_p_vCompile(const char *szSource, size_t ulLen, int bFragment);
/* 1 si le compilateur est chargé ou chargeable (sinon seul le cache sert)
 * EN: 1 if the compiler is loaded or loadable (otherwise only the cache is used) */
int R3G_bCompilerReady(void);
/* Nombre de compilations et temps passé (ms), pour les statistiques
 * EN: Number of compilations and time spent (ms), for the statistics */
void R3G_vCompileStats(uint32_t *p_ulCompiled, uint32_t *p_ulFromCache, double *p_dMs);

#endif
