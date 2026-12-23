# 8. Le rendu

*[English version](en/08-le-rendu.md)*

← [Sommaire](README.md) · précédent : [Menus 2D, cinématiques et vidéos](07-menus-cinematiques-videos.md) · suivant : [Le son](09-le-son.md)

---

## En bref

Le moteur dessine par une bibliothèque graphique interne, le **GLI**. Sur PC, le GLI parle à Direct3D 8, la
bibliothèque graphique de Windows, en n'utilisant que son « pipeline fixe » : pas de programmes de nuanceurs, des
réglages tout faits pour l'éclairage, le brouillard et le mélange des textures. Sur Mac, ce Direct3D 8 n'existait
pas : la couche IndirectX du portage le traduisait en OpenGL. C'est donc **Direct3D 8 fixe**, tel qu'IndirectX
l'imitait, que le portage doit reproduire ; ni la version Xbox ni la version HD.

Le portage natif garde intact tout le code du GLI. Il fournit à sa place un **faux Direct3D 8**, qui accepte les
appels du jeu, garde les textures et les états, et traduit chaque dessin vers une petite interface de rendu à lui. Un
**dorsal** réalise cette interface ; aujourd'hui il y en a trois : un dorsal vide, qui compte les appels, un dorsal
**Vulkan**, qui tourne sous macOS par MoltenVK, et un dorsal **GXM**, pour la PS Vita.

Le dorsal Vulkan émule le pipeline fixe par un seul couple de nuanceurs, paramétré à chaque dessin. Cette émulation a
d'abord coûté cher sur les processeurs graphiques d'Apple, qui dessinent par tuiles. Deux changements l'ont rendue
légère : ne garder le test de transparence que quand il sert, puis **spécialiser** le nuanceur pour chaque
combinaison de réglages. Le jeu tient 60 images par seconde en 4K sur un MacBook Air M3 d'entrée de gamme. Sur la
Vita, c'est le processeur qui limite : un **fil de rendu** à part lui a rendu une bonne part de son temps.

Le travail a surtout consisté à retrouver ce qu'IndirectX faisait de différent d'un vrai Direct3D : l'ordre des octets
des images, des capacités matérielles plus pauvres qui coupent certains effets de l'eau, un appel à pas nul qui aurait
été invisible sous Windows. Et à corriger des erreurs de décompilation qui ne se voyaient qu'à l'image : une eau
noire, des couleurs échangées, des surfaces qui clignotent.

Sur un écran large, la 3D montre plus de décor, et l'interface reste à sa forme d'origine, au centre. Par-dessus ce
rendu fidèle, le portage propose des **effets en option**, éteints par défaut, repris de la version Xbox de 2003
(halo des objets lumineux, reflets flous, teinte propre à chaque niveau…), et des textures plus fines fournies par un
« pack » que chacun fabrique avec ses propres copies du jeu.

## En détail

### Le GLI et ses voisins

`src/gli/gli.h` : bibliothèque graphique, matériaux, lumières, caméras, projection. Autour d'elle, d'après
`docs/decompilation.md` (vague 4, lot « affichage ») : GLD (périphériques et fenêtres de rendu), GLIDX8, TEX
(textures), GEO (géométrie), VIG (vignettes), HEA (chaleur), WAT (eau), SHW (ombres), PIC, LUM, M2D. Le chemin
Direct3D 8 lui-même est dans `src/gli/gli_dx8.c`, avec les tables de méthodes COM dans `src/gli/gli_dx8.h`.

`MAT_tdstTransformation` fait 0x54 octets, et non 0x50 comme le dit le template : tout ce qui suit une transformation
incluse est décalé de 4 dans `GLI_tdstCamera` et `GLI_tdstLight` (`src/gli/gli.h`).

### Ce que le GLI envoie à Direct3D 8

`docs/shaders_hd.md` §2.4 résume, d'après `GLI_DX8_vUseCurrentLightSet` :

| cas | sources du matériau | lumières |
|---|---|---|
| objet à RLI (couleurs précalculées par sommet) | diffuse et ambiante = couleur des sommets, émissive = matériau | diffuse × 0,5 |
| objet sans RLI | tout du matériau | diffuse × 0,5 |
| personnage | idem sans RLI ; diffuse × 0,75 ou × 0,5, émissive × 0,5 | × 0,5 ; ponctuelles ignorées ; type 8 : × 0,25 |
| sprite du monde, RLI sans lumière | éclairage coupé | — |

