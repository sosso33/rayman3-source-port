# Son : les données de Rayman 3 HD (PS3) comparées au Mac/PC (étude du 2026-12-11)

*[English version](en/son_hd.md)*

**But.** Savoir si le son de la version HD (PS3, 2012) peut servir à un « mode remaster » du portage, et comment.
Les formats Mac/PC sont décrits dans `docs/son_banques.md` ; la couche vue par le jeu dans `docs/son_usnd.md`.

**Résumé.**
- Les banques HD (`.HX3`) sont les banques Mac/PC exportées pour la PS3 : même conteneur, mêmes objets, mêmes noms,
  mêmes événements, mais **gros-boutistes**, avec des classes PS3 pour les données.
- « AC3 » dans les noms de classe veut dire **ATRAC3** (Sony), pas Dolby AC-3. Chaque son porte un en-tête **MSF**
  (« MSFC ») : codec 5 = ATRAC3 à 152 octets par canal et par trame de 1 024 échantillons, **48 000 Hz**, soit
  **57 kbit/s en mono, 114 kbit/s en stéréo**. ffmpeg le décode tel quel une fois emballé dans un RIFF.
- Ce sont **les mêmes enregistrements** que sur Mac : même durée à la trame près pour 7 480 sons sur 7 497,
  corrélation 0,99 dans la bande commune. Le signal HD est **de polarité inverse** (151 sons sur 151 mesurés).
- Ils viennent de **sources de meilleure définition** : la bande utile monte à **≈ 15 kHz** (coupure du codeur
  ATRAC3), contre 5,5 kHz (sons Mac à 11 025 Hz) ou 11 kHz (22 050 Hz) sur Mac. Le gain est net pour la musique,
  les voix et la plupart des bruitages.
- Contrepartie : un codage perceptif à débit modeste. Dans la bande commune, l'écart HD − Mac est à −19 à −23 dB
  du signal, surtout du bruit de codage ATRAC3 (masqué à l'oreille en principe, mais réel). Rien au-dessus de 15 kHz.
- **Recommandation :** utilisable, en **option** (« sons HD ») et **par substitution des données seulement** :
  on garde les banques, événements et thèmes du Mac, et on remplace la lecture d'un son par sa version HD (table
  de correspondance par nom de son et langue). Voir §6.

**Xbox 360.** La version XBLA (XMA2, mêmes sources aux fréquences du Mac) n'apporte pas de qualité en plus :
voir `docs/son_hd_xbox360.md`. Elle révèle que la PS3 n'a pas 126 événements `Play_VDr_GENE_*` du Mac.

## 1. Fichiers

Dossier `USRDIR/GamedataBIN/WORLD/SOUND/` de la version PS3 (copie déchiffrée du trial, NPUB30714).

| Fichier | Nombre | Taille | Contenu |
|---|---|---|---|
| `<NIVEAU>.HX3` | 60 (+ 2 dans `trans/`) | 10 Ko à 490 Ko | banques ; équivalent des `.HXC` |
| `<NIVEAU>.BNH` | 60 (+ 2) | | manifeste texte, comme sur Mac |
| `STATIC.HSX` | 1 | 13,8 Mo | 1 817 sons chargés en mémoire (équivalent de `Data.hos`) |
| `STREAM.H00` | 1 | 209,7 Mo | 4 024 sons lus en flux |
| `STREAM.H01` | 1 | 101,5 Mo | 1 657 sons lus en flux (`Data.hst` coupé en deux) |
| `SoundBin.log` | 1 | | journal de l'export : « Export project for PS3 », une ligne par banque |

- Les fichiers de données sont des **flux ATRAC3 bruts mis bout à bout**, sans en-tête : les 7 498 sons distincts
  couvrent exactement les trois fichiers, sans trou ni recouvrement. Tous les en-têtes vivent dans les banques.
- Le trial contient **toutes** les banques et tous les sons du jeu complet (mêmes listes que sur Mac).
- La copie déchiffrée a **ses derniers octets abîmés** dans chaque fichier : par exemple la fin de l'index des
  `.HX3`, ou la fin de `SoundBin.log`. C'est sans doute un reste du déchiffrement. Dans 58 banques sur 62, la
  dernière entrée d'index est tronquée. Le lecteur la répare : le dernier objet s'arrête à l'index, et il n'a ni lien
  ni langue. Les fichiers de données se terminent juste à la fin du dernier son, sans perte constatée.

## 2. Banques `.HX3`

### 2.1 Conteneur

