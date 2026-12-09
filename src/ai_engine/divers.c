/*
 * divers.c — petites fonctions du jeu : table des sinus en virgule fixe, tri des données de morphing, langue
 * lue dans Ubi.ini, taille d'un fichier de protection, réinitialisation des acteurs au changement de secteur.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"
#include "../gam/gam.h"
#include "../mc/mc.h"

#define C_lSinTabSize 8192                    /* entrées pour un tour */
#define C_xTwoPi 6.2831854820251465f
#define C_xSinScale 32767.0f
#define C_xHalf 0.5f

#define C_ulWindowsPathSize 1024
#define C_ulLanguageSize 255

#define C_iSeekEnd 2

extern ubiS16 GAM_g_a_wSinTab[C_lSinTabSize];
extern R3_FILE *GAM_g_p_stProtectionFile;
extern ubiS32 GAM_g_lProtectionValue;

/* 0x18aa30 — table des sinus : 8192 valeurs sur 16 bits (32767 * sin), arrondies au plus proche */
void fn_v_InitSinTab(void)
{
    ubiS32 i;
    MTH_tdxReal xSin;

    for (i = 0; i < C_lSinTabSize / 2; i++) {
        xSin = (MTH_tdxReal)sin(C_xTwoPi * (MTH_tdxReal)i / (MTH_tdxReal)C_lSinTabSize);
        GAM_g_a_wSinTab[i] = (ubiS16)R3_FloatToS32(R3_FMA(C_xSinScale, xSin, C_xHalf));
    }
    for (i = C_lSinTabSize / 2; i < C_lSinTabSize; i++) {
        xSin = (MTH_tdxReal)sin(C_xTwoPi * (MTH_tdxReal)i / (MTH_tdxReal)C_lSinTabSize);
        GAM_g_a_wSinTab[i] = (ubiS16)R3_FloatToS32(R3_FMS(C_xSinScale, xSin, C_xHalf));
    }
}

/* Données de morphing triées par canal puis par indice (vue partielle) */
typedef struct stMorphData {
    ubiU16 uwChannel;                         /* +0x00 */
    ubiU16 uwIndex;                           /* +0x02 */
} stMorphData;

/* 0x1947b0 — comparaison pour qsort : canal puis indice, croissants */
int fn_iCompareMorphData(stMorphData *p_stA, stMorphData *p_stB)
{
    if (p_stA->uwChannel < p_stB->uwChannel)
        return -1;
    if (p_stA->uwChannel > p_stB->uwChannel)
        return 1;
    if (p_stA->uwIndex < p_stB->uwIndex)
        return -1;
    return p_stA->uwIndex > p_stB->uwIndex;
}

/* 0x15e5f0 — lit la langue dans Ubi.ini (résultat inutilisé) ; rend toujours 0 */
int fn_TestTheCDLabel(void)
{
    char szLanguage[C_ulLanguageSize + 1];
    char szIniFile[C_ulWindowsPathSize];

    GetWindowsDirectoryA(szIniFile, C_ulWindowsPathSize);
    strcat(szIniFile, "/UbiSoft/Ubi.ini");
    GetPrivateProfileStringA("Rayman3", "Language", "English", szLanguage, C_ulLanguageSize, szIniFile);
    return 0;
}

/* ---- Protection contre la copie (supposé) : noms de fichiers brouillés (±1 par caractère) ---------------- */

/* Entrée de la table des valeurs attendues (8 octets) */
typedef struct tdstProtectionEntry {
    ubiS32 lUnknown00;
    ubiS32 lValue;                            /* +0x04 taille attendue du fichier (supposé) */
} tdstProtectionEntry;

#define C_ulProtectionNameSize 255
#define C_lRandMax 32767

extern char GAM_g_szProtectionName[];
extern tdstProtectionEntry GAM_g_a_stProtectionTable[10];
extern ubiS32 GAM_g_lProtectionExpected;
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé) */

/* Brouille ou débrouille une chaîne en place : -1 sur les rangs pairs, +1 sur les impairs (involution à un
 * décalage près : l'original l'applique dans les deux sens) */
static void fn_vScrambleName(char *szName)
{
    ubiS32 i;

    for (i = 0; *szName != 0; szName++, i++) {
        if (i & 1)
            *szName = *szName + 1;
        else
            *szName = *szName - 1;
    }
}

/* 0x15e3a0 — choisit au hasard un fichier du CD (selon l'étiquette du disque) et la taille attendue ; 0 si le
 * disque n'est pas reconnu (rend une valeur malgré son « v ») */