Les combinaisons d'étages : décor en `MODULATE`, carte d'éclairage en `MODULATE2X` sur l'étage 1 ; personnages et
surbrillance en `MODULATE2X`. Des lumières à mi-intensité multipliées par deux donnent le même résultat que la Xbox :
« les deux versions partagent la même échelle de couleurs » (même section).

Autres comportements d'origine, à garder (même document, « Points vérifiés sans écart ») : brouillard linéaire par
sommet, posé au démarrage ; début du brouillard extrapolé à densité nulle ; couleur du brouillard réduite de moitié
pour les personnages ; types de lumières 4, 5 et 6 jamais transmis.

* **Le chrome** est une sphère de reflet en espace caméra : coordonnées tirées de la normale, matrice de texture
  d'échelle 0,5 et de décalage 0,5 (§3.1).
* **Les ombres** sont des **volumes au gabarit**, construits par le processeur (`fn_vComputeNewVerticesForNode`,
  `src/gli/gli_shadowvol_v9.c`) ; le rendu n'a qu'à fournir le gabarit (§3.4).
* **La déformation et le morphing** sont faits par le processeur : rien à émuler (§3.2).

### Le relevé du menu

Avant d'écrire le dorsal, l'interface a été refondue d'après le relevé des appels du jeu sur 600 images du menumap
(`docs/portage_natif.md`, « Couche du portage », Rendu) : `DrawIndexedPrimitive` seulement, plus 14
`DrawPrimitiveUP` ; formats de sommets 0x144 (2D, environ 200 dessins par image), 0x352, 0x312, 0x112, 0x002 (volumes
d'ombre) et une déclaration à deux flux ; textures R8G8B8, A8R8G8B8, X8R8G8B8 de 128 à 512, 5 à 10 niveaux ; fusions
ZERO/ONE, SRCALPHA/INVSRCALPHA, DESTCOLOR/SRCCOLOR, ONE/ONE ; gabarit INCR/DECR pour les ombres ; brouillard
linéaire par sommet ; une seule lumière directionnelle.

Plus tard, un relevé sur onze niveaux n'a fait apparaître que les opérations de texture 1 à 5, et aucun état
`BUMPENVMAT` : les opérations non traduites (`PREMODULATE`, `BUMPENVMAP`, `BUMPENVMAPLUMINANCE`) ne sont **jamais
demandées**. Tout le code du jeu (`src/gli`, `src/wat`) ne pose que `DISABLE`, `SELECTARG1/2`, `MODULATE`,
`MODULATE2X`, `ADD` et `BLENDCURRENTALPHA`, toutes traduites (`docs/portage_natif.md`, « Risques pour la suite du
jeu »).

### L'interface de rendu du portage

`port/render/r3_render.h` est ce que reçoit un dorsal. Ses conventions :

* matrices de Direct3D (vecteur ligne), 16 flottants rangés ligne par ligne ;
* couleurs 0xAARRGGBB ; textures en B8G8R8A8, ou dans un format 16 bits de Direct3D si le dorsal l'accepte
  (`R3REN_TextureFormatSupported` : GXM oui, Vulkan et null non) ; l'émulation convertit les autres avant l'envoi ;
* énumérations de Direct3D 8 gardées telles quelles dans l'état ;
* coordonnées d'écran en points du tampon arrière, origine en haut à gauche, centres des points aux coordonnées
  entières (règle de Direct3D 8).

L'état compact du pipeline fixe (`R3REN_State`) porte fusion, profondeur, faces, gabarit, test alpha, brouillard,
éclairage et quatre étages de texture avec leurs échantillonneurs (`docs/portage_natif.md`). **Aucun code hors d'un
dorsal n'appelle une API graphique.**

Ce qu'un dorsal peut ne pas savoir faire est une **capacité**, interrogée par `R3REN_Supports` : partager la
profondeur du tampon arrière avec une autre cible, copier l'image en cours, appliquer les filtres d'écran de la Xbox.
Le code commun teste la capacité, jamais le nom du dorsal ; Vulkan et GXM ont les trois, null aucune
(`docs/portage_natif.md`, « Passes d'effets et glow de la Xbox »).

### Le faux Direct3D 8

`port/glue/d3d8.c` est compilé côté jeu : ses tables de méthodes sont à la place exacte où le code de référence les
appelle. Les ressources vivent en mémoire ordinaire (`Lock` rend un vrai pointeur). Les niveaux de texture modifiés
sont convertis et envoyés au premier dessin qui les lie ; l'état est reconstruit à chaque dessin ; `GetFrontBuffer`
est une relecture (en-tête du fichier ; `docs/portage_natif.md`).

**Les écarts d'IndirectX à reproduire** (`docs/bugs_originaux.md` §5 ; `docs/portage_natif.md`) :

* `GLI_fn_vBlitSurfaceForBlitInBackBuffer` appelle `DrawPrimitiveUP` avec un **pas de 0**. IndirectX prend la taille
  du format de sommets courant ; un vrai Direct3D répéterait le premier sommet. Le faux Direct3D fait comme IndirectX ;
* les images passées à `D3DXLoadSurfaceFromMemory` en 16 et 32 bits sont en **mots du PowerPC** (les GF 8888 du Mac
  arrivent en A, R, G, B) ; les surfaces de copie (logo Ubi Soft, vignettes de chargement, images AGO) aussi : elles
  viraient au jaune avant d'être relues ainsi ;
* les images **24 bits** : le chargeur GF du Mac range les plans du fichier à rebours dans chaque point. En 24 bits,
  cela donne R, V, B, qu'IndirectX lisait comme un mot gros-boutiste. Tant que le portage ne les retournait pas, le
  rouge et le bleu étaient échangés sur la plupart des décors et personnages : lums rouges devenus bleus, forêt
  bleutée (`docs/portage_natif.md`, « Lums rouges bleus », corrigé le 2026-12-10) ;
* **les capacités** : MaxStreams 8, pas de correction de perspective annoncée, pas certaines opérations de texture
  ensemble. Le jeu en déduit `HEA_g_bCapsOk = WAT_g_bCapsOk = 0` : ronds dans l'eau et reflets de lumière **coupés
  comme sur Mac**. `R3_CAPS_PC=1` rend les capacités d'un PC. Les réductions des textures Mac (points prélevés,
  niveau 1 × 1 vide) restent utilisées comme dans l'original (même document, « Capacités d'IndirectX »). La perte est
  théorique : ces effets visent les textures `watereffect` et `_heatfx`, qu'aucun niveau Mac n'emploie (relevé des
  `.lvl`). L'eau à rides (`…_waterfx`), l'herbe et le feu sont un autre code, `src/fx/`, actif sur Mac comme dans le
  portage (même document, « Passes d'effets et glow de la Xbox »).

**Mémoire.** Une copie en mémoire centrale de chaque texture était gardée ; elle est libérée dès que le jeu finit
d'écrire un niveau, et un accès ultérieur en recrée une vide (le jeu réécrit toujours un niveau entier ; une relecture
serait signalée, et ne l'a jamais été dans les niveaux testés). Mémoire vivante du jeu dans Wood_10 : 120 → 95 Mo
(`docs/portage_natif.md`, « Mémoire »). En mode 32 bits, celui du Mac, les textures sont en 24 et 32 bits. Le mode
16 bits du jeu (`BitDepth=16`, archive `tex16.cnt`) ne fait gagner de la place que si le dorsal garde ces formats :
c'est le cas de GXM (plus bas).

**Données PC.** Leurs images se lisent comme celles du Mac et l'écran-titre a les mêmes couleurs sur les deux
données ; l'interrupteur `R3_TEX_NATIVE_WORDS` n'est pas nécessaire (`docs/portage_natif.md`, « Données PC »).

### Le dorsal Vulkan

`port/render/vulkan/` (`docs/portage_natif.md`, « Couche du portage » ; en-tête de `r3_render_vulkan.c`) :

* **Vulkan 1.1**, sans dépendance à une plate-forme ; sous macOS, MoltenVK, avec l'extension de portabilité quand le
  pilote l'annonce ; la fenêtre et la surface viennent de l'hôte ; sans fenêtre, rendu hors écran ;
* le jeu dessine dans un **tampon arrière hors écran** à sa résolution (couleur, profondeur et gabarit), copié à la
  présentation dans la chaîne d'échange, mis à l'échelle, proportions gardées ;
* un **uber-shader** (`r3_fixed.vert` / `r3_fixed.frag`) émule le pipeline fixe d'après un bloc d'uniformes écrit à
  chaque dessin ; un **cache de pipelines** par clé (disposition des sommets, primitive, fusion, profondeur, gabarit,
  faces) ;
* **tampons circulaires** de sommets, index et uniformes, par image en vol (deux images) ; textures envoyées par un
  tampon de transit avant l'image.

**`invariant gl_Position`.** Le jeu redessine la même géométrie en plusieurs passes (texture, étage suivant, carte
d'éclairage) avec un test de profondeur « égal » ou « inférieur ou égal ». Sous MoltenVK, le nuanceur de sommets
compilé par pipeline ne donnait pas toujours la même profondeur : des triangles entiers basculaient d'une image à
l'autre sur les piliers de la porte d'Intro_15. Le mot-clé `invariant` l'a réglé ; de fines stries restent là où les
données ont des faces presque coplanaires (`docs/portage_natif.md`, « Passes multiples qui se battent »).

**La matrice des normales.** Direct3D 8 fixe, comme l'OpenGL fixe d'IndirectX, transforme les normales par
l'**inverse transposée** de la matrice monde-vue ; le jeu coupe la renormalisation. Le nuanceur les transformait par
la matrice elle-même : pour un objet d'échelle s, l'éclairage diffus était faux d'un facteur s². Le code du jeu
multiplie déjà la couleur des lumières par l'échelle maximale de l'objet, compensation exacte d'une normale réduite à
1/s, ce qui doublait l'erreur (`docs/shaders_hd.md` §2.5, écart É1). La correction est appliquée (`git log`, commit
`17914b2`). Le document en faisait le « premier suspect » de la teinte bleutée ou violette des pierres d'Intro_10.

### Les performances

Mesures du 2026-12-11 sur un MacBook Air M3 (GPU à 10 cœurs, MoltenVK), version `-O2`, rendu hors écran, Rayman
immobile au point de départ (`docs/portage_natif.md`, « Performances ») — images par seconde sans limite, et entre
parenthèses le temps GPU en ms par image :

| niveau | 1024×768 | 1920×1080 | 2560×1440 | 3840×2160 |
|---|---|---|---|---|
| Wood_10 | 790 (1,2) | 352 (2,8) | 208 (4,8) | 95 (10,5) |
| Swamp_60 | 616 (1,6) | 256 (3,9) | 149 (6,7) | 109 (9,2) |
| Sea_10 | 803 (1,2) | 339 (2,9) | 203 (4,9) | 94 (10,6) |
| Knaar_70 | 652 (1,5) | 281 (3,6) | 165 (6,1) | 72 (13,8) ; 45 (22,2) en fin de série, machine chaude |

Environ 380 dessins par image, 30 à 60 pipelines, une seule passe de rendu par image. Le coût est **entièrement au
GPU** et suit le nombre de pixels ; le processeur reste sous environ 1,3 ms par image sur un cœur.

**Cause principale : le `discard` du test alpha**, présent dans l'unique nuanceur de points. Sur un GPU à tuiles, un
nuanceur qui peut rejeter un point empêche l'élimination des surfaces cachées : chaque couche superposée est calculée
en entier. Trois changements ont suivi (même section) :

1. **deux variantes du nuanceur de points** (2026-12-11), compilées du même source ; la variante avec `discard` n'est
   prise que si le test alpha est actif avec une fonction autre que « toujours ». Image inchangée par construction.
   En 4K : Wood_10 10,5 → 5,3 ms (95 → 183 i/s), Sea_10 10,6 → 7,6 ms, Knaar_70 13,8 → 10,5 ms, Swamp_60 9,2 → 8,6 ms ;
2. **un nuanceur de points spécialisé par pipeline** (2026-12-12) : les opérations des étages, leurs arguments, le
   spéculaire et le brouillard passent en constantes de spécialisation, qui entrent dans la clé de pipeline ; le
   compilateur ne garde que le chemin utile. Vérifié par un essai temporaire qui comparait les constantes au bloc
   d'uniformes à chaque dessin, sur sept niveaux et le menu : aucun écart sur des centaines de milliers de dessins.
   Mesuré en 4K **sur machine chargée par un autre programme** (valeurs absolues plus hautes que le tableau,
   comparaison en alternant) : Wood_10 14 → 2,1 ms, Swamp_60 7,2 → 2,2, Sea_10 21,8 → 3,2, Knaar_70 24,6 → 4,7. Les
   pipelines passent de 44 à 65 dans Wood_10 ; le temps total de création ne change pas (un nuanceur spécialisé se
   compile plus vite) ;
3. **l'effacement à l'ouverture de la passe** (2026-12-12) : un effacement de toute la cible avant tout dessin ouvre
   la passe avec `loadOp` CLEAR, au lieu d'un `vkCmdClearAttachments` que MoltenVK traduit par un dessin plein écran.
   Gain non mesurable sur machine chargée, image inchangée. Le `storeOp` DONT_CARE pour la profondeur n'est pas fait :
   une cible de rendu texture ou un miroir peuvent couper la passe et la rouvrir.

**La 4K tient 60 images par seconde** sur un M3 d'entrée de gamme, de justesse sur Knaar_70 machine chaude, d'après le
tableau d'avant ces optimisations (même section).

**La cadence.** Deux causes de saccades, sans rapport avec le GPU, ont été trouvées le 2026-12-13 : la synchronisation
adaptative du jeu, qui bride à 36 images par seconde pendant environ 1,6 s après une seule image lente (coupée par
défaut, réglage `AdaptiveSync`), et des sommeils de macOS trop longs d'environ 2 ms, corrigés en donnant au fil du jeu
la politique « temps réel » du système (`docs/portage_natif.md`, « Synchronisation adaptative » et « Profileur
intégré » ; chapitres 2 et 11). Wood_10 en 3024 × 1964 : image médiane de 18,3 à 16,65 ms.

### Le dorsal GXM (PS Vita)

`port/render/gxm/` (`docs/portage_natif.md`, « Rendu GXM pour la Vita ») :

* **des nuanceurs écrits selon l'état.** Au lieu d'un nuanceur général spécialisé, `r3_gxm_shaders.c` compose un
  source Cg où tout ce que l'état fixe est écrit en dur, avec les calculs de `r3_fixed.vert` et `r3_fixed.frag`. Le
  source est compilé **sur la console** par le compilateur de Sony (`libshacccg.suprx`, fourni par l'utilisateur,
  jamais dans le dépôt), puis gardé en cache dans le dossier de l'utilisateur ;
* **textures 16 bits gardées telles quelles** : moitié moins de place que converties ;
* mémoire du GPU en deux bassins, anneaux par image en vol, trois tampons d'affichage ; état fixe appliqué seulement
  quand il change ; copie des tampons de sommets stables gardée dans la mémoire du GPU, refaite à chaque version.

**Vérification.** Un même banc de rendu (`tools/native/rentest.c`) dessine la même scène sur chaque dorsal :
effacements, formats de texture, fusion, éclairage, brouillard, profondeur, faces. Sur une PS Vita 2000, l'image est
conforme à la référence macOS : **1,1 niveau d'écart moyen** ; les différences restantes (bord d'une texture testée en
alpha, sol lointain environ 10 niveaux plus clair) sont attribuées au matériel. L'émulateur Vita3K ne permet pas de
relire l'image (même section).

