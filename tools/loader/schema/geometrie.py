"""Schéma du chargeur natif, lot « géométrie » (vague 17) : objets physiques, jeux visuels, géométrie, éclairage
précalculé (ISI), matériaux et textures, lumières, secteurs, collisions. Format : voir l'en-tête de walk.py (OVR).

Chaque annotation est justifiée par la fonction qui lit le champ (commentaire en fin de ligne)."""

# ---- outils --------------------------------------------------------------------------------------------------

def _n(champ, facteur=1, octets=2):
    """Longueur = champ voisin (entier signé de 2 ou 4 octets) × facteur ; 0 si négatif."""
    def f(ctx):
        v = ctx.field(champ)
        if v >= 1 << (8 * octets - 1):
            v -= 1 << (8 * octets)
        return max(0, v * facteur)
    return f


def _seq(t, champ, facteur=1, octets=2):
    """('t', champ × facteur) : tableau dont la longueur est un champ voisin."""
    return lambda ctx: (t, _n(champ, facteur, octets)(ctx))


def _ptrs_jusqua_cible(ctx, o, nmax):
    """Tableau de pointeurs rangé juste avant ses cibles : longueur = mots relogés ou nuls consécutifs, arrêt au
    premier mot qui n'en est pas un, au début de la première cible ou à nmax."""
    a = ctx.w(o)
    k = 0
    cibles = set()
    while k < nmax:
        m = a + 4 * k
        if m in cibles:
            break
        if ctx.inptr(m):
            cibles.add(ctx.w(m))
        elif ctx.w(m) != 0:
            break
        k += 1
    return k


# ---- jeux visuels (niveaux de détail) ------------------------------------------------------------------------

# ---- géométrie -----------------------------------------------------------------------------------------------

def _vertex_transparency(ctx):
    """GEO_tdstGeometricObject.d_dfVertexTransparency : si bVT_Used_As_Sinus_Percent est nul, tableau de listes de
    transparences (MTH_tdxReal **, indexé par ulVTSource du matériau : GLI_fn_d_xStageVT, gli_v12.c), chaque
    liste ayant un réel par point (GLI_fn_vSetArrayAlpha, d_xVT[xPoint]). Nombre de listes non stocké : mots
    relogés ou nuls consécutifs, au plus 8 : le code n'en lit que 4 (ulVTSource < GLI_C_lNbMaxTextureStages),
    mais les 928 tableaux des données Mac en ont 8, suivis de leur première liste (les 4 derniers, parfois
    relogés, désignent des listes que le jeu ne lit pas ; avec 4, 55 mots relogés restaient orphelins). Même
    disposition si bVT_Used_As_Sinus_Percent est non nul : GLI_vApplySinusToObject (gli_v7.c) lit aussi
    (MTH_tdxReal **) d_dfVertexTransparency (relevé : mount_4x, menumap, intro_10…)."""
    n = _ptrs_jusqua_cible(ctx, ctx.base + 8, 8)
    return ('float *', n) if n else None


def _col_elements(ctx):
    """COL_tdstCollideObject.d_stListOfElements : type de chaque élément dans d_xListOfElementsTypes (1 triangles,
    7 sphères, 8 boîtes alignées : COL_xGetElementType, col.c). Types mêlés : tableau de pointeurs hétérogène (un
    type par élément ; type inconnu, ex. 0, laissé non typé)."""
    n = ctx.h16(ctx.base + 2)
    if n <= 0 or not ctx.inptr(ctx.base + 0x0c):
        return None
    tl = ctx.w(ctx.base + 0x0c)
    ts = {ctx.h16(tl + 2 * i) for i in range(n)}
    t = {1: 'struct COL_tdstElementIndexedTriangles *', 7: 'struct COL_tdstElementSpheres *',
         8: 'struct COL_tdstElementAlignedBoxes *'}
    if len(ts) != 1 or next(iter(ts)) not in t:
        return [t.get(ctx.h16(tl + 2 * i)) for i in range(n)]
    return (t[next(iter(ts))], n)


def _nombre_octree(ctx, a):
    """Nombre de faces en tête d'une liste de feuille d'octree : 16 bits dans l'ordre des données, sauf dans la HD
    Xbox 360, qui l'écrit petit-boutiste dans un fichier gros-boutiste (tools/loader/hd_to_mac.py le retourne)."""
    return ctx.b(a) | ctx.b(a + 1) << 8 if _variante() == 'hd' else ctx.u16(a)


