"""Schéma du chargeur natif, lot « ia » (vague 17) : intelligence artificielle, entrées (IPT), SAI, dynamique et
mécanique (DNM), points de passage (WP), caméras. Format : voir l'en-tête de walk.py (OVR).
Chaque annotation cite la fonction qui justifie le type, la longueur ou le discriminant.

Limite du format : les tampons de variables de conception (tdstDsgVar.p_cDsgMemDefaultInit, tdstDsgMem.
p_cDsgMemBuffer / p_cDsgMemBufferInit) ont une disposition décrite par les tdstDsgVarInfo du modèle (décalage,
type) ; le format OVR ne sait pas dire « à tel décalage, tel type ». En attendant, _sous_champs() appelle le
parcours de walk.py (__main__.field) pour chaque variable pointeur, puis l'annotation rend le type du tampon.
Même procédé pour les paramètres « action » des mots-clés d'entrée (IPT). Les esprits d'un niveau dont le modèle
est dans le fixe lisent la description de leurs variables dans fix.lvl (_zone_de : __main__.PTR, AREA_ID, M).
DNM_stDynamics a une taille variable (ulEndFlags) : les champs des blocs absents sont sautés un par un ; le
contrôle de forme de walk.py, lui, porte encore sur toute la disposition.

EN: Schema of the native loader, "ia" batch (wave 17): artificial intelligence, inputs (IPT), SAI, dynamics and
mechanics (DNM), waypoints (WP), cameras. Format: see the header of walk.py (OVR).
Each annotation cites the function that justifies the type, length or discriminant.

Limit of the format: the design variable buffers (tdstDsgVar.p_cDsgMemDefaultInit, tdstDsgMem.
p_cDsgMemBuffer / p_cDsgMemBufferInit) have a layout described by the tdstDsgVarInfo of the model (offset,
type); the OVR format cannot say "at such offset, such type". In the meantime, _sous_champs() calls the
traversal of walk.py (__main__.field) for each pointer variable, then the annotation gives the type of the
buffer. Same process for the "action" parameters of the input keywords (IPT). The minds of a level whose model
is in the fix read the description of their variables in fix.lvl (_zone_de: __main__.PTR, AREA_ID, M).
DNM_stDynamics has a variable size (ulEndFlags): the fields of absent blocks are skipped one by one; the
shape check of walk.py, however, still covers the whole layout."""
import sys

# ---- outils ----------------------------------------------------------------------------------------------
# EN: ---- tools -----------------------------------------------------------------------------------------------


def _sous_champs(ctx, base, champs, etiquette):
    """Type les champs (décalage relatif à base, type C) d'un bloc de disposition dynamique (voir l'en-tête).
    EN: Types the fields (offset relative to base, C type) of a dynamic layout block (see the header)."""
    m = sys.modules.get('__main__')
    if m is None or not hasattr(m, 'field'):
        return
    for o, t in champs:
        if base + o + 4 <= len(ctx.area()):
            m.field(base + o, t, etiquette, None, None)


def _reloge(ctx, o):
    """Mot relogé vers la zone courante (sinon la cible n'est pas lisible ici).
    EN: Relocated word to the current area (otherwise the target is not readable here)."""
    m = sys.modules.get('__main__')
    if m is not None and hasattr(m, 'PTR') and hasattr(m, 'AREA_ID'):
        return m.PTR.get(o) == m.AREA_ID
    return ctx.inptr(o) and ctx.w(o) < len(ctx.area())


# ---- IA : arbres et nœuds --------------------------------------------------------------------------------
# EN: ---- AI: trees and nodes ---------------------------------------------------------------------------------

AI_C_ucNodeTypeEndTree = 8


def nb_nodes(ctx):
    """Nombre de nœuds d'un arbre, nœud de fin compris : les nœuds se suivent jusqu'au premier de type 8
    (fn_p_stEvalEndOfTree rend le nœud lui-même ; boucles « ucType != AI_C_ucNodeTypeEndTree » de
    src/ai_fn1/keywords.c et src/ai_fn2/mots_cles.c).

    EN: Number of nodes of a tree, end node included: nodes follow one another up to the first of type 8
    (fn_p_stEvalEndOfTree returns the node itself; loops "ucType != AI_C_ucNodeTypeEndTree" of
    src/ai_fn1/keywords.c and src/ai_fn2/mots_cles.c)."""
    v = ctx.w(ctx.base)
    a = ctx.area()
    n = 0
    while v + 8 * n + 8 <= len(a) and n < 100000:
        n += 1
        if a[v + 8 * (n - 1) + 7] == AI_C_ucNodeTypeEndTree:
            return n
    return 1


