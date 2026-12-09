/* port/r3_path.h — chemins du jeu (à la Windows, dossier courant virtuel) → chemins de l'hôte (port/r3_path.c) */
#ifndef R3_PATH_H
#define R3_PATH_H
#include <stddef.h>

#define R3_C_ulMaxPath 1024
#define R3_C_szVirtualRoot "\\Rayman3"   /* dossier virtuel du jeu (exécutable : C:\Rayman3\Rayman3.exe) */

int R3_bHostPath(const char *szGamePath, char *szHost, size_t ulHost);  /* 1 si traduit */
void R3_vSetCwd(const char *szGamePath);
const char *R3_szGetCwd(void);                                        /* « C:\… » */
#endif
