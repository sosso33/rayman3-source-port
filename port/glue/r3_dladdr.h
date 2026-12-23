/*
 * port/glue/r3_dladdr.h — dladdr (nom du symbole qui contient une adresse) pour les diagnostics de la colle
 * (r3_ago3.c, r3_agocheck.c). Plates-formes sans table des symboles à l'exécution (PS Vita, Windows) : dladdr répond « inconnu »
 * et les diagnostics donnent les adresses brutes.
 *
 * EN: port/glue/r3_dladdr.h — dladdr (name of the symbol containing an address) for the glue diagnostics
 * (r3_ago3.c, r3_agocheck.c). Platforms without a symbol table at run time (PS Vita, Windows): dladdr answers "unknown"
 * and the diagnostics give raw addresses.
 */
#ifndef R3_DLADDR_H
#define R3_DLADDR_H

#if defined(__vita__) || defined(_WIN32)
typedef struct {
    const char *dli_fname;
    void *dli_fbase;
    const char *dli_sname;
    void *dli_saddr;
} Dl_info;
static inline int dladdr(const void *p_vAddr, Dl_info *p_stInfo)
{
    (void)p_vAddr;
    (void)p_stInfo;
    return 0;
}
#else
#include <dlfcn.h>
#endif

#endif
