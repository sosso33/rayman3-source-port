# 7. Menus 2D, cinématiques et vidéos

*[English version](en/07-menus-cinematiques-videos.md)*

← [Sommaire](README.md) · précédent : [Les personnages](06-les-personnages.md) · suivant : [Le rendu](08-le-rendu.md)

---

## En bref

Trois choses que le joueur regarde sans jouer, et qui passent par trois mécanismes différents.

**Le menu** est dessiné en 2D par-dessus un petit niveau 3D (le « menumap »). Il est fait de pages : un menu
principal, les options, la saisie du nom de la partie, le chargement, les bonus, le récapitulatif de fin de partie,
l'album des photos. Une boucle propre au menu, appelée à chaque trame tant qu'il est ouvert, lit les touches, déplace
la sélection, ouvre les boîtes de confirmation et valide.

**Les cinématiques** sont jouées par le moteur lui-même, dans le niveau : des personnages qui suivent des
animations préparées, une caméra imposée, des répliques et des sous-titres. Pendant qu'elles jouent, des bandes
noires apparaissent en haut et en bas de l'écran et le compteur de score se cache ; ces deux effets dépendent d'un
simple compteur tenu par les scripts.

**Les vidéos** sont de vrais films, joués hors du moteur : les logos au démarrage, l'introduction, et un film à la
sortie de certains niveaux. Sur Mac, ils passaient par QuickTime ; certains sont faits d'une image sans son et d'un
fichier de son par langue. Le portage les décode par FFmpeg sur Mac et par le décodeur de la console sur PS Vita.
Il préfère au film du Mac une version de meilleure image quand le joueur en a une : film de la version HD ou de la
Xbox rangé dans un pack, sinon film de la version PC.

## En détail

### Le menu 2D

Le module M2D et une partie de `src/ai_engine` portent le menu (`src/m2d/`, `src/ai_engine/menu2d.c`) :

* `fn_vManageMenu2D` (0x1bf420, `src/m2d/m2d_manage.c`) est la boucle du menu, appelée à chaque trame tant qu'il
  est ouvert : attente d'une touche à redéfinir, boîtes de confirmation et de message, saisie au clavier dans la
  grille des caractères, retour, raccourcis vers les pages des bonus et de l'environnement, déplacements et
  validation selon le type de la page courante. Elle a été écrite à la vague 9, vérifiée sur cas construits
  (`docs/decompilation.md`). Le fichier est découpé en une aide par bloc logique de l'original, dans l'ordre des
  accès et des appels de l'original ;
* une page affiche un certain nombre de ses lignes à partir d'une première ; une ligne grisée est sautée
  (`src/ai_engine/menu2d.c`) ;
* le menu a des **contextes** : image de fond chargée (photo), récapitulatif de fin de partie (« supposé ») ; un
  clavier de saisie de 10 colonnes sur 5 lignes sert au nom de la photo (`src/m2d/m2d_menu.c`) ;
* le mode **« revisite »** d'un environnement déjà fini a son numéro d'environnement (`src/m2d/m2d.c`, « supposé ») ;
* le **nom de la partie** est saisi dans une grille de 5 cases, alors que le code de sauvegarde en accepte jusqu'à 9
  (`docs/format_sauvegarde.md`).

En natif, la table des pages, `M2D_g_a_stPages`, était une globale trop petite : elle compte 35 pages
(`docs/portage_natif.md`, « Vague 20 »).

**Le menu Mac et le menu PC ne sont pas les mêmes données** : menus en 512 × 384 sur Mac contre 320 × 240 sur PC
(`docs/donnees_jeu.md`). Les textes propres à l'application Mac viennent de sa ressource `STR#` 1004, générée par
`tools/native/gen_macstr.py`, au lieu de textes anglais supposés ; la profondeur de couleur s'affiche « Low » /
« High » comme dans l'original (`git log`, commit `05406c3`). Les textes du jeu sont en Windows-1252 dans `fix.lvl`
sur les deux versions, sans conversion (`docs/donnees_jeu.md`).

