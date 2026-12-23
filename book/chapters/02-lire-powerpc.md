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
