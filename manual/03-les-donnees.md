# 3. Les données

*[English version](en/03-les-donnees.md)*

← [Sommaire](README.md) · précédent : [Démarrage et boucle de trame](02-demarrage-et-trame.md) · suivant : [L'IA](04-l-ia.md)

---

## En bref

Un niveau de *Rayman 3* n'est pas un fichier qu'on « lit » au sens ordinaire. C'est une **photographie de la
mémoire du moteur** : toutes les structures du niveau, rangées telles qu'elles étaient en mémoire quand les outils
d'Ubisoft l'ont fabriqué, avec un second fichier qui dit où se trouvent les pointeurs. Charger un niveau, c'est
recopier cette photographie en mémoire et corriger les pointeurs pour qu'ils désignent la nouvelle adresse. Le jeu
suit ensuite les pointeurs ; il ne lit presque rien d'autre.

Cette façon de faire pose deux problèmes au portage :

* **les pointeurs ont doublé de taille**. La photographie a été prise sur une machine 32 bits ; un ordinateur
  actuel range ses pointeurs sur 64 bits. Toute structure qui contient un pointeur n'a plus la même forme ;
* **l'ordre des octets**. Les données Mac sont rangées pour le PowerPC (octet de poids fort d'abord), celles du PC
  pour le x86 (octet de poids faible d'abord). Pour lire les données Mac sur une machine actuelle, il faut retourner
  chaque nombre selon sa taille, et donc connaître le type de chaque octet.

Le projet a écrit un **chargeur natif** qui fait les deux à la fois, au chargement. Il laisse les grandes masses de
données sans pointeur (sommets, animations…) là où elles sont, et ne recopie que les structures qui portent des
pointeurs, dans leur forme 64 bits. Il sait si un pointeur a été oublié, parce que le second fichier les énumère
tous. Il produit, octet pour octet, la même image mémoire qu'un traducteur de référence écrit en Python, sur toutes
les données Mac et PC. La console PS Vita, elle, est restée en 32 bits : ses pointeurs ont la taille de ceux du
fichier, mais le même chargeur y sert.

Les données Mac et PC ont la même disposition, à une différence près. Le reste diffère par le contenu : les niveaux
Mac ont été refabriqués quelques mois après ceux du PC. Les sons, eux, sont identiques. Le portage se lance sur
l'une ou l'autre installation, sans rien convertir. Les sauvegardes ont leur propre format, chiffré et compressé,
que le projet sait lire et réécrire à l'octet près.

## En détail

### `.lvl` et `.ptr`

D'après `docs/donnees_jeu.md` (« Format .lvl / .ptr ») et `docs/decompilation.md` (« Données Mac et PC ») :

* un `.lvl` commence par le nombre de pointeurs externes (mot de 32 bits), puis contient la **zone**, lue d'un bloc.
  Le chargeur la parcourt avec un curseur et les tailles de `PLD_g_stBinaryInfo` ;
* un `.ptr` contient le nombre N de pointeurs internes, N entrées de 8 octets (zone cible, décalage du mot dans la
  zone chargée ; le chargeur ajoute le début de la zone cible), puis les entrées externes de 16 octets (décalage,
  zone du pointeur, décalage cible, zone cible). Zones : 0 fixe, 1 niveau, 2 et 3 transition. Les entrées ne sont pas
  triées et leur ordre diffère entre Mac et PC ;
* il existe dans la zone des **tables de décalages non relogés**, absentes du `.ptr` : identifiants d'événements
  sonores remplacés sur place par une adresse (`PLD_tduSoundEventSlot`). En 64 bits, ces décalages changent aussi ;
* l'en-tête d'un niveau : à +0 `ulFixChecksum`, comparé à la somme de contrôle du fixe (jamais égal dans les niveaux
  Mac, d'où le message « level checksum doesn't match », sans conséquence ; `docs/bugs_originaux.md`) ;
  signature 0x36c, 0x1c3, 0xb2, version 2 ; date à +0x14 ; tailles de mémoire à +0x3c ; chemin à +0x48.

Le **fixe** (`fix.lvl`) porte ce qui reste chargé pendant toute la partie : Rayman, les menus, les entrées, les
polices ; chaque niveau a sa propre zone, et une zone de **transition** (`transit.lvl`) porte les objets qui passent
d'un niveau au suivant (`docs/portage_natif.md`, « Chargeur natif »).

Sur Mac, le chargeur de l'original **ne retourne rien** : `MNC_fn_pcLoadAreaWithAllocator` lit `.lvl` et `.ptr`
tels quels, en gros-boutiste natif. Un essai de l'exécutable Mac avec des `.lvl/.ptr` PC a fait une faute pendant
le chargement (`docs/decompilation.md`).

### La zone est l'état vivant du jeu

L'étude du chargeur (`docs/portage_natif.md`, « Chargeur natif : étude », 2026-12-09) a comparé des zones relogées à
des instantanés de la mémoire de l'original pris dans rppc :

| Zone | Taille | Pointeurs (.ptr) | Mots modifiés ensuite par le jeu |
|---|---|---|---|
| fix | 3,85 Mo | 18 563 | 2 911 (0,29 %) |
| intro_15 | 7,48 Mo | 39 167 internes, 381 externes | 10 820 (0,55 %) |
| wood_11 | 6,44 Mo | 41 071 internes, 321 externes | 9 315 |

Le relogement seul reproduit donc la mémoire du jeu, au petit nombre de mots près que le jeu écrit ensuite (surtout
des liens de hiérarchie). Le **répertoire** lu au curseur ne fait que 0,52 % du fixe et 0,12 % d'un niveau ; moins de
25 Ko par zone sont recopiés vers des globales ; le reste, 99,5 % du fixe et 99,9 % d'un niveau, est **référencé en
place** (même section).

Mesures sans types, même section : les pointeurs occupent 1,8 à 2,4 % des octets ; 84 à 88 % des octets sont en
plages d'au moins 256 octets sans pointeur (sommets, index, normales, coordonnées de texture, clés d'animation,
octrees) ; la partie dense en structures fait 12 à 16 % des octets.

