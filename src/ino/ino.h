/*
 * ino.h — module INO (lecture bas niveau des manettes et historique des états).
 * Pas de template : dispositions d'après les accès du code ; les noms marqués « supposé » sont déduits de
 * l'usage.
 *
 * EN: ino.h — INO module (low-level gamepad reading and state history).
 * No template: layouts from the code's accesses; names marked "assumed" are inferred from
 * usage.
 */
#ifndef R3_INO_H
#define R3_INO_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Bits de direction (uwDirections), d'après le signe de chaque axe au-delà de la zone morte (noms supposés)
 * EN: Direction bits (uwDirections), from the sign of each axis beyond the dead zone (assumed names) */
#define INO_C_uwDirLeft 0x0001       /* axe X négatif | EN: X axis negative */
#define INO_C_uwDirRight 0x0002      /* axe X positif | EN: X axis positive */
#define INO_C_uwDirUp 0x0004         /* axe Y négatif | EN: Y axis negative */
#define INO_C_uwDirDown 0x0008       /* axe Y positif | EN: Y axis positive */
#define INO_C_uwDirAxis3Plus 0x0010  /* troisième axe positif | EN: third axis positive */
#define INO_C_uwDirAxis3Minus 0x0020 /* troisième axe négatif | EN: third axis negative */

#define INO_C_lNbAxes 3

/* Caractéristiques d'un axe (lues par IDirectInputDevice8::GetProperty(DIPROP_RANGE) : centre et demi-amplitude)
 * EN: Characteristics of an axis (read by IDirectInputDevice8::GetProperty(DIPROP_RANGE): center and
 * half-range) */
typedef struct INO_tdstJoyAxis {
    ubiS32 lCenter;                   /* +0x00 milieu de l'intervalle (min + max) / 2
                                       * EN: +0x00 middle of the range (min + max) / 2 */
    ubiS32 lRange;                    /* +0x04 demi-amplitude (diviseur de la position normalisée)
                                       * EN: +0x04 half-range (divisor of the normalized position) */
    ubiS32 lDeadZone;                 /* +0x08 seuil de détection d'une direction (manettes : lRange / 2)
                                       * EN: +0x08 detection threshold of a direction (gamepads: lRange / 2) */
} INO_tdstJoyAxis;

#define INO_C_lNbCapsAxes 8           /* axes lus pour une manette (3 pour une souris)
                                       * EN: axes read for a gamepad (3 for a mouse) */
typedef struct INO_tdstJoyCaps {
    ubiU8 ucNbButtons;                /* +0x00 DIDEVCAPS.dwButtons */
    ubiU8 aPad01[3];
    ubiU32 ulAxesMask;                /* +0x04 un bit par axe dont l'intervalle a été lu
                                       * EN: +0x04 one bit per axis whose range was read */
    ubiU8 bForceFeedback;             /* +0x08 retour de force disponible (effets de force constante)
                                       * EN: +0x08 force feedback available (constant force effects) */
    ubiU8 ucNbAxes;                   /* +0x09 DIDEVCAPS.dwAxes */
    ubiU8 ucNbPOVs;                   /* +0x0a DIDEVCAPS.dwPOVs */
    ubiU8 aPad0b[1];
    INO_tdstJoyAxis a_stAxis[INO_C_lNbCapsAxes]; /* +0x0c */
} INO_tdstJoyCaps;
R3_CHECK_OFFSET(INO_tdstJoyCaps, a_stAxis, 0x0c);
R3_CHECK_OFFSET(INO_tdstJoyCaps, a_stAxis[0].lRange, 0x10);

/* Caractéristiques du clavier (même champ p_stCaps, vue partielle)
 * EN: Keyboard characteristics (same p_stCaps field, partial view) */
typedef struct INO_tdstKeyboardCaps {
    ubiU8 aUnknown00[0x0a];
    ubiS16 swLayout;                  /* +0x0a non nul : touches des séquences gardées telles quelles (supposé :
                                       * clavier QWERTY) ; nul : converties d'AZERTY en QWERTY
                                       * EN: +0x0a non-zero: sequence keys kept as they are (assumed:
                                       * QWERTY keyboard); zero: converted from AZERTY to QWERTY */
} INO_tdstKeyboardCaps;
R3_CHECK_OFFSET(INO_tdstKeyboardCaps, swLayout, 0x0a);