ubiS32 fn_vNomALaCon(void)
{
    char *szLabel = GAM_GetCDLabel();
    ubiS32 lEntry;

    if (stricmp(szLabel, "R3_CD2") == 0) {
        switch (rand() * 4 / C_lRandMax) {
        case 0:
            strcpy(GAM_g_szProtectionName, "whedpr]hossn/ajj");
            lEntry = 0;
            break;
        case 1:
            strcpy(GAM_g_szProtectionName, "whedpr]lfmv01-chl");
            lEntry = 1;
            break;
        case 2:
            strcpy(GAM_g_szProtectionName, "whedpr]rx`no60/ajj");
            lEntry = 2;
            break;
        default:
            strcpy(GAM_g_szProtectionName, "h`nde`u`cho[xnske[tnvme[e`u`/gts");
            lEntry = 3;
            break;
        }
    } else if (stricmp(szLabel, "R3_CD3") == 0) {
        switch (rand() * 6 / C_lRandMax) {
        case 0:
            strcpy(GAM_g_szProtectionName, "whedpr]ebbu13-chl");
            lEntry = 4;
            break;
        case 1:
            strcpy(GAM_g_szProtectionName, "whedpr]jo`7//ajj");
            lEntry = 5;
            break;
        case 2:
            strcpy(GAM_g_szProtectionName, "whedpr]lfmv11-chl");
            lEntry = 6;
            break;
        case 3:
            strcpy(GAM_g_szProtectionName, "whedpr]lfmv21-chl");
            lEntry = 7;
            break;
        case 4:
            strcpy(GAM_g_szProtectionName, "whedpr]lptos5w/ajj");
            lEntry = 8;
            break;
        default:
            strcpy(GAM_g_szProtectionName, "whedpr]nvssn/ajj");
            lEntry = 9;
            break;
        }
    } else {
        return 0;
    }
    GAM_g_lProtectionExpected = GAM_g_a_stProtectionTable[lEntry].lValue;
    return 1;
}

/* 0x15e230 — débrouille le nom et ouvre le fichier (sinon dans le répertoire du jeu), puis efface le nom */
void fn_vNomALaCon2(void)
{
    char szName[C_ulProtectionNameSize + 1];

    fn_vScrambleName(GAM_g_szProtectionName);
    GAM_g_lProtectionValue = rand();
    GAM_g_p_stProtectionFile = fopen(GAM_g_szProtectionName, "rb");
    if (GAM_g_p_stProtectionFile == NULL) {
        strcpy(szName, GAM_g_szProtectionName);
        sprintf(GAM_g_szProtectionName, "%s\\%s", GAM_g_szRootDirectory, szName);
        GAM_g_p_stProtectionFile = fopen(GAM_g_szProtectionName, "rb");
        memset(szName, 0, C_ulProtectionNameSize);
    }
    memset(GAM_g_szProtectionName, 0, C_ulProtectionNameSize);
    fn_vScrambleName(GAM_g_szProtectionName);
}

/* 0x15e180 — taille du fichier ouvert par fn_vNomALaCon2, qui est fermé ; rendue et gardée dans
 * GAM_g_lProtectionValue (rend une valeur malgré son « v ») */
ubiS32 fn_vNomALaCon3(void)
{
    if (GAM_g_p_stProtectionFile != NULL) {
        GAM_g_lProtectionValue = rand();
        fseek(GAM_g_p_stProtectionFile, 0, C_iSeekEnd);
        GAM_g_lProtectionValue = ftell(GAM_g_p_stProtectionFile);
        fclose(GAM_g_p_stProtectionFile);
        GAM_g_p_stProtectionFile = NULL;
    }
    return GAM_g_lProtectionValue;
}

/* Liste des secteurs en interaction d'activité d'un secteur (SECT_tdstSector.stListOfSectorsInActivity…) */
typedef struct tdstActivityInteractionNode {
    HIE_tdstSuperObject *hSector;             /* +0x00 */
    struct tdstActivityInteractionNode *hNextBrother; /* +0x04 */
} tdstActivityInteractionNode;

typedef struct tdstActivityInteractionList {
    tdstActivityInteractionNode *hFirstElement; /* +0x00 */
    tdstActivityInteractionNode *hLastElement;  /* +0x04 */
    ubiS32 lNumberOfElements;                   /* +0x08 */
} tdstActivityInteractionList;

#define M_p_stActivityList(hSector) \
    ((tdstActivityInteractionList *)SECT_M_Sector(hSector)->stListOfSectorsInActivityInteraction)

void fn_vReInitActorsWhenSectorBecomesActive(HIE_tdstSuperObject *hSector);

/* Le secteur hSector est-il dans la liste d'activité de hOwner ? (toute la liste est parcourue) */
static ubiU8 fn_bIsInActivityList(HIE_tdstSuperObject *hOwner, HIE_tdstSuperObject *hSector)
{
    tdstActivityInteractionList *p_stList = M_p_stActivityList(hOwner);
    tdstActivityInteractionNode *hNode = p_stList->hFirstElement;
    ubiS32 lCount = p_stList->lNumberOfElements;
    ubiU8 bFound = 0;

    for (; lCount > 0; lCount--) {
        if (hNode->hSector == hSector)
            bFound = 1;
        hNode = hNode->hNextBrother;
    }
    return bFound;
}

/* 0x1b3a80 — changement de secteur du joueur : réinitialise les acteurs des secteurs d'activité de l'ancien
 * secteur qui ne sont ni le nouveau ni dans ses secteurs d'activité, puis l'ancien s'il n'est pas dans ceux du
 * nouveau */
