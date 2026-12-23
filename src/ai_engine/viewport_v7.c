/*
 * viewport_v7.c — fenêtres de rendu du jeu et des objets fixes : création (attributs par défaut, partie propre au
 * pilote, caméra GLI des objets fixes) et changement de taille ou de position en cours de jeu.
 * EN: viewport_v7.c — render windows of the game and of the fixed objects: creation (default attributes, part
 * specific to the driver, GLI camera of the fixed objects) and change of size or position during the game.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_uwErmCallerEngine 48
#define C_uwErmErrorViewport 40               /* création ou attributs d'une fenêtre refusés (supposé)
                                               * EN: creation or attributes of a window refused (assumed) */

#define C_ulDefaultPercent 100
#define C_ulPerMilleMax 1000
#define C_lFixCameraType 103                  /* type de caméra GLI des fenêtres des objets fixes (supposé)
                                               * EN: GLI camera type of the fixed objects windows (assumed) */
#define C_xFixCameraAspect 1.5f
#define C_xFixCameraRatio 0.75f
#define C_xFixCameraNear 0.1f
#define C_xFixCameraFar 1000.0f
#define C_xFixCameraDistance 5.0f             /* caméra placée à 5 sur l'axe Z, puis tournée (supposé)
                                               * EN: camera placed at 5 on the Z axis, then rotated (assumed) */
#define C_xPiOver2 1.5707963705062866f
#define C_xPi 3.1415927410125732f

#define C_ulViewportOfGame 1                  /* fn_vChangeViewPortPercent : fenêtre du jeu (sinon des objets fixes)
                                               * EN: fn_vChangeViewPortPercent: game window (otherwise fixed objects
                                               * one) */
/* Ce qui change (fn_vChangeViewPortPercent) | EN: What changes (fn_vChangeViewPortPercent) */
#define C_ulChangeSizePercent 1
#define C_ulChangeBordersPerMille 2
#define C_ulChangeOffset 3
#define C_ulChangeOffsetPerMilleOfViewport 4
#define C_ulChangeOffsetPercentOfDevice 5
#define C_lPerMille 1000
#define C_lPercent 100
#define C_ulWaitForever 0xffffffffu

typedef struct GLI_tdstCamera_ GLI_tdstCamera;
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lUnknown, ubiU8 ucA, ubiU8 ucB, char *szMessage);
MTH_tdxReal GLI_xCreateCamera(GLI_tdstCamera **p_hCamera, ubiS32 lMode);
MTH_tdxReal GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAspect, MTH_tdxReal xRatio);
MTH_tdxReal GLI_xSetCameraNearFar(GLI_tdstCamera *p_stCam, MTH_tdxReal xNear, MTH_tdxReal xFar);
double GLI_xGetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix);
double GLI_xSetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);
ubiS16 GLI_xSetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);
void GLI_fn_vSetCameraMirrorMode(GLI_tdstCamera *p_stCam, ubiU8 ucMirrored);
void GLI_xGetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera **p_p_stCam);
ACP_tdxBool GLD_bCreateViewport(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt, ubiS16 *p_hVp);
ACP_tdxBool GLD_bGiveSpecificAttributesToViewport(ubiS16 hDev, ubiS16 hVp, void *p_vSpecific);
ACP_tdxBool GLD_bSetViewportPosition(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt);

void fn_vCreateGameViewPort(ubiU8 ucViewport);

/* Erreur de création d'une fenêtre | EN: Error creating a window */
static void fn_vViewportError(void)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(C_uwErmCallerEngine, GAM_g_ucModuleId, 0, C_uwErmErrorViewport, -1, 255, 255, NULL);
}

/* Attributs par défaut : pleine taille, bords à 0 et 1000 millièmes, sans décalage
 * EN: Default attributes: full size, edges at 0 and 1000 thousandths, no offset */
