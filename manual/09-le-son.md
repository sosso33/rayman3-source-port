# 9. Le son

*[English version](en/09-le-son.md)*

← [Sommaire](README.md) · précédent : [Le rendu](08-le-rendu.md) · suivant : [Entrées, options et fenêtre](10-entrees-options-fenetre.md)

---

## En bref

Le son de *Rayman 3* est confié à un moteur d'Ubisoft à part, **usnd**, écrit en C++. Le jeu lui parle par une
interface en C et par quelques méthodes de ses classes. Le projet a décidé de **ne pas décompiler usnd** : on garde son
interface telle que le jeu la voit, et on met derrière une bibliothèque audio moderne.

Le jeu ne demande jamais « joue tel fichier ». Il envoie des **événements** : un pas de Rayman sur de l'herbe, une
réplique de Murfy, le thème musical d'un niveau. Les **banques** de son de chaque niveau disent ce que chaque
événement fait : jouer un son, en tirer un au hasard parmi plusieurs, choisir selon le matériau du sol, lancer un
thème. Les sons eux-mêmes sont dans deux gros fichiers à part, l'un en clair, l'autre compressé par un codec maison.

La **musique** est la partie la plus surprenante : chaque thème est un petit **programme** compilé pour une machine
virtuelle d'usnd, qui choisit la partie suivante, enchaîne sans trou ou fond d'un thème à l'autre, et émet des
marqueurs de tempo. Le jeu écoute ces marqueurs : des personnages dansent dessus.

Le portage a écrit un dorsal **SDL3** : un mixeur logiciel, un décodeur identique au bit près à celui de l'original,
la machine des thèmes, le son en 3D, les marqueurs. Il a dû retrouver des comportements que le jeu attend sans les
dire : la logique de l'IA attend la fin de certains sons, et une réplique ou une cinématique peuvent rester bloquées si
le son ne « finit » pas comme dans usnd. Le même dorsal sert sur la PS Vita.

Les fichiers de son sont **identiques octet pour octet** sur Mac et sur PC. La version HD sur PS3 a les mêmes sons
enregistrés à une meilleure définition ; ils pourraient servir plus tard, en option.

## En détail

### L'architecture

`docs/son_usnd.md` (« Architecture ») :

```
src/ (jeu, dont src/snd/snd.c : la partie de l'interface SND déjà écrite en C)
  │  53 fonctions non écrites : SND_fn_…, méthodes C++, modificateurs de volume
  ▼
port/glue/snd.c         côté jeu : types d'acteurs, acteurs, canaux, poignées, sémaphores,
  │                     lignes de volume, jingles, thème, micros
  ▼
port/sound/r3_sound.h   couche de son abstraite : banques, événements, bus en dB, voix, 3D,
  │                     auditeurs, marqueurs
  ▼
port/sound/<R3_SOUND>/  dorsal : sdl3 (défaut de la construction) ou null (silence, état tenu)
```

Hors d'un dorsal, aucun code n'appelle une API audio. Le contrat de `r3_sound.h` : toutes les fonctions sont appelées
par le fil du jeu ; les volumes sont en décibels (0 plein volume, −100 silence) ; les positions en mètres, Z vers le
haut ; un dorsal peut ignorer ce qu'il ne sait pas faire, mais doit garder l'état des voix cohérent, parce que le jeu
attend la fin des sons (en-tête du fichier).

### Le modèle d'usnd tel que le jeu le voit

`docs/son_usnd.md` (« Le modèle d'usnd ») :

| objet d'usnd | rôle |
|---|---|
| `CLinkTypeActorCont` | singleton : arbre des types d'acteurs |
| `CLinkTypeActor` | type d'objet sonore (bruitages, voix, musique, ambiance, menu), avec une ligne de volume et 15 rappels |
| `CLinkActor` | un acteur par objet sonore (le super-objet, ou −1 pour « sans objet ») |
| `CExtraEventActor` | canal d'un acteur, clé (objet du canal, type d'événement) ; porte des sons en cours |
| `CEventResData` | l'événement ; le jeu le désigne par un pointeur rendu par `SND_fn_pstGetBlockEventFromId` |
| `CSoundSemaphore` | au plus N sons simultanés |
| modificateurs de volume | volume 0 à 127, converti en dB par la table `SND_g_a_xIntToDecibel` |
| `Jingle` | pendant qu'il joue, sa ligne est réduite de moitié |
| micros | auditeurs, avec 17 rappels du jeu |