### L'ordre des octets

Les données Mac sont gros-boutistes, les données PC petit-boutistes. La détection est vérifiée sans exception sur
les 476 `.lvl` et `.ptr` des deux versions : le premier mot non nul parmi les deux premiers n'est petit (moins de
0x10000) que dans un seul des deux ordres, celui du fichier (`docs/donnees_jeu.md`, « Ordre des octets »).

La conversion n'est **pas** un retournement mot par mot. Environ 30 % des mots ne sont pas des mots de 32 bits :
champs de 16 et 8 bits, chaînes (`docs/donnees_jeu.md` ; `docs/portage_natif.md` §3). Sur un hôte petit-boutiste,
les données Mac demandent de retourner chaque scalaire selon sa taille, **y compris dans les 85 % de vrac**, donc de
connaître le type des éléments de chaque tableau. Les données PC, elles, ne demandent aucun retournement sur un tel
hôte ; seule reste la traduction des pointeurs (`docs/portage_natif.md` §3).

Le Mac ne retourne que les formats restés petit-boutistes sur les deux versions : archives `.cnt`, images GF,
banques de sons et sauvegardes, par la classe `CByteSwap` de ZonicLib (`docs/portage_natif.md` §3 ;
`docs/format_sauvegarde.md`).

### Mac et PC : même disposition, contenu différent

D'après `docs/donnees_jeu.md` (« Différences de contenu », « Cause des écarts », analyse du 2026-12-08) :

* même taille pour 59 `.lvl` sur 123 seulement ; nombre de pointeurs différent dans 46 `.ptr` sur 115 ;
* **une seule différence de disposition** : dans l'en-tête de chaque niveau, le champ de chemin à zone+0x48 occupe
  **1 024 octets sur Mac** (`_MAX_PATH` de Macdoze) contre **260 sur PC**, d'où 764 octets de plus dès l'en-tête. La
  table des tailles de types de l'exécutable (`PLD_g_stBinaryInfo`) est identique dans `Rayman3.exe` sur ses 241
  premières entrées ;
* tout le reste est du **contenu** : menus en 512 × 384 sur Mac contre 320 × 240 sur PC ; champs de texture
  différents (5 à 9 contre 1, « sans doute des niveaux de réduction ») ; géométries refaites (un maillage de
  `tower_30` de 380 Ko contre 224 Ko) ; réels à 1 ou 2 ULP près ; textes de `fix.lvl` réécrits pour le Mac ;
* sur les 59 `transit.lvl` de même taille, 94,4 % des mots sont égaux à l'ordre des octets près
  (`docs/decompilation.md`, chiffres dits approximatifs par le document lui-même) ;
* **ne jamais mélanger** un fixe d'une version avec les niveaux de l'autre.