# Paramètre d'un nœud selon ucType (indice dans AI_g_a_fnEvalNode, src/ai/ai.c). Les fn_p_stEval…Ref
# (src/ai_interp/refs.c) recopient pParam dans le résultat avec un type de valeur ; le type de la cible vient
# des consommateurs de ce résultat :
# EN: Parameter of a node according to ucType (index in AI_g_a_fnEvalNode, src/ai/ai.c). The fn_p_stEval…Ref
# (src/ai_interp/refs.c) copy pParam into the result with a value type; the target type comes from the
# consumers of that result:
NODE_PARAM = {
    14: 'struct IPT_tdstEntryElement *',  # Button : (IPT_tdstEntryElement_ *)stParam.uParam.pValue, proc_manette.c | EN: Button: (IPT_tdstEntryElement_ *)stParam.uParam.pValue, proc_manette.c
    15: 'struct MTH3D_tdstVector *',      # ConstantVector : fn_p_stEvalConstantVector, (MTH3D_tdstVector *)pParam | EN: ConstantVector: fn_p_stEvalConstantVector, (MTH3D_tdstVector *)pParam
    20: 'char *',                         # String : szName = (char *)stParam.uParam.pValue, proc_interface.c | EN: String: szName = (char *)stParam.uParam.pValue, proc_interface.c
    21: 'void *',                         # LipsSynchroRef : cible non établie | EN: LipsSynchroRef: target not established
    22: 'struct tdstFamilyList *',        # FamilyRef : h_Family == stParam.uParam.pValue, conditions.c | EN: FamilyRef: h_Family == stParam.uParam.pValue, conditions.c
    23: 'struct tdstEngineObject *',      # PersoRef : ((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame, | EN: PersoRef: ((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame,
                                          # cam.c, faux_persos.c
    24: 'struct tdstState *',             # ActionRef : (tdstState *)stParam.uParam.pValue, proc_perso.c | EN: ActionRef: (tdstState *)stParam.uParam.pValue, proc_perso.c
    25: 'struct HIE_tdstSuperObject *',   # SuperObjectRef : hTarget = stParam.uParam.hSuperObject, proc_affichage.c | EN: SuperObjectRef: hTarget = stParam.uParam.hSuperObject, proc_affichage.c
    26: 'void *',                         # SOLinksRef : cible non établie | EN: SOLinksRef: target not established
    27: 'struct WP_tdstWayPoint *',       # WayPointRef : (WP_tdstWayPoint *)p_stParam->uParam.pValue, functions5.c | EN: WayPointRef: (WP_tdstWayPoint *)p_stParam->uParam.pValue, functions5.c
    28: 'void *',                         # TextRef : (numéro de texte en général, jamais relogé ici) | EN: TextRef: (usually a text number, never relocated here)
    29: 'struct tdstComport *',           # ComportRef : (tdstComport *)stParam.uParam.pValue, proc_comport.c | EN: ComportRef: (tdstComport *)stParam.uParam.pValue, proc_comport.c
    31: 'void *',                         # SoundEventRef : identifiant remplacé par une adresse au chargement | EN: SoundEventRef: identifier replaced by an address at loading
    32: 'struct tdstObjectsTablesList *', # ObjectTableRef : (tdstObjectsTablesList *)stArg.uParam.pValue, texte.c | EN: ObjectTableRef: (tdstObjectsTablesList *)stArg.uParam.pValue, texte.c
    33: 'struct GMT_tdstGameMaterial *',  # GameMaterialRef : GMT_fn_b_ulIsValid(pValue), fn_ucGetDsgVarGameMaterial | EN: GameMaterialRef: GMT_fn_b_ulIsValid(pValue), fn_ucGetDsgVarGameMaterial
    34: 'struct GLI_tdstMaterial_ *',     # VisualMaterialRef : (GLI_tdstMaterial *)stParam.uParam.pValue, | EN: VisualMaterialRef: (GLI_tdstMaterial *)stParam.uParam.pValue,
                                          # proc_affichage.c, faux_persos.c
    35: 'void *',                         # ParticleGenerator : cible non établie | EN: ParticleGenerator: target not established
    37: 'struct AI_tdstAIModel *',        # ModelRef : p_stMind->p_stAIModel == stParam.uParam.pValue, conditions.c | EN: ModelRef: p_stMind->p_stAIModel == stParam.uParam.pValue, conditions.c
    38: 'struct GLI_tdstLight *',         # Light : GLI_xSetLightState(hLight…), fn_p_stSetLight (proc_monde.c) | EN: Light: GLI_xSetLightState(hLight…), fn_p_stSetLight (proc_monde.c)
    40: 'struct WP_tdstGraph *',          # Graph : (WP_tdstGraph *)p_stParam->uParam.pValue, graphes.c | EN: Graph: (WP_tdstGraph *)p_stParam->uParam.pValue, graphes.c
    41: 'struct tdstMacro *',             # Macro : fn_p_stEvalMacro, (tdstMacro *)p_stNode->pParam (interp.c) | EN: Macro: fn_p_stEvalMacro, (tdstMacro *)p_stNode->pParam (interp.c)
}


