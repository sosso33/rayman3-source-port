/* Généré par recomp/tools/templates.py depuis les templates de byte-swap du portage Mac (1.0.2).
 * Décalages calculés (alignement naturel plafonné à 4) : à vérifier contre le code. */

/* template @0x133d0, taille 4 */
typedef struct ubiU32 {
    ubiS32 anon0; /* +0x0 */
} ubiU32;

/* template @0x133e8, taille 4 */
typedef struct ubiS32 {
    ubiS32 anon0; /* +0x0 */
} ubiS32;

/* template @0x13400, taille 4 */
typedef struct MTH_tdxReal {
    float anon0; /* +0x0 */
} MTH_tdxReal;

/* template @0x13418, taille 1 */
typedef struct ACP_tdxBool {
    ubiU8 anon0; /* +0x0 */
} ACP_tdxBool;

/* template @0x13430, taille 4 */
typedef struct GLI_tdxUVValue {
    float GLI_tdxUVValue; /* +0x0 */
} GLI_tdxUVValue;

/* template @0x1344c, taille 8 */
typedef struct ACP_tdst2DUVValues {
    GLI_tdxUVValue xU; /* +0x0 */
    GLI_tdxUVValue xV; /* +0x4 */
} ACP_tdst2DUVValues;

/* template @0x13480, taille 20 */
typedef struct AI_tdstAIModel {
    tdstScriptAI* p_stScriptAIIntell; /* +0x0 */
    tdstScriptAI* p_stScriptAIReflex; /* +0x4 */
    tdstDsgVar* p_stDsgVar; /* +0x8 */
    tdstListOfMacro* p_stListOfMacro; /* +0xc */
    ubiU8 ucSecondPassDone; /* +0x10 */
} AI_tdstAIModel;

/* template @0x134dc, taille 20 */
typedef struct AI_tdstMind {
    AI_tdstAIModel* p_stAIModel; /* +0x0 */
    void* p_stIntelligence; /* +0x4 */
    tdstIntelligence* p_stReflex; /* +0x8 */
    tdstDsgMem* p_stDsgMem; /* +0xc */
    ubiU8 bDoingIntel; /* +0x10 */
} AI_tdstMind;

/* template @0x13534, taille 100 */
typedef struct CINE_Manager {
    CINE_Manager* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
    MAT_tdstTransformation gp_stFixedCameraMatrix; /* +0xc */
    HIE_tdxHandleToSuperObject gp_stSPOHandleCamera; /* +0x60 */
} CINE_Manager;

/* template @0x13590, taille 20 */
typedef struct CINE_tdstChannelLink {
    HIE_tdxHandleToSuperObject hSPOLinked; /* +0x0 */
    ubiS32 lIndexOfChannel; /* +0x4 */
    CINE_tdstChannelLink* hNextBrother; /* +0x8 */
    void* hPrevBrother; /* +0xc */
    void* hFather; /* +0x10 */
} CINE_tdstChannelLink;

/* template @0x135e4, taille 288 */
typedef struct CINE_tdstCine {
    CINE_tdstCineActor* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
    CINE_tdstCine* hNextBrother; /* +0xc */
    void* hPrevBrother; /* +0x10 */
    void* hFather; /* +0x14 */
    ubiU8 bPlaying; /* +0x18 */
    ubiS32 lGenerateEvent; /* +0x1c */
    ubiU8 szName[255]; /* +0x20 */
} CINE_tdstCine;

/* template @0x1366c, taille 408 */
typedef struct CINE_tdstCineActor {
    tdstSubAnim stSubAnim; /* +0x0 */
    tdstSubAnimInUse* hSubAnimInUse; /* +0x10 */
    ubiU8 szAnimation[255]; /* +0x14 */
    tdstEngineObject* p_stActor; /* +0x114 */
    tdstState* p_stStateAfterCine; /* +0x118 */
    tdstState* p_stStateDuringCine; /* +0x11c */
    tdstState* p_stTmpStateForActor; /* +0x120 */
    ubiU8 bSkipIA; /* +0x124 */
    ubiU8 bSkipMeca; /* +0x125 */
    ubiU8 bPreviousIAState; /* +0x126 */
    ubiU8 bPreviousMecaState; /* +0x127 */
    ubiU8 ucRepeatAnimation; /* +0x128 */
    ubiU8 scSpeedAnim; /* +0x129 */
    ubiU8 bMoveActorAtTheBegin; /* +0x12a */
    HIE_tdxHandleToSuperObject hSPORef; /* +0x12c */
    ubiU8 bMoveActorAtTheEnd; /* +0x130 */
    ubiU16 usChannel; /* +0x132 */
    ubiU8 bPlayingAnim; /* +0x134 */
    ubiU8 bIsASubAnim; /* +0x135 */
    ubiU8 bChangeComportBegin; /* +0x136 */
    void* p_stIntelBegin; /* +0x138 */
    ubiU8 bChangeReflexBegin; /* +0x13c */
    void* p_stReflexBegin; /* +0x140 */
    ubiU8 bChangeComportEnd; /* +0x144 */
    void* p_stIntelEnd; /* +0x148 */
    ubiU8 bChangeReflexEnd; /* +0x14c */
    void* p_stReflexEnd; /* +0x150 */
    ubiU8 bUseSoundRequestBegin; /* +0x154 */
    ubiU8 bUseVoiceRequestBegin; /* +0x155 */
    ubiU8 bUseMusicRequestBegin; /* +0x156 */
    ubiU8 bUseAmbianceRequestBegin; /* +0x157 */
    void* pSoundRequestBegin; /* +0x158 */
    void* pVoiceRequestBegin; /* +0x15c */
    void* pMusicRequestBegin; /* +0x160 */
    void* pAmbianceRequestBegin; /* +0x164 */
    ubiU8 bUseSoundRequestEnd; /* +0x168 */
    ubiU8 bUseVoiceRequestEnd; /* +0x169 */
    ubiU8 bUseMusicRequestEnd; /* +0x16a */
    ubiU8 bUseAmbianceRequestEnd; /* +0x16b */
    void* pSoundRequestEnd; /* +0x16c */
    void* pVoiceRequestEnd; /* +0x170 */
    void* pMusicRequestEnd; /* +0x174 */
    void* pAmbianceRequestEnd; /* +0x178 */
    void* pCine; /* +0x17c */
    CINE_tdstChannelLink* hFirstElement; /* +0x180 */
    void* hLastElement; /* +0x184 */
    ubiS32 lNumberOfElements; /* +0x188 */
    CINE_tdstCineActor* hNextBrother; /* +0x18c */
    void* hPrevBrother; /* +0x190 */
    void* hFather; /* +0x194 */
} CINE_tdstCineActor;

/* template @0x138fc, taille 16 */
typedef struct COL_tdstBoundingSphere {
    MTH3D_tdstVector stCenterPoint; /* +0x0 */
    MTH_tdxReal xRadius; /* +0xc */
} COL_tdstBoundingSphere;

/* template @0x13928, taille 44 */
typedef struct COL_tdstCollideObject {
    ubiS16 xNbPoints; /* +0x0 */
    ubiS16 xNbElements; /* +0x2 */
    ubiS16 xNbParallelBoxes; /* +0x4 */
    MTH3D_tdstVector* d_stListOfPoints; /* nombre : {"field_offset": 0, "size": 2, "signed": true, "base": "parent"} */ /* +0x8 */
    void* d_xListOfElementsTypes; /* +0xc */
    void* d_stListOfElements; /* +0x10 */
    COL_tdstOctree* p_stOctree; /* +0x14 */
    COL_tdstParallelBox* d_stListOfParallelBoxes; /* +0x18 */
    MTH_tdxReal xBoudingSphereRadius; /* +0x1c */
    MTH3D_tdstVector xBoudingSphereCenter; /* +0x20 */
} COL_tdstCollideObject;

/* template @0x139d0, taille 12 */
typedef struct COL_tdstIndexedSphere {
    MTH_tdxReal xRadius; /* +0x0 */
    void* hMaterial; /* +0x4 */
    ubiS16 xCenterPoint; /* +0x8 */
} COL_tdstIndexedSphere;

/* template @0x13a08, taille 36 */
typedef struct COL_tdstOctree {
    COL_tdstOctreeNode* p_stOctreeRoot; /* +0x0 */
    ubiS16 xNbFaces; /* +0x4 */
    ubiS32* d_xElementBasesTable; /* +0x8 */
    MTH3D_tdstVector stMinBoundingBox; /* +0xc */
    MTH3D_tdstVector stMaxBoundingBox; /* +0x18 */
} COL_tdstOctree;

/* template @0x13a64, taille 32 */
typedef struct COL_tdstOctreeNode {
    MTH3D_tdstVector stMinPart; /* +0x0 */
    MTH3D_tdstVector stMaxPart; /* +0xc */
    void* p_pstChildList; /* +0x18 */
    void* d_xFaceIndexList; /* +0x1c */
} COL_tdstOctreeNode;

/* template @0x13aac, taille 24 */
typedef struct COL_tdstParallelBox {
    MTH3D_tdstVector stMinPoint; /* +0x0 */
    MTH3D_tdstVector stMaxPoint; /* +0xc */
} COL_tdstParallelBox;

/* template @0x13adc, taille 468 */
typedef struct DNM_tdstAdvancedDynamics {
    DNM_tdstDynamicsBaseBlock m_tdstDynamicsBaseBlock; /* +0x0 */
    DNM_tdstDynamicsAdvancedBlock m_tdstDynamicsAdvancedBlock; /* +0x14c */
} DNM_tdstAdvancedDynamics;

/* template @0x13b08, taille 332 */
typedef struct DNM_tdstBaseDynamics {
    DNM_tdstDynamicsBaseBlock m_tdstDynamicsBaseBlock; /* +0x0 */
} DNM_tdstBaseDynamics;

/* template @0x13b24, taille 808 */
typedef struct DNM_tdstComplexDynamics {
    DNM_tdstDynamicsBaseBlock m_tdstDynamicsBaseBlock; /* +0x0 */
    DNM_tdstDynamicsAdvancedBlock m_tdstDynamicsAdvancedBlock; /* +0x14c */
    DNM_tdstDynamicsComplexBlock m_tdstDynamicsComplexBlock; /* +0x1d4 */
} DNM_tdstComplexDynamics;

/* template @0x13b60, taille 136 */
typedef struct DNM_tdstDynamicsAdvancedBlock {
    MTH_tdxReal m_xInertiaX; /* +0x0 */
    MTH_tdxReal m_xInertiaY; /* +0x4 */
    MTH_tdxReal m_xInertiaZ; /* +0x8 */
    MTH_tdxReal m_xStreamPrority; /* +0xc */
    MTH_tdxReal m_xStreamFactor; /* +0x10 */
    MTH_tdxReal m_xSlideFactorX; /* +0x14 */
    MTH_tdxReal m_xSlideFactorY; /* +0x18 */
    MTH_tdxReal m_xSlideFactorZ; /* +0x1c */
    MTH_tdxReal m_xPreviousSlide; /* +0x20 */
    MTH3D_tdstVector m_stMaxSpeed; /* +0x24 */
    MTH3D_tdstVector m_stStreamSpeed; /* +0x30 */
    MTH3D_tdstVector m_stAddSpeed; /* +0x3c */
    MTH3D_tdstVector m_stLimit; /* +0x48 */
    MTH3D_tdstVector m_stCollisionTranslation; /* +0x54 */
    MTH3D_tdstVector m_stInertiaTranslation; /* +0x60 */
    MTH3D_tdstVector m_stGroundNormal; /* +0x6c */
    MTH3D_tdstVector m_stWallNormal; /* +0x78 */
    ubiU8 m_cCollideCounter; /* +0x84 */
} DNM_tdstDynamicsAdvancedBlock;

/* template @0x13c8c, taille 332 */
typedef struct DNM_tdstDynamicsBaseBlock {
    ubiS32 m_lObjectType; /* +0x0 */
    void* m_pCurrentIdCard; /* +0x4 */
    ubiU32 ulFlags; /* +0x8 */
    ubiU32 ulEndFlags; /* +0xc */
    MTH_tdxReal m_xGravity; /* +0x10 */
    MTH_tdxReal m_xSlopeLimit; /* +0x14 */
    MTH_tdxReal m_xCosSlope; /* +0x18 */
    MTH_tdxReal m_xSlide; /* +0x1c */
    MTH_tdxReal m_xRebound; /* +0x20 */
    MTH3D_tdstVector m_stImposeSpeed; /* +0x24 */
    MTH3D_tdstVector m_stProposeSpeed; /* +0x30 */
    MTH3D_tdstVector m_stPreviousSpeed; /* +0x3c */
    MTH3D_tdstVector m_stScale; /* +0x48 */
    MTH3D_tdstVector m_stSpeedAnim; /* +0x54 */
    MTH3D_tdstVector m_stSafeTranslation; /* +0x60 */
    MTH3D_tdstVector m_stAddTranslation; /* +0x6c */
    MAT_tdstTransformation m_stPreviousMatrix; /* +0x78 */
    MAT_tdstTransformation m_stCurrentMatrix; /* +0xcc */
    MTH3D_tdstMatrix m_stImposeRotationMatrix; /* +0x120 */
    ubiU8 m_ucNbFrame; /* +0x144 */
    void* m_pstReport; /* +0x148 */
} DNM_tdstDynamicsBaseBlock;

/* template @0x13dd4, taille 340 */
typedef struct DNM_tdstDynamicsComplexBlock {
    MTH_tdxReal m_xTiltIntensity; /* +0x0 */
    MTH_tdxReal m_xTiltInertia; /* +0x4 */
    MTH_tdxReal m_xTiltOrigin; /* +0x8 */
    MTH_tdxReal m_xTiltAngle; /* +0xc */
    MTH_tdxReal m_xHangingLimit; /* +0x10 */
    MTH3D_tdstVector m_stContact; /* +0x14 */
    MTH3D_tdstVector m_stFallTranslation; /* +0x20 */
    tdstMACDPID m_stExternalDatas; /* +0x2c */
    HIE_tdxHandleToSuperObject m_hPlatform; /* +0xa8 */
    MAT_tdstTransformation m_stAbsolutePreviousMatrix; /* +0xac */
    MAT_tdstTransformation m_stPrevPreviousMatrix; /* +0x100 */
} DNM_tdstDynamicsComplexBlock;

