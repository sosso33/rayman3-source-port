/*
 * avi_v7.c — fichiers rangés dans un conteneur RIFF « AVI » (chemin « conteneur@fichier.ext ») : ouverture du
 * conteneur et recherche du bloc dont le type est l'extension et le nom celui du fichier.
 * EN: avi_v7.c — files stored in a RIFF "AVI" container (path "container@file.ext"): opening the
 * container and searching for the chunk whose type is the extension and whose name is that of the file.
 */
#include "../platform/r3_port.h"

#define FIL_C_lPathSize 1024
#define FIL_C_lTypeSize 8
#define FIL_C_lTypeLength 4
#define FIL_C_cContainerSeparator '@'
#define FIL_C_lNotFound (-1)
#define FIL_C_lSeekSet 0
#define FIL_C_lSeekCur 1

/* En-tête RIFF (12 octets) et en-tête de bloc (8 octets), lus tels quels puis retournés (CByteSwap)
 * EN: RIFF header (12 bytes) and chunk header (8 bytes), read as is then swapped (CByteSwap) */
typedef struct FIL_tdstRiffHeader {
    char a_cId[4];                            /* +0x00 « RIFF » | EN: +0x00 "RIFF" */
    ubiU32 ulSize;                            /* +0x04 taille après ce champ | EN: +0x04 size after this field */
    char a_cType[4];                          /* +0x08 « AVI  » | EN: +0x08 "AVI " */
} FIL_tdstRiffHeader;

typedef struct FIL_tdstChunkHeader {
    char a_cId[4];                            /* +0x00 type du bloc | EN: +0x00 chunk type */
    ubiU32 ulSize;                            /* +0x04 taille des données (complétée à un nombre pair)
                                               * EN: +0x04 data size (padded to an even number) */
} FIL_tdstChunkHeader;

extern FIL_tdstRiffHeader FIL_g_stAviRiffHeader;
extern FIL_tdstChunkHeader FIL_g_stAviChunkHeader;
extern const ubiS32 *FIL_g_p_lAviRiffTemplate;
extern const ubiS32 *FIL_g_p_lAviChunkTemplate;

long fn_lCheckForFileinAVI(R3_FILE *p_stFile, char *szName, char *szType);

/* 0xa1e60 — cherche dans le conteneur AVI un bloc du type szType (4 caractères) dont les données commencent par le
 * nom szName (longueur sur un octet, puis le nom ; nom vide : premier bloc du type) ; rend la position des
 * données qui suivent le nom, ou -1
 * EN: searches the AVI container for a chunk of type szType (4 characters) whose data starts with the
 * name szName (one-byte length, then the name; empty name: first chunk of the type); returns the position of
 * the data following the name, or -1 */
