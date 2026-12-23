/*
 * engine_v11.c — moteur (vague 11) : fil de la trame de transition, durée utile de la trame, fonctions vides
 * appelées à l'initialisation. Globales : src/ai_engine/globals.tsv.
 * EN: engine_v11.c — engine (wave 11): transition frame thread, useful frame duration, empty functions
 * called at initialization. Globals: src/ai_engine/globals.tsv.
 */
#include "ai_engine.h"
#include <stdint.h>

/* 0x1a8160 — initialisation de la boîte noire (outil de mise au point) : vide dans cette version
 * EN: initialization of the black box (debug tool): empty in this version */
void fn_vBbInit(void)
{
}

/* 0x1aac50 — réinitialisation de l'horloge du moteur : vide dans cette version
 * EN: reinitialization of the engine clock: empty in this version */
void fn_vReinitEngineClock(void)
{
}

/* 0x1ab980 — initialisation de l'effet de traînées d'eau : vide dans cette version
 * EN: initialization of the water trails effect: empty in this version */
void fn_vInitWaterStreakEffect(void)
{
}

/* 0x1b3df0 — initialisation des objets au début d'une nouvelle partie : vide dans cette version
 * EN: initialization of the objects at the start of a new game: empty in this version */
void fn_vInitAllObjectsWhenNewGameStart(void)
{
}

/* ---- Durée utile de la trame ---- | EN: ---- Useful frame duration ---- */

#define C_lUsefulDTHistorySize 5
#define C_xMilliSecondsPerSecond 1000.0f
#define C_xMaxFrameFactor 8.0f                /* durée prise au plus : 8 trames nominales
                                               * EN: duration taken at most: 8 nominal frames */
#define C_xSecondsPerMilliSecond 0.001f
#define C_xUsefulDTHistorySize 5.0f
#define C_ulHashMultiplier 0x0127c3d1u         /* fn_uiGetSomeBytes */
#define C_ulMixMultiplier 0x0126cdd7u
#define C_ulMixIncrement 123456u
#define C_xCameraHashFactor 12345.0f

extern MTH_tdxReal GAM_g_a_xUsefulDTHistory[C_lUsefulDTHistorySize];
extern ubiU32 GAM_g_ulUsefulDTIndex;
extern ubiU32 GAM_g_ulUsefulDTCount;
extern ubiU32 GAM_g_ulClockMix;

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0x1aa9e0 — durée utile de la trame en ms : écart d'horloge borné à [1, 8] trames nominales, moyenné sur les
 * 5 dernières trames
 * EN: useful frame duration in ms: clock difference bounded to [1, 8] nominal frames, averaged over the
 * last 5 frames */
ubiU32 fn_ulDetermineUsefulDT(void)
{
    ubiS32 lDelta = (ubiS32)GAM_g_stEngineStructure.ulDeltaTimerCount;
    MTH_tdxReal xFrameLength = GAM_g_stEngineStructure.xFrameLength;
    MTH_tdxReal xMinDelta = C_xMilliSecondsPerSecond * xFrameLength;
    MTH_tdxReal xSum;
    ubiS32 lMaxDelta;
    ubiU32 ulIndex;
    ubiU32 ulCount;
    ubiU32 i;

    if ((MTH_tdxReal)lDelta < xMinDelta) {
        lDelta = R3_FloatToS32(xMinDelta);
    } else {
        lMaxDelta = R3_FloatToS32(C_xMaxFrameFactor * xMinDelta);
        if (lDelta > lMaxDelta)
            lDelta = lMaxDelta;
    }
    /* durée en trames arrondie au-dessus : résultat inutilisé (sic, reste d'une version précédente)
     * EN: duration in frames rounded up: result unused (sic, leftover of a previous version) */
    ceil((double)((C_xSecondsPerMilliSecond * (MTH_tdxReal)lDelta) / xFrameLength));

    ulIndex = GAM_g_ulUsefulDTIndex;
    GAM_g_ulUsefulDTIndex = ulIndex + 1;
    GAM_g_ulUsefulDTCount++;
    GAM_g_a_xUsefulDTHistory[ulIndex] = (MTH_tdxReal)lDelta;
    if (ulIndex + 1 >= C_lUsefulDTHistorySize)
        GAM_g_ulUsefulDTIndex = 0;

    ulCount = GAM_g_ulUsefulDTCount;
    if (ulCount >= C_lUsefulDTHistorySize) {
        GAM_g_ulUsefulDTCount = C_lUsefulDTHistorySize;
        xSum = 0.0f;
        for (i = 0; i < C_lUsefulDTHistorySize; i++)
            xSum += GAM_g_a_xUsefulDTHistory[i];
        return fn_ulFloatToU32(xSum / C_xUsefulDTHistorySize);
    }
    /* sic : ulCount + 1 cases moyennées, dont la prochaine à remplir (0 au démarrage) : la moyenne des premières
     * trames est sous-estimée ; sans doute voulu : les ulCount cases remplies
     * EN: sic: ulCount + 1 slots averaged, including the next one to fill (0 at startup): the average of the first
     * frames is underestimated; probably intended: the ulCount filled slots */
    xSum = 0.0f;
    for (i = 0; i <= ulCount; i++)
        xSum += GAM_g_a_xUsefulDTHistory[i];
    return fn_ulFloatToU32(xSum / (MTH_tdxReal)(ulCount + 1));
}

