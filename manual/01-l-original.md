# 1. L'original

*[English version](en/01-l-original.md)*

← [Sommaire](README.md) · suivant : [Démarrage et boucle de trame](02-demarrage-et-trame.md)

---

## En bref

*Rayman 3* est sorti d'abord sur PC, sous Windows, en 2003. Quelques mois plus tard, une version pour les Mac à
processeur PowerPC a paru. Elle n'a pas été réécrite : c'est le même moteur d'Ubisoft, recompilé pour un autre
processeur, et posé sur deux couches d'imitation. L'une fait croire au jeu qu'il parle à DirectX 8, la bibliothèque
graphique et d'entrées de Windows ; l'autre, qu'il parle à Windows lui-même. La logique du jeu est donc la même
sur les deux machines ; seuls l'affichage, le son et les entrées passent par ces couches.

Le projet a choisi la version Mac comme base, alors qu'elle est la moins répandue, pour quatre raisons :

* **elle garde les noms** : son programme conserve les noms de plusieurs milliers de fonctions, avec le type de
  leurs paramètres, là où le programme Windows n'en garde presque aucun ;
* **elle décrit ses structures** : pour lire sur un processeur PowerPC des fichiers écrits pour un PC, le portage Mac
  embarque une description, champ par champ, de chaque structure lue sur disque ;
* **elle se vérifie** : le programme Mac tourne en entier dans un émulateur écrit par l'utilisateur, et chacune de
  ses fonctions peut être exécutée seule puis comparée, au bit près, à sa version réécrite en C ;
* **le code produit est portable** : c'est du C ordinaire, sans assembleur, qui compile aussi pour les processeurs
  d'aujourd'hui.

Le prix de ce choix est connu et accepté : la référence de comportement est le couple « programme Mac 1.0.2 et
données Mac », et non le PC. Les niveaux du Mac ont été refabriqués quelques mois après ceux du PC ; les calculs en
virgule flottante suivent les règles du PowerPC. Un écart d'un dernier chiffre avec la version Windows est donc
possible, et assumé.

Le projet ne s'arrête pas à la décompilation. Son second but est un **portage natif** : faire tourner ce code C sur
les machines actuelles, avec une fenêtre, un rendu, un son et des vidéos modernes, chacun derrière une interface
abstraite. Ce n'est pas une recompilation statique : aucun code machine n'est traduit automatiquement, c'est le C de la
décompilation qui est compilé. Il tourne sur les Mac à puce Apple et sur la console PS Vita, à partir des données Mac ou PC du joueur.

