"""Schéma du chargeur natif, lot fixe (vague 17) : structures lues au curseur par PLD (fixe, niveau, transition),
textes (FON), table aléatoire (RND), vidéos (VID), démo (DEMO), positions de sous-cartes. Format : voir l'en-tête
de walk.py (OVR). Les racines elles-mêmes sont dans walk.py (fix_roots, level_roots, transit_roots)."""


def _n(champ, *autres):
    """Longueur lue dans un champ (ou la somme de plusieurs) de l'instance."""
    def f(ctx):
        return sum(ctx.field(c) for c in (champ,) + autres)
    return f


OVR = {
    # --- FON ---------------------------------------------------------------------------------------------
    # FON_fn_szGetTextPointerForHandle : d_stLanguages[ucCurrentLanguage].d_szTexts[hText], une entrée par langue
    'FON_tdstGeneral.d_stLanguages': lambda ctx: ('struct FON_tdstLanguageTexts', ctx.field('uwNbLanguages')),
    'FON_tdstLanguageTexts.d_szTexts': lambda ctx: ('char *', ctx.field('uwNbTexts')),
    # FON_fn_szGetTextPointerForHandle : p_stMiscTexts->d_szTexts[hText - 20000]
    'FON_tdstMiscTexts.d_szTexts': lambda ctx: ('char *', ctx.field('uwNbTexts')),

    # --- RND ---------------------------------------------------------------------------------------------
    # RND_fn_ulNextValue : p_ulTable[ulIndex], ulIndex remis à 0 dès qu'il atteint ulSizeOfTable
    'RND_tdstRandomStructure.p_ulTable': lambda ctx: ('unsigned int', ctx.field('ulSizeOfTable')),

    # --- VID ---------------------------------------------------------------------------------------------
    # VID_fn_… (vid.c) : for (i = 0; i < ulNbVideos; i++) d_stVideos[i].szName
    'VID_tdstVideoList.d_stVideos': lambda ctx: ('struct VID_tdstVideo', ctx.field('ulNbVideos')),

    # --- DEMO --------------------------------------------------------------------------------------------
    # DEMO_g_p_stSOList->p_stFirst, maillons suivis par p_stNext (demo.c) ; p_stLast : dernier maillon
    'DEMO_tdstSOList.p_stLast': 'struct DEMO_tdstSONode *',

    # --- positions de sous-cartes ------------------------------------------------------------------------
    # gam_engine_loop.c : la position rendue par GAM_fn_hGetSubMapPosition est recopiée mot à mot dans la
    # MAT_tdstTransformation du personnage principal (nulle dans tous les niveaux Mac)
    'GAM_tdstSubMapPosition.hPosition': 'struct MAT_tdstTransformation *',

    # --- PLD : niveau ------------------------------------------------------------------------------------
    # SOL_fn_…(sol.c) : for (ulCount = ulNbSOL; …; d_p_stSOL++)
    'PLD_tdstLevelMisc.d_p_stSOL': lambda ctx: ('struct SOL_tdstSOL_ *', ctx.field('ulNbSOL')),
    # PLD_fn_vLoadLevel : d_ulEventOffsets[0 .. ulNbTransitionSoundEvents + ulNbLevelSoundEvents[ (décalages NON
    # relogés de mots qui contiennent un identifiant d'événement sonore, remplacé par son adresse)
    'PLD_tdstLevelMisc.d_ulSoundEventOffsets': lambda ctx: ('unsigned int', _n('ulNbLevelSoundEvents',
                                                                              'ulNbTransitionSoundEvents')(ctx)),
    # GLI_fn_vHandleArrayOfGeometricAfterLoading : objets, paramètres et drapeaux indexés de 0 à lNbObjects ;
    # paramètre = GLI_hGetRLI(…) (gam_level.c), RLI libéré par ISI_fn_vFreeISI (send_module_v7.c)
    'PLD_tdstLevelTransitionObjects.d_p_stObjects': lambda ctx: ('struct GEO_tdstGeometricObject *', ctx.field('lNbObjects')),
    'PLD_tdstLevelTransitionObjects.d_p_vParams': lambda ctx: ('struct ISI_tdstISI *', ctx.field('lNbObjects')),
    'PLD_tdstLevelTransitionObjects.d_ucFlags': lambda ctx: ('unsigned char', ctx.field('lNbObjects')),
    # COL : &COL_g_d_lOctreeFaceStamp[xFace + base de l'élément] (col.c, int.c) ; longueur : ulNbOctreeFaceStamps
    'PLD_tdstLevelMisc.d_lOctreeFaceStamp': lambda ctx: ('int', ctx.field('ulNbOctreeFaceStamps')),
    # --- PLD : zone de transition (PLD_fn_vReadTransitionArea), mêmes tableaux dans un autre ordre ---------
    'PLD_tdstTransitionObjects.d_p_stObjects': lambda ctx: ('struct GEO_tdstGeometricObject *', ctx.field('lNbObjects')),
    'PLD_tdstTransitionObjects.d_p_vParams': lambda ctx: ('struct ISI_tdstISI *', ctx.field('lNbObjects')),
    'PLD_tdstTransitionObjects.d_ucFlags': lambda ctx: ('unsigned char', ctx.field('lNbObjects')),
}
