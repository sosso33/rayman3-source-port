"""Schéma du chargeur natif : annotations de l'étude (2026-12-09). Format : voir l'en-tête de walk.py (OVR)."""

def linked_object(ctx):
    """HIE_tdstSuperObject.hLinkedObject : type de l'objet lié selon le type du super-objet (premier mot)."""
    return {2: 'struct tdstEngineObject *', 8: 'struct PO_tdstPhysicalObject *', 0x10: 'struct PO_tdstPhysicalObject *',
            0x20: 'struct IPO_tdstInstanciatedPhysicalObject *', 0x40: 'struct IPO_tdstInstanciatedPhysicalObject *',
            4: 'struct SECT_tdstSector *', 0x400: 'struct GEO_tdstGeometricObject *'}.get(ctx.w(ctx.base))

def objects_table_target(ctx):
    """tdstObjectsTableElement.h_Target selon wTypeOfTarget (u16 à +0x0c) : 0 ou 4 objet physique (gam_level.c, geo.c,
    pla_anim.c) ; 5 description d'événement (établi par les données : mêmes cibles que tdstEvent.p_stDescription) ;
    0xffff aucune cible."""
    t = ctx.u16(ctx.base + 0x0c)
    return {0: 'struct PO_tdstPhysicalObject *', 4: 'struct PO_tdstPhysicalObject *',
            5: 'struct tdstEventDescription *'}.get(t)

# Valeurs non relogées admises : GMT_C_InvalidCollideMaterial
SENTINELLES = {'GMT_tdstGameMaterial.hCollideMaterial': {0xffffffff}}

OVR = {
    'HIE_tdstSuperObject.hLinkedObject': linked_object,
    'HIE_tdstSuperObject.hLocalMatrix': 'struct MAT_tdstTransformation *',
    'HIE_tdstSuperObject.hGlobalMatrix': 'struct MAT_tdstTransformation *',
    'HIE_tdstSuperObject.hVisualBoundingVolume': 'struct COL_tdstBoundingSphere *',
    'HIE_tdstSuperObject.hCollideBoundingVolume': 'struct COL_tdstBoundingSphere *',
    'tdstObjectsTableElement.h_Target': objects_table_target,
    'tdstState.hFirstTransition': 'struct tdstTransition *', 'tdstState.hLastTransition': 'struct tdstTransition *',
    'tdstState.szLevelList': 'char *', 'tdstState.szAnimationSectionName': 'char *',
    'tdstAnim3d.p_stEvents': ('struct tdstEvent', lambda ctx: ctx.b(ctx.base + 0x0e)),   # ucNbEvents (pla_doanim_v11.c, pla_events.c)
    'AI_tdstAIModel.p_stScriptAIIntell': 'struct tdstScriptAI *', 'AI_tdstAIModel.p_stScriptAIReflex': 'struct tdstScriptAI *',
    'tdstObjectTypeElement.hPrevBrother': 'struct tdstObjectTypeElement *',
    'tdstFamilyList.hPrevBrother': 'struct tdstFamilyList *', 'tdstFamilyList.hBoundingVolume': 'struct COL_tdstBoundingSphere *',
    'PO_tdstPhysicalObject.hVisualSet': 'struct tdstPlayanimVisualSet *',
    'PO_tdstPhysicalObject.hVisualBoundingVolume': 'struct COL_tdstBoundingSphere *',
    'IPO_tdstInstanciatedPhysicalObject.hPhysicalObject': 'struct PO_tdstPhysicalObject *',
}