def node_param(ctx):
    """tdstNodeInterpret, union anonyme lParam/pParam : pointeur selon ucType (+7) ; sinon entier.
    EN: tdstNodeInterpret, anonymous union lParam/pParam: pointer according to ucType (+7); otherwise integer."""
    return NODE_PARAM.get(ctx.b(ctx.base + 7))


# ---- IA : variables de conception ------------------------------------------------------------------------
# EN: ---- AI: design variables --------------------------------------------------------------------------------

# eDsgVarTypeId → type de la variable dans la mémoire des variables (AI_g_a_stDsgVarTypeTable, src/ai_fn2/aides.c,
# et fn_ulSizeOfDsgVar, src/ai_interp/dsgvar.c, pour les tailles). Seuls les types pointeurs sont listés :
# EN: eDsgVarTypeId → type of the variable in variable memory (AI_g_a_stDsgVarTypeTable, src/ai_fn2/aides.c, and
# fn_ulSizeOfDsgVar, src/ai_interp/dsgvar.c, for the sizes). Only the pointer types are listed:
DSG_PTR = {
    10: 'struct tdstComport *',           # fn_ucGetDsgVarComport : *(void **), type Comport | EN: fn_ucGetDsgVarComport: *(void **), type Comport
    11: 'struct tdstState *',             # fn_ucGetDsgVarAction (type Action, cf. ActionRef)
    13: 'struct IPT_tdstEntryElement *',  # fn_ucGetDsgVarInput (type Button/Input)
    14: 'void *',                         # fn_ucGetDsgVarSoundEvent : identifiant (adresse après retouche) | EN: fn_ucGetDsgVarSoundEvent: identifier (address after patching)
    15: 'struct GLI_tdstLight *',         # fn_ucGetDsgVarLight (type Light, cf. fn_p_stSetLight)
    16: 'struct GMT_tdstGameMaterial *',  # fn_ucGetDsgVarGameMaterial : GMT_fn_b_ulIsValid | EN: fn_ucGetDsgVarGameMaterial: GMT_fn_b_ulIsValid
    17: 'struct GLI_tdstMaterial_ *',     # fn_ucGetDsgVarVisualMaterial (type VisualMaterial)
    18: 'struct HIE_tdstSuperObject *',   # fn_ucSetDsgVarPerso : *(HIE_tdstSuperObject **)p_vData | EN: fn_ucSetDsgVarPerso: *(HIE_tdstSuperObject **)p_vData
    19: 'struct WP_tdstWayPoint *',       # fn_ucGetDsgVarWayPoint (type WayPoint)
    20: 'struct WP_tdstGraph *',          # fn_ucGetDsgVarGraph (type Graph)
    22: 'struct HIE_tdstSuperObject *',   # fn_ucGetDsgVarSuperObject (type SuperObject)
    23: 'void *',                         # fn_ucGetDsgVarSOLinks : cible non établie | EN: fn_ucGetDsgVarSOLinks: target not established
}
AI_C_eDsgVarTypeVector = 8
AI_C_eDsgVarTypePersoList = 9          # tdstList en place (fn_vReinitDesignerVariablesWithFlags) | EN: tdstList in place (fn_vReinitDesignerVariablesWithFlags)


class _Zone:
    """Lecture d'une zone dans l'ordre des octets du fichier (walk.py : __main__.BO, détecté ; le fixe et les niveaux
    d'une même installation ont le même) : la zone courante (ctx) ou le fixe (lu ici depuis fix.lvl : les modèles
    des persos du fixe portent la description des variables de conception utilisée par les esprits du niveau).

    EN: Reading of an area in the byte order of the file (walk.py: __main__.BO, detected; the fix and the levels of a
    same installation have the same one): the current area (ctx) or the fix (read here from fix.lvl: the models of
    the fix persos carry the description of the design variables used by the minds of the level)."""
    def __init__(self, a):
        self.a = a
        self.bo = getattr(sys.modules.get('__main__'), 'BO', 'big')

    def w(self, o):
        return int.from_bytes(self.a[o:o + 4], self.bo)

    def b(self, o):
        return self.a[o]


_fixe = []


def _zone_de(ctx, o):
    """Zone où lire la cible du mot relogé o : courante, fixe (depuis un niveau), ou None.
    EN: Area in which to read the target of relocated word o: current, fix (from a level), or None."""
    m = sys.modules.get('__main__')
    if m is None or not hasattr(m, 'PTR') or o not in m.PTR:
        return None
    if m.PTR[o] == m.AREA_ID:
        return _Zone(ctx.area())
    if m.PTR[o] == 0:
        if not _fixe:
            import os
            _fixe.append(open(m.chemin('fix.lvl') if hasattr(m, 'chemin') else os.path.join(m.M, 'fix.lvl'), 'rb').read()[4:])
        return _Zone(_fixe[0])
    return None


