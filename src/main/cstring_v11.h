/*
 * cstring_v11.h — CString temporaires du portage Mac (src/platform/r3_port.h) : construction, comparaison au code
 * de langue, destruction en ligne. Le destructeur de std::wstring est du code de la bibliothèque standard lié au
 * jeu (0x2660) ; il est écrit ici en C (son nom, « Fv », est partagé par 265 fonctions du fragment).
 */
#ifndef R3_CSTRING_V11_H
#define R3_CSTRING_V11_H

#include "../platform/r3_port.h"

/* CString(szText, -1, CString::smDefaultTextEncoding) */
static inline void MAIN_fn_vConstructCString(R3_CString *p_stThis, const char *szText)
{
    R3_CString_Construct(p_stThis, szText, -1, *R3_g_p_ulCStringDefaultTextEncoding);
}

/* 0x2660 — std::wstring::~basic_string(this, 0) : rend la représentation (un compte nul vaut 1) et la libère avec
 * ses caractères quand c'était la dernière référence */
static inline void MAIN_fn_vDestroyWString(R3_CString *p_stThis)
{
    R3_tdstWStringRep *p_stRep = p_stThis->p_stRep;

    if (p_stRep->ulRefCount == 0)
        p_stRep->ulRefCount = 1;
    p_stRep->ulRefCount--;
    if (p_stRep->ulRefCount != 0)
        p_stRep = NULL;
    p_stThis->p_stRep = p_stRep;
    if (p_stRep != NULL) {
        R3_Delete((void *)p_stRep->p_wData);
        R3_Delete(p_stThis->p_stRep);
    }
}

/* Destructeur en ligne d'une CString : table de méthodes de la classe de base, ReleaseBuffer, std::wstring */
static inline void MAIN_fn_vDestroyCString(R3_CString *p_stThis)
{
    p_stThis->p_vVTable = R3_g_stCStringVTable;
    R3_CString_ReleaseBuffer(p_stThis);
    MAIN_fn_vDestroyWString(p_stThis);
}

#endif