Les **poignées** viennent d'un compteur qui commence à 2. Une requête rend la poignée d'un son lancé, 1 pour un
événement d'arrêt exécuté, −2 si rien n'a été fait. États d'une poignée : 0 en cours, 2 arrêté, 3 type ou acteur
inconnu. Types d'événement lus par le jeu : 0, 2, 3, 4, 6 jouer ; 1 arrêter ; 5 tout arrêter ; 7 et plus sans effet
(même section).

Le mot à +0x24 de `CExtraEventActor`, nommé `lPaused` « supposé » dans `src/snd/snd.h`, est en fait le **type de
l'événement** du canal : `SND_fn_s32GetSoundHandleState` ne regarde donc que les canaux de type 0 (même section).

Dans le sens inverse, usnd appelle le jeu : 15 rappels par objet sonore (position et vitesse en 16.16, matériau du sol
pour le choix du bruit de pas, audibilité, atténuation propre à l'objet…) et 17 par micro (« Sens inverse »).

### Les comportements à préserver

`docs/son_usnd.md` (« Comportements à préserver ») :

1. **la fin des sons est attendue par la logique** : l'IA, les sémaphores et les jingles attendent qu'un son finisse ;
   seuls comptent les canaux de type 0 ; une pause ne fait pas finir le son ;
2. **sons synchronisés aux animations**, un son par (objet du canal, type d'événement) ; le commutateur 1 choisit le
   matériau du sol ;
3. **lignes de volume** de 0 à 127, musique réduite de moitié pendant un jingle ;
4. **pauses imbriquées** (menu, perte du focus) et **arrêt général** au changement de niveau ;
5. **thème musical** mis de côté puis relancé (procédures 752 et 753), oublié au déchargement d'une banque ;
6. **3D** : position et vitesse par les rappels, objet inaudible hors des secteurs en interaction sonore,
   atténuation de 8 à 64 par défaut, panoramique coupé et rétabli par les cinématiques ;
7. **lèvres** par les phonèmes ; sons de menu sans objet ;
8. **comportements vides du portage Mac**, gardés vides : Doppler, stéréo, fondu de la musique, volume d'un événement.

**Le dorsal silencieux.** Règle retenue : une voix est « en cours » jusqu'à la mise à jour suivante du dorsal, appelée
au début de `fn_vEngine`. « En cours jusqu'à l'arrêt » bloquerait l'IA et les cinématiques ; « durée nulle » ferait
échouer un test fait dans la même image que la requête (« Dorsal null : choix »).

### Les banques

`docs/son_banques.md`, étude du 2026-12-10, prouvée par le lecteur de référence `tools/sound/hxread.py` sur toutes les
banques :

| fichier | contenu |
|---|---|
| `<NIVEAU>.HXC` (60) | banque : événements, descriptions de sons, aléatoires, commutateurs, programmes |
| `<NIVEAU>.BNH` (60) | manifeste texte, inutile au jeu |
| `TRANS/SWAMP_60.HXC`, `TRANS/SWAMP_83.HXC` | banques de transition |
| `Data.hst` (510 Mo) | 5 696 RIFF « WAVE » Ubi ADPCM mis bout à bout, lus en flux |
| `Data.hos` (41,7 Mo) | 1 817 RIFF PCM 16 bits, chargés en mémoire |
| `drivers/themeprog.hxc` | gestionnaire de thème |
| `drivers/themeprog.hxb` | même chose en version « éditeur » : **source** du script et listing compilé |

* le conteneur `.hxc` : objets sérialisés à la suite, puis un index en fin de fichier ; tout est petit-boutiste. 61 613
  objets dans 63 banques, tous découpés et tous leurs liens résolus ; 98,7 % compris champ par champ (§ résumé) ;
* les 7 513 sons distincts se décodent, soit 8,4 h de son ;
* événements : deux types seulement dans les données, « jouer » (9 969) et « arrêter » (706) ;
* les banques de famille et d'acteur des anciennes versions ont été fondues dans la banque du niveau : un nom
  introuvable doit être ignoré en silence ; un événement de niveau peut exister aussi dans `FIXE` (493 cas, mêmes
  octets) : l'identifiant est global (§1) ;
* **Mac et PC** : les 122 fichiers `.hxc`, `.bnh`, `Data.hst` et `Data.hos` présents des deux côtés sont identiques
  octet pour octet, ainsi que `drivers/themeprog.hxc` ; seul `themeprog.hxb` n'existe que sur Mac, et le jeu PC
  fonctionne sans lui (« Mac et PC : mêmes fichiers », vérifié le 2026-12-10).

### Le codec Ubi ADPCM

Un G.721 modifié (classe `TAdpcm` d'usnd), relu dans le fragment Mac (`GetDataSample__6TAdpcm` 0x20e680,
`Decoder__6TAdpcm` 0x20f900, `unpack_input_mac` 0x210220, `my_g721_dec_mac_nonASM` 0x210370) puis exécuté par émulation.
Le décodeur du projet (`tools/sound/ubiadpcm.c`) est **identique bit à bit** au code d'origine émulé, et retrouve
l'état du codeur rangé dans 99,5 % des en-têtes de trame (`docs/son_banques.md` §3.2). Le décodeur en flux du dorsal est
identique à `ubiadpcm.c` sur les 5 696 sons de `Data.hst`, lus par morceaux (§6.1 bis).

Particularités de l'original (§7, reportées dans `docs/bugs_originaux.md`) : une borne du coefficient a1 n'agit jamais ;
les 2 à 4 derniers codes d'un son peuvent être lus au-delà de la sous-trame ; le premier échantillon de chaque canal est
remplacé par un mot d'en-tête (0 en pratique) ; sur Mac, l'ordre de chaque paire d'échantillons est inversé en mémoire,
« sauf traitement en aval, qui n'a pas été suivi ».

### Les thèmes musicaux

Un thème est un `CProgramResData` : un en-tête, du **byte-code** pour une petite machine virtuelle d'usnd, et une table
de chaînes. Une instruction est un opcode sur 16 bits suivi d'opérandes typés ; un opérande « uuid littéral » désigne
une ressource, et c'est ainsi qu'un thème désigne ses parties. Une quarantaine d'opcodes ; le listing de
`themeprog.hxb` donne leurs noms (`docs/son_banques.md` §4.3).

**Le gestionnaire de thème** (`drivers/themeprog.hxc`, source d'environ 300 lignes en clair dans `themeprog.hxb`) : un
acteur `Themeactor` porte deux variables, le programme gestionnaire et `sMarker`. Un thème joué s'annonce au
gestionnaire, qui lui demande sa partie suivante (`GetNextPart`, avec un type de transition : fondu ou fin de partie),
son volume et sa durée de fondu ; il joue la partie et enchaîne la suivante sans trou ; pour changer de thème en mode
fondu, une minuterie de 100 ms baisse le volume par paliers ; `OnStop` joue la partie de sortie (`GetOutroPart`) si elle
existe ; un marqueur rencontré écrit son nom dans `sMarker`.

Il y a 804 programmes : 803 thèmes de niveau, répartis dans 59 banques (264 thèmes distincts, recopiés dans chaque
banque qui les emploie), et le gestionnaire. La plupart des thèmes sortent d'un même modèle : 809 octets pour 1
ou 2 parties, puis 148 de plus par partie (3 029 octets pour 17 parties) ; d'un programme à l'autre de même taille,
seuls changent les uuid des parties et un octet de paramètre, « sans doute le type de transition ». 664 programmes
suivent ce modèle, 97 une variante de 661 octets à une partie, et 42 sont écrits à la main, de 3 à 18 Ko (Intro_10
à Intro_20, Sk8, Menu_00, Staff, Tower_40) ; la machine du portage les exécute tous tels quels (§4.3, recompté le
2026-12-12).

**Dans le dorsal SDL3** (§4.3 et en-tête de `r3_sound_sdl3.c`) : `GetNextPart` est exécuté par
`port/sound/common/r3snd_theme.c` ; un seul thème est audible ; un thème demandé pendant qu'un autre joue attend, muet mais
« en cours » pour le jeu ; fondu ou relève selon la transition. La **partie de sortie** est faite depuis le 2026-12-11 :
`GetOutroPart` est vide dans 795 thèmes, et 8 (Ship_Map, Swamp_60) créent une sortie ; vérifié par `sndtest` sur
Swamp_60 (silence 7,1 s après l'arrêt).

Trois cas tirés du jeu (`docs/portage_natif.md`, « Premières parties jouées » et « Thème du début de niveau joué deux
fois ») :

* au début d'un niveau, le thème est demandé deux fois dans la même image ; sans gestionnaire, deux musiques se
  superposaient ;
* au début d'Intro_10, le même thème est demandé par le moteur puis, 0,04 s plus tard, par l'IA : son ouverture
  s'entendait deux fois. Le gestionnaire d'usnd n'a pas de cas « même thème », et « dans l'original, rien ne garantit
  donc une seule ouverture ». Le portage s'en écarte exprès : un thème redemandé sur le même canal moins de 2 s après
  son départ garde l'instance qui joue ; plus tard, il repart comme dans l'original ;
* un thème d'Intro_20, présent sous la forme de deux programmes, contient une partie de 10 échantillons. Le mixeur finissait le thème quand une partie se terminait
  avant que le fil du jeu ait préparé la suivante ; il rend maintenant du silence le temps d'une image. Sur les 799
  programmes de thème relevés alors (803 recomptés depuis), ce sont les deux seuls à partie aussi courte.

### Les marqueurs

* **Musicaux.** Un emplacement de marqueur fait 40 octets dans les données : un nom de 32 octets, un pointeur vers un
  tampon, une taille. `CMusicMarkerNotifTarget::fv_vVarChanged` (0x1e6ab0) remplit chaque emplacement dont le nom est
  un préfixe du marqueur (sans casse), et le dernier reçoit toujours le dernier marqueur. En natif (2026-12-11), le
  dorsal rend chaque repère de la partie audible, la colle réécrit cette fonction, et le chargeur copie le nom de
  l'emplacement comme une chaîne. Exemple de Menu_00 : emplacements « MBack », « MFore » et un dernier sans nom
  (`docs/son_usnd.md`, « Marqueurs »). C'est ce qui a ralenti les Ptizêtres à leur vrai tempo (chapitre 7).
* **Phonèmes.** Les lettres des voix servent à la synchronisation des lèvres (chapitre 6).

### Le dorsal SDL3

En-tête de `port/sound/sdl3/r3_sound_sdl3.c` et `docs/son_banques.md` §6.1 bis :

* sortie : un flux SDL d'un périphérique, flottants 32 bits stéréo à 44,1 kHz, rempli dans le fil audio de SDL ;
* une voix = un décodeur en flux (PCM ou Ubi ADPCM) sur les octets compressés gardés en mémoire ;
* rééchantillonnage linéaire depuis 11 025, 22 050 ou 44 100 Hz, avec le facteur de lecture (aléa de l'événement ×
  coefficient de l'objet) ;
* gain = son × bus × 3D (atténuation linéaire entre les distances de l'objet, balance d'après la direction vue de
  l'auditeur le plus proche) ; arrêt immédiat fondu en 256 échantillons, arrêt doux en 0,5 s ;
* boucles sans trou ; aucune entrée-sortie ni allocation dans le rappel audio ;
* partie commune (`port/sound/common/` : banques, décodeurs, résolution des événements, thèmes) en C standard
  seulement, réutilisable par un autre dorsal.

**Sur la PS Vita**, c'est le même fichier : `tools/native/build_sdl3_vita.sh` construit la SDL3 officielle réduite au
son, et les fichiers passent par la couche système du portage (`docs/portage_natif.md`, « Le jeu sur Vita »). Son coût y a
été mesuré : 1,59 ms par image au banc Wood_10, surtout parce que le dorsal effaçait à chaque image jusqu'à 1 Mo de
données de voix finies. Une fois cet effacement limité au nécessaire, le son coûte 0,37 ms, et le reste du moteur a
gagné aussi, son cache n'étant plus vidé (même document, « Fil de rendu », test17 et test18).

La **langue des voix** est réglée par la colle d'après le code de langue du portage Mac (01 fr, 02 de, 03 it, 06 es,
sinon en) (`docs/portage_natif.md`, « Son SDL3 branché »).

### La 3D

Le son 3D est **actif par défaut** dans le dorsal SDL3 : sans lui, tous les sons positionnés jouaient à plein volume
partout (`docs/portage_natif.md`). Trois écarts ont ensuite été corrigés (même document, « Voix de cinématique muettes
au loin ») :

* `CWavResObj::f_vSet2DParams` (0x26cd30, même test sur PC) n'applique le volume 3D qu'aux sons à drapeau 8 et le
  panoramique qu'à ceux à drapeau 0x10 : les répliques des voix (drapeaux 0x16 ou 0x6) ne sont **jamais atténuées** ;
  le dorsal les coupait au-delà de 64 m ;
* l'atténuation propre à l'objet (rappel 13) était ignorée ;
* l'audibilité se teste sur tous les micros (rappel 12, 0x1e5b30).

Les voix de cinématique au loin ont été **confirmées en jouant** le 2026-12-13 (même document, « Parties jouées »).

Un seul micro en pratique, celui de la caméra (`docs/son_usnd.md`, « Micros »). Le drapeau 0x20 est la hauteur 3D
(Doppler) sur Mac, appliquée sans condition sur PC (`docs/son_banques.md` §9).

### Le passage en 64 bits

Les objets sonores passent désormais sur des entiers de la taille d'un pointeur dans tous les appelants et rappels du
jeu ; la référence d'événement, rangée dans des emplacements de 4 octets, est retrouvée par la colle à partir de ses 32
bits bas (`docs/son_usnd.md`, « Portage 64 bits »). Les identifiants d'événements des tables non relogées sont remplacés
par des adresses après le chargement des banques (chapitre 3). La condition « ce son joue-t-il ? » ne tronque plus
l'adresse (chapitre 4).

Un écart de décompilation dans `fn_vPlayEvent` (types sonores 0 et 2 inversés) et la réécriture de `mfn_bSoundPlaying`
(0x1eaa00) d'après l'original sont racontés au chapitre 6 ; la sémantique de cette dernière est « établie » dans
`docs/son_usnd.md`.

### Les sons HD

`docs/son_hd.md` (PS3, 2026-12-11) : les banques `.HX3` sont les banques Mac exportées pour la PS3, gros-boutistes, avec
les sons en **ATRAC3** à 48 kHz. Ce sont les **mêmes enregistrements** (même durée à la trame près pour 7 480 sons sur
7 497, corrélation 0,99), venus de sources de meilleure définition : bande utile d'environ 15 kHz contre 5,5 ou 11 kHz
sur Mac. Le signal HD est de polarité inverse. Contrepartie : un codage perceptif à débit modeste.

Recommandation du document : **utilisable en option**, par substitution des seuls échantillons (banques, événements et
thèmes du Mac gardés), de préférence par conversion à l'import vers un cache de l'utilisateur, avec des corrections
(échantillons de tête retirés, coupe à la longueur Mac, polarité inversée, gain par son). Les données HD ne sont pas
distribuables : il ne s'agirait que d'un import depuis la copie de l'utilisateur.

La version Xbox 360 (`docs/son_hd_xbox360.md`) a les mêmes enregistrements en XMA2, mais aux fréquences du Mac : **aucun
gain de bande**. La PS3 reste la source d'un mode « sons HD » ; la Xbox sert de référence intacte pour les métadonnées.
La Xbox de 2003 n'apporte rien non plus : fréquences du Mac d'après la taille des fichiers (« estimation »), et sons
compressés là où le Mac les a en clair (`docs/xbox_2003.md` §4).

**Rien de cela n'est fait** : les packs de données gardent les sons du Mac dans tous leurs profils, « sons HD : à venir »
(`docs/packs.md`). Ils sont écartés du pack Vita : 2 Mo de sons deviendraient 8 à 9 Mo, pour les haut-parleurs de la
console (`docs/pack_vita.md`, « Écarté »).

## Où ça vit

| | |
|---|---|
| l'interface SND côté jeu | `src/snd/snd.c`, `src/snd/snd.h`, `src/ai_engine/soundobj.c`, `ms.c`, `events.c`, `lips_v7.c`, `src/gam/gam_sound.c` |
| la colle usnd | `port/glue/snd.c` |
| la couche et les dorsals | `port/sound/r3_sound.h`, `port/sound/common/` (`r3snd_bank`, `r3snd_dec`, `r3snd_res`, `r3snd_theme`), `port/sound/sdl3/`, `port/sound/null/` |
| les lecteurs et tests | `tools/sound/hxread.py`, `ubiadpcm.c`, `sndtest.c`, `sndtest.sh`, `hx3read.py`, `hxxread.py` |
| les variables | `R3_SOUND` (à la construction), `R3_SOUND_LANG`, `R3_SOUND_3D`, `R3_SOUND_MIXBLOCK`, `R3_SOUND_NULL_MS`, `R3_SOUND_STATS`, `R3_SOUND_TRACE`, `R3_TRACE_MARKERS` |
| le son sur Vita | `tools/native/build_sdl3_vita.sh` |
| les constats | `docs/son_usnd.md`, `docs/son_banques.md`, `docs/son_hd.md`, `docs/son_hd_xbox360.md`, `docs/portage_natif.md` |

## Ce qui n'est pas établi

* **Plusieurs champs des banques** n'ont pas d'effet connu : drapeau 4 des sons (8 : volume 3D, 0x20 : hauteur 3D, et 0x10 :
  panoramique, sont établis, `docs/son_banques.md` §2), deux réels des sons, deux champs des événements, premier réel
  des aléatoires ; l'aléa des événements est-il une hauteur, un volume, ou les deux ? (§8).
* **Le déroulé de `GetNextPart`** pour les thèmes à plusieurs parties n'a pas été lu à la main ; la machine des
  thèmes l'exécute tel quel, ce qui ôte l'obstacle (§4.3).
* **L'ordre gauche/droite de la stéréo sur Mac** (§7, §8).
* **Les noms de banques des procédures d'IA 781 et 782** ne sont pas relevés.
* **Le comportement fin d'usnd** : si un nouveau son coupe le précédent sur un même canal, la condition exacte de
  libération des sémaphores, l'appel de la fonction de fin à l'arrêt, le vol de voix (`docs/son_usnd.md`, « Écarts et
  incertitudes »).
* **La sortie d'un thème pendant la pause générale** continue ; rien n'indique que l'original la mettait en pause,
  laissé tel quel (`docs/son_banques.md` §4.3).
* **Les sons HD** : écoute non faite ; drapeau 4 et bit 0x10 ajoutés des données HD de sens inconnu ; retard du décodeur
  XMA à remesurer si l'on change de décodeur (`docs/son_hd.md` §7, `docs/son_hd_xbox360.md` §7).
