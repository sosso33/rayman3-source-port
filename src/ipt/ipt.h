/*
 * ipt.h — module IPT (entrées : actions et leurs combinaisons de touches).
 * Disposition : templates IPT_tdstEntryElement et IPT_tdstKeyWordElement, confirmée par le code, avec un écart :
 * lState est signé (le code le compare à 0, -1, 1 en signé ; le template le déclare ubiU32).
 * Une action (« entry element ») décrit sa condition par une suite de mots-clés de 12 octets : le premier est un
 * code de mot-clé (0xF001 + n, sur 16 bits signés), les suivants ses paramètres (touche, bouton, action…).
 */
#ifndef R3_IPT_H
#define R3_IPT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Codes de mot-clé : IPT_C_swKeyWordBase + n. Noms supposés pour ceux qu'utilisent les fonctions recompilées. */
#define IPT_C_swKeyWordBase (-4095)                      /* 0xF001 */
#define IPT_M_swKeyWord(n) ((ubiS16)(IPT_C_swKeyWordBase + (n)))
#define IPT_C_swKeyWordKeyPressed IPT_M_swKeyWord(5)      /* -4090 : touche en paramètre 1 */
#define IPT_C_swKeyWordActionValidated IPT_M_swKeyWord(9) /* -4086 : action en paramètre 1 */
#define IPT_C_swKeyWordKeyWithModifier IPT_M_swKeyWord(25) /* -4070 : touche en paramètre 2 */

/* États d'une action (lState) : > 0 validée, < 0 invalidée */
#define IPT_C_lStateJustValidated 1
#define IPT_C_lStateJustInvalidated (-1)
#define IPT_C_lStateDesactivated (-2)

/* Valeur « pas de touche » de l'identifiant unique d'une combinaison */
#define IPT_C_ulNoUniqueValue 0xFFFFFFFFu

typedef struct IPT_tdstEntryElement IPT_tdstEntryElement;

/* Contenu d'un mot-clé : code, paramètre entier ou action, selon la position dans la suite */
typedef union IPT_tduKeyWordParam {
    ubiS16 swValue;                                  /* code de mot-clé ou paramètre (touche, bouton…) */
    IPT_tdstEntryElement *hEntry;                    /* action en paramètre */
    ubiU32 ulBits;                                   /* le mot entier (32 bits ; en 64 bits, copier l'union) */
} IPT_tduKeyWordParam;

typedef struct IPT_tdstKeyWordElement {
    IPT_tduKeyWordParam uParam;                      /* +0x00 valeur courante */
    IPT_tduKeyWordParam uParamDefault;               /* +0x04 valeur par défaut */
    ubiU8 ucResult;                                  /* +0x08 */
    ubiU8 ucMinCounterInput;                         /* +0x09 */
    ubiU8 ucMaxCounterInput;                         /* +0x0a */
} IPT_tdstKeyWordElement;
R3_CHECK_OFFSET(IPT_tdstKeyWordElement, ucMaxCounterInput, 0x0a);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(IPT_tdstKeyWordElement) == 12, "IPT_tdstKeyWordElement");
#endif

struct IPT_tdstEntryElement {
    ubiU32 ulNumberOfKeyWordElement;                 /* +0x00 */
    IPT_tdstKeyWordElement *d_stKeyWordElementArray; /* +0x04 */
    char *p_szActionName;                            /* +0x08 */
    char *p_szEntryName;                             /* +0x0c */
    ubiS32 lState;                                   /* +0x10 */
    MTH_tdxReal xAnalogicValue;                      /* +0x14 */
    ubiU8 bIsActivate;                               /* +0x18 */
};
R3_CHECK_OFFSET(IPT_tdstEntryElement, lState, 0x10);
R3_CHECK_OFFSET(IPT_tdstEntryElement, bIsActivate, 0x18);