Un bug de données est relevé dans chacune des deux versions (`docs/bugs_originaux.md`, « Données du jeu ») : la
somme de contrôle du fixe inscrite dans les niveaux Mac n'a jamais été remise à jour (le jeu affiche un message et
continue), et un élément de collision de `tower_30` PC a une liste d'arêtes trop courte, que les données Mac,
refaites, n'ont pas.

### Les autres ressources

`docs/donnees_jeu.md` (« Autres ressources ») :

| Ressource | Mac / PC |
|---|---|
| archives `.cnt` | même format, petit-boutiste sur les deux |
| textures | Mac `tex16.cnt`, `tex32.cnt` (2 451 entrées) ; PC une archive par CD, `tex*_1.cnt` et `tex*_2.cnt`, 630 doublons, 1 399 noms ; les 1 052 entrées en plus du Mac ne sont visées par aucun niveau (« relevé partiel »). Sur les 1 399 communes, 1 289 sont identiques ; 108 ne diffèrent que sous l'alpha nul, où le Mac a prolongé les couleurs du bord (`docs/xbox_2003.md` §3) |
| images GF | même format ; tramage 32 → 16 bits refait (±1 à 2 niveaux) |
| sons | identiques octet pour octet (chapitre 9) |
| vidéos | PC Bink `.bik` 320×400 ; Mac MPEG-4/AAC, et 7 vidéos multilingues en image seule plus un `.mp3` par langue et un `.smil` (chapitre 7) |
| textes | Windows-1252 dans `fix.lvl` sur les deux |
| configuration | PC `Ubi.ini` ; Mac registre émulé `Preferences Data` |

`vignette.cnt` a les mêmes 16 fichiers des deux côtés, au contenu identique une fois déchiffré, mais leur ordre
change ; la clé XOR dépend du rang, donc les octets bruts diffèrent. Les noms de fichiers diffèrent par la casse :
il faut les ouvrir sans en tenir compte.

### Le choix : traduire au chargement

La décision de portage est écrite dans `docs/donnees_jeu.md` (« Chargement natif ») : les structures sont traduites
**une fois au chargement**, depuis la disposition du fichier (pointeurs de 32 bits, ordre détecté) vers la
disposition native 64 bits, et le retournement des octets se fait dans la même passe. On ne cherche pas à garder le
programme sous 4 Go.

Trois stratégies ont été pesées (`docs/portage_natif.md` §4) :

| | traduction complète | **hybride (retenue)** | poignées de 32 bits |
|---|---|---|---|
| principe | copie native de chaque instance, vrac compris | vrac laissé dans le tampon ; structures à pointeurs recopiées en disposition native ; table « décalage du fichier → adresse native » | zones dans une arène de moins de 4 Go, pointeurs en décalages de 32 bits |
| code du jeu | inchangé | inchangé | 1 338 champs à changer, contraire à la décision |
| risque | vrac mal borné | pointeur oublié, mais détecté par le `.ptr` | énorme diff dans `src/` |

Le `.ptr` sert d'**oracle de complétude** : chaque mot relogé doit tomber dans un champ pointeur d'une instance
typée, et un champ pointeur vaut 0 ou un mot relogé. Seule exception : 0xcdcdcdcd, mémoire non initialisée vidée
telle quelle, à traduire par NULL (`docs/portage_natif.md` §2).

### Le schéma, puis le chargeur C

Le typage a été construit en trois vagues (`docs/portage_natif.md`, vagues 17 à 19 ; `docs/decompilation.md`) :

* **vague 17** (2026-12-09) : schéma de types dans `tools/loader/schema/*.py`, mesuré par `walk.py`. Chaque
  annotation cite la fonction qui lit le champ. Fixe : 100 % de ses 18 563 pointeurs ; 114 zones lisibles : 99,54 % de
  1 803 233 pointeurs, aucune instance rejetée ;
* **vague 18** (2026-12-10) : 123 zones (fixe, 61 niveaux, 53 transitions avec pointeurs, 8 sans), 99,996 % des
  1 821 796 pointeurs relogés atteints, aucune instance rejetée ; traducteur de référence `translate.py` (fixe et
  intro_15 vers arm64, auto-vérification sans erreur). Taille native : +29,5 % pour le fixe, +20 % pour intro_15 ;