static void fn_vSetDefaultViewportAttributes(GLD_tdstViewportAttributes *p_stVpt)
{
    p_stVpt->ulWidthPercent = C_ulDefaultPercent;
    p_stVpt->ulHeightPercent = C_ulDefaultPercent;
    p_stVpt->ulTopPerMille = 0;
    p_stVpt->ulBottomPerMille = C_ulPerMilleMax;
    p_stVpt->ulLeftPerMille = 0;
    p_stVpt->ulRightPerMille = C_ulPerMilleMax;
    p_stVpt->lLeft = 0;
    p_stVpt->lTop = 0;
}

/* 0x1b1df0 — crée la fenêtre de rendu du jeu ucViewport sur le périphérique d'affichage
 * EN: creates the game render window ucViewport on the display device */
void fn_vCreateGameViewPort(ubiU8 ucViewport)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLD_tdstViewportAttributes *p_stVpt = &p_stEngine->a_stViewportAttributes[ucViewport];

    fn_vSetDefaultViewportAttributes(p_stVpt);
    if (!GLD_bCreateViewport(p_stEngine->swDisplayDevice, p_stVpt, &p_stEngine->a_swViewport[ucViewport]))
        fn_vViewportError();
    p_stEngine->a_stViewportSpecific[ucViewport].p_stCam = NULL;
    p_stEngine->a_stViewportSpecific[ucViewport].xUnknown04 = 0.0f;
    if (!GLD_bGiveSpecificAttributesToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport],
                                               &p_stEngine->a_stViewportSpecific[ucViewport]))
        fn_vViewportError();
    GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport], p_stVpt);
}

/* 0x1b1f60 — crée la fenêtre des objets fixes ucViewport, sa caméra GLI si elle n'existe pas (à 5 sur l'axe Z,
 * tournée d'un quart de tour autour de X et d'un demi-tour autour de Z), puis la fenêtre du jeu de même rang
 * EN: creates the fixed objects window ucViewport, its GLI camera if it does not exist (at 5 on the Z axis,
 * rotated by a quarter turn around X and a half turn around Z), then the game window of the same rank */
void fn_vCreateViewPort(ubiU8 ucViewport)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLD_tdstViewportAttributes *p_stVpt = &p_stEngine->a_stFixViewportAttributes[ucViewport];
    GLI_tdstCamera *p_stCamera;

    fn_vSetDefaultViewportAttributes(p_stVpt);
    if (!GLD_bCreateViewport(p_stEngine->swDisplayDevice, p_stVpt, &p_stEngine->a_swFixViewport[ucViewport]))
        fn_vViewportError();
    if (!GLD_bGiveSpecificAttributesToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport],
                                               &p_stEngine->a_stFixViewportSpecific[ucViewport]))
        fn_vViewportError();
    GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport], p_stVpt);

    if (p_stEngine->a_hFixViewportCamera[ucViewport] == NULL) {
        MAT_tdstTransformation stMatrix;
        MAT_tdstTransformation stRotation;
        MTH3D_tdstVector stPosition;
        GLI_tdstCamera *p_stNewCamera;

        GLI_xCreateCamera(&p_stCamera, C_lFixCameraType);
        p_stEngine->a_hFixViewportCamera[ucViewport] = p_stCamera;
        GLI_xSetCameraAspectAndRatio(p_stCamera, C_xFixCameraAspect, C_xFixCameraRatio);
        GLI_xSetCameraNearFar(p_stCamera, C_xFixCameraNear, C_xFixCameraFar);
        p_stNewCamera = p_stCamera;
        GLI_xGetCameraMatrix(p_stNewCamera, &stMatrix);
        stPosition.xX = 0.0f;
        stPosition.xY = 0.0f;
        stPosition.xZ = C_xFixCameraDistance;
        MAT_fn_vSetIdentity(&stMatrix);
        /* translation posée en ligne (MAT_fn_vSetTranslation) | EN: translation set inline (MAT_fn_vSetTranslation) */
        if (stMatrix.eType == MAT_C_ucIdentityMatrix)
            stMatrix.eType = MAT_C_ucTranslation;
        stMatrix.stTransformMatrix.stCol_3.xX = stPosition.xX;
        stMatrix.stTransformMatrix.stCol_3.xY = stPosition.xY;
        stMatrix.stTransformMatrix.stCol_3.xZ = stPosition.xZ;
        stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
        MAT_fn_vSetXRotation(&stMatrix, C_xPiOver2);
        MAT_fn_vSetIdentity(&stRotation);
        MAT_fn_vSetZRotation(&stRotation, C_xPi);
        MAT_fn_vCompose(&stMatrix, &stRotation, &stMatrix);
        MAT_fn_vNormalize(&stMatrix);
        GLI_xSetCameraMatrix(p_stNewCamera, &stMatrix);
        p_stEngine->a_stFixViewportAttributes[ucViewport].p_vSpecificToXD->p_stCam = p_stCamera;
    }
    GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport],
                                p_stEngine->a_hFixViewportCamera[ucViewport]);
    GLI_xSetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport],
                           p_stEngine->a_hFixViewportCamera[ucViewport]);
    GLI_fn_vSetCameraMirrorMode(p_stEngine->a_hFixViewportCamera[ucViewport], 0);
    fn_vCreateGameViewPort(ucViewport);
}

