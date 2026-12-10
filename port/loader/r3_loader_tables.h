/* r3_loader_tables.h — généré par tools/loader/gen_loader.py (schéma : walk.py + schema/(*.py) ; dispositions : loader_layouts.json et loader_layouts_<cible>.json) : ne pas modifier.
 * Identifiants des types, champs et règles, communs à toutes les cibles (tables : r3_loader_tables_<cible>.c). */
#ifndef R3_LOADER_TABLES_H
#define R3_LOADER_TABLES_H

#define R3L_NTYPES 475
#define R3L_NRECS 237
#define R3L_NFIELDS 1453
#define R3L_NANNS 177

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
#define R3LT_GLI_tdstTexture__P 150  /* struct GLI_tdstTexture_ * */
#define R3LT_GMT_tdstGameMaterial_P 155  /* struct GMT_tdstGameMaterial * */
#define R3LT_HIE_tdstSuperObject_P 157  /* struct HIE_tdstSuperObject * */
#define R3LT_IPO_tdstInstanciatedPhysicalObject_P 169  /* struct IPO_tdstInstanciatedPhysicalObject * */
#define R3LT_IPT_tdstEntryElement_P 173  /* struct IPT_tdstEntryElement * */
#define R3LT_IPT_tdstInput 175  /* struct IPT_tdstInput */
#define R3LT_IPT_tdstKeyName 176  /* struct IPT_tdstKeyName */
#define R3LT_IPT_tdstKeyWordElement 177  /* struct IPT_tdstKeyWordElement */
#define R3LT_ISI_tdstISI_P 184  /* struct ISI_tdstISI * */
#define R3LT_MAT_tdstTransformation 187  /* struct MAT_tdstTransformation */
#define R3LT_MAT_tdstTransformation_P 188  /* struct MAT_tdstTransformation * */
#define R3LT_MTH3D_tdstVector 191  /* struct MTH3D_tdstVector */
#define R3LT_MTH3D_tdstVector_P 192  /* struct MTH3D_tdstVector * */
#define R3LT_PLA_tdstMorphTask 197  /* struct PLA_tdstMorphTask */
#define R3LT_PLA_tdstMorphTask_P 198  /* struct PLA_tdstMorphTask * */
#define R3LT_PLD_tdstAnimSlot 199  /* struct PLD_tdstAnimSlot */
#define R3LT_PLD_tdstAnimSlot_P 200  /* struct PLD_tdstAnimSlot * */
#define R3LT_PLD_tdstFixCharacterTail 201  /* struct PLD_tdstFixCharacterTail */
#define R3LT_PLD_tdstLevelCharacters 202  /* struct PLD_tdstLevelCharacters */
#define R3LT_PLD_tdstLevelHeader 203  /* struct PLD_tdstLevelHeader */
#define R3LT_PLD_tdstLevelMisc 204  /* struct PLD_tdstLevelMisc */
#define R3LT_PLD_tdstLevelTransitionObjects 205  /* struct PLD_tdstLevelTransitionObjects */
#define R3LT_PLD_tdstLevelWorlds 206  /* struct PLD_tdstLevelWorlds */
#define R3LT_PLD_tdstTransitionObjects 207  /* struct PLD_tdstTransitionObjects */
#define R3LT_PLD_tdstTransitionWorlds 208  /* struct PLD_tdstTransitionWorlds */
#define R3LT_PO_tdstPhysicalObject_P 210  /* struct PO_tdstPhysicalObject * */
#define R3LT_RND_tdstRandomStructure 211  /* struct RND_tdstRandomStructure */
#define R3LT_SAI_tdstInternalStructure 212  /* struct SAI_tdstInternalStructure */
#define R3LT_SECT_tdstAnchorOfSectorInteractions 224  /* struct SECT_tdstAnchorOfSectorInteractions */
#define R3LT_SECT_tdstAnchorOfSoundEvents 225  /* struct SECT_tdstAnchorOfSoundEvents */
#define R3LT_SECT_tdstAnchorOfSoundInteractions 226  /* struct SECT_tdstAnchorOfSoundInteractions */
#define R3LT_SECT_tdstSector_P 233  /* struct SECT_tdstSector * */
#define R3LT_TXT_tdstFont 245  /* struct TXT_tdstFont */
#define R3LT_VID_tdstVideoList 252  /* struct VID_tdstVideoList */
#define R3LT_WP_tdstGraph_P 254  /* struct WP_tdstGraph * */
#define R3LT_WP_tdstWayPoint_P 262  /* struct WP_tdstWayPoint * */
#define R3LT_tdstA3dChannel 267  /* struct tdstA3dChannel */
#define R3LT_tdstA3dChannel_P 268  /* struct tdstA3dChannel * */
#define R3LT_tdstA3dFrame 269  /* struct tdstA3dFrame */
#define R3LT_tdstA3dFrame_P 270  /* struct tdstA3dFrame * */
#define R3LT_tdstA3dGeneral 271  /* struct tdstA3dGeneral */
#define R3LT_tdstA3dGeneral_P 272  /* struct tdstA3dGeneral * */
#define R3LT_tdstA3dHierarchy 273  /* struct tdstA3dHierarchy */
#define R3LT_tdstA3dHierarchy_P 274  /* struct tdstA3dHierarchy * */
#define R3LT_tdstA3dKeyFrame 275  /* struct tdstA3dKeyFrame */
#define R3LT_tdstA3dKeyFrame_P 276  /* struct tdstA3dKeyFrame * */
#define R3LT_tdstA3dNTTO 277  /* struct tdstA3dNTTO */
#define R3LT_tdstA3dNTTO_P 278  /* struct tdstA3dNTTO * */
#define R3LT_tdstA3dQuaternion 279  /* struct tdstA3dQuaternion */
#define R3LT_tdstA3dQuaternion_P 280  /* struct tdstA3dQuaternion * */
#define R3LT_tdstAlways 287  /* struct tdstAlways */
#define R3LT_tdstAnchorToAlwaysActiveCharacter 292  /* struct tdstAnchorToAlwaysActiveCharacter */
#define R3LT_tdstAnchorToFamilyList 296  /* struct tdstAnchorToFamilyList */
#define R3LT_tdstAnchorToNodeMainCharacter 298  /* struct tdstAnchorToNodeMainCharacter */
#define R3LT_tdstComport_P 310  /* struct tdstComport * */
#define R3LT_tdstDsgMem 316  /* struct tdstDsgMem */
#define R3LT_tdstDsgVar 318  /* struct tdstDsgVar */
#define R3LT_tdstDsgVarInfo 321  /* struct tdstDsgVarInfo */
#define R3LT_tdstEngineObject_P 328  /* struct tdstEngineObject * */
#define R3LT_tdstEvent 329  /* struct tdstEvent */
#define R3LT_tdstEvent_P 330  /* struct tdstEvent * */
#define R3LT_tdstEventDescription_P 332  /* struct tdstEventDescription * */
#define R3LT_tdstFamilyList_P 334  /* struct tdstFamilyList * */
#define R3LT_tdstList 340  /* struct tdstList */
#define R3LT_tdstMacro_P 350  /* struct tdstMacro * */
#define R3LT_tdstNodeCameraList 359  /* struct tdstNodeCameraList */
#define R3LT_tdstObjectType 365  /* struct tdstObjectType */
#define R3LT_tdstObjectsTablesList_P 373  /* struct tdstObjectsTablesList * */
#define R3LT_tdstPLA_DeformationElement 375  /* struct tdstPLA_DeformationElement */
#define R3LT_tdstPLA_DeformationElement_P 376  /* struct tdstPLA_DeformationElement * */
#define R3LT_tdstPlayanimLodPatch_P 380  /* struct tdstPlayanimLodPatch * */
#define R3LT_tdstState_P 393  /* struct tdstState * */
#define R3LT_tdstViewportManagement 408  /* struct tdstViewportManagement */
#define R3LT_unsigned_char 443  /* unsigned char */
#define R3LT_unsigned_char_P 444  /* unsigned char * */
#define R3LT_unsigned_int 463  /* unsigned int */
#define R3LT_unsigned_int_P 464  /* unsigned int * */
#define R3LT_unsigned_short 468  /* unsigned short */
#define R3LT_unsigned_short_P 469  /* unsigned short * */
#define R3LT_void_P 471  /* void * */
#define R3LT_ROOT_ENGINE_OBJECT_P 328  /* struct tdstEngineObject * */

