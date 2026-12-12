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
