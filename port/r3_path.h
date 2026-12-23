/* port/r3_path.h — chemins du jeu (à la Windows, dossier courant virtuel) → chemins de l'hôte (port/r3_path.c)
 * EN: port/r3_path.h — game paths (Windows style, virtual current directory) → host paths (port/r3_path.c) */
#ifndef R3_PATH_H
#define R3_PATH_H
#include <stddef.h>

#define R3_C_ulMaxPath 1024
#define R3_C_szVirtualRoot "\\Rayman3"   /* dossier virtuel du jeu | EN: virtual game directory */
#define R3_C_szVolume "Rayman3"          /* volume Mac du jeu (exécutable virtuel « Rayman3:Rayman 3 »)
                                          * EN: Mac volume of the game (virtual executable "Rayman3:Rayman 3") */

int R3_bHostPath(const char *szGamePath, char *szHost, size_t ulHost);  /* 1 si traduit | EN: 1 if translated */
void R3_vSetCwd(const char *szGamePath);
const char *R3_szGetCwd(void);                                        /* « C:\… » */
#endif
