/*
 * ino.h — module INO (lecture bas niveau des manettes et historique des états).
 * Pas de template : dispositions d'après les accès du code ; les noms marqués « supposé » sont déduits de
 * l'usage.
 */
#ifndef R3_INO_H
#define R3_INO_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Bits de direction (uwDirections), d'après le signe de chaque axe au-delà de la zone morte (noms supposés) */
#define INO_C_uwDirLeft 0x0001       /* axe X négatif */
#define INO_C_uwDirRight 0x0002      /* axe X positif */
#define INO_C_uwDirUp 0x0004         /* axe Y négatif */
#define INO_C_uwDirDown 0x0008       /* axe Y positif */
#define INO_C_uwDirAxis3Plus 0x0010  /* troisième axe positif */
#define INO_C_uwDirAxis3Minus 0x0020 /* troisième axe négatif */

#define INO_C_lNbAxes 3

/* Caractéristiques d'un axe */
typedef struct INO_tdstJoyAxis {
    ubiS32 lRange;                    /* +0x00 amplitude (diviseur de la position normalisée) */
    ubiS32 lDeadZone;                 /* +0x04 seuil de détection d'une direction */
    ubiS32 lReserved;                 /* +0x08 non utilisé ici */
} INO_tdstJoyAxis;

typedef struct INO_tdstJoyCaps {
    ubiU8 aUnknown00[8];              /* +0x00 non utilisé ici */
    ubiU8 bForceFeedback;             /* +0x08 retour de force disponible (supposé) */
    ubiU8 aUnknown09[7];
    INO_tdstJoyAxis a_stAxis[INO_C_lNbAxes]; /* +0x10 */
} INO_tdstJoyCaps;
R3_CHECK_OFFSET(INO_tdstJoyCaps, a_stAxis, 0x10);

/* État courant de la manette */
/* Drapeaux d'état d'un périphérique (premier octet de son état, tous types) */
#define INO_C_ucStateConnected 0x01   /* périphérique présent (supposé) */
#define INO_C_ucStateRead 0x02        /* lecture faite (supposé) */
#define INO_C_ucStateError 0x04       /* erreur de lecture (supposé) */
#define INO_C_ucStateActive 0x10      /* périphérique activé */

typedef struct INO_tdstJoyState {
    ubiU8 ucFlags;                    /* +0x00 INO_C_ucState… */
    ubiU8 aPad01[3];
    ubiU32 ulButtons;                 /* +0x04 un bit par bouton */
    ubiU16 uwDirections;              /* +0x08 bits INO_C_uwDir… */
    ubiU16 uwPad0a;
    ubiS32 a_lAxis[INO_C_lNbAxes];    /* +0x0c positions brutes des axes */
} INO_tdstJoyState;
R3_CHECK_OFFSET(INO_tdstJoyState, a_lAxis, 0x0c);

/* Élément de l'historique circulaire des états */
typedef struct INO_tdstJoyHistoric {
    ubiU32 ulButtons;                 /* +0x00 */
    ubiU16 uwDirections;              /* +0x04 */
    ubiU16 uwPad06;
    ubiU32 ulTime;                    /* +0x08 date de l'état (supposé) */
} INO_tdstJoyHistoric;
_Static_assert(sizeof(INO_tdstJoyHistoric) == 12, "INO_tdstJoyHistoric");

typedef struct stDevice {
    ubiU16 uwType;                    /* +0x00 type du périphérique (INO_C_ucType…, supposé) */
    ubiU16 uwPad02;
    INO_tdstJoyCaps *p_stCaps;        /* +0x04 */
    INO_tdstJoyState *p_stState;      /* +0x08 */
    ubiU32 ulTime;                    /* +0x0c date de la lecture courante (supposé) */
    ubiS16 swHistoricSize;            /* +0x10 capacité de l'historique */
    ubiS16 swHistoricIndex;           /* +0x12 dernier élément écrit */
    ubiS16 swHistoricCount;           /* +0x14 éléments valides */
    ubiS16 swPad16;
    INO_tdstJoyHistoric *d_stHistoric; /* +0x18 */
    ubiS16 (*p_fnRead)(struct stDevice *p_stDevice); /* +0x1c lecture (INO_fn_wReadJoystick…, supposé) */
} stDevice;
R3_CHECK_OFFSET(stDevice, p_fnRead, 0x1c);
R3_CHECK_OFFSET(stDevice, swHistoricCount, 0x14);
R3_CHECK_OFFSET(stDevice, d_stHistoric, 0x18);

/* État du clavier (même champ p_stState du périphérique, autre type) : deux tampons de 256 touches, l'un pour la
 * lecture courante, l'autre pour la précédente */
