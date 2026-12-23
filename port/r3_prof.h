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
 *
 * EN: port/r3_prof.h — built-in profiler of the port (port/r3_prof.c): time per zone and per frame, process memory.
 *
 * Enabled by R3_PROF=FILE.csv: one line per frame (duration, time of each zone, sampled memory), and
 * FILE.csv.txt, a summary rewritten every 600 frames and at exit (mean, median, 95th and 99th percentiles and
 * maximum of each zone; slowest frames and their breakdown; peak memory and its breakdown). Without R3_PROF,
 * each measurement point costs one test.
 *
 * The zones are placed in the port (port/) and, for the game frame, in src/ under #ifdef R3_NATIVE (macros of
 * src/platform/r3_port.h: nothing for the test bench, PowerPC assembly unchanged). A zone nested within itself
 * only counts once; only the main thread (the one presenting frames) is measured.
 */
#ifndef R3_PROF_H
#define R3_PROF_H
#include <stddef.h>

/* Zones. Les zones « de premier niveau » (R3PROF_ZoneIsTop) se partagent la durée de l'image ; le reste est « autre ».
 * Les autres sont incluses dans l'une d'elles.
 * EN: Zones. The "top-level" zones (R3PROF_ZoneIsTop) share the frame duration among themselves; the rest is
 * "other". The others are included in one of them. */