/* ---- Octets pseudo-aléatoires ---- | EN: ---- Pseudo-random bytes ---- */

/* 0x1cd590 — remplit p_ulBuffer de ulSize mots pseudo-aléatoires (code de fin du menu), d'après l'adresse du
 * tampon, ulOffset, la position de la caméra de mise au point, l'horloge et la trame ; rend le dernier mot écrit
 * (sic : pour ulSize nul, le mot qui précède le tampon)
 * EN: fills p_ulBuffer with ulSize pseudo-random words (menu ending code), from the address of the
 * buffer, ulOffset, the position of the debug camera, the clock and the frame; returns the last word written
 * (sic: for zero ulSize, the word preceding the buffer) */
ubiU32 fn_uiGetSomeBytes(ubiU32 *p_ulBuffer, ubiU32 ulSize, ubiU32 ulOffset)
{
    MAT_tdstTransformation *p_stMatrix =
        (MAT_tdstTransformation *)GAM_g_stEngineStructure.hDebugCamera->hGlobalMatrix;
    ubiU32 ulLastCount = GAM_g_stEngineStructure.stLastCount.ulLowPart;
    ubiU32 ulMix = GAM_g_ulClockMix;
    ubiU32 ulTrame = GAM_g_stEngineStructure.ulTrameNumber;
    /* registre à décalage de cinq mots ; le premier vient de l'adresse du tampon (fidélité : tronquée en 64 bits)
     * EN: five-word shift register; the first comes from the buffer address (fidelity: truncated on 64 bits) */
    ubiU32 ulA = (ubiU32)(uintptr_t)p_ulBuffer;
    ubiU32 ulB = ulOffset;
    ubiU32 ulC = fn_ulFloatToU32(C_xCameraHashFactor * p_stMatrix->stTransformMatrix.stCol_3.xY);
    ubiU32 ulD = ulTrame;
    ubiU32 ulE = ulLastCount;
    ubiU32 ulA1, ulC1, ulD1, ulE1, ulF1;
    ubiU32 i;

    for (i = 0; i < ulSize; i++) {
        ulA1 = ulA ^ ((ulB + (ulA >> 7)) * C_ulHashMultiplier);
        ulC1 = ulC ^ ((ulA + (ulC >> 7)) * C_ulHashMultiplier);
        ulD1 = ulD ^ ((ulC + (ulD >> 7)) * C_ulHashMultiplier);
        ulE1 = ulE ^ ((ulD + (ulE >> 7)) * C_ulHashMultiplier);
        ulMix = (ulMix * C_ulMixMultiplier + C_ulMixIncrement) | 1;
        ulF1 = ulMix ^ ((ulE + (ulMix >> 7)) * C_ulHashMultiplier);
        p_ulBuffer[i] = ulA1;
        ulB = ulA1;
        ulA = ulC1;
        ulC = ulD1;
        ulD = ulE1;
        ulE = ulF1;
    }
    return p_ulBuffer[(ubiS32)i - 1];
}

/* ---- Fil de la trame de transition ---- | EN: ---- Transition frame thread ---- */

#define C_lThreadPriorityNormal 0
#define C_lThreadPriorityAboveNormal 1
#define C_ulTransitionSleepMs 3

struct tdstNodeMainCharacter_;
extern ubiU8 GAM_g_bTransitionRunning;
extern ubiU8 GAM_g_bLoadInProgress;
extern ubiS32 GAM_g_lTransitionLoaded;
extern void *GAM_g_hTransitionThread;
extern char GAM_g_szSaveRequestName[];
extern R3_CRITICAL_SECTION GAM_g_stTransitionCriticalSection;
extern R3_CRITICAL_SECTION GAM_g_stMainThreadCriticalSection;
extern ubiU32 GAM_g_bMainThreadSuspended;
extern ubiU8 GAM_g_ucSavedNormalMemoryBlock;
extern ubiU8 GAM_g_ucSavedTempMemoryBlock;