#define INO_C_lTypedBufferSize 32
typedef struct INO_tdstKeyboardState {
    ubiU8 ucFlags;                    /* +0x000 INO_C_ucState… */
    ubiU8 a2_256_ucKeys[2][256];      /* +0x001 non nul : touche enfoncée */
    ubiU8 ucPad201;
    ubiS16 swCurrentBuffer;           /* +0x202 tampon de la lecture courante (0 ou 1) */
    ubiS16 swLastKey;                 /* +0x204 dernière touche enfoncée */
    ubiS16 swAscii;                   /* +0x206 caractère de la dernière touche (0 : aucun) */
    ubiS16 swChanged;                 /* +0x208 l'état d'une touche a changé à cette lecture */
    char a32_cTyped[INO_C_lTypedBufferSize]; /* +0x20a derniers caractères tapés */
    ubiS16 swNbTyped;                 /* +0x22a */
} INO_tdstKeyboardState;
R3_CHECK_OFFSET(INO_tdstKeyboardState, swCurrentBuffer, 0x202);
R3_CHECK_OFFSET(INO_tdstKeyboardState, a32_cTyped, 0x20a);
R3_CHECK_OFFSET(INO_tdstKeyboardState, swNbTyped, 0x22a);

/* Historique du clavier (24 octets) : touches enfoncées, 8 au plus */
#define INO_C_lMaxKeysInHistoric 8
typedef struct INO_tdstKeyboardHistoric {
    ubiS16 swNbKeys;                  /* +0x00 */
    ubiS16 a8_swKeys[INO_C_lMaxKeysInHistoric]; /* +0x02 */
    ubiU16 uwPad12;
    ubiU32 ulTime;                    /* +0x14 */
} INO_tdstKeyboardHistoric;
R3_CHECK_OFFSET(INO_tdstKeyboardHistoric, ulTime, 0x14);

/* Historique de la souris (8 octets) */
typedef struct INO_tdstMouseHistoric {
    ubiU32 ulButtons;                 /* +0x00 */
    ubiU32 ulTime;                    /* +0x04 */
} INO_tdstMouseHistoric;

/* Description d'un périphérique (table INO_g_a_stDeviceDesc, 2612 octets) */
#define INO_C_lMaxDevices 20
#define INO_C_lNbFFBEffects 3
typedef struct INO_tdstFFBEffect {
    ubiS32 lMagnitude;                /* +0x00 force de l'effet (sur 10000, supposé) */
    ubiU8 aUnknown04[0x54];
} INO_tdstFFBEffect;
typedef struct INO_tdstDeviceDesc {
    ubiU8 aUnknown000[0x24];
    ubiU32 ulType;                    /* +0x024 type (octet de poids faible : INO_C_ucType…) */
    ubiU8 aUnknown028[0x24c - 0x28];
    INO_tdstFFBEffect a3_stEffect[INO_C_lNbFFBEffects]; /* +0x24c */
    ubiU8 aUnknown354[0xa30 - 0x354];
    struct stDevice *hDevice;         /* +0xa30 */
} INO_tdstDeviceDesc;
R3_CHECK_OFFSET(INO_tdstDeviceDesc, a3_stEffect, 0x24c);
R3_CHECK_OFFSET(INO_tdstDeviceDesc, hDevice, 0xa30);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(INO_tdstDeviceDesc) == 2612, "INO_tdstDeviceDesc");
#endif

/* État de la souris (même champ p_stState, vue partielle) */
typedef struct INO_tdstMouseState {
    ubiU8 ucFlags;                    /* +0x00 INO_C_ucState…, INO_C_ucStateLinkedToGLD */
    ubiU8 aPad01[3];
    ubiU32 ulButtons;                 /* +0x04 */
    ubiU8 aUnknown08[0x28 - 0x08];
    ubiS16 swGLDDevice;               /* +0x28 périphérique d'affichage associé */
    ubiU16 uwPad2a;
    MTH_tdxReal xUnknown2c;           /* +0x2c mis à 1 à l'association (supposé : échelle) */
    MTH_tdxReal xX;                   /* +0x30 position du pointeur dans la fenêtre, de 0 à 1 */
    MTH_tdxReal xY;                   /* +0x34 */
    ubiU8 aUnknown38[0x3c - 0x38];
    MTH_tdxReal xUnknown3c;           /* +0x3c mis à 1 à l'association (supposé) */
} INO_tdstMouseState;
R3_CHECK_OFFSET(INO_tdstMouseState, xY, 0x34);
#define INO_C_ucStateLinkedToGLD 0x08 /* souris associée à un périphérique d'affichage (supposé) */
#define INO_M_p_stMouseState(p_stDevice) ((INO_tdstMouseState *)(void *)(p_stDevice)->p_stState)

#define INO_M_p_stKeyboardState(p_stDevice) ((INO_tdstKeyboardState *)(void *)(p_stDevice)->p_stState)

#define INO_C_uwTypeAnyJoystick 20    /* manettes : types 20 à 23 */
#define INO_C_ucFirstJoystickType 20
#define INO_C_ucLastJoystickType 23

/* Valeur « singe » (tests automatiques) : bits de lecture simulée (supposé) */
#define INO_C_ulMonkeyJoystick 0x5
#define INO_C_ulMonkeyKeyboard 0x9
#define INO_C_ulMonkeyMouse 0x3