Deux autres versions renseignent le projet : la version « HD » parue en 2012 sur PS3 et Xbox 360 (noms en clair,
textures, films et sons de meilleure définition, nuanceurs graphiques), et la version Xbox de 2003 (effets d'image
que le PC et le Mac n'ont pas). **Rien d'elles n'entre dans le dépôt** : elles sont lues en référence, et un outil
peut assembler, à partir des copies que le joueur possède, un dossier de données amélioré, un « pack ».

![Écran-titre de l'original, capturé dans rppc le 2026-12-04](../docs/2026-12-04_titre_rppc.png)

## En détail

### Le PC, puis le Mac

D'après `docs/decompilation.md` (« Pourquoi la version Mac PowerPC plutôt que Windows ») :

* le jeu est sorti d'abord sur PC (Windows, x86, 2003) ;
* la version Mac est un portage de Zonic, édité par Feral, fin 2003 : le même code C du moteur Ubisoft, recompilé
  pour PowerPC avec **CodeWarrior** ;
* deux couches de compatibilité l'entourent : **IndirectX**, qui imite DirectX 8 (sur Mac, elle traduisait vers
  OpenGL, `docs/shaders_hd.md` §2.4), et **Macdoze**, qui imite Win32 ;
* la référence retenue est l'exécutable Mac 1.0.2 avec les données Mac : build de décembre 2003, moteur compilé en
  avril 2004 ; le PC de référence date de février 2003.

Les dates des données confirment l'écart : `fix.lvl` Mac est daté « Tue Dec 9 19:09:49 2003 », celui du PC « Thu Feb
20 15:01:58 2003 » (`docs/decompilation.md`, « Données Mac et PC », mesuré le 2026-12-04).

Le dépôt connaît deux exécutables Mac (`docs/decompilation.md`, « Installation du jeu dans la racine ») :
`Rayman 3`, la version 1.0.2 sans CD (SHA-1 `e37ed046…`), qui est la référence, et `Rayman 3 (1.0 CD)`, celui du
CD. Côté PC, la version GOG extraite par innoextract donne `Rayman3.exe` (SHA-256 `64deefd3…`), consulté en lecture
seule pour les comparaisons (`docs/decompilation.md`, « Environnement »).

### Pourquoi le Mac : les quatre raisons, avec leurs chiffres

`docs/decompilation.md` donne les chiffres suivants :

* **Les noms.** L'exécutable Mac garde environ 6 700 noms de fonctions dans le fragment principal, dont environ
  2 500 du moteur, décorés à la CodeWarrior, donc avec le type des paramètres (exemple cité :
  `fn_p_stEvalTree__FP20HIE_tdstSuperObject_…`). L'exécutable Windows n'en a qu'environ 200, sans types. Les
  signatures du code C et le recalage des arguments du banc en viennent directement. L'outil `tools/tb_names.py` a
  ensuite relu les tables de traceback de CodeWarrior et porté la table des fonctions de 6 240 à 6 754 entrées :
  IDA avait fusionné 514 fonctions avec leur voisine (`docs/decompilation.md`, « Bancs »).
* **Les structures.** Le portage Mac contient des « templates de byte-swap » qui décrivent chaque structure lue sur
  disque : 215 structures, 1 425 champs, extraits dans `include/r3_templates.h` par `tools/templates.py` en
  exécutant le constructeur statique `__sinit__Rayman3ByteSwap_cpp`. Ils sont **indicatifs** : « le code fait foi »
  (`docs/decompilation.md`, « Structures »), et plusieurs écarts ont été relevés pendant la décompilation
  (chapitre 3).
* **La vérification.** Le binaire PowerPC tourne en entier dans rppc, et chaque fonction peut être exécutée seule
  sous Unicorn, avec un processeur émulé fidèle au G4 et une ABI simple (CFM), puis comparée au bit près. Côté
  Windows, il aurait fallu injecter le code dans le jeu sous CrossOver, sans moyen de comparer fonction par
  fonction de façon reproductible.
* **La portabilité.** Le C produit n'a ni assembleur ni dépendance au PowerPC ; les règles de compilation
  (chapitre 12) le rendent exact aussi sur ARM64 et x86-64.

Le plan d'origine, noté dans `NOTES.md` (hors du dépôt) le 2026-10-13 et cité par `docs/decompilation.md`, faisait du Mac un
simple dictionnaire de symboles et de Windows la référence ; le basculement complet vers le Mac date du 2026-12-04.

### Les limites assumées

`docs/decompilation.md` en dresse la liste :

* des écarts de contenu entre les builds Mac et PC restent possibles (chapitre 3 les mesure) ;
* les flottants suivent le PowerPC (simple précision, fusions `fmadds`) et non le x87 du PC : un calcul physique peut
  différer de la version Windows au dernier bit ;
* le code propre au portage Mac (IndirectX, Macdoze, boucle de jeu Mac) n'est pas du moteur : il n'est réécrit en C
  que là où le moteur en dépend. C'est pourquoi le son d'Ubisoft (usnd, en C++) n'est pas décompilé (chapitre 9) et
  pourquoi la colle du portage refait à sa façon ce que faisait la classe `CMacGame` (chapitre 2).

### rppc : faire tourner l'original

`rppc` (« rosetta-ppc ») est un émulateur de l'utilisateur, projet personnel dans un dépôt privé. Il recrée
« Rosetta 1 » sur un Mac Apple Silicon : il lance une application Mac OS X 10.4 ou 10.5 PowerPC comme une
application native (`docs/decompilation.md`, « rppc ») :

* tout le processus PowerPC est émulé (l'application, le dyld PowerPC, libSystem, Carbon, AppKit, QuickTime…), à
  partir d'une racine Mac OS X 10.4.11 copiée d'un iBook ;
* le processeur est Unicorn (QEMU), corrigé pour se comporter comme le G4 (PowerPC 7447A) et vérifié par des tests
  différentiels contre un vrai iBook ;
* les appels au noyau ne sont pas émulés mais convertis vers le noyau macOS de l'hôte (couche « darwin-user », sur le
  modèle du mode linux-user de QEMU) ;
* le serveur de fenêtres et le serveur de polices tournent face à une visionneuse de l'hôte ; OpenGL passe en natif
  par des passerelles.

Le projet s'en sert de trois façons : jouer à l'original (`tools/rsession.py`) ; prendre des instantanés de toute
la mémoire à l'entrée des fonctions déjà réécrites, par un ajout **local** au clone, jamais poussé dans le dépôt de
rppc ; et fournir au banc son processeur, l'Unicorn corrigé construit par `tools/build_unicorn_g4.sh`
(chapitre 12).

Le 2026-12-04, l'environnement est complet : « Rayman 3 1.0.2 tourne dans rppc, avec son et vidéos » — vidéos
d'intro, écran-titre, menu, saisie du nom, premier niveau (`docs/decompilation.md`, « État »). Les trois captures
de `docs/` en datent :

![Premier niveau de l'original dans rppc, 2026-12-04](../docs/2026-12-04_niveau1_rppc.png)

![Film du logo Ubisoft joué par l'original dans rppc, 2026-12-04](../docs/2026-12-04_video_ubisoft_rppc.png)

### L'environnement de travail

Le disque du projet est en exFAT, sans liens symboliques ni permissions Unix. La racine invitée et rppc vivent donc
dans une image APFS, `r3env.sparsebundle`, dont le point de montage est noté `$R3ENV`
(`docs/decompilation.md`, « Environnement »). On y trouve la racine Mac OS X, le clone de rppc, l'installeur et les copies des trois CD, la
version PC extraite et les journaux et instantanés des sessions. Le jeu est installé dans la racine invitée en
lançant l'installeur Vise du CD 1 **dans rppc** ; le CD 2 porte le son, le CD 3 les vidéos
(`docs/decompilation.md`, « Installation du jeu dans la racine »).

### Les autres versions comme références

* **PC (Windows).** Consulté librement, en lecture seule, pour comparer : données (chapitre 3), sons identiques
  (chapitre 9), vidéos Bink de meilleure image (chapitre 7). Le portage se lance aussi directement sur une
  installation PC (chapitre 3).
* **HD (PS3, 2012).** La démo PS3 contient tous les niveaux. Ses fichiers `.dbg` sont une carte typée des
  allocations de chaque niveau ; les noms en clair sont dans ses `.lvl` de mise au point, et ont été reportés sur
  les décalages des données Mac pour les modèles d'IA, comportements, familles, états, animations, secteurs et
  cinématiques (`docs/format_dbg_hd.md`, « En bref »). Ses sons sont à 48 kHz (chapitre 9) ; ses nuanceurs
  renseignent le rendu (chapitre 8).
* **HD (Xbox 360, XBLA).** Même contenu que la PS3, mais copie **intacte**, quand la copie PS3 déchiffrée a ses
  derniers octets abîmés (`docs/hd_xbox360.md`, résumé). Ses sons, au format XMA2, sont aux fréquences du Mac et
  n'apportent pas de qualité en plus (`docs/son_hd_xbox360.md`).

* **Xbox (2003).** Étudiée le 2026-12-14 (`docs/xbox_2003.md`, `docs/xbox_rendu.md`) : niveaux petit-boutistes au
  même schéma que le PC, 177 textures deux fois plus fines que sur PC et Mac (même dessin), 20 films en 640×480, et
  des effets d'image propres (halo, reflets flous, étalonnage par niveau, contours) que le portage reproduit en
  options, désactivées par défaut (chapitre 8). Ses sons n'apportent rien.
* **Better Rayman 3 HD.** Un pack de textures d'amateurs pour la version PC : 2 044 images, source prioritaire des
  textures du profil « remaster » (`docs/plan_ameliorations.md` §1 ; `docs/packs.md`).

Aucune de ces données n'est distribuable ; le dépôt n'en garde que des descriptions et des outils de lecture.
`tools/pack/r3pack.py` assemble un pack dans un dossier du joueur, à partir de ses propres copies, jamais dans le
dépôt (`docs/packs.md` ; chapitre 3).

### Ce que le projet produit

Le projet s'appelle `rayman3-source-port` depuis le 2026-12-23. Ce n'est pas une recompilation statique : aucun
code machine n'est traduit automatiquement (`README.fr.md`). Il contient deux choses distinctes, à ne pas
confondre :

* **le code de référence**, `src/` : un C au comportement équivalent à celui du jeu, fonction par fonction, vérifié
  contre l'exécutable PowerPC. Il reproduit les **bugs de l'original** (commentaire `sic`), recensés dans
  `docs/bugs_originaux.md` ; il ne doit pas en être corrigé, sinon le banc signalerait un écart ;
* **le portage natif**, `port/` plus `src/` compilé en 64 bits : la couche qui remplace IndirectX, Macdoze et usnd,
  et le chargeur qui traduit les données au chargement. Il peut s'écarter de l'original pour des raisons de 64 bits
  ou de confort (sous `#ifdef R3_NATIVE`), mais **sans changer l'assembleur PowerPC** des fonctions de `src/`, ce
  que vérifie `tools/native/asmdiff.py` (chapitre 11).

Le code, les outils, la documentation et la traduction des commentaires ont été en grande partie écrits par une IA
(Claude), sous la direction de l'auteur du projet (`README.fr.md`, « Usage de l'IA ») ; c'est une raison de plus de
donner tant de place à la comparaison automatique avec l'original (chapitre 12). Les commentaires du code sont dans
les deux langues : le français d'abord, puis l'anglais après `EN:`.

## Où ça vit

| | |
|---|---|
| la présentation du projet, l'usage de l'IA | `README.fr.md` |
| le pourquoi du Mac, rppc, l'environnement, l'installation | `docs/decompilation.md` (sections du même nom) ; contexte plus ancien dans `NOTES.md` (hors du dépôt), `../FAQ.md`, `../ANALYSIS.md` (hors du dépôt, non lus pour ce manuel) |
| les structures extraites du portage Mac | `include/r3_templates.h`, `include/r3_templates.json`, `tools/templates.py` |
| la table des fonctions et leurs noms | `build/functions.tsv`, `tools/tb_names.py`, `tools/funcindex.py`, `tools/cw_demangle.py` (noms décorés de CodeWarrior) |
| les sessions de l'original | `tools/rsession.py`, `tools/build_unicorn_g4.sh` ; rppc lui-même hors du dépôt (`$R3ENV/rosetta-ppc`) |
| les versions HD | `docs/format_dbg_hd.md`, `docs/hd_xbox360.md`, `docs/shaders_hd.md`, `docs/son_hd.md`, `docs/son_hd_xbox360.md` ; outils `tools/hd/`, `tools/sound/hx3read.py`, `tools/sound/hxxread.py` |
| la version Xbox de 2003 | `docs/xbox_2003.md`, `docs/xbox_rendu.md` ; outils `tools/xbox/` |
| les packs de données | `docs/packs.md`, `docs/plan_ameliorations.md` §4.1, `tools/pack/r3pack.py` |
| les bugs de l'original | `docs/bugs_originaux.md` |
| les captures de l'original | `docs/2026-12-04_*.png` |

## Ce qui n'est pas établi

* **L'écart réel entre le Mac et le PC n'est pas borné.** Les structures ont la même disposition (une seule
  différence, chapitre 3), mais les niveaux sont refabriqués et les flottants calculés autrement : le projet affirme
  seulement que « des écarts de contenu entre builds restent possibles » (`docs/decompilation.md`).
* **La couche C++ du portage Mac n'est pas décompilée.** L'ordre exact du démarrage dans `CMacGame::Run` n'a pas
  été comparé à celui que suit la colle du portage (commentaire « À FAIRE » de `port/glue/r3_glue.c`) ; le rôle
  du booléen de `CQuickTimeUtilities::PlayMovie` est inconnu (chapitre 7).
* **Le contexte d'avant le 2026-12-04** vit dans des fichiers hors du dépôt qui n'ont pas été lus pour cet
  instantané.
* **Les copies HD sont partielles ou abîmées** côté PS3 ; la Xbox 360 sert de référence propre pour ce qui est
  commun. L'étude de son exécutable n'est pas faite : `docs/hd_xbox360.md` §7 dit qu'il n'a pas été ouvert,
  `docs/plan_ameliorations.md` §1, plus récent, le donne déchiffré hors du dépôt.