Même disposition que le `.hxc` (`son_banques.md` §2.1), mais **tous les entiers et flottants sont gros-boutistes**.

- `+0` : u32, décalage de l'index ; puis les objets à la suite.
- À l'index, la signature se lit `XDNI` : c'est « INDX » écrit comme un entier gros-boutiste. Suivent la
  version 2, le nombre d'entrées, et les entrées. Une entrée contient la classe, l'uuid, le décalage, la taille,
  un champ réservé, les liens et les langues, comme sur Mac.
- Les identifiants de langue (`de  `, `en  `…) sont écrits dans l'ordre naturel (sur Mac, ils sont retournés).
- Les uuid des événements et des ressources sont **les mêmes que sur Mac**. Les uuid des données de son sont
  différents : ils sont aléatoires des deux côtés. On apparie donc par **nom de son** et par langue.

| Classe | HD | Mac (mêmes banques) |
|---|---|---|
| `CEventResData` | 10 546 | identiques champ pour champ, sauf 1 |
| `CPS3WavResData` / `CPCWavResData` | 17 278 | mêmes noms pour 17 277 (17 281 sur Mac) ; 1 son HD de plus : `VO_KN50_Ref1_01_05`, SEA_10 ; 4 sons du Mac absents : `MJ_Rm_01TrickC`, SEA_10, et trois `VD_SW51_Razo_00_*`, SWAMP_51 |
| `CRandomResData`, `CSwitchResData` | 1 729, 74 | mêmes nombres |
| `CProgramResData` | 803 | version 3 au lieu de 9, plus longs de 150 à 6 600 octets, mêmes chaînes (non étudiés) |
| `CPS3StaticAC3WaveFileIdObj` | 11 694 (1 817 distincts) | ≈ `CPCWaveFileIdObj` vers `Data.hos` |
| `CPS3StreamAC3WaveFileIdObj` | 19 344 (5 681 distincts) | ≈ `CPCWaveFileIdObj` vers `Data.hst` |

### 2.2 Différences de champs

**`CPS3WavResData`.**
- Version **1**, mais le nom est présent quand même (sur Mac, version 3).
- Le **volume est stocké en positif** : c'est une atténuation, égale à −(volume Mac). Vérifié sur 17 250 sons
  sur 17 250. La valeur 0 est écrite `0x80ffffff`, un « −0 » dénormalisé.
- Drapeaux : les mêmes, à ceci près que 563 sons ont en plus le bit 0x10.
- Multilingue (drapeau 2) : la table `{langue, uuid} × n` **remplace** l'uuid par défaut. Il n'y a pas de son par
  défaut en plus de la table, contrairement au Mac.

**`CPS3{Static,Stream}AC3WaveFileIdObj`.** Après la classe et l'uuid :

```
u32  décalage dans le fichier externe      u32  taille (= taille de l'en-tête MSF)
u32  version (1)
f32  atténuation en dB (0, 3,03 ou 4,07 = −volume Mac)
u8   drapeaux : 1 externe, 2 flux (Stream), 4 (sens inconnu, 26 sons)
MSF  0x40 octets, gros-boutiste :
       "MSF" + 'C' (version)   u32 codec (5 partout)   u32 canaux   u32 taille des données
       u32 fréquence (48 000)  u32 drapeaux (0 ; 0x40 en stéréo ; 1 = repère de boucle 0, 15 sons)
       s32 début et longueur de boucle (−1 sinon), puis remplissage 0xff
u32  repères présents (0/1) ; si 1 : u32 n, { u32 position, str étiquette } × n
str  fichier : STATIC.HSX, STREAM.H00, STREAM.H01 ou ..\STREAM.H01 (banques de trans/)
```

- **Repères.** Ce sont les phonèmes `A`–`F` des dialogues, les marqueurs musicaux `1`/`2`, et quelques régions.
  Leurs positions sont comptées **en échantillons à la fréquence Mac** (11 025 ou 22 050 Hz), pas à 48 kHz : ils ont
  été recopiés des sources d'origine. Ils sont identiques au Mac pour 2 283 sons sur 3 054. Dans presque tous les
  autres cas, il manque seulement le repère `2` placé à la toute fin du son. Dans les 17 sons de longueur différente
  (§4), les positions qui dépassent la nouvelle fin sont ramenées à cette fin.

## 3. Codec : ATRAC3 dans une enveloppe MSF

