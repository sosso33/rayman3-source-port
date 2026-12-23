# Plan : améliorations simples, restauré et mode remaster (2026-12-13, revu le 2026-12-14, états mis à jour le 2026-12-23)

*[English version](en/plan_ameliorations.md)*

**But.** Prévoir, sans rien activer par défaut, les options qui viendront une fois le jeu de base stable, sur le
modèle d'OMK : le jeu exact par défaut, puis des **améliorations simples** (désactivées par défaut), puis un
**mode remaster** à packs. Ce plan dit ce qu'on peut reprendre des autres versions, ce qu'on peut ajouter, et dans
quel ordre. État au 23 décembre : écran large, résolution libre, vidéos PC, Xbox et HD faits ; textures remplaçantes
des packs faites ; « restauré » : étalonnage, glow, reflets flous, contours des cages et gouttes sur l'objectif faits ;
jeu de niveaux HD converti, expérimental. Le reste est à faire (§6).

**Règles qui ne changent pas.**
- Rien d'Ubisoft dans le dépôt : ni textures, ni sons, ni vidéos, ni nuanceurs HD, ni code des mods tiers. Les
  packs sont **importés depuis les copies de l'utilisateur**, par un outil, vers un cache local de l'utilisateur
  (jamais dans le bloc-notes, jamais dans `build/` seul : ce qui est produit pour l'utilisateur doit survivre).
- Ne pas mélanger les **niveaux** de versions différentes **fichier par fichier** (un niveau pointe dans son
  `fix`) : les médias (textures, sons, vidéos) se substituent par nom ; un **jeu de niveaux HD complet** (fix
  compris) passe par un chargeur à part (§4.5), acceptable si le gain justifie le code.
- Les données des autres versions (HD, Xbox 2003, PC) sont **lues sur place** dans l'extraction de l'utilisateur
  (`XboxDataDir`, `PCVideosDir`…) ou importées dans son cache ; leurs exécutables se lisent en référence (hors
  dépôt), notre code est écrit en nos mots.
- Chaque option : une clé dans `Rayman3Port.ini`, valeur fidèle par défaut, forçable par `--set`, documentée avec
  ses limites et une paire de captures fidèle/amélioré.
- Les options lourdes doivent pouvoir être absentes d'une plate-forme (Vita : GXM, peu de mémoire).

## 1. Ce que contiennent les sources

| Source | Ce qu'elle apporte | Réutilisable | Étude |
|---|---|---|---|
| **Mac 1.0.2** (base) | niveaux de déc. 2003, menus en 512×384 ; textures = celles du PC, sauf 108 dont les zones transparentes sont remplies par prolongement des couleurs (pas de liseré sombre au filtrage) ; mêmes mipmaps que le PC | base de tout | `donnees_jeu.md`, `xbox_2003.md` §3 |
| **PC (GOG)** | vidéos Bink 320×400 meilleures que le Mac | déjà branché (`PCVideosDir`) | `portage_natif.md` « Vidéos » |
| **Better Rayman 3** (installateur Inno, mod de RibShark) | d'après ses chaînes : correctif écran large (`Rayman3.WidescreenFix`), pilote `dinput8` qui présente une manette XInput comme un périphérique DirectInput (sticks, gâchettes, boutons), `d3d8` → `d3d9` (dxwrapper), outil de réglage : résolution, qualité et compression des textures, trilinéaire, langue, **inversion des axes de caméra**, **zone morte**, qualité vidéo ; avertit que TnL casse des textures | **idées seulement** (correctifs binaires de l'exe PC) ; écran large déjà fait chez nous | ci-dessous |
| **Better Rayman 3 HD** (pack de MadderX3M, v1.1.0, 2,7 Go décompressé) | 2 044 images `.gf` rangées comme `tex32_1.cnt`/`tex32_2.cnt` (mêmes fichiers dans les deux), plus `vignette.cnt` (33 : écrans de chargement `loadingb_01…08`, titre, logo, `FRANCAIS`) ; « Rayman HD for PC v2.1 » + packs 4K ; tailles surtout 512 à 1 024, 67 en 2 048, 9 en 3 840 ; en-têtes GF 32 bits (1 155) et 24 bits (889) ; contient des `._*` (métadonnées macOS) à ignorer | **oui** : premier pack de textures du remaster | ci-dessous |
| **Rayman 3 HD PS3** (trial déchiffré) | 2 528 DDS (1 458 utilisés, surtout 512), vidéos Bink 1280×720, sons ATRAC3 48 kHz (bande ≈ 15 kHz), nuanceurs HLSL/Cg, `.dbg` | textures, vidéos, **sons** (seule source HD), algorithmes des effets | `format_dbg_hd.md`, `shaders_hd.md`, `son_hd.md` |
| **Rayman 3 HD Xbox 360** | mêmes textures/vidéos que la PS3, mais fichiers **intacts** (les copies de la démo PS3, nuanceurs compris, ont la fin de chaque fichier abîmée) ; `Default.xex` déchiffré (PowerPC, hors dépôt : `xbox360/Default.exe`), référence du moteur HD ; ombre à 4 cascades ; liste exacte des textures utilisées par niveau ; 12 succès (`ACH_*.png`, `ArcadeInfo.xml`) ; sons XMA2 sans gain | vidéos et textures (copie propre), conception des ombres | `hd_xbox360.md`, `son_hd_xbox360.md` |
| **Contenu propre à la HD** | `artbook/` (34 images), `keygendoors/`, invites de manette `controller_x360_*`, `controller_ps3`, menus `mnu_gen_*`/`mnu_xb512_*` par langue, écran de chargement à barre | images seulement ; la logique (galerie, succès) n'est pas dans notre code | à inventorier |
| **Effets de la Xbox 2003**, décrits dans les commentaires des nuanceurs HD | Glow/AutoGlow, Mirrors (reflet flou), relief d'eau (`texbem`), contours, flou, noir et blanc | réécriture de notre côté, comme « restauré » | `shaders_hd.md` §3.5 |
| **Xbox 2003** (`Rayman 3 - Hoodlum Havoc (Europe)…/extracted`) | 59 fichiers `.spc`, un par niveau : étalonnage RGB de l'éclairage précalculé, 2 réglages du glow, liste des textures lumineuses (65 distinctes actives) ; **177 textures deux fois plus fines que sur PC/Mac** (même dessin, DXT sans mipmaps) ; `Default.xbe` (x86, lisible) ; nuanceurs compilés `.xpu`/`.xvu` (rien de plus que les sources HD) | étalonnage par niveau (« restauré »), liste du glow, textures ×2 | `shaders_hd.md` §6, `xbox_2003.md` |