/* template @0x13e98, taille 60 */
typedef struct DNM_tdstMecBaseIdCard {
    ubiU32 /*23*/ m_eIdentity; /* +0x0 */
    ubiU32 ulFlags; /* +0x4 */
    MTH_tdxReal m_xGravity; /* +0x8 */
    MTH_tdxReal m_xSlide; /* +0xc */
    MTH_tdxReal m_xRebound; /* +0x10 */
    MTH_tdxReal m_xSlopeLimit; /* +0x14 */
    MTH_tdxReal m_xInertiaX; /* +0x18 */
    MTH_tdxReal m_xInertiaY; /* +0x1c */
    MTH_tdxReal m_xInertiaZ; /* +0x20 */
    MTH_tdxReal m_xTiltIntensity; /* +0x24 */
    MTH_tdxReal m_xTiltInertia; /* +0x28 */
    MTH_tdxReal m_xTiltOrigin; /* +0x2c */
    MTH3D_tdstVector m_stMaxSpeed; /* +0x30 */
} DNM_tdstMecBaseIdCard;

/* template @0x13f70, taille 16 */
typedef struct DNM_tdstMecCameraIdCard {
    ubiU32 /*23*/ m_eIdentity; /* +0x0 */
    MTH_tdxReal m_xLinearSpeed; /* +0x4 */
    MTH_tdxReal m_xAngularSpeed; /* +0x8 */
    MTH_tdxReal m_xSpeedingUp; /* +0xc */
} DNM_tdstMecCameraIdCard;

/* template @0x13fbc, taille 8 */
typedef struct DNM_tdstMecMatCharacteristics {
    MTH_tdxReal m_xSlide; /* +0x0 */
    MTH_tdxReal m_xRebound; /* +0x4 */
} DNM_tdstMecMatCharacteristics;

/* template @0x13fe8, taille 40 */
typedef struct DNM_tdstObstacle {
    MTH_tdxReal m_xRate; /* +0x0 */
    MTH3D_tdstVector m_stNorm; /* +0x4 */
    MTH3D_tdstVector m_stContact; /* +0x10 */
    void* hMyMaterial; /* +0x1c */
    void* hCollidedMaterial; /* +0x20 */
    HIE_tdxHandleToSuperObject mp_stSupObj; /* +0x24 */
} DNM_tdstObstacle;

/* template @0x14050, taille 28 */
typedef struct DNM_tdstParsingDatas {
    MTH3D_tdstVector stPosition; /* +0x0 */
    MTH_tdxReal xOutAlpha; /* +0xc */
    MTH3D_tdstVector stVector; /* +0x10 */
} DNM_tdstParsingDatas;

/* template @0x14090, taille 364 */
typedef struct DNM_tdstReport {
    ubiU32 m_ulPrevSurfaceState; /* +0x0 */
    ubiU32 m_ulCurrSurfaceState; /* +0x4 */
    DNM_tdstObstacle m_stObstacle; /* +0x8 */
    DNM_tdstObstacle m_stGround; /* +0x30 */
    DNM_tdstObstacle m_stWall; /* +0x58 */
    DNM_tdstObstacle m_stCharacter; /* +0x80 */
    DNM_tdstObstacle m_stWater; /* +0xa8 */
    DNM_tdstObstacle m_stCeil; /* +0xd0 */
    MTH_tdstMove m_stAbsolutePrevSpeed; /* +0xf8 */
    MTH_tdstMove m_stAbsoluteCurrSpeed; /* +0x114 */
    MTH_tdstMove m_stAbsolutePrevPosition; /* +0x130 */
    MTH_tdstMove m_stAbsoluteCurrPosition; /* +0x14c */
    ubiU8 m_cBitField; /* +0x168 */
} DNM_tdstReport;

/* template @0x14160, taille 20 */
typedef struct FON_tdstGeneral {
    ubiU32 ulElapsedTime; /* +0x0 */
    void* hRandomHandle; /* +0x4 */
    ubiU16 uwNumberOfLanguages; /* +0x8 */
    tdstLanguage* d_sLanguageArray; /* nombre : {"field_offset": -2, "size": 2, "signed": false, "base": "structure"} */ /* +0xc */
    void* p_stCommonLanguage; /* +0x10 */
} FON_tdstGeneral;

/* template @0x141bc, taille 16 */
typedef struct GEO_tdstBoundingSphere {
    MTH3D_tdstVector stCenterPoint; /* +0x0 */
    MTH_tdxReal xRadius; /* +0xc */
} GEO_tdstBoundingSphere;

/* template @0x141e8, taille 16 */
typedef struct GEO_tdstCartoonFace {
    MTH3D_tdstVector stNormale; /* +0x0 */
    MTH_tdxReal fDist; /* +0xc */
} GEO_tdstCartoonFace;

/* template @0x14218, taille 4 */
typedef struct GEO_tdxColorValue {
    float value; /* +0x0 */
} GEO_tdxColorValue;

/* template @0x14234, taille 16 */
typedef struct GEO_tdstColor {
    GEO_tdxColorValue xR; /* +0x0 */
    GEO_tdxColorValue xG; /* +0x4 */
    GEO_tdxColorValue xB; /* +0x8 */
    GEO_tdxColorValue xA; /* +0xc */
} GEO_tdstColor;

/* template @0x14284, taille 56 */
typedef struct GEO_tdstDeformationBorder {
    MTH3D_tdstVector stLinkNeutralPosition; /* +0x0 */
    MTH3D_tdstMatrix stLinkNeutralOrientation; /* +0xc */
    void* p_xVertexTable; /* +0x30 */
    ubiU16 uwNumberOfVertices; /* +0x34 */
    ubiU8 ucLinkIndex; /* +0x36 */
    ubiU8 Align; /* +0x37 */
} GEO_tdstDeformationBorder;

/* template @0x142e0, taille 28 */
typedef struct GEO_tdstEdge {
    ubiU16 xPoints[2]; /* +0x0 */
    MTH3D_tdstVector st_VectorPoints[2]; /* +0x4 */
} GEO_tdstEdge;

/* template @0x14310, taille 88 */
typedef struct GEO_tdstGeometricObject {
    void* d_stListOfPoints; /* +0x0 */
    void* d_stListOfPointsNormals; /* +0x4 */
    void* d_dfVertexTransparency; /* +0x8 */
    ubiU8 bVT_Used_As_Sinus_Percent; /* +0xc */
    ubiU8 bDeformable; /* +0xd */
    void* d_xListOfElementsTypes; /* +0x10 */
    void* d_stListOfEdges; /* +0x14 */
    void* d_stListOfParallelBoxes; /* +0x18 */
    ubiU32 ulType; /* +0x1c */
    ubiS16 xNbPoints; /* +0x20 */
    ubiS16 xNbElements; /* +0x22 */
    ubiS16 xNbEdges; /* +0x24 */
    ubiS16 xNbParallelBoxes; /* +0x26 */
    float xBoudingSphereRadius; /* +0x28 */
    MTH3D_tdstVector xBoudingSphereCenter; /* +0x2c */
    void* d_stListOfEdgesDI; /* +0x38 */
    ubiS16 xNbEdgesDI; /* +0x3c */
    ubiU8 bOutlined; /* +0x3e */
    ubiS16 xNbOctreeEdges; /* +0x40 */
    ubiS32 bUsedForShadowDrawing; /* +0x44 */
    ubiS32 bUsedForShadowCreating; /* +0x48 */
    void* p_stCartoonData; /* +0x4c */
    void* pSDC_Data; /* +0x50 */
    ubiU32 ulReflectionType; /* +0x54 */
} GEO_tdstGeometricObject;

/* template @0x14444, taille 12 */
typedef struct GEO_tdstIndexedSphere {
    MTH_tdxReal xRadius; /* +0x0 */
    void* hVisualMaterial; /* +0x4 */
    ubiS16 xCenterPoint; /* +0x8 */
} GEO_tdstIndexedSphere;

/* template @0x14478, taille 44 */
typedef struct GEO_tdstIndexedSprite {
    void* hSprite; /* +0x0 */
    MTH2D_tdstVector stSize; /* +0x4 */
    MTH3D_tdstVector stAxe; /* +0xc */
    ACP_tdst2DUVValues stUVpos; /* +0x18 */
    ACP_tdst2DUVValues stUVsize; /* +0x20 */
    ubiS16 xCenterPoint; /* +0x28 */
} GEO_tdstIndexedSprite;

/* template @0x144e0, taille 52 */
typedef struct GEO_tdstObjCartoonData {
    MTH_tdxReal fGlobalWidth; /* +0x0 */
    MTH_tdxReal fNearWidth; /* +0x4 */
    MTH_tdxReal fFarWidth; /* +0x8 */
    ubiU8 bDirExtrusionFast; /* +0xc */
    ubiU8 bEndWidthActivated; /* +0xd */
    MTH_tdxReal fEndWidth; /* +0x10 */
    ubiU8 bVariableWidthActivated; /* +0x14 */
    MTH_tdxReal fVariableWidth; /* +0x18 */
    ubiU32 ulColor; /* +0x1c */
    void* hMaterial; /* +0x20 */
    MTH_tdxReal fTextureStretch; /* +0x24 */
    ubiU16 uwNbrEdge; /* +0x28 */
    ubiU16 uwNbrFace; /* +0x2a */
    void* p_stEdgeList; /* +0x2c */
    void* p_stFaceList; /* +0x30 */
} GEO_tdstObjCartoonData;

/* template @0x145b8, taille 24 */
typedef struct GEO_tdstParallelBox {
    MTH3D_tdstVector stMinPoint; /* +0x0 */
    MTH3D_tdstVector stMaxPoint; /* +0xc */
} GEO_tdstParallelBox;

/* template @0x145e4, taille 24 */
typedef struct GEO_tdstVisualSet {
    MTH_tdxReal xLastDistance; /* +0x0 */
    ubiS16 xNbLodDefinitions; /* +0x4 */
    ubiS16 xType; /* +0x6 */
    void* d_xThresholdsTable; /* +0x8 */
    void* d_p_stLodDefinitions; /* +0xc */
    void* d_hRLI; /* +0x10 */
    ubiS32 lNumberOfRLI; /* +0x14 */
} GEO_tdstVisualSet;

/* template @0x14648, taille 76 */
typedef struct GLI_PCConvert_tdstSpecialValueForIndexedTrianglesElement {
    ubiU32 ulLastModified; /* +0x0 */
    ubiU32 ulLMStage; /* +0x4 */
    ubiU32 ulSizeOfVertexBufferData; /* +0x8 */
    void* p_dwVertexBufferData; /* +0xc */
    ubiU32 ulSizeOfColorVertexBufferData; /* +0x10 */
    ?22 p_dwColorVertexBufferData[5]; /* +0x14 */
    ubiU32 wNumberOfVerticesInVB; /* +0x28 */
    ubiU32 dwFVFSize; /* +0x2c */
    ubiU32 dwFVF; /* +0x30 */
    ubiU32 ulSizeOfIndexBufferData; /* +0x34 */
    void* p_dwIndexBufferData; /* +0x38 */
    ubiU32 dwStartVertex; /* +0x3c */
    ubiU32 wWasOutlinedOrDynamicallyLit; /* +0x40 */
    ubiU32 ulSizeOfConversionTable; /* +0x44 */
    void* p_usConversionTable; /* +0x48 */
} GLI_PCConvert_tdstSpecialValueForIndexedTrianglesElement;

/* template @0x14710, taille 12 */
typedef struct GLI_tdst2DVertex {
    float xX; /* +0x0 */
    float xY; /* +0x4 */
    float xOoZ; /* +0x8 */
} GLI_tdst2DVertex;

/* template @0x14744, taille 12 */
typedef struct GLI_tdstAnimatedTextureNode {
    void* p_stTexture; /* +0x0 */
    MTH_tdxReal xDisplayTime; /* +0x4 */
    void* p_stNextDisplayNode; /* +0x8 */
} GLI_tdstAnimatedTextureNode;

/* template @0x14778, taille 220 */
typedef struct GLI_tdstCamera {
    ubiS32 lCameraMode; /* +0x0 */
    MAT_tdstTransformation stMatrix; /* +0x4 */
    MTH_tdxReal xAlphaX; /* +0x58 */
    MTH_tdxReal xAlphaY; /* +0x5c */
    MTH_tdxReal xNear; /* +0x60 */
    MTH_tdxReal xFar; /* +0x64 */
    MTH_tdxReal xScreen; /* +0x68 */
    GLI_tdst2DVertex stScale; /* +0x6c */
    GLI_tdst2DVertex stTrans; /* +0x78 */
    MTH_tdxReal xXProjectionRatio; /* +0x84 */
    MTH_tdxReal xYProjectionRatio; /* +0x88 */
    MTH3D_tdstVector stNormPlaneLeft; /* +0x8c */
    MTH_tdxReal xDistPlaneLeft; /* +0x98 */
    MTH3D_tdstVector stNormPlaneRight; /* +0x9c */
    MTH_tdxReal xDistPlaneRight; /* +0xa8 */
    MTH3D_tdstVector stNormPlaneUp; /* +0xac */
    MTH_tdxReal xDistPlaneUp; /* +0xb8 */
    MTH3D_tdstVector stNormPlaneDown; /* +0xbc */
    MTH_tdxReal xDistPlaneDown; /* +0xc8 */
    MTH_tdxReal xRatio; /* +0xcc */
    ubiU8 ucCameraTransparency; /* +0xd0 */
    MTH_tdxReal xTranspDist; /* +0xd4 */
    ubiU8 bCameraIsMirrored; /* +0xd8 */
} GLI_tdstCamera;

