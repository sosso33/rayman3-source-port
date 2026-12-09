"""Schéma du chargeur natif, lot « objets » (vague 17) : hiérarchie, objet moteur et ses blocs, familles, types
d'objets, objets « always », états, transitions, animations, canaux et morphing.
Format : voir l'en-tête de walk.py (OVR). Chaque annotation cite la fonction qui lit le champ."""


def _n(name):
    """Longueur lue dans un champ compteur de la même instance."""
    return lambda ctx: ctx.field(name)


def _s16(name):
    def f(ctx):
        v = ctx.field(name)
        return v - 0x10000 if v >= 0x8000 else v
    return f


def visualset_lods(ctx):
    """tdstPlayanimVisualSet.d_p_stLodDefinitions (xNbLodDefinitions entrées) : GLI_vGetVisualSetLOD
    (src/gli/gli.c) lit l'entrée comme GEO_tdstGeometricObject si xType vaut GEO_C_xVisualSetLOD (0), sinon comme
    un descripteur dont le premier champ est l'objet (tdstPlayanimLodPatch, src/ai_engine/anim_geo.h)."""
    n = max(ctx.h16(ctx.base + 4), 0)
    if ctx.h16(ctx.base + 6) == 0:
        return ('struct GEO_tdstGeometricObject *', n)
    return ('struct tdstPlayanimLodPatch *', n)


def cine_actor_union(ctx):
    """Unions anonymes de CINE_tdstCineActor_ (src/cine/cine.c), selon leur décalage : +0x114 hCineState
    (CINE_CheckEndCineActor), +0x138 p_stReflexBegin (comportement), +0x150 / +0x164 identifiants d'événements
    sonores (entiers dans le fichier, adresses après la retouche d_ulSoundEventOffsets : CINE_SendRequestsBeginSounds)."""
    return {0x114: 'struct tdstState *', 0x138: 'struct tdstComport *',
            0x150: 'int[4]', 0x164: 'int[4]'}.get(ctx.fo)