Ce qui **ne se réutilise pas** : les exécutables (HD, PC, mods), les nuanceurs tels quels (réécrits en GLSL, en
nos mots), les DLL de Better Rayman 3. Les niveaux HD ne se mélangent pas **fichier par fichier** avec ceux du Mac
(un niveau pointe dans son `fix`) ; charger **un jeu de niveaux HD complet** (fix compris) est une autre question,
ouverte : voir §4.5.

## 2. Déjà fait ou presque

| Fonction | État |
|---|---|
| Résolution libre jusqu'à la 4K | fait (`Width`/`Height`), 4K à 60 i/s sur M3 |
| Écran large « Hor+ », 2D gardée en 4:3 | fait ; `Stretch2D=1` rend l'étirement d'origine |
| Vidéos PC Bink à la place des films Mac | fait (`PCVideosDir`, `VideoSource=mac`) |
| Trilinéaire | option du jeu (`TriLinear`) |
| Cadence libre, synchronisation adaptative | moteur en temps réel ; cadence au-delà de 60 i/s **non validée** pour la logique |
| Son 3D, interpolation des animations près de la caméra | dans le moteur |
| Données PC complètes | fait (`R3_DATA_DIR`, `.cnt` fusionnés) |
| Tampon arrière séparé de l'image d'échange | fait : base pour la résolution interne et les passes plein écran |
| Étalonnage Xbox de l'éclairage précalculé (restauré) | fait : `XboxGrading=1`, `XboxDataDir` (§4.3) |
| Chargement d'un niveau HD (mount_4x, fix et menumap HD) | prototype : `tools/loader/hd_to_mac.py` (§4.5) |

## 3. Palier 1 : améliorations simples (`[Ameliorations]`, tout à 0 par défaut)

Classées par rapport gain/coût. « S » = quelques heures, « M » = un ou deux jours, « L » = étude d'abord.