/* État courant de la manette | EN: Current state of the gamepad */
/* Drapeaux d'état d'un périphérique (premier octet de son état, tous types)
 * EN: State flags of a device (first byte of its state, all types) */
#define INO_C_ucStateConnected 0x01   /* périphérique présent (supposé) | EN: device present (assumed) */
#define INO_C_ucStateRead 0x02        /* périphérique acquis : lecture possible (supposé)
                                       * EN: device acquired: reading possible (assumed) */
#define INO_C_ucStateError 0x04       /* erreur de lecture (supposé) | EN: read error (assumed) */
#define INO_C_ucStateActive 0x10      /* périphérique activé | EN: device activated */

typedef struct INO_tdstJoyState {
    ubiU8 ucFlags;                    /* +0x00 INO_C_ucState… */
    ubiU8 aPad01[3];
    ubiU32 ulButtons;                 /* +0x04 un bit par bouton | EN: +0x04 one bit per button */
    ubiU16 uwDirections;              /* +0x08 bits INO_C_uwDir… | EN: +0x08 INO_C_uwDir… bits */
    ubiU16 uwPad0a;
    ubiS32 a_lAxis[INO_C_lNbAxes];    /* +0x0c positions brutes des axes | EN: +0x0c raw axis positions */
    ubiS32 a3_lOtherAxis[3];          /* +0x18 axes 4 à 6 (supposé : rotations) ; écrits par le seul singe
                                       * EN: +0x18 axes 4 to 6 (assumed: rotations); written only by the monkey */
} INO_tdstJoyState;
R3_CHECK_OFFSET(INO_tdstJoyState, a_lAxis, 0x0c);
R3_CHECK_OFFSET(INO_tdstJoyState, a3_lOtherAxis, 0x18);

/* Élément de l'historique circulaire des états | EN: Element of the circular history of states */
typedef struct INO_tdstJoyHistoric {
    ubiU32 ulButtons;                 /* +0x00 */
    ubiU16 uwDirections;              /* +0x04 */
    ubiU16 uwPad06;
    ubiU32 ulTime;                    /* +0x08 date de l'état (supposé) | EN: +0x08 date of the state (assumed) */
} INO_tdstJoyHistoric;
_Static_assert(sizeof(INO_tdstJoyHistoric) == 12, "INO_tdstJoyHistoric");

typedef struct stDevice {
    ubiU16 uwType;                    /* +0x00 type du périphérique (INO_C_ucType…, supposé)
                                       * EN: +0x00 device type (INO_C_ucType…, assumed) */
    ubiU16 uwSubType;                 /* +0x02 sous-type DirectInput ramené à une valeur du moteur (supposé)
                                       * EN: +0x02 DirectInput subtype mapped to an engine value (assumed) */
    INO_tdstJoyCaps *p_stCaps;        /* +0x04 */
    INO_tdstJoyState *p_stState;      /* +0x08 */
    ubiU32 ulTime;                    /* +0x0c date de la lecture courante (supposé)
                                       * EN: +0x0c date of the current read (assumed) */
    ubiS16 swHistoricSize;            /* +0x10 capacité de l'historique | EN: +0x10 history capacity */
    ubiS16 swHistoricIndex;           /* +0x12 dernier élément écrit | EN: +0x12 last element written */
    ubiS16 swHistoricCount;           /* +0x14 éléments valides | EN: +0x14 valid elements */
    ubiS16 swPad16;
    INO_tdstJoyHistoric *d_stHistoric; /* +0x18 */
    ubiS16 (*p_fnRead)(struct stDevice *p_stDevice); /* +0x1c lecture (INO_fn_wReadJoystick…, supposé)
                                                      * EN: +0x1c read (INO_fn_wReadJoystick…, assumed) */
} stDevice;
R3_CHECK_OFFSET(stDevice, p_fnRead, 0x1c);
R3_CHECK_OFFSET(stDevice, swHistoricCount, 0x14);
R3_CHECK_OFFSET(stDevice, d_stHistoric, 0x18);

/* État du clavier (même champ p_stState du périphérique, autre type) : deux tampons de 256 touches, l'un pour la
 * lecture courante, l'autre pour la précédente
 * EN: Keyboard state (same p_stState field of the device, other type): two buffers of 256 keys, one for the
 * current read, the other for the previous one */