**Ce que le menu dessine.** Un relevé de 600 images du menumap (`docs/portage_natif.md`, « Couche du portage »,
Rendu) : environ 200 dessins 2D par image (sommets déjà transformés, diffuse, un jeu de coordonnées), des listes et
bandes de triangles, une seule lumière directionnelle, un brouillard linéaire par sommet, et ni cible de rendu
texture, ni palette. Comparé aux captures rppc en 1024 × 768 : écran-titre et menu principal rendus avec un écart
moyen de 4,8 et 2,6 sur 255 (même section).

**Sur écran large.** Le jeu élargit de lui-même la vue 3D, mais place la 2D et les objets superposés en proportion
de l'écran : en 16:9, menus, logo et compteur étaient étirés de 33 %. Les menus mêlent 2D et objets 3D dans le même
espace ; corriger la 2D seule les déréglait. Le portage resserre donc ensemble tout ce qui est dessiné pendant la
passe des objets superposés : la composition 4:3 reste intacte au centre, avec des bandes noires derrière les
menus, et les fondus comme les bandes de cinéma gardent toute la largeur. `Stretch2D=1` rend l'étirement d'origine
(`docs/portage_natif.md`, « Écran large » et « Passes d'effets », 2D recadrée).

**Le menu Menu_00** fait danser des Ptizêtres au tempo de la musique. La danse suit les **marqueurs musicaux** du
thème ; sans eux, elle allait environ huit fois trop vite (1 634 °/s mesurés contre environ 195 attendus). Corrigé le
2026-12-11 : 3 731 ms de période médiane, soit environ 193 °/s (`docs/portage_natif.md`, « Ptizêtres danseurs trop
rapides » ; chapitre 9).

**Un bug de l'original dans le menu** (`docs/bugs_originaux.md` §1) : sur la page de chargement, Entrée demande la
confirmation même quand la liste des sauvegardes est vide ; après « oui », le jeu charge un nom de niveau vide si
aucune sauvegarde n'a été écrite ni lue dans la session. L'original attend alors le CD sans fin ; le natif s'arrête
avec un message (chapitre 2).

**Le code de fin de partie.** Les fonctions de chiffrement de `src/ai_engine/menu.c` ne servent pas au fichier de
sauvegarde : elles fabriquent le **code de fin de partie** affiché au joueur, à partir des scores, du nombre de cages
et d'une clé de l'en-tête de sauvegarde (`docs/format_sauvegarde.md`).

### Les textes

Les modules TXT (chaînes numérotées et affichage direct), FON (polices et textes localisés) et TFMT (lecture du
format des textes) sont dans `src/txt/`, `src/fon/`, `src/tfmt/`. L'audit des bugs de l'original a trouvé dans TFMT
une condition inversée du C prise pour un bug (`TFMT_pszReadNextChar`, corrigée : `docs/decompilation.md`,
2026-12-08).

### Les cinématiques

Le module CINE (`src/cine/`) tient la liste des cinématiques, les sons de début et de fin de leurs acteurs (quatre
canaux, « supposés : voix, bruitage, ambiance, musique ») et la fin de lecture. `fn_vLaunchEngineCinematics` a été
écrite à la vague 8 ; l'arrêt (`src/ai_engine/cine_v7.c`) remet chaque acteur dans son état de fin, avec
comportements et sons de fin. `CINE_fn_bIsCinePlaying` avait été mal traduite (fin de fonction prise pour du code
mort), corrigée sur captures (`docs/decompilation.md`, 2026-12-04).

La version HD nomme les 91 cinématiques ; le Mac tronque leur nom à 31 caractères (`docs/format_dbg_hd.md`).

**L'ouverture d'Intro_15** (`docs/portage_natif.md`, « Cinématique d'ouverture d'Intro_15 muette ») enchaîne
`cine_intro15_01a` à `01d`, lancées par un perso lanceur. La dernière n'a pas de canal caméra : la caméra y est forcée
par l'IA (le directeur et Murfy). Trois écarts natifs l'ont d'abord rendue muette (cible des événements lue avec une
vue 32 bits, objet du canal des lèvres tronqué, moitié haute d'un pointeur effacée à l'arrêt), puis l'inversion des
types sonores de `fn_vPlayEvent` l'a laissée figée sur Murfy (chapitre 6).