void fn_vInitObjectsWhenPlayerChangeSector(HIE_tdstSuperObject *hPlayer, HIE_tdstSuperObject *hOldSector,
                                           HIE_tdstSuperObject *hNewSector)
{
    tdstActivityInteractionList *p_stList = M_p_stActivityList(hOldSector);
    tdstActivityInteractionNode *hNode = p_stList->hFirstElement;
    ubiS32 lCount = p_stList->lNumberOfElements;
    HIE_tdstSuperObject *hSector;
    ubiU8 bFound;

    (void)hPlayer;
    for (; lCount > 0; lCount--) {
        hSector = hNode->hSector;
        if (hSector == hNewSector)
            bFound = 1;
        else
            bFound = fn_bIsInActivityList(hNewSector, hSector);
        if (!bFound)                       /* bf eq après clrlwi. : appel quand le secteur n'a PAS été trouvé */
            fn_vReInitActorsWhenSectorBecomesActive(hSector);
        hNode = hNode->hNextBrother;
    }
    if (!fn_bIsInActivityList(hNewSector, hOldSector))
        fn_vReInitActorsWhenSectorBecomesActive(hOldSector);
}

/* ---- Hiérarchie dynamique ------------------------------------------------------------------------------ */

#define C_ulPersoTypeDivers 2                 /* HIE_tdstSuperObject.ulTypeOfLinkedObject d'un perso */

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter *p_stNode);

#define C_lStaticHierarchyDrawMask ((ubiS32)0xee7fffff) /* bits ajoutés au masque d'affichage (supposé) */

/* 0x1a3f30 — ajoute les bits du masque d'affichage à tout le sous-arbre (l'original appelle les accesseurs de
 * HIE au-delà de quelques niveaux d'appels en ligne : même effet) */
void fn_vReinitTheStaticHierarchie(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    HIE_fn_vSetSuperObjectDrawMask(hSO, HIE_fn_lGetSuperObjectDrawMask(hSO) | C_lStaticHierarchyDrawMask);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vReinitTheStaticHierarchie(hChild);
}

/* Rattache à hNewFather les persos fils de hFather (sans fils en premier) */
static void fn_vMovePersoChildren(HIE_tdstSuperObject *hFather, HIE_tdstSuperObject *hNewFather)
{
    HIE_tdstSuperObject *hChild = hFather->hFirstElement;
    HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);

    while (hChild != NULL) {
        if (hChild->ulTypeOfLinkedObject == C_ulPersoTypeDivers)
            HIE_fn_vChangeFather(hChild, hNewFather, 0);
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
}

/* Défait les liens père-fils des persos plates-formes de hWorld ; s'arrête au premier perso qui n'est pas une
 * plate-forme */
static void fn_vDestructFatherSonLinksInWorld(HIE_tdstSuperObject *hWorld)
{
    HIE_tdstSuperObject *hSO = hWorld->hFirstElement;
    HIE_tdstSuperObject *hNext = HIE_fn_hForceGetSuperObjectNextBrother(hSO);

    while (hSO != NULL) {
        if (hSO->ulTypeOfLinkedObject == C_ulPersoTypeDivers) {
            if (M_hStdGame(hSO)->ucPlatFormType == 0)
                return;
            fn_vMovePersoChildren(hSO, hWorld);
        }
        hSO = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
}

/* 0x1ace80 — les persos fils du personnage principal et des plates-formes redeviennent fils du monde
 * dynamique (ou du monde dynamique inactif) */
void fn_vDestructAllFatherSonLinks(void)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hNext;

    hSO = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hSO);
    while (hSO != NULL) {
        if (hSO->ulTypeOfLinkedObject == C_ulPersoTypeDivers)
            HIE_fn_vChangeFather(hSO, GAM_g_hDynamicWorld, M_hStdGame(hSO)->ucPlatFormType);
        hSO = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
    fn_vDestructFatherSonLinksInWorld(GAM_g_hDynamicWorld);
    fn_vDestructFatherSonLinksInWorld(GAM_g_hInactiveDynamicWorld);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstProtectionEntry GAM_g_a_stProtectionTable[10] = {{812610160, 26306400}, {829387376, 17646901}, {846164592, 18386102}, {862941808, 494400828}, {879719024, 18907800}, {896496240, 21871001}, {913273456, 28943202}, {930050672, 60848303}, {946827888, -7832396}, {963605104, 32594205}};   /* données+0x10ea8 */
ubiS16 GAM_g_a_wSinTab[C_lSinTabSize];   /* données+0x20b138 */
HIE_tdstSuperObject *GAM_g_hDynamicWorld;   /* données+0x278d30 */
HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;   /* données+0x278d28 */
ubiS32 GAM_g_lProtectionExpected;   /* données+0x1ef990 */
ubiS32 GAM_g_lProtectionValue = 62100495;   /* données+0x10ea0 */
R3_FILE *GAM_g_p_stProtectionFile;   /* données+0x1ef268 */
char GAM_g_szProtectionName[256];   /* données+0x1ef270 */
char GAM_g_szRootDirectory[1];   /* données+0x24beb8 */
#endif /* R3_NATIVE */