- **Identification.** Codec MSF 5 = ATRAC3 « 105 kbit/s » de Sony, avec des trames de 152 octets par canal.
  - En stéréo, les canaux ne sont pas couplés : une trame de 304 octets contient les deux canaux l'un après l'autre.
  - Chaque unité de 152 octets commence par les 6 bits `0x28` de l'en-tête d'unité ATRAC3. C'est le cas des
    2 138 649 unités des trois fichiers, sans exception. C'est pourquoi on n'y trouvait pas de mot de synchronisation
    AC-3 (0x0B77).
  - Il n'y a ni chiffrement ni brouillage.
- **Décodage.** ffmpeg (décodeur `atrac3`) suffit. On emballe le flux dans un RIFF WAVE au format 0x0270, avec un
  bloc d'extension de 14 octets : 1, 0x1000, mode de couplage 0, 0, 1, 0. L'alignement de bloc vaut 152 × canaux.
  vgmstream lit aussi l'ATRAC3 des MSF, mais il n'a pas été installé ni essayé ici.
- **Retard du codeur.** Il faut retirer **1 162 échantillons** (1 024 + 2 × 69) en tête du flux décodé. On l'a
  vérifié par corrélation avec le Mac : sur les 9 sons comparés, le décalage vaut exactement 1 162.
- **Bourrage.** Après le son, le flux est complété jusqu'à la trame. On mesure 886 à 2 012 échantillons de plus que
  la durée Mac, soit 18 à 42 ms de silence. **Pour une boucle, il faut couper à la longueur Mac** (convertie à
  48 kHz), sinon on entend un trou à chaque tour.
- **Débits réels.** STATIC.HSX fait 59 kbit/s (presque tout en mono) ; STREAM.H00 et H01 font 85 et 92 kbit/s.
  - Formats : mono 1 809 + 3 762, stéréo 8 + 1 919, tous à 48 kHz.
  - Durées : 31 + 330 + 147 min, soit 8,5 h, comme sur Mac.

## 4. Comparaison mesurée avec le Mac

Outils :
- `tools/sound/hx3read.py mesure --mac --trames`, sur toutes les banques ;
- des scripts d'analyse (numpy) restés hors du dépôt, sur 9 sons choisis puis sur des tirages de 25 à 30 sons par
  classe de format.

Les WAV et les figures sont hors du dépôt (voir la fin du document).

**Contenu.**
- Durée égale à la trame près pour **7 480 des 7 497** données appariées (par nom et langue).
- Les 17 autres sont des dialogues remontés ou repris, plus courts de 0,6 à 4 s (par exemple
  `VD_GENE_Glob_00_01*` en fr, `VD_SW50_Razo_01_01` en de, `VD_IN20_Fees_04_04` dans 3 langues), plus deux
  bruitages (`BA_AirSpray01`/`04`) plus longs. `VD_IN20_Fees_04_04` en anglais n'a aucune corrélation avec la
  version Mac : c'est une autre prise.
- Pour les sons de même durée, la corrélation dans la bande commune vaut **0,99** (de 0,956 à 0,998). Le mixage
  est le même ; aucun remastering audible dans les mesures (niveaux, plancher de bruit, crêtes semblables).
- **Polarité inversée** partout : 151 sons sur 151 dans les tirages, et les 9 sons détaillés.
- **Niveau :**
  - mono issu du PCM Mac : +1,9 dB ;
  - voix mono : +2,0 dB ;
  - mono issu de l'ADPCM : 0 ou +2 dB selon le son ;
  - stéréo : 0 dB.
  Il y a quelques échantillons écrêtés après décodage : 22 sur 8 s pour une musique.

**Bande passante** : plus haute fréquence à −60 dB du pic du spectre moyen. Médiane sur des tirages de 30 sons :

| Format Mac du son | Mac | HD | Énergie HD au-delà de la limite Mac |
|---|---|---|---|
| PCM 11 025 Hz mono (bruitages de `Data.hos`) | 5,5 kHz | **9,6 kHz** (1,4 à 15) | −33 dB |
| PCM 22 050 Hz mono | 11 kHz | **15 kHz** | −24 dB |
| ADPCM 22 050 Hz stéréo (musiques) | 11 kHz | **15 kHz** | −33 dB |
| ADPCM 22 050 Hz mono (ambiances, effets longs) | 11 kHz | 11,5 kHz (6 à 15) | −53 dB (peu de gain) |
| Voix (fr) | 11 kHz | **15 kHz** | −32 dB |
| PCM 44 100 Hz (6 sons) | 8 kHz | 8 kHz | aucun gain |