#define R3LF_HIE_tdstSuperObject__hLinkedObject 509
#define R3LF_DNM_stDynamics__ulEndFlags 146
#define R3LF_GEO_tdstElementIndexedTriangles__xNbFaces 281
#define R3LF_IPT_tdstEntryElement__ulNumberOfKeyWordElement 590
#define R3LF_PLD_tdstLevelMisc__ulNbLevelSoundEvents 686
#define R3LF_PLD_tdstLevelMisc__ulNbTransitionSoundEvents 687
#define R3LF_PLD_tdstLevelMisc__d_ulSoundEventOffsets 688
#define R3LF_tdstDsgVar__p_cDsgMemDefaultInit 1110
#define R3LF_tdstDsgVar__p_stDsgVarInfo 1111
#define R3LF_tdstDsgVar__ulSize 1112
#define R3LF_tdstDsgVar__ucNbDsgVar 1113
#define R3LF_tdstDsgMem__p_p_stDsgVar 1107
#define R3LF_tdstDsgMem__p_cDsgMemBufferInit 1108
#define R3LF_tdstDsgMem__p_cDsgMemBuffer 1109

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
#define R3L_FN_union_secteur 9
#define R3L_FN_nb_nodes 10
#define R3L_FN_node_param 11
#define R3L_FN_dsg_default 12
#define R3L_FN_dsgmem_buf 13
#define R3L_FN_idcard_dnm 14
#define R3L_FN_idcard_state 15
#define R3L_FN_ipt_keywords 16
#define R3L_FN_sai_data 17
#define R3L_FN_sai_value 18
#define R3L_FN_cine_actor_union 19
#define R3L_FN_visualset_lods 20
#define R3L_NFNS 21

#endif