def _champs_dsg(ctx, buf, zd, dsgvar):
    """Champs pointeurs d'un tampon de variables de conception (zone courante), d'après le tdstDsgVar du modèle
    (dans la zone zd).

    EN: Pointer fields of a design variable buffer (current area), from the tdstDsgVar of the model
    (in area zd)."""
    a = ctx.area()
    info = zd.w(dsgvar + 4)
    n = zd.b(dsgvar + 12)
    out = []
    # disposition complète du tampon pour le traducteur (walk.DSGBUFS : début → [(décalage, eDsgVarTypeId)]) :
    # tdstDsgVarInfo = (ulOffsetInDsgMem, eDsgVarTypeId, …) (ReinitDesignerVariables, src/ai_interp/dsgvar.c)
    # EN: complete layout of the buffer for the translator (walk.DSGBUFS: start → [(offset, eDsgVarTypeId)]):
    # tdstDsgVarInfo = (ulOffsetInDsgMem, eDsgVarTypeId, …) (ReinitDesignerVariables, src/ai_interp/dsgvar.c)
    m = sys.modules.get('__main__')
    dl = getattr(m, 'DSGBUFS', None)
    if dl is not None:
        dl[buf] = sorted((zd.w(info + 16 * i), zd.w(info + 16 * i + 4)) for i in range(n)
                         if info + 16 * i + 8 <= len(zd.a))
    for i in range(n):
        if info + 16 * i + 8 > len(zd.a):
            break
        off, tid = zd.w(info + 16 * i), zd.w(info + 16 * i + 4)
        if buf + off + 8 > len(a):
            continue
        if tid in DSG_PTR:
            out.append((off, DSG_PTR[tid]))
        elif tid == AI_C_eDsgVarTypePersoList:
            out.append((off, 'struct tdstList'))
        elif 24 <= tid <= 34:
            # tableau (fn_ulSizeOfDsgVar ; fn_p_vDsgVarArrayElement) : eElementType, ucNbElements, éléments de 4
            # octets (3 mots pour un vecteur) à +8
            # EN: array (fn_ulSizeOfDsgVar; fn_p_vDsgVarArrayElement): eElementType, ucNbElements, 4-byte elements
            # (3 words for a vector) at +8
            et, ne = ctx.w(buf + off), a[buf + off + 4]
            if et in DSG_PTR:
                out += [(off + 8 + 4 * k, DSG_PTR[et]) for k in range(ne)]
    return out


def dsg_default(ctx):
    """tdstDsgVar.p_cDsgMemDefaultInit : valeurs par défaut du modèle (ReinitDesignerVariables).
    EN: tdstDsgVar.p_cDsgMemDefaultInit: default values of the model (ReinitDesignerVariables)."""
    if _reloge(ctx, ctx.base):
        _sous_champs(ctx, ctx.w(ctx.base), _champs_dsg(ctx, ctx.w(ctx.base), _Zone(ctx.area()), ctx.base),
                     'tdstDsgVar.p_cDsgMemDefaultInit[var]')
    return 'char *'


def _dsgmem_buf(champ):
    def f(ctx):
        """tdstDsgMem : tampon de ulSize octets disposé selon *p_p_stDsgVar (ReinitDesignerVariables).
        EN: tdstDsgMem: buffer of ulSize bytes laid out according to *p_p_stDsgVar (ReinitDesignerVariables)."""
        o = ctx.base + (4 if champ == 'p_cDsgMemBufferInit' else 8)
        z1 = _zone_de(ctx, ctx.base)          # zone du mot modèle->p_stDsgVar | EN: area of the word model->p_stDsgVar
        if _reloge(ctx, o) and z1 is not None:
            pp = ctx.w(ctx.base)
            # zone du tdstDsgVar : celle du relogement de pp (zone courante), ou le fixe (le fixe ne désigne
            # jamais un niveau)
            # EN: area of the tdstDsgVar: that of the relocation of pp (current area), or the fix (the fix never
            # designates
            # a level)
            z2 = _zone_de(ctx, pp) if z1.a is ctx.area() else z1
            if z2 is not None:
                _sous_champs(ctx, ctx.w(o), _champs_dsg(ctx, ctx.w(o), z2, z1.w(pp)), 'tdstDsgMem.' + champ + '[var]')
        return 'char *'
    return f


# ---- Entrées (IPT) ---------------------------------------------------------------------------------------
# EN: ---- Inputs (IPT) ----------------------------------------------------------------------------------------

# Mots-clés dont le paramètre 1 (élément suivant) est une action : IPT_g_a_fnKeyWordValid[code & 0xff] = 8 à 11
# (IPT_fn_bIsKeyWordValid_Action(Just)(In)Validated, src/ipt/ipt.c : p_stAction->uParam.hEntry ; et
# IPT_fn_bModifyIPTAction écrit uParam.hEntry après le code « action validée »).
# EN: Keywords whose parameter 1 (next element) is an action: IPT_g_a_fnKeyWordValid[code & 0xff] = 8 to 11
# (IPT_fn_bIsKeyWordValid_Action(Just)(In)Validated, src/ipt/ipt.c: p_stAction->uParam.hEntry; and
# IPT_fn_bModifyIPTAction writes uParam.hEntry after the "action validated" code).
IPT_ACTION_KW = (8, 9, 10, 11)