**Les bandes noires et le compteur** (même document, « Bandes noires et compteur pendant les cinématiques ») : les
deux dépendent de la variable de conception 190 du perso `ODA_Director`. Chaque lanceur de cinématique y ajoute 1
au départ et retire 1 à la fin ; l'aide de Murfy, des démonstrations, les « super-animations » d'attente de Rayman
et les effets de caméra du directeur font de même. Une macro du directeur, appelée dans ses règles 2 à 4, lance la
procédure 565 et cache le compteur à chiffres tant que le compteur vaut plus que 0 ; au retour à 0, elle lance 566
et le remontre. Un cas signalé (une cinématique sans bandes et avec le compteur) **n'a pas été reproduit** :
compteur équilibré et bandes présentes. Les bandes et les voix de cinématique au loin sont confirmées en jouant le
2026-12-13 (même document, « Parties jouées »).

**Le son des cinématiques** : le panoramique est coupé et rétabli par les cinématiques (`docs/son_usnd.md`,
« Comportements à préserver ») ; le seul micro est celui de la caméra, qui suit la caméra de cinématique. Les
répliques de Murfy ne sont jamais atténuées par la distance, faute du drapeau de volume 3D (chapitre 9).

### Les vidéos : ce que demande le jeu

D'après `docs/portage_natif.md` (« Vidéos », 2026-12-11) et `src/vid/vid_play_v14.c` :

* `VIDSPE_fn_vPlayVideoNow`, code du portage Mac, cherche pour « Videos/<nom> » un `<nom>_<langue + 1>.smil`, puis
  `<nom>.mov`, puis `<nom>.mp4`, et appelle `CQuickTimeUtilities::PlayMovie`, qui rend la main à la fin du film ou sur
  un appui. La fonction manipule des `std::wstring` de la bibliothèque de CodeWarrior : elle est **native seulement**,
  le banc ne peut pas la raccorder ;
* au démarrage : `Ubi.bik` (→ `UBI.mp4`), `feral.mov`, `zonic.mov` ; en fin de niveau, le film retenu par
  `VID_fn_vNextVideoToPlay` ;
* **en jeu** : la procédure d'IA « VideoPlayNow » (`VID_fn_vPlayVideoNow`) est **vide dans cette version**. Un film ne
  passe qu'à la sortie d'un niveau (`VID_fn_vPlayVideoIfAskedAfterLevel`, dans `fn_vDesInitLevelLoop`) ;
* ce qui passe à l'écran-titre laissé inactif est une **vidéo**, pas une démo du moteur ; le système de démos est du
  code mort dans la version livrée (`docs/couverture_captures.md`, « Démos enregistrées »).

### Les données des films