OVR = {
    # ---- types d'objets (tdstObjectType, GAM_g_stObjectTypes) ----
    # fn_hGetObjectTypeElement (src/ai_engine/objects.c) parcourt hFirstElement ; ancre LST2 (premier, dernier,
    # nombre) : hLastElement est du type des maillons.
    'tdstObjectTypeList.hLastElement': 'struct tdstObjectTypeElement *',
    # maillon LST2 : hFather désigne l'ancre (l'une des trois tdstObjectTypeList de tdstObjectType, relevé dans
    # les niveaux : décalages 0x212c, 0x2138, 0x2144 du répertoire, pas de 12)
    'tdstObjectTypeElement.hFather': 'struct tdstObjectTypeList *',

    # ---- familles (GAM_g_stEngineStructure.hFirstFamily, PLD_fn_vLoadFamiliesAndActors) ----
    # ancre placée après les familles du fixe ; les familles des niveaux la désignent dans le fixe
    'tdstFamilyList.hFather': 'struct tdstAnchorToFamilyList *',
    # fn_bGetVectorFromPhonem (src/ai_engine/game.c) : tableau de ulNumberLipSynchValues tdstLipsSynchValue
    'tdstFamilyList.ax_stLipsSynchValues': ('struct tdstLipsSynchValue', _n('ulNumberLipSynchValues')),
    # fn_vCopyObjectFromObjectTabletoAnother (src/ai_engine/objects.c) : d_stObjectsTable[uwIndex] ;
    # wNumberOfElement éléments (le compte voisin n'est pas reconnu par le nom)
    'tdstObjectsTablesList.d_stObjectsTable': ('struct tdstObjectsTableElement', _n('wNumberOfElement')),
    'tdstObjectsTablesList.d_stInitObjectsTable': ('struct tdstObjectsTableElement', _n('wNumberOfElement')),

    # ---- objets « always » (GAM_g_stAlways, src/ai_engine/always.c) ----
    'tdstAlways.hLastElement': 'struct tdstAlwaysModelList *',
    # fn_vKillAllAlways : d_stAlwaysSuperObject[ulI], d_hAlwaysGenerator[ulI], ulI < ulMaxNumberOfAlways
    'tdstAlways.d_stAlwaysSuperObject': ('struct HIE_tdstSuperObject', _n('ulMaxNumberOfAlways')),
    'tdstAlways.d_hAlwaysGenerator': ('struct HIE_tdstSuperObject *', _n('ulMaxNumberOfAlways')),
    # fn_p_stAllocateAlways : (tdstEngineObject *)d_stAlwaysEngineObjectInit + ulSlot
    'tdstAlways.d_stAlwaysEngineObjectInit': ('struct tdstEngineObject', _n('ulMaxNumberOfAlways')),
    'tdstAlwaysModelList.hPrevBrother': 'struct tdstAlwaysModelList *',
    # l'ancre est tdstAlways.hFirstElement (+4 de tdstAlways, relevé : 0x2114 = tdstAlways du répertoire + 4)
    'tdstAlwaysModelList.hFather': 'struct tdstAnchorToAlwaysModelList *',
    'tdstAlwaysActiveCharacter.hPrevBrother': 'struct tdstAlwaysActiveCharacter *',
    # ancre rangée juste après les maillons dans la zone (relevé dans intro_15)
    'tdstAlwaysActiveCharacter.hFather': 'struct tdstAnchorToAlwaysActiveCharacter *',
    # ---- cinématiques ----
    'CINE_tdstCineActor_.': cine_actor_union,
    # ---- personnages principaux (src/mc/mc.c) ----
    # MC_fn_hGetFirstMainCharNode lit a_pvList604[0], recopiée de l'ancre du répertoire (niveau sans mémoire de
    # transition, ou zone de transition) ; le hFather des nœuds désigne cette ancre (relevé : décalage 4 de la
    # zone de transition, racine nommée tdstAnchorToNodeMainCharacter de walk.py)
    'tdstNodeMainCharacter.hFather': 'struct tdstAnchorToNodeMainCharacter *',

    # ---- états et transitions ----
    # fn_hIfExistProhibitedState (src/ai_engine/objects.c) : maillons tdstStateLink (suivant, état)
    'tdstState.hFirstProhibited': 'struct tdstStateLink *',
    'tdstState.hLastProhibited': 'struct tdstStateLink *',

    # ---- blocs de l'objet moteur ----
    # fn_p_stDynamGetParsingDatas (src/cam/cam.c lit stVector) ; blocs_objet.c copie et efface 28 octets
    # (sizeof DNM_tdstParsingDatas). Clé retirée de ia.py (bloc de l'objet moteur : lot objets).
    'tdstDynam.p_stParsingDatas': 'struct DNM_tdstParsingDatas *',
    # PLA_fn_vUpdateChannels (src/pla/pla_anim.c) : hChannels[uwChild], tableau de ulNumberOfChannels canaux
    # (fn_vInitCSOList(&hChannels, ulNumberOfChannels))
    'tdst3dData.hArrayOfChannels': ('struct tdstAChannel', _n('ulNumberOfChannels')),
    # p_stOldCouples[i], i < wCurrentHieNbCouples (même fonction)
    'tdst3dData.p_stCurrentHieCouples': ('struct tdstA3dHierarchy', _n('wCurrentHieNbCouples')),
    # tdstFrame3d (src/ai_engine/ai_engine.h) vu à +0xa0 : vitesse angulaire (36 octets) et linéaire
    'tdst3dData.p_stAngularSpeedMatrix': 'struct MTH3D_tdstMatrix *',
    'tdst3dData.p_stLinearSpeedVector': 'struct MTH3D_tdstVector *',
    # fn_vGetDeformationInfoForChannel (src/ai_engine/game.c) : [0] nombre, [1] tdstPLA_DeformationElement *
    'tdst3dData.a2_stDeformation': 'struct tdstPLA_Deformation',
    'tdstPLA_Deformation.p_stFirst': ('struct tdstPLA_DeformationElement', _n('ulNumber')),

    # ---- jeu visuel des objets physiques (PO_tdstPhysicalObject.hVisualSet) ----
    # GLI_vGetVisualSetLOD (src/gli/gli.c) : d_xThresholdsTable[lLod], lLod < xNbLodDefinitions
    'tdstPlayanimVisualSet.d_xThresholdsTable': ('float', _s16('xNbLodDefinitions')),
    'tdstPlayanimVisualSet.d_p_stLodDefinitions': visualset_lods,
    # tdstPlayanimLodPatch : ulNbPoints points (relevé dans les zones, voir anim_geo.h)
    'tdstPlayanimLodPatch.d_stPoints': ('struct tdstPlayanimPatchPoint', _n('ulNbPoints')),
    # SHW_fn_vSentToViewPort (src/shw/shw.c) : (GLI_tdstMaterial *)h_3dData->p_stShadowVisualMaterial
    'tdst3dData.p_stShadowVisualMaterial': 'struct GLI_tdstMaterial_ *',
    # fn_vLightInit (src/ai_interp/blocs_objet.c) : fn_pCreateCone / fn_pCreateSphere (GEO_tdstGeometricObject *)
    'tdstMSLight.p_stVisuLight': 'struct GEO_tdstGeometricObject *',
}
