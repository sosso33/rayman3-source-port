# Nuanceurs de Rayman 3 HD (PS3) : ce qu'ils apprennent pour notre rendu

*[English version](en/shaders_hd.md)*

Étude (lecture seule) du dossier `USRDIR/psm/` de Rayman 3 HD (démo PS3, NPUB30714), comparé à notre rendu Vulkan
(`port/render/vulkan/r3_fixed.*`, `port/glue/d3d8.c`) et à ce que le GLI du Mac envoie à Direct3D 8 (`src/gli/`).

**Propriété** : ces nuanceurs sont sous copyright Ubisoft. Rien n'en est recopié ici ni ailleurs dans le dépôt ; ce
document décrit en nos propres mots les algorithmes, les formules et l'organisation des constantes, et ne cite que
des noms de fichiers, de constantes et de registres.

## 1. Inventaire

130 fichiers : 79 `.psh`, 28 `.vsh`, 9 `.vc`, 5 `.h`, 4 `.hlsl`, 1 `.cg`, et 4 caches compilés
(`pixelShaderCache_ps3.bin`, `…_xenon.bin`, `vertexShaderCache_ps3.bin`, `…_xenon.bin`). `jconfig.vc` n'est pas un
nuanceur : c'est le `jconfig.h` de la libjpeg pour Visual C++, égaré là.

### Origine : comment trier