#define INO_C_lTypedBufferSize 32
typedef struct INO_tdstKeyboardState {
    ubiU8 ucFlags;                    /* +0x000 INO_C_ucState… */
    ubiU8 a2_256_ucKeys[2][256];      /* +0x001 non nul : touche enfoncée | EN: +0x001 non-zero: key pressed */
    ubiU8 ucPad201;
    ubiS16 swCurrentBuffer;           /* +0x202 tampon de la lecture courante (0 ou 1)
                                       * EN: +0x202 buffer of the current read (0 or 1) */
    ubiS16 swLastKey;                 /* +0x204 dernière touche enfoncée | EN: +0x204 last key pressed */
    ubiS16 swAscii;                   /* +0x206 caractère de la dernière touche (0 : aucun)
                                       * EN: +0x206 character of the last key (0: none) */
    ubiS16 swChanged;                 /* +0x208 l'état d'une touche a changé à cette lecture
                                       * EN: +0x208 the state of a key changed on this read */
    char a32_cTyped[INO_C_lTypedBufferSize]; /* +0x20a derniers caractères tapés | EN: +0x20a last characters typed */
    ubiS16 swNbTyped;                 /* +0x22a */
} INO_tdstKeyboardState;
R3_CHECK_OFFSET(INO_tdstKeyboardState, swCurrentBuffer, 0x202);
R3_CHECK_OFFSET(INO_tdstKeyboardState, a32_cTyped, 0x20a);
R3_CHECK_OFFSET(INO_tdstKeyboardState, swNbTyped, 0x22a);

/* Historique du clavier (24 octets) : touches enfoncées, 8 au plus
 * EN: Keyboard history (24 bytes): keys pressed, 8 at most */
#define INO_C_lMaxKeysInHistoric 8
typedef struct INO_tdstKeyboardHistoric {
    ubiS16 swNbKeys;                  /* +0x00 */
    ubiS16 a8_swKeys[INO_C_lMaxKeysInHistoric]; /* +0x02 */
    ubiU16 uwPad12;
    ubiU32 ulTime;                    /* +0x14 */
} INO_tdstKeyboardHistoric;
R3_CHECK_OFFSET(INO_tdstKeyboardHistoric, ulTime, 0x14);

/* Historique de la souris (8 octets) | EN: Mouse history (8 bytes) */
typedef struct INO_tdstMouseHistoric {
    ubiU32 ulButtons;                 /* +0x00 */
    ubiU32 ulTime;                    /* +0x04 */
} INO_tdstMouseHistoric;

/* Objets COM du portage de DirectInput (IndirectX) : premier mot = table des méthodes. Seules les méthodes
 * appelées sont nommées, d'après l'usage (décalages propres au portage)
 * EN: COM objects of the DirectInput port (IndirectX): first word = method table. Only the methods
 * called are named, from usage (offsets specific to the port) */
typedef struct INO_tdstDIEffectVtbl {
    void *a_pUnknown00[10];
    ubiS32 (*p_fnStart)(void *This, ubiU32 ulIterations, ubiU32 ulFlags);   /* +0x28 */
    ubiS32 (*p_fnStop)(void *This);                                          /* +0x2c */
    void *a_pUnknown30[2];
    ubiS32 (*p_fnRelease)(void *This);                                       /* +0x38 */
} INO_tdstDIEffectVtbl;
typedef struct INO_tdstDIEffectObject {
    INO_tdstDIEffectVtbl *p_stVtbl;
} INO_tdstDIEffectObject;