def _octree_list_len(ctx, a):
    """Octets d'une liste de faces de feuille d'octree à l'adresse a : nombre (16 bits, ordre du fichier) puis
    2 index compactés par face (COL_fn_p_ucReadPackedIndex, col.c : un octet < 128, sinon deux)."""
    n = _nombre_octree(ctx, a); k = 2
    for _ in range(2 * n):
        k += 1 if ctx.b(a + k) < 128 else 2
    return k


def _octree_faces(ctx):
    """COL_tdstOctreeNode.d_xFaceIndexList : tableau d'octets entier (sinon les octets non typés sont retournés par
    mots de 4 sur Mac et les index compactés sont mélangés ; col.c:947, int.c:1052)."""
    if not ctx.inptr(ctx.base + 0x1c):
        return None
    return ('unsigned char', _octree_list_len(ctx, ctx.w(ctx.base + 0x1c)))


def _variante():
    import sys
    v = getattr(sys.modules.get('__main__'), 'VARIANTE', None)
    return v.get('nom') if isinstance(v, dict) else None


def _octree_bases(ctx):
    """COL_tdstOctree.d_xElementBasesTable : une entrée de 16 bits par élément indexé dans les feuilles
    (COL_fn_p_lFaceStamp, col.c:921 ; int.c:862) ; nombre = plus grand index d'élément des feuilles + 1."""
    if not ctx.inptr(ctx.base + 8) or not ctx.inptr(ctx.base):
        return None
    m = -1; pile = [ctx.w(ctx.base)]; vus = set()
    while pile:
        nd = pile.pop()
        if nd in vus or len(vus) > 100000: continue
        vus.add(nd)
        if ctx.inptr(nd + 0x18):
            cl = ctx.w(nd + 0x18)
            pile.extend(ctx.w(cl + 4 * i) for i in range(8) if ctx.inptr(cl + 4 * i))
        if ctx.inptr(nd + 0x1c):
            a = ctx.w(nd + 0x1c); k = 2
            n = _nombre_octree(ctx, a)
            for f in range(2 * n):
                v = ctx.b(a + k)
                if v < 128: k += 1
                else: v = ((v << 8) | ctx.b(a + k + 1)) & 0x7fff; k += 2
                if f % 2 == 0 and v > m: m = v
    return ('unsigned short', m + 1) if m >= 0 else None