def ipt_keywords(ctx):
    """IPT_tdstEntryElement.d_stKeyWordElementArray : ulNumberOfKeyWordElement mots-clés de 12 octets ; le mot
    qui suit un code d'action porte une action (uParam et uParamDefault : ipt.c:148 recopie l'union entière).

    EN: IPT_tdstEntryElement.d_stKeyWordElementArray: ulNumberOfKeyWordElement keywords of 12 bytes; the word that
    follows an action code carries an action (uParam and uParamDefault: ipt.c:148 copies the whole union)."""
    n = ctx.field('ulNumberOfKeyWordElement')
    if _reloge(ctx, ctx.base + 4) and 0 < n < 4096:
        v = ctx.w(ctx.base + 4)
        champs = []
        for i in range(n - 1):
            code = ctx.u16(v + 12 * i)
            if code & 0xff00 == 0xf000 and (code & 0xff) in IPT_ACTION_KW:
                champs += [(12 * (i + 1), 'struct IPT_tdstEntryElement *'),
                           (12 * (i + 1) + 4, 'struct IPT_tdstEntryElement *')]
        _sous_champs(ctx, v, champs, 'IPT_tdstKeyWordElement.uParam[action]')
    return ('struct IPT_tdstKeyWordElement', n)


# ---- SAI -------------------------------------------------------------------------------------------------

SAI_C_uwTypeMask = 0xfc00


# Tableaux (type Array) : la taille désigne l'appelant de SAI_fn_bInsertArrayInTable, donc le type de la valeur :
#   84 = sizeof(MAT_tdstTransformation) : &h_3dData->stGLIObjectMatrix (src/gam/gam_objinit.c), seul appelant
#        de cette taille ;
#   12 = sizeof(MTH3D_tdstVector) : positions des lumières (src/gli/gli.c) et variables de conception vecteur
#        (AI_fn_vInsertDsgVarValue, src/ai/ai_batch.c, taille fn_ulSizeOfDsgVar = 12) ;
#   autres (1, 2, 4, 8) : variables de conception de AI_fn_vInsertDsgVarValue, de type inconnu ici (un mot de 4
#   octets peut être un pointeur : types 13, 15, 20, 22, 23 copiés en octets bruts).
# EN: Arrays (type Array): the size designates the caller of SAI_fn_bInsertArrayInTable, hence the type of the
# value:
# 84 = sizeof(MAT_tdstTransformation): &h_3dData->stGLIObjectMatrix (src/gam/gam_objinit.c), only caller of
# this size;
# 12 = sizeof(MTH3D_tdstVector): light positions (src/gli/gli.c) and vector design variables
# (AI_fn_vInsertDsgVarValue, src/ai/ai_batch.c, size fn_ulSizeOfDsgVar = 12);
# others (1, 2, 4, 8): design variables of AI_fn_vInsertDsgVarValue, of type unknown here (a 4-byte word can be
# a pointer: types 13, 15, 20, 22, 23 copied as raw bytes).
SAI_ARRAY = {84: 'struct MAT_tdstTransformation *', 12: 'struct MTH3D_tdstVector *'}


_dsg_fixe = []


def _dsgvar_at(ctx, o):
    """Type (eDsgVarTypeId) de la variable de conception qui commence à la cible du mot o, si elle est dans un
    tampon de variables connu : du fixe (walk.py fix, clé dsgbufs) depuis un niveau, ou de la zone courante
    (walk.DSGBUFS, déjà rempli si le tampon a été parcouru avant).

    EN: Type (eDsgVarTypeId) of the design variable that starts at the target of word o, if it is in a known variable
    buffer: of the fix (walk.py fix, key dsgbufs) from a level, or of the current area (walk.DSGBUFS, already
    filled if the buffer was traversed before)."""
    m = sys.modules.get('__main__')
    if m is None or not hasattr(m, 'PTR') or o not in m.PTR:
        return None
    v = ctx.w(o)
    z = _zone_de(ctx, o)
    if m.PTR[o] == m.AREA_ID:
        bufs = getattr(m, 'DSGBUFS', {})
    elif m.PTR[o] == 0 and hasattr(m, '_fresh_json'):
        if not _dsg_fixe:
            _dsg_fixe.append({int(k): v_ for k, v_ in m._fresh_json('fix').get('dsgbufs', {}).items()})
        bufs = _dsg_fixe[0]
    else:
        return None
    for b, vars_ in bufs.items():
        for off, tid in vars_:
            if b + off == v:
                return tid
            # élément d'un tableau (24 à 34 : eElementType, ucNbElements, éléments de 4 octets à +8 ;
            # fn_p_vDsgVarArrayElement)
            # EN: element of an array (24 to 34: eElementType, ucNbElements, 4-byte elements at +8;
            # fn_p_vDsgVarArrayElement)
            if 24 <= tid <= 34 and z is not None and b + off + 8 <= v and (v - b - off - 8) % 4 == 0 \
                    and v < b + off + 8 + 4 * z.b(b + off + 4):
                return z.w(b + off)
    return None