- Au-dessus de 16 kHz, l'énergie HD reste entre −80 et −90 dB : c'est la coupure du codeur ATRAC3 à ce débit.
- Les sources des bruitages à 11 kHz sur Mac étaient le plus souvent à 22 kHz (bande HD ≈ 10 kHz). Les sources des
  musiques et des voix étaient au moins à 32 kHz.

**Écart dans la bande commune.** On ramène le son HD à la fréquence Mac, puis on retire la meilleure copie du son
Mac (gain et signe).

| Son | Mac | HD | Écart total | < 4 kHz | < 2 kHz |
|---|---|---|---|---|---|
| `MB_BallMap` (musique, 173 s) | ADPCM 22 kHz st. | 114 kbit/s | −15,8 dB | −17,6 | −19,6 |
| `MV_Rm_01SnipeA` (musique) | ADPCM 22 kHz st. | 114 kbit/s | −16,1 | −17,6 | −19,6 |
| `VD_IN20_Murf_03_01` fr / en (voix) | ADPCM 22 kHz | 57 kbit/s | −16,8 / −19,4 | −19,1 / −20,2 | −21,1 / −21,7 |
| `OI_PickUp01` (bruitage) | PCM 22 kHz | 57 kbit/s | −13,5 | −24,0 | −23,6 |
| `ARb_WindBig01` (vent) | PCM 11 kHz | 57 kbit/s | −19,9 | −22,8 | −25,3 |
| `PL_DarkLaugh02` | PCM 11 kHz | 57 kbit/s | −23,8 | −25,1 | −26,6 |
| `PC_Throw01` | PCM 44 kHz | 57 kbit/s | −24,7 | −25,0 | −26,1 |

Lecture :
- quand le son Mac est en PCM, c'est-à-dire exact, l'écart (−20 à −26 dB) est **l'erreur du codage ATRAC3** ;
- avec l'ADPCM Mac, l'écart est un peu plus grand (−16 à −20 dB) : c'est la somme des deux erreurs ;
- l'erreur ATRAC3 est mise en forme sous le masquage. Elle n'apparaît pas dans le plancher de bruit des silences,
  qui est égal à ±2 dB près (mesure par trames de 20 ms). Mais à 57 kbit/s en mono, elle peut s'entendre sur des
  transitoires nets ou des sons purs (pré-écho, « gazouillis ») ; aucune écoute n'a été faite (pas de
  haut-parleurs).

**Bilan qualité.**
- Gain très net en clarté pour la musique, les voix, et les bruitages qui étaient à 11 kHz.
- Pas d'apport pour les 6 sons à 44 kHz, ni pour une partie des ambiances mono.
- Le bruit de codage est d'un autre type que celui de l'ADPCM Mac : il est perceptif au lieu d'être un souffle large
  bande, et à peu près du même niveau.

## 5. Lecteur : `tools/sound/hx3read.py`

```
hx3read.py liste BANQUE [--tout]
hx3read.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--langue fr,en] [--brut] [--comme-mac]
hx3read.py mesure [--trames] [--mac]
```

- Données : `$R3_SON_HD`, sinon la copie déchiffrée du trial.
- Décodage : `ffmpeg` dans le PATH.
- `extraire` écrit du PCM 16 bits à 48 kHz sans le retard du codeur. `--comme-mac` remet la polarité dans le sens du
  Mac ; `--brut` écrit l'ATRAC3 tel quel dans un RIFF WAVE 0x0270.
- `mesure --mac` apparie avec les banques Mac par `hxread.py` (durées, repères) ; `--trames` contrôle l'en-tête de
  chaque unité ATRAC3. Les deux réunis prennent environ 3 s.

## 6. Recommandation pour le portage

**Utilisable : oui, en option, sans toucher à la logique du son.**

1. **Ce qu'on garde du Mac.** Les banques, événements, aléatoires, commutateurs, programmes de thème, volumes et
   drapeaux. Ils sont identiques ou équivalents, et le dorsal (`port/sound/common/`) les lit déjà. Les programmes
   HD (version 3) n'ont pas été étudiés : inutile de les lire.
2. **Ce qu'on remplace.** Seulement l'**échantillon** d'un `CPCWaveFileIdObj`.
   - Table de correspondance : `(banque, nom du son, langue)` donne l'emplacement HD. Mieux encore,
     `(fichier Mac, décalage datx)` donne l'emplacement HD (fichier, décalage, taille, canaux).
   - On la construit une fois, à l'import des données HD, avec la même logique d'appariement que
     `hx3read.py mesure --mac`.
   - Les 17 sons de longueur différente restent au **Mac** par défaut. Ils ne sont synchrones ni avec leurs repères
     ni avec les sous-titres d'origine. On peut les proposer à part.
