<h1 class="part" id="partie-iv">Partie IV — Le portage, et la suite</h1>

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
