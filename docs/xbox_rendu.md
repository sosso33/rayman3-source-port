# Rendu de Rayman 3 Xbox (2003) : ce que la Xbox fait en plus du PC et du Mac (étude du 2026-12-14)

But : comprendre les effets propres à la version Xbox avant de les reproduire (profil « restauré » de
`plan_ameliorations.md`). Tout est décrit en nos mots ; rien de l'exécutable ni des données n'est copié dans le dépôt.

## 1. Sources et méthode

- **Exécutable** `default.xbe` (x86 32 bits, base 0x10000) de l'extraction de l'utilisateur, lu par
  `tools/xbox/xbe.py` (sections, chaînes, références croisées, désassemblage avec capstone). Les adresses citées
  ici sont des adresses virtuelles de cet exécutable.
- **Relevés en jeu** : la version Xbox tourne dans xemu (firmware de l'utilisateur, image disque faite par
  `extract-xiso -c` depuis l'extraction). Le moniteur QEMU de xemu (`-monitor tcp:127.0.0.1:PORT,server,nowait`)
  active les traces pendant que le jeu tourne : `tools/xbox/xemu_trace.py` relève environ une image de commandes
  du GPU (`nv2a_pgraph_method`, cibles de rendu), `tools/xbox/nv2a_passes.py` les résume par passe (cible,
  dessins, textures, mélange, profondeur, étages des combinateurs).
- **Formules des nuanceurs** : les copies des sources Xbox livrées avec Rayman 3 HD (`psm/*.psh`, `*.vsh`,
  `shaders_hd.md` §3.5) donnent les calculs ; les relevés donnent les valeurs réellement employées.

Le moniteur de xemu n'a pas `screendump` ; `pmemsave` n'a rien écrit ici. Les relevés ne contiennent pas les
sommets (tableaux lus par le GPU en mémoire).

## 2. Image Xbox

- 640 × 480, triple tampon, **aucun anticrénelage** (`aa:0`), textures DXT1/DXT5 sans mipmaps.
- Ordre d'une image : scène opaque → (miroir, §5) → sources du glow dans un tampon à part → objets transparents
  de la scène → flou du glow → composition → interface.
- Les ombres des personnages sont des volumes d'ombre au stencil (z-pass, incrément puis décrément, couleur
  coupée), comme sur Mac (`gli_shadowvol_v9.c`) : pas de différence.

## 3. Glow

**Quoi.** Les objets lumineux (lums, flammes, effets…) reçoivent un halo qui vacille doucement.

**Quelles textures.** Celles listées dans le `.spc` du niveau (`gamedatabin\<niveau>\<niveau>.spc`, troisième
section ; une ligne commençant par `;` est ignorée) reçoivent au chargement le drapeau 0x8000 de la texture.
65 textures distinctes sur le jeu, `charact\newredlum.tga` en tête.

**Passes** (cibles et valeurs relevées au début du niveau 2) :

| Passe | Source → cible | Échantillons (décalage en points de la source) | Mélange | Poids |
|---|---|---|---|---|
| sources | objets marqués → tampon 640×480 | texture × couleur des sommets | additif (srcA, 1), profondeur de la scène testée, pas écrite | 1 |
| 1 | tampon 640×480 → 320×240 | 4 en diagonale (±2,8 ; ±2,8) | remplace | moyenne × 1 |
| 2 | tampon 640×480 → 320×240 | 4 en croix (±4 ; 0), (0 ; ±4) | additif | moyenne × 1 |
| 3 | 320×240 → lui-même | 4 en diagonale (±1,4) | additif (srcA, 1) | moyenne × g |
| 4 | 320×240 → écran | 4 en croix (±2) | additif (srcA, 1) | moyenne × g |

Nuanceur des passes 1 à 4 : `Glow` (4 lectures pondérées par 0,5, multipliées par l'alpha des sommets, qui porte
le poids ; décalages en constantes du nuanceur de sommets). Filtrage bilinéaire.

**Réglages et scintillement.** L'objet glow (pointeur en 0x3d589c, construit en 0x6c130) garde deux réels :
intensité *a* et amplitude *b* (0,3 et 0,12 par défaut, si le `.spc` manque ; section `[Glow]` du `.spc` sinon,
lue en 0x6ccb0 et rangée par 0x6cc70). À chaque image hors pause (0x6c370), le jeu tire un nombre uniforme dans
[*a* − *b*, *a* + *b*] (`rand()` / 32 767) et le moyenne avec la valeur de l'image précédente : g = (g + tirage) / 2.
g est recopié tel quel dans l'alpha de la couleur des passes 3 et 4 (0x6ca53) : c'est leur poids. Relevé : 0,08 à
0,14 d'une image à l'autre, au début d'intro_15 (*a* = 0,1, *b* = 0,07). [Glow] 0 0 coupe l'effet (BonusTXT, Fact_22, menumap, Sk8).