| Option | Coût | Comment | Limites |
|---|---|---|---|
| `Anisotropy` (1–16) | S | champ du `VkSamplerCreateInfo` | aucune |
| `MSAA` (1/2/4/8) | S–M | cible multi-échantillons résolue en fin de passe ; **alpha-to-coverage** pour les feuillages à test alpha | coût GPU ; le `discard` du test alpha reste à garder hors couverture |
| `RenderScale` (0,5–2) | S | résolution interne ≠ fenêtre, mise à l'échelle à la présentation (le tampon arrière l'est déjà) | 2D à composer à la taille finale pour rester nette |
| `UIFilter` | S | filtrage linéaire des bitmaps 2D (polices, compteur) au lieu du plus proche | peut baver sur les polices à trames |
| `Mipmaps` (générées) | S | utile seulement pour les textures importées (Xbox ×2 sans mipmaps, packs) : Mac et PC ont déjà une chaîne complète (5 à 9 niveaux, identiques) | aucune pour les données d'origine |
| `Gamma`, `Saturation`, `RedCorrection` | S | passe plein écran finale (formule `redcorrection` de la HD décrite dans `shaders_hd.md`) | demande la chaîne de passes (§5) |
| `SkipLogos` | S | sauter Ubi/Feral/Zonic au démarrage | aucune |
| Manette SDL3 : `InvertCameraX/Y`, `DeadZone`, `Rumble` | M | inspiré de Better Rayman 3 ; vibrations via les fonctions FFB/IPT du jeu | relever d'abord les appels IPT de retour de force |
| `ButtonPrompts` (clavier / Xbox / PlayStation) | M | remplacer les textures d'invites par celles de l'utilisateur (images HD `controller_*` importées) | dépend de l'import (palier 2) |
| `AA=FXAA/SMAA` | M | passe plein écran ; SMAA 1x remplace la MLAA de la HD (tables libres) | chaîne de passes (§5) |
| `SoftParticles` | M | lier la profondeur pendant les dessins transparents, fondu par écart (`c_noov_soft`) | profondeur lisible (§5) |
| `HUDAnchor` (bords en 16:9) | L | ancrer compteur/jauges aux bords au lieu du 4:3 centré | la 2D et les objets 3D superposés partagent un espace : à faire élément par élément |
| `FrameRate` 120/144 | L | mesurer d'abord la logique (sauts, physique, IA, caméra) à 60/120/144 i/s | risque de comportements différents : laisser 60 par défaut |
| `AnimSmoothing` (interpolation à toute distance) | L | forcer l'interpolation des clés que le moteur coupe au loin | trouver le critère de distance dans le moteur |
| `DrawDistance` | L | élargir l'activation des secteurs ou les distances de niveau de détail | peut réveiller des objets que l'IA suppose éteints |

## 4. Palier 2 : mode remaster (`[Remaster]`, `Dir=` le dossier de cache, tout à 0 sauf préréglage)

### 4.1 Packs de données (substitution par nom)