/* template @0x148f0, taille 272 */
typedef struct GLI_tdstLight {
    ubiU8 b_lOnOff; /* +0x0 */
    ubiU8 bShwCastShadows; /* +0x1 */
    ubiS32 bThisLightIsZBuffered; /* +0x4 */
    ubiU16 lTypeOfLight; /* +0x8 */
    MTH_tdxReal xFar; /* +0xc */
    MTH_tdxReal xNear; /* +0x10 */
    MTH_tdxReal xLittleAlpha; /* +0x14 */
    MTH_tdxReal xBigAlpha; /* +0x18 */
    MTH_tdxReal xLittleTangent; /* +0x1c */
    MTH_tdxReal xBigTangent; /* +0x20 */
    MTH_tdxReal xAttenuation0; /* +0x24 */
    MTH_tdxReal xAttenuation1; /* +0x28 */
    MTH_tdxReal xAttenuation2; /* +0x2c */
    MAT_tdstTransformation stMatrix; /* +0x30 */
    GLI_tdstZBufferForLight stZBuffer; /* +0x84 */
    GEO_tdstColor stColor; /* +0x9c */
    MTH_tdxReal fShwMaxIntensity; /* +0xac */
    ubiU8 bValid; /* +0xb0 */
    ubiU8 ucObjectLighted; /* +0xb1 */
    ubiU8 bIsPainting; /* +0xb2 */
    ubiU8 ucIsAlpha; /* +0xb3 */
    MTH3D_tdstVector xInter_Min_Pos; /* +0xb4 */
    MTH3D_tdstVector xExter_Min_Pos; /* +0xc0 */
    MTH3D_tdstVector xInter_Max_Pos; /* +0xcc */
    MTH3D_tdstVector xExter_Max_Pos; /* +0xd8 */
    MTH3D_tdstVector xCenterBox; /* +0xe4 */
    MTH_tdxReal xRadius; /* +0xf0 */
    MTH_tdxReal xIntensity_Min; /* +0xf4 */
    MTH_tdxReal xIntensity_Max; /* +0xf8 */
    GEO_tdstColor stBackgroundColor; /* +0xfc */
    ubiS32 bCreatesShadows; /* +0x10c */
} GLI_tdstLight;

/* template @0x14ad0, taille 392 */
typedef struct GLI_tdstMaterial {
    ubiU32 xMaterialType; /* +0x0 */
    GEO_tdstColor stAmbient; /* +0x4 */
    GEO_tdstColor stDiffuse; /* +0x14 */
    GEO_tdstColor stSpecular; /* +0x24 */
    GEO_tdstColor stColor; /* +0x34 */
    ubiU32 lActualRefreshNumber; /* +0x44 */
    void* p_stFistAnimatedTExtureNode; /* +0x48 */
    void* p_stActualAnimatedTExtureNode; /* +0x4c */
    ubiU16 lNumberOfDisplayNode; /* +0x50 */
    MTH_tdxReal xActualDisplayTimeSinceStartOfLastTexture; /* +0x54 */
    ubiU8 xIsLocked; /* +0x58 */
    ubiU16 uiFlags; /* +0x5a */
    ubiU32 ulLastModified; /* +0x5c */
    ubiU32 ulMultiTextureType; /* +0x60 */
    ubiU32 ulNbTextureStages; /* +0x64 */
    GLI_tdstMultiTextureMaterial a_stMultiMaterial[4]; /* +0x68 */
} GLI_tdstMaterial;

/* template @0x14bc0, taille 72 */
typedef struct GLI_tdstMultiTextureMaterial {
    void* pst_Texture; /* +0x0 */
    ubiU8 c_Operator; /* +0x4 */
    ubiU8 c_ColorOperator; /* +0x5 */
    ubiU8 c_UVSource; /* +0x6 */
    ubiU8 c_Flags; /* +0x7 */
    ubiU32 ulTextureProperties; /* +0x8 */
    float fDynamicAngle; /* +0xc */
    float fStaticAngle; /* +0x10 */
    MTH_tdxReal xPosU; /* +0x14 */
    MTH_tdxReal xPosV; /* +0x18 */
    MTH_tdxReal xCosAngle; /* +0x1c */
    MTH_tdxReal xSinAngle; /* +0x20 */
    MTH_tdxReal xCosDoubleAngle; /* +0x24 */
    MTH_tdxReal xSinDoubleAngle; /* +0x28 */
    MTH_tdxReal xCurrentPosU; /* +0x2c */
    MTH_tdxReal xCurrentPosV; /* +0x30 */
    MTH_tdxReal xCurrentCosAngle; /* +0x34 */
    MTH_tdxReal xCurrentSinAngle; /* +0x38 */
    MTH_tdxReal xScaleU; /* +0x3c */
    MTH_tdxReal xScaleV; /* +0x40 */
    ubiU32 ulVTSource; /* +0x44 */
} GLI_tdstMultiTextureMaterial;

/* template @0x14d00, taille 204 */
typedef struct GLI_tdstTexture {
    ubiU32 ulLoadedTextureFormat; /* +0x0 */
    ubiU8 bIsAvailable; /* +0x4 */
    ubiU8 ucTextureQuality; /* +0x5 */
    ubiU8 ucDepthQuality; /* +0x6 */
    void* p_vBitMap; /* +0x8 */
    void* p_vColorTable; /* +0xc */
    void* p_stSpecParam; /* +0x10 */
    ubiU32 lTextureCaps; /* +0x14 */
    ubiU16 lHeight; /* +0x18 */
    ubiU16 lWidth; /* +0x1a */
    ubiU16 lRealHeight; /* +0x1c */
    ubiU16 lRealWidth; /* +0x1e */
    float fAddU; /* +0x20 */
    float fAddV; /* +0x24 */
    ubiS32 lIncrementIsEnable; /* +0x28 */
    ubiU32 lChromakeyColorRGBA; /* +0x2c */
    ubiU32 ulBlendColorRGBA; /* +0x30 */
    ubiS32 lNumberOfLod; /* +0x34 */
    ubiU32 lCompressionCounter; /* +0x38 */
    ubiU32 lTypeOfCompression; /* +0x3c */
    ubiU32 lTypeOfMipMapping; /* +0x40 */
    GLI_tdstTexture* p_TextureOfSubstitution; /* +0x44 */
    ubiU8 ucBilinearMode; /* +0x48 */
    ubiU8 ucCylingMode; /* +0x49 */
    ubiU8 a255_cFileName[128]; /* +0x4a */
} GLI_tdstTexture;

/* template @0x14e44, taille 24 */
typedef struct GLI_tdstZBufferForLight {
    ubiS32 lSizeX; /* +0x0 */
    ubiS32 lSizeY; /* +0x4 */
    float fCoefX; /* +0x8 */
    float fCoefY; /* +0xc */
    void* p_stZBufferMap; /* +0x10 */
    void* p_stMiddleZBufferMap; /* +0x14 */
} GLI_tdstZBufferForLight;

/* template @0x14ea0, taille 24 */
typedef struct GMT_tdstCollideMaterial {
    ubiS16 wTypeOfZone; /* +0x0 */
    ubiU16 xIdentifier; /* +0x2 */
    MTH3D_tdstVector stDirection; /* +0x4 */
    MTH_tdxReal xCoeff; /* +0x10 */
    ubiU16 wTypeForAi; /* +0x14 */
} GMT_tdstCollideMaterial;

/* template @0x14ef0, taille 8 */
typedef struct GMT_tdstGameMaterial {
    void* hSoundMaterial; /* +0x0 */
    void* hCollideMaterial; /* +0x4 */
} GMT_tdstGameMaterial;

/* template @0x14f18, taille 128 */
typedef struct HIE_tdstSuperObject {
    ubiU32 ulTypeOfLinkedObject; /* +0x0 */
    void* hLinkedObject; /* +0x4 */
    HIE_tdstSuperObject* hFirstElement; /* +0x8 */
    void* hLastElement; /* +0xc */
    ubiS32 lNumberOfElements; /* +0x10 */
    HIE_tdstSuperObject* hNextBrother; /* +0x14 */
    void* hPrevBrother; /* +0x18 */
    void* hFather; /* +0x1c */
    MAT_tdstTransformation* hLocalMatrix; /* +0x20 */
    MAT_tdstTransformation* hGlobalMatrix; /* +0x24 */
    ubiS32 lLastComputeFrame; /* +0x28 */
    ubiS32 lDrawModeMask; /* +0x2c */
    ubiU32 ulFlags; /* +0x30 */
    void* hVisualBoundingVolume; /* +0x34 */
    void* hCollideBoundingVolume; /* +0x38 */
    MTH3D_tdstVector stSemiLookAtVector; /* +0x3c */
    float fTransparenceLevel; /* +0x48 */
    ubiU32 ulOutlineColor; /* +0x4c */
    ubiS32 lDisplayPrioriry; /* +0x50 */
    ubiS32 lIL_Status; /* +0x54 */
    MTH3D_tdstVector stIL_AmbientColor; /* +0x58 */
    MTH3D_tdstVector stIL_ParallelDirection; /* +0x64 */
    MTH3D_tdstVector stIL_ParallelColor; /* +0x70 */
    ubiU8 ucSuperImposedOnWhichViewport; /* +0x7c */
    ubiU8 bIsSPO; /* +0x7d */
    ubiU8 xTransition; /* +0x7e */
} HIE_tdstSuperObject;

/* template @0x15080, taille 4 */
typedef struct HIE_tdxHandleToSuperObject {
    HIE_tdstSuperObject* deref; /* +0x0 */
} HIE_tdxHandleToSuperObject;

/* template @0x150a0, taille 24 */
typedef struct IPO_tdstInstanciatedPhysicalObject {
    void* _hPhysicalObject; /* +0x0 */
    void* _hCurrentRadiosity; /* +0x4 */
    void* a_hRadiosity; /* +0x8 */
    HIE_tdxHandleToSuperObject hPortalCamera; /* +0xc */
    ubiU32 ulLastTransitionID; /* +0x10 */
    float fLastRatioUsed; /* +0x14 */
} IPO_tdstInstanciatedPhysicalObject;

/* template @0x150f8, taille 292 */
typedef struct IPT_tdstDevice {
    ubiU8 ucValideAndActiveDevice; /* +0x0 */
    void* hDeviceHandle; /* +0x4 */
    ubiU8 ucPadAndJoyCounter[76]; /* +0x8 */
    ubiU8 cJoystickXmin; /* +0x54 */
    ubiU8 cJoystickXmax; /* +0x55 */
    ubiU8 cJoystickYmin; /* +0x56 */
    ubiU8 cJoystickYmax; /* +0x57 */
    ubiU8 cJoystickXcenter; /* +0x58 */
    ubiU8 cJoystickYcenter; /* +0x59 */
    IPT_tdstEntryElement* hJoystickAxeX; /* +0x5c */
    IPT_tdstEntryElement* hJoystickAxeY; /* +0x60 */
    IPT_tdstEntryElement* hJoystickAxeZ; /* +0x64 */
    IPT_tdstEntryElement* hJoystickAxeR; /* +0x68 */
    IPT_tdstEntryElement* hKeyUp; /* +0x6c */
    IPT_tdstEntryElement* hKeyDown; /* +0x70 */
    IPT_tdstEntryElement* hKeyLeft; /* +0x74 */
    IPT_tdstEntryElement* hKeyRight; /* +0x78 */
    IPT_tdstEntryElement* hKeySpeedUp; /* +0x7c */
    ubiU8 bCancelKeyboardInertia; /* +0x80 */
    ?22 hJoystickButtons[16]; /* +0x84 */
    ?22 hKeyButtons[16]; /* +0xc4 */
    IPT_tdstPadReadingOutput stPadReadingOutput; /* +0x104 */
} IPT_tdstDevice;

/* template @0x15250, taille 28 */
typedef struct IPT_tdstEntryElement {
    ubiU32 ulNumberOfKeyWordElement; /* +0x0 */
    IPT_tdstKeyWordElement* d_stKeyWordElementArray; /* nombre : {"field_offset": -4, "size": 4, "signed": false, "base": "structure"} */ /* +0x4 */
    void* p_szActionName; /* +0x8 */
    void* p_szEntryName; /* +0xc */
    ubiU32 lState; /* +0x10 */
    MTH_tdxReal xAnalogicValue; /* +0x14 */
    ubiU8 bIsActivate; /* +0x18 */
} IPT_tdstEntryElement;

/* template @0x152cc, taille 16 */
typedef struct struct_IPT_tdstCommandElement_ {
    void* p_szCommandName; /* +0x0 */
    void* p_szCommand; /* +0x4 */
    void* p_szHelpLine; /* +0x8 */
    ubiU8 ucNumberOfParamMin; /* +0xc */
    ubiU8 ucNumberOfParamMax; /* +0xd */
    ubiU8 ucState; /* +0xe */
} struct_IPT_tdstCommandElement_;