**Coût.** Un tampon 640×480, un 320×240, 4 passes plein écran courtes et les objets lumineux dessinés deux fois :
compatible avec la Vita (objectif remaster ≥ 30 i/s).

## 4. Effets choisis par le nom des textures

Au chargement, la Xbox cherche des marqueurs dans les noms de textures (casse ignorée, deux graphies testées) :

| Marqueur | Effet | Code |
|---|---|---|
| `waterfx` | eau dynamique (§4.1), drapeau 0x1000 de l'élément | test en 0x626d0, appel en 0x5f2bd |
| `_reflect1` | reflet de type 1 (drapeau 0x10, couche de texture mise à 9) | 0x416d0, appel en 0x417a7 |
| `_reflect2` | reflet de type 2 (drapeau 0x20) | idem |
| `_heatfx` | chaleur (drapeau 0x08, couche mise à 9) | idem |

**Les données Mac portent les mêmes marqueurs** : `tex32.cnt` contient `sfx\cartoonwater_waterfx`,
`factory\fac_waterfx`, `tower\tow_waterfx`, `knagrott\kna_waterfx`, `lande\lan_waterfx`, `sfx\greenblob_waterfx`,
`sfx\redblood_waterfx`, `factory\fire_heatfx`, `sfx\fire_heatfx`, `maraisbego\mar_eau3_reflect1`,
`lande\lan_reflect1/2`, `templeptz\ptztow_a_reflect1/2`… (et des variantes `_xb`). Le Mac les dessine sans effet.
Les effets peuvent donc s'appliquer aux données Mac par la même règle, sans fichier Xbox.

Niveaux Xbox qui les emploient : eau — intro_10, intro_15, wood_11, Wood_19, commando, flash_10, Tower_10/20,
Fact_22/34/40/50, Knaar_10/30/45, Moor_00/30 ; reflets — Swamp_50/60/81/82/83, Tower_30, moor_60 ; chaleur —
aucun niveau.

### 4.1 Eau `waterfx`

**Commune à la Xbox et au Mac** : le moteur Mac a le même effet (`src/fx/fx_v12.c`, `fx_v13.c` : `C_WaterFx`, appelé
pour tout élément dont une texture contient `waterfx`), déjà dans le portage. Relevé xemu du 15 décembre (vagues
dans l'eau d'Intro_15) : la grille remplace l'élément (un seul dessin d'eau par image, bande de triangles, sommets
de 24 octets position, couleur, coordonnées), texture `…_waterfx` en boucle (WRAP) × couleur des sommets, mélange
srcA, 1 − srcA, nuanceur de sommets standard ; les coordonnées de texture sont les sommes des hauteurs / 1024 :
au repos, toute la grille lit un même coin de la texture, les rides font glisser la lecture (palette de rides).
Ce qui suit est la lecture du code Xbox, conforme au Mac.

Xbox : pour chaque élément marqué, un objet de simulation (0x114 octets, liste en 0x3d6248, création en 0x62540,
initialisation en 0x61850) : boîte englobante de la surface, grille d'environ une case par 0,65 unité ; chaque point
de la grille est gardé s'il tombe dans un triangle de l'élément (test en 0x61110, alpha des sommets de la grille :
masque) ; tampons de sommets (24 octets : position, couleur, deux réels) et d'index propres.

Simulation (0x61ed0), hors pause, **une image sur deux** :
1. échange des deux grilles de hauteurs (entiers 16 bits) ;
2. la grille suit son objet s'il bouge ;
3. **sillage** (0x61d60, appelé avec 400) : si le personnage principal (position en 0x531730) est dans la boîte et
   sous le haut de l'eau, sur une case du masque, trois cases (la sienne, la droite, celle du dessous) reçoivent une
   valeur au hasard dans [−200 ; 200] ;
4. **pluie** (si le champ +0x88 est mis) : ⌊0,2 × largeur⌋ gouttes par pas, chacune à une case au hasard hors bords,
   trois cases augmentées d'un hasard dans [−a ; a] (a en +0x8c) ;
