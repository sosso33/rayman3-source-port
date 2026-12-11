/* r3_loader_tables.h — généré par tools/loader/gen_loader.py (schéma : walk.py + schema/(*.py) ; dispositions : loader_layouts.json et loader_layouts_<cible>.json) : ne pas modifier.
 * Identifiants des types, champs et règles, communs à toutes les cibles (tables : r3_loader_tables_<cible>.c). */
#ifndef R3_LOADER_TABLES_H
#define R3_LOADER_TABLES_H

#define R3L_NTYPES 479
#define R3L_NRECS 240
#define R3L_NFIELDS 1467
#define R3L_NANNS 178

#define R3LT_char 1  /* char */
#define R3LT_char_P 2  /* char * */
#define R3LT_float 8  /* float */
#define R3LT_float_P 9  /* float * */
#define R3LT_int 12  /* int */
#define R3LT_int_A4 16  /* int[4] */
#define R3LT_short 17  /* short */
#define R3LT_AI_tdstAIModel_P 29  /* struct AI_tdstAIModel * */
#define R3LT_AI_tdstMusicMarkerSlot 32  /* struct AI_tdstMusicMarkerSlot */
#define R3LT_COL_tdstElementAlignedBoxes_P 50  /* struct COL_tdstElementAlignedBoxes * */
#define R3LT_COL_tdstElementIndexedTriangles_P 52  /* struct COL_tdstElementIndexedTriangles * */
#define R3LT_COL_tdstElementSpheres_P 54  /* struct COL_tdstElementSpheres * */
#define R3LT_DEMO_tdstSOList_P 68  /* struct DEMO_tdstSOList * */
#define R3LT_DNM_stDynamics 71  /* struct DNM_stDynamics */
#define R3LT_DNM_tdstMecBaseIdCard_P 74  /* struct DNM_tdstMecBaseIdCard * */
#define R3LT_FON_tdstGeneral 81  /* struct FON_tdstGeneral */
#define R3LT_GAM_tdstLanguage 86  /* struct GAM_tdstLanguage */
#define R3LT_GAM_tdstSubMapPosition_P 88  /* struct GAM_tdstSubMapPosition * */
#define R3LT_GEO_tdstElementAlignedBoxes_P 99  /* struct GEO_tdstElementAlignedBoxes * */
#define R3LT_GEO_tdstElementCones_P 101  /* struct GEO_tdstElementCones * */
#define R3LT_GEO_tdstElementDeformationSetInfo_P 103  /* struct GEO_tdstElementDeformationSetInfo * */
#define R3LT_GEO_tdstElementFaceMaps_P 105  /* struct GEO_tdstElementFaceMaps * */
#define R3LT_GEO_tdstElementIndexedTriangles_P 107  /* struct GEO_tdstElementIndexedTriangles * */
#define R3LT_GEO_tdstElementLines_P 109  /* struct GEO_tdstElementLines * */
#define R3LT_GEO_tdstElementPoints_P 111  /* struct GEO_tdstElementPoints * */
#define R3LT_GEO_tdstElementSpheres_P 113  /* struct GEO_tdstElementSpheres * */
#define R3LT_GEO_tdstElementSprites_P 115  /* struct GEO_tdstElementSprites * */
#define R3LT_GEO_tdstElementTMeshes_P 117  /* struct GEO_tdstElementTMeshes * */
#define R3LT_GEO_tdstGeometricObject_P 123  /* struct GEO_tdstGeometricObject * */
#define R3LT_GEO_tdstTripledIndex 134  /* struct GEO_tdstTripledIndex */
#define R3LT_GLI_tdstLight_P 143  /* struct GLI_tdstLight * */
#define R3LT_GLI_tdstMaterial__P 145  /* struct GLI_tdstMaterial_ * */
#define R3LT_GLI_tdstTexture__P 153  /* struct GLI_tdstTexture_ * */
#define R3LT_GMT_tdstGameMaterial_P 158  /* struct GMT_tdstGameMaterial * */
#define R3LT_HIE_tdstSuperObject_P 160  /* struct HIE_tdstSuperObject * */
#define R3LT_IPO_tdstInstanciatedPhysicalObject_P 172  /* struct IPO_tdstInstanciatedPhysicalObject * */
#define R3LT_IPT_tdstEntryElement_P 176  /* struct IPT_tdstEntryElement * */
#define R3LT_IPT_tdstInput 178  /* struct IPT_tdstInput */
#define R3LT_IPT_tdstKeyName 179  /* struct IPT_tdstKeyName */
#define R3LT_IPT_tdstKeyWordElement 180  /* struct IPT_tdstKeyWordElement */
#define R3LT_ISI_tdstISI_P 187  /* struct ISI_tdstISI * */
#define R3LT_MAT_tdstTransformation 190  /* struct MAT_tdstTransformation */
#define R3LT_MAT_tdstTransformation_P 191  /* struct MAT_tdstTransformation * */
#define R3LT_MTH3D_tdstVector 194  /* struct MTH3D_tdstVector */
#define R3LT_MTH3D_tdstVector_P 195  /* struct MTH3D_tdstVector * */
#define R3LT_PLA_tdstMorphTask 200  /* struct PLA_tdstMorphTask */
#define R3LT_PLA_tdstMorphTask_P 201  /* struct PLA_tdstMorphTask * */
#define R3LT_PLD_tdstAnimSlot 202  /* struct PLD_tdstAnimSlot */
#define R3LT_PLD_tdstAnimSlot_P 203  /* struct PLD_tdstAnimSlot * */
#define R3LT_PLD_tdstFixCharacterTail 204  /* struct PLD_tdstFixCharacterTail */
#define R3LT_PLD_tdstLevelCharacters 205  /* struct PLD_tdstLevelCharacters */
#define R3LT_PLD_tdstLevelHeader 206  /* struct PLD_tdstLevelHeader */
#define R3LT_PLD_tdstLevelMisc 207  /* struct PLD_tdstLevelMisc */
#define R3LT_PLD_tdstLevelTransitionObjects 208  /* struct PLD_tdstLevelTransitionObjects */
#define R3LT_PLD_tdstLevelWorlds 209  /* struct PLD_tdstLevelWorlds */
#define R3LT_PLD_tdstTransitionObjects 210  /* struct PLD_tdstTransitionObjects */
#define R3LT_PLD_tdstTransitionWorlds 211  /* struct PLD_tdstTransitionWorlds */
#define R3LT_PO_tdstPhysicalObject_P 213  /* struct PO_tdstPhysicalObject * */
#define R3LT_RND_tdstRandomStructure 214  /* struct RND_tdstRandomStructure */
#define R3LT_SAI_tdstInternalStructure 215  /* struct SAI_tdstInternalStructure */
#define R3LT_SECT_tdstAnchorOfSectorInteractions 227  /* struct SECT_tdstAnchorOfSectorInteractions */
#define R3LT_SECT_tdstAnchorOfSoundEvents 228  /* struct SECT_tdstAnchorOfSoundEvents */
#define R3LT_SECT_tdstAnchorOfSoundInteractions 229  /* struct SECT_tdstAnchorOfSoundInteractions */
#define R3LT_SECT_tdstSector_P 236  /* struct SECT_tdstSector * */
#define R3LT_TXT_tdstFont 248  /* struct TXT_tdstFont */
#define R3LT_VID_tdstVideoList 255  /* struct VID_tdstVideoList */
#define R3LT_WP_tdstGraph_P 257  /* struct WP_tdstGraph * */
#define R3LT_WP_tdstWayPoint_P 265  /* struct WP_tdstWayPoint * */
#define R3LT_tdstA3dChannel 270  /* struct tdstA3dChannel */
#define R3LT_tdstA3dChannel_P 271  /* struct tdstA3dChannel * */
#define R3LT_tdstA3dFrame 272  /* struct tdstA3dFrame */
#define R3LT_tdstA3dFrame_P 273  /* struct tdstA3dFrame * */
#define R3LT_tdstA3dGeneral 274  /* struct tdstA3dGeneral */
#define R3LT_tdstA3dGeneral_P 275  /* struct tdstA3dGeneral * */
#define R3LT_tdstA3dHierarchy 276  /* struct tdstA3dHierarchy */
#define R3LT_tdstA3dHierarchy_P 277  /* struct tdstA3dHierarchy * */
#define R3LT_tdstA3dKeyFrame 278  /* struct tdstA3dKeyFrame */
#define R3LT_tdstA3dKeyFrame_P 279  /* struct tdstA3dKeyFrame * */
#define R3LT_tdstA3dNTTO 280  /* struct tdstA3dNTTO */
#define R3LT_tdstA3dNTTO_P 281  /* struct tdstA3dNTTO * */
#define R3LT_tdstA3dQuaternion 282  /* struct tdstA3dQuaternion */
#define R3LT_tdstA3dQuaternion_P 283  /* struct tdstA3dQuaternion * */
#define R3LT_tdstAlways 290  /* struct tdstAlways */
#define R3LT_tdstAnchorToAlwaysActiveCharacter 295  /* struct tdstAnchorToAlwaysActiveCharacter */
#define R3LT_tdstAnchorToFamilyList 299  /* struct tdstAnchorToFamilyList */
#define R3LT_tdstAnchorToNodeMainCharacter 301  /* struct tdstAnchorToNodeMainCharacter */
#define R3LT_tdstComport_P 313  /* struct tdstComport * */
#define R3LT_tdstDsgMem 319  /* struct tdstDsgMem */
#define R3LT_tdstDsgVar 321  /* struct tdstDsgVar */
#define R3LT_tdstDsgVarInfo 324  /* struct tdstDsgVarInfo */
#define R3LT_tdstEngineObject_P 331  /* struct tdstEngineObject * */
#define R3LT_tdstEvent 332  /* struct tdstEvent */
#define R3LT_tdstEvent_P 333  /* struct tdstEvent * */
#define R3LT_tdstEventDescription_P 335  /* struct tdstEventDescription * */
#define R3LT_tdstFamilyList_P 337  /* struct tdstFamilyList * */
#define R3LT_tdstList 343  /* struct tdstList */
#define R3LT_tdstMacro_P 353  /* struct tdstMacro * */
#define R3LT_tdstNodeCameraList 362  /* struct tdstNodeCameraList */
#define R3LT_tdstObjectType 368  /* struct tdstObjectType */
#define R3LT_tdstObjectsTablesList_P 376  /* struct tdstObjectsTablesList * */
#define R3LT_tdstPLA_DeformationElement 378  /* struct tdstPLA_DeformationElement */
#define R3LT_tdstPLA_DeformationElement_P 379  /* struct tdstPLA_DeformationElement * */
#define R3LT_tdstPlayanimLodPatch_P 383  /* struct tdstPlayanimLodPatch * */
#define R3LT_tdstState_P 396  /* struct tdstState * */
#define R3LT_tdstViewportManagement 411  /* struct tdstViewportManagement */
#define R3LT_unsigned_char 448  /* unsigned char */
#define R3LT_unsigned_char_P 449  /* unsigned char * */
#define R3LT_unsigned_int 467  /* unsigned int */
#define R3LT_unsigned_int_P 468  /* unsigned int * */
#define R3LT_unsigned_short 472  /* unsigned short */
#define R3LT_unsigned_short_P 473  /* unsigned short * */
#define R3LT_void_P 475  /* void * */
#define R3LT_ROOT_ENGINE_OBJECT_P 331  /* struct tdstEngineObject * */