typedef struct INO_tdstDIDeviceVtbl {
    void *a2_pvHeader[2];                                                    /* en-tête (CodeWarrior)
                                                                              * EN: header (CodeWarrior) */
    void *p_fnQueryInterface;                                                /* +0x08 */
    void *p_fnAddRef;                                                        /* +0x0c */
    ubiU32 (*p_fnRelease)(void *This);                                       /* +0x10 */
    void *p_vDestructor;                                                     /* +0x14 propre au portage
                                                                              * EN: +0x14 specific to the port */
    ubiS32 (*p_fnGetCapabilities)(void *This, void *p_stCaps);              /* +0x18 */
    void *p_fnEnumObjects;                                                   /* +0x1c */
    ubiS32 (*p_fnGetProperty)(void *This, ubiU32 ulProperty, void *p_stHeader); /* +0x20 */
    ubiS32 (*p_fnSetProperty)(void *This, ubiU32 ulProperty, void *p_stHeader); /* +0x24 */
    ubiS32 (*p_fnAcquire)(void *This);                                       /* +0x28 */
    ubiS32 (*p_fnUnacquire)(void *This);                                     /* +0x2c */
    ubiS32 (*p_fnGetDeviceState)(void *This, ubiU32 ulSize, void *p_vData);  /* +0x30 */
    void *p_fnGetDeviceData;                                                 /* +0x34 */
    ubiS32 (*p_fnSetDataFormat)(void *This, const void *p_stFormat);         /* +0x38 */
    void *p_fnSetEventNotification;                                          /* +0x3c */
    ubiS32 (*p_fnSetCooperativeLevel)(void *This, void *hWnd, ubiU32 ulFlags); /* +0x40 */
    void *a_pUnknown44[4];                                                   /* +0x44 GetObjectInfo… */
    ubiS32 (*p_fnCreateEffect)(void *This, const void *p_stGUID, void *p_stEffect, INO_tdstDIEffectObject **p_p_stOut,
                               void *p_vOuter);                              /* +0x54 */
    ubiS32 (*p_fnEnumEffects)(void *This, void *p_fnCallback, void *p_vRef, ubiU32 ulEffType); /* +0x58 */
    void *a_pUnknown5c[2];
    ubiS32 (*p_fnSendForceFeedbackCommand)(void *This, ubiU32 ulCommand);    /* +0x64 */
    void *p_fnEnumCreatedEffectObjects;                                      /* +0x68 */
    void *p_fnEscape;                                                        /* +0x6c */
    ubiS32 (*p_fnPoll)(void *This);                                          /* +0x70 */
} INO_tdstDIDeviceVtbl;
typedef struct INO_tdstDIDeviceObject {
    INO_tdstDIDeviceVtbl *p_stVtbl;
} INO_tdstDIDeviceObject;
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnGetCapabilities, 0x18);
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnSetCooperativeLevel, 0x40);
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnCreateEffect, 0x54);
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnEnumEffects, 0x58);
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnSendForceFeedbackCommand, 0x64);
R3_CHECK_OFFSET(INO_tdstDIDeviceVtbl, p_fnPoll, 0x70);

/* IDirectInput8 du portage (même disposition de table) | EN: IDirectInput8 of the port (same table layout) */
typedef struct INO_tdstDirectInputVtbl {
    void *a2_pvHeader[2];
    void *p_fnQueryInterface;                                                /* +0x08 */
    void *p_fnAddRef;                                                        /* +0x0c */
    ubiU32 (*p_fnRelease)(void *This);                                       /* +0x10 */
    void *p_vDestructor;                                                     /* +0x14 */
    ubiS32 (*p_fnCreateDevice)(void *This, const void *p_stGUID, INO_tdstDIDeviceObject **p_p_stDevice,
                               void *p_vOuter);                              /* +0x18 */
    ubiS32 (*p_fnEnumDevices)(void *This, ubiU32 ulDevType, void *p_fnCallback, void *p_vRef,
                              ubiU32 ulFlags);                               /* +0x1c */
} INO_tdstDirectInputVtbl;
typedef struct INO_tdstDirectInputObject {
    INO_tdstDirectInputVtbl *p_stVtbl;
} INO_tdstDirectInputObject;
R3_CHECK_OFFSET(INO_tdstDirectInputVtbl, p_fnEnumDevices, 0x1c);

#define INO_C_ulDISFFC_PAUSE 0x04
#define INO_C_ulDISFFC_CONTINUE 0x08

/* DIEFFECT de DirectInput (56 octets) | EN: DirectInput DIEFFECT (56 bytes) */
typedef struct INO_tdstDIEffect {
    ubiU32 ulSize;                    /* +0x00 */
    ubiU32 ulFlags;                   /* +0x04 */
    ubiU32 ulDuration;                /* +0x08 */
    ubiU32 ulSamplePeriod;            /* +0x0c */
    ubiU32 ulGain;                    /* +0x10 */
    ubiU32 ulTriggerButton;           /* +0x14 */
    ubiU32 ulTriggerRepeatInterval;   /* +0x18 */
    ubiU32 ulNbAxes;                  /* +0x1c */
    ubiU32 *a_ulAxes;                 /* +0x20 */
    ubiS32 *a_lDirection;             /* +0x24 */
    void *p_stEnvelope;               /* +0x28 */
    ubiU32 ulTypeSpecificParamsSize;  /* +0x2c */
    void *p_vTypeSpecificParams;      /* +0x30 */
    ubiU32 ulStartDelay;              /* +0x34 */
} INO_tdstDIEffect;
R3_CHECK_OFFSET(INO_tdstDIEffect, ulStartDelay, 0x34);

