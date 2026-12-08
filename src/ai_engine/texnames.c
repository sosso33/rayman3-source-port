/*
 * texnames.c — liste des noms de textures retirées des matériaux (au plus 50 noms de 255 octets, sans doublon).
 */
#include "../gli/gli.h"
#include "../tex/tex.h"
#include "../platform/r3_port.h"

#define C_ulMaxRemovedTextures 50
#define C_ulTextureNameSize 255

extern ubiU32 GLI_g_ulNbRemovedTextureNames;
extern char GLI_g_a_szRemovedTextureNames[C_ulMaxRemovedTextures][C_ulTextureNameSize];

/* 0x176de0 — inscrit le nom de fichier de chaque texture du matériau (4 étages) qui n'est pas encore dans la
 * liste */
void fn_RemoveTextureFromMaterial(GLI_tdstMaterial *p_stMaterial)
{
    ubiU32 ulStage;
    ubiU32 i;
    ubiS32 bFound;
    GLI_tdstTexture *p_stTexture;

    for (ulStage = 0; ulStage < GLI_C_lNbMaxTextureStages; ulStage++) {
        p_stTexture = p_stMaterial->a_stMultiMaterial[ulStage].pst_Texture;
        if (p_stTexture == NULL || p_stTexture->a128_cFileName[0] == 0)
            continue;
        if (GLI_g_ulNbRemovedTextureNames >= C_ulMaxRemovedTextures)
            continue;
        bFound = 0;
        for (i = 0; i < GLI_g_ulNbRemovedTextureNames && bFound == 0; i++) {
            if (strcmp(GLI_g_a_szRemovedTextureNames[i], p_stTexture->a128_cFileName) == 0)
                bFound = 1;
        }
        if (bFound == 0)
            strcpy(GLI_g_a_szRemovedTextureNames[GLI_g_ulNbRemovedTextureNames++], p_stTexture->a128_cFileName);
    }
}
