<h1 class="part" id="partie-i">Partie I — Le jeu et la méthode</h1>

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