def _col_nb_edges(ctx):
    """Arêtes d'un élément « triangles » de collision : index lus dans d_xListOfFacesEdges (3 par face,
    COL_fn_vCollideStaticSphereWithFaceEdge, col.c:788) ; nombre = plus grand index + 1."""
    nf = ctx.h16(ctx.base + 0x0c)
    if nf <= 0 or not ctx.inptr(ctx.base + 0x14):
        return 0
    a = ctx.w(ctx.base + 0x14)
    n = max(ctx.h16(a + 2 * i) for i in range(3 * nf)) + 1
    # Borne : les coefficients (+0x1c) suivent les arêtes (+0x18) dans le fichier (relevé Mac : (coef - arêtes) / 12
    # = plus grand index + 1 partout). Données PC de tower_30 (élément à 0x1070a8, 7 340 faces) : la liste des index
    # d'arêtes n'a que 12 574 entrées au lieu de 3 × 7 340 et déborde sur les arêtes (4 191) ; le jeu PC y lit des
    # réels pris pour des index (bogue des données PC, refait dans les données Mac). Sans borne : 32 761 « arêtes »
    # qui recouvrent les structures suivantes.
    if ctx.inptr(ctx.base + 0x18) and ctx.inptr(ctx.base + 0x1c):
        e, c = ctx.w(ctx.base + 0x18), ctx.w(ctx.base + 0x1c)
        if e < c:
            n = min(n, (c - e) // 12)
    return n


# ---- secteurs ------------------------------------------------------------------------------------------------

_ANCRES_SECTEUR = {0x30: 'struct SECT_tdstAnchorOfSectorInteractions', 0x3c: 'struct SECT_tdstAnchorOfSectorInteractions',
                   0x48: 'struct SECT_tdstAnchorOfSoundInteractions', 0x54: 'struct SECT_tdstAnchorOfSoundEvents'}


def _union_secteur(ctx):
    """SECT_tdstSector : unions anonymes (même clé « SECT_tdstSector. »), selon leur décalage : de +0x30 à +0x54 les
    ancres stCollisionInteractions, stActivityInteractions, stSoundInteractions et stSoundEvents (sect.h ; lues par
    hie_dyn_v7.c, col_ray_v7.c, cam.c, gam_dynhie.c) ; +0xa0 lMusicEvent / hMusicEvent, identifiant d'événement
    sonore (adresse après la retouche d_ulSoundEventOffsets ; fn_vInitTransitionHierarchy) : aucune annotation."""
    return _ANCRES_SECTEUR.get(ctx.fo)


OVR = {
    # --- objet physique, objet physique instancié, éclairage précalculé ---
    'PO_tdstPhysicalObject.hCollideBoundingVolume': 'struct COL_tdstBoundingSphere *',  # mor.c:579 ->xRadius (+0x0c, MOR_tdstBoundingVolume_)
    'PO_tdstPhysicalObject.hCollideSet': 'struct tdstPhysicalCollSet *',          # PCS_fn_hGetGeoObjOfPhysicalCollSet(PO_fn_hGetCollideSet)
    'tdstPhysicalCollSet.hZdmGeoObj': 'struct COL_tdstCollideObject *',            # col_characters_v8.c : COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2
    'tdstPhysicalCollSet.hZddGeoObj': 'struct COL_tdstCollideObject *',            # idem (ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos)
    'tdstPhysicalCollSet.hZdeGeoObj': 'struct COL_tdstCollideObject *',            # idem
    'tdstPhysicalCollSet.hZdrGeoObj': 'struct COL_tdstCollideObject *',            # col.c:1274 (PCS_fn_hGetZdrGeoObjOfPhysicalCollSet → COL_tdstCollideObject *)
    'IPO_tdstInstanciatedPhysicalObject.hRadiosity': 'struct ISI_tdstISI *',      # IPO_fn_vInternalComputeRLI_Normal : ISI_fn_dGetVertexRLI(hRadiosity)
    # une ISI par table RLI (IPO_g_ucNbRLITables, PLD_tdstLevelMisc.ucNbRLITables) ; NULL possible (IPO_fn_vSetRadiosityFromIndex)
    'IPO_tdstInstanciatedPhysicalObject.d_hRadiosityTables':
        lambda ctx: ('struct ISI_tdstISI *', _ptrs_jusqua_cible(ctx, ctx.base + 8, 10)) if ctx.inptr(ctx.base + 8) else None,
    'ISI_tdstISI.d_stLOD': _seq('struct ISI_tdstLOD', 'xNbLOD'),                    # ISI_fn_p_stGetLOD : d_stLOD[xLOD], xLOD < xNbLOD
    'ISI_tdstLOD.d_stVertexRLI': _seq('struct ISI_tdstColor', 'xNbVertex'),         # IPO_fn_vSetRadiosityFromIndex : copie xNb * 8 octets
    'ISI_tdstLOD.d_VertexRLILightMapU': _seq('float', 'xNbVertex'),                 # IPO_fn_vSetRadiosityFromIndex : copie xNb * 4 octets
    # --- jeu visuel ---
    # d_xThresholdsTable et d_p_stLodDefinitions : annotés dans objets.py
    'tdstPlayanimVisualSet.d_hRLI': _seq('struct ISI_tdstISI *', 'lNumberOfRLI', 1, 4),     # gli.c:806 d_hRLI[ucIndex] si ucIndex < lNumberOfRLI ; ISI_hComputeBlendRLI
    # --- objet géométrique ---
    'GEO_tdstGeometricObject.d_stListOfPoints': _seq('struct MTH3D_tdstVector', 'xNbPoints'),          # gli_v12.c d_stListOfPoints[d_xStripPoints[i]]
    'GEO_tdstGeometricObject.d_stListOfPointsNormals': _seq('struct MTH3D_tdstVector', 'xNbPoints'),   # idem, normales
    'GEO_tdstGeometricObject.d_dfVertexTransparency': _vertex_transparency,
    'GEO_tdstGeometricObject.p_vOutlineEdges': _seq('struct GLI_tdstEdge_', 'xNbOutlineEdges'),  # gli_v7.c:1151 (xNbOutlineEdges arêtes de 4 octets)
    'GEO_tdstGeometricObject.d_xListOfElementsTypes': _seq('short', 'xNbElements'),   # GLI_fn_vCountObjectVertices : types[lElem], lElem < xNbElements
    'GEO_tdstGeometricObject.d_stListOfParallelBoxes': _seq('struct GEO_tdstParallelBox', 'xNbParallelBoxes'),
    # --- triangles indexés (affichage) : GEO_p_stAllocElementIndexedTriangles (geo.c) et gli_v12.c ---
    'GEO_tdstElementIndexedTriangles.d_stListOfFacesTripled': _seq('struct GEO_tdstTripledIndex', 'xNbFaces'),
    'GEO_tdstElementIndexedTriangles.d_stListOfFacesTripledIndexOfUV':
        lambda ctx: ('struct GEO_tdstTripledIndex', max(0, ctx.h16(ctx.base + 4)) * max(0, ctx.h16(ctx.base + 8))),  # xNbUVSets × xNbFaces
    'GEO_tdstElementIndexedTriangles.d_stListOfFacesNormals': _seq('struct MTH3D_tdstVector', 'xNbFaces'),
    'GEO_tdstElementIndexedTriangles.d_stListOfUV': _seq('struct ACP_tdst2DUVValues', 'xNbElementUV'),
    'GEO_tdstElementIndexedTriangles.d_xIndexUsedByElement': _seq('short', 'xNbIndexUsedByElement'),
    # aPad1c[0..3] = d_xListOfFacesEdges (vue GLI_tdstIndexedTrianglesView, src/gli/gli.h) : trois n° d'arête par
    # face (GLI_vComputeEdges) ; relevé : le tableau finit là où commence d_xIndexUsedByElement. aPad1c[4..7] :
    # toujours nul dans les zones Mac (copié par MOR, src/mor/mor.c). À reporter dans geo.h (code de mor.c).
    'GEO_tdstElementIndexedTriangles.aPad1c': lambda ctx: ('short', 3 * max(0, ctx.field('xNbFaces')
                                                                           - (0x10000 if ctx.field('xNbFaces') >= 0x8000 else 0))),
    'GEO_tdstElementIndexedTriangles.d_xStripPoints': _seq('short', 'xValue32'),       # gli_v12.c:673 d_xStripPoints[xVertex], xVertex < xValue32
    'GEO_tdstElementIndexedTriangles.d_xStripUVs':                                       # gli_v12.c:690 d_xStripUVs[xVertex * xNbUVSets + xSet]
        lambda ctx: ('short', max(0, ctx.h16(ctx.base + 0x32)) * max(0, ctx.h16(ctx.base + 8))),
    'GEO_tdstElementIndexedTriangles.d_xStripIndices': _seq('short', 'xNbStripIndices'),       # gli_v12.c:747
    'GEO_tdstElementIndexedTriangles.d_xStripListFaces': _seq('short', 'xNbStripListFaces', 3),  # gli_v12.c:749 (3 index par face)
    # --- autres éléments (GEO_xGetParallelBoxIndexOfElement et créateurs de geo.c) ---
    'GEO_tdstElementFaceMaps.d_stListOfFaces': _seq('struct GEO_tdstFaceMapFace', 'xNbFaces'),
    'GEO_tdstElementFaceMaps.d_stListOfFacesNormals': _seq('struct MTH3D_tdstVector', 'xNbFaces'),
    'GEO_tdstElementSprites.d_stListOfSprites': _seq('struct GEO_tdstIndexedSprite', 'xNbSprites'),   # geo.h : 44 octets chacun
    'GEO_tdstElementPoints.d_xListOfPoints': _seq('short', 'xNbPoints'),
    'GEO_tdstElementLines.d_stListOfLines': _seq('struct GEO_tdstDoubledIndex', 'xNbLines'),
    'GEO_tdstElementSpheres.d_stListOfSpheres': _seq('struct GEO_tdstIndexedSphere', 'xNbSpheres'),
    'GEO_tdstElementAlignedBoxes.d_stListOfAlignedBoxes': _seq('struct GEO_tdstIndexedAlignedBox', 'xNbAlignedBoxes'),
    'GEO_tdstElementCones.d_stListOfCones': _seq('struct GEO_tdstIndexedCone', 'xNbCones'),
    # --- ensemble de déformation (élément de type 13, src/ai_engine/anim_geo.h ; anim_deform.c) ---
    'GEO_tdstElementDeformationSetInfo.d_stPoints': _seq('struct GEO_tdstDeformationPoint', 'xNbPoints'),   # fn_vComputeDeformation : d_stPoints[ulPoint], ulPoint < xNbPoints
    'GEO_tdstElementDeformationSetInfo.d_stBones': _seq('struct GEO_tdstDeformationBone', 'ucNbBones', 1, 1),  # A3D_fn_vComputeBones : d_stBones[ulBone], ulBone < ucNbBones
    'GEO_tdstDeformationPoint.d_stWeights': _seq('struct GEO_tdstDeformationWeight', 'ucNbWeights', 1, 1),  # A3D_fn_vBlendPoint : d_stWeights[ulWeight], ulWeight < ucNbWeights
    # --- objet de collision (col.c) ---
    'COL_tdstCollideObject.d_stListOfPoints': _seq('struct MTH3D_tdstVector', 'xNbPoints'),      # COL_vGetPointOfObject
    'COL_tdstCollideObject.d_xListOfElementsTypes': _seq('short', 'xNbElements'),                # COL_xGetElementType
    'COL_tdstCollideObject.d_stListOfElements': _col_elements,
    'COL_tdstCollideObject.p_stOctree': 'struct COL_tdstOctree *',                                # COL_fn_vExploreOctreeWithBox(p_stGV->p_stOctree2)
    'COL_tdstCollideObject.d_stListOfParallelBoxes': _seq('struct COL_tdstParallelBox', 'xNbParallelBoxes'),
    'COL_tdstElementIndexedTriangles.d_stListOfFacesTripled': _seq('struct COL_tdstTripledIndex', 'xNbFaces'),
    'COL_tdstElementIndexedTriangles.d_stListOfFacesNormals': _seq('struct MTH3D_tdstVector', 'xNbFaces'),
    'COL_tdstElementIndexedTriangles.d_xListOfFacesEdges': _seq('struct COL_tdstTripledIndex', 'xNbFaces'),  # col.c:787
    'COL_tdstElementIndexedTriangles.d_stListOfEdges': lambda ctx: ('struct MTH3D_tdstVector', _col_nb_edges(ctx)),  # col.c:789
    'COL_tdstElementIndexedTriangles.d_xListOfEdgesCoefficients': lambda ctx: ('float', _col_nb_edges(ctx)),     # col.c:790
    'COL_tdstElementSpheres.d_stListOfSpheres': _seq('struct COL_tdstIndexedSphere', 'xNbSpheres'),
    'COL_tdstElementAlignedBoxes.d_stListOfAlignedBoxes': _seq('struct COL_tdstIndexedAlignedBox', 'xNbAlignedBoxes'),
    'COL_tdstOctreeNode.p_pstChildList': ('struct COL_tdstOctreeNode *', 8),            # COL_C_xOctreeNbChildren (col.h), COL_fn_vExploreRecursiveOctreeWithBox
    'COL_tdstOctreeNode.d_xFaceIndexList': _octree_faces,                               # col.c:947 : nombre (u16) puis index compactés
    'COL_tdstOctree.d_xElementBasesTable': _octree_bases,                               # col.c:921 : base de face par élément
    # --- ensemble de collision d'un personnage (cs_types.h) ---
    'tdstCollSet.hZddList': 'struct tdstZdxList *',                                   # CS_fn_hGetZdxList (cs.c:118)
    'tdstCollSet.hZdeList': 'struct tdstZdxList *',
    'tdstCollSet.hZdmList': 'struct tdstZdxList *',
    'tdstCollSet.hZdrList': 'struct tdstZdxList *',
    'tdstCollSet.hZddActivationList': 'struct tdstCsaList *',                         # fn_vCorrectAllActivationLists (activation.c:127)
    'tdstCollSet.hZdeActivationList': 'struct tdstCsaList *',
    'tdstCollSet.hZdmActivationList': 'struct tdstCsaList *',
    'tdstCollSet.hZdrActivationList': 'struct tdstCsaList *',
    # --- secteurs ---
    'SECT_tdstSector.': _union_secteur,
    'SECT_tdstSector.pSkyVisualMaterial': 'struct GLI_tdstMaterial_ *',              # sky_v8.c:64 (GLI_tdstMaterial *)pSkyVisualMaterial
    # tdst3dData.p_stShadowVisualMaterial : annoté dans objets.py (même type)
}
