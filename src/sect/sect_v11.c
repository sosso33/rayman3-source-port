/*
 * sect_v11.c — module SECT, vague 11 : accès aux informations de secteur d'un perso (tdstSectInfo).
 * EN: sect_v11.c — SECT module, wave 11: access to the sector information of a character (tdstSectInfo).
 */
#include "sect.h"
#include "../platform/r3_port.h"
#include "../gam/gam_object.h"

HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo);

/* 0x1887d0 — secteur où se trouve le perso | EN: sector where the character is */
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(tdstSectInfo *p_stSectInfo)
{
    return p_stSectInfo->hCurrentSector;
}