ubiU8 IPT_fn_bIsInvalidated(IPT_tdstEntryElement *hEntry);
ubiU8 IPT_fn_bIsJustInvalidated(IPT_tdstEntryElement *hEntry);
ubiU8 IPT_fn_bIsJustValidated(IPT_tdstEntryElement *hEntry);
ubiU8 IPT_fn_bIsValidated(IPT_tdstEntryElement *hEntry);
ubiU8 IPT_fn_bModifyIPTAction(IPT_tdstEntryElement *hEntry, IPT_tdstEntryElement *hNewAction);
ubiS16 IPT_fn_swGetRedefKeyValue(IPT_tdstEntryElement *hEntry);
ubiU32 IPT_fn_ulGetUniqueValueForHandle(IPT_tdstEntryElement *hEntry);
void IPT_fn_vDesactivateEntryElement(IPT_tdstEntryElement *hEntry);
void IPT_fn_vResetIPTValueToDefault(IPT_tdstEntryElement *hEntry);
void IPT_fn_vSetRedefKeyValue(IPT_tdstEntryElement *hEntry, ubiS16 swKey);
void IPT_fn_vSetUniqueValueForHandle(IPT_tdstEntryElement *hEntry, ubiU32 ulValue);
MTH_tdxReal IPT_fn_xGetAnalogicValue(IPT_tdstEntryElement *hEntry);

/* ---- Structure globale des entrées (IPT_g_stInput, une seule instance). Pas de template : dispositions
 * d'après les accès du code ; noms marqués « supposé » déduits de l'usage. */

#define IPT_C_lNbDeviceSlots 19          /* emplacements de périphériques */
#define IPT_C_lKeyboardSlot 1            /* emplacement du clavier */
#define IPT_C_lFirstPadSlot 2            /* la manette n occupe l'emplacement n + 2 */
#define IPT_C_lNbPads 16                 /* manettes 0 à 15 (emplacements 2 à 17) */
#define IPT_C_lExtraSlot 18              /* périphérique supplémentaire (souris, supposé) */
#define IPT_C_lNbPadButtons 16           /* boutons « touche + bouton de manette » d'une manette */
#define IPT_C_lNbJoyButtons 32           /* boutons d'une manette dans les mots-clés */
#define IPT_C_lNbKeyWordButtons 76       /* directions et boutons des mots-clés (0 à 75) */

/* État d'un emplacement (ucState) */
#define IPT_C_ucSlotEmpty 0
#define IPT_C_ucSlotDesactivated 1       /* périphérique présent mais désactivé (supposé) */
#define IPT_C_ucSlotActive 2

/* Mots-clés de manette : paramètre 1 = numéro de manette, paramètre 2 = direction (0 à 3) ou bouton */
#define IPT_C_swJoyDirUp 0
#define IPT_C_swJoyDirDown 1
#define IPT_C_swJoyDirLeft 2
#define IPT_C_swJoyDirRight 3
#define IPT_C_swFirstPadButton 12        /* mots-clés « manette ou pad » : boutons 12 à 43 */
#define IPT_C_swLastPadButton 43
#define IPT_C_swFirstJoyButton 44        /* mots-clés « manette » : boutons 44 à 75 */
#define IPT_C_swLastJoyButton 75

struct stDevice;

/* Un emplacement de périphérique et les réglages de la manette qui l'occupe (292 octets) */
typedef struct IPT_tdstDeviceSlot {
    ubiU8 ucState;                                   /* +0x000 IPT_C_ucSlot… */
    struct stDevice *hDevice;                        /* +0x004 */
    ubiU8 a_ucCounter[IPT_C_lNbKeyWordButtons];      /* +0x008 compteur de chaque direction ou bouton (codes de
                                                      * mot-clé 0 à 75), comparé aux bornes du mot-clé ; les mots-clés
                                                      * de manette lisent celui de l'emplacement n (pas n + 2) */
    ubiS8 scMinAxeX, scMaxAxeX;                      /* +0x054 */
    ubiS8 scMinAxeY, scMaxAxeY;                      /* +0x056 */
    ubiS8 scCenterX, scCenterY;                      /* +0x058 */
    IPT_tdstEntryElement *hJoyAxeX, *hJoyAxeY;       /* +0x05c */
    IPT_tdstEntryElement *hJoyAxeX2, *hJoyAxeY2;     /* +0x064 seconds axes (supposé) */
    IPT_tdstEntryElement *hKeyLeft, *hKeyRight;      /* +0x06c axes au clavier (noms supposés) */
    IPT_tdstEntryElement *hKeyUp, *hKeyDown;         /* +0x074 */
    IPT_tdstEntryElement *hKeySpeed;                 /* +0x07c */
    ubiU8 bKeyboardCancelInertia;                    /* +0x080 */
    IPT_tdstEntryElement *a_hKeyButton[IPT_C_lNbPadButtons]; /* +0x084 action clavier de chaque bouton */
    IPT_tdstEntryElement *a_hPadButton[IPT_C_lNbPadButtons]; /* +0x0c4 action manette de chaque bouton */
    MTH3D_tdstVector stGlobalVector;                 /* +0x104 */
    ubiS16 swHAxis, swVAxis;                         /* +0x110 */
    MTH_tdxReal xAnalogForce;                        /* +0x114 */
    MTH_tdxReal xTrueAnalogForce;                    /* +0x118 */
    MTH_tdxReal xRotationAngle;                      /* +0x11c */
    ubiS32 lSector;                                  /* +0x120 */
} IPT_tdstDeviceSlot;
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, scMinAxeX, 0x54);
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, hJoyAxeX, 0x5c);
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, bKeyboardCancelInertia, 0x80);
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, a_hPadButton, 0xc4);
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, stGlobalVector, 0x104);
R3_CHECK_OFFSET(IPT_tdstDeviceSlot, lSector, 0x120);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(IPT_tdstDeviceSlot) == 292, "IPT_tdstDeviceSlot");
#endif