#define R3LF_HIE_tdstSuperObject__hLinkedObject 518
#define R3LF_DNM_stDynamics__ulEndFlags 146
#define R3LF_GEO_tdstElementIndexedTriangles__xNbFaces 281
#define R3LF_IPT_tdstEntryElement__ulNumberOfKeyWordElement 599
#define R3LF_PLD_tdstLevelMisc__ulNbLevelSoundEvents 695
#define R3LF_PLD_tdstLevelMisc__ulNbTransitionSoundEvents 696
#define R3LF_PLD_tdstLevelMisc__d_ulSoundEventOffsets 697
#define R3LF_tdstDsgVar__p_cDsgMemDefaultInit 1122
#define R3LF_tdstDsgVar__p_stDsgVarInfo 1123
#define R3LF_tdstDsgVar__ulSize 1124
#define R3LF_tdstDsgVar__ucNbDsgVar 1125
#define R3LF_tdstDsgMem__p_p_stDsgVar 1119
#define R3LF_tdstDsgMem__p_cDsgMemBufferInit 1120
#define R3LF_tdstDsgMem__p_cDsgMemBuffer 1121

/* fonctions de règles (r3_loader_rules.c), appelées par indice */
#define R3L_FN_linked_object 0
#define R3L_FN_objects_table_target 1
#define R3L_FN_radiosity_tables 2
#define R3L_FN_vertex_transparency 3
#define R3L_FN_uv_tripled 4
#define R3L_FN_apad1c 5
#define R3L_FN_strip_uvs 6
#define R3L_FN_col_elements 7
#define R3L_FN_col_edges 8
#define R3L_FN_octree_faces 9
#define R3L_FN_octree_bases 10
#define R3L_FN_union_secteur 11
#define R3L_FN_nb_nodes 12
#define R3L_FN_node_param 13
#define R3L_FN_dsg_default 14
#define R3L_FN_dsgmem_buf 15
#define R3L_FN_idcard_dnm 16
#define R3L_FN_idcard_state 17
#define R3L_FN_ipt_keywords 18
#define R3L_FN_sai_data 19
#define R3L_FN_sai_value 20
#define R3L_FN_cine_actor_union 21
#define R3L_FN_visualset_lods 22
#define R3L_NFNS 23

#endif