| source | films | image | son |
|---|---|---|---|
| Mac `.mov`/`.mp4` | intro, trailer, ubi, petits films | MPEG-4 part 2 320×240 (zonic : Sorenson 1), feral.mov 1024×576 | AAC ou PCM dans le fichier |
| Mac `.smil` | menu10/20/30, fact22, kna60, outro, swamp51 | `data/<nom>.mov` sans son | `data/<nom>_<langue + 1>.mp3` |
| PC `.bik` | les 20 films (feral et zonic n'existent que sur Mac) | Bink 320×400 : image 4:3 de 320×300 au centre, meilleure que le Mac | Bink audio : 1 piste, ou 5 pour les films parlés (une par langue ; `docs/donnees_jeu.md`) |
| HD `.bik` | 11 des 20 films | Bink 1280×720 | 5 pistes, dans l'ordre du PC |
| Xbox 2003 `.xmv` | les 20 films | WMV2 640×480 | PCM 16 bits 44,1 kHz, 5 pistes de langue pour 7 films |

(`docs/portage_natif.md`, « Vidéos » et « Le jeu sur Vita » ; `docs/xbox_2003.md` §4.) Les montages diffèrent :
l'introduction dure 165,8 s sur PC et Mac, 158,4 s sur Xbox, 156,7 s en HD ; un film se prend donc entier, image et
son, d'une seule source (`docs/packs.md`, « Films »). La piste k d'un `.bik` est la langue k + 1 des `.smil` Mac,
vérifié par corrélation des enveloppes sur kna60 : 0,997 sur la diagonale, au plus 0,86 ailleurs.

**État de la copie.** Dans la copie Mac de `r3env`, les mp3 de menu10, menu20 et menu30 (toutes langues) ont leurs
256 premiers Ko illisibles ; intro.mov a un macrobloc abîmé, sans conséquence visible. « À vérifier sur le disque
d'origine » (même section).

La version HD a 12 vidéos Bink en 1280 × 720, identiques entre PS3 et Xbox à des fins de fichier abîmées près côté
PS3 (`docs/hd_xbox360.md` §4).

### Les vidéos : le lecteur du portage

Le portage suit sa règle (chapitre 11) : une interface et des dorsals (`port/video/r3_video.h`) :

* le **décodeur** ouvre un film et, facultativement, un fichier de son séparé (SMIL Mac) et choisit une piste (Bink
  PC) ; les images sortent en B8G8R8A8 datées, le son en 16 bits entrelacés ;
* dorsals : `ffmpeg` (libavformat, libavcodec, libswscale, libswresample), `avplayer` (PS Vita) et `null` (films
  sautés) ;
* le **lecteur commun** (`port/video/common/r3_movie.c`) lit le `.smil`, puis cherche un film de même nom, dans cet
  ordre : le dossier des films (`FilmsDir` de `Rayman3Port.ini`, `R3_VIDEO_FILMS_DIR`, ou `films` dans les données,
  que remplit un pack), en `.mp4`, `.bik` puis `.xmv` ; un `.bik` du dossier des vidéos PC (`PCVideosDir`, ou
  `R3_VIDEO_PC_DIR`) ; enfin le film du Mac. `VideoSource=mac` garde les films Mac. Avec une installation PC, où le
  film Mac n'existe pas, le `.bik` de même nom en tient lieu, et Feral et Zonic, propres au Mac, sont sautés
  (`docs/portage_natif.md`, « Données PC »). Il affiche au centre, à la forme du film, avec des bandes noires, et
  règle l'horloge sur le son joué (images en retard sautées) ;
* **tous les films s'interrompent**, comme dans l'original. Le booléen de `PlayMovie` (faux pour Ubi et feral, vrai
  pour zonic) n'a **pas de rôle connu** (ZonicLib, hors de l'exécutable) et n'est pas lu ; l'interruption n'est prise
  qu'après le relâchement de toutes les touches ;
* **le son** des films passe par des flux PCM ajoutés à la couche de son : sous SDL3, un flux par film, lié à un
  périphérique logique propre aux vidéos, ouvert même avant l'initialisation du son (films du démarrage), parce que le
  périphérique du mixage du jeu refuse tout autre flux ;
* **le volume** des films est le réglage « bruitages » du jeu, rangé multiplié par 206 et converti par la table de
  décibels du son du jeu (90/127 par défaut = −3 dB) ;
* **fenêtre en arrière-plan** : film en pause, son compris ; le clic qui rend le focus ne passe pas le film.

**Vérifié** (même section) : hors écran, les trois films du démarrage (Mac et PC), intro.bik, menu10 en SMIL (langue
2), puis reprise du menu ; et le 2026-12-11 dans Wood_10, son du jeu en marche, avec `R3_VIDEO_NOW=Video5`
(menu30.bik) : le jeu met lui-même son thème en pause puis l'arrête avant le film, le film s'interrompt au clavier
(597 images en 24,4 s), le niveau se recharge et son thème repart.

Le film d'introduction d'une nouvelle partie est confirmé en jouant le 2026-12-13 (même document, « Parties
jouées »).