/* Événement d'une séquence de touches ou de boutons (6 octets) ; le plus récent en tête de
 * IPT_g_stInput.d_stSequence. État : enfoncé, puis relâché à la lecture suivante où il ne l'est plus, puis
 * ancien */
#define IPT_C_ucSequenceHeld 2
#define IPT_C_ucSequenceJustReleased 1
#define IPT_C_ucSequenceOld 0
typedef struct IPT_tdstSequenceEvent {
    ubiU8 ucState;                                   /* +0x00 IPT_C_ucSequence… */
    ubiU8 ucSlot;                                    /* +0x01 emplacement du périphérique (1 : clavier) */
    ubiU8 ucCounter;                                 /* +0x02 */
    ubiU8 ucPad03;
    ubiS16 swKey;                                    /* +0x04 touche ou bouton */
} IPT_tdstSequenceEvent;

typedef struct IPT_tdstInput {
    ubiU8 ucJoystickState;                           /* +0x0000 2 : manettes lues (supposé) */
    IPT_tdstDeviceSlot a_stSlot[IPT_C_lNbDeviceSlots]; /* +0x0004 */
    ubiU8 a_ucKeyCounter[256];                       /* +0x15b0 compteur de chaque touche du clavier */
    ubiU8 ucKeyNameColumn;                           /* +0x16b0 1 : premier nom des touches (supposé) ; 2 : les touches
                                                      * des séquences sont converties d'AZERTY en QWERTY */
    ubiU8 aUnknown16b1[0xb];
    ubiU32 ulNumberOfEntryElement;                   /* +0x16bc */
    IPT_tdstEntryElement *d_stEntryElementArray;     /* +0x16c0 */
    ubiU8 aUnknown16c4[8];
    ubiS16 swNbSequenceEvents;                       /* +0x16cc taille de d_stSequence */
    ubiU8 aPad16ce[2];
    IPT_tdstSequenceEvent *d_stSequence;             /* +0x16d0 événements des séquences (indice : IPT_g_ulSequenceCounter) */
    ubiU8 bOneActionValidated;                       /* +0x16d4 (supposé) */
    ubiU8 aUnknown16d5[0x1adc - 0x16d5];             /* +0x16d5 fin de la structure : PLD_fn_vLoadFix en lit 6 876
                                                      * octets (taille du fichier, PLD_g_stBinaryInfo) et la globale
                                                      * s'étend jusqu'à IPT_g_d_stKeyNames (0x2770b0 + 0x1adc) ;
                                                      * aucun pointeur relogé dans le fixe */
} IPT_tdstInput;
R3_CHECK_OFFSET(IPT_tdstInput, a_stSlot, 4);
R3_CHECK_OFFSET(IPT_tdstInput, ucKeyNameColumn, 0x16b0);
R3_CHECK_OFFSET(IPT_tdstInput, ulNumberOfEntryElement, 0x16bc);
R3_CHECK_OFFSET(IPT_tdstInput, bOneActionValidated, 0x16d4);
R3_CHECK_OFFSET(IPT_tdstInput, d_stSequence, 0x16d0);
R3_CHECK_OFFSET(IPT_tdstInput, a_ucKeyCounter, 0x15b0);
R3_CHECK_OFFSET(IPT_tdstInput, aUnknown16d5, 0x16d5);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(IPT_tdstInput) == 0x1adc, "IPT_tdstInput : 6 876 octets dans le fichier");
#endif

