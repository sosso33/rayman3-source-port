/*
 * ino_monkey.c — module INO, vague 11 : lecture simulée (« singe », tests automatiques) de la manette et de la
 * souris : chaque axe et les boutons sont tirés au hasard avec rand().
 * EN: ino_monkey.c — INO module, wave 11: simulated read ("monkey", automated tests) of the gamepad and the
 * mouse: each axis and the buttons are drawn at random with rand().
 */
#include "ino.h"
#include "../platform/r3_port.h"

#define INO_C_xRandMax 32767.0f            /* RAND_MAX de la bibliothèque C | EN: RAND_MAX of the C library */
#define INO_C_xDiceFaces 130.0f            /* dé de 0 à 130 | EN: die from 0 to 130 */
#define INO_C_ucDiceNewValue 125           /* au-delà : nouvelle valeur tirée | EN: beyond: new value drawn */
#define INO_C_ucDiceRelease 122            /* au-delà (jusqu'à 125) : valeur remise à 0
                                            * EN: beyond (up to 125): value reset to 0 */
#define INO_C_xButtonsRange 255.0f         /* boutons : 8 bits tirés | EN: buttons: 8 bits drawn */
#define INO_C_xMouseAxisRange 510.0f       /* souris : déplacement de -255 à 255
                                            * EN: mouse: movement from -255 to 255 */
#define INO_C_xMouseAxisMin -255.0f
#define INO_C_lNbJoyMonkeyAxes 6

/* Tirage dans [0, 1] (int → réel, puis division en simple précision)
 * EN: Draw in [0, 1] (int → float, then single-precision division) */
static MTH_tdxReal INO_fn_xRandom01(void)
{
    return (MTH_tdxReal)rand() / INO_C_xRandMax;
}

/* Dé de 0 à 130 (octet de poids faible de la troncature) | EN: Die from 0 to 130 (low byte of the truncation) */
static ubiU8 INO_fn_ucMonkeyDice(void)
{
    return (ubiU8)R3_FloatToS32(INO_C_xDiceFaces * INO_fn_xRandom01());
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 INO_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Nouvelle valeur d'un axe de la manette : de -lRange à lRange (2 × lRange et -lRange modulo 2^32)
 * EN: New value of a gamepad axis: from -lRange to lRange (2 × lRange and -lRange modulo 2^32) */
static void INO_fn_vMonkeyJoyAxis(ubiS32 *p_lAxis, INO_tdstJoyCaps *p_stCaps)
{
    ubiU8 ucDice = INO_fn_ucMonkeyDice();

    if (ucDice > INO_C_ucDiceNewValue) {
        ubiS32 lRange = p_stCaps->a_stAxis[0].lRange;   /* demi-amplitude du PREMIER axe, pour les six axes
                                                         * EN: half-range of the FIRST axis, for all six axes */
        MTH_tdxReal xRandom = INO_fn_xRandom01();

        *p_lAxis = R3_FloatToS32(R3_FMA((MTH_tdxReal)(ubiS32)((ubiU32)lRange * 2u), xRandom,
                                        (MTH_tdxReal)(ubiS32)(0u - (ubiU32)lRange)));
    } else if (ucDice > INO_C_ucDiceRelease) {
        *p_lAxis = 0;
    }
}

/* Nouvelle valeur d'un axe de la souris : de -255 à 255 | EN: New value of a mouse axis: from -255 to 255 */
static void INO_fn_vMonkeyMouseAxis(ubiS32 *p_lAxis)
{
    ubiU8 ucDice = INO_fn_ucMonkeyDice();

    if (ucDice > INO_C_ucDiceNewValue)
        *p_lAxis = R3_FloatToS32(R3_FMA(INO_C_xMouseAxisRange, INO_fn_xRandom01(), INO_C_xMouseAxisMin));
    else if (ucDice > INO_C_ucDiceRelease)
        *p_lAxis = 0;
}

/* Boutons : huit bits tirés | EN: Buttons: eight bits drawn */
static void INO_fn_vMonkeyButtons(ubiU32 *p_ulButtons)
{
    ubiU8 ucDice = INO_fn_ucMonkeyDice();

    if (ucDice > INO_C_ucDiceNewValue)
        *p_ulButtons = INO_fn_ulFloatToU32(INO_C_xButtonsRange * INO_fn_xRandom01());
    else if (ucDice > INO_C_ucDiceRelease)
        *p_ulButtons = 0;
}

/* 0x134f40 : lecture simulée de la manette : six axes puis les boutons ; rend 1
 * EN: simulated gamepad read: six axes then the buttons; returns 1 */
ubiS16 INO_fn_wReadJoystickMonkey(stDevice *p_stDevice)
{
    INO_tdstJoyState *p_stState = p_stDevice->p_stState;
    INO_tdstJoyCaps *p_stCaps = p_stDevice->p_stCaps;
    ubiS32 i;

    p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateRead) & (ubiU8)~INO_C_ucStateError;
    for (i = 0; i < INO_C_lNbJoyMonkeyAxes; i++)
        INO_fn_vMonkeyJoyAxis(i < INO_C_lNbAxes ? &p_stState->a_lAxis[i] : &p_stState->a3_lOtherAxis[i - INO_C_lNbAxes],
                              p_stCaps);
    INO_fn_vMonkeyButtons(&p_stState->ulButtons);
    return 1;
}

/* 0x137430 : lecture simulée de la souris : trois axes puis les boutons ; rend 1
 * EN: simulated mouse read: three axes then the buttons; returns 1 */
ubiS16 INO_fn_wReadMonkeyMouse(stDevice *p_stDevice)
{
    INO_tdstMouseState *p_stState = INO_M_p_stMouseState(p_stDevice);
    ubiS32 i;

    p_stState->ucFlags = (ubiU8)(p_stState->ucFlags | INO_C_ucStateRead) & (ubiU8)~INO_C_ucStateError;
    for (i = 0; i < 3; i++)
        INO_fn_vMonkeyMouseAxis(&p_stState->a_lAxis[i]);
    INO_fn_vMonkeyButtons(&p_stState->ulButtons);
    return 1;
}