long fn_lCheckForFileinAVI(R3_FILE *p_stFile, char *szName, char *szType)
{
    long lResult = FIL_C_lNotFound;
    long lEnd;
    ubiU8 ucNameLength;
    char szFoundName[FIL_C_lPathSize];
    long lPos;

    if (fseek(p_stFile, 0, FIL_C_lSeekSet) != 0)
        return lResult;
    if (fread(&FIL_g_stAviRiffHeader, 1, sizeof(FIL_tdstRiffHeader), p_stFile) != sizeof(FIL_tdstRiffHeader))
        return lResult;
    if (strncmp(FIL_g_stAviRiffHeader.a_cId, "RIFF", FIL_C_lTypeLength) != 0)
        return lResult;
    if (strncmp(FIL_g_stAviRiffHeader.a_cType, "AVI ", FIL_C_lTypeLength) != 0)
        return lResult;
    R3_ByteSwapApplyTemplate(&FIL_g_stAviRiffHeader, FIL_g_p_lAviRiffTemplate, 1, 0);
    ucNameLength = 0;
    lEnd = (long)(ubiS32)FIL_g_stAviRiffHeader.ulSize + 8;
    while ((lPos = ftell(p_stFile)) != -1 && lPos < lEnd
           && fread(&FIL_g_stAviChunkHeader, 1, sizeof(FIL_tdstChunkHeader), p_stFile) == sizeof(FIL_tdstChunkHeader)) {
        R3_ByteSwapApplyTemplate(&FIL_g_stAviChunkHeader, FIL_g_p_lAviChunkTemplate, 1, 0);
        /* le nom lu n'est pas terminé par l'original : il compte sur le zéro final enregistré dans le bloc
         * EN: the name read is not terminated by the original: it relies on the final zero stored in the chunk */
        if (strncmp(FIL_g_stAviChunkHeader.a_cId, szType, FIL_C_lTypeLength) == 0
            && fread(&ucNameLength, 1, 1, p_stFile) == 1) {
            R3_size_t ulRead = fread(szFoundName, 1, ucNameLength, p_stFile);

            if (ucNameLength == ulRead && (strlen(szName) == 0 || stricmp(szFoundName, szName) == 0))
                return ftell(p_stFile);
        }
        if (fseek(p_stFile, (long)(FIL_g_stAviChunkHeader.ulSize + (FIL_g_stAviChunkHeader.ulSize & 1)),
                  FIL_C_lSeekCur) != 0)
            return lResult;
    }
    return lResult;
}

/* 0xa1ca0 — ouvre un fichier ; « conteneur@nom.ext » : ouvre le conteneur et place *p_lOffset sur les données du
 * bloc de type « .EXT » (« .CNT » par défaut) et de ce nom (0 et retour au début si absent)
 * EN: opens a file; "container@name.ext": opens the container and sets *p_lOffset to the data of the
 * chunk of type ".EXT" (".CNT" by default) with this name (0 and back to the start if absent) */
R3_FILE *fn_p_stExtendedFopenForCNTinAVI(char *szPath, long *p_lOffset)
{
    char szType[FIL_C_lTypeSize];
    char szContainer[FIL_C_lPathSize];
    char szName[FIL_C_lPathSize];
    char *p_cSeparator;
    R3_FILE *p_stFile;

    *p_lOffset = 0;
    p_cSeparator = strrchr(szPath, FIL_C_cContainerSeparator);
    if (p_cSeparator != NULL) {
        char *p_cExtension;

        strcpy(szContainer, p_cSeparator + 1);
        strcpy(szName, szPath);
        szName[p_cSeparator - szPath] = 0;
        p_cExtension = strrchr(szName, '.');
        if (p_cExtension != NULL) {
            memset(szType, 0, 5);
            strncpy(szType, p_cExtension, FIL_C_lTypeLength);
            *p_cExtension = 0;
        } else {
            strcpy(szType, ".CNT");
        }
    } else {
        strcpy(szContainer, szPath);
        szName[0] = 0;
        strcpy(szType, ".CNT");
    }
    strupr(szName);
    strupr(szType);
    p_stFile = fopen(szContainer, "rb");
    if (p_stFile != NULL) {
        long lOffset = fn_lCheckForFileinAVI(p_stFile, szName, szType);

        *p_lOffset = lOffset;
        if (lOffset == FIL_C_lNotFound) {
            *p_lOffset = 0;
            rewind(p_stFile);
        }
    }
    return p_stFile;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
static const int r3d_18d38[1] = {1};   /* données+0x18d38, sans nom (taille supposée) */
static const int r3d_18d74[1] = {1};   /* données+0x18d74, sans nom (taille supposée) */
const ubiS32 *FIL_g_p_lAviChunkTemplate = r3d_18d74;   /* données+0x18d98 */
const ubiS32 *FIL_g_p_lAviRiffTemplate = r3d_18d38;   /* données+0x18d70 */
FIL_tdstChunkHeader FIL_g_stAviChunkHeader;   /* données+0x189ac0 */
FIL_tdstRiffHeader FIL_g_stAviRiffHeader;   /* données+0x189ac8 */
#endif /* R3_NATIVE */