/* Effet de retour de force (88 octets) | EN: Force-feedback effect (88 bytes) */
typedef struct INO_tdstFFBEffect {
    ubiU32 ulEndTime;                 /* +0x00 date de fin (supposé ; 0 : arrêté)
                                       * EN: +0x00 end date (assumed; 0: stopped) */
    ubiS32 lMagnitude;                /* +0x04 force constante (DICONSTANTFORCE, sur 10000)
                                       * EN: +0x04 constant force (DICONSTANTFORCE, out of 10000) */
    INO_tdstDIEffect stEffect;        /* +0x08 */
    ubiU32 ulEnvelopeSize;            /* +0x40 enveloppe (DIENVELOPE) : sa taille, 20
                                       * EN: +0x40 envelope (DIENVELOPE): its size, 20 */
    ubiU32 ulAttackLevel;             /* +0x44 */
    ubiU32 ulAttackTime;              /* +0x48 µs */
    ubiU32 ulFadeLevel;               /* +0x4c */
    ubiU32 ulFadeTime;                /* +0x50 µs */
    INO_tdstDIEffectObject *p_stEffect; /* +0x54 effet créé (NULL : aucun) | EN: +0x54 effect created (NULL: none) */
} INO_tdstFFBEffect;
R3_CHECK_OFFSET(INO_tdstFFBEffect, p_stEffect, 0x54);

/* Description d'un périphérique (table INO_g_a_stDeviceDesc, 2612 octets)
 * EN: Description of a device (table INO_g_a_stDeviceDesc, 2612 bytes) */
#define INO_C_lMaxDevices 20
#define INO_C_lNbFFBEffects 3
#define INO_C_lNbPreCreatedEffects 20
typedef struct INO_tdstDeviceDesc {
    ubiU8 aUnknown000[0x24];
    ubiU32 ulType;                    /* +0x024 type (octet de poids faible : INO_C_ucType…)
                                       * EN: +0x024 type (low byte: INO_C_ucType…) */
    ubiU8 aUnknown028[0x244 - 0x28];
    INO_tdstDIDeviceObject *p_stDIDevice; /* +0x244 périphérique DirectInput | EN: +0x244 DirectInput device */
    INO_tdstFFBEffect a3_stEffect[INO_C_lNbFFBEffects];                  /* +0x248 */
    INO_tdstFFBEffect a20_stPreCreatedEffect[INO_C_lNbPreCreatedEffects]; /* +0x350 */
    struct stDevice *hDevice;         /* +0xa30 */
} INO_tdstDeviceDesc;
R3_CHECK_OFFSET(INO_tdstDeviceDesc, a3_stEffect, 0x248);
R3_CHECK_OFFSET(INO_tdstDeviceDesc, a20_stPreCreatedEffect, 0x350);
R3_CHECK_OFFSET(INO_tdstDeviceDesc, hDevice, 0xa30);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(INO_tdstDeviceDesc) == 2612, "INO_tdstDeviceDesc");
#endif

/* État de la souris (même champ p_stState, vue partielle) | EN: Mouse state (same p_stState field, partial view) */
typedef struct INO_tdstMouseState {
    ubiU8 ucFlags;                    /* +0x00 INO_C_ucState…, INO_C_ucStateLinkedToGLD */
    ubiU8 aPad01[3];
    ubiU32 ulButtons;                 /* +0x04 */
    ubiS32 a_lAxis[3];                /* +0x08 déplacements bruts (X, Y, molette ; supposé)
                                       * EN: +0x08 raw movements (X, Y, wheel; assumed) */
    ubiU8 aUnknown14[0x28 - 0x14];
    ubiS16 swGLDDevice;               /* +0x28 périphérique d'affichage associé | EN: +0x28 associated display device */
    ubiU16 uwPad2a;
    MTH_tdxReal xUnknown2c;           /* +0x2c mis à 1 à l'association (supposé : échelle)
                                       * EN: +0x2c set to 1 on association (assumed: scale) */
    MTH_tdxReal xX;                   /* +0x30 position du pointeur dans la fenêtre, de 0 à 1
                                       * EN: +0x30 pointer position in the window, from 0 to 1 */
    MTH_tdxReal xY;                   /* +0x34 */
    ubiS16 (*p_fnLinkWithGLD)(struct stDevice *p_stDevice, ubiS16 swGLDDevice); /* +0x38 INO_fn_wLinkMouseWithGLD */
    MTH_tdxReal xSensitivity;         /* +0x3c facteur des déplacements de la souris ; 1 à l'association
                                       * EN: +0x3c factor of the mouse movements; 1 on association */
} INO_tdstMouseState;
R3_CHECK_OFFSET(INO_tdstMouseState, xY, 0x34);
#define INO_C_ucStateLinkedToGLD 0x08 /* souris associée à un périphérique d'affichage (supposé)
                                       * EN: mouse associated with a display device (assumed) */
