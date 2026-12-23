<div class="titre">

# Le moteur de Rayman 3, lu et reconstruit

<p><strong>La version Mac 1.0.2 (PowerPC), sa décompilation fonctionnelle et son portage natif</strong></p>
<p>Un livre pour développeurs, à lire dans l'ordre</p>
<p><em>Brouillon du 2026-12-12</em></p>

</div>

# Table des matières

- [Avant de commencer](#avant-de-commencer)
- **[Partie I — Le jeu et la méthode](#partie-i)**
  - [1. Un jeu de 2003 et sa version Mac](#1-un-jeu-de-2003-et-sa-version-mac)
  - [2. Lire un exécutable PowerPC](#2-lire-un-executable-powerpc)
  - [3. Prouver qu'une fonction est la même](#3-prouver-qu-une-fonction-est-la-meme)
- **[Partie II — Le moteur](#partie-ii)**
  - [4. La trame du moteur](#4-la-trame-du-moteur)
  - [5. Les données et leur chargement](#5-les-donnees-et-leur-chargement)
  - [6. L'IA et son interprète](#6-l-ia-et-son-interprete)
  - [7. Le monde, les personnages, la caméra](#7-le-monde-les-personnages-la-camera)
- **[Partie III — Images, sons et films](#partie-iii)**
  - [8. L'image d'origine : du GLI à Direct3D 8](#8-l-image-d-origine-du-gli-a-direct3d-8)
  - [9. L'image du portage : Direct3D 8 émulé, rendu par Vulkan](#9-l-image-du-portage-direct3d-8-emule-rendu-par-vulkan)
  - [10. Le son](#10-le-son)
  - [11. Les films](#11-les-films)
- **[Partie IV — Le portage, et la suite](#partie-iv)**
  - [12. Le portage : une interface abstraite, un dorsal par plate-forme](#12-le-portage-une-interface-abstraite-un-dorsal-par-plate-forme)
  - [13. Ce qui reste ouvert](#13-ce-qui-reste-ouvert)

<a id="avant-de-commencer"></a>

# Avant de commencer

## À qui s'adresse ce livre

Vous écrivez des jeux ou des outils. Vous connaissez sans doute Unity, vous avez écrit du C et un peu de
C++, vous avez déjà poussé des triangles dans OpenGL ou dans Vulkan, et peut-être lu quelques lignes
d'assembleur. Vous n'avez jamais ouvert un moteur de 2003 de l'intérieur, et vous aimeriez comprendre comment
on en reconstruit un : non pas la liste de ses formats de fichiers, mais la façon dont il est bâti, et ce qu'il
faut faire pour qu'il tourne de nouveau, à l'identique, sur des machines que ses auteurs n'ont jamais vues.

Ce livre suit un jeu, *Rayman 3*, dans une version précise : celle que Zonic a portée sur Mac à la fin de 2003,
mise à jour en 1.0.2. Il raconte comment le projet rayman3-source-port a lu son exécutable PowerPC, l'a réécrit en C
fonction par fonction en prouvant chaque fois que le C fait exactement la même chose, puis a sorti ce C de son
cocon pour en faire un programme natif 64 bits, avec un rendu Vulkan, un son SDL3 et des films décodés par
FFmpeg. C'est ce programme que le livre appelle le **portage natif**. Ce n'est pas une recompilation statique :
aucun code machine n'est traduit automatiquement, c'est le C réécrit qui est compilé.

## Ce que ce livre n'est pas

Ce dépôt a aussi un **manuel** (`../manual/`), rédigé en parallèle : c'est l'ouvrage de référence, celui
qu'on ouvre avec une question précise. Ce livre est l'autre chose : il se lit **de la première page à la
dernière**, chaque chapitre s'appuie sur les précédents, il garde peu de chiffres (seulement ceux qui portent
une idée) et il explique les mécanismes par des schémas et des comparaisons.

Les deux sont des récits **dérivés**. Les constats, avec leurs preuves, sont dans les documents de `../docs/`
et dans le `../docs/decompilation.md` du projet ; le code de `../src/` et de `../port/` est la vérité dernière. **Si ce livre
contredit `docs/`, c'est `docs/` qui a raison**, et le livre n'est jamais cité comme preuve de quoi que ce soit.
Quand les documents disent d'une chose qu'elle est « supposée » ou « à vérifier », le livre le dit aussi.

## Comment il est organisé

**La partie I** présente le jeu et la méthode : pourquoi la version Mac, comment on lit un exécutable
PowerPC, et comment on prouve qu'une fonction réécrite en C est la même que l'originale.

**La partie II** ouvre le moteur : ce que fait une trame, comment les niveaux sont chargés (et pourquoi c'est
le plus gros chantier du portage), le petit ordinateur qui exécute les scripts des personnages, et le monde
où ils vivent : hiérarchie, secteurs, collisions, caméras.

**La partie III** traite de ce qui sort de la machine : l'image telle que le jeu la demandait à Direct3D 8,
l'image telle que le portage la rend avec Vulkan, le son, et les films.

**La partie IV** rassemble l'architecture du portage (une interface abstraite par service, un dorsal par
plate-forme) et ce qui reste ouvert.

Au fil des chapitres, des encadrés comme celui-ci traduisent une idée dans des termes que vous connaissez
peut-être déjà :

> **Depuis Unity :** un encadré de ce genre rapproche un mécanisme du moteur de l'idée la plus proche dans
> Unity, OpenGL ou Vulkan. La correspondance n'est jamais exacte, et l'encadré dit où elle s'arrête.

## Un exemple qui revient

Un lieu revient souvent : **Intro_15**, le premier niveau où l'on contrôle vraiment Rayman. On y voit une
cinématique où Murfy, le petit personnage volant qui sert de guide, explique les commandes ; des plateaux
entourés d'une eau qui reflète le ciel ; une porte de bois flanquée de piliers ; un tutoriel qui affiche
« To jump, press the jump button. », sans empêcher Rayman de se déplacer. C'est aussi le niveau où le
portage natif a buté le plus souvent, et presque chaque partie du moteur y a laissé une trace : la caméra, l'IA
de Murfy, le son des répliques, le reflet de l'eau, le chargeur de données. Quand un chapitre présente un
mécanisme, il dira souvent où on le voit dans Intro_15.

## Conventions

Les noms de fonctions et de structures sont ceux du code (`fn_vOneTrame`, `HIE_tdstSuperObject`) : ils viennent
pour la plupart de l'exécutable Mac lui-même, qui les a gardés (chapitre 2). Les chemins de fichiers sont
relatifs à la racine du dépôt. Les variables d'environnement du portage commencent par `R3_`. Les dates sont
celles du journal du projet, en décembre 2026.

<h1 class="part" id="partie-i">Partie I — Le jeu et la méthode</h1>

<a id="1-un-jeu-de-2003-et-sa-version-mac"></a>

# 1. Un jeu de 2003 et sa version Mac

## Un moteur, plusieurs vêtements

*Rayman 3* est sorti d'abord sur PC, sous Windows, en 2003. Comme beaucoup de jeux de son époque, il est fait
de deux couches très différentes. En dessous, un **moteur** écrit en C par Ubisoft : la hiérarchie des objets,
la mécanique, les collisions, les caméras, l'interprète des scripts, le chargeur de niveaux, le pilote
d'affichage. Au-dessus, des **données** : des niveaux binaires, des textures, des banques de sons, des films.
Le moteur parle au système par quelques portes bien délimitées : Win32 pour les fenêtres, les fichiers et les
fils d'exécution ; Direct3D 8 pour l'image ; DirectInput 8 pour le clavier et les manettes ; une bibliothèque
de son d'Ubisoft, « usnd », écrite en C++.

À la fin de 2003, le studio Zonic a porté le jeu sur Mac, et Feral l'a édité. Zonic n'a pas réécrit le moteur :
il l'a **recompilé** pour PowerPC avec CodeWarrior, le compilateur des Mac de l'époque, et l'a posé sur des
couches de compatibilité qui imitent ce que le moteur croit trouver :

- **IndirectX** imite DirectX 8, et traduit ses appels vers OpenGL ;
- **Macdoze** imite les services de Win32 (fichiers, fils, fenêtres, registre) ;
- **ZonicLib** fournit le reste, notamment la classe `CByteSwap` qui retourne l'ordre des octets.

La logique du jeu est donc **la même** sur PC et sur Mac. Seuls l'affichage, le son et les entrées passent par
des chemins différents.

```text
         PC (2003)                              Mac (fin 2003, mise à jour 1.0.2)
  +----------------------+                 +----------------------+
  |  moteur C d'Ubisoft  |   même source   |  moteur C d'Ubisoft  |
  |  compilé pour x86    |  ------------>  | compilé pour PowerPC |
  +----------------------+                 +----------------------+
  | Win32 | Direct3D 8   |                 | Macdoze | IndirectX  |
  | DirectInput | usnd   |                 | (Win32) | (DX8->GL)  |
  +----------------------+                 | usnd (C++), ZonicLib |
                                           +----------------------+
```

> **Depuis Unity :** imaginez un jeu Unity dont on n'aurait plus le projet, seulement la version compilée pour
> deux plates-formes. Le code du jeu (vos scripts, le moteur) est le même ; ce qui change, c'est la couche qui
> parle au système et à la carte graphique. Toute la stratégie de ce livre consiste à reconstruire le premier
> et à remplacer la seconde.

## Pourquoi partir de la version Mac

Le plan de départ du projet, à la mi-octobre 2026, faisait de la version Mac un simple dictionnaire de noms, et
de la version Windows la référence de comportement. Le 4 décembre, la version Mac 1.0.2 est devenue la base
complète, pour la lecture comme pour la vérification. Le `docs/decompilation.md` du projet donne quatre raisons, et chacune
revient plus loin dans ce livre.

**Les noms.** L'exécutable Mac garde environ 6 700 noms de fonctions dans son fragment principal, dont environ
2 500 du moteur. Ils sont « décorés » à la manière de CodeWarrior, c'est-à-dire qu'ils portent **le type de
chaque paramètre**. L'exécutable Windows n'en a qu'environ 200, sans types. Quand on réécrit une fonction en C,
connaître son nom, ses paramètres et leurs types d'avance change tout (chapitre 2).

**Les structures.** Le portage Mac contient des « gabarits de byte-swap » : pour retourner les octets des
données lues sur disque, Zonic a décrit chaque structure champ par champ. Ce sont 215 structures et 1 425 champs,
avec leurs noms, que Windows ne donne nulle part.

**La vérification.** Le binaire PowerPC tourne en entier dans un émulateur (ci-dessous), et chacune de ses
fonctions peut être exécutée isolément, sur un processeur émulé fidèle au G4, puis comparée au bit près à la
version réécrite. Côté Windows, il aurait fallu injecter du code dans le jeu, sans moyen de comparer fonction par
fonction de façon reproductible (chapitre 3).

**Le code produit est portable.** Le résultat est du C ordinaire, sans assembleur ni dépendance au PowerPC ;
quelques règles de compilation le rendent exact aussi sur ARM64 et x86-64.

Ce choix a un prix, que le projet assume. La référence de comportement est le couple « exécutable Mac 1.0.2 et
données Mac » : les données Mac datent de décembre 2003 et le moteur de l'exécutable a été compilé en avril 2004,
alors que les données PC datent de février 2003. Des écarts de contenu entre ces builds restent possibles. Les
calculs en virgule flottante suivent le PowerPC (simple précision, opérations fusionnées), pas le x87 du PC : un
calcul de physique peut différer de la version Windows au dernier bit. Enfin, le code propre au portage Mac
(IndirectX, Macdoze, la boucle de jeu de Zonic) n'est pas du moteur ; il n'est réécrit que là où le moteur en
dépend.

## Les mêmes données, mais pas les mêmes octets

Le jeu Mac tient sur trois CD : le premier porte l'installeur, le deuxième le son, le troisième les vidéos. Sur le disque installé, on trouve un dossier `GAMEDATABIN` qui contient les niveaux, et
un dossier de vidéos.

La comparaison avec la version PC (celle que distribue GOG, extraite de son installeur) réserve une
surprise. Le **format** est le même, mais pas les octets :

- les niveaux Mac (`.lvl` et `.ptr`) sont **déjà en gros-boutiste** sur le disque, alors que ceux du PC sont en
  petit-boutiste ;
- les niveaux Mac ont été **refabriqués** : `fix.lvl` est daté du 9 décembre 2003 sur Mac et du 20 février 2003
  sur PC, les menus sont en 512 × 384 sur Mac et en 320 × 240 sur PC, certaines géométries ont été refaites, et
  des réels diffèrent d'une ou deux unités du dernier chiffre (calculés sur un autre processeur) ;
- une seule différence de **disposition** sépare les deux : un champ de chemin, dans l'en-tête de chaque niveau,
  fait 1 024 octets sur Mac et 260 sur PC (la taille d'un chemin maximal dans chacune des deux couches système) ;
- les banques de sons, elles, sont **identiques octet pour octet** sur les deux versions, en petit-boutiste ;
- les vidéos ne sont pas les mêmes : QuickTime et MPEG-4 sur Mac, Bink sur PC.

Le chapitre 5 revient en détail sur ces fichiers. Retenez pour l'instant une conséquence : on ne mélange jamais
le fichier commun d'une version avec les niveaux de l'autre, et la référence de test reste le Mac avec ses propres
données. Les données PC servent au portage, parce qu'elles sont plus faciles à trouver et que la plupart des
machines visées sont petit-boutistes.

## Faire tourner l'original : rppc

Pour comparer, il faut d'abord faire tourner l'original. Le projet s'appuie sur **rppc** (« rosetta-ppc »),
un émulateur développé à part, dans un dépôt privé, qui recrée « Rosetta 1 » sur un Mac Apple Silicon : il lance
une application PowerPC de Mac OS X 10.4 ou 10.5 comme une application native. Son principe tient en quatre
points :

- tout le processus PowerPC est émulé : l'application, mais aussi le chargeur dynamique, la bibliothèque système,
  Carbon, AppKit, QuickTime, pris dans une copie de Mac OS X 10.4.11 ;
- le processeur est Unicorn (lui-même tiré de QEMU), corrigé pour se comporter comme le G4 (PowerPC 7447A) et
  vérifié par des tests différentiels contre un vrai iBook ;
- les appels au noyau ne sont pas émulés : ils sont convertis vers le noyau macOS de l'hôte ;
- le serveur de fenêtres et le serveur de polices tournent face à une visionneuse de l'hôte, et OpenGL passe en
  natif par des « passerelles » (une instruction réservée suivie d'un numéro).

Le 4 décembre 2026, Rayman 3 1.0.2 tourne dans rppc, avec le son et les vidéos : logo d'Ubisoft, écran titre,
menu, saisie du nom, premier niveau.

![Le logo d'Ubisoft, joué par le jeu d'origine dans rppc.](../docs/2026-12-04_video_ubisoft_rppc.png)
<p class="legende">Figure 1.1 — La première vidéo du jeu, dans l'original émulé par rppc.</p>

![L'écran titre du jeu d'origine dans rppc.](../docs/2026-12-04_titre_rppc.png)
<p class="legende">Figure 1.2 — L'écran titre, dans l'original émulé.</p>

![Le premier niveau du jeu d'origine dans rppc.](../docs/2026-12-04_niveau1_rppc.png)
<p class="legende">Figure 1.3 — Le premier niveau, dans l'original émulé.</p>

Le projet se sert de rppc de trois façons, que les chapitres suivants détaillent :

1. **jouer à l'original**, pour voir ce que le jeu fait vraiment ;
2. **prendre des instantanés** (tous les registres et toute la mémoire) à l'entrée de fonctions choisies,
   pendant une partie, pour rejouer ensuite ces fonctions sur un état réel. Cette capture est un ajout local à
   rppc, propre à ce projet ;
3. **fournir le processeur des bancs** : le même Unicorn corrigé exécute, dans les outils de vérification, la
   fonction d'origine et sa version réécrite.

> **Depuis Vulkan :** pensez à rppc comme à une couche de validation poussée à l'extrême. Elle ne se contente
> pas de vérifier les appels ; elle permet de figer l'état complet du programme au moment d'un appel et de le
> rejouer autant de fois qu'on veut.

## Ce que fait le projet

Le projet rayman3-source-port poursuit un seul but, écrit en tête de `docs/decompilation.md` : **un code C au comportement
équivalent à celui du jeu, vérifié contre l'exécutable Mac PowerPC d'origine**. Ce n'est pas une décompilation
« à l'identique » au sens où l'entendent certains projets, qui cherchent à produire le même binaire avec le même
compilateur. Ici, on ne cherche pas le même assembleur ; on cherche le même **comportement**, au bit près, sur
toutes les entrées qu'on sait produire. C'est ce qu'on appelle une décompilation fonctionnelle.

Le travail s'est fait par **vagues** : à chaque vague, plusieurs lots de fonctions, souvent confiés à des agents
travaillant en parallèle sur des modules distincts, puis une vérification complète. Les premières vagues ont
traité les « feuilles » (des fonctions qui n'appellent personne, comme celles des mathématiques), les suivantes
des fonctions de plus en plus grosses, jusqu'à la boucle principale du jeu. Le dépôt s'organise ainsi :

| Dossier | Contenu |
|---|---|
| `src/` | le code de référence : un dossier par module du moteur (`mth`, `hie`, `col`, `cam`, `gli`, `ai`…), du C vérifié au banc |
| `include/` | les gabarits de structures tirés de l'exécutable |
| `tools/` | les outils : lecture de l'exécutable, bancs, captures, chargeur, son, données |
| `port/` | la couche du portage natif : système, fenêtre, rendu, son, vidéo, chargeur |
| `docs/` | les constats, avec leurs preuves |

À la date de ce brouillon, la suite de vérification compte 2 929 fonctions d'origine identiques au bit près,
et 3 en échec, toutes expliquées (chapitre 3). L'exécutable natif se lie sans symbole manquant, charge les niveaux
Mac comme PC, et se joue : on a traversé les premiers niveaux, chargé directement une dizaine de niveaux de la suite
du jeu, rendu la 4K à 60 images par seconde sur un portable récent.

## Ce qu'il faut retenir

- Le moteur est le même sur PC et sur Mac ; seules les couches de compatibilité diffèrent.
- La version Mac a été choisie parce qu'elle garde les noms, les structures, et qu'elle se laisse exécuter
  fonction par fonction dans un émulateur fidèle.
- Les données Mac et PC ont le même format, mais pas les mêmes octets ; la référence de test est le Mac avec ses
  données.
- Le but n'est pas de reproduire le binaire, mais le comportement, au bit près.

<a id="2-lire-un-executable-powerpc"></a>

# 2. Lire un exécutable PowerPC

## Ce qu'on a entre les mains

Au départ, il y a un fichier : l'application `Rayman 3`, version 1.0.2, telle qu'on la lance sur un Mac de 2004.
Pas de source, pas de fichier de symboles de mise au point. Ce chapitre raconte ce qu'on peut en tirer, et
pourquoi c'est beaucoup plus que ce que donne la version Windows.

### Un conteneur PEF et des « fragments »

Les applications Mac de cette génération, quand elles sont compilées pour le Code Fragment Manager (CFM),
rangent leur code dans un conteneur **PEF**. Un conteneur contient un ou plusieurs *fragments* ; celui qui nous
intéresse, le fragment principal, porte le moteur et le code de Zonic. Il a deux sections utiles :

- une **section de code**, les instructions PowerPC ;
- une **section de données**, stockée compressée (« pidata »), qui contient les variables globales, les tables
  de pointeurs de fonctions, les chaînes, et une liste de **relocations** à appliquer au chargement.

L'outil `tools/pefreloc.py` décompresse la section de données, applique les relocations, lit les imports (les
fonctions des bibliothèques du système), les exports et les deux points d'entrée (principal et initialisation).
`tools/pefemu.py` charge le résultat dans Unicorn et sait exécuter une fonction isolée ; un appel à une
bibliothèque du système y est remplacé par une instruction qui rend zéro. C'est la graine des bancs du
chapitre 3.

### Le PowerPC, juste ce qu'il faut

Le G4 est un processeur 32 bits **gros-boutiste** : le premier octet d'un mot en mémoire est son octet de poids
fort. Il a trente-deux registres entiers (`r0` à `r31`), trente-deux registres flottants (`f0` à `f31`), et
quelques registres spéciaux : le registre de condition `CR`, découpé en champs de quatre bits ; le compteur
`CTR`, qui sert aussi d'adresse pour les appels indirects ; l'état des flottants `FPSCR`. Une fonction reçoit ses
arguments entiers dans `r3`, `r4`… et ses arguments flottants dans `f1`, `f2`… ; elle rend un entier dans `r3`
et un réel dans `f1`. Ce sont ces deux registres, `r3` et `f1`, que les bancs compareront à la sortie.

Sous CFM, un registre a un rôle de plus : **`r2` pointe vers la TOC** (« table of contents »), une zone au
milieu des données par laquelle passent toutes les globales. Le code lit une variable globale par un décalage
depuis `r2`. Dans ce projet, la TOC se trouve à 0x8000 octets du début de la section de données, et certaines
variables sont rangées dans la zone de la TOC elle-même.

> **Depuis OpenGL :** la TOC joue le rôle de la table des symboles globaux d'un programme lié dynamiquement (la
> GOT des systèmes ELF). Ce qu'il faut retenir, c'est qu'une globale n'a pas d'adresse fixe dans le code : on la
> trouve par un décalage depuis un registre de base, et ce registre change d'un fragment à l'autre.

Le CFM a une dernière particularité, qui a coûté cher au projet : **un pointeur de fonction ne désigne pas du
code**. Il désigne un *vecteur de transition*, deux mots qui contiennent l'adresse du code et la valeur de `r2`
à charger avant de l'appeler. Toutes les tables de pointeurs de fonctions du moteur (celles de l'IA en
particulier, au chapitre 6) sont des tables de vecteurs de transition, et chaque appel indirect passe par
`CTR`.

## Les noms : un cadeau de CodeWarrior

### Des noms décorés, avec leurs types

L'exécutable Windows a perdu presque tous ses noms. L'exécutable Mac en garde environ 6 700, et ces noms sont
**décorés** à la manière de CodeWarrior, parce qu'une partie du code est compilée comme du C++. Un exemple :

```text
fn_p_stEvalTree__FP20HIE_tdstSuperObject_...
^^^^^^^^^^^^^^^  ^^^^^^^^^^^^^^^^^^^^^^^^
nom de la        F : une fonction ; P : un pointeur ; 20 : longueur du nom de type qui suit
fonction         (HIE_tdstSuperObject, 20 caractères) ; puis les paramètres suivants
```

Le nom seul dit donc ce que la fonction reçoit. Le code C reprend ces signatures, et le banc s'en sert pour
savoir dans quels registres placer quels arguments.

### La notation hongroise du moteur

Le moteur suit une convention de nommage stricte, dite hongroise, qui en dit plus encore :

- le **préfixe de module** : `MTH_` pour les mathématiques, `HIE_` pour la hiérarchie, `GLI_` pour l'affichage,
  `SND_` pour le son, et ainsi de suite (une soixantaine de modules, que le chapitre 4 range par rôle) ; les
  fonctions de l'IA, elles, n'ont souvent pas de préfixe ;
- après `fn_`, **le type rendu** : `v` pour rien, `b` pour un booléen, `l` pour un entier long, `p_st` pour un
  pointeur vers une structure, `x` pour un réel, `h` pour une poignée ;
- la même convention pour les variables et les champs : `uc`, `uw`, `ul` pour des entiers non signés de 8, 16
  et 32 bits, `a_` et `d_` pour des tableaux, `g_` pour une globale.

`GAM_g_stEngineStructure`, par exemple, se lit « module GAM, globale, structure ». C'est une aide précieuse,
mais pas une preuve : le banc a rencontré des fonctions dont le nom ment. `INT_fn_xTrinomeResolution` porte un
« x » sans rendre de réel, et `int2dB`, sans préfixe, en rend un. Le banc prend donc le type rendu
dans le nom, et, pour « x », regarde ce que l'original écrit réellement (`f1`, `r3` ou rien) ; quand la
définition C le contredit, c'est le C qui l'emporte.

### Les tables de traceback

CodeWarrior laisse, juste après le code de chaque fonction, une petite **table de traceback** : une longueur sur
16 bits, puis le nom décoré précédé d'un point. Ces tables servaient aux outils de mise au point ; elles servent
ici à découper l'exécutable. Le désassembleur commercial utilisé au début (IDA) avait fusionné 514 fonctions avec
leur voisine et laissé des noms vides ou tronqués. `tools/tb_names.py` refait la liste d'après les tables de
traceback : on passe de 6 240 à 6 754 fonctions.

## Les gabarits de structures

Le portage Mac a dû résoudre un problème que le PC n'avait pas : certaines données du jeu sont écrites en
petit-boutiste (le format du PC), et le PowerPC les lit en gros-boutiste. Pour les retourner, il ne suffit pas
d'inverser les octets de chaque mot de 32 bits : une structure mêle des mots, des demi-mots, des octets et des
chaînes. Zonic a donc décrit **chaque structure lue sur disque**, champ par champ, dans des « gabarits » que la
fonction `CByteSwap::ApplyTemplate` de ZonicLib parcourt.

Ces gabarits sont construits au démarrage par un initialiseur statique C++. `tools/templates.py` exécute cet
initialiseur dans l'émulateur et décode le résultat dans `include/r3_templates.h` : 215 structures, 1 425 champs,
avec leur type, leurs tableaux et leurs compteurs. C'est une carte des données du moteur qu'aucune autre version
ne donne.

Le projet a appris à s'en méfier un peu. Le `docs/decompilation.md` le dit en une phrase : **indicatif seulement, le code fait
foi**. En recompilant, on a trouvé des champs absents (un tableau manque dans l'objet géométrique, et tout ce qui
suit est décalé de 4 octets), des listes comptées pour un seul pointeur alors qu'elles en font trois, des
énumérations comptées pour zéro octet (ce qui décalait toutes les structures contenant une transformation), et
des signes faux. La disposition qui fait foi est celle des en-têtes de `src/`, où chaque structure n'est définie
qu'une fois, dans le module qui la possède, avec des assertions de décalage (`R3_CHECK_OFFSET`) qui échouent à
la compilation si un champ n'est pas à sa place.

> **Depuis Unity :** les gabarits ressemblent à ce que fait le sérialiseur de Unity quand il lit un fichier
> d'assets : une description de type qui guide la lecture champ par champ. La différence, c'est qu'ici on a
> retrouvé la description par hasard, dans un utilitaire de retournement d'octets écrit pour un portage.

## Ce que le compilateur fait dans votre dos

Lire l'assembleur de CodeWarrior pour en faire du C équivalent oblige à connaître ses habitudes. Le `docs/decompilation.md`
les a réunies en règles de compilation, qui valent pour tous les compilateurs du projet.

**Les opérations fusionnées.** Le PowerPC sait calculer `a × c + b` en une seule instruction (`fmadds`), avec un
seul arrondi. CodeWarrior s'en sert souvent. Un compilateur moderne pourrait le faire aussi, ou pas, selon ses
options ; le résultat différerait alors au dernier bit. Le projet interdit donc toute fusion implicite
(`-ffp-contract=off`) et écrit les fusions de l'original **explicitement**, avec les macros `R3_FMA` et `R3_FMS`,
dont les opérandes suivent l'ordre de l'instruction. Le résultat est le même au bit près sur PowerPC, ARM64 et
x86-64 avec FMA.

**La simple précision partout.** Les réels du moteur sont des `float`, et le calcul reste en simple précision.

**Les conversions de réel en entier.** En C, convertir un réel hors de l'intervalle d'un entier est indéfini, et
ARM64 et x86 ne font pas la même chose. Le PowerPC, lui, sature. Toutes ces conversions passent par
`R3_FloatToS32`, qui reproduit la saturation.

**Le calcul modulo 2³².** CodeWarrior calcule les entiers modulo 2³². Un compilateur moderne considère un
débordement signé comme « indéfini » et en profite : sans option, clang a transformé un `--n > 0` en `n > 1`.
D'où `-fwrapv`.

**Pas d'hypothèse sur les types.** CodeWarrior ne réordonnait pas les accès mémoire selon leurs types ; clang
le fait (on parle d'analyse d'alias par type, TBAA), et le code décompilé relit souvent un même mot sous deux
types. D'où `-fno-strict-aliasing`, et `-fno-delete-null-pointer-checks` pour que les tests de pointeur nul ne
disparaissent pas.

**Les petites ruses du compilateur.** CodeWarrior avance parfois la lecture d'un champ avant le test du pointeur
nul qui la protège ; le C fait le test d'abord. Il appelle deux petites routines pour sauver et restaurer les
registres flottants `f14` à `f31` ; il n'y a rien à écrire en C pour elles.

**L'ordre des octets.** Le C ne doit jamais dépendre de l'ordre des octets : il lit un champ, jamais un octet
d'un mot.

## Deux conventions d'appel

Le code d'origine suit la convention d'appel du CFM, héritée d'AIX. Le C recompilé par clang suit celle de
System V. Elles diffèrent sur un point qui compte : sous CFM, **un argument flottant réserve aussi un registre
entier**. Une fonction qui reçoit `(destination, échelle, source)` attend `source` dans `r5` sous CFM, et dans
`r4` sous System V. Les structures passées par valeur sont un autre piège : CodeWarrior peut passer un vecteur de
16 octets dans quatre registres, là où clang passe un pointeur vers une copie. Les « raccords » des bancs
(chapitre 3) se chargent de traduire d'une convention à l'autre, d'après le nom décoré de la fonction appelée.

## Une méthode de lecture

Avec ces outils, la lecture d'une fonction suit toujours le même chemin :

1. `tools/fundump.py` liste les fonctions d'un module qui restent à écrire, avec leurs appels et leurs globales
   annotés, les fonctions appelées d'abord ;
2. `tools/disas.py` donne le désassemblage annoté d'une fonction (`tools/ppcdis.py` passe par le désassembleur
   de LLVM, parce que capstone ignore certaines instructions comme `fcmpo`) ;
3. on écrit le C, avec, avant la fonction, un commentaire qui commence par les **décalages de toutes ses copies
   d'origine** (une même fonction peut figurer à plusieurs adresses dans l'exécutable, avec un code identique),
   puis une ligne qui dit ce qu'elle fait ;
4. le banc la compare à chacune de ses copies.

Les règles de lisibilité sont écrites dans le `docs/decompilation.md` : à exactitude égale, du C qu'un humain lit sans
l'assembleur à côté, des noms explicites (avec « supposé » quand le rôle est deviné), des constantes nommées,
des structures plutôt que de l'arithmétique de pointeurs, et un commentaire court quand une tournure n'est là que
pour la fidélité.

## Le piège qui revient : la condition inversée

Une erreur de lecture revient si souvent dans l'histoire du projet qu'elle mérite d'être nommée tout de suite.
Le PowerPC teste une condition en deux temps : une comparaison (ou une instruction suivie d'un point, comme
`clrlwi.`, qui compare son résultat à zéro) remplit un champ de `CR`, puis un branchement saute selon un bit de ce
champ. `bf eq` se lit « saute si le bit *égal* est **faux** ». Lu à l'envers, il donne un C qui fait exactement le
contraire de l'original, et qui compile, et qui tourne.

Le journal du projet en compte des dizaines. Certaines n'avaient d'effet que sur des valeurs rares ; d'autres
cassaient le jeu de façon spectaculaire, mais on ne l'a vu qu'en jouant au portage, bien plus tard : une écriture
réussie d'un champ de l'IA prise pour un échec fatal (le jeu se fermait à la première accroche à un rebord), une
condition « le personnage est dans le rayon du point de passage » rendue à l'envers (la caméra d'Intro_15 restait
figée de côté). Le chapitre suivant explique pourquoi un banc pourtant exigeant les a laissées passer, et comment
on les a trouvées.

## Ce qu'il faut retenir

- L'exécutable Mac est un conteneur PEF ; les globales passent par la TOC (`r2`) et les pointeurs de fonctions
  désignent des vecteurs de transition.
- Les noms décorés de CodeWarrior donnent les signatures ; les tables de traceback donnent le découpage exact.
- Les gabarits de byte-swap décrivent les structures, mais seul le code fait foi.
- Le C doit neutraliser ce que le compilateur moderne ferait de lui-même : fusions, débordements, alias,
  conversions.
- Le danger le plus fréquent n'est pas une instruction obscure, mais un branchement lu à l'envers.

<a id="3-prouver-qu-une-fonction-est-la-meme"></a>

# 3. Prouver qu'une fonction est la même

## Le problème

Vous venez d'écrire en C une fonction de soixante lignes, d'après un désassemblage de trois cents instructions.
Elle compile. Comment savoir qu'elle fait **exactement** ce que faisait l'originale, sur toutes les entrées, y
compris le dernier bit d'un réel, y compris la façon dont elle écrit dans une globale, y compris ce qu'elle fait
d'un pointeur nul ?

On ne peut pas lancer le jeu après chaque fonction. Il faut un moyen d'exécuter **une** fonction de l'original
et la même fonction en C, dans les mêmes conditions, et de comparer. C'est le **banc différentiel**, la pièce
maîtresse du projet. Ce chapitre décrit ses trois formes, du plus mécanique au plus proche du jeu réel : le banc
sur entrées aléatoires, le rejeu d'instantanés pris en jeu, et la greffe sur un état réel. Il se termine par la
quatrième forme de vérification, la moins attendue : le portage lui-même.

## Le banc aléatoire

![Le banc différentiel.](figures/fig01-banc.svg)
<p class="legende">Figure 3.1 — Le banc différentiel : la même entrée, deux exécutions dans le même processeur
émulé, une comparaison au bit près.</p>

### Deux versions dans un même processeur

L'outil principal s'appelle `tools/difftest2.py`. Il compile tout `src/` **pour PowerPC**, avec clang, en
visant le G4, et lie le résultat à une adresse fixe. Il charge ensuite dans **le même** Unicorn le fragment
d'origine et ce code recompilé. Cet Unicorn n'est pas le standard : c'est celui de rppc, corrigé pour se
comporter comme le 7447A (conversions de réels, registre d'état des flottants, AltiVec). Les deux versions
s'exécutent donc sur le même processeur, à quelques mégaoctets l'une de l'autre.

Pour chaque fonction, le banc **tire des cas** :

- une zone de test de 4 Ko, remplie de valeurs choisies pour être intéressantes : des pointeurs vers la zone
  elle-même, de petits entiers, des réels avec leurs cas limites ;
- les arguments, d'après le nom décoré (un pointeur pointe dans la zone, un réel va dans un registre flottant) ;
- les globales **que la fonction lit**, et seulement celles-là, tirées au hasard elles aussi.

Il exécute l'original, remet tout à zéro (pile, mémoire de test, et tous les registres : l'histoire du banc
montre que des registres « oubliés » fuyaient d'un tirage à l'autre), exécute la version recompilée, et compare
**au bit près** : la zone de test, les globales, `r3` (sur la largeur du type rendu) et `f1`. Par défaut, il répète
jusqu'à obtenir cinquante cas où l'original s'exécute sans faute pendant le travail, deux cents pour la suite
complète.

> **Depuis Vulkan :** c'est l'esprit des tests de conformité d'une API graphique : on ne relit pas le code du
> pilote, on lui donne des entrées et on compare la sortie à celle de la référence, sur tant de cas que la
> probabilité d'un écart caché devient faible. La différence, c'est qu'ici la référence est un binaire de 2004.

### Appeler ce qui n'existe pas encore

Une fonction en appelle d'autres. Si l'une d'elles n'est pas encore réécrite, le banc ne s'arrête pas : tout
appel du code recompilé vers une fonction absente passe par un **raccord** généré, qui traduit la convention
System V en convention CFM (chapitre 2) et appelle l'original. Les deux versions exécutent alors **le même code
appelé**. C'est ce qui a permis d'avancer module par module, dans n'importe quel ordre, en vérifiant chaque pas.

Les appels par pointeur de fonction reçoivent le même traitement. Le C reste du C ordinaire (`p_fn(…)`) ; au
banc seulement, l'appel indirect est redirigé vers une petite routine qui saute directement à une fonction
recompilée, ou recale les arguments pour un vecteur de transition de l'original. Et quand le C prend l'adresse
d'une fonction pour la ranger ou la comparer, le banc lui substitue le vecteur de transition d'origine, pour que
les pointeurs rangés en mémoire soient ceux du jeu.

Les bibliothèques du système (mémoire, chaînes, `rand`, mathématiques) sont servies **à l'identique** aux deux
versions par des gestionnaires écrits en Python, et le banc compare aussi le **journal des appels** : une
fonction qui appelle `sprintf` avec d'autres arguments que l'original échoue, même si son résultat visible est
le même. Une chaîne littérale du C n'est pas à l'adresse de celle du jeu ; elle est comparée par son texte.

### Ce que le banc tolère, et ce qu'il ne sait pas trancher

Quelques écarts sont admis, parce qu'ils ne sont pas portables de toute façon : la charge utile et le signe
d'un NaN quand plusieurs opérandes en sont ; une lecture de la page zéro par l'original seul, quand CodeWarrior
a avancé une lecture avant le test du pointeur ; une boucle sans fin des deux côtés, sur une liste chaînée tirée
au hasard qui se referme.

Un cas où **seul l'original fait une faute** est déclaré indécidable : c'était une entrée invalide pour lui, et
on ne compte que les tirages où il s'exécute proprement. Une faute du seul code recompilé, en revanche, reste un
échec. Et une fonction pour laquelle **aucun** tirage ne passe dans l'original est « non vérifiée » : rien n'a
été comparé, il lui faut un état réaliste. C'est le cas typique d'une fonction qui suit trois pointeurs
successifs dans des structures du moteur : au hasard, on ne tombe jamais sur une chaîne valide.

### Un banc qui doit être rapide

La suite complète rejoue plusieurs milliers de fonctions. Deux idées la rendent supportable. D'abord, un
**cache par empreinte** : une copie d'origine n'est rejouée que si quelque chose a changé dans ce qui la
concerne (l'assembleur normalisé de la fonction recompilée et de tout ce qu'elle appelle, les adresses
utilisées, la signature, le nombre de cas, la version du banc). Ensuite, le **parallélisme** : la compilation se
fait une fois, puis les fonctions sont réparties sur plusieurs processus, les plus longues d'abord. Une mesure
du 8 décembre donne l'ordre de grandeur : sur quatre modules, 385 secondes cumulées sont passées à 94, surtout
parce que les entrées sont prises dans une réserve de mots aléatoires générée une fois, au lieu d'être tirées
une à une en Python.

## Les états réels : capturer pendant une partie

Le banc aléatoire a une faiblesse structurelle, que le projet a mesurée très tôt : **une condition inversée sur
une valeur rare passe le banc**. Si une branche ne se prend que quand un octet vaut 7 ou 8, ou quand une souris
est branchée, quelques centaines de tirages ne la verront jamais. Il faut des entrées que le jeu produit
vraiment.

D'où la capture. Un ajout local à rppc remplace la première instruction de chaque fonction visée par une
**passerelle** native : quand le jeu entre dans la fonction, la passerelle prend un **instantané** (tous les
registres et toutes les pages de mémoire lisibles), puis exécute l'instruction d'origine dans un petit relais et
rend la main. En dehors des appels visés, le jeu ne ralentit pas. Les pages sont rangées par contenu : une page
identique n'est écrite qu'une fois, d'un instantané à l'autre.

`tools/snaptest.py` rejoue ensuite chaque instantané : il recharge la mémoire aux mêmes adresses, page par page
au premier accès (une fonction touche quelques centaines des quelque 73 000 pages), exécute l'original puis le C,
et compare les valeurs finales de toutes les adresses écrites hors de la pile, les appels natifs et les registres
de retour.

Les premières captures, le 4 décembre, ont tout de suite payé : deux vraies erreurs que le banc aléatoire
laissait passer, deux conditions inversées. Les suivantes en ont trouvé d'autres : un matériau dont la couleur
diffuse était écrite dans les mauvais champs, des tests de capacités matérielles inversés, une fin de fonction
prise pour du code mort. Quand un écart restait obscur, une **trace des écritures** (chaque écriture dans une
zone donnée, avec l'adresse de l'instruction et l'appelant, dans les deux exécutions) le tranchait.

### Quand capturer ne rapporte plus

Les captures se jouent à la main, dans le jeu émulé : on arme la capture une fois dans le niveau voulu, on joue,
on recommence. Le projet a écrit un plan de capture méthodique (`docs/plan_capture.md`) : pour chaque fonction
jamais capturée, remonter le graphe des appels jusqu'à un déclencheur (un identifiant de l'IA utilisé par un
niveau, une action de menu, un type d'effet) et en déduire une étape de jeu. Le bilan, honnête, est dans ce même
document : les étapes jouées ont très peu rapporté. Changer de niveau a capturé 2 fonctions sur 36 visées, mourir
sous les coups 0 sur 10. Le lien « supposé » entre une action du joueur et une fonction ne tient pas assez
souvent, parce que l'action ne prend pas la branche qui appelle la fonction. Les captures se sont arrêtées le
9 décembre.

## La greffe : construire l'état qu'on ne sait pas jouer

La dernière forme de banc combine les deux précédentes. `tools/graft.py` appelle **n'importe quelle** fonction,
l'original puis le C, sur la mémoire d'un instantané pris en jeu, même si cette fonction n'était pas en cours
d'appel à ce moment-là. On lui pose les arguments qu'on veut, on peut préparer plusieurs cas, remplacer par des
bouchons les fonctions qui feraient un appel au noyau, et mesurer la **couverture** : la part des instructions de
l'original effectivement exécutées.

Cette mesure de couverture, ajoutée au banc aléatoire aussi, a donné une liste nette : 355 fonctions jamais
capturées et mal couvertes. La vague 10 les a toutes vérifiées par greffe, la plupart à 90–100 % de l'original.
Pour les fonctions que les données du jeu n'utilisent jamais, il a fallu **construire** l'état : des arbres de
l'IA, une caméra en mode tir, des liens entre personnages, des lumières. Cette vague a corrigé douze conditions
inversées que ni le banc aléatoire ni les captures n'avaient vues.

```text
  banc aléatoire        rejeu d'instantanés          greffe sur état réel
  (entrées tirées)      (le jeu a appelé la          (on appelle la fonction
                         fonction, on rejoue)          sur un état pris en jeu)
  rapide, exhaustif     réaliste, mais limité        réaliste ET dirigé :
  sur les cas simples   à ce que le joueur a          arguments posés, couverture
                        fait déclencher               mesurée
```

## Les bugs de l'original

Un banc qui compare au bit près a une conséquence immédiate : **le C doit reproduire les erreurs de
l'original**. Corriger un bug changerait le comportement, et le banc le signalerait comme un écart. Le code de
référence les garde donc, avec un commentaire `sic`, et `docs/bugs_originaux.md` les recense pour qu'un portage
puisse décider en connaissance de cause de les garder ou de les corriger derrière une option.

Le document en compte des dizaines. Quelques exemples donnent le ton :

- une copie mémoire de la caméra qui, pour les derniers octets, avance de **quatre** octets à chaque fois au lieu
  d'un ;
- un masque de couleur du format 16 bits R5G6B5 où le rouge déborde dans le vert ;
- une remise à zéro des tailles de pile d'animation qui n'écrit zéro que dans les tailles **déjà** nulles, et
  n'a donc aucun effet ;
- une table de 32 masques de boutons lue jusqu'à 63 entrées ;
- un décodage de sauvegarde dans un tampon de 1 024 octets jamais agrandi (les sauvegardes du jeu se décodent en
  510 octets : le débordement n'arrive pas en pratique).

Le projet a appris à ne pas classer trop vite. Un audit indépendant de ce document, le 8 décembre, a relu chaque
entrée dans l'assembleur : deux entrées étaient fausses, et une troisième était en réalité une condition
inversée **du C**, prise pour un bug de l'original. Le même malentendu s'est reproduit plus tard pour deux
fonctions de la collision et de l'IA. La leçon est simple : un « bug de l'original » est une affirmation sur
l'assembleur, et elle se vérifie dans l'assembleur, pas dans le C.

## Le portage comme dernier banc

Restait un angle mort. Les bancs comparent ce qu'une fonction écrit en mémoire ; certaines erreurs ne se voient
qu'en jouant. Le cas le plus parlant vient d'Intro_15. Dans le portage natif, après la cinématique d'ouverture, la
caméra restait figée de côté et un triangle noir apparaissait en bas de l'écran. La cause était une condition de
l'IA, « le personnage est-il dans le rayon de ce point de passage ? », qui rendait l'inverse de l'original. Le banc
aléatoire n'atteignait la comparaison qu'une fois sur 4 001 tirages, et le rejeu des instantanés ne compare pas la
pile, où la fonction écrit son résultat. En natif, le personnage qui dirige les caméras entrait dès la quatrième
trame dans une règle dont il ne sortait plus, et imposait sa caméra à chaque trame.

Ce n'est pas un cas isolé. En jouant au portage, on a trouvé près d'une dizaine d'erreurs de décompilation de ce
genre : types de sons 0 et 2 intervertis (la caméra restait figée sur Murfy parce que l'IA attendait la fin d'une
réplique qui ne finissait jamais), écriture de champ réussie prise pour une erreur fatale, test de masque d'un
module d'affichage mal traduit (le reflet de l'eau perdait le décor). Chaque fois, la correction a été vérifiée
**contre l'original** : une greffe sur des instantanés réels où l'ancien C échoue et le nouveau est identique. Le
portage trouve le symptôme ; l'original reste le juge.

## Deux garde-fous pour la suite

Le portage natif (partie IV) a dû modifier `src/` pour le 64 bits : élargir des champs, remplacer des tailles
écrites en dur. Comment savoir qu'une de ces retouches ne change pas le comportement de référence ? Par
**`tools/native/asmdiff.py`** : après chaque passe de portage, on recompile tout `src/` pour PowerPC et on compare
l'assembleur, fonction par fonction, à celui d'avant. Une passe de portage réussie laisse l'assembleur PowerPC
**identique**. Le journal du projet le répète à chaque correction native : « assembleur PowerPC inchangé ».

L'autre garde-fou, `tools/check64.py`, compile `src/` pour x86-64 et ARM64 et dresse la liste des problèmes
64 bits (conversions entre pointeurs et entiers, troncatures) ; il compile aussi pour i386 pour vérifier que
toutes les assertions de disposition tiennent. Un problème nouveau est un échec.

## Où en est-on

À la date de ce brouillon, la suite complète donne **2 929 fonctions d'origine identiques au bit près**, et
3 en échec, toutes expliquées :

- une fonction qui lit de la mémoire non initialisée **dans l'original** (le résultat dépend de ce que le banc
  a tiré) ;
- une fonction dont le registre de retour est laissé indéfini par une racine carrée de la bibliothèque, et
  transmis tel quel par l'appelant ;
- une limite du banc : CodeWarrior passe un vecteur de 16 octets par valeur dans quatre registres, alors que la
  construction clang du banc passe un pointeur vers une copie.

## Ce qu'il faut retenir

- Le banc exécute l'original et le C dans le même processeur émulé, sur les mêmes entrées, et compare au bit près.
- Les fonctions pas encore écrites sont appelées dans l'original, ce qui permet d'avancer dans n'importe quel ordre.
- Les entrées aléatoires laissent passer les conditions inversées sur des valeurs rares ; les instantanés pris en
  jeu, puis la greffe sur état réel, les attrapent.
- Les bugs de l'original sont reproduits et recensés ; un bug se prouve dans l'assembleur.
- Le portage trouve des symptômes que les bancs ne voient pas ; chaque correction se vérifie encore contre
  l'original, et laisse l'assembleur PowerPC des autres fonctions inchangé.

<h1 class="part" id="partie-ii">Partie II — Le moteur</h1>

<a id="4-la-trame-du-moteur"></a>

# 4. La trame du moteur

## Du lancement à la première trame

Sur Mac, ce n'est pas le moteur qui démarre en premier, mais la classe `CMacGame` du portage de Zonic : elle
prépare l'application, lit les réglages, puis appelle `WinMain`, la fonction d'entrée que le moteur attend comme
s'il tournait sous Windows. Le portage natif refait exactement ce chemin : son `main` fait ce que faisait
`CMacGame`, puis appelle le `WinMain` du jeu, réécrit en C à la vague 16.

`WinMain` crée la fenêtre principale, le sémaphore de dessin (qui protège l'affichage contre le fil de
chargement, plus bas), fait les initialisations globales du moteur, crée le périphérique Direct3D, puis entre
dans la **boucle principale**. Celle-ci a une forme simple, en trois temps qui se répètent jusqu'à la fin du
jeu :

```text
tant que la sortie n'est pas demandée et que le jeu n'est pas fini :
    choisir et faire la bonne initialisation          (fn_vChooseTheGoodInit)
    répéter :
        si la sortie est demandée, ou si l'étape est finie : sortir de la boucle
        traiter les messages de la fenêtre
        si le moteur n'est pas en pause : jouer une trame    (fn_vOneTrame)
    faire la désinitialisation correspondante         (fn_vChooseTheGoodDesInit)
```

Le moteur a un **mode**, rangé dans sa grande structure globale `GAM_g_stEngineStructure` : en marche, arrêté,
joueur mort, changement de niveau (le commentaire du code marque cette valeur comme supposée), sortie. Les
scripts de l'IA et le moteur le changent ; la boucle principale réagit à ce mode entre deux trames.

> **Depuis Unity :** la boucle principale correspond à la boucle du lecteur Unity, et une « étape » à un
> chargement de scène suivi des trames de cette scène. La différence est qu'il n'y a pas de cycle de vie par
> objet (`Awake`, `Start`, `Update`) : c'est le moteur qui parcourt lui-même ses objets dans un ordre fixe,
> décrit plus bas.

## Ce que fait une trame

`fn_vOneTrame` est la fonction qu'on appelle soixante fois par seconde dans le meilleur des cas. Elle suit un
ordre immuable.

![Une trame du moteur.](figures/fig02-trame.svg)
<p class="legende">Figure 4.1 — Une trame : à gauche les étapes de fn_vOneTrame, à droite ce que la boucle du
moteur fait pour chaque personnage actif.</p>

1. **La boucle du moteur.** Un pointeur de fonction, qui désigne `fn_vEngine`, fait avancer le monde d'un pas :
   animation, réflexion, mécanique et caméras (détail plus bas).
2. **Les ordres de l'IA traités par lot** (`AI_vBatchProccessOrder` ; le détail de ces ordres n'est pas
   décrit dans les documents du projet).
3. **L'échange des tampons.** Le moteur présente l'image… **de la trame précédente**. L'échange se fait après la
   mise à jour du monde et avant le dessin de la nouvelle image, avec une attente de synchronisation (plus bas).
4. **L'horloge du moteur** est mise à jour : durée de la trame, temps « utile » dont se servira la mécanique.
5. **L'affichage de chaque fenêtre de joueur.** Le moteur sait gérer plusieurs joueurs en écran partagé : il
   dessine chaque fenêtre l'une après l'autre, dans un ordre qui peut être imposé. (L'écran partagé fait partie
   de ce que les captures en jeu n'ont jamais atteint.)
6. **Les objets superposés.** Une fenêtre spéciale, dite « fixe », reçoit ce qui se dessine par-dessus le monde :
   l'interface, les textes.
7. **La lecture des entrées** : clavier, souris, manettes. Elles serviront à la trame suivante.
8. **L'attente** du reste de la durée minimale d'une trame, si une limite est réglée.

Il y a un détail que le portage a dû reproduire : la trame mesure sa propre durée, et si elle est anormalement
longue pendant un changement de niveau, elle le signale à la couche du portage Mac. Le code du jeu porte ainsi,
ici et là, la trace de la plate-forme pour laquelle il a été compilé.

## Pour chaque personnage : animer, réfléchir, bouger

La boucle du moteur (`fn_vEngine`) commence par synchroniser le son (chapitre 10). Si le jeu est en pause, elle
s'arrête là, après avoir replacé la caméra si une cinématique l'impose. Sinon, elle invalide toutes les matrices
globales de la trame précédente, change de personnage principal si on le lui a demandé, met à jour la
**hiérarchie dynamique** (chapitre 7 : l'arbre de tous les objets qui bougent), supprime les objets temporaires
des secteurs devenus inactifs, puis parcourt cette hiérarchie.

Le parcours traite d'abord les **plates-formes**, rangées en tête de la hiérarchie, puis le reste,
récursivement. Pour chaque acteur, il calcule un drapeau « trop loin » par rapport à la cible de la caméra, sa
matrice, puis les **personnages de son secteur**. Pour un personnage, le traitement est toujours le même :

```text
animation      l'image suivante de son état courant (ou rien si l'image est sautée)
réaction :
   réflexion   les réflexes de l'IA ; puis son intelligence si aucun réflexe n'a agi
   mécanique   la fonction de dynamique choisie par la « carte d'identité » mécanique du personnage,
               avec le temps utile de la trame
lumière        mise à jour de sa lumière
secteur        a-t-il changé de secteur ? (une caméra sans collision prend celui du personnage principal)
```

Plusieurs conditions court-circuitent ce schéma, toutes lues dans le code : un personnage gelé ne fait rien, un
personnage marqué « sans réflexion » ne pense pas, la mécanique ne tourne pas pendant une transition ni quand le
menu en jeu est ouvert, un personnage marqué « détruit en fin d'action » disparaît quand son action se termine.

Quand toute la hiérarchie est traitée vient le tour des **caméras** : soit une cinématique impose la sienne,
soit la gestion des caméras calcule la caméra courante (chapitre 7). La boucle finit par faire avancer les
textures animées.

> **Depuis Unity :** l'ordre « animation, puis scripts, puis physique, puis caméra » rappelle l'enchaînement
> `Animator`, `Update`, `FixedUpdate`, `LateUpdate`. Deux différences comptent. Ici, tout se fait **personnage
> par personnage** (l'animation de A, puis la réflexion de A, puis la mécanique de A, avant de passer à B), et la
> mécanique avance d'un pas de la durée réelle de la trame, sans pas fixe.

## L'affichage, sous un sémaphore

L'affichage d'une fenêtre de joueur (`fn_vDisplayAll`) règle le format de l'image (le jeu passe en bandes
noires de cinémascope pendant les cinématiques), prépare les effets, place la caméra, envoie les objets visibles,
puis termine l'écriture. Tout cela se fait **sous le sémaphore de dessin**. Le chapitre 8 décrit ce que
« envoyer les objets » veut dire.

Pendant une pause, le pointeur de la boucle d'affichage est remplacé par une fonction vide : la trame ne dessine
plus rien de neuf et l'image reste à l'écran.

## Le fil de transition : charger en jouant

Pendant certains chargements, le monde ne s'arrête pas : le moteur continue de jouer des trames. Il y parvient
avec un **second fil d'exécution**, le fil de transition. Au repos, ce fil ne fait
presque rien ; il signale que la transition est chargée, et écrit une sauvegarde si on la lui a demandée (c'est
lui qui écrit les fichiers `.sav`). Pendant un chargement, il prend la main :

- il **suspend le fil principal** (sous plusieurs verrous : celui de la transition, celui de la mémoire, celui
  du son) ;
- il impose au personnage principal sa matrice courante, pour qu'il ne tombe pas pendant le chargement ;
- il joue lui-même **une trame du moteur** ;
- il rend la main au fil principal, dort 3 ms, et recommence.

Le sémaphore de dessin sert à ce partage : deux fils peuvent vouloir dessiner, un seul le fait à la fois.

Ce fil a posé un problème au portage. Certaines plates-formes visées ne savent pas suspendre un fil de
l'extérieur. La couche système du portage (chapitre 12) n'offre donc pas cette primitive, et l'émulation de Win32
s'en débrouille au-dessus d'elle.

## La cadence

Combien de trames par seconde ? Deux mécanismes du jeu en décident, et le portage en a ajouté un troisième.

**La limite de la boucle principale.** Un réglage du portage Mac, `FrameRateLimit`, fixe une durée minimale de
trame ; si la trame a été plus rapide, `fn_vOneTrame` dort le reste.

**La synchronisation adaptative.** L'échange des tampons passe par `GLI_DRV_vFlipDeviceWithSyncro`, qui attend
**en tournant à vide** et adapte la cadence : dès qu'une des soixante dernières images a été lente, il se cale sur
la moitié de la fréquence d'affichage, plus 20 %, soit 36 images par seconde sur un écran à 60 Hz. L'émulation de
Direct3D du portage annonce toujours 60 Hz au jeu.

Cette attente active brûlait du processeur pour rien. Le portage ne touche pas au code du jeu : c'est son
`QueryPerformanceCounter`, l'horloge que la boucle relit sans cesse, qui reconnaît une série de lectures
rapprochées et dort un quart de milliseconde avant chacune des suivantes. Le résultat, mesuré dans un niveau de
forêt : la moitié moins de processeur, pour une attente qui dépasse son terme d'au plus 0,3 ms.

**La limite du portage.** Le portage ajoute un réglage `MaxFPS` (60 par défaut), appliqué à la présentation de
chaque image.

> **Depuis OpenGL :** l'attente active autour de l'échange des tampons est l'équivalent maison d'un
> `glFinish` suivi d'une boucle sur une horloge, à une époque où la synchronisation verticale n'était pas fiable
> d'un pilote à l'autre. Le portage garde le comportement, mais rend la boucle paresseuse.

## La grande structure du moteur, et les modules

Presque tout l'état global du moteur passe par une structure unique, `GAM_g_stEngineStructure` : le mode du
moteur, les noms des niveaux, l'horloge, le nombre de joueurs et leurs fenêtres de rendu, la liste des caméras,
les familles d'objets, les langues, l'indicateur de pause. C'est la première chose qu'on apprend à lire quand on
ouvre ce moteur.

Autour d'elle, le code est découpé en une soixantaine de **modules** à préfixe, qui sont autant de dossiers dans
`src/`. Le tableau ci-dessous les range par rôle ; les chapitres suivants les reprennent un à un.

| Rôle | Modules |
|---|---|
| Fondations (le code les rattache à « ACP ») | `Erm` (erreurs), `Mmg` (blocs de mémoire), `HMU` (mémoire par phase de chargement), `TMR` (minuteries), `MTH`, `MAT` (mathématiques, transformations) |
| Chargement et données | `MNC` (zones .lvl/.ptr), `PLD` (niveaux, banques d'animations), `FIL` (fichiers, archives .cnt, images GF), `SAV2`, `SAI` (sauvegardes) |
| Monde et objets | `HIE` (hiérarchie), `GAM` (objets moteur, boucle), `SECT`, `SCT` (secteurs), `MC` (personnages principaux), `PO`, `GEO`, `ISI`, `IPO` (objets physiques, géométrie, éclairage précalculé) |
| Mouvement | `PLA` (animation), `MOR` (morphing), `DNM`, `MEC` (mécanique), `COL`, `CS`, `ZDX`, `INT` (collisions et intersections), `WP` (points de passage, graphes), `LNK` (liens entre personnages) |
| Comportement | `AI` et ses lots (interprète, conditions, fonctions, procédures), `CAM` (caméras), `CINE` (cinématiques) |
| Image | `GLI` (pilote d'affichage), `GLD` (périphériques, fenêtres), `TEX` (textures), `SHW` (ombres), `AGO` (particules, effets 2D), `WAT`, `HEA`, `fx` (eau, chaleur, herbe, feu), `VIG` (vignettes de chargement), `M2D` (menus) |
| Entrées, sons, films, textes | `IPT`, `INO` (entrées), `SND` (interface du son), `VID` (vidéos), `FON`, `TXT`, `TFMT` (polices et textes) |

Les noms des fonctions de l'IA, et de beaucoup de fonctions du moteur appelées par elle, n'ont pas de préfixe :
le code les range dans `src/ai_engine/`, `src/ai_fn1/`, `src/ai_fn2/` et `src/ai_interp/`.

## La mémoire d'une machine de 2003

Les configurations Mac conseillées allaient de 128 à 256 Mo de mémoire centrale, et 16 Mo de mémoire vidéo. Le
moteur ne s'en remet donc pas à `malloc` : il découpe sa mémoire en **blocs** de taille fixe, réservés à
l'avance, un par usage et par phase de chargement (un bloc pour le « binaire » des niveaux, un bloc temporaire
pour le chargement du fichier commun, un autre pour celui du niveau…). Le module `HMU` choisit le bloc courant
selon la phase ; c'est pour cela que le fil de transition, plus haut, sauve et restaure les blocs courants
autour de sa trame. Le portage garde ces blocs **aux tailles de l'original** : ce sont des constantes du jeu, et
y toucher sans mesurer serait risqué.

## Ce qu'il faut retenir

- La boucle principale enchaîne une initialisation, des trames, une désinitialisation, et recommence.
- Une trame : avancer le monde, traiter les ordres de l'IA, présenter l'image précédente, dessiner chaque
  fenêtre, dessiner l'interface, lire les entrées, attendre.
- Chaque personnage est traité d'un bloc : animation, réflexes puis intelligence, mécanique, lumière, secteur.
- Un second fil joue les trames pendant les chargements de transition ; un sémaphore protège le dessin.
- La cadence est fixée par le jeu lui-même (limite et synchronisation adaptative), que le portage reproduit.

<a id="5-les-donnees-et-leur-chargement"></a>

# 5. Les données et leur chargement

## Un niveau est un vidage de mémoire

La plupart des moteurs modernes chargent un niveau en **désérialisant** : ils lisent un fichier, créent des
objets, les relient. Le moteur de Rayman 3 fait presque l'inverse. Un niveau, sur le disque, est une **image de
la mémoire du moteur** telle qu'elle était dans l'outil qui a fabriqué le niveau : les structures du monde, à
leur place, avec leurs pointeurs. Le chargeur lit ce bloc d'un coup, corrige les pointeurs, et le jeu s'en sert
**sur place**.

C'est rapide et simple, à une condition : que la machine qui lit ait la même idée de la taille d'un pointeur,
de l'ordre des octets et de la disposition des structures que celle qui a écrit. C'était vrai pour le PC de
2003. Ce n'est plus vrai pour un Mac de 2026 en 64 bits, et c'est ce qui fait de ce chapitre le plus long chantier
du portage.

> **Depuis Unity :** imaginez qu'au lieu de lire une scène sérialisée, Unity copie en mémoire un instantané
> binaire de tous ses objets C++ et se contente de recoller les adresses. C'est ce que fait ce moteur : le chargement
> lui-même se réduit à une lecture et à une correction d'adresses.

## Les zones : fixe, niveau, transition

Les données se répartissent en **zones**, chacune faite de deux fichiers :

- le **fixe** (`fix.lvl`, `fix.ptr`) : tout ce qui sert dans tous les niveaux. Rayman lui-même, ses
  comportements, la caméra, les menus, les polices, les entrées. Il est chargé une fois ;
- un **niveau** (`<niveau>.lvl`, `.ptr`) : le décor, les personnages, les scripts propres au niveau ;
- une **zone de transition** (`transit.lvl`, `.ptr`) : ce qui passe d'un niveau au suivant.

Dans les fichiers `.ptr`, les zones sont numérotées : 0 pour le fixe, 1 pour le niveau, 2 et 3 pour la
transition.

### Le .lvl et le .ptr

Le `.lvl` commence par le nombre de pointeurs « externes » (ceux qui désignent une autre zone), puis vient la
zone elle-même, lue d'un bloc. Le `.ptr` dit **où sont les pointeurs** : un nombre N, puis N entrées de 8 octets
(la zone visée, et le décalage du mot à corriger dans la zone chargée), puis des entrées de 16 octets pour les
pointeurs externes. Corriger un pointeur, c'est lui ajouter l'adresse de début de la zone qu'il vise : c'est un
**relogement**, comme celui d'un éditeur de liens.

```text
  fix.lvl  (vidage de la mémoire)            fix.ptr  (où sont les pointeurs)
  +----------------------------------+        N
  | ... 0x00001A40 ...  0x0003F210 ..|        (zone 0, décalage 0x0124)
  +----------------------------------+        (zone 1, décalage 0x0130)
        ^ décalage 0x0124                     ...
        valeur lue : 0x00001A40 = un décalage dans la zone 0
        valeur corrigée : début de la zone 0 + 0x00001A40
```

Le chargeur de l'original (`MNC_fn_pcLoadAreaWithAllocator`) ne fait que cela. Il ne retourne aucun octet,
même sur Mac : les données Mac ont été écrites directement en gros-boutiste.

### Le répertoire lu au curseur

Une fois la zone relogée, il faut savoir où sont les choses. Les fonctions `PLD_fn_vLoadFix` et
`PLD_fn_vLoadLevel` lisent un petit **répertoire** au début de la zone, avec un curseur qui avance mot par mot :
un pointeur vers la liste des textures, un autre vers les familles d'objets, une table de tailles, l'en-tête du
niveau, un chemin de vignette… Ce répertoire est minuscule : un peu plus de 20 Ko pour le fixe (0,5 % de la
zone), moins de 10 Ko pour un niveau. Une poignée de structures sont **recopiées** de la zone vers des globales
(les entrées du joueur, les polices, les tables de nombres aléatoires, la liste des vidéos…), moins de 25 Ko par
zone en tout. **Tout le reste est utilisé en place** : 99,5 % du fixe, 99,9 % d'un niveau.

Le projet l'a vérifié de la manière la plus directe : il a relogé un `.lvl` comme le jeu, puis comparé le résultat
à la mémoire d'un instantané pris dans le jeu au même endroit. Les deux sont **identiques**, à l'exception des
mots que le jeu a écrits ensuite (0,3 à 0,6 % de la zone, surtout des liens de la hiérarchie). Les zones sont
littéralement l'état vivant du jeu.

### Ce qu'il y a dedans

Mesurées sans types, les zones ont une silhouette très particulière :

- les pointeurs n'occupent que 2 % des octets environ ;
- **84 à 88 % des octets** sont en longues plages sans aucun pointeur : sommets, index, normales, coordonnées de
  texture, clés d'animation, arbres de collision. C'est le « vrac » ;
- la partie dense en structures fait 12 à 16 % des octets, soit un demi-mégaoctet à un mégaoctet par zone.

Cette silhouette va décider de la stratégie du portage.

## L'ordre des octets, les deux versions

### Détecter

Les données Mac sont gros-boutistes, les données PC petit-boutistes. La détection est triviale et vérifiée sur
les 476 fichiers `.lvl` et `.ptr` des deux versions : on prend le premier mot non nul parmi les deux premiers du
fichier ; il est petit dans un seul des deux ordres, et c'est celui du fichier. Une signature fixe dans l'en-tête
des niveaux sert de contrôle supplémentaire.

### Retourner, mais pas à l'aveugle

On pourrait croire qu'il suffit de retourner chaque mot de 32 bits. C'est faux : environ **30 % des mots** ne sont
pas des mots de 32 bits. Ce sont des index sur 16 bits, des couleurs en octets, des chaînes. Retourner une liste
d'index 16 bits comme une liste de mots de 32 bits échange les index deux par deux. La conversion doit être
**guidée par les types**, ce que faisait déjà `CByteSwap::ApplyTemplate` pour les données petit-boutistes du Mac.

Le Mac lui-même ne retourne que les formats restés petit-boutistes sur les deux plates-formes : les archives
`.cnt`, les images GF, les banques de sons et les sauvegardes.

### Ce qui diffère vraiment entre Mac et PC

`docs/donnees_jeu.md` a établi qu'une seule différence de **disposition** sépare les niveaux Mac et PC : le chemin
de la vignette de chargement, dans l'en-tête de chaque niveau, fait 1 024 octets sur Mac et 260 sur PC. La table
des tailles de types compilée dans l'exécutable (`PLD_g_stBinaryInfo`) est la même dans les deux exécutables, et
des milliers de structures se suivent ensuite sans décalage. Tout le reste est du **contenu** refabriqué pour le
Mac : menus en plus haute résolution, géométries refaites, textures découpées autrement (deux archives sur Mac,
une par CD sur PC), réels qui diffèrent au dernier chiffre. Une conséquence pratique : on ne mélange jamais le fixe
d'une version avec les niveaux de l'autre.

Les données ont aussi leurs défauts. Chaque niveau Mac contient une somme de contrôle censée être celle du fixe :
elle ne l'est jamais, parce que les niveaux refaits pour le Mac n'ont pas été remis à jour. Le jeu affiche un
message et continue. Dans les données PC d'un niveau de la tour, une liste d'arêtes de collision est trop courte
et le jeu PC lit des réels comme des index ; les données Mac, refaites, sont correctes. Un chargeur natif des
données PC doit borner ces index.

### Les autres ressources

| Ressource | Mac et PC | Pour un lecteur portable |
|---|---|---|
| Archives `.cnt` | même format, petit-boutiste sur les deux | un seul lecteur |
| Textures | deux archives sur Mac ; une par CD sur PC, avec des doublons | ouvrir les deux et fusionner, noms sans casse |
| Images GF | même format | un seul décodeur |
| Sons | identiques octet pour octet | lire tel quel (chapitre 10) |
| Vidéos | QuickTime et MPEG-4 sur Mac, Bink sur PC | une couche vidéo (chapitre 11) |
| Textes | Windows-1252 dans le fixe, sur les deux | aucune conversion |

Les noms de fichiers diffèrent par la casse d'une version à l'autre : le portage ouvre tout sans tenir compte de
la casse.

## Le problème du 64 bits

Sur une machine 64 bits, un pointeur fait 8 octets. Toute structure qui contient un pointeur change donc de
taille et de disposition : ses champs ne sont plus aux décalages écrits dans le fichier. Le vidage de mémoire
32 bits n'est plus une image valide de la mémoire native. Le projet a écarté d'emblée l'idée de garder le
programme sous 4 Go pour faire tenir les pointeurs sur 32 bits ; la décision, écrite dans `docs/donnees_jeu.md`,
est de **traduire une fois, au chargement**, de la disposition du fichier vers la disposition native, en
retournant les octets dans la même passe.

L'étude du 9 décembre (`docs/portage_natif.md`) a pesé trois stratégies :

| | (a) Tout traduire | (b) Hybride | (c) Poignées de 32 bits |
|---|---|---|---|
| Principe | copie native de chaque instance, vrac compris | vrac laissé dans le tampon, structures à pointeurs recopiées en disposition native | zones dans une arène de moins de 4 Go, pointeurs remplacés par des décalages |
| Code du jeu | inchangé | inchangé | des milliers d'accès à revoir |
| Mémoire | zone copiée en entier | 12 à 16 % de plus | inchangée |
| Risque | vrac mal borné | pointeur oublié, mais détecté | énorme différence dans `src/` |

La recommandation est (b), et c'est ce qui a été construit.

![Deux façons de charger une zone.](figures/fig03-chargement.svg)
<p class="legende">Figure 5.1 — En haut, le chargement de l'original ; en bas, le chargeur natif hybride.</p>

## Le .ptr, oracle de complétude

Pour recopier une structure en disposition native, il faut connaître son type. Pour connaître son type, il faut
suivre les pointeurs depuis les racines (le répertoire lu au curseur), en sachant à chaque pas quel type désigne
chaque champ. C'est un **parcours typé** du graphe de la zone.

La difficulté est d'être complet. Et c'est là que le `.ptr` devient précieux : il liste **chaque** mot relogé de
la zone. Un parcours correct doit donc vérifier deux propriétés, sans exception :

- chaque mot du `.ptr` tombe dans un **champ pointeur** d'une instance typée ;
- chaque champ pointeur d'une instance typée vaut zéro, ou un mot du `.ptr`.

Une seule exception est connue : la valeur `0xcdcdcdcd`, de la mémoire non initialisée
vidée telle quelle, à traduire par un pointeur nul. Avec ce contrôle de forme, **aucun oubli ne passe inaperçu** :
une instance qui ne le respecte pas est rejetée, et un pointeur non réclamé reste compté.

> **Depuis Vulkan :** c'est le principe d'un validateur : un invariant simple, vérifiable mécaniquement, qui
> signale toute faute sans qu'on ait à deviner où elle est. Ici, l'invariant est fourni gratuitement par un
> fichier que les auteurs du jeu avaient écrit pour une tout autre raison.

### Ce qui bloquait

Le premier essai, avec les seules dispositions des en-têtes de `src/`, n'atteignait que 10 à 18 % des pointeurs.
Les obstacles, par ordre d'effet :

- les **poignées `void *`** : près de 400 des 1 338 champs pointeurs des en-têtes n'avaient pas de type ; le vrai
  type figurait en commentaire ou dans un transtypage. Vingt-cinq annotations faisaient déjà passer un niveau de
  16 à 45 % ;
- les **champs polymorphes**, qui demandent un discriminant : l'objet lié à un super-objet selon son type, les
  éléments géométriques selon leur type, les nœuds de l'IA selon leur type, les volumes englobants (sphère ou
  boîte) ;
- les **longueurs des tableaux**, absentes des types C. Les deviner par le nom est dangereux : une erreur de compte
  et une mauvaise annotation ont produit un jour 665 000 instances fausses, que le contrôle de forme a aussitôt
  signalées ;
- les **en-têtes partiels**, avec des champs inconnus qui portaient en fait des pointeurs.

### Le schéma, en trois vagues

Le schéma de types vit dans `tools/loader/schema/`, en Python. Chaque annotation y cite la fonction du jeu qui lit
le champ. `tools/loader/walk.py` l'applique à une zone et mesure ce qu'il atteint.

- **Vague 17** : le fixe passe à 100 % de ses 18 563 pointeurs ; les niveaux à 99,9 %.
- **Vague 18** : 123 zones (fixe, 61 niveaux, leurs transitions), 99,996 % des 1,8 million de pointeurs relogés,
  aucune instance rejetée. Un **traducteur de référence**, `tools/loader/translate.py`, produit l'image native et se
  vérifie lui-même : retraduite vers 32 bits gros-boutiste, elle redonne la zone d'origine.
- **Vague 19** : les données PC sont lues par le même schéma (une seule différence, le chemin de 1 024 ou
  260 octets), et le chargeur passe en C.

Le travail a aussi corrigé `src/` sans changer son assembleur PowerPC : des champs inconnus nommés, une structure
d'entrées du joueur plus longue que son en-tête (le fixe en recopiait 6 876 octets dans une globale qui n'en
faisait que 5 848, un débordement qui ne se voyait qu'en natif), des tampons de variables de l'IA réagencés.

## Le chargeur C

Le chargeur natif (`port/loader/`) n'utilise que la bibliothèque C standard. Il est **généré** en grande partie :
`tools/loader/gen_loader.py` compile le schéma et les deux dispositions (celle du fichier, et la native pour ARM64
ou x86-64) en tables de types et de champs, plus une vingtaine de règles écrites à la main pour les annotations qui
demandent un calcul (`r3_loader_rules.c`). Si une règle Python change, la génération s'arrête et nomme la règle C
à relire.

Son fonctionnement suit la stratégie (b) :

1. le **tampon** de la zone garde le décalage de chaque octet ; ses scalaires sont retournés selon leur type si
   l'ordre des octets du fichier n'est pas celui de l'hôte ;
2. chaque instance dont la disposition native diffère (toute structure qui porte un pointeur) est **recopiée**
   champ par champ dans une arène, et ses octets dans le tampon sont mis à zéro ;
3. une **table** « décalage du fichier → adresse native » recible tous les pointeurs relogés, y compris ceux qui
   visent l'intérieur d'une structure.

Il se vérifie à trois niveaux : son image est comparée **octet pour octet** à celle du traducteur Python sur les
62 zones Mac et les 62 zones PC (sous AddressSanitizer et UBSan) ; le traducteur Python a lui-même été comparé aux
instantanés de rppc ; et le jeu natif tourne dessus. Il charge le fixe en une cinquantaine de millisecondes, le
plus gros niveau, transition comprise, en moins de cent.

### Brancher le chargeur dans le jeu

À la vague 20, le chargeur a été branché dans le jeu natif, sous `R3_NATIVE`, sans changer l'assembleur PowerPC :
les lecteurs au curseur gardent un curseur qui est un décalage du fichier, mais lisent un pointeur par la table ;
les structures recopiées vers des globales le sont à leur taille native ; le chemin d'en-tête fait 1 024 ou 260
octets selon la version.

Restaient les retouches que le jeu fait **sur place** après le chargement, et qu'il faut refaire sur les
structures natives :

- les **événements sonores** : certains champs contiennent, dans le fichier, un identifiant de 32 bits que le jeu
  remplace sur place par l'adresse de l'événement, d'après des tables de décalages absentes du `.ptr`. En 64 bits,
  l'adresse ne tient plus dans le champ : il a fallu élargir ces champs (une union identifiant / adresse) et traduire
  les tables ;
- les **pointeurs externes** du niveau, écrits dans la transition et dans le fixe, et restaurés au déchargement ;
- les **variables de conception** de l'IA (chapitre 6), dont les décalages, lus dans le fichier, supposaient des
  pointeurs de 4 octets : leurs tampons sont réagencés variable par variable.

### Ce que le jeu a révélé

Le contrôle de forme garantit que chaque pointeur est trouvé. Il ne garantit pas que chaque octet du **vrac** soit
retourné selon le bon type. Plusieurs défauts ne sont apparus qu'en jouant, et tous ont la même allure :

- deux tableaux de l'arbre de collision (un tableau de 16 bits, une liste d'index compactés sur un ou deux octets)
  n'avaient pas de longueur dans le schéma ; leurs octets étaient retournés par mots de 4 sur les données Mac.
  Effet : une lecture et une écriture hors d'un tableau dans la collision de la caméra, et un plantage quelques
  secondes après l'écran titre ;
- les tableaux de vecteurs des variables de l'IA étaient rangés un réel par mot de 8 octets, alors que le jeu lit
  trois réels contigus. Effet : chaque vecteur était lu (X, 0, Y), et des lums jaunes flottaient dans le ciel
  d'Intro_15.

Chaque fois, la correction est allée à la fois dans le schéma Python, dans le traducteur de référence et dans le
chargeur C, et la comparaison octet par octet a été refaite.

## Les sauvegardes : un autre format

Les sauvegardes (`.sav`) ne sont pas des vidages de mémoire. `docs/format_sauvegarde.md` décrit deux couches :

- une couche de **chiffrement et de compression** : une clé tirée au hasard à chaque écriture, tournée de quelques
  bits avant chaque octet et combinée par ou exclusif ; puis des paquets qui alternent des plages d'octets nuls et
  des plages d'octets écrits à l'envers. Avec la même clé, le même contenu redonne exactement le même fichier ;
- un **contenu** : un en-tête de 232 octets (nom du niveau de reprise, scores, environnement atteint), les options
  du jeu, puis une liste de champs déclarés.

Le portage Mac garde le format du PC, en petit-boutiste, à deux exceptions près (les vecteurs et les noms très
courts) qui n'affectent pas les sauvegardes réelles : elles ont les mêmes octets sur Mac et sur PC.
`tools/savetool.py` les lit, les réécrit à l'octet près, et a permis un essai parlant : une sauvegarde modifiée
pour reprendre au quatrième monde, que le jeu d'origine a listée, chargée, et lancée dans le bon niveau. Les bits
qui décrivent les pouvoirs et les événements déjà vus restent à identifier.

## Ce qu'il faut retenir

- Un niveau est un vidage de la mémoire du moteur ; le chargeur reloge les pointeurs et le jeu s'en sert en place.
- Les données Mac sont gros-boutistes, les PC petit-boutistes ; une seule différence de disposition les sépare.
- En 64 bits, toute structure à pointeurs change de forme : le portage traduit au chargement, structures recopiées
  et vrac laissé en place.
- Le `.ptr` liste chaque pointeur : il rend le typage vérifiable, et donc complet.
- Le vrac n'a pas d'oracle aussi fort ; ses erreurs de type se sont vues en jouant.

<a id="6-l-ia-et-son-interprete"></a>

# 6. L'IA et son interprète

## Les scripts sont des données

Dans Rayman 3, presque tout ce qui « décide » est écrit dans un langage de script, pas en C : le comportement
de Rayman (sauter, s'accrocher à un rebord, planer), celui de Murfy pendant le tutoriel, les ennemis, les
mécanismes du décor, et même le personnage invisible qui dirige les caméras et les cinématiques d'un niveau. Ces
scripts ont été compilés par les outils d'Ubisoft en **arbres**, rangés dans les zones de données (chapitre 5), et
le moteur contient un petit **interprète** qui les évalue à chaque trame.

Le code C du moteur, de son côté, fournit des centaines de briques que les scripts appellent : des conditions
(« un son de voix joue-t-il ? »), des fonctions qui rendent une valeur (« le personnage le plus proche »), des
procédures qui agissent (« jouer cette animation »), des accès aux champs du moteur (position, vitesse). C'est
pour cela que la décompilation de l'IA a représenté une si grande part du travail : les fonctions sans préfixe
de module, pour la plupart des briques de l'IA, se comptaient par milliers au début du projet.

> **Depuis Unity :** pensez à des scripts C# compilés non pas en code machine, mais en un arbre de syntaxe
> rangé à plat dans un fichier de données ; et à un `MonoBehaviour` unique, écrit en C, qui parcourt cet arbre à
> chaque `Update` en appelant des méthodes natives par leur numéro.

## Un arbre de nœuds de 8 octets

Un arbre est une suite de **nœuds de 8 octets**, rangés en ordre préfixe (un nœud, puis ses arguments, puis la
suite) :

```text
 +----------------------------+------------------+---------+--------+
 | paramètre (32 bits)        | nœuds à sauter   | profon- | type   |
 | identifiant, constante     | (calculé au      | deur    |        |
 | ou référence               |  premier saut)   |         |        |
 +----------------------------+------------------+---------+--------+
   octets 0-3                   octets 4-5         6         7
```

Le **type** du nœud (son dernier octet) choisit, dans une table de 42 fonctions d'évaluation, ce qu'il faut en
faire : mot-clé (si, sinon, et, ou…), condition, opérateur, fonction, procédure, méta-action, champ du moteur,
référence à une variable, constante, fin d'arbre, appel de sous-programme. Les conditions, fonctions et procédures
sont elles-mêmes rangées dans des tables **par identifiant** : le paramètre du nœud dit laquelle appeler. Toutes
ces tables contiennent des pointeurs de fonctions, et chaque appel de l'interprète est un appel indirect.

La **profondeur** fait office de parenthèses. Les arguments d'un nœud sont les nœuds qui le suivent avec une
profondeur supérieure d'un cran ; l'argument se termine au premier nœud qui n'est pas plus profond. Sauter un
argument (par exemple la branche « sinon » d'un test) demande donc de parcourir les nœuds jusqu'à retrouver la
bonne profondeur. L'interprète fait ce parcours une fois, puis **mémorise** le nombre de nœuds à sauter dans le
nœud lui-même (les octets 4 et 5, à zéro tant que ce n'est pas calculé). Les arbres, dans la mémoire, se
modifient donc un peu en cours de partie.

Une évaluation rend une valeur typée (`tdstGetSetParam`) : un entier, un réel, un vecteur, une référence à un
personnage, à un super-objet, à une action… Une fonction ou une procédure reçoit le nœud qui suit le sien, et lit
ses arguments en les évaluant à leur tour.

## Modèles, esprits, comportements

Autour des arbres, le moteur organise l'IA en couches :

| Objet | Rôle |
|---|---|
| **Modèle d'IA** | partagé par tous les personnages d'un même type : deux scripts (intelligence et réflexes), la description de ses variables, ses macros |
| **Script** | une liste de **comportements**, et le comportement de départ |
| **Comportement** | une liste de **règles** (des arbres), et un **emploi du temps** (un arbre de plus) |
| **Esprit** | propre à chaque personnage : son modèle, son intelligence et ses réflexes en cours, la mémoire de ses variables |
| **Table d'actions** | les actions lancées par les règles et encore en cours, avec leurs paramètres |
| **Macro** | un sous-programme, appelé depuis une règle |

À chaque trame, le traitement d'un personnage (chapitre 4) passe par sa **réflexion** : un compteur décide si le
cerveau doit calculer cette trame ; si oui, les **réflexes** sont évalués d'abord, et l'**intelligence** seulement
si aucun réflexe n'a agi. Évaluer l'intelligence, c'est évaluer les règles du comportement courant, l'une après
l'autre, jusqu'à une fin : fin de l'arbre, arrêt, changement de comportement, fin d'action. Une règle peut changer
de comportement (« passer en mode accroché »), lancer une action qui durera plusieurs trames, appeler une macro.

Les noms de ces objets disent beaucoup. Dans les traces du portage, on voit Rayman passer de `YAM_C_Init` à
`YAM_C_Attente`, la caméra passer de `CHR_Mario` à `ODA_Mario`, Murfy exécuter `NIN_C_Murfy_MoveInFrontOfRay`.
Ces noms ne viennent pas de la version Mac, qui ne les a pas : ils viennent de la version HD de 2012, dont les
niveaux gardent des tampons de noms de mise au point. Le projet a établi la correspondance instance par instance
entre les niveaux HD et les niveaux Mac (`docs/format_dbg_hd.md`), et peut ainsi nommer en clair les modèles, les
comportements, les familles, les états, les animations, les secteurs et les cinématiques. Les variables, les
macros et les points de passage restent sans nom.

## Les variables de conception

Les scripts ont des variables, que le code appelle **variables de conception** (« dsgvar », pour *designer
variables*). Chaque modèle déclare les siennes : un type et un décalage dans un tampon. Chaque personnage a trois
tampons : les valeurs par défaut du modèle, ses valeurs initiales, ses valeurs courantes. Il y a des entiers, des
réels, des vecteurs, des références à des personnages, des listes, et des tableaux.

Ces variables sont le lieu où les scripts communiquent. Un exemple vu dans Intro_15 : le personnage qui dirige
les caméras (`ODA_Director`) tient un **compteur** dans sa variable 190. Chaque lanceur de cinématique y ajoute 1
au départ et retire 1 à la fin ; l'aide de Murfy et d'autres font de même. Tant que le compteur n'est pas nul, une
macro du directeur affiche les bandes noires du cinémascope et cache le compteur de score ; quand il revient à
zéro, elle les retire. Les bandes noires d'une cinématique ne sont donc pas un réglage de la cinématique : c'est
une variable partagée, tenue par des scripts différents.

## Les champs du moteur, les erreurs

Les scripts lisent et écrivent aussi des **champs** du moteur : la position d'un personnage, sa vitesse, son
orientation, la date et l'heure du système… Une table de vingt couples (lecture, écriture) les sert. L'opérateur
d'affectation des scripts écrit un champ et vérifie que l'écriture a réussi ; un champ en lecture seule déclenche
l'**erreur 34** du gestionnaire d'erreurs (`Erm`), et pour une erreur de ce rang, le moteur appelle une fonction de
sortie qui **ferme le jeu**.

C'est exactement là qu'une condition inversée du C a fait le plus de bruit. Dans le portage, le jeu se fermait
proprement, sans message, à la première fois où Rayman s'accrochait à un rebord. La règle « accroche au bord » de
Rayman est la première, dans le fixe, à écrire un champ (le vecteur de la manette) ; le C prenait toute écriture
**réussie** pour une erreur. La correction a été vérifiée par greffe sur un instantané réel, avec des nœuds
construits pour les deux cas.

## Ce que l'IA a appris au projet

### Une fonction, des dizaines d'identifiants

Une même fonction C sert souvent des dizaines d'identifiants de l'IA : une procédure « multijoueur » répond aux
identifiants 680 à 692, une fonction de graphe aux identifiants 173 à 180. Capturer la fonction une fois ne dit
donc rien des autres cas. Le projet a ajouté à rppc une capture **par identifiant** : la fonction est prise une
fois pour chaque nouveau type et paramètre du nœud qui la précède. `tools/ai_usage.py` liste, niveau par niveau,
les identifiants que les arbres utilisent vraiment, ce qui a aussi permis de savoir lesquels ne sont **jamais**
utilisés par les données (70 fonctions entières tombent dans ce cas, et ne se vérifient qu'au banc).

### Une fonction absente se voit

Le portage natif a d'abord tourné avec des briques manquantes : l'interprète sautait alors leurs arguments sans
rien ranger. L'effet est parfois subtil. Pendant le tutoriel d'Intro_15, Murfy **tremblait** devant Rayman. Son
comportement compare deux directions et retourne l'une d'elles si l'angle dépasse 90 degrés, avant de se placer.
Les fonctions qui calculent cet angle (les identifiants 268 à 270) n'étaient pas écrites : sans résultat, le sens
changeait d'une image à l'autre, sur un cycle de quatre images. Une fois ces fonctions écrites et vérifiées (au
banc, puis par greffe sur un instantané d'Intro_15), Murfy se tient immobile, à la position et au cap de
l'original.

Autre exemple : sur l'écran titre, les « cagoulards » (les ennemis du jeu) ne tiraient jamais. La condition « un
événement utilisateur de l'animation est-il posé ? » range son résultat dans une variable ; l'original ne rend faux
que si ce rangement échoue, le C rendait faux quand il réussissait. Cette condition sert dans la plupart des niveaux ; la corriger a
fait revenir d'autres effets liés aux animations.

### Les pointeurs cachés dans des entiers

L'IA est la partie du code la plus touchée par le passage au 64 bits, parce qu'elle range des pointeurs dans des
entiers de 32 bits :

- le paramètre d'un nœud est tantôt un identifiant, tantôt une référence (une macro, un vecteur constant, un
  personnage) : en natif, c'est une union, et le chargeur traduit les références (chapitre 5) ;
- la valeur rendue par une évaluation porte aussi des références ; quand une fonction ne trouvait aucun
  personnage, elle écrivait un « nul » sur **4 octets**, et le pointeur de 8 octets gardait la moitié haute d'une
  valeur précédente. Effet : un plantage à la nouvelle partie, juste après la saisie du nom. Une macro
  (`AI_M_vSetNullRefParam`) écrit maintenant un vrai pointeur nul en natif, et le même code en 32 bits, à dix-huit
  endroits ;
- les tampons des variables comptaient 4 octets par pointeur ; ils sont réagencés au chargement ;
- une référence d'événement sonore passait par un entier de 32 bits avant d'être déréférencée par la condition
  « ce son joue-t-il ? ».

Aucune de ces corrections ne change l'assembleur PowerPC : en 32 bits, l'union, la macro et le type élargi
reviennent exactement au code d'origine (chapitre 3).

### Les cases vides

En natif, les tables de l'IA sont des globales générées, et 149 de leurs pointeurs restent nuls, faute de C
correspondant. `docs/portage_natif.md` les a tous examinés : ce sont des fonctions vides dans l'original, des
fonctions qu'aucun niveau n'utilise (courbes de Bézier, région de la Xbox…), un champ jamais appelé, ou la fin
d'une table déclarée trop grande, qui recouvre en réalité d'autres tables. Aucun n'a d'effet. Le portage les
signale une fois s'ils sont appelés.

## Ce qu'il faut retenir

- Les comportements sont des arbres de nœuds de 8 octets, en ordre préfixe, la profondeur tenant lieu de
  parenthèses.
- Le type d'un nœud choisit sa fonction d'évaluation ; son paramètre choisit la brique C par identifiant.
- Un personnage a des réflexes et une intelligence, faits de comportements, de règles et d'actions ; ses
  variables de conception servent aussi à communiquer entre scripts.
- Une brique fausse ou absente se voit en jeu, parfois de loin ; la correction se prouve contre l'original.
- L'IA range des pointeurs dans des entiers : c'est le cœur du travail 64 bits.

<a id="7-le-monde-les-personnages-la-camera"></a>

# 7. Le monde, les personnages, la caméra

## Tout est un super-objet

Le monde de Rayman 3 est un **arbre**. Chaque nœud est un *super-objet* (`HIE_tdstSuperObject`), et un
super-objet ne fait presque rien par lui-même : il porte un **type** et un pointeur vers **l'objet lié** (un
personnage, un secteur, un objet géométrique…), il a un père, des frères et une liste de fils, une **matrice
locale** et une **matrice globale**, des volumes englobants (un pour l'affichage, un pour la collision), un masque
de modes de dessin et des drapeaux.

> **Depuis Unity :** un super-objet est très proche d'un `GameObject` avec son `Transform` : une position dans
> une hiérarchie, une matrice locale et une matrice monde, et un composant principal. La différence est qu'il n'a
> qu'un « composant » (l'objet lié, désigné par son type), et que ce composant, quand c'est un personnage, porte
> lui-même une douzaine de blocs.

Deux sous-arbres comptent plus que les autres. Le **monde dynamique** regroupe tout ce qui bouge : les
plates-formes en tête, puis les acteurs, dont les personnages et la caméra. Les **secteurs** découpent l'espace
statique du niveau. Le chapitre 4 a montré comment la trame parcourt le monde dynamique : les plates-formes
d'abord, puis le reste, en empilant les matrices le long de l'arbre.

## Les secteurs

Un niveau est découpé en **secteurs**. Chaque secteur sait quels personnages s'y trouvent, quelles lumières
statiques l'éclairent, quels secteurs voisins sont visibles depuis lui (ses « voisins graphiques »), avec quels
secteurs il est en interaction d'activité ou de son, à quelle distance s'arrête la vue (son plan lointain) et quel
type de caméra il préfère. Un secteur a aussi une **activité** : les personnages des secteurs inactifs ne sont pas
traités, et les objets temporaires qui s'y trouvent sont supprimés.

À chaque trame, chaque personnage teste s'il a changé de secteur. Quand le personnage principal change de
secteur, le moteur réinitialise les secteurs qui ne sont pas dans la liste d'activité du nouveau. L'affichage, de
son côté, part du secteur de la caméra et envoie ses voisins graphiques.

Ce découpage explique deux défauts du portage natif, tous deux venus de la même cause : une **vue partielle**
du secteur. Le code d'origine accédait souvent au secteur par des structures maison qui ne décrivaient que les
champs utiles, le reste étant rempli d'octets « inconnus ». En 32 bits, ces vues tombaient juste. En 64 bits, les
pointeurs du secteur grandissent, et une vue qui saute des octets inconnus lit au mauvais endroit :

- le **plan lointain** d'un secteur était lu dans la moitié basse d'un pointeur, ce qui donnait une distance
  d'environ −0,03 au lieu de 0 (« pas de limite »). Les secteurs voisins et leurs personnages, éliminés par le test
  de visibilité, n'apparaissaient qu'au dernier moment ;
- le **nombre de voisins graphiques** était lu dans la liste des lumières statiques : zéro voisin. Or Murfy, quand
  il vole, attrape les lums (les objets que le joueur ramasse) en cherchant « le personnage le plus proche »
  dans son secteur **et ses voisins**. Ne regardant plus que son propre secteur, il manquait la plupart des lums
  rangés dans un secteur voisin.

Dans les deux cas, la correction a remplacé la vue partielle par la vraie structure, avec une assertion statique,
sans changer l'assembleur PowerPC. Le projet en a tiré une règle : une seule définition par structure, et des vues
partielles remplacées une à une par des champs typés.

## Les personnages : un objet moteur et ses blocs

Un personnage est un **objet moteur** (`tdstEngineObject`), découpé en blocs que chaque module lit à sa façon :

| Bloc | Contenu |
|---|---|
| jeu standard | famille, modèle, identité, bits de personnalisation et drapeaux (gelé, sans mécanique, détruit en fin d'action…) |
| données 3D | état courant, famille, tables d'objets, canaux, animations |
| dynamique | la mécanique : vitesses, forces, carte d'identité mécanique, compte rendu de collision |
| cerveau | l'esprit de l'IA (chapitre 6) |
| informations de caméra | paramètres et données de travail, pour un personnage qui est une caméra |
| ensemble de collision | les zones de détection et leurs listes d'activation |
| chemin, lumière, son, micro, secteur | les points de passage suivis, la lumière portée, les sons attachés, l'auditeur, le secteur courant |

### Familles, états, animations

Les personnages d'une même **famille** partagent leurs **états**. Un état désigne une **animation**, et des
transitions vers d'autres états. Une animation agit sur des **canaux** (à peu près les os d'un squelette), et à
chaque image, une **table d'objets** dit quel objet géométrique afficher sur chaque canal. Le module `PLA` lit
l'animation, interpole entre les clés, gère les animations secondaires ; `MOR` fait le morphing d'un objet vers
un autre. Les animations peuvent porter des **événements** : un son à jouer, un « événement utilisateur » que l'IA
lit (c'est ainsi que les cagoulards savent quand tirer), un repère de cinématique.

### Les objets « always »

Certains objets n'existent pas au chargement : un projectile, les poings que lance Rayman. Le moteur les crée en
cours de jeu à partir d'un modèle, dans une réserve d'objets dits « always ». À la création, il recopie des blocs
du modèle. C'est là qu'une copie de 68 octets, écrite en dur, s'est révélée fausse en natif : elle s'arrêtait au
milieu des pointeurs de l'ensemble de collision. Le premier poing lancé après le chargement touchait le décor, les
suivants le traversaient, jusqu'à 18 mètres au-delà des vitraux de la tour d'Intro_17. La copie utilise maintenant
la vraie taille de la structure, et trois autres copies du même genre ont été corrigées dans la foulée.

## La mécanique

La **mécanique** d'un personnage est choisie par sa **carte d'identité** mécanique : un type, qui désigne une
fonction de dynamique dans une table, et des paramètres. Chaque trame, la fonction reçoit la dynamique du
personnage et le temps utile écoulé, en secondes. Le module `MEC` y gère les obstacles : le sol, les murs, les
plafonds, les falaises, l'escalade, la nage.

Un exemple chiffré, parce qu'il montre ce qu'on attend d'un moteur fidèle. Quand Rayman plane (son vol
« hélicoptère »), la gravité est nulle et la vitesse verticale est ramenée à chaque pas vers −4 m/s, avec une
décroissance géométrique de l'écart (le facteur, 0,95, vient du fixe). Dans le portage, Rayman retombait à peine :
−0,20 m/s à 60 images par seconde. Le champ « vitesse » que lit l'IA était pris dans la dynamique à un décalage
32 bits, et en natif, un pointeur placé avant le décalait de 4 octets : la composante verticale lue était la
vitesse horizontale. Après correction, la vitesse mesurée converge vers −4,0 m/s, comme dans l'original.

## Les collisions

La géométrie statique d'un niveau est rangée dans un **octree** : un arbre qui découpe l'espace en cubes, chaque
feuille listant les faces qu'elle contient, avec des index compactés sur un ou deux octets. Les personnages
testent leurs **sphères** contre les faces et les arêtes. Les obstacles rencontrés pendant une trame sont rangés
dans une table statique d'au plus 75 éléments, partagée avec la collision de la caméra.

Autour de chaque personnage, l'**ensemble de collision** décrit des **zones** de détection, que le code range en
quatre sortes (ZDD, ZDE, ZDM et ZDR) et active ou désactive selon l'état. Un poing, par exemple, marque une de ses
zones comme désactivée à son retour ; c'était justement ce que la copie de 68 octets ne remettait pas à zéro.

Les surfaces ont un **matériau de jeu**, qui réunit un matériau de collision et un matériau sonore. Ce dernier
sert au son : c'est lui qui choisit le bruit des pas selon la surface touchée (chapitre 10).

## Les points de passage et les graphes

Les déplacements scénarisés suivent des **points de passage** reliés en **graphes**. Les cagoulards cherchent
leur chemin par un plus court chemin dans un graphe. Le vol de Murfy dans Intro_10 suit un graphe de 143 nœuds, et
ses répliques, les textes du tutoriel et la cinématique de fin sont déclenchés par les **types** des nœuds qu'il
traverse.

Là aussi, le natif a buté sur une vue : deux fonctions de l'IA lisaient leur premier argument comme une liste de
types, alors que c'est un graphe. En 32 bits, les décalages coïncidaient ; en 64 bits, le type de chaque point valait
toujours zéro. Plus de répliques, plus de textes, et la fin d'Intro_10 n'arrivait jamais.

## La caméra est un personnage

La caméra de Rayman 3 n'est pas un objet à part : c'est un **personnage** (`StdCamer`), avec une famille, une
IA et des comportements. Ses comportements portent des noms comme `CHR_Mario` ou `ODA_Mario` (la caméra qui suit
Rayman de derrière) et `ODA_Look` (celle de la touche d'observation). Le module `CAM` lui fournit
ce qu'aucun script ne sait faire seul : les contraintes d'angle, les vitesses, l'évitement des obstacles par la
caméra, et plusieurs modes de caméra « de tir ».

Au-dessus d'elle, dans chaque niveau, un personnage invisible, le **directeur** (`ODA_Director`), peut imposer
sa volonté : il force la caméra pendant certaines séquences, et tient le compteur des cinématiques en cours
(chapitre 6). Une **cinématique**, enfin, peut imposer directement une matrice à la caméra active ; une échelle
négative sur l'axe X de cette matrice demande une image en miroir. Le moteur garde même, dans ses touches de mise au
point, la possibilité de taper « reverse » au clavier pour inverser le miroir de toutes les caméras.

C'est cette chaîne qui a figé la caméra d'Intro_15 dans le portage : le directeur, trompé par une condition
inversée, ne sortait plus de sa règle d'effet et imposait sa caméra à chaque trame (chapitre 3). Pour suivre ce
genre de problème, le portage écrit, sur demande, une ligne à chaque changement de comportement de chaque acteur,
avec les drapeaux et les variables de la caméra (`R3_TRACE_CAM=1`).

## Les cinématiques

Une cinématique (module `CINE`) est un ensemble d'**acteurs animés**, avec des sons de début et de fin. Les
cinématiques d'ouverture d'Intro_15 s'enchaînent par séquences, lancées par des personnages lanceurs ; la
dernière n'a pas de canal de caméra, et c'est l'IA (le directeur et Murfy) qui tient la caméra pendant ce temps.
Les **voix** sont synchronisées aux lèvres par des **phonèmes** : le son de la réplique porte des repères, et le
moteur lit le dernier phonème rencontré pour choisir la bouche à afficher.

## Les effets

Les particules et les petits effets 2D passent par le module `AGO`, en trois générations visibles dans le code :
des fonctions de création par type de particule, un allocateur de blocs à poignées (`AGO2`), et des classes C++
(`AGO3`), une trentaine, chacune avec ses méthodes de traitement, d'affichage et de destruction. Les étincelles,
la fumée des poings, les cibles visées, l'affichage « +10 » et le compteur de score en font partie. Les effets de
surface (eau, feu, herbe) sont d'autres classes C++, réécrites en C avec leurs tables de méthodes.

Le portage a montré que ces classes avaient aussi leurs bugs d'origine. La fumée des poings range ses sprites
avec un indice pris modulo 64, alors qu'elle n'en a que 50 par côté : les derniers sortent de l'objet. En natif,
avec des objets disposés autrement, cette écriture écrasait la table de méthodes de l'objet voisin, et le jeu plantait. En natif, les indices tournent
modulo 50 ; le code de référence garde le modulo 64 (`docs/bugs_originaux.md`).

## Sauver et restaurer en cours de partie

Le module `SAI` sauve et restaure des valeurs du moteur à des moments précis : au chargement d'un niveau, à la
mort du joueur. Ses entrées
désignent n'importe quel champ et en copient un nombre d'octets bruts ; en 64 bits, la taille change quand le champ
visé est un pointeur, et le chargeur doit le savoir.

## Ce qu'il faut retenir

- Le monde est un arbre de super-objets ; le monde dynamique est parcouru à chaque trame, plates-formes d'abord.
- Les secteurs découpent l'espace, décident de ce qui est actif et de ce qui est visible.
- Un personnage est un objet moteur fait de blocs : jeu standard, 3D, dynamique, cerveau, collision, son…
- La caméra est un personnage avec une IA ; un directeur et les cinématiques peuvent l'imposer.
- Les vues partielles de structures, justes en 32 bits, ont été la première source d'erreurs du natif.

<h1 class="part" id="partie-iii">Partie III — Images, sons et films</h1>

<a id="8-l-image-d-origine-du-gli-a-direct3d-8"></a>

# 8. L'image d'origine : du GLI à Direct3D 8

## Trois étages

Le moteur ne parle jamais directement à la carte graphique. Entre ses objets et les pixels, il y a trois étages :

```text
  objets du monde (super-objets, géométrie, matériaux, lumières)
        |
        v
  GLI   le pilote d'affichage du moteur : visibilité, éclairage, matériaux, textures, effets
  GLD   les périphériques et les fenêtres de rendu (« viewports »)
        |
        v
  Direct3D 8, pipeline fixe     (sur PC : le vrai ; sur Mac : IndirectX, qui le traduit en OpenGL fixe)
```

Le code `GLI` qu'on a réécrit est celui de la version DirectX 8 du pilote. Sur Mac, il appelle les tables de
méthodes de Direct3D exactement comme sur PC ; c'est IndirectX, en dessous, qui traduit vers OpenGL. Le projet en a
tiré une règle de fidélité, écrite dans `docs/shaders_hd.md` : **la référence est Direct3D 8 en pipeline fixe**,
pas les versions Xbox ou HD du jeu, qui avaient leurs propres nuanceurs.

> **Depuis OpenGL :** si vous avez connu OpenGL avant les nuanceurs, vous connaissez ce monde : `glLight`,
> `glMaterial`, `glFog`, et des étages de texture combinés par `glTexEnv`. Direct3D 8 en pipeline fixe, c'est la
> même chose avec d'autres noms : des *render states*, des *texture stage states*, une structure de lumière et une
> de matériau. Aucun nuanceur n'est écrit par le jeu.

## Ce que le jeu demande vraiment

Avant d'écrire le rendu du portage, le projet a fait un **relevé** : il a fait tourner le jeu natif sur le menu
pendant 600 images avec une émulation de Direct3D qui compte tout, puis sur onze niveaux. Le résultat est
rassurant par sa sobriété.

- **Les dessins** : presque uniquement des primitives indexées, en listes et en bandes de triangles ; quelques
  dessins depuis la mémoire pour la 2D.
- **Les formats de sommets** : un format 2D déjà transformé (position à l'écran, couleur, une coordonnée de
  texture : environ deux cents dessins par image dans le menu), quelques formats 3D, un format sans couleur pour les
  volumes d'ombre, et une déclaration à deux flux (position, normale et trois jeux de coordonnées dans l'un, la
  couleur dans l'autre).
- **Les textures** : 24 et 32 bits, de 128 à 512 points de côté, avec plusieurs niveaux de réduction (mipmaps).
- **Les fusions** : opaque, transparence classique, multiplication par la couleur de destination, addition.
- **La profondeur** : « inférieur ou égal », « égal » et « toujours ».
- **Le gabarit** (*stencil*) : incrément et décrément, pour les ombres.
- **Les étages de texture** : au plus quelques opérations, toujours les mêmes. Le code du jeu ne pose que des
  constantes, `DISABLE`, `SELECTARG1` et `SELECTARG2`, `MODULATE`, `MODULATE2X`, `ADD` et `BLENDCURRENTALPHA`.
  Les opérations plus exotiques de Direct3D 8 (placage de relief, prémodulation) ne sont **jamais** demandées.
- **Le brouillard** : linéaire, calculé par sommet.
- **L'éclairage** : peu de lumières (une seule, directionnelle, dans le menu), jamais plus de huit à la fois.

Ce relevé a fixé le cahier des charges du rendu du portage (chapitre 9) : on n'émule pas tout Direct3D 8, on émule
**ce que ce jeu en utilise**, et on sait le prouver.

## La lumière : surtout précalculée

Le décor de Rayman 3 est éclairé **à l'avance**. Chaque sommet porte une couleur calculée hors du jeu (le code
l'appelle « RLI » ; le module `ISI` les gère, une table par niveau de détail), et une partie du décor reçoit en plus
une **carte d'éclairage** (*lightmap*), appliquée sur le deuxième étage de texture avec l'opération `MODULATE2X`.
Le moteur contient même, dans le module `RAY`, le calcul de cette radiosité précalculée ; les captures en jeu ne
l'ont jamais vu appelé.

Les lumières dynamiques s'ajoutent par-dessus, et la façon dont le GLI règle Direct3D dépend de l'objet :

| Cas | D'où vient la couleur | Les lumières |
|---|---|---|
| décor avec couleurs précalculées | diffuse et ambiante = couleur des sommets | diffuse divisée par deux |
| objet sans couleurs précalculées | tout vient du matériau | diffuse divisée par deux |
| personnage | comme un objet sans couleurs précalculées | divisée par deux, lumières ponctuelles ignorées |
| sprite du monde | éclairage coupé | — |

Pourquoi diviser les lumières par deux ? Parce que l'image finale passe par un `MODULATE2X`, qui multiplie par
deux. L'étude des nuanceurs de la version Xbox et HD a montré que ces versions font la même chose autrement : **les
deux familles partagent la même échelle de couleurs**. Pour un objet sans couleurs précalculées, la formule de
Direct3D et celle de la Xbox sont même identiques terme à terme.

Un détail du GLI a beaucoup compté pour le portage. Quand un objet est agrandi, ses normales (transformées comme le
fait Direct3D, par l'inverse transposée de la matrice) raccourcissent, et l'éclairage baisse. Le GLI compense : il
**multiplie la couleur des lumières par l'échelle maximale** de la matrice de l'objet. Le chapitre suivant raconte
ce qui arrive quand on oublie l'inverse transposée et qu'on garde la compensation.

## Le brouillard

Le brouillard est **linéaire, par sommet**. Le début du brouillard est extrapolé pour que la densité soit nulle à
la caméra, et la couleur du brouillard est **réduite de moitié pour les personnages**. Ces deux comportements
paraissent arbitraires ; ce sont ceux de l'original, et le portage les garde.

## Plusieurs passes sur la même géométrie

Certaines surfaces sont dessinées **plusieurs fois** : une passe pour la texture, une autre pour l'étage suivant,
une pour la carte d'éclairage, parfois un second maillage, chaque fois avec une profondeur « inférieure ou égale » ou
« égale ». La technique suppose que chaque passe produise **exactement** la même profondeur pour le même sommet.
C'était vrai pour le pipeline fixe de 2003 ; ce ne l'est pas forcément pour un compilateur de nuanceurs de 2026
(chapitre 9).

## Les miroirs et l'eau

Les plateaux d'Intro_15 sont entourés d'une eau qui reflète le ciel. Cette eau est un **miroir** : quand une
surface de ce genre est visible, le moteur calcule une caméra symétrique par rapport à son plan, et envoie la scène
une seconde fois, vue de cette caméra.

Deux tests décident de ce qui entre dans le reflet. D'abord, le moteur projette la boîte englobante du miroir à
l'écran, et ne dessine le reflet que si cette boîte n'est pas vide. Ensuite, chaque module d'un objet porte un
masque de modes de dessin ; selon un bit du masque de la vue, le moteur retient l'un ou l'autre de deux modes, et le
reflet est envoyé avec ce bit retiré. Deux erreurs de décompilation, une dans chaque test,
ont fait de l'eau d'Intro_15 une flaque noire, puis une eau violet sombre qui ne reflétait que les particules ;
l'une d'elles faisait aussi clignoter des surfaces en double sur les piliers de la porte. Les deux ont été
corrigées, et vérifiées contre l'original sur les cinq fonctions qui font ce test de masque.

## Les ombres

Les ombres des personnages sont de la **géométrie** : le module `SHW` dessine sous les personnages des objets
d'ombre, et le jeu utilise aussi des **volumes d'ombre** marqués dans le gabarit (incrément, décrément), avec leurs
propres tampons de sommets. Rien n'est calculé par une carte d'ombre, contrairement à la version HD, qui ajoute des
ombres dynamiques en cascade (chapitre 13).

## Les effets d'eau et de chaleur, et les capacités d'IndirectX

Le pilote contient deux effets plus ambitieux : `WAT`, une texture de vagues animée pour l'eau, et `HEA`, une
déformation de l'image par la chaleur. Ils demandent à Direct3D des opérations de texture particulières, et le jeu
interroge d'abord les **capacités** du périphérique. Sur Mac, IndirectX ne les annonce pas toutes : les instantanés
de l'original montrent que les deux effets sont **désactivés** dans la version Mac, et que les ronds dans l'eau et
les reflets de lumière n'y apparaissent pas.

Le portage reproduit les capacités d'IndirectX, pour rester fidèle au Mac. Une variable (`R3_CAPS_PC=1`) donne au
jeu les capacités d'un PC, ce qui rallume ces effets.

## Ce qu'IndirectX a laissé dans le code

Le GLI de la version Mac appelle Direct3D 8 **tel qu'IndirectX le traduisait**, avec deux écarts qu'un vrai
Direct3D ne reproduirait pas, et que `docs/bugs_originaux.md` recense :

- un dessin depuis la mémoire avec un **pas de 0** entre les sommets : IndirectX prend la taille du format de
  sommets courant, alors que Direct3D répéterait le premier sommet (et le quad de copie serait invisible) ;
- les images de 32 bits passées à la fonction qui remplit une surface sont rangées **en mots du PowerPC** (octets
  A, R, G, B), alors que Direct3D attend des mots petit-boutistes.

Les images de 24 bits ont leur propre piège. Le chargeur d'images GF du Mac range les plans du fichier à rebours
dans chaque point, et IndirectX lisait le résultat comme un mot gros-boutiste. Le portage l'avait d'abord ignoré :
dans les premières parties jouées, la forêt était bleutée et les lums rouges étaient bleus, parce que le rouge et
le bleu étaient échangés dans la plupart des textures du décor et des personnages. Le logo d'Ubisoft et les
vignettes de chargement, eux, viraient au jaune, pour une raison voisine.

> **Depuis Vulkan :** ce sont exactement les problèmes de formats que vous rencontrez en écrivant un chargeur de
> textures : `B8G8R8A8` contre `R8G8B8A8`, mots contre octets. Ici, la difficulté est qu'il faut reproduire non pas
> le format du fichier, mais la façon dont une couche de traduction de 2003 l'interprétait.

## Et la 2D

Les menus, les textes, les barres de vie, les sprites et les effets à l'écran passent par le même pilote, avec des
sommets déjà transformés en coordonnées d'écran. Le générateur de sprites est une fonction impressionnante : elle
réserve plus de 400 Ko de variables locales sur la pile, ce qui a imposé au portage une pile minimale de 8 Mo pour
tous ses fils (chapitre 12).

## Ce qu'il faut retenir

- Le GLI programme Direct3D 8 en pipeline fixe ; c'est la référence de fidélité, même sur Mac.
- Le jeu n'utilise qu'une petite partie de Direct3D 8, et un relevé permet de le prouver.
- Le décor est éclairé à l'avance (couleurs par sommet, cartes d'éclairage) ; les lumières dynamiques sont
  divisées par deux puis doublées par `MODULATE2X`.
- Miroirs, passes multiples et volumes d'ombre reposent sur la profondeur et le gabarit, et demandent une
  profondeur exactement reproductible.
- La version Mac a ses particularités (capacités d'IndirectX, ordre des octets des images), et le portage les garde.

<a id="9-l-image-du-portage-direct3d-8-emule-rendu-par-vulkan"></a>

# 9. L'image du portage : Direct3D 8 émulé, rendu par Vulkan

## Garder le code du jeu, remplacer ce qu'il y a dessous

Le code `GLI` du chapitre 8 est du code de référence : vérifié au banc, il appelle les tables de méthodes de
Direct3D 8 aux places exactes où l'original les appelait. Le portage ne le touche pas. Il lui donne un **faux
Direct3D 8**, et traduit ce qu'il reçoit vers une interface de rendu à lui, derrière laquelle un **dorsal** parle
à une vraie API graphique.

```text
  src/gli (code du jeu, inchangé)
      |  appels Direct3D 8 par les tables de méthodes
      v
  port/glue/d3d8.c          faux Direct3D 8 : ressources en mémoire, état du périphérique
      |  état compact + dessin
      v
  port/render/r3_render.h   interface de rendu du portage
      |
      +--> vulkan/   Vulkan 1.1 (MoltenVK sur macOS) : un uber-shader, un cache de pipelines
      +--> null/     ne dessine rien, compte les appels
```

**Le faux Direct3D** (`port/glue/d3d8.c`) garde les ressources (textures, surfaces, tampons de sommets et
d'index) en mémoire ordinaire : quand le jeu « verrouille » une texture, il reçoit un vrai pointeur et écrit
dedans. Il tient aussi l'état du périphérique : *render states*, états des étages de texture, matrices, lumières,
matériau. À chaque dessin, il construit un **état compact** et l'envoie, avec les sommets, à l'interface de rendu.
Les niveaux de texture modifiés sont convertis en `B8G8R8A8` et envoyés au premier dessin qui les utilise.

**L'interface de rendu** (`port/render/r3_render.h`) a été refondue le 10 décembre d'après le relevé du
chapitre 8. Elle garde les conventions de Direct3D, pour que la traduction reste mécanique : matrices en
« vecteur ligne », couleurs `0xAARRGGBB`, énumérations de Direct3D 8 avec leurs valeurs du SDK, centres des points
aux coordonnées entières. L'état compact tient en une structure : fusion, profondeur, faces cachées, gabarit, test
alpha, brouillard, éclairage, et quatre étages de texture avec leurs échantillonneurs.

> **Depuis OpenGL :** c'est la démarche des couches de traduction comme celles qui font tourner de vieux jeux
> Direct3D sur Vulkan : on n'a pas besoin de comprendre le jeu, seulement l'API qu'il appelle. La différence est
> qu'ici l'API à émuler est réduite à ce que le relevé a montré, ce qui rend le travail fini et vérifiable.

## Un uber-shader pour le pipeline fixe

Vulkan n'a pas de pipeline fixe. Le dorsal (`port/render/vulkan/`) l'émule avec **un seul couple de nuanceurs**,
`r3_fixed.vert` et `r3_fixed.frag`, qui reçoit pour chaque dessin un bloc de constantes décrivant l'état fixe :

- le nuanceur de sommets reproduit la transformation et la formule d'éclairage de Direct3D 8 : sources de la
  couleur du matériau, ambiante par lumière, portée, atténuation, cône des projecteurs, bornage, brouillard
  linéaire par sommet ou par table, coordonnées de texture générées (pour le chrome) ;
- le nuanceur de points exécute les étages de texture (`MODULATE`, `MODULATE2X` borné, `SELECTARG`, `ADD`…), le
  spéculaire, le brouillard et le test alpha.

Ce qui ne peut pas être une constante (fusion, profondeur, gabarit, faces, disposition des sommets, primitive)
choisit un **pipeline** Vulkan, gardé dans un cache par clé. Les sommets, les index et les blocs de constantes vont
dans des **tampons circulaires**, un jeu par image en vol (deux images en vol). Le jeu dessine dans un tampon
arrière hors écran, à sa résolution ; à la présentation, ce tampon est copié à l'échelle dans la chaîne d'échange.

Sans fenêtre, le dorsal dessine hors écran et peut écrire des captures PNG (`R3_RENDER_CAPTURE`), ce qui permet de
comparer automatiquement une image du portage à une capture de l'original. Le premier essai, sur le menu principal,
donnait un écart moyen de 2,6 sur 255 par rapport à l'image de l'original dans rppc ; 4,8 sur l'écran titre, dont le
fond 3D sortait alors un peu plus sombre que la référence.

## Les écarts de fidélité, et leur leçon

### Les normales

Le premier écart sérieux a été trouvé **en lisant les nuanceurs de la version HD**, pas en jouant. Le nuanceur de
sommets transformait les normales par la matrice monde-vue. Direct3D 8, comme OpenGL fixe, les transforme par
l'**inverse transposée** de cette matrice, et le jeu coupe la renormalisation. Pour un objet agrandi d'un facteur s,
la normale d'origine a donc une longueur 1/s, et celle du portage s. Ajoutez la compensation du GLI, qui multiplie
les lumières par s (chapitre 8) : l'éclairage diffus du portage était faux d'un facteur **s²**. Un rocher agrandi
deux fois était éclairé quatre fois trop fort ; une lumière colorée y saturait au lieu de nuancer les couleurs
précalculées. C'était le premier suspect de la teinte bleutée des pierres d'Intro_10.

La correction calcule la matrice des normales sur le processeur, à chaque dessin, et la passe au nuanceur. Un
deuxième écart, plus petit, a suivi : un sommet sans normale doit avoir une normale **nulle** (seules l'ambiante et
l'émissive comptent), pas (0, 0, 1).

### Les passes multiples

Sur les piliers de la porte d'Intro_15, des triangles entiers basculaient d'une image à l'autre. Le jeu redessine
la même géométrie en plusieurs passes, avec une profondeur « inférieure ou égale » ou « égale » (chapitre 8). Sous
MoltenVK, le nuanceur de sommets, compilé séparément pour chaque pipeline avec des optimisations de calcul rapide,
ne produisait pas toujours **exactement** la même profondeur d'une passe à l'autre. Un seul mot a suffi :
`invariant gl_Position`, qui oblige le compilateur à calculer la position de la même façon dans tous les
nuanceurs. De fines stries restent là où les données ont des faces presque coplanaires distinctes.

> **Depuis Vulkan :** `invariant` est un qualificatif qu'on oublie volontiers, parce qu'il ne sert qu'aux
> techniques à plusieurs passes sur la même géométrie. Les moteurs de 2003 en vivaient ; dès qu'on les émule avec
> des pipelines distincts, il devient indispensable.

### L'orientation

Le passage des conventions de Direct3D à celles de Vulkan a été vérifié, orientation de la caméra comprise :
aucun retournement n'était nécessaire.

## La performance

### Mesurer

Le portage a un banc de performances à lui. `R3_RENDER_STATS=1` donne les images par seconde, le temps du
dorsal, et la **durée GPU** de chaque image, mesurée par deux horodatages Vulkan. Une variable (`R3_REFRESH_HZ`)
change la fréquence d'affichage annoncée au jeu, ce qui permet de lever ses propres limiteurs pour mesurer.

La première série de mesures, le 11 décembre, sur un MacBook Air M3 d'entrée de gamme, a donné un résultat net :
**la 4K tient 60 images par seconde**, de justesse dans le niveau le plus lourd quand la machine chauffe. Environ
380 dessins par image, 30 à 60 pipelines, une seule passe de rendu. Surtout, **tout le coût est au GPU**, et il suit
le nombre de pixels ; le processeur (le moteur et la traduction Direct3D) reste sous 1,3 ms par image.

### Le `discard`, sur un GPU à tuiles

Pourquoi le GPU peinait-il ? Parce que l'unique nuanceur de points contenait le **`discard` du test alpha**, pour
tous les dessins. Sur un GPU à tuiles (ceux d'Apple, et la plupart des GPU mobiles), un nuanceur qui peut rejeter un
point empêche l'élimination des surfaces cachées : chaque couche superposée est calculée en entier. Un essai sans
`discard` (faux, puisqu'il casse le test alpha) divisait le temps GPU par près de trois dans un niveau de forêt.

La première correction compile **deux variantes** du nuanceur de points depuis le même source, avec et sans
`discard`. La clé de pipeline prend la variante avec `discard` seulement quand le test alpha est actif avec une
fonction autre que « toujours » ; sinon le test ne rejette jamais rien, et l'image est inchangée **par
construction**. Le temps GPU du niveau de forêt en 4K a été divisé par deux.

### La spécialisation

La seconde correction est allée plus loin. Interpréter à chaque point les quatre étages de texture, d'après un bloc
de constantes, coûte cher : un essai avec un nuanceur réduit à « texture × couleur » (faux, lui aussi) montrait que
c'était l'essentiel du coût restant. Vulkan offre une solution propre : les **constantes de spécialisation**. Les
opérations et arguments des étages, le spéculaire et le brouillard deviennent des constantes fixées à la création
du pipeline, et entrent dans sa clé. Le compilateur ne garde que le chemin utile.

La vérification a suivi la méthode du projet : un essai temporaire décodait les constantes comme le nuanceur et
les comparait au bloc à chaque dessin, sur sept niveaux et le menu, sans un seul écart sur des centaines de milliers
de dessins ; puis des captures. Mesuré en 4K, en alternant les deux versions sur une machine chargée, le temps GPU
du niveau de forêt passe de 14 à 2,1 ms. Le nombre de pipelines augmente (de 44 à 65 dans ce niveau), mais leur
temps de création total ne change pas : un nuanceur spécialisé se compile plus vite.

> **Depuis Unity :** c'est le principe des variantes de nuanceurs et des mots-clés (`multi_compile`) : un source
> unique, compilé en autant de versions que de combinaisons utilisées. Vulkan le fait sans préprocesseur, à la
> création du pipeline, et seulement pour les combinaisons que le jeu demande vraiment.

### L'effacement

Dernier gain, plus modeste : le jeu efface sa cible une fois par image. MoltenVK traduit l'effacement explicite par
un dessin plein écran ; le dorsal reconnaît un effacement de toute la cible avant tout dessin, et le fait faire à
l'ouverture de la passe de rendu (`loadOp` à CLEAR). L'étape suivante, ne pas écrire la profondeur en mémoire à la
fin de la passe, n'est **pas** faite, et `docs/portage_natif.md` dit pourquoi : la passe ne sait pas, à son
ouverture, si elle sera la dernière de l'image sur cette cible (un miroir ou une cible de rendu texture peuvent
la couper et la rouvrir).

## La mémoire

Au départ, le portage occupait environ 450 Mo dans un niveau de forêt, pour un jeu conçu pour 128 à 256 Mo. La
répartition a désigné les coupables :

- les **tampons circulaires** du rendu, réservés d'avance à des tailles généreuses (176 Mo en tout), alors que le
  besoin mesuré au plus haut sur onze niveaux était bien moindre. Ils sont maintenant dimensionnés au besoin et
  **agrandis à la demande** ; auparavant, un tampon plein faisait perdre un dessin en silence ;
- les **tampons d'arguments Metal** de MoltenVK, désactivés au démarrage sur Apple : 45 Mo de moins, et un rendu un
  peu plus rapide ;
- les **copies des textures** dans le faux Direct3D, libérées dès que la texture est envoyée au GPU (le jeu réécrit
  toujours un niveau entier ; une relecture serait signalée, et n'a jamais été vue).

Résultat : environ 245 Mo dans le même niveau. Un pic interne au pilote Metal, à chaque chargement, reste
inexpliqué ; il est propre à macOS et sera à revoir sur un autre dorsal.

## La fenêtre et le plein écran

Le jeu rend toujours à **sa** résolution, celle choisie dans son menu. Le plein écran du portage est celui du
bureau, sans changement de mode de l'écran : l'image est mise à l'échelle à la présentation, proportions gardées,
avec des bandes noires. La couche hôte tient une « taille logique » que voit le jeu, et convertit la souris. Une
fenêtre plus grande que l'écran (une résolution en pixels d'écran Retina, par exemple) est réduite au lieu d'être
coupée.

## Ce qu'il faut retenir

- Le code de rendu du jeu reste intact ; un faux Direct3D 8 le traduit vers une interface de rendu à lui.
- Un uber-shader émule le pipeline fixe ; les états non programmables choisissent un pipeline gardé en cache.
- La fidélité se joue sur des détails : l'inverse transposée des normales, `invariant gl_Position`.
- Sur un GPU à tuiles, le `discard` et l'interprétation des étages coûtent le plus ; deux variantes, puis la
  spécialisation, divisent le temps GPU sans changer l'image.
- La mémoire se mesure et se répartit avant de s'optimiser.

<a id="10-le-son"></a>

# 10. Le son

## Une décision : usnd n'est pas décompilé

Le son de Rayman 3 passe par **usnd**, le moteur de son d'Ubisoft, écrit en C++. Le jeu lui parle par une
interface C (`SND_fn_…`) et par quelques méthodes C++. Une partie de cette interface, celle qui ne fait que lire
les structures d'usnd, est du code du jeu, réécrit dans `src/snd/snd.c`. Le reste, une cinquantaine de fonctions,
est dans usnd.

Le projet a pris une décision nette : **usnd n'est pas décompilé**. On garde son interface, telle que le jeu la
voit, et une bibliothèque audio moderne prend sa place derrière. Avant d'écrire une ligne, deux inventaires ont été
faits (`docs/son_usnd.md`) : tous les appels du jeu vers usnd, et tous les comportements que le joueur entend.

```text
  src/ (jeu, dont src/snd/snd.c)
      |  53 fonctions d'usnd appelées par le jeu
      v
  port/glue/snd.c         colle côté jeu : types d'acteurs, acteurs, canaux, poignées, sémaphores,
      |                   lignes de volume, jingles, thème, micros ; objets bien formés là où snd.c les lit
      v
  port/sound/r3_sound.h   couche de son abstraite : banques, événements, volumes en dB, voix, 3D, marqueurs
      |
      +--> null/          silence, état cohérent
      +--> sdl3/          mixeur logiciel (banques et décodeurs dans port/sound/common/, C standard)
```

> **Depuis Unity :** la colle joue le rôle de l'API `AudioSource` et des groupes de mixage tels que vos scripts
> les voient ; le dorsal est le moteur audio en dessous. La difficulté est que le jeu ne se contente pas de demander
> des sons : il **attend** qu'ils finissent, et ses scripts en dépendent.

## Le modèle d'usnd, vu du jeu

usnd organise le son en objets que le jeu manipule par des poignées :

- des **types d'acteurs** : bruitages, voix, musique, ambiance, menu. Chacun porte une ligne de volume et une
  quinzaine de rappels vers le jeu ;
- des **acteurs**, un par objet sonore (un personnage, ou « aucun objet » pour la musique et les menus) ;
- des **canaux**, un par couple (objet, type d'événement), qui portent les sons en cours ;
- des **événements**, que le jeu désigne par une référence, et qui disent quoi jouer ;
- des **sémaphores** : au plus N sons d'une catégorie en même temps ;
- des **micros**, c'est-à-dire des auditeurs, avec leurs propres rappels.

Une requête rend une **poignée** : un numéro à partir de 2 pour un son lancé, 1 pour un arrêt exécuté, −2 si rien
n'a été fait. Le jeu interroge ensuite l'état de la poignée : en cours, arrêté, inconnu.

### Les rappels : usnd interroge le jeu

Le sens inverse compte autant. Pour placer un son en 3D, usnd demande au jeu, par des rappels, la position et la
vitesse de l'objet (en virgule fixe 16.16), si l'objet est audible depuis un micro (même secteur, ou secteur en
interaction sonore), et quelle est son atténuation propre. Un rappel est particulièrement joli : le **commutateur 1**
demande au jeu le **matériau sonore** de la surface touchée par le personnage (sol, mur, plafond), et c'est ainsi que
le bruit des pas change selon la surface.

## Ce qu'il faut préserver

Les comportements audibles sont nombreux, mais quelques-uns tiennent la logique du jeu :

1. **La fin des sons est attendue.** L'IA (« une voix joue-t-elle ? »), les sémaphores et les jingles attendent
   qu'un son finisse. Une pause ne le fait pas finir.
2. **Les sons suivent les animations.** Un son par couple (objet du canal d'animation, type d'événement), et
   plusieurs sons à la fois possibles sur un canal.
3. **Les lignes de volume** vont de 0 à 127, converties en décibels par une table du jeu ; la musique est réduite de
   moitié pendant un jingle.
4. **Les pauses s'imbriquent** (menu, perte du focus), et tout s'arrête au changement de niveau.
5. **Le thème musical** peut être mis de côté puis relancé.
6. **La 3D** : position, vitesse, objets inaudibles hors des secteurs en interaction sonore, panoramique coupé par
   certaines cinématiques.
7. **Les lèvres** suivent les phonèmes des répliques.

### Le dorsal muet n'est pas si simple

Le premier dorsal ne joue rien. Mais que doit-il répondre quand le jeu demande « ce son est-il fini ? ». Si le son
est « en cours jusqu'à son arrêt », l'IA, les cinématiques et les jingles restent bloqués à jamais. S'il est fini
dès la requête, un test fait dans la même trame le voit déjà fini, alors qu'usnd, qui diffère la lecture à la
synchronisation suivante, le dirait en cours. La règle retenue : **une voix est en cours jusqu'à la mise à jour
suivante du dorsal**, c'est-à-dire jusqu'au début de la trame suivante. Une variable donne à chaque voix une durée
fictive, pour éprouver les attentes.

## Les banques

`docs/son_banques.md` décrit les données assez précisément pour écrire un lecteur, et tout ce qu'il affirme est
prouvé par un lecteur de référence (`tools/sound/hxread.py`) sur **toutes** les banques.

- Une **banque** `.hxc` par niveau, plus une pour le fixe et deux de transition : des objets sérialisés à la suite,
  puis un index en fin de fichier. Tout est petit-boutiste, et les fichiers sont identiques sur Mac et PC.
- Le **son lui-même est hors des banques**, dans deux gros fichiers faits de fichiers RIFF mis bout à bout :
  `Data.hos`, du PCM 16 bits chargé en mémoire ; `Data.hst`, environ 500 Mo d'un « ADPCM Ubisoft » 4 bits, lu en
  flux. En tout, plus de sept mille sons distincts, plus de huit heures.
- Les **événements** n'ont que deux types dans les données : jouer, ou arrêter. Ce qu'ils visent est un son, un
  **tirage aléatoire** pondéré, un **commutateur** (le matériau du sol), ou un **programme de thème**.

### L'ADPCM d'Ubisoft

Le codec de `Data.hst` est une variante modifiée du G.721 : des trames, des sous-trames, un état du codeur rangé
dans chaque en-tête de trame, la stéréo éventuellement codée en milieu et côté. Le projet a relu le code d'usnd dans
le fragment Mac, puis **émulé** ce code pour obtenir une référence : le décodeur C du portage est **identique bit à
bit** au décodeur d'origine émulé, sur les 5 696 sons du fichier. Au passage, l'étude a trouvé dans l'original une
borne qui n'agit jamais, une lecture au-delà de la fin d'une sous-trame pour les derniers codes d'un son, et, sur
Mac seulement, des paires d'échantillons rangées dans l'ordre inverse en mémoire, sauf traitement en aval que le
projet n'a pas suivi.

## Les thèmes musicaux : une machine virtuelle

La musique de Rayman 3 n'est pas une liste de fichiers à boucler. Un **thème** est un **programme**, compilé pour
une petite machine virtuelle d'usnd : du code-octet, une table de chaînes, des gestionnaires. Les instructions sont
des sauts, des affectations, des comparaisons, des empilements, des appels de gestionnaires et de méthodes, et un
opérande peut être un identifiant de ressource : c'est ainsi qu'un thème désigne ses **parties** (des morceaux de
musique).

Le projet a eu une chance rare : la version Mac contient, à côté du gestionnaire de thème compilé, sa **version
« éditeur »**, avec le **source du script en clair** et le listing compilé, noms des instructions compris. On y lit
le fonctionnement complet :

- jouer un thème, c'est le confier au **gestionnaire de thème**, qui demande au thème sa partie suivante, son
  volume et la durée de son fondu ;
- à la fin d'une partie, le gestionnaire enchaîne la suivante **sans trou** ;
- pour changer de thème, il fait un **fondu** (une minuterie de 100 ms baisse le volume jusqu'à −25 dB), ou attend la
  fin de la partie en cours, selon la transition ;
- à l'arrêt, il joue la **partie de sortie** si le thème en a une ;
- un **marqueur** rencontré dans la musique écrit son nom dans une variable du gestionnaire.

Les 803 thèmes des niveaux (264 thèmes distincts, recopiés dans chaque banque qui les emploie) sortent pour la
plupart d'un **même modèle** : seuls changent les identifiants de leurs parties, et leur taille ne dépend que du
nombre de parties. Une quarantaine font exception, écrits à la main pour des moments précis (l'introduction, le
skate, les menus) ; la machine virtuelle du portage les exécute tous tels quels.

> **Depuis Unity :** pensez à un `AudioMixer` piloté par un petit script de musique interactive, à la manière des
> intergiciels de musique adaptative : un état courant, des transitions, des parties d'intro, de boucle et de
> sortie. Ici, ce script est du code-octet, et le portage en exécute une version minimale.

### Ce que le portage en fait

Le dorsal SDL3 reprend le rôle du gestionnaire de thème : un seul thème audible, un fondu ou une relève en fin de
partie, une partie de sortie (seuls huit thèmes en ont une), un thème demandé pendant la sortie qui attend sa fin.
Une **machine virtuelle minimale** exécute l'initialisation des programmes et leurs demandes de parties. Le
déroulé exact du code-octet des thèmes à plusieurs parties reste, selon `docs/son_banques.md`, à lire.

Trois épisodes montrent pourquoi il faut aller jusque-là :

- sur l'écran titre, sans machine virtuelle, la musique **bouclait sur son introduction d'une seconde** ;
- au début d'un niveau, le thème est demandé **deux fois dans la même trame** : sans gestionnaire, deux musiques se
  superposaient ;
- dans Intro_20, un thème, présent sous la forme de deux programmes, contient une partie de **dix échantillons** ; le mixeur finissait le thème quand une partie se
  terminait avant que le jeu ait fourni la suivante. Il rend maintenant une image de silence. Sur près de huit cents
  programmes, ce sont les deux seuls à partie aussi courte.

### Les marqueurs et la danse

Les marqueurs de musique ne sont pas décoratifs. Dans le niveau Menu_00, des petits personnages, les
Ptizêtres, dansent. Leur script fait tourner leurs canaux selon une phase qui avance de deux tours complets tous
les huit marqueurs musicaux. Sans marqueurs, la période restait à une valeur provisoire, et les danseurs tournaient
**huit fois trop vite**. Le dorsal rend maintenant les repères du thème audible, la colle les range dans les
emplacements que l'IA lit, exactement comme le fait la méthode d'usnd correspondante, et la danse suit le tempo.

Les **phonèmes** des répliques passent par le même chemin : le dernier phonème rencontré est lu par le moteur pour
animer les lèvres.

## La 3D

Le dorsal SDL3 positionne les sons, et les écarts avec usnd se sont vus dans les cinématiques. Trois points ont
dû être lus dans le code d'usnd :

- le volume 3D ne s'applique qu'aux sons qui portent un certain drapeau, et le panoramique qu'à ceux qui en portent
  un autre. Les répliques de Murfy ne portent pas le premier : elles ne sont **jamais atténuées** par la distance. Le
  dorsal les coupait au-delà de 64 mètres ;
- chaque objet peut avoir sa propre **atténuation**, donnée par un rappel du jeu ;
- l'audibilité par secteur se teste sur **tous** les micros.

Le sémaphore des voix, lui, refuse une réplique pendant qu'une voix de Rayman est en cours, exactement comme
l'original.

## Un son plus fin, plus tard

La version HD de 2012 a les mêmes banques, les mêmes événements, les mêmes enregistrements, mais encodés en ATRAC3
à 48 kHz, à partir de sources mieux définies : la bande utile monte à environ 15 kHz, contre 5,5 ou 11 kHz sur Mac.
`docs/son_hd.md` recommande de s'en servir **en option** et **par substitution des seuls échantillons** : on garde
les banques, les événements et les thèmes du Mac, et on remplace la lecture d'un son par sa version HD, après une
conversion faite une fois hors du jeu. La version Xbox 360, elle, n'apporte pas de qualité en plus.

## Ce qu'il faut retenir

- Le moteur de son d'origine n'est pas décompilé : on garde son interface, et un dorsal moderne la sert.
- Le jeu attend la fin des sons ; un dorsal, même muet, doit tenir un état cohérent.
- Les banques sont lues et décodées à l'identique de l'original, prouvé sur tous les sons.
- La musique est un programme pour une petite machine virtuelle ; ses marqueurs pilotent même des animations.
- Les écarts de 3D se lisent dans le code d'usnd, pas en devinant.

<a id="11-les-films"></a>

# 11. Les films

## Ce que le jeu demande

Les films sont la partie la plus « portage Mac » du jeu. Le code qui les lance (`src/vid/`) est celui de Zonic :
pour un film nommé, il cherche dans le dossier des vidéos un fichier `<nom>_<langue>.smil`, puis `<nom>.mov`, puis
`<nom>.mp4`, et appelle `CQuickTimeUtilities::PlayMovie`, une fonction de la bibliothèque du portage. Celle-ci rend
la main quand le film est fini ou interrompu par une touche ou un clic.

Les films passent à deux moments : au démarrage (les logos d'Ubisoft, de Feral et de Zonic), et **à la sortie d'un
niveau**, quand l'IA a retenu un film à jouer après lui. Une procédure de l'IA qui jouerait un film tout de suite
existe, mais elle est **vide** dans cette version.

## Trois sortes de fichiers

| Source | Films | Image | Son |
|---|---|---|---|
| Mac `.mov` / `.mp4` | introduction, bande-annonce, logos, petits films | MPEG-4 en 320 × 240 (un logo en Sorenson), le logo de Feral en 1024 × 576 | dans le fichier |
| Mac `.smil` | les films de menu et quelques autres | un `.mov` sans son | un `.mp3` par langue |
| PC `.bik` | tous les films, sauf les deux logos propres au Mac | Bink en 320 × 400, l'image 4:3 au centre, **meilleure que celle du Mac** | une piste par langue |

Le `.smil` est un petit fichier de description multimédia : il associe une image et un son choisi selon la langue.
Le projet a vérifié que la piste k d'un fichier Bink correspond à la langue k + 1 des fichiers SMIL du Mac, par
corrélation des enveloppes sonores (0,997 sur la diagonale, au plus 0,86 ailleurs).

Il a aussi trouvé que, dans la copie Mac utilisée, les fichiers mp3 de trois films de menu ont leurs 256 premiers
kilo-octets illisibles : le décodeur se resynchronise plus loin, et le son serait décalé. C'est peut-être un défaut
de la copie ; `docs/portage_natif.md` dit que c'est **à vérifier sur le disque d'origine**.

## La couche vidéo du portage

Le portage applique la même architecture que partout ailleurs (chapitre 12) : une interface abstraite, un dorsal
par plate-forme.

- `port/video/r3_video.h` définit un **décodeur** : ouvrir un film (avec, facultativement, un fichier de son
  séparé qui remplace le son du film, et une piste de son choisie), tirer les images en `B8G8R8A8` avec leur date,
  tirer le son en 16 bits entrelacés ;
- le dorsal `ffmpeg` s'appuie sur les bibliothèques de FFmpeg, qui lisent aussi bien le MPEG-4 et le Sorenson du Mac
  que le Bink du PC ; le dorsal `null` saute les films ;
- un **lecteur commun** (`port/video/common/r3_movie.c`) remplace `PlayMovie`. Il lit le `.smil`, **préfère** un
  `.bik` de même nom s'il en trouve un dans le dossier des vidéos PC qu'on lui indique, affiche l'image au centre, à
  la forme du film (4:3 pour les films PC, 16:9 pour le logo de Feral), avec des bandes noires.

> **Depuis Unity :** c'est le rôle d'un `VideoPlayer` qui rendrait dans la cible de la caméra principale. Le
> lecteur ne dessine pas lui-même : il passe par l'interface de rendu du portage, qui lui prête le tampon arrière
> entier le temps du film, puis le rend au jeu.

### L'horloge et le son

Un lecteur vidéo a besoin d'une horloge. Celle du portage est **le son joué** : une image en retard sur le son est
sautée. Sans son, il prend l'horloge du système.

Le son des films a posé un problème concret. Le dorsal SDL3 du jeu ouvre son périphérique audio d'une façon qui
refuse tout autre flux. Les films ont donc leur **propre périphérique logique**, ouvert au premier film (même avant
que le son du jeu ne soit initialisé, puisque les logos passent au démarrage) et refermé avec le dernier. Le
volume des films est celui du réglage « bruitages » du jeu, converti par la même table de décibels que le reste du
son.

Quand la fenêtre perd le focus, le film se met en pause, son compris, et les horloges sont décalées de la durée de
la pause ; le clic qui rend le focus ne fait pas passer le film.

### Interrompre

Tous les films s'interrompent au clavier, comme dans l'original ; le lecteur du portage n'accepte l'interruption
qu'après que toutes les touches ont été relâchées. `PlayMovie` reçoit un
booléen dont le rôle n'est pas connu (il est dans la bibliothèque de Zonic, hors de l'exécutable) ; il vaut faux
pour deux logos et vrai pour le troisième, et le portage ne le lit pas.

## Un film en cours de partie

Le chemin complet a été vérifié dans un niveau de forêt, son du jeu en marche : on demande un film comme le ferait
la procédure de l'IA, le niveau se recharge, et à sa sortie, le jeu met lui-même son thème musical en pause puis
l'arrête, le film démarre avec son propre son à côté du mixage du jeu, s'interrompt au clavier, et le niveau
repart avec sa musique.

Une remarque de licence clôt `docs/portage_natif.md` sur ce sujet : la version de FFmpeg installée par Homebrew est
construite sous GPL. Pour une distribution, il faudra une construction de FFmpeg sous LGPL, limitée aux décodeurs
utiles.

## Ce qu'il faut retenir

- Les films sont lancés par du code propre au portage Mac, et ne passent qu'au démarrage et en sortie de niveau.
- Mac et PC ont des fichiers différents ; le portage lit les deux, et préfère l'image du PC.
- Un décodeur abstrait, un dorsal FFmpeg, un lecteur commun qui dessine et fait entendre par les couches du portage.
- L'horloge est le son ; les films ont leur propre périphérique audio.

<h1 class="part" id="partie-iv">Partie IV — Le portage, et la suite</h1>

<a id="12-le-portage-une-interface-abstraite-un-dorsal-par-plate-forme"></a>

# 12. Le portage : une interface abstraite, un dorsal par plate-forme

## D'une référence à un programme

À la fin de la vague 10, le projet avait une chose précieuse et un peu étrange : des milliers de fonctions C
prouvées identiques à l'original, mais qui ne tournaient **que dans le banc**, appelées une à une, chaque fonction
manquante étant fournie par l'original émulé. Pour en faire un programme, il fallait trois choses : que tout le jeu
soit écrit, que le C compile et se lie pour une machine moderne, et que quelque chose remplace ce que le jeu
attendait du Mac de 2003.

Le chemin, tel que le raconte le journal du projet, a pris quelques jours très denses :

| Étape | Résultat |
|---|---|
| Squelette natif | tout `src/` compile pour ARM64 ; l'édition de liens liste 1 552 symboles manquants |
| Globales générées | les 1 218 variables globales de l'original définies avec leurs valeurs initiales, depuis la section de données |
| Vagues 11 à 14 | les dernières fonctions du jeu écrites et vérifiées ; la couche du portage écrite en face |
| Exécutable lié | ARM64, aucun symbole manquant |
| Passe 64 bits (vague 15) | de 237 problèmes 64 bits à 6, assembleur PowerPC identique pour toutes les fonctions |
| Démarrage (vague 16) | `WinMain` réécrit ; le jeu crée Direct3D (émulé) et s'arrête au chargement du fixe |
| Chargeur natif (vagues 17 à 20) | le fixe et les niveaux se chargent, Mac comme PC ; la boucle de jeu tourne |
| Premières parties | rendu Vulkan, son SDL3 : on joue, et on corrige ce qu'on voit |

## Le principe : rien ne parle au système, sauf un dorsal

Le portage obéit à une règle simple, écrite en tête de chacune de ses interfaces : **aucun code hors d'un dorsal
n'appelle une API de plate-forme**. Ni le jeu, ni l'émulation de Win32, ni la traduction de Direct3D n'appellent
SDL, Vulkan, pthreads ou FFmpeg. Ils appellent une interface du portage, et chaque plate-forme fournit le dorsal de
cette interface. Le dorsal se choisit **à la construction**, par une variable de `tools/native/build.sh`.

![Les couches du portage.](figures/fig04-couches.svg)
<p class="legende">Figure 12.1 — Le jeu appelle ce qu'il croit être Win32, Direct3D 8, usnd et QuickTime ; des
colles et des émulations traduisent vers des interfaces abstraites ; des dorsaux, choisis à la construction,
parlent à la plate-forme.</p>

| Interface | Rôle | Dorsaux aujourd'hui |
|---|---|---|
| `port/sys/r3_sys.h` | fils, verrous, conditions, attente, horloge | `posix` |
| `port/host/r3_host.h` | fenêtre, modes d'écran, événements, clavier, souris, manettes, vibration | `sdl3` |
| `port/render/r3_render.h` | rendu (chapitre 9) | `vulkan`, `null` |
| `port/sound/r3_sound.h` | son (chapitre 10) | `sdl3`, `null` |
| `port/video/r3_video.h` | décodage des films (chapitre 11) | `ffmpeg`, `null` |
| `port/loader/r3_loader.h` | chargement des zones (chapitre 5) | un seul, en C standard |

> **Depuis Unity :** c'est l'idée des couches d'abstraction de plate-forme d'un moteur commercial : le jeu est
> écrit une fois, et chaque console reçoit son implémentation des services de base. La différence est qu'ici le
> « jeu » n'a pas été écrit pour cette abstraction ; il croit toujours parler à Windows. Tout le travail consiste à
> lui donner un Windows assez convaincant, construit au-dessus de l'abstraction.

### Pourquoi une couche système si mince

La couche système n'offre que le strict nécessaire, et c'est voulu. Certaines plates-formes visées ne créent de
fils que par une API propriétaire, et ne savent pas suspendre un fil depuis un autre. L'interface n'exige donc que
la création, le détachement et l'identifiant d'un fil ; l'émulation de `SuspendThread`, dont le fil de transition
du jeu a besoin (chapitre 4), se construit au-dessus. La pile minimale de tous les fils est de 8 Mo, à cause d'une
seule fonction du générateur de sprites et de ses 426 Ko de variables locales.

## Un Windows de poche

Au-dessus de la couche système, le portage émule ce que le jeu attend de Win32, de DirectInput et du portage Mac.

**Les fils et le temps** : création de fils (y compris suspendus), sémaphores, sections critiques réentrantes,
attentes, horloges. Un détail montre le niveau de fidélité visé : le compteur de performance est rangé mot fort
d'abord, comme le faisait le portage Mac.

**Les fichiers et les chemins.** Le jeu manipule des chemins à la Windows, avec un lecteur, des barres obliques
inversées et un dossier courant. Le portage les traduit, avec un **dossier courant virtuel** (le jeu peut en
changer sans toucher à celui du système) et une casse résolue composant par composant. Le jeu croit être installé
dans `C:\Rayman3\Rayman3.exe` ; son dossier de données correspond au dossier choisi pour les données, et ses
sauvegardes et options au dossier de l'utilisateur.

**La fenêtre et les entrées.** Les messages de fenêtre, l'état des touches, la conversion des touches en
caractères selon la disposition du clavier de l'hôte, et **DirectInput 8** : un clavier, une souris, une manette par
manette de l'hôte, avec plage et zone morte des axes, et la force constante rendue par la vibration. Les touches
sont présentées au jeu dans les codes de DirectInput, ceux qu'il attend.

**Les classes du portage Mac.** Le moteur appelle quelques classes C++ de Zonic : une classe de chaînes, la classe
du jeu Mac (réglages, langue), des fichiers, des tampons en mémoire, le gestionnaire d'affichage. Elles sont
réécrites en C.

**Les bibliothèques.** libpng et libjpeg ne sont pas décompilées : le portage se lie aux vraies, avec deux petits
relais (une fonction disparue de la libpng récente, une structure de la libjpeg dont la taille a changé). En
revanche, `rand` et `srand` sont **celles de la bibliothèque C de CodeWarrior**, un générateur linéaire de graine 1,
réécrit dans le portage : le jeu dépend de la suite exacte de ses tirages, et la bibliothèque C de l'hôte ne doit pas
les fournir.

**Le démarrage.** Le `main` du portage fait ce que faisait la classe du jeu Mac, puis appelle le `WinMain` du jeu.
Le focus de la fenêtre est reporté au jeu, et la fermeture de la fenêtre devient le message de fermeture que la
procédure de fenêtre du jeu attend.

### Fidèle, sauf exprès

L'émulation reproduit les comportements de Windows, y compris quand ils ne servent qu'à ne pas planter : relâcher
un sémaphore nul rend « échec », comme Windows, parce que le jeu le fait à la fermeture. Elle s'écarte de l'original
**à quelques endroits choisis et documentés**. Un exemple : quand un fichier de niveau est introuvable, l'original
attend le CD en boucle sans fin ; le portage affiche un message et s'arrête. Un autre : le jeu ouvre ses niveaux en
lecture et écriture sans jamais y écrire ; le portage se replie en lecture seule, pour des données installées sur un
support protégé.

## Le 64 bits : un catalogue d'erreurs

La passe 64 bits de la vague 15 a corrigé tout ce que le compilateur savait voir. Le reste ne s'est vu qu'en
exécutant, souvent sous AddressSanitizer, et presque toujours en jouant. Les chapitres précédents en ont donné des
exemples ; les voici rangés, parce que ce catalogue vaut pour tout portage d'un code 32 bits de cette époque.

1. **Des pointeurs dans des entiers de 32 bits.** L'IA, les références d'événements sonores, les allocateurs de
   mémoire chaînent des adresses dans des mots de 32 bits. Remède : des types de la taille d'un pointeur
   (`R3_uintptr_t`) et des unions, qui redonnent le même code en 32 bits.
2. **Des tailles écrites en dur.** Une copie de 68 octets (l'ensemble de collision d'un poing, chapitre 7), une
   taille d'élément de sauvegarde de 24 octets qui en fait 48 en natif (le fichier sortait corrompu), une copie de
   116 octets dans une structure qui en fait 128 (le tas était corrompu dès le démarrage). Remède : `sizeof` et
   `offsetof`, avec une assertion qui vérifie en 32 bits que la valeur est bien celle de l'original.
3. **Des vues partielles.** Des structures maison qui ne décrivent que quelques champs et sautent le reste en
   octets inconnus : justes en 32 bits, fausses en 64. Le secteur, la cinématique, le point touché d'une collision,
   les objets d'effets en ont fourni plus d'une dizaine, et le relevé du 10 décembre en signalait encore
   vingt-cinq à revoir. Remède : la vraie structure.
4. **Des globales générées trop petites**, faute de connaître leur taille dans le registre des globales : la table
   des obstacles statiques, définie avec un seul élément au lieu de 76, laissait le deuxième obstacle écraser le
   tableau voisin.
5. **Deux noms pour une adresse.** Dans l'original, deux globales de noms différents partageaient parfois une
   adresse (le premier champ d'une structure, vu comme une variable à part). En natif, ce sont deux variables
   distinctes : les options du jeu étaient copiées depuis une globale de 4 octets au lieu de la structure de
   36 octets.
6. **Des constantes qui changent de taille.** Le matériau « absent » vaut `0xFFFFFFFF` dans les données ; comparé à
   `(pointeur)-1`, qui vaut seize F en 64 bits, il n'était jamais reconnu.
7. **Des alias trompeurs.** Des fonctions au code PowerPC identique étaient servies par une seule
   implémentation, par un alias d'édition de liens ; en natif, elles accèdent à des structures différentes. Treize accesseurs ont été réécrits avec leur vrai type.

Chacune de ces corrections a respecté la règle du chapitre 3 : **l'assembleur PowerPC reste identique**. En 32 bits,
le `sizeof` vaut la constante d'origine, l'union a la taille d'un mot, la vraie structure a les mêmes décalages que
la vue partielle. Le code de référence et le code natif sont le même source.

## Construire

`tools/native/build.sh` construit tout : il génère les globales et les alias, compile `src/` et `port/`, construit
le chargeur et les nuanceurs, et lie. Les dorsaux se choisissent par variables (`R3_SYS`, `R3_HOST`, `R3_RENDER`,
`R3_SOUND`, `R3_VIDEO`).

La construction se fait en `-O2` par défaut, avec les garde-fous d'un code décompilé (chapitre 2) : pas
d'hypothèse sur les types, débordement signé défini, tests de pointeur nul conservés, aucune contraction des
calculs flottants. Mesuré sur l'écran titre : environ dix fois moins de processeur qu'en `-O0`, pour une cadence
inchangée, puisque ce sont les limiteurs du jeu qui la fixent (chapitre 4).

Les réglages propres au portage sont dans un fichier `Rayman3Port.ini` : plein écran, limite d'images par seconde,
résolution, dossier des vidéos PC, choix des films Mac ou PC.

## Les outils du joueur qui débogue

Un portage qui se met au point en jouant a besoin d'instruments. Le journal du projet en a accumulé beaucoup, tous
désactivés par défaut et commandés par des variables d'environnement :

- **aller vite où il faut** : charger directement un niveau (`R3_LEVEL`), téléporter un personnage à une image
  donnée, jouer une partie par un **script d'entrées** (« à 12,5 s, appuyer sur la touche de saut », « à l'image 120,
  taper un texte ») ;
- **suivre l'IA et la caméra** : une ligne à chaque changement de comportement de chaque acteur, la position et
  l'état de personnages choisis à chaque trame, les lectures et écritures de champs par les scripts, les variables
  de conception choisies ;
- **inspecter l'image** : captures PNG à des images données, textures envoyées, dessins proches d'un point de
  l'écran ou du monde, dessins vus depuis une caméra de miroir ;
- **vérifier la mémoire** : le tas des effets contrôlé avant et après chaque étape, et la pile d'appels sur signal
  fatal.

Ces outils vivent dans la colle (`port/glue/`), hors du code de référence, qui n'en sait rien.

## Où en est le jeu natif

À la date de ce brouillon, on a joué les premiers niveaux, de la nouvelle partie à Intro_15 et au-delà, avec les
sauvegardes écrites et relues, le rechargement d'une partie, les films de fin de niveau. Dix niveaux de la suite du
jeu, chargés directement, tournent chacun 35 secondes sans plantage. `docs/portage_natif.md` est clair sur la limite
de ce test : **Rayman y reste immobile**, et le jeu réel (ennemis, mécanismes, cinématiques) n'y est pas couvert.

## Ce qu'il faut retenir

- Rien ne parle au système, sauf un dorsal choisi à la construction ; le jeu, lui, croit parler à Windows.
- Le portage émule Win32, DirectInput, Direct3D 8, usnd et QuickTime au-dessus d'interfaces minces.
- Les erreurs 64 bits viennent de pointeurs dans des entiers, de tailles en dur, de vues partielles, de globales
  mal dimensionnées ou en double, de constantes et d'alias ; chacune se corrige sans changer l'assembleur PowerPC.
- Le portage s'écarte de l'original à quelques endroits choisis, et le dit.

<a id="13-ce-qui-reste-ouvert"></a>

# 13. Ce qui reste ouvert

Un livre sur un projet en cours finit forcément sur une liste. Celle-ci reprend ce que les documents de `docs/`
disent eux-mêmes ne pas savoir, ou ne pas avoir vérifié ; elle ne leur ajoute rien. Elle est rangée par
nature : ce qu'il faut confirmer en jouant, ce qui n'est pas compris, ce qui n'est pas fait, et ce qui viendra
après la stabilité.

## À confirmer en jouant

Le portage a été corrigé en jouant les premiers niveaux. Plusieurs corrections ont été vérifiées contre l'original
sur des instantanés, mais leur effet en jeu reste à observer sur la durée, et `docs/portage_natif.md` les marque
« à confirmer en jouant » :

- l'accroche aux rebords, depuis la correction de l'opérateur d'affectation de l'IA ;
- le compteur de score à chiffres et l'écran de score de fin de niveau ;
- un lum manqué au premier passage de Murfy, qui devrait se reprendre au suivant ;
- la fin d'Intro_10, qui demande de piloter Murfy au bon embranchement de son graphe ;
- les bandes noires et le compteur pendant une cinématique d'Intro_15, signalés une fois, non reproduits depuis ;
- des voix de cinématique trop faibles au loin, signalées une fois, non reproduites ;
- le reflet de l'eau d'Intro_15, limité aux objets marqués pour lui : est-ce aussi le cas dans l'original ?
- la mise en pause du thème musical au passage au menu, à comparer à l'original.

Plus largement, le test des dix niveaux de la suite du jeu laisse Rayman immobile. Les ennemis, les mécanismes et
les cinématiques de la plus grande partie du jeu n'ont pas encore été joués dans le portage.

## Ce qui n'est pas compris

**Dans le code.** Le signe du type `char` sous CodeWarrior, pour les cas que le banc ne couvre pas. Les écarts au
dernier bit entre la bibliothèque mathématique de l'hôte et celle de CodeWarrior (une centaine d'appels à `sin`,
`cos`, `atan2`, `pow`…) : le `docs/decompilation.md` note dès le 4 décembre qu'il faudra décider de la bibliothèque
mathématique pour rester exact d'une plate-forme à l'autre.

**Dans les données.** Le rôle exact de plusieurs champs des banques de sons (des drapeaux, des réels de valeur fixe) ;
la destination de l'aléa des événements sonores (hauteur, volume, ou les deux) ; le déroulé du code-octet des thèmes
à plusieurs parties ; l'ordre gauche-droite de la stéréo sur Mac ; les noms de banques passés par deux procédures
de l'IA. Dans les sauvegardes, les bits qui décrivent les pouvoirs et les événements vus, et la frontière exacte
entre les environnements, déduite d'une table mais non lue dans le code.

**Dans usnd.** La condition exacte de libération d'un sémaphore de sons, et si un nouveau son coupe le précédent
sur un même canal : deux fonctions d'usnd qui n'ont pas été lues en entier.

**Dans le portage Mac.** Le rôle du booléen que reçoit la fonction de lecture des films, qui vit dans la
bibliothèque de Zonic, hors de l'exécutable.

## Ce qui n'est pas fait

**Le chargeur.** Une seule zone de transition à la fois ; la restauration des pointeurs externes se fait sans le test
de plage du déchargement d'origine ; les tailles de la table des types sont reprises du Mac pour les données PC.

**Les données PC.** Réglé le 12 décembre : le jeu se lance sur une installation PC. Les deux archives de textures par
CD sont réunies à la volée en une archive virtuelle (la carte d'éclairage « introuvable » était dedans), les couleurs
sont les mêmes qu'avec les données Mac, et les films Bink remplacent les films Mac absents (`docs/portage_natif.md`,
« Données PC »).

**La mémoire.** Le gros bloc « binaire » de l'original sert peut-être moins avec le chargeur natif : à mesurer avant
d'y toucher. Le surcoût des données en 64 bits n'a pas été mesuré. Le pic de mémoire du pilote Metal à chaque
chargement est inexpliqué.

**Le rendu.** Ne pas écrire la profondeur en mémoire en fin de passe, pour économiser de la bande passante, demande
de savoir si la passe est la dernière de l'image sur sa cible. Pour les machines modestes : rendu interne à
résolution réduite, textures compressées.

**Deux globales pour une adresse** restent en double : celles des micros. Une fonction qui changerait le personnage
d'un micro déréférencerait un pointeur nul.

**Les vidéos.** Vérifier sur le disque d'origine les fichiers mp3 abîmés de la copie utilisée ; construire FFmpeg
sous LGPL pour une distribution.

**Les plates-formes.** La couche système n'a qu'un dorsal POSIX ; Windows et les consoles dont les fils passent par
une API propriétaire sont annoncés dans son en-tête, pas écrits. Le rendu n'a qu'un dorsal réel, Vulkan, éprouvé sous
MoltenVK.

## Après la stabilité : rester fidèle, puis offrir plus

Le code de référence restera fidèle à l'original, bugs compris. Les améliorations se feront **à côté**, derrière des
options, et `docs/bugs_originaux.md` est écrit pour cela : il dit, pour chaque erreur de l'original, ce qui était sans
doute voulu, et rappelle que certaines erreurs sont compensées ailleurs.

Les versions HD de 2012 (PS3 et Xbox 360) ont été étudiées en lecture seule, et rien d'Ubisoft n'entre dans le dépôt :
les documents décrivent en leurs propres mots les formules et l'organisation des données.

- **L'image.** `docs/shaders_hd.md` liste ce qu'un mode « remaster » demanderait au rendu Vulkan : une cible
  intermédiaire où la profondeur se lit, un anticrénelage (SMAA, FXAA ou MSAA, à la place du MLAA des consoles), des
  ombres dynamiques en cascade pour les personnages, le halo lumineux, des particules douces, des corrections d'image,
  le filtrage anisotrope, une résolution interne libre.
- **Les textures et les films.** Les textures HD sont les mêmes sur PS3 et Xbox 360, et les films HD sont en
  1280 × 720.
- **Le son.** Les échantillons HD, de meilleure définition, en option et par substitution (chapitre 10).
- **Les noms.** Les niveaux HD gardent les noms des modèles, des comportements et des états ; reportés sur les
  données Mac, ils servent déjà aux traces de mise au point (chapitre 6).

## Les documents ne disent pas encore tout d'une seule voix

En rassemblant ce livre, quelques points sont apparus où deux sources du projet ne s'accordaient pas, ou où un
en-tête avait vieilli plus vite que la documentation : l'ordre des couleurs des images de 24 bits, le nombre de
programmes de thème, le premier mot de l'en-tête d'un niveau, l'ouverture de `docs/portage_natif.md`, les dorsaux
« null aujourd'hui » de `port/glue/d3d8.c` et de `docs/son_usnd.md`, le nom du mode « en jeu » du moteur dans
`src/main/main.c`. Ils ont été tranchés dans `docs/` le 12 décembre, en revenant aux données ou au code pour chacun ;
c'est là, et non ici, qu'il faut lire la réponse.

## Le mot de la fin

On a commencé ce livre avec un exécutable de 2004 et une question : peut-on le réécrire sans rien perdre ? La réponse
du projet tient en une méthode plus qu'en un résultat. Lire l'assembleur, écrire du C qu'on peut lire, et ne jamais
croire ce C sur parole : le comparer à l'original, au bit près, d'abord sur des entrées tirées au hasard, puis sur des
états pris en jeu, puis sur des états construits, et enfin en jouant. Quand le C fait autre chose que l'original,
c'est le C qui a tort, même quand l'original a l'air d'avoir un bug ; et quand l'original a un bug, on le garde, et on
l'écrit.