* **vague 19** (2026-12-10) : chargeur C dans `port/loader/`, bibliothèque C standard seulement, 21 règles en C et
  tables générées par `tools/loader/gen_loader.py` (475 types, 1 453 champs, 177 annotations). **Image identique
  octet pour octet** à celle de `translate.py` sur les 62 zones Mac et les 62 zones PC, sous AddressSanitizer et
  UBSan. Temps : fixe ≈ 50 ms, intro_15 ≈ 90 ms.

Le chargeur (`port/loader/r3_loader.h`) garde le tampon de la zone, recopie champ par champ dans une arène chaque
instance dont la disposition native diffère, et recible tous les pointeurs relogés par la table. Une zone n'est
utilisable qu'après celles qu'elle désigne : le fixe d'abord, puis le niveau et sa transition ensemble.

```
fichier .lvl (32 bits, ordre détecté)          mémoire native (64 bits)
+-------------------------------+              +----------------------------+
| répertoire (lu au curseur)    | -- copié --> | globales du jeu            |
| structures à pointeurs        | -- recopié > | arène, disposition native  |
| vrac : sommets, clés, octrees | -- gardé --> | tampon (retourné si Mac)   |
+-------------------------------+              +----------------------------+
.ptr : liste de tous les mots relogés  --> table décalage → adresse native
```

Les tampons de **variables de conception** de l'IA sont réagencés à leur taille native (alignement 8 ;
`ulOffsetInDsgMem` et `ulSize` réécrits), et les identifiants d'événements sonores des tables non relogées sont
remplacés par l'adresse de l'événement après le chargement des banques (même document, vagues 18 et 19).

### Branché dans le jeu, puis corrigé en jouant

À la vague 20 (2026-12-10), le jeu natif charge le fixe et menumap avec le chargeur C, tourne dans la boucle de jeu,
et recharge le niveau à la demande des scripts, sans plantage (400 s sous AddressSanitizer, 90 s sans), sur données
Mac et PC (`docs/portage_natif.md`, « Vague 20 »). Le lot de la même vague a typé les derniers octets : 100 % des
pointeurs atteints sur Mac et PC, 0 rejet.

Plusieurs défauts ne sont apparus qu'en jouant (même document, « Premières parties jouées ») :

* deux tableaux de l'octree de collision n'avaient pas de longueur dans le schéma ; leurs octets non typés étaient
  retournés par mots de 4 sur les données Mac, d'où un plantage de la collision de la caméra ;
* les tableaux de vecteurs des variables de conception rangeaient chaque réel dans son propre mot de 8 octets, alors
  que le jeu lit trois réels contigus : des lums jaunes apparaissaient dans le ciel d'Intro_15. Défaut commun à
  tous les tableaux de vecteurs de tous les niveaux ;
* les noms des emplacements de marqueurs musicaux sont maintenant copiés comme des chaînes (chapitre 9).

`ldrcompare` reste à 62/62 Mac et PC après ces corrections (`git log`, commits `4c4b935`, `3667985`, `8f2a8a6`).

### Lancer le jeu sur une installation PC

Depuis le 2026-12-12, il suffit de désigner le dossier d'une installation PC ; rien n'est recopié, et aucun fichier
du Mac n'est nécessaire (`docs/portage_natif.md`, « Données PC ») :

* le jeu Mac ouvre une seule archive de textures, le PC en a une par CD : quand `X.cnt` manque et que `X_1.cnt` et
  `X_2.cnt` sont là, `port/r3_cnt.c` présente une **archive virtuelle fusionnée** (984 + 1 045 fichiers réunis en
  1 399), dont la table est construite en mémoire et les données lues en place ;
* la carte d'éclairage `lightmap\lm.gf`, d'abord notée introuvable, est dans ces archives ;
* les images se lisent comme celles du Mac, sans retournement supplémentaire ;
* un film Mac absent est remplacé par le `.bik` de même nom (chapitre 7) ;
* `drivers\themeprog.hxc` manque sans effet, et `Mac Strings` est vide sur Mac aussi.

Vérifié sur l'écran-titre, Intro_15, Wood_10, Knaar_70, Sea_10 et Swamp_60, 40 s chacun (même section).

### Le chargeur sur PS Vita (32 bits)

Les tables du chargeur existent aussi pour ARMv7 (`port/loader/r3_loader_tables_armv7.c`). Exécuté dans l'émulateur
Vita3K, il rend les 62 zones Mac et les 62 zones PC identiques octet pour octet à la référence
(`docs/portage_natif.md`, « Portage Vita : premiers pas », 2026-12-13).