/* 0x1b1a30 — change la taille ou la position d'une fenêtre (du jeu si ulGameViewport vaut 1, sinon des objets
 * fixes) sous le sémaphore de dessin ; ulMode : 1 taille en % du périphérique, 2 bords de découpe en millièmes
 * (haut, gauche, bas, droite), 3 décalage en pixels (lX, lY), 4 décalage en millièmes de la fenêtre, 5 décalage en
 * % du périphérique
 * EN: changes the size or position of a window (of the game if ulGameViewport is 1, otherwise of the fixed
 * objects) under the drawing semaphore; ulMode: 1 size in % of the device, 2 clipping edges in thousandths
 * (top, left, bottom, right), 3 offset in pixels (lX, lY), 4 offset in thousandths of the window, 5 offset in
 * % of the device */
void fn_vChangeViewPortPercent(ubiU8 ucViewport, ubiU32 ulGameViewport, ubiU32 ulMode, ubiU32 ulWidthPercent,
                               ubiU32 ulHeightPercent, ubiU32 ulTop, ubiU32 ulLeft, ubiU32 ulBottom, ubiU32 ulRight,
                               ubiS32 lX, ubiS32 lY)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    GLI_tdstCamera *p_stCamera;
    GLD_tdstViewportAttributes stVpt;
    GLD_tdstDeviceAttributes stDevice;
    ubiS16 *p_hViewport;

    WaitForSingleObject(p_stEngine->hDrawSemaphore, C_ulWaitForever);
    if (ulGameViewport == C_ulViewportOfGame)
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport], &p_stCamera);
    else
        GLI_xGetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport], &p_stCamera);
    if (p_stCamera != NULL) {
        if (ulGameViewport == C_ulViewportOfGame)
            GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[ucViewport], &stVpt);
        else
            GLD_bGetViewportAttributes(p_stEngine->swDisplayDevice, p_stEngine->a_swFixViewport[ucViewport], &stVpt);

        if (ulMode == C_ulChangeSizePercent) {
            stVpt.ulWidthPercent = ulWidthPercent;
            stVpt.ulHeightPercent = ulHeightPercent;
        } else if (ulMode == C_ulChangeBordersPerMille) {
            stVpt.ulTopPerMille = ulTop;
            stVpt.ulLeftPerMille = ulLeft;
            stVpt.ulBottomPerMille = ulBottom;
            stVpt.ulRightPerMille = ulRight;
        } else if (ulMode == C_ulChangeOffset) {
            stVpt.lLeft = lX;
            stVpt.lTop = lY;
        } else if (ulMode == C_ulChangeOffsetPerMilleOfViewport) {
            stVpt.lLeft = (ubiS32)((ubiU32)lX * stVpt.ulWidth) / C_lPerMille;
            stVpt.lTop = (ubiS32)((ubiU32)lY * stVpt.ulHeight) / C_lPerMille;
        } else if (ulMode == C_ulChangeOffsetPercentOfDevice) {
            /* +0x04 pour X, +0x00 pour Y : les noms supposés ulWidth (+0x00) et ulHeight (+0x04) de
             * GLD_tdstDeviceAttributes sont sans doute inversés (voir fn_vUpdateViewportSizesInPixels)
             * EN: +0x04 for X, +0x00 for Y: the assumed names ulWidth (+0x00) and ulHeight (+0x04) of
             * GLD_tdstDeviceAttributes are probably swapped (see fn_vUpdateViewportSizesInPixels) */
            GLD_bGetDeviceAttributes(p_stEngine->swDisplayDevice, &stDevice);
            stVpt.lLeft = (ubiS32)((ubiU32)lX * stDevice.ulHeight) / C_lPercent;
            stVpt.lTop = (ubiS32)((ubiU32)lY * stDevice.ulWidth) / C_lPercent;
        }

        if (ulGameViewport == C_ulViewportOfGame)
            p_hViewport = &p_stEngine->a_swViewport[ucViewport];
        else
            p_hViewport = &p_stEngine->a_swFixViewport[ucViewport];
        GLD_bSetViewportPosition(p_stEngine->swDisplayDevice, *p_hViewport, &stVpt);
        GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, *p_hViewport, p_stCamera);
    }
    ReleaseSemaphore(p_stEngine->hDrawSemaphore, 1, NULL);
}