/* Nom d'une touche (table pointée par IPT_g_d_stKeyNames, terminée par uwKey = 0xFFFF) */
#define IPT_C_uwEndOfKeyNames 0xFFFFu
typedef struct IPT_tdstKeyName {
    ubiU16 uwKey;                                    /* +0x00 */
    char *szName;                                    /* +0x04 */
    char *szOtherName;                               /* +0x08 autre disposition de clavier (supposé) */
} IPT_tdstKeyName;

/* Touche testée par IPT_fn_bAKeyJustPressed (table terminée par swKey = -1) */
typedef struct IPT_tdstKeyToTest {
    const char *szName;                              /* +0x00 mot relogé (nom de la touche, supposé ; non lu) */
    ubiS16 swKey;                                    /* +0x04 */
} IPT_tdstKeyToTest;

/* Correspondance de touches AZERTY -> QWERTY (terminée par swAzerty = -1) */
typedef struct IPT_tdstKeyConversion {
    ubiS16 swAzerty;
    ubiS16 swQwerty;
} IPT_tdstKeyConversion;

/* Bouton de manette et code associé (table IPT_g_a_stJoyButtonCodes, 8 octets) */
typedef struct IPT_tdstJoyButtonCode {
    const char *szName;                              /* +0x00 mot relogé (nom du bouton, supposé ; non lu) */
    ubiS16 swCode;                                   /* +0x04 */
} IPT_tdstJoyButtonCode;

extern IPT_tdstInput IPT_g_stInput;
extern ubiU8 IPT_g_bIsEnabled;
extern IPT_tdstKeyWordElement *IPT_g_p_stCurrentKeyWord;
extern ubiU32 IPT_g_a_ulJoyButtonMask[IPT_C_lNbJoyButtons];
extern IPT_tdstKeyName *IPT_g_d_stKeyNames;
extern IPT_tdstKeyToTest IPT_g_a_stKeysToTest[];
extern IPT_tdstKeyConversion IPT_g_a_stAzertyToQwerty[];
extern IPT_tdstJoyButtonCode IPT_g_a_stJoyButtonCodes[];
extern ubiU8 IPT_g_ucErmModuleId;

ubiU8 IPT_fn_bIsEnabled(void);
ubiU8 IPT_fn_bIsValidJoystick(ubiU8 ucPad);
ubiU8 IPT_fn_ucGetFirstValidJoystick(void);
IPT_tdstEntryElement *IPT_fn_hSearchElementInOptionWithKeyWord(ubiS16 swKeyWord, ubiS16 swParam1, ubiS16 swParam2);

/* ---- Fonctions d'autres modules pas encore recompilées */
void INO_fn_vResumeAllFFBEffectForAllDevice(ubiU32 ulTime);
void INO_fn_vPauseAllFFBEffectForAllDevice(ubiU32 ulTime);
void INO_fn_vStopAllFFBEffectForAllDevice(ubiU32 ulTime);
char INO_fn_cStopFFBEffectWithFade(ubiU32 ulTime, struct stDevice *p_stDevice, ubiS8 scEffect, MTH_tdxReal xA,
                                   MTH_tdxReal xB);
void INO_fn_vStopAllFFBEffectForDevice(ubiU32 ulTime, struct stDevice *p_stDevice);
void INO_fn_vStopFFBEffect(ubiU32 ulTime, struct stDevice *p_stDevice, ubiS8 scEffect);
void INO_fn_vStopPreCreatedFFBEffect(ubiU32 ulTime, struct stDevice *p_stDevice, ubiS8 scEffect);
void INO_fn_vStartPreCreatedFFBEffect(ubiU32 ulTime, struct stDevice *p_stDevice, ubiS8 scEffect);
void INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices(void);
void INO_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice(struct stDevice *p_stDevice);
void INO_fn_vDeletePreCreatedConstantFFBEffect(struct stDevice *p_stDevice, ubiS8 scEffect);
void INO_fn_vForceFeedBackRunTime(ubiU32 ulTime, struct stDevice *p_stDevice);
ubiS16 INO_fn_wActivateDevice(struct stDevice *p_stDevice);
ubiS16 INO_fn_wDeactivateDevice(struct stDevice *p_stDevice);
ubiS16 INO_fn_wInvalidateHandle(struct stDevice **p_hDevice);
void INO_fn_vRelease(void);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