def _sai_array(ctx):
    """Type des éléments et nombre pour une valeur Array de ulSize octets (SAI_fn_bInsertArrayInTable) : les
    tailles 84 et 12 (SAI_ARRAY) ; sinon, une variable de conception du tampon visé par p_vData
    (AI_fn_vInsertDsgVarValue copie fn_ulSizeOfDsgVar octets) : pointeur si son type est un pointeur
    (DSG_PTR), sinon scalaire de ulSize octets.

    EN: Element type and number for an Array value of ulSize bytes (SAI_fn_bInsertArrayInTable): sizes 84 and 12
    (SAI_ARRAY); otherwise, a design variable of the buffer targeted by p_vData (AI_fn_vInsertDsgVarValue copies
    fn_ulSizeOfDsgVar bytes): pointer if its type is a pointer (DSG_PTR), otherwise scalar of ulSize bytes."""
    n = ctx.w(ctx.base + 12)
    if n in SAI_ARRAY:
        return SAI_ARRAY[n][:-2], 1
    tid = _dsgvar_at(ctx, ctx.base + 4)
    if tid is None:
        return None
    if tid in DSG_PTR:
        return (DSG_PTR[tid], 1) if n == 4 else None
    if tid == AI_C_eDsgVarTypeVector and n == 12:
        return 'struct MTH3D_tdstVector', 1
    return {1: ('unsigned char', 1), 2: ('unsigned short', 1), 4: ('unsigned int', 1)}.get(n)


def sai_data(ctx):
    """SAI_tdstListEntry.p_vData : adresse de la valeur enregistrée (souvent un champ intérieur d'une instance),
    de largeur fixée par le type (SAI_fn_bRestoreAnElementFromList, src/sai/sai.c).

    EN: SAI_tdstListEntry.p_vData: address of the saved value (often an inner field of an instance), of width set by
    the type (SAI_fn_bRestoreAnElementFromList, src/sai/sai.c)."""
    t = ctx.u16(ctx.base + 16) & SAI_C_uwTypeMask
    if t == 0x5000:                     # Array : ulSize octets bruts (uValue.stArray.ulSize, +0x0c) | EN: Array: ulSize raw bytes (uValue.stArray.ulSize, +0x0c)
        return _sai_array(ctx) or 'void *'
    return {0x1000: 'unsigned char *',    # Char : *(ubiU8 *) | EN: Char: *(ubiU8 *)
            0x8000: 'unsigned char *',    # Bool : octet masqué | EN: Bool: masked byte
            0x2000: 'unsigned short *',   # Short : *(ubiU16 *) | EN: Short: *(ubiU16 *)
            0x3000: 'float *',            # Real : un mot (SAI_fn_bInsertMTHRealInTable) | EN: Real: one word (SAI_fn_bInsertMTHRealInTable)
            0x4000: ('unsigned int', 2),  # Long : deux mots | EN: Long: two words
            0x7000: ('void *', 1),        # Pointer : *(void **)p_vData | EN: Pointer: *(void **)p_vData
            }.get(t, 'void *')


def sai_value(ctx):
    """SAI_tdstListEntry.uValue (union) : stArray.p_vCopy (copie allouée de ulSize octets, type Array : même type
    que la valeur, voir SAI_ARRAY) ou stPointer.p_vValue (type Pointer : adresse brute si uwBlockId = 0xffff,
    décalage dans le bloc sinon) ; pas de pointeur pour les autres types.

    EN: SAI_tdstListEntry.uValue (union): stArray.p_vCopy (allocated copy of ulSize bytes, type Array: same type as
    the value, see SAI_ARRAY) or stPointer.p_vValue (type Pointer: raw address if uwBlockId = 0xffff, offset in
    the block otherwise); no pointer for the other types."""
    t = ctx.u16(ctx.base + 16) & SAI_C_uwTypeMask
    if t == 0x5000:
        return _sai_array(ctx) or 'void *'
    if t == 0x7000:
        return 'void *'
    return None

# ---- Dynamique et mécanique (DNM) ------------------------------------------------------------------------
# EN: ---- Dynamics and mechanics (DNM) ------------------------------------------------------------------------

DNM_C_lIdCardBase = 1