Deux trous sont pourtant apparus en lançant le jeu, **invisibles à ce banc parce que la référence avait les
mêmes** : une structure de même disposition que le fichier n'était pas recopiée, et le jeu la lisait avec les mots
pointeurs du fichier (textes nuls, liste des familles aberrante). Désormais toute structure qui contient un
pointeur est recopiée et traduite comme en 64 bits, et chaque mot relogé resté dans le tampon y reçoit son adresse
native. Vérifié : 62/62 zones Mac en ARMv7, arm64 inchangé (même document, « Le jeu sur Vita »).

### Les packs de données

`tools/pack/r3pack.py` assemble un dossier de données à partir des copies du joueur, selon un profil : fidèle,
restauré (apports de la Xbox de 2003), remaster (textures et films HD) ou `vita` (`docs/packs.md`,
`docs/pack_vita.md`). Trois mécanismes touchent les données :

* **l'ordre des octets des niveaux** se choisit. Le convertisseur retourne exactement les intervalles que le
  traducteur de référence retourne, plus les nombres de faces de l'octree, et ajuste les 764 octets de l'en-tête.
  Trois contrôles : image native identique, aller-retour identique, relecture sans erreur ; justes sur les niveaux
  essayés, puis sur les 59 niveaux du pack Vita ;
* **les textures remplaçantes** (`remplacements/tex32/…`) sont prises à l'envoi au pilote, si elles sont plus
  grandes et de même proportion ; le moteur garde les tailles d'origine dans ses structures
  (`docs/portage_natif.md`, « Textures remplaçantes des packs » ; chapitre 8) ;
* **les réglages du pack** (`reglages_pack.ini`) ne servent que pour les clés absentes du fichier du joueur, dont
  les choix l'emportent toujours.

**Les niveaux de la version HD** se prennent en entier, fixe compris, et se convertissent en disposition Mac
(`--jeu=hd`, expérimental) : les 59 niveaux se convertissent et se relisent sans erreur, et 10 essais en jeu ont
tourné sans plantage. Mais les textes y sont illisibles et l'ombre des personnages absente, pour un gain faible :
92 % des comportements d'IA sont identiques et la collision ne change nettement que dans quelques niveaux. La
recommandation est de ne pas y investir pour l'instant (`docs/plan_ameliorations.md` §4.5 ; `docs/hd_niveaux.md`,
« Bilan »).

### Les sauvegardes

Le format est établi d'après le code (`src/sav2/sav2.c`), la classe `CByteSwap` de ZonicLib, les gabarits du portage
et les cinq sauvegardes du joueur (`docs/format_sauvegarde.md`).

* **Emplacement** : `<dossier des sauvegardes>\<nom>.sav`, sur Mac `~/Library/Preferences/UbiSoft/Rayman 3/Saved/` ;
  en natif `<R3_USER_DIR>/SaveGame/<nom>.sav`, même format que le Mac. Le nom fait 9 caractères au plus pour le
  code, mais la grille de saisie du menu n'en a que 5.
* **Couche 1** : une clé de 4 octets (`rand() | 0x80018001`, `rand` de la bibliothèque MSL), puis des paquets. Avant
  chaque octet, la clé tourne de 29 bits à gauche et l'octet est combiné par ou exclusif avec son octet faible. Les
  paquets alternent plages d'octets nuls et plages de données écrites du dernier au premier, 127 octets au plus. Le
  découpage est déterministe : même clé, même contenu, même fichier.
* **Couche 2** : un en-tête `SAV2_tdstHeader` de 232 octets, les options du jeu (36 octets), puis les champs
  déclarés, et un octet nul final.
* **Ordre des octets** : le portage Mac **garde le format du PC** (petit-boutiste), sauf les vecteurs, copiés tels
  quels, et les noms de 2 ou 4 octets. Les sauvegardes réelles n'ayant aucun de ces champs, elles ont **les mêmes
  octets sur Mac et sur PC**.
* **Bug de l'original** : la lecture décode tout dans un tampon de 1 024 octets jamais agrandi ; les sauvegardes du
  jeu se décodent en 510 octets.

`tools/savetool.py` lit, réécrit (sortie identique à l'octet près si rien n'est modifié) et convertit ces fichiers.
Un essai en jeu d'une sauvegarde générée (niveau `Moor_00`, quatrième environnement) a été listé, chargé et lancé ;
les bits d'état propres aux niveaux (pouvoirs, événements vus, « très probablement » ceux de `global save`) restent à
identifier (`docs/decompilation.md`, 2026-12-08).