/* Globales (src/ino/globals.tsv) */
extern ubiU8 INO_g_ucErmModuleId;
extern ubiS16 INO_g_swInitDone;
extern struct stDevice *INO_g_a_hDevice[INO_C_lMaxDevices];
extern ubiS16 INO_g_swNbDevices;
extern ubiU32 INO_g_ulMonkeyValue;
extern ubiS32 INO_g_lMouseAvailable;
extern ubiU32 INO_g_ulInitError;
extern INO_tdstDeviceDesc INO_g_a_stDeviceDesc[INO_C_lMaxDevices];
extern ubiU16 INO_g_uwNbKeys;
extern ubiU16 INO_g_a_uwKeyCodes[];

float INO_M_fGetJoyPos(stDevice *p_stDevice, ubiS32 lAxis);
ubiU32 INO_fn_ulJoyPreviousButtons(stDevice *p_stDevice, ubiS16 swAge);
ubiU16 INO_fn_uwJoyPreviousDirections(stDevice *p_stDevice, ubiS16 swAge);
void INO_fn_vActualizeHistoricJoystick(stDevice *p_stDevice);
void INO_fn_vUpDateDirectionJoystick(stDevice *p_stDevice);
void INO_fn_vUpdateLastError(ubiU16 uwError);
ubiS16 INO_fn_wActivateDevice(stDevice *p_stDevice);
ubiS16 INO_fn_wDeactivateDevice(stDevice *p_stDevice);
ubiS16 INO_fn_wInvalidateHandle(stDevice **p_hDevice);
ubiU32 INO_fn_ulGetMonkeyValue(void);
void INO_fn_vSetMonkeyValue(ubiU32 ulValue);
stDevice *INO_fn_hCreateMouseDevice(ubiS16 swHistoricSize);
ubiS16 INO_fn_wReadJoystick(stDevice *p_stDevice);
ubiS16 INO_fn_wReadKeyboard(stDevice *p_stDevice);
ubiS16 INO_fn_wReadMouse(stDevice *p_stDevice);
void INO_fn_vRelease(void);
ubiS16 INO_fn_wUpdataDataForKeyBoard(stDevice *p_stDevice);
stDevice *INO_fn_hConnectThisDevice(ubiS32 lPad, ubiU32 ulReset);
char INO_fn_cStopFFBEffectWithFade(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect, MTH_tdxReal xFadeIn,
                                   MTH_tdxReal xFadeOut);
void INO_fn_vStopAllFFBEffectForAllDevice(ubiU32 ulTime);
void INO_fn_vStopAllFFBEffectForDevice(ubiU32 ulTime, stDevice *p_stDevice);
ubiS16 INO_fn_wGetNbDevices(ubiU16 uwType);
ubiS16 INO_fn_wReadAllDevices(ubiU16 uwType, ubiS16 swMode);
ubiS16 INO_fn_wLinkMouseWithGLD(stDevice *p_stDevice, ubiS16 swGLDDevice);

/* ---- Fonctions d'autres modules (ou de INO) pas encore recompilées */
struct GLD_tdstDeviceAttributes_;
ubiS16 INO_fn_wIsConnected(stDevice *p_stDevice);
ubiU16 Erm_fn_uwCheckError(ubiU8 ucModuleId, ubiU32 ulChannel);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
ACP_tdxBool GLD_bIsDeviceHandleValid(ubiS16 swDevice);
ACP_tdxBool GLD_bGetDeviceAttributes(ubiS16 swDevice, struct GLD_tdstDeviceAttributes_ *p_stAttributes);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleError, ubiU8 ucModuleId, ubiU32 ulUnknown, ubiU16 uwError,
                              ubiS32 lUnknown, ubiU8 ucUnknown1, ubiU8 ucUnknown2, char *szMessage);
stDevice *INO_fn_hCreateDevice(ubiU16 uwType, ubiS16 swHistoricSize);
ubiS16 INO_fn_wReleaseDevice(stDevice *p_stDevice);
void INO_fn_vReleaseAllDevices(void);
ubiS16 INO_fn_wRealReadJoystick(stDevice *p_stDevice);
ubiS16 INO_fn_wReadJoystickMonkey(stDevice *p_stDevice);
ubiS16 INO_fn_wRealReadKeyboard(stDevice *p_stDevice);
ubiS16 INO_fn_wRealReadMouse(stDevice *p_stDevice);
ubiS16 INO_fn_wReadMonkeyMouse(stDevice *p_stDevice);
void INO_fn_vActualizeDeviceValueMouse(stDevice *p_stDevice);
ubiS16 INO_fn_wDikToAscii(ubiS16 swKey, stDevice *p_stDevice);
char INO_fn_cCreateAndLaunchConstantFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, MTH_tdxReal x1, MTH_tdxReal x2,
                                              MTH_tdxReal x3, MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6);
void INO_fn_vStopFFBEffect(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect);
char INO_fn_cPreCreateConstantFFBEffect(stDevice *p_stDevice, MTH_tdxReal x1, MTH_tdxReal x2, MTH_tdxReal x3,
                                        MTH_tdxReal x4, MTH_tdxReal x5, MTH_tdxReal x6);

#endif