1. **Textures.** Ordre de priorité, le premier trouvé gagne : pack de l'utilisateur (dossier libre) → Better
   Rayman 3 HD → textures HD (PS3 ou Xbox, converties) → données du jeu.
   - Crochet unique : là où une image GF est lue depuis un `.cnt` (`port/r3_cnt.c`, `R3_fopen`), chercher
     d'abord `<Dir>/textures/<chemin dans l'archive>` (casse ignorée).
   - **Garder les dimensions d'origine dans les structures du jeu** (`GLI` : largeur, hauteur, UV, sprites en
     points) ; seule l'image envoyée au GPU est plus grande. À vérifier sur les bitmaps 2D et les polices, qui
     peuvent dépendre de la taille en points.
   - Alpha : vérifier que le seuil du test alpha et les bords des feuillages tiennent après agrandissement.
   - Mémoire : 2,7 Go de pack. Compresser à l'import (BC7/BC3 sur ordinateur) dans le cache, mipmaps comprises.
     Hors de portée de la Vita.
   - Outil `tools/remaster/import_textures.py` : lit le pack (en ignorant `._*`), les DDS PS3 ou les `.btf`/`.bhf`
     Xbox (niveau 0 retourné, `hd_xbox360.md` §3), écrit le cache et un rapport (textures couvertes, manquantes,
     tailles).
   - Contrôle : comparer textures du pack et originales (taille, recadrage, retournements comme `lan_backsky01`),
     et faire une planche fidèle/remaster par monde.
2. **Interface et polices.** `polices.gf`, `engmenu.gf`, `texts/typoray3` du pack ou de la HD ; menus HD par langue
   si leur découpe correspond aux menus Mac (à vérifier image par image : la HD a refait certains menus).
3. **Écrans de chargement.** `vignette.cnt` du pack (`loadingb_01…08`, titre) ; écrans HD sinon.
4. **Vidéos HD.** Les 12 Bink 1280×720 (copie Xbox de préférence : fichiers intacts) remplacent les films de même
   nom ; les autres restent PC. Le lecteur ffmpeg les lit déjà ; vérifier l'ordre des 5 pistes de langue.
5. **Sons HD.** Plan détaillé dans `son_hd.md` §6 : import ATRAC3 → FLAC 48 kHz dans le cache, substitution de
   l'échantillon seulement, repères gardés du Mac, 17 sons de longueur différente laissés au Mac.

**Pack combiné (possible, pas obligatoire).** Un script assemble, à partir des copies que l'utilisateur lui indique
(Mac, PC, Xbox 2003, HD Xbox 360/PS3, Better Rayman 3 HD), un pack unique écrit dans son dossier (jamais dans le
dépôt), avec un rapport de provenance par fichier. Intérêt : un seul dossier à donner au jeu, des choix faits une
fois (priorités, contrôles de taille, de format et d'orientation). Sources par élément, d'après les comparaisons du
14 décembre (`xbox_2003.md`, `hd_xbox360.md`, `son_hd.md`, `son_hd_xbox360.md`) :

| Élément | Fidèle (base) | Restauré | Remaster (premier trouvé) | Notes |
|---|---|---|---|---|
| Niveaux (`.lvl`/`.ptr`, fixe) | Mac (déc. 2003) | — | Mac ; jeu HD complet plus tard (§4.5) | jamais mélangés fichier par fichier |
| Réglages par niveau | — | `.spc` Xbox 2003 (étalonnage, glow, textures lumineuses) | idem | lus sur place, déjà branché (`XboxDataDir`) |
| Textures des niveaux (1 399 noms) | Mac (= PC, mêmes mipmaps, zones transparentes remplies) | Mac + **177 textures Xbox ×2** (personnages surtout) | Better Rayman 3 HD (1 225 plus grandes, sans compression) → HD (DDS) → Xbox ×2 → Mac | même dessin partout ; à l'import : orientation contrôlée (quelques DDS HD retournées), remplissage sous l'alpha nul comme le Mac, mipmaps calculées, compression BC7/BC3 |
| Icônes des menus (`menu\mnu_*`, 128) | Mac | Mac (Xbox identique) | Better Rayman 3 HD (512) → HD (128 à 512) → Mac | |
| Cadre de menu `mnu_gen` | Mac (`menupc`, 512) | Mac | HD (1 024) ou Better Rayman 3 HD (1 024) | à comparer à l'œil : découpe identique requise |
| Polices (`typoray3`, `polices`, `alphabet`, `font1`) | Mac | Mac | HD (`typoray3` 512) → Mac | `polices` et `alphabet` : même taille partout |
| HUD (`l1`…`l5`, `engmenu`, `overlight`) | Mac | Mac | Mac (aucune source plus fine) | |
| Écrans de chargement (`loadingb_01…08`, 640×480) | Mac | Mac | Mac ; **option** : Better Rayman 3 HD (3 840×2 160, **redessinés** en 16:9) ou fond unique HD (1 280×720 + barre) | le pack n'agrandit pas : il remplace par de nouvelles images |
| Écran titre `Rayman3_xx` | Mac (640×480) | Mac | HD (1 280×720, par langue) | |
| Vidéos | PC Bink 320×400 (mieux que le Mac 320×240) | **Xbox 2003** 640×480 WMV2, son PCM 44,1 kHz non compressé, 5 langues | HD 1 280×720 (12 films, copie Xbox 360 intacte) → Xbox 2003 640×480 (les 9 autres : `balloon`, `brkplier`, `bulb`, `crzplier`, `hammer`, `harry`, `james`, `satyr`, `toilet`) → PC | montages différents : intro 165,8 s (PC/Mac), 158,4 s (Xbox), 156,7 s (HD) ; 25 i/s (Xbox, PC) contre 30 (Mac, HD) ; un film se prend entier (image et pistes de langue d'une même source) |
| Sons | Mac (PCM 16 bits en mémoire, Ubi ADPCM en flux, 11/22 kHz) | Mac | PS3 (ATRAC3 48 kHz, plan `son_hd.md` §6, 17 sons de longueur différente laissés au Mac) | Xbox 2003 (Xbox ADPCM, mêmes fréquences, sons en mémoire compressés) et Xbox 360 (XMA, mêmes fréquences) : rien de mieux |
| Nuanceurs, effets | notre rendu | nos réécritures des effets Xbox | idem | rien d'Ubisoft n'est copié |

Outil : `tools/pack/r3pack.py`, mode d'emploi et contrôles dans `packs.md` (ordre des octets des niveaux au choix). Le pack combiné vaut surtout pour les textures et les vidéos, où plusieurs sources se recouvrent ; pour le reste
(une seule source utile par élément), la lecture sur place suffit.

### 4.2 Effets poussés

| Effet | Source de l'algorithme | Coût |
|---|---|---|
| Ombres dynamiques à cascades (2–4 tranches, PCF) | `ShadowMap` Xbox 360 (`shaders_hd.md` §4.2) | L : passe de profondeur des personnages (`GLI_g_bSendingACharacter`), lumière principale du secteur |
| Bloom / Glow | `GlowSimple`, Glow Xbox 2003 | M |
| Reflets flous des miroirs, relief d'eau | `Mirrors`, `effect1` Xbox 2003 | L : retrouver les drapeaux de matériau (`ulReflectionType`) |
| Occlusion ambiante, éclairage par point | aucun (création) | L : l'éclairage est précalculé dans les sommets |

### 4.3 « Restauré » (à part : ni amélioration ni remaster)

Ce que la version Xbox de 2003 faisait et que le PC/Mac n'a pas. Comme dans OMK, c'est l'intention d'origine d'une
autre version, désactivée par défaut. Sources : les `.spc` et `Default.xbe` de la Xbox, les nuanceurs HD (qui
reprennent ceux de 2003), le `Default.xex` HD (`shaders_hd.md` §3.5 et §6).

| Élément | État | Ce qu'il faut |
|---|---|---|
| **Étalonnage de l'éclairage précalculé** : retouche TSL fixe (L' = 0,85 L + 10/255, S' = 1,4 S) puis courbes R, G, B du `.spc` du niveau | **fait** (`XboxGrading`, `XboxDataDir`, `port/glue/r3_xbox_grading.c`), vérifié sur mount_4x | comparer à une capture de la vraie Xbox ; reproduire la conversion Xbox des objets (composantes au carré) si l'écart se voit |
| **Glow / AutoGlow** sur les textures listées dans les `.spc` (drapeau 0x8000), réglages `[Glow]` du niveau | **fait** (`XboxGlow`, `port/render/common/r3_fx.c` ; `xbox_rendu.md` §3) | comparer à une capture de la vraie Xbox |
| **Miroirs flous** (`Mirrors`) | **fait** pour le flou (`XboxMirrorBlur` ; `xbox_rendu.md` §5) | constantes de correction de couleur de la Xbox à relever (neutres pour l'instant) |
| **`effect1`, `texbem`** | **fait** (`XboxLensDrops`) : ce sont des gouttes sur l'objectif, pas une distorsion d'eau (`xbox_rendu.md` §4.2) | rien pour l'eau `waterfx`, que le moteur Mac fait déjà ; chaleur `_heatfx` : aucun niveau ne l'emploie |
| Effets plein écran des séquences (flou, noir et blanc, gris, négatif, contours) | **en partie** (`XboxScreenFx`) : contours à la libération des cages ; gris, noir et blanc et négatif écrits, pas encore déclenchés par le jeu | les autres types lancés par les scripts (flou, effet réglable, second effet : `xbox_rendu.md` §4.3 et §7) |
| **Textures Xbox plus fines** : 177 textures (personnages surtout) en 256 au lieu de 128 sur PC/Mac | **fait** par les packs (profil `restaure` de `r3pack.py`, `packs.md`) | — |

### 4.4 Contenu HD (dernier, facultatif)

Galerie d'art (`artbook`, 34 images) et succès (12) : seules les images existent chez l'utilisateur ; menus et
conditions seraient à écrire de notre côté. Utile seulement si un menu de bonus du portage voit le jour.

### 4.5 Jeu de niveaux HD complet (à étudier)

Même moteur, même format relogé (`format_dbg_hd.md` §2). Écarts connus : 5 types avec un tampon de nom en plus
(états, comportements, animations, secteurs, cinématiques), textures en DDS (DXT1/5), ~17 % des modèles d'IA
retouchés, ordre d'allocation différent, `fix` différent. Source : la copie **Xbox 360** (fichiers intacts ; la
copie PS3 a la fin de chaque fichier abîmée).

Gains possibles : textures HD à leur place native (plus de question de dimensions), interface et menus pensés pour
le 16:9, corrections de 2012 dans les scripts. Risque principal : des scripts HD qui appellent des fonctions,
procédures ou champs d'IA absents du code Mac (succès, classements, manettes de console). Risque réduit : le
`Default.xex` Xbox 360 se déchiffre avec les outils de l'utilisateur, et c'est du PowerPC gros-boutiste comme le
Mac ; il devient la référence de ces fonctions (lecture seule, exécutable et désassemblage hors du dépôt, notre
code écrit en nos mots). Probablement sans symboles : appariement avec les fonctions Mac nommées par les tables
d'IA (même ordre attendu, entrées HD en plus), les chaînes et les appels.

Mesures à faire avant de décider :
1. tailles des 242 types du `.dbg` contre nos en-têtes : liste exacte des dispositions à traduire autrement ;
2. identifiants de fonctions, procédures, conditions et champs d'IA utilisés par les niveaux HD et absents des
   tables Mac (`tools/ai_usage.py` appliqué aux données HD) ;
3. nature des retouches d'IA (comparaison des arbres appariés par `tools/hd/noms.py`) : corrections, adaptations
   console, contenu nouveau ;
4. ce que référencent `fix` et les menus HD (taille d'écran 1280×720, invites de manette, sons absents du Mac).

**Résultats des mesures 1 et 2 (2026-12-14, données Xbox 360, 115 zones).**

*IA* (`tools/hd/ia_hd.py`, sortie `build/hd/ia_hd.json`). Nœuds HD localisés exactement par le `.dbg`, nœuds Mac
par walk.py ; arbres de même forme, uniques dans leur zone, comparés paramètre par paramètre.
- Numérotation **identique** pour les mots-clés, conditions, opérateurs, fonctions, méta-actions et champs
  (plus de 350 000 nœuds comparés, aucun écart). Aucun type de nœud nouveau.
- Procédures : **une procédure insérée à l'identifiant 97** (groupe traité par `fn_p_stMiscProcedure`) ; tout
  identifiant Mac ≥ 97 vaut +1 en HD. Un chargeur HD doit recaler ces identifiants (ou la table être étendue).
- **Nouveau en HD : 3 procédures, 1 fonction.**
  - procédure HD 97 : 1 appel (raz_map) ;
  - procédures HD 877 et 878, après la fin de la table Mac : 68 et 136 appels dans 35 et 49 zones, avec des
    arguments constants (877 : 10 et un événement son ou une variable ; 878 : 2 à 6, puis un perso ou une
    variable). Vraisemblablement les succès et statistiques, à confirmer dans le `Default.xex` ;
  - fonction 451, vide dans la table Mac : 2 appels (fix, menumap).
- 2 procédures que la table Mac contient sans qu'aucun niveau Mac les utilise servent en HD (ids Mac 100 dans
  fix, 207 `fn_p_SetMechanicSpeedVector` dans raz_map) ; la procédure Mac 684 (4 appels dans fix) disparaît.

*Dispositions* (`tools/hd/tailles_hd.py`, sortie `build/hd/tailles_hd.json` ; appariement par nom, contrôlé par
les nombres d'instances par zone, puis vérification à la main des principaux types restants).
- Mêmes tailles pour tout le reste vérifié : objets, matériaux, lumières, transformations, octree, graphes, points
  de passage, animations (images, canaux, quaternions, NTTO), géométrie, esprits, familles, IPO…
- Tailles différentes, donc dispositions à traduire autrement : `State` (+80), `Comport` (+256), `Anim3d` (+80),
  `Sector` (+252), `Cine` (+224) [noms de mise au point] ; `Texture` 336 contre 204 ; `TxtFont` 4 836 contre
  4 786 ; `ColIndexedTriangles` 36 contre 32 (à confirmer) ; `ZdxList` 16 contre 12 (peut-être un autre type).
  Une même taille ne prouve pas une même disposition : à contrôler au chargement (comme pour les données PC).
- **Le contenu diffère aussi** : les tailles des niveaux ne s'expliquent pas par ces types. Exemples : mount_4x a
  la même géométrie (index, couleurs, UV, clés d'animation identiques à quelques octets près) mais un octree de
  collision recalculé (la géométrie de collision, elle, ne change que dans quelques niveaux : mesures 3 et suivantes, ci-dessous) ;
  snipe_00 +54 %, fact_22 +26 %, menumap +20 %, intro_10 +11 % ;
  la plupart des niveaux −5 à −8 %. Un jeu de niveaux HD est donc un autre contenu : pas de comparaison possible
  avec les captures Mac, vérification en jouant.

**Prototype de chargement : mount_4x HD dans le portage natif (2026-12-14).** Le niveau HD (avec le fixe et le
menumap HD, que le jeu charge avant) se charge et se joue 60 s sans erreur ; image à l'écran semblable au Mac
(textures prises dans les archives Mac par nom). Chaîne :
1. `walk.py ZONE --hd` (dispositions `tools/loader/hd_layouts.py`) : fixe, menumap, mount_4x et transitions typés à
   **100 %** ; `tools/loader/hd_check.py ZONE` : chaque cible typée tombe au début d'une allocation `.dbg` du bon
   type (oracle HD).
2. `tools/loader/hd_to_mac.py NIVEAU` : convertit les zones HD en disposition Mac (`build/hd_mac/`, hors dépôt) ;
   le chargeur existant les lit sans changement : `walk.py --data=…` 99,7 % (le reste : matériaux devenus
   orphelins), `translate.py` 0 erreur, chargeur C (`ldrtest`) **identique octet pour octet** à la référence.
3. Écarts trouvés en chemin, en plus de ceux mesurés plus haut :
   - répertoire du fixe : 66 entrées de mise au point au lieu de 64, second jeu de polices (FontRay, FontPADRay),
     liste des vidéos de 264 octets, 207 poignées de textes et 100 matériaux de menu (manettes, classements, galerie
     d'art insérés : tables remises dans l'ordre Mac par correspondance de noms et de numéros) ; les niveaux HD
     écrivent dans cette table de matériaux, le Mac non ;
   - polices : nom de 50 octets avant chaque `TXT_tdstFont` ;
   - triangles de collision : 4 octets en fin (36 au lieu de 32) ;
   - listes de faces de l'octree : nombre de 16 bits **petit-boutiste** (seule donnée non retournée vue) ;
   - décalages des événements sonores (non relogés) à recaler ;
   - fonction d'IA 451 (après la marque de fin de la table Mac) et procédures 97, 877, 878 : remplacées par des
     entrées factices vides (le natif saute l'appel) ;
   - pas de liste d'arêtes par face (`d_xListOfFacesEdges`) : les volumes d'ombre d'origine n'ont pas de données ;
     garde ajoutée dans le natif (`src/gli/gli_v7.c`, `#ifdef R3_NATIVE`), ombre des personnages absente.