#define INO_M_p_stMouseState(p_stDevice) ((INO_tdstMouseState *)(void *)(p_stDevice)->p_stState)

#define INO_M_p_stKeyboardState(p_stDevice) ((INO_tdstKeyboardState *)(void *)(p_stDevice)->p_stState)

#define INO_C_uwTypeAnyJoystick 20    /* manettes : types 20 à 23 | EN: gamepads: types 20 to 23 */
#define INO_C_ucFirstJoystickType 20
#define INO_C_ucLastJoystickType 23

/* Valeur « singe » (tests automatiques) : bits de lecture simulée (supposé)
 * EN: "Monkey" value (automated tests): simulated read bits (assumed) */
#define INO_C_ulMonkeyJoystick 0x5
#define INO_C_ulMonkeyKeyboard 0x9
#define INO_C_ulMonkeyMouse 0x3

/* Globales (src/ino/globals.tsv) | EN: Globals (src/ino/globals.tsv) */
extern ubiU8 INO_g_ucErmModuleId;
extern ubiS16 INO_g_swInitDone;
extern struct stDevice *INO_g_a_hDevice[INO_C_lMaxDevices];
extern ubiS16 INO_g_swNbDevices;
extern ubiU32 INO_g_ulMonkeyValue;
extern ubiS32 INO_g_lMouseAvailable;
extern INO_tdstDirectInputObject *INO_g_p_stDirectInput;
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
stDevice *INO_fn_hConnectThisDevice(ubiS32 lPad, ubiU32 ulKeepActions);
char INO_fn_cStopFFBEffectWithFade(ubiU32 ulTime, stDevice *p_stDevice, ubiS8 scEffect, MTH_tdxReal xFadeIn,
                                   MTH_tdxReal xFadeOut);
void INO_fn_vStopAllFFBEffectForAllDevice(ubiU32 ulTime);
void INO_fn_vStopAllFFBEffectForDevice(ubiU32 ulTime, stDevice *p_stDevice);
ubiS16 INO_fn_wGetNbDevices(ubiU16 uwType);
ubiS16 INO_fn_wReadAllDevices(ubiU16 uwType, ubiS16 swMode);
ubiS16 INO_fn_wLinkMouseWithGLD(stDevice *p_stDevice, ubiS16 swGLDDevice);

/* ---- Fonctions d'autres modules (ou de INO) pas encore recompilées
 * EN: ---- Functions of other modules (or of INO) not yet rewritten */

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

/* Aides communes des fichiers du module (en ligne) : code d'erreur 6 du module, erreur 4 « non initialisé »
 * EN: Common helpers of the module's files (inline): module error code 6, error 4 "not initialized" */
/* Erreur « module non initialisé » si INO n'est pas initialisé ; 1 s'il l'est
 * EN: "Module not initialized" error if INO is not initialized; 1 if it is */
static inline ubiU8 INO_fn_bCheckInit(void)
{
    if (INO_g_swInitDone == 0) {
        Erm_fn_v_UpdateLastError(6, INO_g_ucErmModuleId, 0, 4, -1, 255,
                                 255, NULL);
        return 0;
    }
    return 1;
}

/* Le périphérique est-il l'un de ceux créés par INO ? | EN: Is the device one of those created by INO? */
static inline ubiU8 INO_fn_bIsCreatedDevice(stDevice *p_stDevice)
{
    ubiS32 i;

    for (i = 0; i < INO_C_lMaxDevices; i++) {
        if (INO_g_a_hDevice[i] == p_stDevice)
            return 1;
    }
    return 0;
}

#endif