Presque tous les fichiers du jeu de 2002 ont gardé, en tête ou en commentaire, leur version **assembleur Xbox**
(`ps.1.1` / `xps.1.1` avec les instructions propres à la Xbox `xmma`, `xdm`, `xdd`, `mul_x2`, `+` coïssues ; côté
sommets `vs.1.1`/`xvs.1.1`, registres `c-96…c-41`, `#pragma screenspace`). L'équipe HD a ajouté sous ce commentaire
une traduction HLSL (registres `c0…`, sorties `TEXCOORD5` pour la couleur, brouillard calculé dans `uv.z`, inversion
d'octets `.gbar` des couleurs sous `#ifdef PS3`). Un fichier **sans** assembleur Xbox est un ajout HD.

| Origine | Fichiers |
|---|---|
| Xbox 2001–2002 (Nicolas Meyer : `lighting`, `skinningdeformation*`, `morphing`, `chrome`, `shadow`, `texture`, `screenspace`, en-têtes `DX8_*` ; Daniel Raviart, déc. 2002 : `1t_d_lighting`, `1t_d_8s`, `2t_d_chromeA/B`) | sommets : `1t_d`, `1t_d_nf`, `1t_d_soft`, `1t_d_8s`, `1t_d_lighting`, `1t_d_chrome`, `2t_d`, `2t_d_sppt`, `3t_d_sppt`, `2t_d_chromeA`, `2t_d_chromeB`, `2t_2d`, `basic`, `lighting`, `skinningdeformationlighting`, `morphingskinningdeformationlighting`, `chromeskinningdeformationlighting`, `skinningdeformationshadow`, `Glow` ; fragments `.vc` ; en-têtes `.h` |
| Xbox, pixels (combinaisons de couches) | `a`, `a_perso`, `a_t`, `avt`, `avt_avt`, `avt_avt_avt`, `avt_cvt`, `C`, `C_AVT`, `c_avt_avt`, `C_aVT_CVT`, `C_cit`, `C_CVT`, `C_CVT_AVT`, `C_CVT_CVT`, `C_CVT_CVT_CVT`, `c_gouraud`, `c_m`, `C_m2x`, `c_mvt`, `c_noov`, `c_nvt`, `C_perso`, `C_perso_am`, `c_sprite`, `C_tVT`, `C_TVT_TVT`, `cvt`, `cvt_avt`, `Cvt_CVT`, `cvt_cvt_avt`, `CVT_CVT_AVT_AVT`, `cvt_tvt`, `cvt_tvt_avt`, `n`, `n_a`, `n_cvt`, `n_perso`, `t`, `t_a`, `t_avt`, `t_cvt`, `T_M2x`, `t_perso`, `tvt_a`, `tvt_aVT`, `tvt_tVT` |
| Xbox, effets plein écran (déjà dans le jeu Xbox, absents du PC/Mac) | `Glow`, `AutoGlow`, `AutoGlow0`, `Mirrors`, `blur`, `bw`, `negative`, `grey`, `effect1` (placage de relief `texbem`), `Edge`, `Edge1`, `Edge2`, `__Edge`, `_Edge2` (détection de contours) |
| HD (PS3/Xbox 360, 2012) | `MLAA_Edge/Weight/Blend` (+ `.vsh`), `ShadowMap.psh`, `ShadowMap.cg`, `ShadowBlur`, `ShadowBlendScene`, `copy`, `copy_depth`, `copy_quarter_depth`, `copySceneAndDepth`, `redcorrection`, `blendTexs`, `loading` (barre de chargement, l'assembleur n'est qu'un reste), `GlowSimple` (+ `.vsh`), `simple` (+ `.vsh`), `basic.psh`, `2dLine` (+ `.vsh`), `sprite2dt4.vsh`, `4t_d_sppt.vsh`, `skinningshadow.vsh`, et les quatre `.hlsl` (`skinning`, `morphskinning`, `chromeSkinning`, `skinningshadow`) qui réunissent sommets et pixels |
| Mixte | `c_noov_soft` : base Xbox (texture × couleur) + particules douces HD (voir § 4.1) ; `1t_d_soft.vsh` : base Xbox + position écran pour ces particules |

Caches : `MLAA_*` et `ShadowMap.psh` n'existent que dans les caches **Xenon** (Xbox 360) ; sur PS3 l'antialiasing
passe par la MLAA des SPU de Sony et les ombres par `ShadowMap.cg`.

### Convention de nommage des nuanceurs de pixels

La légende est écrite dans le commentaire de `avt_cvt.psh` : chaque **couche** de texture reçoit un code, les couches
sont séparées par `_`, de la première (étage 0) à la dernière. Majuscules et minuscules sont indifférentes.

| Code | Sens | Mélange de la couche avec ce qui précède |
|---|---|---|
| `C` | *Copy* | couleur opaque (première couche) |
| `T` | *Transparency* | mélange par l'alpha de la texture |
| `A` | *Additive* | ajout (couleur × alpha de la texture) |
| `M` | *Mul* | multiplication (`m2x` : × 2) |
| `N` | test alpha *Non-zero* | l'alpha de la texture est gardé pour le test alpha |
| `VT` | *Vertex Transparency* | le poids de la couche vient d'une transparence par sommet |
| `cit` | copie, alpha = 1 − alpha de la 2ᵉ texture (masque inversé) | |
| `perso` | personnage : texture × couleur × 2, alpha de la texture (`n_perso` : × 1) | |
| `gouraud` | sans texture, couleur des sommets seule | |
| `sprite` | sprite : couleur de la texture telle quelle, alpha × alpha des sommets | |
| `noov` | « no overlight » : texture × couleur, sans le × 2 | |
| `am` | (`C_perso_am`) personnage avec masque alpha venu de la 2ᵉ texture | |

Exemples : `C_CVT_AVT` = couche 0 copiée, couche 1 copiée avec transparence par sommet, couche 2 ajoutée avec
transparence par sommet ; `tvt_aVT` = couche 0 transparente pondérée par les sommets, couche 1 ajoutée pondérée par
les sommets.

Côté sommets : `Nt_d` = N jeux de coordonnées, une couleur diffuse ; `nf` = sans brouillard ; `soft` = position écran
en plus ; `8s` = 8 lumières sphériques ; `chromeA/B` = reflet sur la couche A (étage 0) ou B (étage 1) ; `sppt` = la
couleur **spéculaire** (`oD1`) transporte les poids de transparence de chaque couche (commentaire « Specular contain
transparency for each texture layer ») ; `2d` = sommets déjà à l'écran.

### Formules communes des combinaisons Xbox

- **Surbrillance × 2** : presque toutes les combinaisons finissent par `résultat = couches × diffuse × 2`
  (`mul_x2`, `xmma_x2`). La couleur des sommets et des lumières est donc codée à mi-intensité (0x80 = neutre), ce qui
  permet des surbrillances jusqu'à × 2. Exceptions : `n_perso`, `c_noov`, `C_perso_am`, `avt_avt`, `c_sprite`
  (× 1), `C_m2x` (× 4 en tout).
- **Poids de couches transportés par la couleur spéculaire** (`*_sppt`, `C_CVT_CVT`, `C_CVT_CVT_CVT`, `C_aVT_CVT`,
  `CVT_CVT_AVT_AVT`, `cvt_cvt_avt`, `cvt_tvt_avt`, `Cvt_CVT`) : le processeur calcule pour chaque sommet, à partir des
  transparences par sommet A₁, A₂, A₃ des couches, les poids définitifs du mélange en cascade, et les range dans
  (r, g, b, a) de la spéculaire, par exemple pour trois couches copiées
  g = (1 − A₁)(1 − A₂), b = A₁(1 − A₂), a = A₂, puis
  `couleur = 2 · diffuse · (t₀·g + t₁·b + t₂·a)`. C'est exactement le résultat de trois passes successives
  « mélange par l'alpha du sommet » que fait le PC/Mac en plusieurs dessins (`GLI_fn_vPrepareStagePass`,
  `src/gli/gli_v8.c` : passe opaque puis passes `SRCALPHA/INVSRCALPHA`), en une seule passe.
- **Couche additive** (A, AVT) : `résultat += t · t.a · (poids du sommet)`.
- **Couche transparente** (T, TVT) : `résultat = lerp(résultat, t, t.a · poids)`.
- **Brouillard** (HD) : `couleur = lerp(couleur_brouillard, couleur, f)` après le × 2, f calculé par sommet (§ 2.3).

## 2. Éclairage et brouillard de l'original

### 2.1 `lighting.vc` / `lighting.vsh` (objets éclairés dynamiquement, personnages)

Constantes (`DX8_ShaderConstantMapping.h`, registres négatifs de la Xbox ; `DX8_LightingConstantMapping.h` donne la
même disposition à partir de c40 pour les nuanceurs de Daniel Raviart ; en HD, `lightingInfo[35]` à partir de c102
ou c40) :

| Registre Xbox | Contenu |
|---|---|
| c-96, c-95 | échelle et décalage écran (`screenspace.vc`, propre à la Xbox) |
| c-94…c-91 | matrice objet → écran, transposée |
| c-90…c-87 | couleurs R, G, B, A des **4 directionnelles du groupe 1**, transposées (une composante par lumière) |
| c-86…c-83 | directions des 4 lumières, **dans le repère de l'objet**, normées |
| c-82…c-75 | idem pour le groupe 2 (lumières 5 à 8) ; anciennement « sphériques » (commenté) |
| c-74, c-73 | portées proche et lointaine des sphériques (inutilisées) |
| c-72…c-59 | lumières « parasphériques » (inutilisées, commentées) |
| c-58 | ambiante |
| c-57 | diffuse du matériau |
| c-56 | « ambiante » du matériau (en fait un terme additif, émissif) |
| c-55…c-52 | décalage UV des étages 0 à 3 (défilement de texture) |
| c-41… (×32 ×3) | 32 matrices de déformation 3 × 4, entrelacées (colonne 1 en c-41+i, 2 en c-9+i, 3 en c23+i) |

Formule par sommet, N normale dans le repère de l'objet, Dᵢ direction de la lumière i (vers où elle éclaire), Cᵢ sa
couleur :

  couleur = ( Σᵢ₌₁..₈ max(−N·Dᵢ, 0) · Cᵢ + ambiante ) × diffuse_matériau + ambiante_matériau

- seulement des **directionnelles** (8 au plus, deux groupes de 4) ; les lumières ponctuelles sont converties par le
  processeur en directionnelles par objet (direction centre de l'objet → lumière, couleur atténuée) : c'est
  `GLI_vSendObjectToLights` (`src/gli/gli_v11.c`) et le type `GLI_C_lSphericalLightBis` ;
- **pas de couleur de sommet** dans ce nuanceur ; pas de spéculaire ; alpha calculé comme les couleurs (canal A
  des lumières) ;
- pas de bornage : la sortie `oD0` est saturée à [0, 1] par le matériel, puis × 2 dans les pixels (§ 1).
- Lumières et normales dans le repère de l'objet : **l'échelle de la matrice de l'objet n'intervient pas**.

`1t_d_lighting.vsh` (D. Raviart) est la même formule avec normale renormalisée et sans changement de signe (il attend
des directions « vers la lumière »).

### 2.2 `1t_d_8s.vsh` (décor à éclairage précalculé + lumières dynamiques)

  couleur = RLI + Σᵢ₌₁..₈ max(N·Lᵢ, 0) · (Rᵢ − dᵢ)/Rᵢ · [dᵢ < Rᵢ] · Cᵢ

RLI = couleur précalculée du sommet ; Lᵢ = direction normée sommet → lumière (positions dans le repère de l'objet) ;
dᵢ = distance ; Rᵢ = portée maximale (`C_DYNLIGHT_SPHERICAL_GROUP*_MAXIMUM_RANGES`, c28 et c48). Décroissance
**linéaire** jusqu'à 0 à la portée ; les lumières **s'ajoutent** à la RLI sans être multipliées par elle ni par un
matériau. Les variantes `C_DYNLIGHT_…_ATTENUATIONS` (constante, linéaire, quadratique) sont commentées.

### 2.3 Brouillard

Toujours **linéaire sur la profondeur de vue** (la composante w du clip, soit z dans le repère de la caméra) :
f = sat((fin − w)/(fin − début)), puis `couleur = lerp(couleur_brouillard, couleur, f)`. Sur Xbox, `oFog` reçoit
directement w et la table de brouillard du matériel fait le reste ; en HD, `fogParam` = (actif, début, fin) en c4.
`1t_d_nf` coupe le brouillard (sprites, ciel).

### 2.4 Ce que fait le Mac (Direct3D 8 fixe) et ce que fait notre uber-shader

Le PC et le Mac n'utilisent aucun de ces nuanceurs : le GLI DX8 (`src/gli/`) programme le pipeline fixe de
Direct3D 8 (sur Mac via IndirectX, qui le traduisait en OpenGL fixe). **La référence de fidélité est donc Direct3D 8
fixe**, pas la Xbox ni la HD. Résumé de ce que le GLI envoie (`GLI_DX8_vUseCurrentLightSet`, `gli_v11.c:904`) :

| Cas | Sources du matériau | D3DRS_AMBIENT | Matériau | Lumières |
|---|---|---|---|---|
| objet à RLI | diffuse et ambiante = **couleur des sommets** (COLOR1), émissive = matériau | ambiante du matériau = blanc | diffuse 1, émissive 0 | diffuse × 0,5 (`GLI_C_xCharacterScale`) |
| objet sans RLI | tout du matériau | couleur ambiante du jeu de lumières | diffuse = diffuse du matériau, ambiante = diffuse, émissive = « ambiante » du matériau + décalage | diffuse × 0,5 |
| personnage | idem sans RLI | idem | diffuse × 0,75 ou × 0,5, émissive × 0,5 | × 0,5 ; ponctuelles ignorées ; type 8 : × 0,25 |
| sprite du monde / RLI sans lumière | éclairage coupé | | | |

Les combinaisons d'étages : décor `MODULATE` (× 1) et carte d'éclairage en `MODULATE2X` sur l'étage 1
(`GLI_DRV_vDoCopyLM0`, `gli_v8.c:1195`) ; personnages `MODULATE2X` (`gli_v7.c:1425`) ; surbrillance
`MODULATE2X` (`gli_v7.c:2348`). Les lumières à mi-intensité × 2 donnent le même résultat que le `mul_x2` de la Xbox :
**les deux versions partagent la même échelle de couleurs**.

Correspondance terme à terme pour un objet sans RLI :
- Xbox : (Σ directionnelles + ambiante) × diffuse_mat + ambiante_mat ;
- D3D : émissive (= ambiante_mat) + ambiante_D3D × ambiante_mat_D3D (= diffuse_mat) + Σ N·L × diffuse_lumière ×
  diffuse_mat. Même formule.

Notre uber-shader (`r3_fixed.vert`) reproduit fidèlement la formule de Direct3D 8 (sources de matériau, ambiante par
lumière, portée, atténuation 1/(a₀ + a₁d + a₂d²), cône du projecteur, bornage, brouillard linéaire de sommet ou de
table, `MODULATE2X` borné). Les écarts relevés sont ci-dessous.

### 2.5 Écarts à corriger (le premier, la matrice des normales, est appliqué : commit 17914b2)

**É1 — normales transformées par la matrice monde-vue au lieu de son inverse transposée (important).**
`port/render/vulkan/r3_fixed.vert:85` : `eyeN = mat3(wv) * inNormal`. Direct3D 8 fixe (comme l'OpenGL fixe
qu'utilisait IndirectX sur Mac) transforme les normales par l'**inverse transposée** de la matrice monde-vue ; le jeu
coupe `D3DRS_NORMALIZENORMALS` (`src/gli/gli_v14.c:307`). Pour un objet d'échelle s, la normale d'origine a une
longueur 1/s, la nôtre s : l'éclairage diffus est faux d'un facteur **s²** (s = 2 : 4 fois trop fort ; s = 0,5 :
4 fois trop faible). Indice décisif dans le code du jeu : `GLI_vSendObjectToLights` (`gli_v11.c:506`) et
`GLI_fGetAttenuationFromSphericalLight` (`gli.c:2288`) **multiplient la couleur des lumières converties par
l'échelle maximale de la matrice de l'objet** (`MAT_fn_xGetMaxScale`) : c'est la compensation exacte d'une normale
réduite à 1/s. Avec nos normales × s, la compensation double l'erreur. Les rochers et pierres du décor, souvent des
instances agrandies, sont les premiers touchés : une lumière colorée (bleue, violette) y sature au lieu de nuancer la
RLI. C'est le **premier suspect pour la teinte bleutée ou violette des pierres d'Intro_10** et pour un éclairage
trop sombre sur les objets réduits.
Correction : calculer sur le processeur, à chaque dessin, la matrice des normales
Nₘ = transposée(inverse(3 × 3 de monde × vue)) dans `r3v_vFillUniforms` (`r3_render_vulkan.c:935`), l'ajouter au
bloc `R3Uniforms` (`r3_fixed.glsl`, std140 : trois vec4 ou une mat4) et remplacer `mat3(wv)` par Nₘ à la ligne 85.
Elle sert aussi aux coordonnées générées (`CAMERASPACENORMAL` du chrome, `CAMERASPACEREFLECTIONVECTOR`,
`r3_fixed.vert:41-43`) : le rayon du reflet chrome sur un objet agrandi deviendra lui aussi celui de l'original.
Vérification : compter les dessins éclairés dont |det(3 × 3 du monde)|^(1/3) s'écarte de 1 (une ligne
`r3d_vStat` dans `r3d_vSubmit`, `R3_D3D_STATS=1`), puis comparer une capture d'Intro_10 avant et après.

**É2 — sommet sans normale.** `r3_fixed.vert:65` : la normale par défaut est (0, 0, 1). Direct3D prend une normale
nulle : seules l'ambiante et l'émissive comptent. Mettre `vec3(0.0)` pour l'éclairage.
Effet limité (le jeu coupe l'éclairage des sprites).

**É3 — plus de 8 lumières.** `port/render/r3_render.h:47`, `port/glue/d3d8.c:812` : les index ≥ 8 sont ignorés.
Le GLI n'en met pas plus de 8 dans un jeu (`GLI_DX8_vAddLightInCurrentLightSet`, `gli.c:1299`) : sans effet, à
garder en tête.

**Points vérifiés sans écart** : ordre des octets des couleurs de sommets (attribut `B8G8R8A8_UNORM`, l'équivalent du
`.gbar` de la PS3) ; disposition `D3DMATERIAL8` / `D3DLIGHT8` ; matrices en vecteur-ligne (Direct3D) recopiées telles
quelles dans des `mat4` GLSL ; direction des directionnelles normée ; formule du reflet ; `MODULATE2X` borné ;
brouillard linéaire de sommet (`D3DRS_FOGVERTEXMODE` = linéaire posé au démarrage, `gli_v14.c:349`) ; début du
brouillard extrapolé à densité nulle (`GLI_vSetFogParams`) et couleur du brouillard réduite de moitié pour les
personnages : comportements d'origine, à garder ; types de lumières 4, 5, 6 jamais transmis (filtrés par
`GLI_vSendObjectToLights`).

**Autres pistes pour la teinte d'Intro_10**, si É1 ne suffit pas :
- textures : vider celles des pierres (`R3_D3D_TEXDUMP=dossier`) et vérifier leur format source (statistique
  `d3dxload` de `R3_D3D_STATS`) : le retournement des points 16 bits (4444, 1555, 565) et de la carte d'éclairage
  du niveau (`GLI_fn_vSetLightMap`) suit la même règle que le 24 bits corrigé le 10 décembre ;
- éclairage : relever pour ces dessins les drapeaux `ds:etat`, l'ambiante, les couleurs des lumières (`light`) et la
  couleur du brouillard (`ds:fog`) ;
- RLI « surbrillance » (`ISI_ColISIToRGB` avec `GLI_g_a512_xOverLightCoef`) : la table doit être remplie avant le
  premier objet ; une table nulle assombrit, une table fausse sature.

## 3. Chrome, déformation, sprites, ombres

### 3.1 Chrome (placage d'environnement)

`1t_d_chrome`, `2t_d_chromeA/B`, `chrome.vc`, `chromeSkinning.hlsl` : la normale est portée dans le repère du monde
(`ObjectMat`), puis projetée sur les axes X et Y de la caméra : u = 0,5 + 0,5 · (N·X_caméra),
v = 0,5 + 0,5 · (N·Y_caméra) (constante `cUseFullConstants.y` = 0,5). C'est une **sphère de reflet en espace
caméra**, la couleur des sommets étant gardée (`oD0 = v2`). Le PC/Mac fait la même chose en pipeline fixe :
`D3DTSS_TCI_CAMERASPACENORMAL` et une matrice de texture d'échelle 0,5 et de décalage 0,5
(`GLI_fn_vSetStageTextureAndMatrix`, `gli_v7.c:2322`, `GLI_C_xEnvMapScale` ; même chose dans `gli_v8.c:1060`). Notre émulation (`stageCoord`,
`r3_fixed.vert:41`, matrice appliquée au vecteur (nₓ, n_y, n_z, 1)) est juste, à la réserve É1 près (avec une
normale non normée × s, le reflet déborde de la sphère sur un objet agrandi). Les variantes A/B ne font que choisir
l'étage qui reçoit le reflet ; `2t_d_chromeB` renormalise la normale.

### 3.2 Déformation (skinning) et morphing

`skinningdeformation.vc` / `skinning.hlsl` : jusqu'à 4 influences par sommet parmi 32 matrices 3 × 4,
position = (1 − Σwᵢ)·P + Σ wᵢ·Mᵢ·P : **les poids ne sont pas normalisés**, le reste revient à la pose de repos. Les
normales ne sont pas déformées (l'éclairage utilise la normale de repos). `morphing.vc` : P = P₀ + Σⱼ₌₁..₅ kⱼ·Δⱼ
(5 cibles au plus, coefficients c-50…c-46), avant la déformation. Côté PC/Mac tout cela est fait par le processeur
(`DX8_DeformationMatrix.h` décrit d'ailleurs les tableaux de 32 matrices et de 20 coefficients de morphing du GLI
DX8) : rien à émuler.

### 3.3 Sprites

`c_sprite.psh` : couleur = texture, alpha = alpha texture × alpha sommet ; la couleur des sommets est ignorée.
`sprite2dt4.vsh` (HD) : sommets déjà à l'écran, 4 jeux de coordonnées. Le PC/Mac coupe l'éclairage et met un
matériau blanc pendant les sprites du monde (`GLI_g_bWorldSpritesInDrawing`) : même résultat si l'étage 0 est
« texture × diffuse » avec diffuse blanche.

### 3.4 Ombres d'origine

`skinningdeformationshadow.vsh` + `shadow.vc` : **volumes d'ombre au gabarit**. Chaque sommet porte un drapeau
« point focal » (v5) : les sommets du maillage restent en place, ceux marqués sont remplacés par un point unique
(`C_SKINNINGDEFORMATIONSHADOW_FOCUS_VERTEX`), si bien que le volume est un cône du personnage vers ce point. Couleur
noire. Le PC/Mac construit un volume voisin par le processeur (`fn_vComputeNewVerticesForNode`,
`src/gli/gli_shadowvol_v9.c`, sommet commun à la caméra). Notre rendu doit seulement fournir le gabarit, déjà émulé.

### 3.5 Effets Xbox absents du PC/Mac

- **Glow / AutoGlow** : moyenne de 4 échantillons décalés (flou en croix) d'une image réduite, pondérée par l'alpha
  des sommets et une couleur, puis `couleur × c1.a − c1.rgb` (seuil, `AutoGlow0` : produit des moyennes moins 4 × seuil),
  ajoutée à l'écran : halo lumineux.
- **Mirrors** : même moyenne de 4 points, puis `couleur × contraste + couleur de correction` : reflet flou et teinté
  des surfaces miroir.
- **blur** : 4 échantillons pondérés 0,65 / 0,2 / 0,133 / 0,067 (flou de mouvement).
- **bw** (noir ou blanc au seuil 0,5 de luminance), **grey** (luminance 0,3/0,59/0,11), **negative** (1 − couleur).
- **Edge*** : différence de luminance entre points opposés (au carré, × 4), contours sombres ; `Edge2` mélange le
  résultat à l'image (0,35).
- **effect1** : placage de relief (`texbem`) pour les déformations d'eau ou de chaleur.

## 4. Mode remaster (plus tard)

### 4.1 Effets HD et leurs entrées

| Effet | Entrées | Passes | Paramètres |
|---|---|---|---|
| **MLAA** (Xbox 360 ; MLAA des SPU sur PS3) | image finale | 1. contours : luminance (0,3/0,59/0,11) comparée aux voisins gauche et haut, seuil 0,1 → texture de contours ; 2. poids : recherche de la longueur des lignes (8 points au plus de chaque côté, pas de 2 grâce au filtrage bilinéaire), lecture d'une table d'aires précalculée 160 × 160 (5 × 5 motifs de 32) ; 3. mélange : chaque point mélangé à ses 4 voisins selon les aires, pondérées au cube | seuil 0,1 ; taille 1280 × 720 codée en dur |
| **Ombres dynamiques** (`ShadowMap`, `DynamicShadows`) | profondeur de la scène (codée sur 3 octets RGB/ARG), image de la scène, carte d'ombre, texture de bruit 256 × 256 | 1. carte d'ombre vue de la lumière, **4 tranches en cascade** rangées en atlas 2 × 2 ; 2. pour chaque point : position du monde reconstruite (inverse projection puis inverse vue), tranche choisie par comparaison de z aux 3 distances `sliceDist`, **8 échantillons de Poisson** tournés par le bruit (PCF), biais 0,0001 ; 3. `couleur × lerp(1, couleur_ombre, part ombrée)` ; variante PS3 (`ShadowMap.cg`, une tranche) qui écrit un masque, puis `ShadowBlur` (3 prises pondérées) et `ShadowBlendScene` (scène × masque) | couleur d'ombre, distances de tranches, matrices lumière (4), rayon de filtre 1/409,6 de l'atlas |
| **Particules douces** (`c_noov_soft`, `1t_d_soft`) | profondeur de la scène | profondeur du décor reconstruite en vue, écart avec la particule : rejet si derrière, puis alpha × courbe en S de l'écart (échelle `scalar.x`) | `scalar.x` (épaisseur du fondu) |
| **Correction du rouge** (`redcorrection`) | image | si r/(r+g+b) ≥ seuil, g et b remontés pour ramener la part de rouge (adoucit les rouges saturés sur téléviseur) | `fRedCoeff` (seuil, cible) |
| **Glow simple** (`GlowSimple`) | image réduite | version HLSL du Glow Xbox | |
| **Copies de profondeur** (`copy_depth`, `copy_quarter_depth`, `copySceneAndDepth`) | profondeur codée en couleur | réécriture de la profondeur à partir de la texture (pour les passes qui reprennent la scène) | |
| **Chargement** (`loading`) | | barre dégradée à 1280 points | début, longueur |
| `blendTexs` | image | moyenne de 4 points (sous-échantillonnage) | |

### 4.2 Ce qu'il faudrait dans notre rendu Vulkan

- **Cible intermédiaire** : dessiner la scène dans une image couleur + profondeur échantillonnable (aujourd'hui le
  tampon arrière hors écran B8G8R8A8 + D24S8 existe déjà ; rendre sa profondeur lisible, ou la recopier), puis une
  chaîne de passes plein écran avant la présentation. La profondeur native évite le codage RGB de la PS3.
- **MLAA** : remplacer par SMAA 1x (même famille, tables d'aires libres) ou FXAA ; deux images intermédiaires
  (contours RG8, poids RGBA8) ; option « Antialiasing : aucun / FXAA / SMAA », ou MSAA natif (plus simple : tout
  est rendu en un passage, Vulkan résout).
- **Ombres dynamiques** : il faut la géométrie des personnages vue de la lumière principale du secteur. Le GLI sait
  déjà quels objets sont des personnages (`GLI_g_bSendingACharacter`) : rejouer leurs dessins dans une passe de
  profondeur vers une carte d'ombre en cascade (2 à 4 tranches, 1024² à 2048²), puis une passe de composition plein
  écran (reconstruction de la position par la profondeur, PCF 8 à 16 prises, couleur d'ombre). Options : « Ombres :
  d'origine (volumes) / dynamiques », qualité (taille, tranches). `StaticShadows` désigne sans doute les ombres
  précalculées du décor déjà dans la RLI.
- **Glow / AutoGlow / Mirrors** : image réduite au quart, flou en croix à 4 prises (une ou deux itérations), ajout
  pondéré. L'Xbox les appliquait aux matériaux marqués ; il faudra trouver dans le GLI les drapeaux de matériau
  correspondants (reflet « heat »/« mirror » de `ulReflectionType`).
- **Particules douces** : il suffit de lier la profondeur de la scène au nuanceur de pixels pendant les dessins
  transparents sans écriture de profondeur, et d'atténuer l'alpha selon l'écart (option « Particules douces »).
- **Corrections d'image** : `redcorrection`, saturation, gamma, éventuellement un filtre de netteté après mise à
  l'échelle ; options utilisateur simples. Les effets `bw`, `grey`, `negative`, `blur` servent aux séquences
  spéciales de la Xbox ; on peut les offrir en filtres.
- **Filtrage** : trilinéaire déjà demandé par le jeu (`bTriLinearWanted`, `gli_v14.c:324`) ; ajouter l'anisotrope en
  option (simple champ du `VkSamplerCreateInfo`).
- **Résolution interne** : la HD fixe 1280 × 720 ; nous pouvons rendre à la taille de la fenêtre, voire au-dessus
  (suréchantillonnage), puisque les nuanceurs MLAA/ombres sont à réécrire de toute façon.

### 4.3 Réglages de `Ubi.ini` (HD) liés au rendu

| Clé | Valeur HD | Rôle |
|---|---|---|
| `Gli_Mode` | `0 - 1280 x 720 x 16` | mode d'affichage (adaptateur, taille, profondeur) |
| `TnL` | 1 | transformation et éclairage matériels |
| `TriLinear` | 1 | filtrage trilinéaire (même clé que le PC/Mac) |
| `DynamicShadows` | 0 | ombres dynamiques HD (carte d'ombre) — coupées dans la démo |
| `StaticShadows` | 0 | ombres statiques (probablement les ombres projetées du décor) |
| `Video_BPP`, `Video_WantedQuality`, `Video_RealQuality`, `Video_AutoAdjustQuality` | 32, 2, 2, 1 | qualité des vidéos |
| `TexturesFile`, `TexturesQuality`, `TexturesCompressed` | `Tex16.cnt`, 16, 0 | banque de textures 16 bits non compressées |

## 5. Pour mémoire : détails utiles

- Échelle des couleurs : 0x80 = 1,0 après le × 2 final ; ne pas « corriger » la luminosité en retirant un × 2.
- Les captures de la HD sont plus claires et plus contrastées que l'original : MLAA, correction du rouge, rendu des
  textures 16 bits, et surtout ombres et glow absents du PC/Mac. Une comparaison de fidélité doit se faire avec le PC
  ou le Mac, pas avec la HD.
- L'ordre `.gbar` des couleurs de sommets de la PS3 vient de l'ordre gros-boutiste ARGB des `D3DCOLOR` : le même
  problème que celui des données du Mac, déjà réglé chez nous.

**Vérifié (Intro_15)** : le décor n'est pas éclairé (LIGHTING 0) ; sa couleur est RLI × texture sur l'étage 0, puis
MODULATE2X × rampe de la carte d'éclairage sur l'étage 1 (texture 256×256 noir→blanc, coordonnée V = `d_xLightMapU`) :
la correction des normales ne le touche pas. La table de surbrillance est identique à l'instantané de l'original.
Profondeur : D32_SFLOAT sur Apple (pas de D24S8), plan proche 0,25, précision équivalente à 24 bits.

## 6. Sources Xbox 360 et exécutable déchiffré (14 déc. 2026)

- **Copies Xbox 360 complètes** : `RaymanXBLA_Extracted/psm/` contient les mêmes 128 sources que la PS3 (moins
  `blendTexs.psh` et `copy_quarter_depth.psh`), en fins de ligne CRLF. Les copies de la démo PS3 sont **tronquées** :
  quelques octets parasites remplacent la fin de chaque fichier (accolade finale, dernière ligne), défaut du
  déchiffrement. Prendre les copies Xbox 360 comme référence. `ShadowMap.psh` (4 tranches, § 4.1) et les sources
  `MLAA_*.psh` existent en texte seulement côté Xbox 360.
- **Table des nuanceurs chargés** (`Default.exe`, fonction de chargement vers 0x8220f798) : le moteur HD charge
  par leur nom tous les effets Xbox (Glow, AutoGlow, AutoGlow0, Mirrors, effect1, Edge1/2, Blur, BW, Grey,
  Negative), les combinaisons de couches, `C_NOOV_SOFT`, `shadowmap`, `shadowblur`, `shadowblendscene`,
  `redcorrection`, `copy_depth`, `copysceneanddepth`, `loading` et les trois passes MLAA, chacun dans un champ de
  la même structure. Les effets Xbox de 2003 sont donc présents dans le moteur HD, pas seulement dans les fichiers.
- **Fichier de réglages par niveau `.spc`** (lecteur HD vers 0x822b1300 ; Xbox 2003 vers 0x6cd00 de `Default.xbe` ;
  absent du PC et du Mac). Texte : `SPC v2`, une section `[Gamma]` (trois réels, R G B), une section `[Glow]`
  (deux réels), un nombre puis autant de noms de textures (`dossier\nom.tga`). **Les lignes commençant par `;` sont
  sautées** (vérifié dans les deux exécutables) : elles servent à désactiver une texture sans la retirer.
  La HD n'en livre aucun ; la version **Xbox de 2003** (`Rayman 3 - Hoodlum Havoc (Europe)…/extracted/gamedatabin`)
  en a **59, un par niveau**.
  - **[Gamma] = étalonnage de l'éclairage précalculé.** Xbox 2003 : valeurs gardées en 0x1f39c4…cc ; si les trois
    valent 1, tables identité ; sinon trois tables de 256 entrées, table_c[i] = 255 · (i/255)^(1/g_c). Elles sont appliquées
    dans une conversion des couleurs ISI (4 composantes 16 bits) en ARGB (Xbox vers 0x51800, appelée une fois, à la
    construction des éléments géométriques, vers 0x5e6e8). Pour chaque sommet :
    1. R, G, B bornés à [0, 255], puis c²/255 × atténuation (atténuation bornée à 1) : même calcul que
       `ISI_ColISIToRGBForLightmapWithoutTexture` du Mac (`src/isi/isi.c`) ;
    2. **retouche TSL fixe** (fonction vers 0x51530, arguments 0,85 ; 10 ; 1,4) : conversion RGB → teinte,
       saturation, luminosité (formule TSL classique, L = (max + min)/2), puis
       **L' = borne(0,85 · L + 10/255, 0, 1)** (contraste réduit de 15 %, noirs relevés d'environ 4 %, blancs
       plafonnés vers 0,89) et **S' = min(1,4 · S, 1)** (saturation + 40 %), teinte inchangée, retour en RGB
       (fonction vers 0x51490, teinte ± 120°). Cette retouche ne dépend pas du `.spc` : elle s'applique toujours ;
    3. table gamma du canal ;
    4. alpha × constante, puis rangement ARGB.
    La HD garde les mêmes constantes (0,85 ; 10 ; 1,4 dans la fonction vers 0x821e4f10). Effet d'ensemble : un
    éclairage précalculé **plus saturé, moins contrasté** que sur PC/Mac, puis assombri et teinté par niveau.
    g < 1 assombrit le canal : 0,8 0,8 0,8 (le cas le plus courant) assombrit les
    tons moyens ; Swamp_82 (0,3 0,75 0,85) retire presque tout le rouge, d'où une nuit bleue ; BonusTXT et menumap
    valent 1 1 1. C'est un **étalonnage de couleur par niveau, propre à la Xbox**, que le PC et le Mac n'ont pas. La HD
    garde le code (valeur en 0x82837fa4, lue vers 0x821e5788) mais, sans fichier, reste neutre.
  - **[Glow]** : deux réels passés au glow (46 niveaux sur 59 : 0,2 et 0,1 ; 0 0 coupe le glow : BonusTXT, Fact_22,
    menumap, les trois Sk8 ; HD sans fichier : 0,3 et 0,12). Rôle probable : intensité et seuil de
    `AutoGlow`/`Glow` (§ 3.5), à confirmer dans le code de la passe.
  - **Liste** : chaque texture active reçoit le drapeau 0x8000 (champ +0x70 de la texture HD) : ce sont les textures
    qui « brillent ». **65 textures distinctes actives** sur l'ensemble des niveaux, la plus fréquente étant
    `charact\newredlum.tga` (lum rouge, 38 niveaux) ; puis les effets du Knaar_60 (rayons, flammes), les sk8, la
    lune et les vitraux des marais, les étoiles filantes de wood_11, etc. Les noms sont ceux des textures du jeu
    (même arborescence que le PC/Mac) : la liste peut s'appliquer telle quelle à nos données.
  - Pour nous : lire les `.spc` **depuis l'extraction Xbox de l'utilisateur** (jamais copiés dans le dépôt), comme
    les vidéos PC. Le gamma s'applique sans nouvelle passe de rendu (tables dans la conversion des RLI) ; le glow
    demande la chaîne de passes (`plan_ameliorations.md` § 5).
  - **Écrit** (`port/glue/r3_xbox_grading.c`, réglages `XboxGrading` et `XboxDataDir`) : retouche TSL puis courbes,
    appliquées aux couleurs déjà converties par le code du Mac, aux deux endroits où le GLI les calcule
    (`gli_v7.c`, `gli_v12.c`), **y compris le tableau des couleurs de carte d'éclairage** de `gli_v12.c` : c'est lui
    qui colore le décor (sans lui, seuls les objets changeaient). Mesure sur mount_4x (moyenne R G B d'une capture) :
    Mac 95 93 112 ; retouche TSL seule 76 76 112 ; avec `mount_4x.spc` 59 72 111. Écart connu : la Xbox partait
    d'une seule conversion (composantes au carré × atténuation) ; ici la conversion du Mac est gardée, qui met déjà
    au carré le tableau des cartes d'éclairage mais pas celui des objets. Pas encore comparé à une capture Xbox.
- Les noms `g_f…`/`g_v…` (contraste, saturation, profondeur de champ, distorsion, contour, fourrure, rayons X…)
  présents dans l'exécutable appartiennent à une bibliothèque commune d'Ubisoft : aucun nuanceur de Rayman 3 HD
  ne s'en sert.