4. Limites du prototype : textes du menu illisibles (polices et poignées de textes HD), menus HD non repris,
   correspondance des textes approchée, sons et textures Mac, un seul niveau joué brièvement.

**Jeu complet (14 décembre 2026).** Les 59 niveaux HD se convertissent et se relisent sans erreur ; 10 essais en jeu
sans plantage ; intégré aux packs (`r3pack.py --jeu=hd`, `packs.md`). Restent les textes, l'ombre des personnages et
les succès.

**Mesures 3 et suivantes (14 décembre 2026)** : `hd_niveaux.md`. IA : 92 % des comportements identiques, l'essentiel
des retouches sert les succès et la manette ; collision et géométrie ne changent nettement que dans 5 niveaux (fact_22,
snipe_00, intro_10, intro_15, menumap), sans différence visible nette aux endroits essayés. Gain faible : option
expérimentale, pas d'investissement pour l'instant ; les succès HD peuvent inspirer des succès du portage.

**Conclusion provisoire.** Côté IA, le surcoût est petit (recalage d'un identifiant, 4 entrées à écrire d'après le
`Default.xex`). Côté chargeur, une dizaine de types à variante HD, plus les textures DDS. Le risque restant est
dans le contenu reconstruit (collision, niveaux modifiés) et dans le moteur HD lui-même (rendu 720p, menus) :
à évaluer avec un premier chargement d'un niveau HD.