/* template @0x15324, taille 6884 */
typedef struct IPT_tdstInput {
    ubiU8 ucOnePadActivate; /* +0x0 */
    ubiU32 /*28*/ anon1; /* +0x4 */
    IPT_tdstDevice a_stDevice[19]; /* +0x8 */
    ubiU8 p_ucKeyboardCounter[256]; /* +0x15b4 */
    ubiU8 ucKeyboardType; /* +0x16b4 */
    ubiU8 p_ucMouseButtonsCounter[9]; /* +0x16b5 */
    ubiU32 /*28*/ anon6; /* +0x16c0 */
    ubiU32 ulNumberOfEntryElement; /* +0x16c4 */
    IPT_tdstEntryElement* d_stEntryElementArray; /* nombre : {"field_offset": -4, "size": 4, "signed": false, "base": "structure"} */ /* +0x16c8 */
    ubiU32 ulNumberOfCommandElement; /* +0x16cc */
    struct_IPT_tdstCommandElement_* d_stCommandElementArray; /* nombre : {"field_offset": -4, "size": 4, "signed": false, "base": "structure"} */ /* +0x16d0 */
    ubiS16 sEventHistoricSize; /* +0x16d4 */
    struct_IPT_tdstHistoricElement_* hEventHistoric; /* nombre : {"field_offset": -2, "size": 2, "signed": true, "base": "structure"} */ /* +0x16d8 */
    ubiU8 bAtLeastOneActionIsValidated; /* +0x16dc */
    ubiU8 szLineCommand[78]; /* +0x16dd */
    ubiU8 szInternLineCommand[78]; /* +0x172b */
    ubiU8 szSearchedLineCommand[78]; /* +0x1779 */
    ubiU8 szLastLineCommand[780]; /* +0x17c7 */
    ubiS32 lIndexInHistoricCommand; /* +0x1ad4 */
    struct_IPT_tdstCommandElement_* hSearchedCommand; /* +0x1ad8 */
    IPT_tdstEntryElement* hSwapCommandMode; /* +0x1adc */
    IPT_tdstEntryElement* hClearCommandMode; /* +0x1ae0 */
} IPT_tdstInput;

/* template @0x15490, taille 12 */
typedef struct IPT_tdstKeyWordElement {
    void* u_ElementUnion; /* +0x0 */
    void* u_ElementUnionDefault; /* +0x4 */
    ubiU8 ucResult; /* +0x8 */
    ubiU8 ucMinCounterInput; /* +0x9 */
    ubiU8 ucMaxCounterInput; /* +0xa */
} IPT_tdstKeyWordElement;

/* template @0x154e0, taille 32 */
typedef struct IPT_tdstPadReadingOutput {
    MTH3D_tdstVector stGlobalVector; /* +0x0 */
    ubiS16 wHorizontalAxis; /* +0xc */
    ubiS16 wVerticalAxis; /* +0xe */
    MTH_tdxReal xAnalogForce; /* +0x10 */
    MTH_tdxReal xTrueAnalogForce; /* +0x14 */
    MTH_tdxReal xRotationAngle; /* +0x18 */
    ubiS32 lSector; /* +0x1c */
} IPT_tdstPadReadingOutput;

/* template @0x15554, taille 84 */
typedef struct MAT_tdstTransformation {
    ubiU32 /*23*/ eType; /* +0x0 */
    MTH4D_tdstMatrix stTransformMatrix; /* +0x4 */
    MTH4D_tdstVector stScaleVector; /* +0x44 */
} MAT_tdstTransformation;

/* template @0x15598, taille 16 */
typedef struct MOR_tdstMorphVector {
    ubiS16 xVertexIndex; /* +0x0 */
    MTH3D_tdstVector stDeformationVector; /* +0x4 */
} MOR_tdstMorphVector;

/* template @0x155c0, taille 28 */
typedef struct MTH_tdstMove {
    MTH3D_tdstVector m_stLinear; /* +0x0 */
    MTH_tdstRotation m_stAngular; /* +0xc */
} MTH_tdstMove;

/* template @0x155f0, taille 16 */
typedef struct MTH_tdstRotation {
    MTH_tdxReal m_xAngle; /* +0x0 */
    MTH3D_tdstVector m_stAxis; /* +0x4 */
} MTH_tdstRotation;

/* template @0x15620, taille 8 */
typedef struct MTH2D_tdstVector {
    MTH_tdxReal xX; /* +0x0 */
    MTH_tdxReal xY; /* +0x4 */
} MTH2D_tdstVector;

/* template @0x15650, taille 36 */
typedef struct MTH3D_tdstMatrix {
    MTH3D_tdstVector stCol_0; /* +0x0 */
    MTH3D_tdstVector stCol_1; /* +0xc */
    MTH3D_tdstVector stCol_2; /* +0x18 */
} MTH3D_tdstMatrix;

/* template @0x15690, taille 12 */
typedef struct MTH3D_tdstVector {
    MTH_tdxReal xX; /* +0x0 */
    MTH_tdxReal xY; /* +0x4 */
    MTH_tdxReal xZ; /* +0x8 */
} MTH3D_tdstVector;

/* template @0x156d0, taille 64 */
typedef struct MTH4D_tdstMatrix {
    MTH4D_tdstVector stCol_0; /* +0x0 */
    MTH4D_tdstVector stCol_1; /* +0x10 */
    MTH4D_tdstVector stCol_2; /* +0x20 */
    MTH4D_tdstVector stCol_3; /* +0x30 */
} MTH4D_tdstMatrix;

/* template @0x15720, taille 16 */
typedef struct MTH4D_tdstVector {
    MTH_tdxReal xX; /* +0x0 */
    MTH_tdxReal xY; /* +0x4 */
    MTH_tdxReal xZ; /* +0x8 */
    MTH_tdxReal xW; /* +0xc */
} MTH4D_tdstVector;

/* template @0x15770, taille 20 */
typedef struct SCT_tdstListOfSoundEvent {
    HIE_tdxHandleToSuperObject hPointerOfSectorSO; /* +0x0 */
    /* kUserBreak "Don't know how to swap this union" */
    ubiU8 uSoundEvent[4]; /* +0x4 */
    SCT_tdstListOfSoundEvent* hNextBrother; /* +0x8 */
    void* hPrevBrother; /* +0xc */
    void* hFather; /* +0x10 */
} SCT_tdstListOfSoundEvent;

/* template @0x157d0, taille 16 */
typedef struct SECT_tdstListOfDNMLights {
    void* hDNMLights; /* +0x0 */
    SECT_tdstListOfDNMLights* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} SECT_tdstListOfDNMLights;

/* template @0x15814, taille 16 */
typedef struct SECT_tdstListOfSOSectorsInActivityInteraction {
    HIE_tdxHandleToSuperObject hPointerOfSectorSO; /* +0x0 */
    SECT_tdstListOfSOSectorsInActivityInteraction* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} SECT_tdstListOfSOSectorsInActivityInteraction;

/* template @0x1585c, taille 16 */
typedef struct SECT_tdstListOfSOSectorsInCollisionInteraction {
    HIE_tdxHandleToSuperObject hPointerOfSectorSO; /* +0x0 */
    SECT_tdstListOfSOSectorsInCollisionInteraction* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} SECT_tdstListOfSOSectorsInCollisionInteraction;

/* template @0x158a4, taille 20 */
typedef struct SECT_tdstListOfSOSectorsInGraphicInteraction {
    ubiS16 wLevelOfDetail; /* +0x0 */
    ubiU8 cDisplayMode; /* +0x2 */
    HIE_tdxHandleToSuperObject hPointerOfSectorSO; /* +0x4 */
    SECT_tdstListOfSOSectorsInGraphicInteraction* hNextBrother; /* +0x8 */
    void* hPrevBrother; /* +0xc */
    void* hFather; /* +0x10 */
} SECT_tdstListOfSOSectorsInGraphicInteraction;

/* template @0x15908, taille 20 */
typedef struct SECT_tdstListOfSOSectorsInSoundInteraction {
    HIE_tdxHandleToSuperObject hPointerOfSectorSO; /* +0x0 */
    ubiS32 lVolume; /* +0x4 */
    SECT_tdstListOfSOSectorsInSoundInteraction* hNextBrother; /* +0x8 */
    void* hPrevBrother; /* +0xc */
    void* hFather; /* +0x10 */
} SECT_tdstListOfSOSectorsInSoundInteraction;

/* template @0x15960, taille 16 */
typedef struct SECT_tdstListOfStaticLights {
    void* hStaticLights; /* +0x0 */
    SECT_tdstListOfStaticLights* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} SECT_tdstListOfStaticLights;

/* template @0x159a8, taille 116 */
typedef struct SECT_tdstSector {
    struct_SECT_tdstListOfSOCharacters_* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
    void* stListOfStaticLights; /* +0xc */
    SECT_tdstListOfDNMLights* hFirstElement; /* +0x10 */
    void* hLastElement; /* +0x14 */
    ubiS32 lNumberOfElements; /* +0x18 */
    void* stListOfSectorsInGraphicInteraction; /* +0x1c */
    void* stListOfSectorsInCollisionInteraction; /* +0x20 */
    void* stListOfSectorsInActivityInteraction; /* +0x24 */
    void* stListOfSectorsInSoundInteraction; /* +0x28 */
    void* stListOfSoundEvent; /* +0x2c */
    MTH3D_tdstVector stMinMaxPoints[2]; /* +0x30 */
    MTH_tdxReal xZFar; /* +0x48 */
    ubiU8 xVirtual; /* +0x4c */
    ubiU8 cCameraType; /* +0x4d */
    ubiU8 cCounter; /* +0x4e */
    ubiU8 cPriority; /* +0x4f */
    void* pSkyVisualMaterial; /* +0x50 */
    ubiU8 FogIntensity; /* +0x54 */
    HIE_tdxHandleToSuperObject h_PreviousSectorInList; /* +0x58 */
    HIE_tdxHandleToSuperObject h_NextSectorInList; /* +0x5c */
    ubiS32 lModifierMulIntensity; /* +0x60 */
    ubiS32 lModifierAddIntensity; /* +0x64 */
    ubiU8 cCurrentActivity; /* +0x68 */
    ubiU8 cWantedActivity; /* +0x69 */
    ubiU8 ucInList; /* +0x6a */
    ubiS32 xTransition; /* +0x6c */
    /* kUserBreak "Don't know how to swap this union" */
    ubiU8 hTransitionSoundEvent[4]; /* +0x70 */
} SECT_tdstSector;

/* template @0x15b38, taille 6 */
typedef struct stKerningPair {
    ubiS16 wFirst; /* +0x0 */
    ubiS16 wSecond; /* +0x2 */
    ubiS16 wKernAmount; /* +0x4 */
} stKerningPair;

/* template @0x15b6c, taille 6 */
typedef struct struct_IPT_tdstHistoricElement_ {
    ubiU8 bf2State; /* +0x0 */
    ubiU8 bf6DeviceType; /* +0x1 */
    ubiU8 ucCounter; /* +0x2 */
    ubiS16 swDeviceValue; /* +0x4 */
} struct_IPT_tdstHistoricElement_;