**Sur PS Vita** (`docs/portage_natif.md`, « Le jeu sur Vita » ; `docs/pack_vita.md`), les films sont convertis
d'avance par `tools/video/convert_films.sh` : H.264 Baseline, seule forme que le décodeur de la console accepte
ici, et son Ogg Vorbis à part, un fichier par langue. Le GPU lit l'image du décodeur sur place, sans recopie : la
conversion par le processeur causait des saccades. Le pack Vita réunit 22 films : 11 de la HD, 9 de la Xbox et les
deux logos propres au Mac.

**Licence.** Le FFmpeg de Homebrew est construit en GPL ; pour une distribution, il faudrait un FFmpeg en LGPL avec
les seuls décodeurs utiles (mpeg4, svq1, aac, mp3, pcm, bink, binkaudio) (même section).

## Où ça vit

| | |
|---|---|
| le menu | `src/m2d/` (`m2d_manage.c`, `m2d_pages.c`, `m2d_display.c`, `m2d_menu.c`, `m2d_score.c`), `src/ai_engine/menu2d.c`, `menu2d_anim.c`, `menu.c` |
| les textes | `src/txt/`, `src/fon/`, `src/tfmt/` ; textes de l'application Mac : `port/mac_str1004.h`, `tools/native/gen_macstr.py` |
| les cinématiques | `src/cine/`, `src/ai_engine/cine_v7.c`, `src/ai_interp/cam_cine.c` |
| les vidéos côté jeu | `src/vid/` (`vid.c`, `vid_play_v14.c`) |
| les vidéos côté portage | `port/video/r3_video.h`, `port/video/common/r3_movie.c`, `port/video/ffmpeg/`, `port/video/avplayer/`, `port/video/null/`, `port/cpp_files.c` (`CFile`, `PlayMovie`) |
| la conversion et les packs de films | `tools/video/convert_films.sh`, `tools/pack/r3pack.py` |
| la 2D sur écran large | `port/glue/d3d8.c` (`R3_vFix2DBegin`), `src/main/main.c` |
| les traces | `R3_TRACE_HUD`, `R3_DEBUG_BIT` (`port/glue/r3_hudtrace.c`) ; `R3_TRACE_VIDEO`, `R3_NO_VIDEO`, `R3_VIDEO_OVERRIDE`, `R3_VIDEO_CAPTURE`, `R3_VIDEO_NOW` |
| les constats | `docs/portage_natif.md` (« Vidéos », « Premières parties jouées », « Écran large », « Données PC », « Le jeu sur Vita »), `docs/xbox_2003.md` §4, `docs/packs.md`, `docs/donnees_jeu.md`, `docs/couverture_captures.md` |

## Ce qui n'est pas établi

* **Le rôle du booléen de `CQuickTimeUtilities::PlayMovie`** est inconnu ; il n'est pas lu.
* **Les mp3 abîmés** de menu10, menu20 et menu30 sont « à vérifier sur le disque d'origine ».
* **Le thème mis en pause au passage au menu** est « à confirmer sur l'original » (`docs/portage_natif.md`, musique de
  l'écran-titre).
* **Les bandes et le compteur** : elles sont confirmées en jouant, mais rien ne dit si le cas signalé d'abord était
  dû à une version antérieure aux corrections de l'IA.
* **Pas encore essayés en natif** : l'album photo, et les films de fin de niveau dans leur enchaînement réel
  (`docs/portage_natif.md`, « Parties jouées »).
* **Les images de menu et de chargement des autres versions** (titre HD, écrans de chargement en 16:9, touches de
  manette) : le jeu ne lit pas encore `remplacements/vignette`, et la découpe des images HD reste à vérifier
  (`docs/pack_vita.md`, « Plus tard »).
* **Les pages rares du menu** (photo et album, bonus, fin de partie, options de commandes et de qualité des textures,
  effacer et écraser une sauvegarde) n'ont été capturées que partiellement ou pas du tout (`docs/plan_capture.md`,
  étapes M05, M06, M07, M19) ; certaines sont « établi », d'autres « supposé ».
* **Le fond 3D de l'écran-titre** est rendu plus sombre que la référence, et selon les lancements le jeu ne le dessine
  pas (déroulement non déterministe, hors rendu) ; constaté le 2026-12-10, non repris depuis dans les sources lues
  (`docs/portage_natif.md`, Rendu).