3. **Décodage.** Deux voies :
   - **(a) conversion à l'import (recommandée).** Un outil hors du jeu décode l'ATRAC3 (ffmpeg ou libavcodec) vers
     un cache local de l'utilisateur, en PCM ou en FLAC 48 kHz. Il applique en même temps les corrections du point 4.
     Le dorsal ne gagne alors qu'un lecteur PCM 48 kHz, ou FLAC (dr_flac, un seul en-tête). Pour la place : 8,5 h de
     son à 48 kHz font ≈ 2 à 2,5 Go en FLAC, ≈ 4 Go en PCM.
   - **(b) décodage à la volée.** On lit les fichiers HD tels quels (325 Mo) avec un décodeur ATRAC3 dans le dorsal :
     libavcodec, sous LGPL, ou un portage du décodeur (≈ 1 500 lignes). C'est plus léger sur disque, mais cela
     ajoute une dépendance lourde et un décodeur par voix en flux. Les trames font 1 024 échantillons, ce qui permet
     de repositionner à la trame près.
   - Pas de réencodage avec perte (Opus, Vorbis) : on cumulerait deux codages.
4. **Corrections à appliquer.** On les applique à la conversion ; en voie (b), à la lecture.
   - Retirer les **1 162** échantillons de tête.
   - **Couper à la longueur Mac** : nombre d'échantillons Mac × 48 000 / fréquence Mac. C'est indispensable pour les
     boucles (drapeau 1) et pour que la fin de voix arrive au même moment.
   - **Inverser la polarité.** C'est sans effet audible seul, mais cela évite des annulations si un son Mac et un son
     HD se superposent, par exemple pendant une transition de thème ou si une langue manque.
   - **Gain.** Ramener chaque son au niveau Mac par un gain propre, calculé à l'import par moindres carrés sur la
     bande commune (en général −2 dB sur le mono, 0 sur la stéréo). Sinon les voix et les bruitages mono passent
     2 dB au-dessus du mixage d'origine.
   - Garder la saturation à ±32 767 après le gain.
5. **Repères** (phonèmes, marqueurs musicaux). On garde ceux du **Mac**, en échantillons à la fréquence Mac, et on
   multiplie la position par 48 000 / fréquence Mac au moment de comparer avec la position de lecture HD.
6. **Mixeur.** Il rééchantillonne déjà vers la sortie (voir `son_banques.md` §6.1). Une sortie à 48 kHz évite
   tout rééchantillonnage des sons HD. Rien d'autre ne change dans `r3_sound.h`.
7. **Droits et usage.** Les données HD ne sont pas distribuables. Le mode est seulement un import depuis la copie
   PS3 de l'utilisateur. Le trial suffit techniquement : il contient tous les sons.

**Le mode remaster vaut le coût :**
- **oui** pour la musique et les voix : on gagne de 11 à 15 kHz de bande, et un bruit de codage moindre que l'ADPCM
  4 bits sur les morceaux denses ;
- **oui** pour les ≈ 1 800 bruitages stockés à 11 kHz sur Mac, dont la bande double ;
- **neutre** pour les 6 sons à 44 kHz et une partie des ambiances mono, qu'on peut laisser au Mac.

Si on cherche plus tard une qualité « sans perte », il faudrait d'autres sources que la PS3 : la limite de 15 kHz et
le bruit ATRAC3 sont définitifs dans ces données. Un « upscale » (prolongement de bande) partirait mieux du HD que du
Mac.

## 7. Incertitudes

- Drapeau 4 des données HD (26 sons) et bit 0x10 ajouté à 563 sons : sens non établi.
- Les programmes de thème HD (version 3) ne sont pas lus.
- Écoute non faite : les artefacts perceptifs de l'ATRAC3 à 57 kbit/s restent à juger à l'oreille.
- Le gain de +2 dB n'a été mesuré que sur un tirage (151 sons) ; le gain par son, calculé à l'import, rend la
  question sans objet.

**Fichiers d'étude (hors dépôt, bloc-notes de la session) :**
- WAV de comparaison `_HD48k`/`_Mac*`, alignés et remis en polarité Mac ;
- `spectres_mac_hd.png` (spectres moyens) ;
- spectrogrammes `.png` ;
- `mesures.json`.