En natif, trois écarts 64 bits corrompaient le fichier écrit (taille d'élément codée à 24 octets, type d'un
paramètre d'IA lu au décalage 32 bits, options copiées depuis une globale de 4 octets distincte) ; ils sont
corrigés, et `savetool.py check` redonne le fichier à l'octet près (`docs/portage_natif.md`, « Sauvegardes jamais
écrites »). Sauvegarde et chargement sont confirmés en jouant le 2026-12-13 (même document, « Parties jouées »).

## Où ça vit

| | |
|---|---|
| les constats | `docs/donnees_jeu.md`, `docs/portage_natif.md` (« Chargement d'un niveau », « Chargeur natif » et vagues 17 à 20, « Données PC », « Le jeu sur Vita »), `docs/format_sauvegarde.md`, `docs/decompilation.md` (« Données Mac et PC », « Structures ») |
| le chargement de l'original | `src/mnc/mnc.c`, `src/pld/` (`pld_load.c`, `pld_fix.c`), `src/fil/` (fichiers, `.cnt`, GF, JPEG) |
| le chargeur natif | `port/loader/` (`r3_loader.c`, `r3_loader_rules.c`, `r3_loader_tables_*.c`) ; sa colle `port/glue/r3_zones.c` |
| le schéma et la référence | `tools/loader/` (`schema/`, `walk.py`, `translate.py`, `gen_loader.py`, `ldrtest.c`, `ldrcompare.py`) |
| les données PC | `port/r3_cnt.c` (archives fusionnées), `port/win32_files.c` |
| les packs | `docs/packs.md`, `docs/pack_vita.md`, `docs/hd_niveaux.md`, `tools/pack/` (`r3pack.py`, `niveaux.py`, `carte_ordre.py`, `niveaux_hd.py`, `gfio.py`), `tools/loader/hd_to_mac.py` |
| les outils de données | `tools/donnees/` (`lvl.py`, `lvl_align.py`, `cnt.py`, `gf.py`), `tools/cmp_data.py`, `tools/cmp_struct.py`, `tools/cmp_resync.py` |
| les structures du portage Mac | `include/r3_templates.h`, `tools/templates.py` |
| les sauvegardes | `src/sav2/`, `tools/savetool.py` |

## Ce qui n'est pas établi

* **Les gros niveaux Mac et PC n'ont pas pu être réalignés** par `tools/cmp_resync.py` (« à reprendre »,
  `docs/decompilation.md`).
* **`GLI_BIG_GLOBALS->ulUnknown5a594`** : pointeur ou valeur, « à établir » (`docs/portage_natif.md`, relevé de
  `PLD_fn_vLoadLevel`, point 3).
* **Le chargeur natif n'a qu'une seule zone de transition à la fois**, et la restauration des pointeurs externes se
  fait sans le test de plage de l'original (« Vague 20 », problèmes ouverts).
* **Le champ de texture « 5 à 9 contre 1 »** entre niveaux Mac et PC : `docs/donnees_jeu.md` y voit « sans doute
  des niveaux de réduction », mais `docs/xbox_2003.md` §3 trouve les mêmes réductions dans les archives des deux
  versions (2 exceptions). Le rôle du champ n'est donc pas établi.
* **Les niveaux HD** : polices et poignées de textes, listes d'arêtes des ombres, procédures d'IA propres à la HD
  et sons demandés restent à traiter (`docs/packs.md`, « Jeu de niveaux HD »).
* **Le compte des pointeurs externes écrits dans le fixe** a été corrigé par le document lui-même : l'étude disait
  321 à 381, la vague 18 en compte 32 (`docs/portage_natif.md` §1).
* **Les bits d'état des niveaux dans une sauvegarde** ne sont pas identifiés ; la frontière des niveaux entre
  environnements est « supposée » (`docs/format_sauvegarde.md`, « Progression »).
* **Les points à vérifier de l'inventaire 64 bits** : index compressés des octrees (même flux sur PC ?), relecture de
  `MNC_g_ulLastChecksum`, signe de `char` dans CodeWarrior (`docs/portage_natif.md`, « À vérifier »).
* **Les entrées en plus des textures Mac** ne sont visées par aucun niveau d'après un relevé **partiel**.