/* template @0x15bac, taille 12 */
typedef struct struct_LST2_tdstAnchorToALW_tdxHandleToModelListDyn {
    tdstAlwaysModelList* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToALW_tdxHandleToModelListDyn;

/* template @0x15be0, taille 12 */
typedef struct struct_LST2_tdstAnchorToCINE_tdxHandleToChannelLinkDyn {
    CINE_tdstChannelLink* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToCINE_tdxHandleToChannelLinkDyn;

/* template @0x15c14, taille 12 */
typedef struct struct_LST2_tdstAnchorToCINE_tdxHandleToCineActorDyn {
    CINE_tdstCineActor* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToCINE_tdxHandleToCineActorDyn;

/* template @0x15c48, taille 12 */
typedef struct struct_LST2_tdstAnchorToCINE_tdxHandleToCineDyn {
    CINE_tdstCine* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToCINE_tdxHandleToCineDyn;

/* template @0x15c7c, taille 12 */
typedef struct struct_LST2_tdstAnchorToDEMO_tdxHandleToDemoSOElementDyn {
    tdstDemoSOList* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToDEMO_tdxHandleToDemoSOElementDyn;

/* template @0x15cb0, taille 12 */
typedef struct struct_LST2_tdstAnchorToIPT_tdxHandleToCommandElementDyn {
    struct_IPT_tdstCommandElement_* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToIPT_tdxHandleToCommandElementDyn;

/* template @0x15ce4, taille 12 */
typedef struct struct_LST2_tdstAnchorToIPT_tdxHandleToEntryElementDyn {
    IPT_tdstEntryElement* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToIPT_tdxHandleToEntryElementDyn;

/* template @0x15d18, taille 12 */
typedef struct struct_LST2_tdstAnchorToIPT_tdxHandleToKeyWordElementDyn {
    IPT_tdstKeyWordElement* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToIPT_tdxHandleToKeyWordElementDyn;

/* template @0x15d4c, taille 12 */
typedef struct struct_LST2_tdstAnchorToMC_tdxHandleToMainCharacterNodeDyn {
    struct_tdstNodeMainCharacter_* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToMC_tdxHandleToMainCharacterNodeDyn;

/* template @0x15d80, taille 12 */
typedef struct struct_LST2_tdstAnchorToSCT_tdxHandleOfLstSoundEventDyn {
    SCT_tdstListOfSoundEvent* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSCT_tdxHandleOfLstSoundEventDyn;

/* template @0x15db4, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstActivityInteractionDyn {
    SECT_tdstListOfSOSectorsInActivityInteraction* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstActivityInteractionDyn;

/* template @0x15de8, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstCharacterDyn {
    struct_SECT_tdstListOfSOCharacters_* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstCharacterDyn;

/* template @0x15e1c, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstCollisionInteractionDyn {
    SECT_tdstListOfSOSectorsInCollisionInteraction* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstCollisionInteractionDyn;

/* template @0x15e50, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstDNMLightsDyn {
    SECT_tdstListOfDNMLights* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstDNMLightsDyn;

/* template @0x15e84, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstGraphicInteractionDyn {
    SECT_tdstListOfSOSectorsInGraphicInteraction* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstGraphicInteractionDyn;

/* template @0x15eb8, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstSoundInteractionDyn {
    SECT_tdstListOfSOSectorsInSoundInteraction* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstSoundInteractionDyn;

/* template @0x15eec, taille 12 */
typedef struct struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstStaticLightsDyn {
    SECT_tdstListOfStaticLights* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToSECT_tdxHandleOfElementLstStaticLightsDyn;

/* template @0x15f20, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdhHandleToObjectTypeElementDyn {
    tdstObjectTypeElement* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdhHandleToObjectTypeElementDyn;

/* template @0x15f54, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToAlwaysActiveCharacterNodeDyn {
    tdstAlwaysActiveCharacter* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToAlwaysActiveCharacterNodeDyn;

/* template @0x15f88, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToFamilyListDyn {
    tdstFamily* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToFamilyListDyn;

/* template @0x15fbc, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToNodeCameraDyn {
    tdstNodeCamera* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToNodeCameraDyn;

/* template @0x15ff0, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToObjectsTablesListDyn {
    tdstObjectsTablesList* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToObjectsTablesListDyn;

/* template @0x16024, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToProhibitDyn {
    tdstProhibit* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToProhibitDyn;

/* template @0x16058, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToStateDyn {
    tdstState* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToStateDyn;

/* template @0x16090, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToSubAnimDyn {
    tdstSubAnim* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToSubAnimDyn;

/* template @0x160c8, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToSubAnimInUseDyn {
    tdstSubAnimInUse* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToSubAnimInUseDyn;

/* template @0x160fc, taille 12 */
typedef struct struct_LST2_tdstAnchorTotdxHandleToTransitionDyn {
    tdstTransition* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorTotdxHandleToTransitionDyn;

/* template @0x16130, taille 12 */
typedef struct struct_LST2_tdstAnchorToWP_tdHandleOfArcDyn {
    WP_tdstWayArc* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToWP_tdHandleOfArcDyn;

/* template @0x16164, taille 12 */
typedef struct struct_LST2_tdstAnchorToWP_tdhGraphNodeDyn {
    WP_tdstGraphNode* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToWP_tdhGraphNodeDyn;

/* template @0x16198, taille 12 */
typedef struct struct_LST2_tdstAnchorToZDX_tdxHandleToGeoZdxListDyn {
    tdstCollideZdxList* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToZDX_tdxHandleToGeoZdxListDyn;

/* template @0x161d0, taille 12 */
typedef struct struct_LST2_tdstAnchorToZDX_tdxHandleToZdxIndexListDyn {
    tdstZdxIndexList* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToZDX_tdxHandleToZdxIndexListDyn;

/* template @0x16208, taille 12 */
typedef struct struct_LST2_tdstAnchorToZDX_tdxHandleToZoneSetEncapsulationDyn {
    tdstZoneSetEncapsulation* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} struct_LST2_tdstAnchorToZDX_tdxHandleToZoneSetEncapsulationDyn;

/* template @0x16240, taille 220 */
typedef struct struct_RND_tdstRandom_ {
    ubiU32 ulSizeOfTable; /* +0x0 */
    ubiU32 a_ulIndex[50]; /* +0x4 */
    ubiU32 hLastUsedIndex; /* +0xcc */
    ubiU32 ulMaxValueInTable; /* +0xd0 */
    MTH_tdxReal xInverseMaxValueInTable; /* +0xd4 */
    ubiU32* p_ulTable; /* nombre : {"field_offset": 0, "size": 4, "signed": false, "base": "parent"} */ /* +0xd8 */
} struct_RND_tdstRandom_;

/* template @0x162b0, taille 16 */
typedef struct struct_SECT_tdstListOfSOCharacters_ {
    HIE_tdxHandleToSuperObject hPointerOfCharacter; /* +0x0 */
    struct_SECT_tdstListOfSOCharacters_* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} struct_SECT_tdstListOfSOCharacters_;

/* template @0x162f8, taille 12 */
typedef struct struct_tdstBrain_ {
    AI_tdstMind* p_stMind; /* +0x0 */
    GMT_tdstGameMaterial* hLastCollidedGoThroughMaterial; /* +0x4 */
    ubiU8 bWarnMechanicsFlag; /* +0x8 */
    ubiU8 bActiveDuringTransition; /* +0x9 */
} struct_tdstBrain_;

/* template @0x16340, taille 600 */
typedef struct struct_tdstCineinfo_ {
    void* hInit; /* +0x0 */
    void* hCurrent; /* +0x4 */
    void* hVisibility; /* +0x8 */
    void* hWork; /* +0xc */
    MTH3D_tdstVector stLastFailedOrigin; /* +0x10 */
    MTH3D_tdstVector stLastFailedWanted; /* +0x1c */
    MTH3D_tdstVector stForceTarget; /* +0x28 */
    MTH3D_tdstVector stForcePosition; /* +0x34 */
    MTH3D_tdstVector stForceRefAxisY; /* +0x40 */
    MTH3D_tdstVector stForceRefAxisZ; /* +0x4c */
    MTH_tdxReal xApexRatio; /* +0x58 */
    MTH_tdxReal xLastDeltaCut; /* +0x5c */
    ubiU32 /*23*/ eState; /* +0x60 */
    MTH_tdxReal xCounter1; /* +0x64 */
    MTH_tdxReal xCounter2; /* +0x68 */
    MTH_tdxReal xCounter3; /* +0x6c */
    MTH_tdxReal xCounter4; /* +0x70 */
    ubiU8 ucVolIAFlags; /* +0x74 */
    ubiU8 ucPerIAFlags; /* +0x75 */
    ubiU8 cLastCutAngleSens; /* +0x76 */
    tdstAveragePosition AveragePosition; /* +0x78 */
    tdstSightAxisSystem stSightAxisSystem; /* +0x158 */
    ubiU8 bCanDoBestPos; /* +0x17c */
    tdstTransparentSuperObjectForCamera a10_stTransparentSuperObjectForCamera[10]; /* +0x180 */
    ubiS16 xNumberOfTransparentSuperObjectForCamera; /* +0x248 */
    float fTransparency; /* +0x24c */
    float fTransparencySpeed; /* +0x250 */
    ubiU8 ucTransparencyFlag; /* +0x254 */
    ubiU8 bCameraIsMirrored; /* +0x255 */
    ubiU8 bLightComputation; /* +0x256 */
} struct_tdstCineinfo_;

/* template @0x16500, taille 12 */
typedef struct struct_tdstDynam_ {
    DNM_stDynamics* p_stDynamics; /* +0x0 */
    void* p_stParsingDatas; /* +0x4 */
    ubiU32 /*23*/ eUsedMechanics; /* +0x8 */
} struct_tdstDynam_;

/* template @0x16538, taille 124 */
typedef struct struct_tdstInternalStructurCineinfo_ {
    MTH3D_tdstVector stShiftTarget; /* +0x0 */
    MTH3D_tdstVector stShiftPos; /* +0xc */
    MTH_tdxReal xDistMin; /* +0x18 */
    MTH_tdxReal xDistMax; /* +0x1c */
    MTH_tdxReal xBoundDistMin; /* +0x20 */
    MTH_tdxReal xBoundDistMax; /* +0x24 */
    MTH_tdxReal xAngleAlpha; /* +0x28 */
    MTH_tdxReal xAngleShiftAlpha; /* +0x2c */
    MTH_tdxReal xAngleTheta; /* +0x30 */
    MTH_tdxReal xAngleShiftTheta; /* +0x34 */
    MTH_tdxReal xLinearSpeed; /* +0x38 */
    MTH_tdxReal xLinearIncreaseSpeed; /* +0x3c */
    MTH_tdxReal xLinearDecreaseSpeed; /* +0x40 */
    MTH_tdxReal xAngularSpeed; /* +0x44 */
    MTH_tdxReal xAngularIncreaseSpeed; /* +0x48 */
    MTH_tdxReal xAngularDecreaseSpeed; /* +0x4c */
    MTH_tdxReal xTargetSpeed; /* +0x50 */
    MTH_tdxReal xTargetIncreaseSpeed; /* +0x54 */
    MTH_tdxReal xTargetDecreaseSpeed; /* +0x58 */
    MTH_tdxReal xFocal; /* +0x5c */
    MTH_tdxReal xZMin; /* +0x60 */
    MTH_tdxReal xZMax; /* +0x64 */
    HIE_tdxHandleToSuperObject hSuperObjectTargeted; /* +0x68 */
    HIE_tdxHandleToSuperObject hSecondSuperObjectTargeted; /* +0x6c */
    ubiU16 uwDNMFlags; /* +0x70 */
    ubiU16 uwIAFlags; /* +0x72 */
    ubiU32 /*23*/ eTypeOfViewport; /* +0x74 */
    ubiU8 cChannel; /* +0x78 */
    ubiU8 bIsActive; /* +0x79 */
    ubiU8 bDebugCamera; /* +0x7a */
} struct_tdstInternalStructurCineinfo_;

/* template @0x16710, taille 8 */
typedef struct struct_tdstMicro_ {
    MAT_tdstTransformation* hMicroMatrix; /* +0x0 */
    ubiU8 bIsActive; /* +0x4 */
} struct_tdstMicro_;

/* template @0x16740, taille 64 */
typedef struct struct_tdstMSLight_ {
    ubiU8 bLocalLight; /* +0x0 */
    ubiU8 bOnlyLocalLight; /* +0x1 */
    ubiU8 bGiroPhare; /* +0x2 */
    ubiU8 bPulsing; /* +0x3 */
    MTH3D_tdstVector stOffsetVect; /* +0x4 */
    MTH3D_tdstVector stAngle; /* +0x10 */
    MTH_tdxReal xStepGiro; /* +0x1c */
    MTH_tdxReal xStepPulse; /* +0x20 */
    MTH_tdxReal xMaxRangePulse; /* +0x24 */
    MTH_tdxReal xGiroAngle; /* +0x28 */
    GLI_tdstLight* p_stLight; /* +0x2c */
    GEO_tdstGeometricObject* p_stVisuLight; /* +0x30 */
    SECT_tdstListOfDNMLights* hLightInSector; /* +0x34 */
    ubiU8 ucNbRLIUse; /* +0x38 */
    ubiU8 ucFirstRLI; /* +0x39 */
    ubiU8 ucSecondRLI; /* +0x3a */
    MTH_tdxReal ucBlendPercent; /* +0x3c */
} struct_tdstMSLight_;

/* template @0x16844, taille 16 */
typedef struct struct_tdstMSSound_ {
    RollOffParam stRollOff; /* +0x0 */
    HIE_tdxHandleToSuperObject hMechaCharacter; /* +0xc */
} struct_tdstMSSound_;

/* template @0x16874, taille 12 */
typedef struct struct_tdstMSWay_ {
    WP_tdstGraph* m_hPath; /* +0x0 */
    ubiS32 m_lIndex; /* +0x4 */
    ubiU8 m_bIsCircular; /* +0x8 */
} struct_tdstMSWay_;

/* template @0x168ac, taille 20 */
typedef struct struct_tdstNodeMainCharacter_ {
    void* hNewCharacterForTheNextFrame; /* +0x0 */
    void* hCharacter; /* +0x4 */
    struct_tdstNodeMainCharacter_* hNextBrother; /* +0x8 */
    void* hPrevBrother; /* +0xc */
    void* hFather; /* +0x10 */
} struct_tdstNodeMainCharacter_;

/* template @0x168fc, taille 24 */
typedef struct struct_tdstSectInfo_ {
    HIE_tdxHandleToSuperObject hCurrentSector; /* +0x0 */
    struct_SECT_tdstListOfSOCharacters_* hNodeInSector; /* +0x4 */
    MTH3D_tdstVector stPreviousPosition; /* +0x8 */
    HIE_tdxHandleToSuperObject hSectorSynchroCharacter; /* +0x14 */
} struct_tdstSectInfo_;

/* template @0x16950, taille 100 */
typedef struct struct_tdstStandardGame_ {
    ubiS32 otObjectFamilyType; /* +0x0 */
    ubiS32 otObjectModelType; /* +0x4 */
    ubiS32 otObjectPersonalType; /* +0x8 */
    HIE_tdstSuperObject* h_SuperObject; /* +0xc */
    ubiU8 eInitFlagWhenOutOfZone; /* +0x10 */
    ubiU8 eInitFlagWhenDeadOrTaken; /* +0x11 */
    ubiU32 ulLastTrame; /* +0x14 */
    ubiU32 ubf32Capabilities; /* +0x18 */
    ubiU8 ucTractionFactor; /* +0x1c */
    ubiU8 ucHitPoints; /* +0x1d */
    ubiU8 ucHitPointsMax; /* +0x1e */
    ubiU8 ucHitPointsMaxMax; /* +0x1f */
    ubiU32 ulCustomBits; /* +0x20 */
    ubiU32 ulAICustomBits; /* +0x24 */
    ubiU8 ucPlatFormType; /* +0x28 */
    ubiU8 ucMiscFlags; /* +0x29 */
    ubiU8 ucTransparencyZoneMin; /* +0x2a */
    ubiU8 ucTransparencyZoneMax; /* +0x2b */
    ubiU32 ulSaveCustomBits; /* +0x2c */
    ubiU32 ulSaveAICustomBits; /* +0x30 */
    ubiU8 ucSaveHitPoints; /* +0x34 */
    ubiU8 ucSaveHitPointsMax; /* +0x35 */
    ubiU8 ucSaveMiscFlags; /* +0x36 */
    ubiU8 ucTooFarLimit; /* +0x37 */
    ubiU8 ucImportance; /* +0x38 */
    ubiU8 ucOptional; /* +0x39 */
    MTH_tdxReal a_xCustomFloats[2]; /* +0x3c */
    ubiU32 a_lCustomLongs[2]; /* +0x44 */
    MTH3D_tdstVector a_stCustomVectors[2]; /* +0x4c */
} struct_tdstStandardGame_;

/* template @0x16ad4, taille 20 */
typedef struct tdstTransparentSuperObjectForCamera {
    HIE_tdxHandleToSuperObject hSuperObject; /* +0x0 */
    ubiS32 lInitialDrawMask; /* +0x4 */
    float fInitialTransparenceLevel; /* +0x8 */
    float fCurrentTransparencyLevel; /* +0xc */
    ubiU8 bIncrease; /* +0x10 */
} tdstTransparentSuperObjectForCamera;

/* template @0x16b28, taille 428 */
typedef struct tdst3dData {
    tdstState* h_InitialState; /* +0x0 */
    void* h_CurrentState; /* +0x4 */
    void* h_FirstStateOfAction; /* +0x8 */
    tdstObjectsTablesList* h_InitialObjectsTable; /* +0xc */
    void* h_CurrentObjectsTable; /* +0x10 */
    void* h_Family; /* +0x14 */
    MAT_tdstTransformation stGLIObjectMatrix; /* +0x18 */
    MAT_tdstTransformation* p_stGLIObjectAbsoluteMatrix; /* +0x6c */
    MTH_tdxReal xCurrentFrame; /* +0x70 */
    ubiU8 ucRepeatAnimation; /* +0x74 */
    ubiU8 ucNextEvent; /* +0x75 */
    void* d_ucEventActivation; /* +0x78 */
    tdstCouple* p_stCurrentHieCouples; /* +0x7c */
    ubiU16 wCurrentHieNbCouples; /* +0x80 */
    ubiU16 wSizeOfArrayOfElts3d; /* +0x82 */
    tdstState* h_StateInLastFrame; /* +0x84 */
    tdstState* h_WantedState; /* +0x88 */
    MTH_tdxReal xForcedFrame; /* +0x8c */
    ubiU8 ucFlagEndState; /* +0x90 */
    ubiU8 ucFlagEndOfAnim; /* +0x91 */
    tdstAChannel* hArrayOfChannels; /* nombre : {"field_offset": 4, "size": 4, "signed": false, "base": "structure"} */ /* +0x94 */
    ubiU32 ulNumberOfChannels; /* +0x98 */
    void* hFirstActiveChannel; /* +0x9c */
    tdstFrame3d stFrame3d; /* +0xa0 */
    void* hMorphChannelList; /* +0xc4 */
    ubiU32 ulStartTime; /* +0xc8 */
    ubiU32 ulTimeDelay; /* +0xcc */
    ubiU32 ulTimePreviousFrame; /* +0xd0 */
    MTH_tdxReal xLastFrame; /* +0xd4 */
    ubiU8 bStateJustModified; /* +0xd8 */
    ubiU8 bSkipCurrentFrame; /* +0xd9 */
    void* p_stShadowVisualMaterial; /* +0xdc */
    void* p_stShadowTexture; /* +0xe0 */
    MTH_tdxReal xShadowScaleX; /* +0xe4 */
    MTH_tdxReal xShadowScaleY; /* +0xe8 */
    ubiS16 xShadowQuality; /* +0xec */
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0xee */
    ubiU8 ucFrameRate; /* +0xf0 */
    ubiU8 ucFlagModifState; /* +0xf1 */
    ubiS32 lDrawMaskInit; /* +0xf4 */
    ubiS32 lDrawMask; /* +0xf8 */
    ubiS32 lLastComputeFrame; /* +0xfc */
    MAT_tdstTransformation stLastEventGlobalPosition; /* +0x100 */
    ubiU8 bAnimMatrixChanged; /* +0x154 */
    ubiU8 ucUserEventFlags; /* +0x155 */
    ubiU8 ucBrainComputationFrequency; /* +0x156 */
    ubiU8 cBrainCounter; /* +0x157 */
    ubiU16 uwBrainMainCounter; /* +0x158 */
    ubiU8 ucTransparency; /* +0x15a */
    ubiU8 bDiscreetSpeed; /* +0x15b */
    MTH3D_tdstVector stLightDirForDynamicShadow; /* +0x15c */
    ubiU8 ucIsShadowClosed; /* +0x168 */
    ubiU8 ucShadowRecLevel; /* +0x169 */
    ubiU8 ucLightComputationFrequency; /* +0x16a */
    ubiU8 cLightCounter; /* +0x16b */
    MTH3D_tdstVector stSHWDeformationVector; /* +0x16c */
    MTH_tdxReal xSHWHeight; /* +0x178 */
    float xDistNoInterpol; /* +0x17c */
    float xDistNoMorphing; /* +0x180 */
    float xDistNoDEnv; /* +0x184 */
    void* hForSubAnimInUseArray; /* +0x188 */
    CINE_tdstCineActor* h_CurrentCineActor; /* +0x18c */
    GLI_tdstMaterial* hSkinMaterial; /* +0x190 */
    ubiS32 NbSkinMaterials; /* +0x1a0 */
    ubiU16 xSkinIndex[4]; /* +0x1a4 */
} tdst3dData;

/* template @0x16eb0, taille 4 */
typedef struct RGBAStruct {
    ubiS32 Color; /* +0x0 */
} RGBAStruct;

/* template @0x16ecc, taille 120 */
typedef struct tduGetSetParam {
    MTH_tdxReal xValue; /* +0x0 */
    ubiS32 lValue; /* +0x4 */
    ubiU32 ulValue; /* +0x8 */
    ubiS16 wValue; /* +0xc */
    ubiU16 uwValue; /* +0xe */
    ubiU8 cValue; /* +0x10 */
    ubiU8 ucValue; /* +0x11 */
    ubiU8 bf7Value-bf1Value; /* +0x12 */
    RGBAStruct ColorValue; /* +0x14 */
    void* szString; /* +0x18 */
    void* p_stEngObjValue; /* +0x1c */
    void* tdxstHandleToState; /* +0x20 */
    void* hSuperObject; /* +0x24 */
    void* hSOLinks; /* +0x28 */
    void* m_hWayPoint; /* +0x2c */
    ubiU16 xMask; /* +0x30 */
    void* hLipsSynchro; /* +0x34 */
    void* hObjectTable; /* +0x38 */
    void* hFamily; /* +0x3c */
    void* pSoundEvent; /* +0x40 */
    void* pComport; /* +0x44 */
    void* hText; /* +0x48 */
    void* hParticleGenerator; /* +0x4c */
    void* hGameMaterial; /* +0x50 */
    void* hVisualMaterial; /* +0x54 */
    void* p_stModel; /* +0x58 */
    MTH3D_tdstVector stVectorValue; /* +0x5c */
    void* p_stLight; /* +0x68 */
    void* hGraph; /* +0x6c */
    void* p_stMacro; /* +0x70 */
    void* p_stCine; /* +0x74 */
} tduGetSetParam;

/* template @0x17060, taille 960 */
typedef struct tdstActionParam {
    tduGetSetParam a_uParam[8]; /* +0x0 */
} tdstActionParam;

/* template @0x17088, taille 968 */
typedef struct tdstActionTableEntry {
    tdstActionParam stActionParam; /* +0x0 */
    void* p_stNode; /* +0x3c0 */
    ubiU8 bUsed; /* +0x3c4 */
    ubiU8 ucNumRule; /* +0x3c5 */
    ubiU8 bUseDefaultActionReturn; /* +0x3c6 */
    ubiU8 ucNewActionReturn; /* +0x3c7 */
} tdstActionTableEntry;

/* template @0x170e0, taille 28 */
typedef struct tdstAlways {
    ubiU32 ulMaxNumberOfAlways; /* +0x0 */
    tdstAlwaysModelList* hFirstElement; /* +0x4 */
    void* hLastElement; /* +0x8 */
    ubiS32 lNumberOfElements; /* +0xc */
    HIE_tdxHandleToSuperObject d_stAlwaysSuperObject; /* +0x10 */
    void* d_stAlwaysEngineObjectInit; /* +0x14 */
    HIE_tdxHandleToSuperObject* d_hAlwaysGenerator; /* +0x18 */
} tdstAlways;

/* template @0x1714c, taille 20 */
typedef struct tdstAlwaysActiveCharacter {
    tdstAlwaysActiveCharacter* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* hAlwActSuperObject; /* +0xc */
    ubiU8 bDynamicAlwaysActive; /* +0x10 */
} tdstAlwaysActiveCharacter;

/* template @0x1719c, taille 20 */
typedef struct tdstAlwaysModelList {
    tdstAlwaysModelList* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    ubiS32 otObjectModelType; /* +0xc */
    void* p_stAlwaysObject; /* +0x10 */
} tdstAlwaysModelList;

/* template @0x171f0, taille 224 */
typedef struct tdstAveragePosition {
    MTH3D_tdstVector a_CheckedSpeed[8]; /* +0x0 */
    MTH3D_tdstVector a_CheckedPos[8]; /* +0x60 */
    MTH_tdxReal a_CheckedTime[8]; /* +0xc0 */
} tdstAveragePosition;

/* template @0x17240, taille 4 */
typedef struct FON_tdxHandleOfText {
    ubiU32 value; /* +0x0 */
} FON_tdxHandleOfText;

/* template @0x1725c, taille 4 */
typedef struct tdstBinarizedDataForMenu {
    FON_tdxHandleOfText hText; /* +0x0 */
} tdstBinarizedDataForMenu;

/* template @0x17278, taille 16 */
typedef struct tdstCollideZdxList {
    tdstCollideZdxList* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* hGeoObj; /* +0xc */
} tdstCollideZdxList;

/* template @0x172bc, taille 4 */
typedef struct tdstCouple {
    ubiU16 wChild; /* +0x0 */
    ubiU16 wFather; /* +0x2 */
} tdstCouple;

/* template @0x172e4, taille 14 */
typedef struct tdstDefCharacter {
    ubiU16 uwX; /* +0x0 */
    ubiU16 uwY; /* +0x2 */
    ubiU16 uwH; /* +0x4 */
    ubiU16 uwW; /* +0x6 */
    ubiU16 uwXBlackBox; /* +0x8 */
    ubiS16 wYBaseLine; /* +0xa */
    ubiU8 ucRefToFontBitmap; /* +0xc */
    ubiU8 ucDef; /* +0xd */
} tdstDefCharacter;

/* template @0x17358, taille 42 */
typedef struct tdstDemoCompressedTransform {
    ubiU16 uwType; /* +0x0 */
    ubiU16 a_sCoef[20]; /* +0x2 */
} tdstDemoCompressedTransform;

/* template @0x17388, taille 80 */
typedef struct tdstDemoSOList {
    tdstDemoSOList* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* hCharacterSupObject; /* +0xc */
    ubiU8 ucReInit; /* +0x10 */
    ubiU8 ucDeltaCounter; /* +0x11 */
    MTH3D_tdstVector _stTrs; /* +0x14 */
    tdstDemoCompressedTransform stCompressedTransform; /* +0x20 */
    ubiS16 wStateNumber; /* +0x4a */
    ubiU16 uwCurrentFrame; /* +0x4c */
    ubiU8 ucActivate; /* +0x4e */
    ubiU8 ucTransparence; /* +0x4f */
} tdstDemoSOList;

/* template @0x17438, taille 12 */
typedef struct tdstDsgMem {
    void* p_p_stDsgVar; /* +0x0 */
    void* p_cDsgMemBufferInit; /* +0x4 */
    void* p_cDsgMemBuffer; /* +0x8 */
} tdstDsgMem;

/* template @0x17470, taille 16 */
typedef struct tdstDsgVar {
    void* p_cDsgMemDefaultInit; /* +0x0 */
    tdstDsgVarInfo* p_stDsgVarInfo; /* nombre : {"field_offset": 8, "size": 1, "signed": false, "base": "structure"} */ /* +0x4 */
    ubiU32 ulSize; /* +0x8 */
    ubiU8 ucNbDsgVar; /* +0xc */
} tdstDsgVar;

/* template @0x174c4, taille 16 */
typedef struct tdstDsgVarInfo {
    ubiU32 ulOffsetInDsgMem; /* +0x0 */
    ubiU32 /*23*/ eDsgVarTypeId; /* +0x4 */
    ubiU16 eSaveType; /* +0x8 */
    ubiU32 /*23*/ eInitType; /* +0xc */
} tdstDsgVarInfo;

/* template @0x1750c, taille 80 */
typedef struct tdstFamily {
    tdstFamily* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    ubiS32 otObjectFamilyType; /* +0xc */
    struct_LST2_tdstAnchorTotdxHandleToStateDyn hForStateArray; /* +0x10 */
    struct_LST2_tdstAnchorTotdxHandleToSubAnimDyn hForSubAnimArray; /* +0x1c */
    void* h_DefaultObjectsTable; /* +0x28 */
    void* listStructAlreadySwapped[3]; /* +0x2c */
    void* hBoundingSphere; /* +0x38 */
    tdstLipsSynchValue* ax_stLipsSynchValues; /* +0x3c */
    ubiU32 ulNumberLipSynchValues; /* +0x40 */
    ubiU32 ulLipsChannel; /* +0x44 */
    ubiU32 ulNumberOfChannels; /* +0x48 */
    ubiU8 ucPriority; /* +0x4c */
    ubiU8 ucOptimized; /* +0x4d */
    ubiU8 ucStorageBank; /* +0x4e */
    ubiU8 ucProperties; /* +0x4f */
} tdstFamily;

/* template @0x17600, taille 4786 */
typedef struct tdstFont {
    tdstDefCharacter TabOfCharacter[256]; /* +0x0 */
    stKerningPair TabOfKerningPairsNotNull[200]; /* +0xe00 */
    ubiU16 uwNbKerning; /* +0x12b0 */
} tdstFont;

/* template @0x17640, taille 36 */
typedef struct tdstFrame3d {
    void* p_stArrayOfElts3d; /* +0x0 */
    void* p_stAngularSpeedMatrix; /* +0x4 */
    void* p_stLinearSpeedVector; /* +0x8 */
    tdstPLA_Hierarchy stHierarchy; /* +0xc */
    tdstPLA_Deformation stDeformation; /* +0x14 */
    void* p_stAnim; /* +0x1c */
    ubiU16 uwFrameNumber; /* +0x20 */
    ubiU8 ucMatrixUpdated; /* +0x22 */
    ubiU8 ucCacheEntry; /* +0x23 */
} tdstFrame3d;

/* template @0x176c4, taille 24 */
typedef struct tdstIntelligence {
    void* p_p_stScriptAI; /* +0x0 */
    void* p_stCurrentSchedule; /* +0x4 */
    void* p_stCurrentComport; /* +0x8 */
    void* p_stPrevComport; /* +0xc */
    void* p_stActionTable; /* +0x10 */
    void* ulNoComportInit; /* +0x14 */
} tdstIntelligence;

/* template @0x17720, taille 8 */
typedef struct tdstLanguage {
    void* **d_pTextsArray; /* +0x0 */
    ubiU16 uwMaxNumberOfTexts; /* +0x4 */
    ubiU16 uwNumberOfTexts; /* +0x6 */
} tdstLanguage;

/* template @0x17758, taille 16 */
typedef struct tdstLipsSynchValue {
    ubiU8 cCode; /* +0x0 */
    MTH_tdxReal xX; /* +0x4 */
    MTH_tdxReal xY; /* +0x8 */
    MTH_tdxReal xZ; /* +0xc */
} tdstLipsSynchValue;

/* template @0x177a8, taille 8 */
typedef struct tdstListOfMacro {
    tdstMacro* p_stMacro; /* nombre : {"field_offset": 4, "size": 1, "signed": false, "base": "structure"} */ /* +0x0 */
    ubiU8 ucNbMacro; /* +0x4 */
} tdstListOfMacro;

/* template @0x177e8, taille 124 */
typedef struct tdstMACDPID {
    MTH_tdxReal m_xData0; /* +0x0 */
    MTH3D_tdstVector m_stData1; /* +0x4 */
    MTH3D_tdstVector m_stData2; /* +0x10 */
    MTH3D_tdstVector m_stData3; /* +0x1c */
    MTH_tdxReal m_xData3; /* +0x28 */
    MTH_tdxReal m_xData4; /* +0x2c */
    MTH_tdxReal m_xData5; /* +0x30 */
    MTH_tdxReal m_xAngle; /* +0x34 */
    MTH3D_tdstVector m_stAxis; /* +0x38 */
    MTH_tdxReal m_xAngle; /* +0x44 */
    MTH3D_tdstVector m_stAxis; /* +0x48 */
    ubiU8 m_cData8; /* +0x54 */
    ubiU16 m_uwData9; /* +0x56 */
    MTH3D_tdstVector m_stData10; /* +0x58 */
    MTH_tdxReal m_xData11; /* +0x64 */
    MTH3D_tdstVector m_stData12; /* +0x68 */
    MTH_tdxReal m_xData13; /* +0x74 */
    ubiU8 m_bData14; /* +0x78 */
} tdstMACDPID;

/* template @0x1790c, taille 8 */
typedef struct tdstMacro {
    void* p_stInitTree; /* +0x0 */
    void* p_stCurrentTree; /* +0x4 */
} tdstMacro;

/* template @0x17934, taille 16 */
typedef struct tdstNodeCamera {
    HIE_tdxHandleToSuperObject p_stSuperObjectCamera; /* +0x0 */
    tdstNodeCamera* hNextBrother; /* +0x4 */
    void* hPrevBrother; /* +0x8 */
    void* hFather; /* +0xc */
} tdstNodeCamera;

/* template @0x1797c, taille 20 */
typedef struct tdstObjectsTableElement {
    MTH3D_tdstVector* p_stCustomZoom; /* +0x0 */
    void* h_Target; /* +0x4 */
    ubiU32 uwChannelNumber; /* +0x8 */
    ubiU16 wTypeOfTarget; /* +0xc */
    ubiU8 ucPhoneme; /* +0xe */
    ubiU8 ucIntensity; /* +0xf */
    ubiU8 ucExpression; /* +0x10 */
} tdstObjectsTableElement;

/* template @0x179e0, taille 24 */
typedef struct tdstObjectsTablesList {
    tdstObjectsTablesList* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* d_stObjectsTable; /* +0xc */
    void* d_stInitObjectsTable; /* +0x10 */
    ubiU16 wNumberOfElement; /* +0x14 */
    ubiU16 wZDxUsed; /* +0x16 */
} tdstObjectsTablesList;

/* template @0x17a48, taille 36 */
typedef struct tdstObjectType {
    tdstObjectTypeElement* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
    tdstObjectTypeElement* hFirstElement; /* +0xc */
    void* hLastElement; /* +0x10 */
    ubiS32 lNumberOfElements; /* +0x14 */
    tdstObjectTypeElement* hFirstElement; /* +0x18 */
    void* hLastElement; /* +0x1c */
    ubiS32 lNumberOfElements; /* +0x20 */
} tdstObjectType;

/* template @0x17ad0, taille 20 */
typedef struct tdstObjectTypeElement {
    tdstObjectTypeElement* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* szName; /* +0xc */
    ubiU8 ucElementPriority; /* +0x10 */
    ubiU8 ucPermanentId; /* +0x11 */
} tdstObjectTypeElement;

/* template @0x17b2c, taille 8 */
typedef struct tdstPLA_Deformation {
    ubiU32 ulNbOfDeformationLinks; /* +0x0 */
    void* d_stDeformationLinks; /* +0x4 */
} tdstPLA_Deformation;

/* template @0x17b54, taille 8 */
typedef struct tdstPLA_Hierarchy {
    ubiU32 ulNbOfCouples; /* +0x0 */
    void* d_stCouples; /* +0x4 */
} tdstPLA_Hierarchy;

/* template @0x17b80, taille 16 */
typedef struct tdstProhibit {
    tdstProhibit* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* h_ProhibitedState; /* +0xc */
} tdstProhibit;

/* template @0x17bc4, taille 16 */
typedef struct tdstScriptAI {
    void* p_stComport; /* +0x0 */
    ubiU32 ulNbComport; /* +0x4 */
    void* ulNoComportInitDefault; /* +0x8 */
    ubiU8 ucActionTableNbEntry; /* +0xc */
} tdstScriptAI;

/* template @0x17c04, taille 36 */
typedef struct tdstSightAxisSystem {
    MTH3D_tdstVector SightAxis; /* +0x0 */
    MTH3D_tdstVector FirstComplementaryAxis; /* +0xc */
    MTH3D_tdstVector SecondComplementaryAxis; /* +0x18 */
} tdstSightAxisSystem;

/* template @0x17c48, taille 60 */
typedef struct tdstState {
    tdstState* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* p_stAnim; /* +0xc */
    void* listStructAlreadySwapped[3]; /* +0x10 */
    void* listStructAlreadySwapped[3]; /* +0x1c */
    void* h_NextState; /* +0x28 */
    void* h_LinkedMechanicsIdCard; /* +0x2c */
    void* szLevelList; /* +0x30 */
    void* szAnimationSectionName; /* +0x34 */
    ubiU8 ucRepeatAnimation; /* +0x38 */
    ubiU8 scSpeedAnim; /* +0x39 */
    ubiU8 ucTransitionStatusFlag; /* +0x3a */
    ubiU8 ucCustomBits; /* +0x3b */
} tdstState;

/* template @0x17d10, taille 16 */
typedef struct tdstSubAnim {
    tdstSubAnim* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* p_stSubAnim; /* +0xc */
} tdstSubAnim;

/* template @0x17d54, taille 40 */
typedef struct tdstSubAnimInUse {
    tdstSubAnimInUse* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* p_stTheSubAnim; /* +0xc */
    void* d_ucEventActivation; /* +0x10 */
    ubiU32 ulStartFrame; /* +0x14 */
    ubiU32 ulCustombit; /* +0x18 */
    ubiU32 ulLoop; /* +0x1c */
    MTH_tdxReal xFrameNumber; /* +0x20 */
    ubiU8 ucNextEvent; /* +0x24 */
    ubiU8 bStop; /* +0x25 */
    ubiU8 bMerge; /* +0x26 */
} tdstSubAnimInUse;

/* template @0x17e00, taille 112 */
typedef struct tdstSuperObjectLinks {
    void* h_SPORef; /* +0x0 */
    MAT_tdstTransformation POS_SPO_Init; /* +0x4 */
    ubiU32 ulNbLinkedObjects; /* +0x58 */
    ubiU32 ulNbLinksAllocated; /* +0x5c */
    void* LinkedObj; /* +0x60 */
    void* eTypeOfLinkedObj; /* +0x64 */
    void* POS_InitOfLinkedObj; /* +0x68 */
    void* ePersistenceOfLinkedObj; /* +0x6c */
} tdstSuperObjectLinks;

/* template @0x17e70, taille 24 */
typedef struct tdstTransition {
    tdstTransition* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* h_TargetState; /* +0xc */
    void* h_StateToGo; /* +0x10 */
    ubiU8 ucLinkingType; /* +0x14 */
} tdstTransition;

/* template @0x17ed0, taille 16 */
typedef struct tdstViewportManagement {
    void* hCamera; /* +0x0 */
    void* hTempCamera; /* +0x4 */
    GLI_tdstCamera* p_stCamera; /* +0x8 */
    ubiU8 bValid; /* +0xc */
} tdstViewportManagement;

/* template @0x17f10, taille 16 */
typedef struct tdstZdxIndexList {
    tdstZdxIndexList* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    ubiU16 uwZdxIndex; /* +0xc */
} tdstZdxIndexList;

/* template @0x17f54, taille 20 */
typedef struct tdstZoneSetEncapsulation {
    tdstZoneSetEncapsulation* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* p_stZoneSetList; /* +0xc */
    ubiU16 uwIndex; /* +0x10 */
} tdstZoneSetEncapsulation;

/* template @0x17fa8, taille 24 */
typedef struct VID_tdstGeneral {
    ubiU32 ulTrueNumberOfVideos; /* +0x0 */
    ubiU32 ulNumberOfVideos; /* +0x4 */
    ubiU32 ulNumberOfLanguages; /* +0x8 */
    VID_tdstVideoDescription* p_stVideos; /* nombre : {"field_offset": -8, "size": 4, "signed": false, "base": "structure"} */ /* +0xc */
    VID_tdstVideoLanguageDescription* a_stVideoLanguages; /* nombre : {"field_offset": -8, "size": 4, "signed": false, "base": "structure"} */ /* +0x10 */
    VID_tdstNextVideoToPlay stNextVideoToPlay; /* +0x14 */
} VID_tdstGeneral;

/* template @0x18028, taille 4 */
typedef struct VID_tdstNextVideoToPlay {
    ubiU8 ucVideoNumber; /* +0x0 */
    ubiU8 bCanBeInterrupt; /* +0x1 */
    ubiU8 bLoop; /* +0x2 */
    ubiU8 bPlayAfterLevel; /* +0x3 */
} VID_tdstNextVideoToPlay;

/* template @0x18068, taille 8 */
typedef struct VID_tdstVideoDescription {
    void* p_szVideoName; /* +0x0 */
    void* p_szVideoFileName; /* +0x4 */
} VID_tdstVideoDescription;

/* template @0x18090, taille 4 */
typedef struct VID_tdstVideoLanguageDescription {
    void* szAudioFileNameSuffix; /* +0x0 */
} VID_tdstVideoLanguageDescription;

/* template @0x180ac, taille 12 */
typedef struct WP_tdstGraph {
    WP_tdstGraphNode* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} WP_tdstGraph;

/* template @0x180e4, taille 28 */
typedef struct WP_tdstGraphNode {
    WP_tdstGraphNode* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* m_hWayPoint; /* +0xc */
    ubiS32 m_lTypeOfWP; /* +0x10 */
    ubiS32 m_lTypeOfWPInit; /* +0x14 */
    void* m_hListOfArc; /* +0x18 */
} WP_tdstGraphNode;

/* template @0x1814c, taille 12 */
typedef struct WP_tdstListOfArc {
    WP_tdstWayArc* hFirstElement; /* +0x0 */
    void* hLastElement; /* +0x4 */
    ubiS32 lNumberOfElements; /* +0x8 */
} WP_tdstListOfArc;

/* template @0x18180, taille 32 */
typedef struct WP_tdstWayArc {
    WP_tdstWayArc* hNextBrother; /* +0x0 */
    void* hPrevBrother; /* +0x4 */
    void* hFather; /* +0x8 */
    void* m_hNode; /* +0xc */
    ubiU32 m_ulCapability; /* +0x10 */
    ubiU32 m_ulCapabilityInit; /* +0x14 */
    ubiS32 m_lWeight; /* +0x18 */
    ubiS32 m_lWeightInit; /* +0x1c */
} WP_tdstWayArc;

/* template @0x181f4, taille 20 */
typedef struct WP_tdstWayPoint {
    MTH3D_tdstVector m_stVertex; /* +0x0 */
    MTH_tdxReal m_xRadius; /* +0xc */
    HIE_tdxHandleToSuperObject m_hSuperObject; /* +0x10 */
} WP_tdstWayPoint;

/* template @0x18230, taille 8 */
typedef struct tdstPtrRef {
    ubiU32 u32AreaId; /* +0x0 */
    ubiU32 u32Offset; /* +0x4 */
} tdstPtrRef;

/* template @0x18258, taille 12 */
typedef struct PtrTable {
    ubiU32 u32NbPointers; /* +0x0 */
    tdstPtrRef anon1; /* nombre : {"field_offset": -4, "size": 4, "signed": false, "base": "structure"} */ /* +0x4 */
} PtrTable;

/* template @0x18288, taille 12 */
typedef struct RollOffParam {
    ubiS32 rDistSatur; /* +0x0 */
    ubiS32 rDistBackGround; /* +0x4 */
    ubiU8 ucBackgroundVol; /* +0x8 */
} RollOffParam;

/* template @0x182bc, taille 16 */
typedef struct tdxQuater4 {
    ubiU32 value[4]; /* +0x0 */
} tdxQuater4;

/* template @0x182dc, taille 84 */
typedef struct tdstFixInfo {
    ubiU32 ulNbObject; /* +0x0 */
    ?22 a20_stObjects[20]; /* +0x4 */
} tdstFixInfo;

/* template @0x18308, taille 44 */
typedef struct tdstEngineObject {
    tdst3dData* h_3dData; /* +0x0 */
    struct_tdstStandardGame_* h_StandardGame; /* +0x4 */
    void* h_Dynam; /* +0x8 */
    struct_tdstBrain_* h_Brain; /* +0xc */
    struct_tdstCineinfo_* h_Cineinfo; /* +0x10 */
    tdstCollSet* h_CollSet; /* +0x14 */
    struct_tdstMSWay_* h_MSWay; /* +0x18 */
    struct_tdstMSLight_* h_MSLight; /* +0x1c */
    struct_tdstSectInfo_* h_SectInfo; /* +0x20 */
    struct_tdstMicro_* h_Micro; /* +0x24 */
    struct_tdstMSSound_* h_MSSound; /* +0x28 */
} tdstEngineObject;

/* template @0x183c4, taille 112 */
typedef struct tdstCollSet {
    tdstZdxList* hZddList; /* +0x0 */
    tdstZdxList* hZdeList; /* +0x4 */
    tdstZdxList* hZdmList; /* +0x8 */
    tdstZdxList* hZdrList; /* +0xc */
    tdstCsaList* hZddActivationList; /* +0x10 */
    tdstCsaList* hZdeActivationList; /* +0x14 */
    tdstCsaList* hZdmActivationList; /* +0x18 */
    tdstCsaList* hZdrActivationList; /* +0x1c */
    void* hZddCurrentActivation; /* +0x20 */
    void* hZdeCurrentActivation; /* +0x24 */
    void* hZdrCurrentActivation; /* +0x28 */
    void* hZdmCurrentActivation; /* +0x2c */
    ubiU32 ulFBZddPriviligedZones; /* +0x30 */
    ubiU32 ulFBZdePriviligedZones; /* +0x34 */
    ubiU32 ulFBZdmPriviligedZones; /* +0x38 */
    ubiU32 ulFBZdrPriviligedZones; /* +0x3c */
    ubiU8 ucCollComputeFrequency; /* +0x40 */
    ubiU8 ucCharacterPriority; /* +0x41 */
    ubiU8 ucCollisionFlag; /* +0x42 */
    HIE_tdxHandleToSuperObject a_stColliderActors[2]; /* +0x44 */
    MTH3D_tdstVector a_stColliderVectors[2]; /* +0x4c */
    MTH_tdxReal a_xColliderReals[2]; /* +0x64 */
    ubiU8 ucColliderType; /* +0x6c */
    ubiU8 ucColliderPriority; /* +0x6d */
    ubiU8 a2_ucUnused[2]; /* +0x6e */
} tdstCollSet;

/* template @0x18540, taille 16 */
typedef struct tdstZdxList {
    struct_LST2_tdstAnchorToZDX_tdxHandleToGeoZdxListDyn hGeoZdxList; /* +0x0 */
    ubiU16 uwNumberOfZdx; /* +0xc */
} tdstZdxList;

/* template @0x1856c, taille 12 */
typedef struct tdstCsaList {
    struct_LST2_tdstAnchorToZDX_tdxHandleToZoneSetEncapsulationDyn hZoneSetEncapsulationList; /* +0x0 */
} tdstCsaList;

/* template @0x1858c, taille 12 */
typedef struct tdstZoneSetList {
    struct_LST2_tdstAnchorToZDX_tdxHandleToZdxIndexListDyn hZdxIndexList; /* +0x0 */
} tdstZoneSetList;

/* template @0x185a8, taille 808 */
typedef struct DNM_stDynamics {
    DNM_tdstDynamicsBaseBlock m_tdstDynamicsBaseBlock; /* +0x0 */
    DNM_tdstDynamicsAdvancedBlock m_tdstDynamicsAdvancedBlock; /* +0x14c */
    DNM_tdstDynamicsComplexBlock m_tdstDynamicsComplexBlock; /* +0x1d4 */
} DNM_stDynamics;

/* template @0x185e8, taille 140 */
typedef struct tdstAChannel {
    HIE_tdxHandleToSuperObject hSupObject; /* +0x0 */
    HIE_tdxHandleToSuperObject hZoomSupObject; /* +0x4 */
    tdstAChannel* p_stNextActiveChannel; /* +0x8 */
    tdstAChannel* p_stFatherChannel; /* +0xc */
    tdstInterpolatedPosition ax_InterpolatedPositions[2]; /* +0x10 */
    ubiU8 ucNbInterpolatedPositions; /* +0x88 */
    ACP_tdxBool bControlledChannel; /* +0x89 */
    ACP_tdxBool bLipsChannel; /* +0x8a */
    ACP_tdxBool bActiveChannel; /* +0x8b */
} tdstAChannel;

/* template @0x18688, taille 60 */
typedef struct tdstInterpolatedPosition {
    tdxQuater4 stRot; /* +0x0 */
    tdxQuater4 stRotSca; /* +0x10 */
    MTH3D_tdstVector stPos; /* +0x20 */
    MTH3D_tdstVector stVecSca; /* +0x2c */
    MTH_tdxReal xPercent; /* +0x38 */
} tdstInterpolatedPosition;

/* template @0x186e8, taille 16 */
typedef struct FIL_tdstGFFileHeader_ {
    ubiU32 ulFormat; /* +0x0 */
    ubiU32 ulWidth; /* +0x4 */
    ubiU32 ulHeight; /* +0x8 */
    ubiU8 ucNumberOfBits; /* +0xc */
    ubiU8 ucNumberOfLod; /* +0xd */
    ubiU8 ucRLECode; /* +0xe */
} FIL_tdstGFFileHeader_;

/* template @0x18740, taille 20 */
typedef struct FIL_tdstGF {
    FIL_tdstGFFileHeader_ stFileHeader; /* +0x0 */
    void* p_ucBitMap; /* +0x10 */
} FIL_tdstGF;

/* template @0x1876c, taille 4 */
typedef struct ACP_tdxHandleOfObject {
    GEO_tdstGeometricObject* deref; /* +0x0 */
} ACP_tdxHandleOfObject;

/* template @0x18788, taille 4 */
typedef struct ACP_tdxHandleOfMaterial {
    GLI_tdstMaterial* deref; /* +0x0 */
} ACP_tdxHandleOfMaterial;

/* template @0x187a4, taille 16 */
typedef struct FIL_tdstBmpFileHeader {
    ?2a anon0[0]; /* +0x0 */
    ubiU16 uwType; /* +0x0 */
    ubiU32 ulSize; /* +0x4 */
    ubiU32 ulReserved; /* +0x8 */
    ubiU32 ulOffsetBits; /* +0xc */
} FIL_tdstBmpFileHeader;

/* template @0x187f0, taille 40 */
typedef struct FIL_tdstBmpInfoHeader {
    ?2a anon0[0]; /* +0x0 */
    ubiU32 ulSize; /* +0x0 */
    ubiU32 ulWidth; /* +0x4 */
    ubiU32 ulHeight; /* +0x8 */
    ubiU16 uwPlanes; /* +0xc */
    ubiU16 uwBitCount; /* +0xe */
    ubiU32 ulCompression; /* +0x10 */
    ubiU32 ulSizeImage; /* +0x14 */
    ubiU32 ulXPelsPerMeter; /* +0x18 */
    ubiU32 ulYPelsPerMeter; /* +0x1c */
    ubiU32 ulColorsUsed; /* +0x20 */
    ubiU32 ulColorsImportant; /* +0x24 */
} FIL_tdstBmpInfoHeader;

/* template @0x1888c, taille 20 */
typedef struct FIL_tdstTgaFileHeader {
    ?2a anon0[0]; /* +0x0 */
    ubiU8 ucNumberOfCharInIdentField; /* +0x0 */
    ubiU8 ucColorMapType; /* +0x1 */
    ubiU8 ucImageTypeCode; /* +0x2 */
    ubiU16 uwOrigin; /* +0x4 */
    ubiU16 uwLength; /* +0x6 */
    ubiU8 ucEntrySize; /* +0x8 */
    ubiU16 uwXOrigin; /* +0xa */
    ubiU16 uwYOrigin; /* +0xc */
    ubiU16 uwWidth; /* +0xe */
    ubiU16 uwHeight; /* +0x10 */
    ubiU8 ucPixelSize; /* +0x12 */
    ubiU8 ucDescriptorByte; /* +0x13 */
} FIL_tdstTgaFileHeader;

/* template @0x18934, taille 8 */
typedef struct tdstEnvironmentValue {
    ubiU32 ulNbCage; /* +0x0 */
    ubiU32 ulScore; /* +0x4 */
} tdstEnvironmentValue;

/* template @0x1895c, taille 64 */
typedef struct SAV2_MenuOptionHeader {
    float fCenteringX; /* +0x0 */
    float fCenteringY; /* +0x4 */
    ubiU8 bWideScreen; /* +0x8 */
    ubiU8 bVibration; /* +0x9 */
    ubiU8 bInversionHor; /* +0xa */
    ubiU8 bInversionVert; /* +0xb */
    ubiU16 aswRedefinedKey[13]; /* +0xc */
    ubiU16 aswRedefinedPad[13]; /* +0x26 */
} SAV2_MenuOptionHeader;

/* template @0x189d8, taille 232 */
typedef struct SAV2_tdstHeader {
    tdstEnvironmentValue aEnvValue[10]; /* +0x0 */
    ubiU32 aForKeyAlgo[4]; /* +0x50 */
    ubiS32 EndOfGameIsDone; /* +0x60 */
    ubiS32 MaxIndCurrentEnv; /* +0x64 */
    SAV2_MenuOptionHeader stMenuOptions; /* +0x68 */
    ubiU32 ulWarnedUserAboutAutoSave; /* +0xa8 */
    ubiS32 RevisitMode; /* +0xac */
    ubiS32 RevisitEnvScore; /* +0xb0 */
    ubiS32 RevisitGlobalScore; /* +0xb4 */
    ubiS32 RevisitEnvironment; /* +0xb8 */
    ubiS32 RevisitOriginEnvironment; /* +0xbc */
    ubiU8 szLevelName[20]; /* +0xc0 */
    ubiU8 szLevelNameAfterRevisit[20]; /* +0xd4 */
} SAV2_tdstHeader;

/* template @0x18aa0, taille 36 */
typedef struct tdstGameOptions {
    ubiU32 ulDetails; /* +0x0 */
    ubiU32 ulScreenSize; /* +0x4 */
    ubiU32 ulPal60; /* +0x8 */
    ubiU32 ulScreenSizeLoad; /* +0xc */
    ubiS32 s32VolumeSound; /* +0x10 */
    ubiS32 s32VolumeVoice; /* +0x14 */
    ubiS32 s32VolumeMusic; /* +0x18 */
    ubiS32 s32VolumeAmbiance; /* +0x1c */
    ubiS32 s32VolumeMenu; /* +0x20 */
} tdstGameOptions;

/* template @0x18b1c, taille 8 */
typedef struct tdstChunkHeader {
    ubiU32 m_Id; /* +0x0 */
    ubiU32 m_Size; /* +0x4 */
} tdstChunkHeader;

/* template @0x18b48, taille 12 */
typedef struct tdstRIFFHeader {
    tdstChunkHeader m_ChunkHdr; /* +0x0 */
    ubiU32 m_FormatType; /* +0x8 */
} tdstRIFFHeader;

/* template @0x18b78, taille 24 */
typedef struct tdstCueChunk {
    ubiU32 m_uiChunkID; /* +0x0 */
    ubiU32 m_uiPosition; /* +0x4 */
    ubiU8 m_fccChunk[4]; /* +0x8 */
    ubiU32 m_uiChunkStart; /* +0xc */
    ubiU32 m_uiBlockStart; /* +0x10 */
    ubiU32 m_uiSampleOffset; /* +0x14 */
} tdstCueChunk;

/* template @0x18bd8, taille 20 */
typedef struct tdstRegionChunk {
    ubiU32 m_uiChunkID; /* +0x0 */
    ubiU32 m_uiSampleLength; /* +0x4 */
    ubiU32 m_uiPurpose; /* +0x8 */
    ubiU16 m_uiCountry; /* +0xc */
    ubiU16 m_uiLanguage; /* +0xe */
    ubiU16 m_uiDialect; /* +0x10 */
    ubiU16 m_uiCodePage; /* +0x12 */
} tdstRegionChunk;

/* template @0x18c3c, taille 16 */
typedef struct WAVEFORMAT {
    ubiU16 wFormatTag; /* +0x0 */
    ubiU16 nChannels; /* +0x2 */
    ubiU32 nSamplesPerSec; /* +0x4 */
    ubiU32 nAvgBytesPerSec; /* +0x8 */
    ubiU16 nBlockAlign; /* +0xc */
    ubiU16 nBitsPerSample; /* +0xe */
} WAVEFORMAT;

/* template @0x18c94, taille 48 */
typedef struct MainHeaderChunk {
    ubiU32 usVersion; /* +0x0 */
    ubiU32 Nb_Samples; /* +0x4 */
    ubiU32 ulAttackNbChunk; /* +0x8 */
    ubiU32 usDimAttackLastChunk; /* +0xc */
    ubiU32 usDimSubChunk; /* +0x10 */
    ubiU32 ulFreqSubHeader; /* +0x14 */
    ubiU32 SamplingFreq; /* +0x18 */
    ubiU32 StereoMode; /* +0x1c */
    ubiU32 bLoop; /* +0x20 */
    ubiU32 Bps; /* +0x24 */
    ubiU32 type_codeur; /* +0x28 */
    ubiU32 NbChannels; /* +0x2c */
} MainHeaderChunk;

/* template @0x18d38, taille 12 */
typedef struct tdstAviHeader {
    ubiU8 ucRIFFMark[4]; /* +0x0 */
    ubiU32 lLength; /* +0x4 */
    ubiU8 ucAVIMark[4]; /* +0x8 */
} tdstAviHeader;

/* template @0x18d74, taille 8 */
typedef struct tdstChunkHeader2 {
    ubiU32 m_Id; /* +0x0 */
    ubiU32 m_Size; /* +0x4 */
} tdstChunkHeader2;
