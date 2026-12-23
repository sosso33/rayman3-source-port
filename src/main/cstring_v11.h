/*
 * cstring_v11.h — CString temporaires du portage Mac (src/platform/r3_port.h) : construction, comparaison au code
 * de langue, destruction en ligne. Le destructeur de std::wstring est du code de la bibliothèque standard lié au
 * jeu (0x2660) ; il est écrit ici en C (son nom, « Fv », est partagé par 265 fonctions du fragment).
 *
 * EN: cstring_v11.h — temporary CStrings of the Mac port (src/platform/r3_port.h): construction, comparison
 * with
 * the language code, inline destruction. The std::wstring destructor is standard library code linked into
 * the game (0x2660); it is written here in C (its name, "Fv", is shared by 265 functions of the fragment).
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
 * ses caractères quand c'était la dernière référence
 * EN: std::wstring::~basic_string(this, 0): releases the representation (a zero count is worth 1) and frees it
 * with
 * its characters when it was the last reference */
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

/* Destructeur en ligne d'une CString : table de méthodes de la classe de base, ReleaseBuffer, std::wstring
 * EN: Inline destructor of a CString: base class method table, ReleaseBuffer, std::wstring */
static inline void MAIN_fn_vDestroyCString(R3_CString *p_stThis)
{
    p_stThis->p_vVTable = R3_g_stCStringVTable;
    R3_CString_ReleaseBuffer(p_stThis);
    MAIN_fn_vDestroyWString(p_stThis);
}

#endif
