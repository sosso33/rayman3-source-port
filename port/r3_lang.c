/* port/r3_lang.c — langue des textes destinés au joueur (r3_lang.h)
 * EN: port/r3_lang.c — language of the player-facing texts (r3_lang.h) */
#include <stdlib.h>
#include <string.h>

#include "host/r3_host.h"
#include "r3_lang.h"

int R3_bFrench(void)
{
    static int iFrench = -1;
    if (iFrench < 0) {
        const char *szEnv = getenv("R3_LANG");
        char szSystem[8] = "";
        if (szEnv == NULL || szEnv[0] == '\0') {
            R3HOST_SystemLanguage(szSystem, sizeof szSystem);
            szEnv = szSystem;
        }
        iFrench = strncmp(szEnv, "fr", 2) == 0;
    }
    return iFrench;
}