**Suite possible, si l'on décide d'aller vers un jeu HD complet** (sinon le prototype reste un outil d'étude) :
1. polices et textes du menu (second jeu de polices, 207 poignées) ;
2. listes d'arêtes recalculées au chargement, pour rendre l'ombre d'origine des personnages ;
3. procédures 97, 877, 878 et fonction 451 écrites d'après le `Default.xex` (probablement succès et statistiques) ;
4. textures HD (DDS/`.btf`) à leur place native, puis sons HD ;
5. passage de tous les niveaux par `hd_to_mac.py` et `walk.py`, puis parties de contrôle.

### 4.6 Au-delà de toutes les versions (idées nouvelles)

Rien de ceci n'existe sur PC, Mac, Xbox ni HD. Chaque idée s'appuie sur ce que l'étude a établi
(`shaders_hd.md`, code du GLI). La version PC/Mac du portage a déjà un mode photo : il n'est pas repris ici.

| Idée | Apport | Appui | Coût |
|---|---|---|---|
| Éclairage précalculé en précision flottante | toutes les versions réduisent la RLI (16 bits par composante) à 8 bits par sommet avant le × 2 : bandes dans les dégradés sombres ; garder le flottant jusqu'au nuanceur | conversion ISI (`isi.c`), uber-shader | M |
| Étalonnage réglable en direct | retouche TSL et courbes faites dans le nuanceur : réglage par niveau en jeu, sauvegarde dans un `.spc` à nous, bascule Mac / Xbox sans recharger | `shaders_hd.md` §6, étalonnage Xbox déjà écrit (§4.3) | S–M |
| Bloom guidé par les données | masque émissif = liste `.spc` + couches additives (`_ad`, couches `A`/`AVT`) ; chaîne de flou à plusieurs niveaux au lieu du flou en croix de 2003 ; couvre aussi les niveaux sans liste | liste `.spc`, nommage des couches | M |
| Brouillard par pixel | même formule linéaire, sans le « saut » des grands polygones (sols, ciel) dû au calcul par sommet | `shaders_hd.md` §2.3, `r3_fixed.*` | S |
| Lumières ponctuelles vraies sur les personnages | le moteur ramène chaque ponctuelle à une directionnelle par objet (`GLI_vSendObjectToLights`) ; éclairage par pixel avec portée et atténuation | `gli_v11.c`, uber-shader | M–L |
| Cadence élevée par interpolation | logique gardée à 60 i/s ; le rendu interpole matrices des objets et caméra entre deux états (120/144 Hz) ; plus sûr que d'accélérer la logique (§3 `FrameRate`) | capture des matrices au niveau du GLI | L |
| Champ de vision réglable | au-delà du Hor+ : ultra-large, confort | matrice de projection | S |
| « Mirror mode » | entrée du menu de débogage de l'exécutable HD ; si c'est un monde inversé gauche-droite, mode de jeu tout fait | sens à vérifier (peut être l'affichage des miroirs) | S, à vérifier |
| Reflets plus nets | miroirs plans à la résolution native, flou croissant avec la distance au lieu du flou fixe Xbox | `Mirrors` 2003, miroirs du Mac (`hie.c`) | M |
| Réverbération par secteur | réverbération par zone (grottes, intérieurs) à partir des secteurs sonores | secteurs (`sct`) | L |

Priorités proposées : brouillard par pixel (S, visible tout de suite) ; précision flottante et étalonnage réglable
(dans la suite de l'étalonnage Xbox) ; bloom guidé par les données (le glow de 2003 en mieux).

## 5. Fondations à poser maintenant (petites, sans rien changer à l'image)

1. **Sections du `.ini`** : `[Ameliorations]`, `[Remaster]` (avec `Dir`), `[Restaure]`, lues par
   `win32_config.c` ; `All=max` pour le palier 1 comme OMK, jamais d'effet sur le remaster ; une touche pour
   basculer fidèle/remaster en jeu.
2. **Chaîne de passes du rendu** (abstraction, pas d'appel Vulkan hors du dorsal) : scène dans une image couleur +
   profondeur **échantillonnables**, puis 0 à n passes plein écran avant la présentation. Sans option active :
   zéro passe, image identique.
3. **Crochet de textures** dans le chemin `.cnt` (§4.1), sans effet tant que `Dir` est vide.
4. **Outil d'import** hors du jeu, cache dans le dossier de l'utilisateur.
5. **Captures fidèle/amélioré** automatisées (`r3_png.c`, niveau chargé par `R3_LEVEL`) pour chaque option.

## 6. Ordre proposé

| Étape | Contenu | État | Pourquoi à ce rang |
|---|---|---|---|
| A | §5.1, §5.3 + anisotrope, `SkipLogos`, `UIFilter` | à faire | coûts minimes, posent les crochets |
| B | Import du pack Better Rayman 3 HD + écrans de chargement | **fait** pour les textures (`r3pack.py`) ; écrans copiés dans le pack mais pas encore lus | gain visuel le plus grand pour le moins de code |
| C | MSAA + alpha-to-coverage, `RenderScale` | à faire | qualité d'image générale |
| D | Manette SDL3 complète (axes, zone morte, vibrations, invites) | à faire | confort, attendu par les joueurs |
| E | **Restauré, première part** : étalonnage Xbox | **fait** | sans passe de rendu, données déjà là |
| F | Brouillard par pixel ; éclairage précalculé en flottant ; étalonnage réglable en direct (§4.6) | à faire | prolongent l'uber-shader et l'étalonnage |
| G | Chaîne de passes (§5.2), puis SMAA, gamma/couleur, particules douces | passes d'effets **faites** (`r3_fx.c`) ; le reste à faire | une fois la chaîne en place, chaque effet est court |
| H | Glow (liste `.spc`, puis bloom guidé par les données), miroirs flous, gouttes sur l'objectif | **fait**, sauf le bloom guidé par les données | demandent la chaîne de passes |
| I | Vidéos HD, sons HD | vidéos **faites** (`films/` du pack, `FilmsDir`) ; sons à faire | outils d'import déjà décrits |
| J | Ombres à cascades ; lumières ponctuelles vraies ; reflets plus nets | à faire | les plus lourds |
| K | Études : cadence par interpolation, interpolation lointaine, distance d'affichage, HUD ancré, champ de vision, « Mirror mode » | à étudier | demandent de lire le moteur |
| L | Jeu de niveaux HD complet (§4.5, suite) ; contenu HD (§4.4) ; réverbération par secteur | facultatif | prototype fait ; décision à prendre sur le gain |

## 7. Questions ouvertes

- ~~Sens des mipmaps Mac~~ : chaîne complète jusqu'à 1 × 1, la même sur PC (vérifié le 2026-12-14).
- ~~Les textures HD sont-elles refaites ?~~ Réponse (`xbox_2003.md` §3) : toutes les sources ont le même dessin.
  La HD est partie des textures Xbox (mêmes choix DXT1/DXT5) en les agrandissant ; le pack Better Rayman 3 HD est
  plus proche de la HD que de la Xbox, donc probablement tiré de la HD. Ordre de priorité proposé pour le
  remaster : pack Better Rayman 3 HD (sans DXT) → HD → Xbox ×2 → PC/Mac.
- Le pack Better Rayman 3 HD visait les données PC de 2003 : vérifier qu'il couvre les textures des niveaux Mac
  (rebinarisés en décembre 2003) et les 1 052 entrées Mac en plus.
- Les tailles en points des bitmaps 2D et des polices dépendent-elles de la taille de l'image chargée ?
- Étalonnage Xbox : juste ou non par rapport à une capture de la vraie Xbox (neige violacée avec la retouche seule) ?
- ~~Rôle exact des deux réels `[Glow]`~~ : lu dans `Default.xbe` (`xbox_rendu.md` §3). Effets plein écran : les
  types de script sont relevés, il reste à lire le second effet (`xbox_rendu.md` §4.3 et §7).
- « Mirror mode » du menu de débogage HD : monde inversé ou affichage des miroirs ?
- Jeu de niveaux HD complet : le gain (géométrie et collision plus riches de quelques niveaux, corrections de
  2012) justifie-t-il le chargeur et les fonctions d'IA à écrire ?
