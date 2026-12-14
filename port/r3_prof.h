/*
 * port/r3_prof.h — profileur intégré du portage (port/r3_prof.c) : temps par zone et par image, mémoire du processus.
 *
 * Activé par R3_PROF=FICHIER.csv : une ligne par image (durée, temps de chaque zone, mémoire échantillonnée), et
 * FICHIER.csv.txt, bilan récrit toutes les 600 images et à la sortie (moyenne, médiane, 95e et 99e centiles et maximum
 * de chaque zone ; images les plus lentes et leur répartition ; mémoire au plus haut et sa répartition). Sans R3_PROF,
 * chaque point de mesure coûte un test.
 *
 * Les zones se placent dans le portage (port/) et, pour la trame du jeu, dans src/ sous #ifdef R3_NATIVE (macros de
 * src/platform/r3_port.h : rien pour le banc, assembleur PowerPC inchangé). Une zone imbriquée dans elle-même ne compte
 * qu'une fois ; seul le fil principal (celui qui présente les images) est mesuré.
 */
#ifndef R3_PROF_H
#define R3_PROF_H
#include <stddef.h>

/* Zones. Les zones « de premier niveau » (R3PROF_ZoneIsTop) se partagent la durée de l'image ; le reste est « autre ».
 * Les autres sont incluses dans l'une d'elles. */
