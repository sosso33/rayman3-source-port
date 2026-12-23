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