void HMU_fn_vEnterCriticalSection(void);
void HMU_fn_vLeaveCriticalSection(void);
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void);
void HMU_fn_vSetActualNormalMemoryBlock(ubiU8 ucBlock);
void HMU_fn_vSetActualTempMemoryBlock(ubiU8 ucBlock);
void usnd_vLockSTL(void);
void usnd_vUnlockSTL(void);
struct tdstNodeMainCharacter_ *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(struct tdstNodeMainCharacter_ *hNode);
void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *hSO);
void *fn_hGetMainThreadHandle(void);
void fn_vOneTrame(void);
ubiU8 SAV2_fn_bSaveAllOnDisk(char *szName);

/* Rend la main au fil principal s'il a été suspendu par le fil de transition
 * EN: Yields back to the main thread if it was suspended by the transition thread */
static void fn_vResumeMainThreadIfSuspended(void)
{
    if (GAM_g_bMainThreadSuspended == 1) {
        GAM_g_bMainThreadSuspended = 0;
        ResumeThread(fn_hGetMainThreadHandle());
    }
}

/* 0x1a6540 — fil de la transition (ne rend jamais la main) : pendant un chargement, suspend le fil principal et
 * joue les trames du moteur (le perso principal garde sa matrice imposée), en cédant la main 3 ms entre deux ;
 * sinon écrit la sauvegarde demandée ; au repos, relance le fil principal et signale la transition chargée
 * EN: transition thread (never returns): during a load, suspends the main thread and
 * plays the engine frames (the main character keeps its forced matrix), yielding 3 ms between two;
 * otherwise writes the requested save; when idle, resumes the main thread and signals the transition loaded */
void fn_vOneTrameThread(void *p_vParameter)
{
    (void)p_vParameter;
    for (;;) {
        if (!GAM_g_bTransitionRunning && !GAM_g_bLoadInProgress) {
            SetThreadPriority(GAM_g_hTransitionThread, C_lThreadPriorityNormal);
            SetThreadPriority(fn_hGetMainThreadHandle(), C_lThreadPriorityNormal);
            GAM_g_lTransitionLoaded = 1;
            fn_vResumeMainThreadIfSuspended();
            Sleep(0);
            continue;
        }
        GAM_g_lTransitionLoaded = 0;
        EnterCriticalSection(&GAM_g_stTransitionCriticalSection);
        HMU_fn_vEnterCriticalSection();
        EnterCriticalSection(&GAM_g_stMainThreadCriticalSection);
        usnd_vLockSTL();
        if (GAM_g_bMainThreadSuspended == 0) {
            SuspendThread(fn_hGetMainThreadHandle());
            GAM_g_bMainThreadSuspended = 1;
        }
        LeaveCriticalSection(&GAM_g_stMainThreadCriticalSection);
        HMU_fn_vLeaveCriticalSection();
        usnd_vUnlockSTL();
        GAM_g_ucSavedNormalMemoryBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
        GAM_g_ucSavedTempMemoryBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
        MEC_fn_vImposeActorMatrix(MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode()));
        fn_vOneTrame();
        HMU_fn_vSetActualNormalMemoryBlock(GAM_g_ucSavedNormalMemoryBlock);
        HMU_fn_vSetActualTempMemoryBlock(GAM_g_ucSavedTempMemoryBlock);
        LeaveCriticalSection(&GAM_g_stTransitionCriticalSection);
        if (GAM_g_bLoadInProgress) {
            SetThreadPriority(fn_hGetMainThreadHandle(), C_lThreadPriorityNormal);
            SetThreadPriority(GAM_g_hTransitionThread, C_lThreadPriorityNormal);
            fn_vResumeMainThreadIfSuspended();
            Sleep(C_ulTransitionSleepMs);
            SetThreadPriority(fn_hGetMainThreadHandle(), C_lThreadPriorityNormal);
            SetThreadPriority(GAM_g_hTransitionThread, C_lThreadPriorityAboveNormal);
        } else if (GAM_g_szSaveRequestName[0] != 0) {
            SAV2_fn_bSaveAllOnDisk(GAM_g_szSaveRequestName);
            GAM_g_szSaveRequestName[0] = 0;
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal GAM_g_a_xUsefulDTHistory[C_lUsefulDTHistorySize];   /* données+0x255b00 */
ubiU32 GAM_g_bMainThreadSuspended;   /* données+0x2558a0 */
ubiS32 GAM_g_lTransitionLoaded = 1;   /* données+0x12114 */
R3_CRITICAL_SECTION GAM_g_stMainThreadCriticalSection;   /* données+0x274b20 */
char GAM_g_szSaveRequestName[256];   /* données+0x2557a0 */
ubiU8 GAM_g_ucSavedNormalMemoryBlock;   /* données+0x2558cd */
ubiU8 GAM_g_ucSavedTempMemoryBlock;   /* données+0x2558cc */
ubiU32 GAM_g_ulUsefulDTCount;   /* données+0x255b18 */
ubiU32 GAM_g_ulUsefulDTIndex;   /* données+0x255b14 */
#endif /* R3_NATIVE */