Un défaut n'est apparu qu'en jeu : la 2D en morceaux (textes réduits à une lettre sur six). La matrice de texture
n'était pas écrite pour les sommets déjà transformés, qui lisaient les restes d'un autre dessin (« Le jeu sur Vita »).

**Transparence en 16 bits.** Les textures transparentes de `tex16.cnt` n'ont que 16 niveaux d'alpha : les bords des
sprites de brume se voyaient. Avec `TexturesAlpha32` (1 par défaut sur Vita, 0 ailleurs), une texture dont l'image de
`tex32.cnt` a au moins 10 % de points semi-transparents est prise dans cette archive : 370 des 843 textures de ce
format. Dans Swamp_60, la mémoire vidéo passe de 22 à 28,5 Mo sur 64, mesuré sous Vita3K (« Passes d'effets et glow de
la Xbox »).

### Le fil de rendu

Sur la Vita, le jeu n'occupait qu'un cœur sur trois, et traduire environ 270 dessins par image coûtait environ 22 µs
chacun. `port/render/common/r3_render_mt.c` se place devant le dorsal, sans que celui-ci change : le jeu enregistre
ses appels dans un tampon de commandes, qu'un autre fil exécute pendant que le jeu prépare l'image suivante (une image
d'avance au plus). Tout ce que le jeu peut réécrire entre-temps est copié ; `R3REN_Finish` attend la fin des dessins
avant de libérer une mémoire qu'ils lisent (`docs/portage_natif.md`, « Fil de rendu »). Il n'est construit que pour la
Vita ; `R3_RENDER_MT=0` revient aux appels directs.

Au banc Wood_10 sur la console, l'image médiane est passée de 23,13 à 18,81 ms avec le fil de rendu, puis à 16,4 ms
(1 114 images sur 1 200 sous 17,5 ms) après des corrections qui touchent surtout le calcul et le son (chapitres 9 et
11). Une régression en route a servi de leçon : les copies transitoires portaient l'identifiant de leur tampon
d'origine et empoisonnaient le cache du dorsal ; elles partent désormais sans identifiant.

### L'écran large

La 3D était déjà juste : `GLI_xAdjustCameraToViewport2` garde l'angle vertical et élargit l'horizontal au-delà de 4:3.
La 2D et les objets superposés, eux, sont placés en proportion de l'écran et s'étiraient de 33 % en 16:9. Pendant la
passe qui les dessine (`fn_vDisplayFix`), le faux Direct3D pose une échelle horizontale appliquée en fin de nuanceur
de sommets : ils gardent ensemble leur composition 4:3, centrée, et sont découpés à cette bande ; un aplat de toute la
largeur (fondu, bandes de cinéma) reste pleine largeur, et les menus ont des bandes noires. `Stretch2D=1` rend
l'étirement d'origine (`docs/portage_natif.md`, « Écran large »).

### La mémoire du rendu

Empreinte dans Wood_10, 1024 × 768 : **446 → 245 Mo** (`docs/portage_natif.md`, « Mémoire »). Côté rendu :

* les anneaux étaient réservés d'avance à 176 Mo en tout, entièrement résidents ; mesurés au plus haut sur onze
  niveaux, ils servent 3,2 Mo de sommets, 0,2 d'index, 0,8 de constantes et 7 Mo de transit. Ils sont ramenés à 8, 1,
  2 et 8 Mo par image en vol, **agrandis à la demande** (auparavant, un anneau plein faisait perdre le dessin en
  silence). Vérifié en partant de 64 Ko : 26 agrandissements dans Wood_10, image complète. Le 2026-12-13, ils partent
  de la moitié (4, 0,5, 1 et 4 Mo) : tampons du GPU 38 → 19 Mo (« Mémoire, deuxième passe ») ;
* les tampons d'arguments Metal de MoltenVK sont désactivés au démarrage du rendu sur Apple, sans écraser une valeur
  de l'utilisateur : −45 Mo, et rendu un peu plus rapide (Wood_10 en 1024 × 768 : 1 272 → 1 614 i/s) ;
* part du GPU dans Wood_10 : 135 Mo, dont 37,5 Mo d'images et environ 51 Mo internes au pilote Metal et à MoltenVK ;
  en 4K, le tampon arrière et la profondeur ajoutent environ 70 Mo ;
* à chaque chargement, la mémoire privée du GPU monte d'environ 45 Mo pendant 1 à 2 s puis redescend : interne au
  pilote Metal, « à revoir sur un autre dorsal » ;
* sur Vita, le rendu réserve 64 Mo de mémoire vidéo (`docs/pack_vita.md`, « Contraintes de la console »).

### Erreurs de décompilation trouvées à l'image

Outre celles des chapitres 5 et 6 (miroir, masque de dessin) :

* `GLI_xCreateMaterial` écrivait la diffuse dans G, B, A au lieu de R, G, B ; quatre créations de tampons Direct3D
  avaient le test « transformation matérielle » inversé (`docs/decompilation.md`, 2026-12-08, captures `snap_v6`) ;
* `GLI_DRV_vComputeFogEffect` et `GLI_vFogOff` prenaient des pointeurs de paramètres pour des versions ;
  `GLI_vDoMaterialSelectionForSpriteGenerator` avait le bit de couleur transparente inversé
  (`docs/decompilation.md`, 2026-12-04).

Bugs de l'original dans le GLI (`docs/bugs_originaux.md` §1) : le masque du vert du format R5G6B5 vaut 0xF7E0 au lieu
de 0x07E0 (`GLI_fn_vGetSurfacePixelFormat`) ; la taille précalculée d'une texture divise la hauteur selon un test sur
la largeur ; `VIG_fn_vSetPointToMemoryBuffer` lit et écrit des octets décalés. Les pilotes d'affichage sans effet sur
Mac renvoient toujours « réussi » (§4).

### Les effets de la Xbox, en option

La version Xbox de 2003 avait des effets que le PC et le Mac n'ont pas. `docs/xbox_rendu.md` les décrit d'après son
exécutable et des relevés du GPU dans l'émulateur xemu ; le portage les refait avec son propre code, **éteints par
défaut** sauf si un pack les active (`docs/portage_natif.md`, « Passes d'effets et glow de la Xbox » ;
réglages au chapitre 10) :

| réglage | effet | ce qu'en dit la source |
|---|---|---|
| `XboxGrading` | éclairage précalculé plus saturé et moins contrasté, puis teinté niveau par niveau | courbes lues dans les `.spc` de la Xbox, un par niveau ; « pas encore comparé à une capture Xbox » (`docs/shaders_hd.md` §6) |
| `XboxGlow` | halo qui scintille autour des lums, des flammes… | textures nommées dans le `.spc` ; sources dessinées ensemble dans une image à part, floutées, ajoutées ; à comparer à une capture |
| `XboxMirrorBlur` | reflets rendus à part puis recopiés légèrement flous | constantes de correction de couleur non relevées : neutres |
| `XboxScreenFx` | contours désaturés à la libération des cages, à la place du calque bleu du PC et du Mac | un seul type d'effet de script branché (5013) |
| `XboxLensDrops` | gouttes sur l'objectif sous la pluie | code présent mais **coupé** dans la version Xbox vendue : « hors fidélité » (`docs/xbox_rendu.md` §4.2) |

Ces passes (`port/render/common/r3_fx.c`) sont écrites sur l'interface de rendu seule, donc pour tous les dorsals, et
passent avant la 2D : l'interface n'est pas touchée.

**Textures remplaçantes.** Un pack (`docs/packs.md`) peut contenir des images plus grandes, de même dessin et de même
proportion. Elles remplacent la texture au moment de l'envoi au pilote ; le moteur garde les tailles d'origine dans ses
structures, donc coordonnées et sprites ne bougent pas (réglage `TexturePack` ; `docs/portage_natif.md`, « Textures
remplaçantes des packs »).

### La version HD, pour plus tard

`docs/shaders_hd.md` étudie les 130 fichiers de nuanceurs de la démo PS3, **sans en recopier une ligne**. Le PC et le
Mac n'en utilisent aucun. Le document propose, pour un futur « mode remaster » : anticrénelage (SMAA, FXAA ou MSAA à
la place du MLAA), ombres dynamiques en cascade (4 tranches sur Xbox, une sur PS3 : `docs/hd_xbox360.md`), halo,
particules douces, corrections d'image, filtrage anisotrope, résolution interne libre. Les textures HD utilisées par
les niveaux sont identiques entre Xbox et PS3, au mot de 16 bits retourné près (`docs/hd_xbox360.md`). Rien de cela
n'est fait, sauf les textures (par les packs) et un halo, celui de la Xbox de 2003 ; l'ordre proposé pour le reste est
dans `docs/plan_ameliorations.md` §6.