def idcard(ctx, o):
    """Carte d'identité de mécanique désignée par le mot o : DNM_tdstMecBaseIdCard si son premier mot vaut
    DNM_C_lIdCardBase (DNM_fn_vChangeIdCard, DNM_fn_eIdentityCardGetType : src/dnm/dnm.c) ; sinon type non
    établi (aucune autre carte n'est décrite dans src/).

    EN: Mechanics identity card designated by word o: DNM_tdstMecBaseIdCard if its first word equals
    DNM_C_lIdCardBase (DNM_fn_vChangeIdCard, DNM_fn_eIdentityCardGetType: src/dnm/dnm.c); otherwise type not
    established (no other card is described in src/)."""
    z = _zone_de(ctx, o)
    if z is not None and z.w(ctx.w(o)) == DNM_C_lIdCardBase:
        return 'struct DNM_tdstMecBaseIdCard *'
    return 'void *'


# DNM_stDynamics n'a que les blocs annoncés par ulEndFlags (DNM_fn_ulDynamicsSize, src/dnm/dnm.c) : 0x14c octets
# (base), 0x1d4 (+ bloc avancé, bit 2), 0x328 (+ bloc complexe, bit 4). Les champs des blocs absents
# appartiennent à l'instance suivante de la zone : on ne les parcourt pas.
# EN: DNM_stDynamics only has the blocks announced by ulEndFlags (DNM_fn_ulDynamicsSize, src/dnm/dnm.c): 0x14c
# bytes (base), 0x1d4 (+ advanced block, bit 2), 0x328 (+ complex block, bit 4). The fields of absent blocks
# belong to the next instance of the area: they are not traversed.
DNM_C_ulEndFlagAdvancedBlock = 0x2
DNM_C_ulEndFlagComplexBlock = 0x4


def _dnm_bloc(fin_bloc):
    def f(ctx):
        fl = ctx.field('ulEndFlags')
        taille = 0x328 if fl & DNM_C_ulEndFlagComplexBlock else 0x1d4 if fl & DNM_C_ulEndFlagAdvancedBlock else 0x14c
        if fin_bloc > taille:
            return None
        return _DNM_TYPES[f.champ]
    return f


def _dnm_champs():
    """Champs de DNM_stDynamics au-delà du bloc de base, avec leur type déclaré (dispositions de layouts.py).
    EN: Fields of DNM_stDynamics beyond the base block, with their declared type (layouts of layouts.py)."""
    import json, os
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'build', 'loader_layouts.json')
    try:
        _, champs = json.load(open(p))['struct DNM_stDynamics']
    except (OSError, KeyError):
        return {}
    out = {}
    for fo, ft, fn in champs:
        if fo >= 0x14c and ft != 'bitfield':
            _DNM_TYPES[fn] = ft
            g = _dnm_bloc(0x1d4 if fo < 0x1d4 else 0x328)
            g.champ = fn
            out['DNM_stDynamics.' + fn] = g
    return out


_DNM_TYPES = {}