enum {
    R3PROF_MOTEUR,          /* trame du moteur : personnages, hiérarchie, caméras (fn_vEngine) et ordres de l'IA */
    R3PROF_IA,              /*   dans MOTEUR : réflexion des personnages (fn_vMakeCharacterThink) */
    R3PROF_MECANIQUE,       /*   dans MOTEUR : mécanique des personnages (COL_fn_vApplyMechanics) */
    R3PROF_ECHANGE,         /* échange des images (GLD_bFlipDeviceWithSynchro) : synchronisation du jeu et présentation */
    R3PROF_SYNC_JEU,        /*   dans ECHANGE : attente de la synchronisation adaptative du jeu (AdaptiveSync=1) */
    R3PROF_PRESENTATION,    /*   dans ECHANGE : R3REN_Present (envoi au GPU, attente d'une image libre) */
    R3PROF_LIMITEUR,        /*   dans ECHANGE : limite MaxFPS du portage */
    R3PROF_AFFICHAGE,       /* parcours d'affichage des fenêtres de joueur et des objets superposés */
    R3PROF_DESSINS,         /*   dans AFFICHAGE : traduction Direct3D 8 et envoi des dessins (DrawPrimitive…) */
    R3PROF_TEXTURES,        /*   conversion et envoi des niveaux de texture modifiés (r3d_vSyncTexture) */
    R3PROF_PIPELINES,       /*   création de pipelines Vulkan (compilation Metal sous MoltenVK) */
    R3PROF_ENTREES,         /* lecture des entrées */
    R3PROF_SOMMEIL_JEU,     /* Sleep du jeu (limiteur FrameRateLimit de fn_vOneTrame, autres attentes) */
    R3PROF_ATTENTE_PASSIVE, /*   sommeils de l'attente passive (relectures rapprochées de QueryPerformanceCounter) */
    R3PROF_FICHIERS,        /*   lectures de fichiers (fread du jeu) */
    R3PROF_PROFILEUR,       /* échantillonnage de la mémoire par le profileur lui-même */
    R3PROF_MONDE,           /*   dans AFFICHAGE : parcours du monde, objets envoyés à GLI (GAM_MultiVP_fn_bWriteFrameToViewPort) */
    R3PROF_LISTES,          /*   dans AFFICHAGE : listes de GLI envoyées (GLI_xSendListToViewport), dessins compris */
    R3PROF_PARTICULES,      /*   dans AFFICHAGE : particules (AGO_vProcessAllParts, AGO_vReDisplayAllParts) */
    R3PROF_FIXE,            /*   dans AFFICHAGE : objets superposés et 2D (fn_vDisplayFix) */
    /* zones détaillées du parcours du monde, mesurées seulement avec R3_PROF_DETAIL=1 (ou la phase « detail » du banc) :
     * chaque mesure coûte deux lectures d'horloge (≈1,6 µs sur la PS Vita) */
    R3PROF_STATIQUE,        /*   secteurs : monde statique (SCT_fn_lSendSectorToViewportStatic) */
    R3PROF_DYNAMIQUE,       /*   secteurs : personnages (SCT_fn_vSendSectorToViewportDynamic) */
    R3PROF_OBJETS,          /*   objets éclairés (GLI_xSendObjectToViewportWithLights, après ses sorties anticipées) */
    R3PROF_LUMIERES,        /*   éclairage d'un objet (GLI_vSendObjectToLights) */
    R3PROF_ELEMENTS,        /*   éléments d'un objet (GLI_xSendObjectElement) */
    R3PROF_CLIP,            /*   triangles indexés d'un élément vers le pilote (GLI_DRV_xSendElementTIToClip_TRIANGLES) */
    R3PROF_OMBRES,          /*   ombres dynamiques d'un objet (GLI_vDrawDynamicShadow) */
    R3PROF_PERSONNAGES,     /*   un personnage (HIE_fn_vSendCharacterToViewport, sct.c) */
    R3PROF_OMBRES_SIMPLES,  /*   ombre simple d'un personnage (SHW_fn_vDrawShadow, sct.c) */
    R3PROF_FAUSSES,         /*   fausses instances d'un personnage (HIE_fn_SendListOfFakeInstanceToViewport) */
    R3PROF_HIERARCHIE,      /*   matrices de la hiérarchie d'un personnage (HIE_fn_vRefreshHierarchy) */
    R3PROF_DEFORMATIONS,    /*   travaux géométriques : déformations, morphing (fn_vComputeGeometricJobs) */
    R3PROF_MODULES,         /*   modules d'un personnage (HIE_fn_vSendCharacterModulesToViewPort) */
    R3PROF_SKINNING,        /*   déformation par os : os placés, points déplacés (fn_vComputeDeformation) */
    R3PROF_NORMALES,        /*   normales des points déplacés (fn_vComputeMovedPointsObjectNormals) */
    R3PROF_MORPHING,        /*   morphing d'un canal (MOR_fn_vDoMorph) */
    R3PROF_SOMMETS,         /*   points recopiés dans les tampons de sommets (GLI_vApplyChangesToObjectVertices) */
    R3PROF_SON,             /*   moteur : synchronisation du son (SND_fn_vSynchroSound) */
    R3PROF_HIER_DYN,        /*   moteur : hiérarchie dynamique (GAM_fn_vUpdateDynamicHierarchy_New) */
    R3PROF_ACTEURS,         /*   moteur : traitement des acteurs (plates-formes, fn_vTreatDynamicHierarchy) */
    R3PROF_ANIMATION,       /*   moteur : lecteur d'animation d'un personnage (PLA_fn_bDoAnimPlayerForCharacter) */
    R3PROF_CAMERAS,         /*   moteur : caméras (CAM_fn_vCameraManagement, caméra de cinématique imposée) */
    R3PROF_ORDRES,          /*   moteur : ordres de l'IA en attente (AI_vBatchProccessOrder) */
    R3PROF_SON_ACTEURS,     /*   son : micros, sons des acteurs, sémaphores, jingles (SND_fn_vSynchroSound) */
    R3PROF_SON_DORSAL,      /*   son : mise à jour du dorsal (R3SND_Update, marqueurs) */
    R3PROF_SON_VERROU,      /*   son : attente du verrou du mixeur par le fil du jeu (dorsal SDL3) */
    R3PROF_C_lNbZones
};

int R3PROF_bOn(void);
void R3PROF_Begin(int iZone);
void R3PROF_End(int iZone);
void R3PROF_SetDetail(int bOn);                      /* zones détaillées (R3_PROF_DETAIL) */
void R3PROF_FrameEnd(void);                          /* fin d'une image (appelé après la présentation) */
void R3PROF_TrackAlloc(void *p_vBlock, size_t ulBytes);   /* blocs du jeu (GlobalAlloc) suivis par taille */
void R3PROF_TrackFree(void *p_vBlock);
#endif
