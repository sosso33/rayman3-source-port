"""Schéma du chargeur natif, lot fixe (vague 17) : structures lues au curseur par PLD (fixe, niveau, transition),
textes (FON), table aléatoire (RND), vidéos (VID), démo (DEMO), positions de sous-cartes. Format : voir l'en-tête
de walk.py (OVR). Les racines elles-mêmes sont dans walk.py (fix_roots, level_roots, transit_roots).

EN: Schema of the native loader, fix batch (wave 17): structures read at the cursor by PLD (fix, level,
transition), texts (FON), random table (RND), videos (VID), demo (DEMO), sub-map positions. Format: see the
header of walk.py (OVR). The roots themselves are in walk.py (fix_roots, level_roots, transit_roots)."""


def _n(champ, *autres):
    """Longueur lue dans un champ (ou la somme de plusieurs) de l'instance.
    EN: Length read in a field (or the sum of several) of the instance."""
    def f(ctx):
        return sum(ctx.field(c) for c in (champ,) + autres)
    return f


OVR = {
    # --- FON ---------------------------------------------------------------------------------------------
    # FON_fn_szGetTextPointerForHandle : d_stLanguages[ucCurrentLanguage].d_szTexts[hText], une entrée par langue
    # EN: --- FON ---------------------------------------------------------------------------------------------
    # FON_fn_szGetTextPointerForHandle: d_stLanguages[ucCurrentLanguage].d_szTexts[hText], one entry per language
    'FON_tdstGeneral.d_stLanguages': lambda ctx: ('struct FON_tdstLanguageTexts', ctx.field('uwNbLanguages')),
    'FON_tdstLanguageTexts.d_szTexts': lambda ctx: ('char *', ctx.field('uwNbTexts')),
    # FON_fn_szGetTextPointerForHandle : p_stMiscTexts->d_szTexts[hText - 20000]
    # EN: FON_fn_szGetTextPointerForHandle: p_stMiscTexts->d_szTexts[hText - 20000]
    'FON_tdstMiscTexts.d_szTexts': lambda ctx: ('char *', ctx.field('uwNbTexts')),

    # --- RND ---------------------------------------------------------------------------------------------
    # RND_fn_ulNextValue : p_ulTable[ulIndex], ulIndex remis à 0 dès qu'il atteint ulSizeOfTable
    # EN: --- RND ---------------------------------------------------------------------------------------------
    # RND_fn_ulNextValue: p_ulTable[ulIndex], ulIndex reset to 0 as soon as it reaches ulSizeOfTable
    'RND_tdstRandomStructure.p_ulTable': lambda ctx: ('unsigned int', ctx.field('ulSizeOfTable')),

    # --- VID ---------------------------------------------------------------------------------------------
    # VID_fn_… (vid.c) : for (i = 0; i < ulNbVideos; i++) d_stVideos[i].szName
    # EN: --- VID ---------------------------------------------------------------------------------------------
    # VID_fn_… (vid.c): for (i = 0; i < ulNbVideos; i++) d_stVideos[i].szName
    'VID_tdstVideoList.d_stVideos': lambda ctx: ('struct VID_tdstVideo', ctx.field('ulNbVideos')),

    # --- DEMO --------------------------------------------------------------------------------------------
    # DEMO_g_p_stSOList->p_stFirst, maillons suivis par p_stNext (demo.c) ; p_stLast : dernier maillon
    # EN: --- DEMO --------------------------------------------------------------------------------------------
    # DEMO_g_p_stSOList->p_stFirst, links followed by p_stNext (demo.c); p_stLast: last link
    'DEMO_tdstSOList.p_stLast': 'struct DEMO_tdstSONode *',

    # --- positions de sous-cartes ------------------------------------------------------------------------
    # gam_engine_loop.c : la position rendue par GAM_fn_hGetSubMapPosition est recopiée mot à mot dans la
    # MAT_tdstTransformation du personnage principal (nulle dans tous les niveaux Mac)
    # EN: --- sub-map positions -------------------------------------------------------------------------------
    # gam_engine_loop.c: the position returned by GAM_fn_hGetSubMapPosition is copied word by word into the
    # MAT_tdstTransformation of the main perso (null in all Mac levels)
    'GAM_tdstSubMapPosition.hPosition': 'struct MAT_tdstTransformation *',

    # --- PLD : niveau ------------------------------------------------------------------------------------
    # SOL_fn_…(sol.c) : for (ulCount = ulNbSOL; …; d_p_stSOL++)
    # EN: --- PLD: level --------------------------------------------------------------------------------------
    # SOL_fn_…(sol.c): for (ulCount = ulNbSOL; …; d_p_stSOL++)
    'PLD_tdstLevelMisc.d_p_stSOL': lambda ctx: ('struct SOL_tdstSOL_ *', ctx.field('ulNbSOL')),
    # PLD_fn_vLoadLevel : d_ulEventOffsets[0 .. ulNbTransitionSoundEvents + ulNbLevelSoundEvents[ (décalages NON
    # relogés de mots qui contiennent un identifiant d'événement sonore, remplacé par son adresse)
    # EN: PLD_fn_vLoadLevel: d_ulEventOffsets[0 .. ulNbTransitionSoundEvents + ulNbLevelSoundEvents[ (NOT relocated
    # offsets of words that contain a sound event identifier, replaced by its address)
    'PLD_tdstLevelMisc.d_ulSoundEventOffsets': lambda ctx: ('unsigned int', _n('ulNbLevelSoundEvents',
                                                                              'ulNbTransitionSoundEvents')(ctx)),
    # GLI_fn_vHandleArrayOfGeometricAfterLoading : objets, paramètres et drapeaux indexés de 0 à lNbObjects ;
    # paramètre = GLI_hGetRLI(…) (gam_level.c), RLI libéré par ISI_fn_vFreeISI (send_module_v7.c)
    # EN: GLI_fn_vHandleArrayOfGeometricAfterLoading: objects, parameters and flags indexed from 0 to lNbObjects;
    # parameter = GLI_hGetRLI(…) (gam_level.c), RLI freed by ISI_fn_vFreeISI (send_module_v7.c)
    'PLD_tdstLevelTransitionObjects.d_p_stObjects': lambda ctx: ('struct GEO_tdstGeometricObject *', ctx.field('lNbObjects')),
    'PLD_tdstLevelTransitionObjects.d_p_vParams': lambda ctx: ('struct ISI_tdstISI *', ctx.field('lNbObjects')),
    'PLD_tdstLevelTransitionObjects.d_ucFlags': lambda ctx: ('unsigned char', ctx.field('lNbObjects')),
    # COL : &COL_g_d_lOctreeFaceStamp[xFace + base de l'élément] (col.c, int.c) ; longueur : ulNbOctreeFaceStamps
    # EN: COL: &COL_g_d_lOctreeFaceStamp[xFace + element base] (col.c, int.c); length: ulNbOctreeFaceStamps
    'PLD_tdstLevelMisc.d_lOctreeFaceStamp': lambda ctx: ('int', ctx.field('ulNbOctreeFaceStamps')),
    # --- PLD : zone de transition (PLD_fn_vReadTransitionArea), mêmes tableaux dans un autre ordre ---------
    # EN: --- PLD: transition area (PLD_fn_vReadTransitionArea), same arrays in another order --------------------
    'PLD_tdstTransitionObjects.d_p_stObjects': lambda ctx: ('struct GEO_tdstGeometricObject *', ctx.field('lNbObjects')),
    'PLD_tdstTransitionObjects.d_p_vParams': lambda ctx: ('struct ISI_tdstISI *', ctx.field('lNbObjects')),
    'PLD_tdstTransitionObjects.d_ucFlags': lambda ctx: ('unsigned char', ctx.field('lNbObjects')),
}