OVR = {
    # ---- IA ----
    # tdstTreeInterpret : pointeur vers le premier nœud d'une suite terminée par un nœud de type 8
    # EN: ---- AI ----
    # tdstTreeInterpret: pointer to the first node of a sequence ended by a node of type 8
    'tdstTreeInterpret.p_stNodeInterpret': ('struct tdstNodeInterpret', nb_nodes),
    # union anonyme du nœud (nom de champ vide dans les dispositions) : discriminant ucType
    # EN: anonymous union of the node (empty field name in the layouts): discriminant ucType
    'tdstNodeInterpret.': node_param,
    # fn_p_stSimulateAllocIntelligence (src/ai_interp/table_actions.c) : p_stIntell->p_stScriptAI = &modèle->
    # p_stScriptAIIntell (ou …Reflex), donc un tdstScriptAI ** qui désigne UN mot (pas un tableau). Corrige
    # l'annotation de base.py ('struct tdstScriptAI *', fausse : elle typait le modèle en tdstScriptAI).
    # EN: fn_p_stSimulateAllocIntelligence (src/ai_interp/table_actions.c): p_stIntell->p_stScriptAI = &model->
    # p_stScriptAIIntell (or …Reflex), hence a tdstScriptAI ** designating ONE word (not an array). Fixes the
    # annotation of base.py ('struct tdstScriptAI *', wrong: it typed the model as tdstScriptAI).
    'tdstIntelligence.p_stScriptAI': ('struct tdstScriptAI *', 1),
    # tdstComport : d_stRules = ucNbRules arbres consécutifs (comportement 0xfb4c8 du fixe : 3 règles, 3 arbres)
    # EN: tdstComport: d_stRules = ucNbRules consecutive trees (behavior 0xfb4c8 of the fix: 3 rules, 3 trees)
    'tdstComport.d_stRules': ('struct tdstTreeInterpret', lambda c: c.field('ucNbRules')),
    # tdstScriptAI : d_stComport = ulNbComport comportements (fn_p_stSimulateAllocIntelligence teste ulNbComport)
    # EN: tdstScriptAI: d_stComport = ulNbComport behaviors (fn_p_stSimulateAllocIntelligence tests ulNbComport)
    'tdstScriptAI.d_stComport': ('struct tdstComport', lambda c: c.field('ulNbComport')),
    # tdstListOfMacro : p_stMacro = ucNbMacro macros (template tdstListOfMacro)
    # EN: tdstListOfMacro: p_stMacro = ucNbMacro macros (template tdstListOfMacro)
    'tdstListOfMacro.p_stMacro': ('struct tdstMacro', lambda c: c.field('ucNbMacro')),
    # tdstDsgVar : p_stDsgVarInfo = ucNbDsgVar descriptions (ReinitDesignerVariables, src/ai_interp/dsgvar.c)
    # EN: tdstDsgVar: p_stDsgVarInfo = ucNbDsgVar descriptions (ReinitDesignerVariables, src/ai_interp/dsgvar.c)
    'tdstDsgVar.p_stDsgVarInfo': ('struct tdstDsgVarInfo', lambda c: c.field('ucNbDsgVar')),
    # tdstDsgMem.p_p_stDsgVar = &modèle->p_stDsgVar (fn_vSimulateMindAllocationFromAnotherMind) : UN mot
    # EN: tdstDsgMem.p_p_stDsgVar = &model->p_stDsgVar (fn_vSimulateMindAllocationFromAnotherMind): ONE word
    'tdstDsgMem.p_p_stDsgVar': ('struct tdstDsgVar *', 1),
    # valeurs par défaut du modèle (ReinitDesignerVariables les recopie) ; remplace 'char *' de base.py
    # EN: default values of the model (ReinitDesignerVariables copies them); replaces 'char *' of base.py
    'tdstDsgVar.p_cDsgMemDefaultInit': dsg_default,
    'tdstDsgMem.p_cDsgMemBuffer': _dsgmem_buf('p_cDsgMemBuffer'),
    'tdstDsgMem.p_cDsgMemBufferInit': _dsgmem_buf('p_cDsgMemBufferInit'),
    # liste de persos en variable de conception : ucMaxElements super-objets (fn_vReinitDesignerVariablesWithFlags
    # reprend d_hElements et ucMaxElements de la valeur initiale)
    # EN: list of persos as a design variable: ucMaxElements superobjects (fn_vReinitDesignerVariablesWithFlags takes
    # d_hElements and ucMaxElements from the initial value)
    'tdstList.d_hElements': ('struct HIE_tdstSuperObject *', lambda c: c.field('ucMaxElements')),
    # tdstActionTable : ucNbEntries entrées de 104 octets (fn_p_stSimulateAllocActionTable)
    # EN: tdstActionTable: ucNbEntries entries of 104 bytes (fn_p_stSimulateAllocActionTable)
    'tdstActionTable.d_stActionTableEntry': ('struct tdstActionTableEntry', lambda c: c.field('ucNbEntries')),
    # (tdstDynam.p_stParsingDatas : annoté dans objets.py)
    # ---- mécanique ----
    # carte d'identité courante de la dynamique (DNM_fn_vChangeIdCard) et carte liée à un état (corrige
    # 'struct DNM_tdstMecBaseIdCard *' de base.py : dans le fixe, l'état 0x46e34 désigne un mot qui ne commence
    # pas par DNM_C_lIdCardBase)
    # EN: (tdstDynam.p_stParsingDatas: annotated in objets.py)
    # ---- mechanics ----
    # current identity card of the dynamics (DNM_fn_vChangeIdCard) and card linked to a state (fixes
    # 'struct DNM_tdstMecBaseIdCard *' of base.py: in the fix, state 0x46e34 designates a word that does not start
    # with DNM_C_lIdCardBase)
    'DNM_stDynamics.m_pCurrentIdCard': lambda c: idcard(c, c.base + 4) if _reloge(c, c.base + 4) else None,
    'tdstState.h_LinkedMechanicsIdCard': lambda c: idcard(c, c.base + 36) if c.inptr(c.base + 36) else None,
    # ---- entrées ----
    # IPT_g_stInput : ulNumberOfEntryElement actions (boucles de ipt_keys.c et ipt_read.c)
    # EN: ---- inputs ----
    # IPT_g_stInput: ulNumberOfEntryElement actions (loops of ipt_keys.c and ipt_read.c)
    'IPT_tdstInput.d_stEntryElementArray': ('struct IPT_tdstEntryElement', lambda c: c.field('ulNumberOfEntryElement')),
    # swNbSequenceEvents événements (ipt_read.c, boucles sur swNbSequenceEvents)
    # EN: swNbSequenceEvents events (ipt_read.c, loops over swNbSequenceEvents)
    'IPT_tdstInput.d_stSequence': ('struct IPT_tdstSequenceEvent',
                                   lambda c: max(0, c.h16(c.base + 0x16cc))),
    'IPT_tdstEntryElement.d_stKeyWordElementArray': ipt_keywords,
    # ---- SAI ----
    'SAI_tdstListEntry.p_vData': sai_data,
    'SAI_tdstListEntry.uValue': sai_value,
}
OVR.update(_dnm_champs())