## Où ça vit

| | |
|---|---|
| le GLI | `src/gli/` (`gli.c`, `gli_dx8.c`, `gli_dx8.h`, `gli_2d.c`, `gli_fog.c`, `gli_tex.c`, `gli_shadowvol_v9.c`, `sky_v8.c`, `spritegen_v13.c`, `gli_v7.c` à `gli_v14.c`) |
| les modules voisins | `src/gld/`, `src/tex/`, `src/geo/`, `src/vig/`, `src/hea/`, `src/wat/`, `src/shw/`, `src/pic/`, `src/lum/` |
| le faux Direct3D | `port/glue/d3d8.c` |
| l'interface et les dorsals | `port/render/r3_render.h`, `port/render/null/`, `port/render/vulkan/` (`r3_render_vulkan.c`, `r3_fixed.vert`, `r3_fixed.frag`, `r3_fixed.glsl`, `build.sh`), `port/render/gxm/` (`r3_render_gxm.c`, `r3_gxm_shaders.c`) |
| les parties communes | `port/render/common/` (`r3_render_mt.c`, `r3_fx.c`, `r3_png.c`) |
| les effets et textures en option | `port/glue/r3_xbox_grading.c`, `port/glue/r3_texpack.c`, `src/sct/sct_mirror.c`, `src/gli/gli_tex.c` |
| le banc de rendu | `tools/native/rentest.c`, `build_rentest.sh`, `build_rentest_vita.sh` |
| les variables | `R3_RENDER_STATS`, `R3_D3D_STATS`, `R3_RENDER_CAPTURE`, `R3_D3D_TEXDUMP`, `R3_CAPS_PC`, `R3_VK_VALIDATION`, `R3_VK_NOVSYNC`, `R3_VK_NOSPEC`, `R3_VK_NOLOADCLEAR`, `R3_D3D_KEEPTEX`, `R3_RENDER_MT`, `R3_GXM_TIMING`, `R3_FRAME_SPIKES`, `R3_TEXPACK_TRACE`, `R3_XBOX_…_TRACE`, sondes `R3_PROBE_*` |
| les constats | `docs/portage_natif.md` (« Couche du portage », « Premières parties jouées », « Performances », « Mémoire », « Écran large », « Rendu GXM », « Fil de rendu », « Passes d'effets »), `docs/shaders_hd.md`, `docs/hd_xbox360.md`, `docs/xbox_rendu.md`, `docs/packs.md`, `docs/bugs_originaux.md` §5 |

## Ce qui n'est pas établi

* **Aucune comparaison d'image ne porte sur un niveau en jeu.** Les seuls écarts chiffrés contre l'original sont ceux
  de l'écran-titre (4,8/255) et du menu principal (2,6/255). Le dorsal GXM, lui, n'est comparé qu'au rendu macOS, sur
  une scène d'essai.
* **Les effets de la Xbox** n'ont pas été comparés à une capture de la console ; restent à lire les constantes de
  correction des reflets, le second effet d'écran et les nuanceurs des personnages (`docs/xbox_rendu.md` §7).
* **Les saccades de première partie sur Vita**, pendant que le cache des nuanceurs se remplit (environ 0,3 s par
  nuanceur sur la console) : un préchauffage est « à prévoir » (`docs/portage_natif.md`, « Rendu GXM pour la Vita »).
* **La teinte des pierres d'Intro_10** : la matrice des normales en était le « premier suspect » ; aucune source lue ne
  dit si la correction a suffi. `docs/shaders_hd.md` garde ouvertes d'autres pistes (textures 16 bits, carte
  d'éclairage, table de surbrillance).
* **Deux écarts relevés ne sont pas corrigés** dans les sources lues : la normale par défaut d'un sommet qui n'en a pas
  (0, 0, 1) au lieu d'une normale nulle (É2, « effet limité »), et les index de lumière au-delà de 8 ignorés (É3,
  « sans effet, à garder en tête »).
* **Le fond 3D de l'écran-titre** est plus sombre que la référence (couleurs précalculées des sommets, « à étudier côté
  données »).
* **Le pic de mémoire du GPU au chargement** est interne au pilote Metal ; il n'a pas été expliqué.
* **Les mesures du 2026-12-12** sont faites sur machine chargée : ce sont des rapports, pas des valeurs absolues.