/* Fenêtre de rendu telle que l'alloue GLD (GLD_C_ulViewportAllocSize : attributs suivis d'un mot)
 * EN: Render window as GLD allocates it (GLD_C_ulViewportAllocSize: attributes followed by one word) */
typedef struct GLD_tdstViewportAlloc {
    GLD_tdstViewportAttributes stAttributes;  /* +0x00 */
    ubiU32 ulUnknown70;                       /* +0x70 remis à 0 au recalcul des tailles
                                               * EN: +0x70 reset to 0 when the sizes are recomputed */
} GLD_tdstViewportAlloc;

#define C_ulPercentDivisor 100u
#define C_ulPerMilleDivisor 1000u

/* 0x12ddf0 — recalcule les tailles en pixels d'une fenêtre d'après le périphérique : taille (% du périphérique),
 * zone de dessin bornée au périphérique compte tenu du décalage, rectangle de découpe (millièmes de la fenêtre).
 * Périphérique : le mot +0x04 (nommé ulHeight) est la largeur et le mot +0x00 (ulWidth) la hauteur : noms
 * supposés de GLD_tdstDeviceAttributes sans doute inversés. Les champs « Clip » +0x38 à +0x44 reçoivent dans
 * l'ordre haut, bas, gauche, droite (noms supposés de gld.h à revoir).
 *
 * EN: recomputes the pixel sizes of a window from the device: size (% of the device),
 * drawing area bounded to the device given the offset, clipping rectangle (thousandths of the window).
 * Device: word +0x04 (named ulHeight) is the width and word +0x00 (ulWidth) the height: assumed
 * names of GLD_tdstDeviceAttributes probably swapped. The "Clip" fields +0x38 to +0x44 receive in
 * order top, bottom, left, right (assumed names of gld.h to be revised). */