5. **onde** (MMX, saturé) : h' = (3·(gauche + droite + haut + bas) ≫ 3) + (h ≫ 1) − h_ancien, puis
   h' ← h' − (h' ≫ 5) (amortissement 31/32) ;
6. pour chaque point, les deux réels du sommet reçoivent (h[i−1] + h[i]) / 1024 et (h[i] + h[i−L]) / 1024
   (L : largeur), les coordonnées de texture de la grille ;
7. bords remis à zéro.

Dessin (0x62340) : la grille, en bandes de triangles, avec la matière de l'élément. Au repos, les coordonnées
sont nulles ; les rides déplacent la lecture de la texture `…_waterfx` : des reflets de rides qui apparaissent
dans le sillage de Rayman (et sous la pluie). Rien de particulier côté GPU : tout est calculé par le processeur
(coût faible, une grille par surface, une image sur deux).

Une perturbation directe existe aussi (0x61590, liste parcourue en 0x625c0, position et intensité données) :
trois cases au hasard dans [−s ; s].
### 4.2 `effect1` : gouttes sur l'objectif

**Fonction coupée** : le drapeau qui l'active (0x1f0004) est remis à 0 au changement de niveau (0x41b9d) et à chaque
passage de 0x9ee20 (`ebx` nul), et rien ne le met à 1 (les deux autres mentions de la valeur sont des identifiants
d'une table). La version commerciale ne montre donc jamais ces gouttes (vidéo de Swamp_60 sans gouttes). Le portage
les rétablit en option (`XboxLensDrops`), hors fidélité.

`effect1` (relief `texbem`, nuanceur en 0x4fefdc) sert aux **gouttes d'eau sur l'objectif**. Une table de 60 gouttes
en coordonnées d'écran (0x4ff0c0, 20 octets par goutte) : à la naissance (0x44640), durée de vie au hasard dans
[0 ; 99] images, position au hasard dans 640 × 480 ; à chaque image (0x446c0), l'opacité décroît de 255 à 0 sur la
durée de vie et la goutte descend d'un point une image sur deux environ ; une goutte morte renaît tant que le
nombre de gouttes vivantes reste sous (pluie × 60 / 100). « pluie » est le nombre de gouttes de pluie dessinées à
l'image (rangé en 0x502d6c par le dessin de la pluie, 0x4efc0) : les gouttes sur l'écran suivent l'averse. Effet
actif si le drapeau 0x1f0004 est mis (option ou réglage du niveau, à confirmer). Chaque goutte est un quad en
éventail (0x447b0) dans la fenêtre du joueur, alpha = opacité / 2, qui déforme l'image derrière lui par une
texture de relief créée au démarrage (0x444c0, réglages 5 et 0,18). Dessiné après les filtres d'écran (§4.3), à
chaque image (0x44c80).
### 4.3 Effets d'écran pilotés par le script

**Filtres.** Un mot de drapeaux par fenêtre de joueur (0x3d5ae8) : 0x100 négatif, 0x200 noir et blanc (seuil de
luminance 0,5), 0x400 niveaux de gris (luminance 0,3/0,59/0,11), 0x1000 et 0x2000 (contours et flou, à confirmer) ;
le quartet bas, avec une valeur en 0x3d5ad8, règle un autre mode (0x42b30). Une passe plein écran (0x42cf0) avec le
nuanceur choisi (0x43070), à chaque image avant les gouttes (0x436b0, qui contient aussi la passe `blur`).
Posés par 0x42b70 (code 1 à 255 par une table d'aiguillage, 0 efface).

**Effet réglable.** Un objet d'effet d'écran (pointeur en 0x3d59a0, construit en 0x5dc70, réglé par 0x5dba0,
dessiné par 0x5c9b0) a deux variantes : type 2 (0x5c9d0 : copie de l'image, nuanceurs `Mirrors` puis `Glow`, puis
`AutoGlow`) et type 1 (0x5d270 : `Mirrors` puis `AutoGlow0`). Réglages : une couleur (trois valeurs), une
intensité et un contraste ; pour le type 1, l'intensité choisit le contraste (0,1 → 0,56 ; 0,2 → 0,5 ; 0,5 → 0,65 ;
sinon 0,55) et le second réglage est pris négatif. Coupé au changement de niveau (0x8cfe2).

**Déclencheurs : les types d'effets spéciaux.** L'aiguillage 0xa3a00 est le lanceur d'effets du moteur (numéro,
position, direction, taille ; équivalent Mac : `AGO_vAddParticleContd`, `src/ago/ago.c`). Les types que le Mac classe
« sans effet » (5000 à 5013, 7001, 7002, et d'autres plus petits) y sont, sur Xbox, des effets d'écran ; les scripts
des niveaux, communs, les lancent sur les deux machines. Relevé : 2027 flou de mouvement (intensité = taille) ;
5002 et 5011 effet réglable (types 2 et 1) ; 5007, 5008, 5010 second effet (0x60780) ; **5013 contours `Edge2`**
(code 5 de 0x42b70, drapeau 0x2000) si la taille et x de la position sont non nuls, sinon tout est effacé (code 255) ;
5001, 5004 à 5006, 7001 : rien. Codes de 0x42b70 : 1 négatif, 2 gris, 3 noir et blanc, 4 `Edge1` (0x1000),
5 `Edge2` (0x2000), 255 effacement. Le répartiteur 0x442da dessine les contours (0x43670 → 0x430c0, 4 lectures aux
coins à ± ½ point), sinon les gouttes, puis négatif, gris ou noir et blanc (0x43070), puis le flou (bits bas, 0x43a80).
`Edge2` : e = 1 − min(4·(4ΔL₁)², 1) − min(4·(4ΔL₃)², 1) (luminances 0,3/0,59/0,11 des étages 1 et 3 contre l'étage 2,
intermédiaires bornés à [−1, 1]) × (2·L₂ + 0,35 × couleur de l'étage 0) : image presque grise, contours sombres.
Vidéo de la version Xbox : à la libération d'une cage de ptizêtres, l'image passe en contours désaturés pendant
l'affichage des cages libérées, interface non filtrée (effet appliqué avant la 2D). Le calque bleu additif des versions PC et Mac pour le même moment (`sfx\freeze_back.tga`, 2D plein écran) n'existe pas sur Xbox (absent de son `fix.lvl`) : les contours le remplacent.

**Ancienne note.** Filtres et effet réglable sont commandés depuis un grand aiguillage (vers 0xa3b1d–0xa7800) sur
des codes 5001, 5010 à 5013, 7001… ; un second effet (0x60780) y est aussi appelé. Ces codes ne figurent pas dans
notre décompilation Mac : commandes propres à la Xbox, sans doute des procédures de script. **À lire** : nature de
l'aiguillage, liste des codes, niveaux et scènes qui les emploient.
## 5. Reflets

Même principe que le Mac (`src/sct/sct_mirror.c` : caméra symétrique par rapport au plan du miroir, secteur
redessiné, z effacé, puis objet du miroir et scène), avec une différence : **le reflet est rendu à part puis
recopié légèrement flou**. Relevé sur une eau calme du niveau 2 (reflet du décor visible à l'écran) :

1. effacement de l'image (couleur, z, stencil) ;
2. la scène vue en miroir (faces inversées : décor, puis objets lumineux) est dessinée dans le tampon 640×480 que le
   glow réutilise plus tard ;
3. effacement du z et du stencil ;
4. un quad plein écran recopie ce tampon dans l'image, sans mélange, avec le nuanceur `Mirrors` : moyenne de 4
   lectures (le point lui-même et trois points à 1,5 point de distance, à 120° : (0 ; −1,5), (±1,299 ; 0,75)),
   puis correction de couleur par les constantes du nuanceur (contraste et couleur de correction ; valeurs de
   cette scène à décoder) ;
5. la scène normale est dessinée par-dessus : le reflet reste visible là où l'eau translucide le laisse voir.

Le tampon est ensuite réeffacé pour les sources du glow. Pour nous : rendu du miroir dans une image à part (au lieu
de l'image finale), recopie floutée par 4 lectures, puis la suite comme le Mac.

## 6. Étalonnage

Fait dans le portage (`XboxGrading`, `XboxDataDir`, `shaders_hd.md` §6) : retouche TSL fixe puis courbes par niveau
du `.spc`, sur l'éclairage précalculé seulement. Les sources lumineuses n'y passent pas : sur un décor assombri
et plus saturé, elles ressortent davantage (impression confirmée en jeu dans xemu), d'autant plus avec le glow.

## 7. Reste à faire

1. Reflets (§5) : constantes de correction de `Mirrors`.
2. Effets d'écran (§4.3) : nature de l'aiguillage et liste des codes, second effet 0x60780, modes 0x1000/0x2000.
3. Chaleur `_heatfx` (aucun niveau Xbox ne l'emploie) et drapeau 0x1f0004 des gouttes.
4. Nuanceurs des personnages (`C_PERSO`, `A_PERSO`, `T_PERSO`, `C_PERSO_AM`, vers 0x67dba) : comparer à
   l'éclairage du Mac.