enum {
    R3PROF_MOTEUR,          /* trame du moteur : personnages, hiérarchie, caméras (fn_vEngine) et ordres de l'IA
                             * EN: engine frame: characters, hierarchy, cameras (fn_vEngine) and AI orders */
    R3PROF_IA,              /*   dans MOTEUR : réflexion des personnages (fn_vMakeCharacterThink)
                             * EN: in MOTEUR: character thinking (fn_vMakeCharacterThink) */
    R3PROF_MECANIQUE,       /*   dans MOTEUR : mécanique des personnages (COL_fn_vApplyMechanics)
                             * EN: in MOTEUR: character mechanics (COL_fn_vApplyMechanics) */
    R3PROF_ECHANGE,         /* échange des images (GLD_bFlipDeviceWithSynchro) : synchronisation du jeu et présentation
                             * EN: frame flip (GLD_bFlipDeviceWithSynchro): game synchronization and presentation */
    R3PROF_SYNC_JEU,        /*   dans ECHANGE : attente de la synchronisation adaptative du jeu (AdaptiveSync=1)
                             * EN: in ECHANGE: wait of the game's adaptive sync (AdaptiveSync=1) */
    R3PROF_PRESENTATION,    /*   dans ECHANGE : R3REN_Present (envoi au GPU, attente d'une image libre)
                             * EN: in ECHANGE: R3REN_Present (submission to the GPU, wait for a free frame) */
    R3PROF_LIMITEUR,        /*   dans ECHANGE : limite MaxFPS du portage | EN: in ECHANGE: port MaxFPS limit */
    R3PROF_AFFICHAGE,       /* parcours d'affichage des fenêtres de joueur et des objets superposés
                             * EN: display walk of the player windows and overlaid objects */
    R3PROF_DESSINS,         /*   dans AFFICHAGE : traduction Direct3D 8 et envoi des dessins (DrawPrimitive…)
                             * EN: in AFFICHAGE: Direct3D 8 translation and draw submission (DrawPrimitive…) */
    R3PROF_TEXTURES,        /*   conversion et envoi des niveaux de texture modifiés (r3d_vSyncTexture)
                             * EN: conversion and upload of modified texture levels (r3d_vSyncTexture) */
    R3PROF_PIPELINES,       /*   création de pipelines Vulkan (compilation Metal sous MoltenVK)
                             * EN: creation of Vulkan pipelines (Metal compilation under MoltenVK) */
    R3PROF_ENTREES,         /* lecture des entrées | EN: input reading */
    R3PROF_SOMMEIL_JEU,     /* Sleep du jeu (limiteur FrameRateLimit de fn_vOneTrame, autres attentes)
                             * EN: game Sleep (FrameRateLimit limiter of fn_vOneTrame, other waits) */
    R3PROF_ATTENTE_PASSIVE, /*   sommeils de l'attente passive (relectures rapprochées de QueryPerformanceCounter)
                             * EN: sleeps of the passive wait (closely spaced rereads of QueryPerformanceCounter) */
    R3PROF_FICHIERS,        /*   lectures de fichiers (fread du jeu) | EN: file reads (game fread) */
    R3PROF_PROFILEUR,       /* échantillonnage de la mémoire par le profileur lui-même
                             * EN: memory sampling by the profiler itself */
    R3PROF_MONDE,           /*   dans AFFICHAGE : parcours du monde, objets envoyés à GLI (GAM_MultiVP_fn_bWriteFrameToViewPort)
                             * EN: in AFFICHAGE: world walk, objects sent to GLI
                             * (GAM_MultiVP_fn_bWriteFrameToViewPort) */
    R3PROF_LISTES,          /*   dans AFFICHAGE : listes de GLI envoyées (GLI_xSendListToViewport), dessins compris
                             * EN: in AFFICHAGE: GLI lists sent (GLI_xSendListToViewport), draws included */
    R3PROF_PARTICULES,      /*   dans AFFICHAGE : particules (AGO_vProcessAllParts, AGO_vReDisplayAllParts)
                             * EN: in AFFICHAGE: particles (AGO_vProcessAllParts, AGO_vReDisplayAllParts) */
    R3PROF_FIXE,            /*   dans AFFICHAGE : objets superposés et 2D (fn_vDisplayFix)
                             * EN: in AFFICHAGE: overlaid objects and 2D (fn_vDisplayFix) */
    /* zones détaillées du parcours du monde, mesurées seulement avec R3_PROF_DETAIL=1 (ou la phase « detail » du banc) :
     * chaque mesure coûte deux lectures d'horloge (≈1,6 µs sur la PS Vita)
     * EN: detailed zones of the world walk, measured only with R3_PROF_DETAIL=1 (or the bench "detail" phase): each
     * measurement costs two clock reads (≈1.6 µs on the PS Vita) */
    R3PROF_STATIQUE,        /*   secteurs : monde statique (SCT_fn_lSendSectorToViewportStatic)
                             * EN: sectors: static world (SCT_fn_lSendSectorToViewportStatic) */
    R3PROF_DYNAMIQUE,       /*   secteurs : personnages (SCT_fn_vSendSectorToViewportDynamic)
                             * EN: sectors: characters (SCT_fn_vSendSectorToViewportDynamic) */
    R3PROF_OBJETS,          /*   objets éclairés (GLI_xSendObjectToViewportWithLights, après ses sorties anticipées)
                             * EN: lit objects (GLI_xSendObjectToViewportWithLights, after its early exits) */
    R3PROF_LUMIERES,        /*   éclairage d'un objet (GLI_vSendObjectToLights)
                             * EN: lighting of an object (GLI_vSendObjectToLights) */
    R3PROF_ELEMENTS,        /*   éléments d'un objet (GLI_xSendObjectElement)
                             * EN: elements of an object (GLI_xSendObjectElement) */
    R3PROF_CLIP,            /*   triangles indexés d'un élément vers le pilote (GLI_DRV_xSendElementTIToClip_TRIANGLES)
                             * EN: indexed triangles of an element to the driver
                             * (GLI_DRV_xSendElementTIToClip_TRIANGLES) */
    R3PROF_OMBRES,          /*   ombres dynamiques d'un objet (GLI_vDrawDynamicShadow)
                             * EN: dynamic shadows of an object (GLI_vDrawDynamicShadow) */
    R3PROF_PERSONNAGES,     /*   un personnage (HIE_fn_vSendCharacterToViewport, sct.c)
                             * EN: a character (HIE_fn_vSendCharacterToViewport, sct.c) */
    R3PROF_OMBRES_SIMPLES,  /*   ombre simple d'un personnage (SHW_fn_vDrawShadow, sct.c)
                             * EN: simple shadow of a character (SHW_fn_vDrawShadow, sct.c) */
    R3PROF_FAUSSES,         /*   fausses instances d'un personnage (HIE_fn_SendListOfFakeInstanceToViewport)
                             * EN: fake instances of a character (HIE_fn_SendListOfFakeInstanceToViewport) */
    R3PROF_HIERARCHIE,      /*   matrices de la hiérarchie d'un personnage (HIE_fn_vRefreshHierarchy)
                             * EN: matrices of a character's hierarchy (HIE_fn_vRefreshHierarchy) */
    R3PROF_DEFORMATIONS,    /*   travaux géométriques : déformations, morphing (fn_vComputeGeometricJobs)
                             * EN: geometric jobs: deformations, morphing (fn_vComputeGeometricJobs) */
    R3PROF_MODULES,         /*   modules d'un personnage (HIE_fn_vSendCharacterModulesToViewPort)
                             * EN: modules of a character (HIE_fn_vSendCharacterModulesToViewPort) */
    R3PROF_SKINNING,        /*   déformation par os : os placés, points déplacés (fn_vComputeDeformation)
                             * EN: bone deformation: bones placed, points moved (fn_vComputeDeformation) */
    R3PROF_NORMALES,        /*   normales des points déplacés (fn_vComputeMovedPointsObjectNormals)
                             * EN: normals of the moved points (fn_vComputeMovedPointsObjectNormals) */
    R3PROF_MORPHING,        /*   morphing d'un canal (MOR_fn_vDoMorph) | EN: morphing of a channel (MOR_fn_vDoMorph) */
    R3PROF_SOMMETS,         /*   points recopiés dans les tampons de sommets (GLI_vApplyChangesToObjectVertices)
                             * EN: points copied into the vertex buffers (GLI_vApplyChangesToObjectVertices) */
    R3PROF_SON,             /*   moteur : synchronisation du son (SND_fn_vSynchroSound)
                             * EN: engine: sound sync (SND_fn_vSynchroSound) */
    R3PROF_HIER_DYN,        /*   moteur : hiérarchie dynamique (GAM_fn_vUpdateDynamicHierarchy_New)
                             * EN: engine: dynamic hierarchy (GAM_fn_vUpdateDynamicHierarchy_New) */
    R3PROF_ACTEURS,         /*   moteur : traitement des acteurs (plates-formes, fn_vTreatDynamicHierarchy)
                             * EN: engine: actor processing (platforms, fn_vTreatDynamicHierarchy) */
    R3PROF_ANIMATION,       /*   moteur : lecteur d'animation d'un personnage (PLA_fn_bDoAnimPlayerForCharacter)
                             * EN: engine: animation player of a character (PLA_fn_bDoAnimPlayerForCharacter) */
    R3PROF_CAMERAS,         /*   moteur : caméras (CAM_fn_vCameraManagement, caméra de cinématique imposée)
                             * EN: engine: cameras (CAM_fn_vCameraManagement, forced cinematic camera) */
    R3PROF_ORDRES,          /*   moteur : ordres de l'IA en attente (AI_vBatchProccessOrder)
                             * EN: engine: pending AI orders (AI_vBatchProccessOrder) */
    R3PROF_SON_ACTEURS,     /*   son : micros, sons des acteurs, sémaphores, jingles (SND_fn_vSynchroSound)
                             * EN: sound: microphones, actor sounds, semaphores, jingles (SND_fn_vSynchroSound) */
    R3PROF_SON_DORSAL,      /*   son : mise à jour du dorsal (R3SND_Update, marqueurs)
                             * EN: sound: backend update (R3SND_Update, markers) */
    R3PROF_SON_VERROU,      /*   son : attente du verrou du mixeur par le fil du jeu (dorsal SDL3)
                             * EN: sound: game thread waiting for the mixer lock (SDL3 backend) */
    R3PROF_C_lNbZones
};

int R3PROF_bOn(void);
void R3PROF_Begin(int iZone);
void R3PROF_End(int iZone);
void R3PROF_SetDetail(int bOn);                      /* zones détaillées (R3_PROF_DETAIL)
                                                      * EN: detailed zones (R3_PROF_DETAIL) */
void R3PROF_FrameEnd(void);                          /* fin d'une image (appelé après la présentation)
                                                      * EN: end of a frame (called after presentation) */
void R3PROF_TrackAlloc(void *p_vBlock, size_t ulBytes);   /* blocs du jeu (GlobalAlloc) suivis par taille
                                                           * EN: game blocks (GlobalAlloc) tracked by size */
void R3PROF_TrackFree(void *p_vBlock);
#endif