void fn_vUpdateViewportSizesInPixels(GLD_tdstDevice *p_stGLDDevice, GLD_tdstViewportAttributes *p_stVpt)
{
    GLD_tdstDeviceAttributes *p_stDevice = &p_stGLDDevice->stAttributes;
    GLD_tdstViewportAlloc *p_stViewport = (GLD_tdstViewportAlloc *)p_stVpt; /* fenêtre allouée par GLD
                                                                             * EN: window allocated by GLD */
    ubiU32 ulWidth = p_stVpt->ulWidthPercent * (p_stDevice->ulHeight - 1) / C_ulPercentDivisor + 1;
    ubiU32 ulHeight = p_stVpt->ulHeightPercent * (p_stDevice->ulWidth - 1) / C_ulPercentDivisor + 1;
    ubiS32 lLeft, lTop, lRight, lBottom;
    ubiS32 lClipLeft, lClipTop, lClipRight, lClipBottom;

    p_stVpt->ulWidth = ulWidth;
    p_stVpt->ulHeight = ulHeight;
    p_stVpt->ulTopInPixForClip = 0;
    p_stVpt->ulLeftInPixForClip = 0;
    p_stVpt->ulBottomInPixForClip = ulHeight - 1;
    p_stVpt->ulRightInPixForClip = ulWidth - 1;
    lLeft = p_stVpt->lLeft;
    lTop = p_stVpt->lTop;
    lRight = (ubiS32)(ulWidth - 1) + lLeft;
    lBottom = (ubiS32)(ulHeight - 1) + lTop;

    if (lRight < 0 || lLeft > (ubiS32)p_stDevice->ulHeight - 1) {
        p_stVpt->ulRightInPixForClip = 0;
        p_stVpt->ulLeftInPixForClip = 0;
    } else if (lBottom < 0 || lTop > (ubiS32)p_stDevice->ulWidth - 1) {
        p_stVpt->ulBottomInPixForClip = 0;
        p_stVpt->ulTopInPixForClip = 0;
    } else {
        ubiS32 lMaxX = (ubiS32)p_stDevice->ulHeight - 1;

        if (lLeft < 0) {
            p_stVpt->ulLeftInPixForClip = 0;
            p_stVpt->ulRightInPixForClip = (ubiU32)lRight;
        } else if (lRight > lMaxX) {
            p_stVpt->ulLeftInPixForClip = (ubiU32)lLeft;
            p_stVpt->ulRightInPixForClip = p_stDevice->ulHeight - 1;
        } else {
            p_stVpt->ulLeftInPixForClip = (ubiU32)lLeft;
            p_stVpt->ulRightInPixForClip = (ubiU32)lRight;
        }
        if (lTop < 0) {
            p_stVpt->ulTopInPixForClip = 0;
            p_stVpt->ulBottomInPixForClip = (ubiU32)lBottom;
        } else if (lBottom > (ubiS32)p_stDevice->ulWidth - 1) {
            p_stVpt->ulTopInPixForClip = (ubiU32)lTop;
            p_stVpt->ulBottomInPixForClip = p_stDevice->ulWidth - 1;
        } else {
            p_stVpt->ulTopInPixForClip = (ubiU32)lTop;
            p_stVpt->ulBottomInPixForClip = (ubiU32)lBottom;
        }
    }

    lClipLeft = (ubiS32)(ulWidth * p_stVpt->ulLeftPerMille / C_ulPerMilleDivisor) + lLeft;
    lClipTop = (ubiS32)(ulHeight * p_stVpt->ulTopPerMille / C_ulPerMilleDivisor) + lTop;
    lClipBottom = (ubiS32)(ulHeight * p_stVpt->ulBottomPerMille / C_ulPerMilleDivisor) + lTop;
    lClipRight = (ubiS32)(ulWidth * p_stVpt->ulRightPerMille / C_ulPerMilleDivisor) + lLeft;
    if (lClipLeft < 0)
        lClipLeft = 0;
    if (lClipTop < 0)
        lClipTop = 0;
    if (lClipRight > (ubiS32)p_stDevice->ulHeight)
        lClipRight = (ubiS32)p_stDevice->ulHeight;
    if (lClipBottom > (ubiS32)p_stDevice->ulWidth)
        lClipBottom = (ubiS32)p_stDevice->ulWidth;
    p_stVpt->ulClipLeftInPix = (ubiU32)lClipTop;
    p_stVpt->ulClipTopInPix = (ubiU32)lClipBottom;
    p_stVpt->ulClipRightInPix = (ubiU32)lClipLeft;
    p_stVpt->ulClipBottomInPix = (ubiU32)lClipRight;
    p_stViewport->ulUnknown70 = 0;
    p_stVpt->ulTopInPix = 0;
    p_stVpt->ulLeftInPix = 0;
    p_stVpt->ulRightInPix = p_stVpt->ulWidth;
    p_stVpt->ulBottomInPix = p_stVpt->ulHeight;
}
