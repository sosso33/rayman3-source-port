<h1 class="part" id="partie-ii">Partie II — Le moteur</h1>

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
