/* port/glue/r3_teleport.c — mise au point (natif seulement) : téléportation d'un perso pour atteindre un lieu d'un
 * niveau sans le jouer.
 * R3_TELEPORT=image:x,y,z[;image:x,y,z…] : de l'image n (compteur des Present, celui de R3_RENDER_CAPTURE) à n + 600, le
 * perso nommé R3_TELEPORT_WHO (défaut Rayman) est déplacé en (x, y, z) dans le monde s'il en est à plus de 15 m, mécanique comprise
 * (fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation, comme les téléportations des scripts). La caméra
 * suit d'elle-même. Rien ne change dans src/.
 *
 * EN: port/glue/r3_teleport.c — debugging (native only): teleporting a character to reach a place in a level
 * without playing it.
 * R3_TELEPORT=frame:x,y,z[;frame:x,y,z…]: from frame n (Present counter, that of R3_RENDER_CAPTURE) to
 * n + 600, the character named R3_TELEPORT_WHO (default Rayman) is moved to (x, y, z) in the world if it is
 * more than 15 m from it, mechanics included
 * (fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation, like script teleportations). The camera
 * follows by itself. Nothing changes in src/. */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/gam/gam_object.h"
#include "../../src/ai/ai.h"
#include "../../src/mth/mth.h"
#include "../../src/mat/mat.h"
#include <stdio.h>
char *getenv(const char *);
#include <string.h>

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lType);
void fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta);

void R3TP_vEachFrame(unsigned ulFrame)
{
    const char *s = getenv("R3_TELEPORT"), *szWho = getenv("R3_TELEPORT_WHO");
    HIE_tdstSuperObject *hSO;
    if (s == NULL || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9)
        return;
    if (szWho == NULL)
        szWho = "Rayman";
    while (*s) {
        unsigned n;
        float x, y, z;
        /* de l'image n à n + 600 : Rayman (re)placé tant qu'il est à plus de 15 m du point (une cinématique en cours
         * peut le ramener à sa place)
         * EN: from frame n to n + 600: Rayman (re)placed as long as he is more than 15 m from the point (a running
         * cinematic may bring him back to his place) */
        if (sscanf(s, "%u:%f,%f,%f", &n, &x, &y, &z) == 4 && ulFrame >= n && ulFrame <= n + 600) {
            for (hSO = GAM_g_hDynamicWorld->hFirstElement; hSO != NULL; hSO = hSO->hNextBrother) {
                tdstEngineObject *p_stObj = M_hEngineObject(hSO);
                const char *szN = NULL;
                MAT_tdstTransformation *m;
                MTH3D_tdstVector stD;
                if (p_stObj == NULL || p_stObj->h_StandardGame == NULL || hSO->hGlobalMatrix == NULL)
                    continue;
                szN = fn_szFindPersonalTypeNameOfPersonalType(p_stObj->h_StandardGame->otObjectPersonalType);
                if (szN == NULL || strcmp(szN, szWho) != 0)
                    continue;
                m = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
                stD.xX = x - m->stTransformMatrix.stCol_3.xX;
                stD.xY = y - m->stTransformMatrix.stCol_3.xY;
                stD.xZ = z - m->stTransformMatrix.stCol_3.xZ;
                if (stD.xX * stD.xX + stD.xY * stD.xY < 15.0f * 15.0f)
                    break;
                if (p_stObj->h_Dynam != NULL)
                    fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(hSO, &stD);
                printf("[R3_TELEPORT] image %u : %s -> (%.2f %.2f %.2f)\n", ulFrame, szN, x, y, z);
                fflush(stdout);
                break;
            }
        }
        s = strchr(s, ';');
        if (s == NULL)
            break;
        s++;
    }
}

/* R3_DRIVERINFO=n : à l'image n, mots de GLI_DX8_g_stDriverInfo (à comparer à un instantané de l'original)
 * EN: R3_DRIVERINFO=n: at frame n, words of GLI_DX8_g_stDriverInfo (to compare with a snapshot of the original) */
#include "../../src/gli/gli_dx8.h"
#include "../../src/gli/gli.h"
void R3TP_vDriverInfo(unsigned ulFrame)
{
    const char *s = getenv("R3_DRIVERINFO");
    extern float GLI_g_a512_xOverLightCoef[];
    if (s == NULL || (unsigned)atoi(s) != ulFrame)
        return;
    printf("[R3_DRIVERINFO]");
    for (unsigned i = 0; i < sizeof GLI_DX8_g_stDriverInfo / 4; i++)
        printf(" %x", ((const ubiU32 *)&GLI_DX8_g_stDriverInfo)[i]);
    printf("\n[R3_DRIVERINFO] miroir %d effets %x %x", (int)GLI_BIG_GLOBALS->lDrawMirrorMode,
           (unsigned)GLI_BIG_GLOBALS->ulSFXOptions, (unsigned)GLI_BIG_GLOBALS->ulSFXCaps);
    printf("\n[R3_DRIVERINFO] surbrillance %.3f %.3f %.3f %.3f\n", GLI_g_a512_xOverLightCoef[1],
           GLI_g_a512_xOverLightCoef[100], GLI_g_a512_xOverLightCoef[255], GLI_g_a512_xOverLightCoef[300]);
    fflush(stdout);
}

/* R3_DRIVERINFO, suite : miroirs de chaque secteur (types 0x10, 0x40, 0x200) et bit « sans miroir »
 * EN: R3_DRIVERINFO, continued: mirrors of each sector (types 0x10, 0x40, 0x200) and "no mirror" bit */
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
static int r3tp_iCountMirrors(HIE_tdstSuperObject *hSO, int iDepth)
{
    int n = (hSO->ulTypeOfLinkedObject & 0x250u) != 0;
    if (n)
        printf("[R3_DRIVERINFO]     miroir type %x profondeur %d volume %p drapeaux %x\n", (unsigned)hSO->ulTypeOfLinkedObject,
               iDepth, hSO->hVisualBoundingVolume, (unsigned)hSO->ulFlags);
    for (HIE_tdstSuperObject *c = hSO->hFirstElement; c != NULL; c = c->hNextBrother)
        n += r3tp_iCountMirrors(c, iDepth + 1);
    return n;
}
void R3TP_vMirrors(unsigned ulFrame)
{
    const char *s = getenv("R3_DRIVERINFO");
    int i = 0;
    if (s == NULL || (unsigned)atoi(s) != ulFrame || GAM_g_hSectorWorld == NULL)
        return;
    for (HIE_tdstSuperObject *h = GAM_g_hSectorWorld->hFirstElement; h != NULL; h = h->hNextBrother, i++) {
        printf("[R3_DRIVERINFO] secteur %d masque %x\n", i, (unsigned)h->lDrawModeMask);
        printf("[R3_DRIVERINFO]   %d miroirs\n", r3tp_iCountMirrors(h, 0));
    }
    fflush(stdout);
}

/* 3 pendant l'envoi de l'objet d'un miroir (SCT_fn_vSendMirrorObject : HIE_g_bDrawIPOMirrors, liste comprise), pour
 * les sondes de d3d8.c
 * EN: 3 while sending the object of a mirror (SCT_fn_vSendMirrorObject: HIE_g_bDrawIPOMirrors, list included), for
 * the probes of d3d8.c */
extern ubiU8 HIE_g_bDrawIPOMirrors;
int R3TP_iMirrorMode(void)
{
    return HIE_g_bDrawIPOMirrors ? 3 : 0;
}
