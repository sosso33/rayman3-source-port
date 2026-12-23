# Son : les données de Rayman 3 HD (Xbox 360) comparées au Mac et à la PS3 (étude du 2026-12-11)

*[English version](en/son_hd_xbox360.md)*

**But.** Savoir si le son de la version HD Xbox 360 (XBLA, 2012) apporte quelque chose au « mode sons HD » envisagé
dans `docs/son_hd.md` (étude PS3), et sinon pourquoi. Les formats Mac/PC sont décrits dans `docs/son_banques.md`.

**Résumé.**
- Les banques Xbox (`.hxx`) sont les banques Mac/PC exportées pour la Xbox (« Export project for XBOX ») : même
  conteneur gros-boutiste que les `.HX3` de la PS3, mêmes objets, mêmes noms, mêmes événements. Seules les classes
  des données changent : `CXBoxWavResData`, `CXBox{Static,Stream}HWWaveFileIdObj`.
- Le codec est **XMA2** (Microsoft) : un `WAVEFORMATEX` gros-boutiste dont le code de format vaut **5** (numérotation
  d'Hxaudio, pas 0x166), suivi d'un `XMA2WAVEFORMATEX` complet. ffmpeg (`xma2`) le décode une fois emballé en RIFF.
- Ce sont **les mêmes enregistrements**, au **même mixage** que le Mac et la PS3 (corrélation 0,995 en médiane), avec
  la **même polarité que le Mac** (la PS3 est inversée) et le même +2 dB que la PS3 sur les sons mono.
- Mais **aux fréquences du Mac** (11 025 ou 22 050 Hz, légèrement retouchées, voir §3) : **aucun gain de bande**.
  La bande utile est même un peu plus étroite que sur Mac (≈ 10,3 kHz au lieu de 11 ; ≈ 5,2 au lieu de 5,5), et le
  codage XMA ajoute une erreur de −18 à −26 dB, du même ordre que l'ATRAC3 de la PS3.
- Seule exception : 15 sons à 44 kHz, les 6 déjà à 44 kHz sur Mac et 9 montés à 44 kHz (5 `OI_Diamond*`, montant à
  **20 kHz**, `AWb_RiverMedium01`, `BA_AirSpray01`, `03` et `04`), dont certains sont d'autres versions que sur Mac
  (§4).
- La copie Xbox est **intacte** (index complets, `SoundBin.log` complet, données couvertes à l'octet près), contrairement
  à la copie PS3 déchiffrée.
- **Recommandation :** la **PS3 reste la source du mode « sons HD »**. La Xbox n'apporte rien de mieux que le Mac,
  sauf une poignée de sons ; elle peut servir de référence intacte pour les métadonnées. Voir §6.

## 1. Fichiers

Dossier `GAMEDATAbin/WORLD/SOUND/` de la version XBLA extraite. Les noms sont en casse mélangée sur disque
(`Static.hsx`, `Stream.h00`) et en capitales dans les banques (`STATIC.HSX`, `..\STREAM.H01` dans `trans/`).

| Fichier | Nombre | Taille | Contenu | PS3 | Mac |
|---|---|---|---|---|---|
| `<niveau>.hxx` | 60 (+ 2 dans `trans/`) | 3,5 Ko à 478 Ko | banques | `.HX3`, 60 + 2 | `.HXC`, 60 + 2 |
| `<niveau>.bnh` | 60 (+ 2) | | manifeste texte (`cuuid(…) * file NOM * subtitle …`) | idem | idem |
| `Static.hsx` | 1 | 9,3 Mo | 1 817 sons en mémoire | 13,8 Mo | `Data.hos`, 41,7 Mo |
| `Stream.h00` | 1 | 209,7 Mo | 3 711 sons en flux | 4 024 sons, 209,7 Mo | `Data.hst` (510 Mo, un seul fichier) |
| `Stream.h01` | 1 | 117,6 Mo | 1 970 sons en flux | 1 657 sons, 101,5 Mo | idem |
| `SoundBin.log` | 1 | 2,6 Ko | « Export project for XBOX », une ligne par banque, « End export project » | abîmé à la fin | — |
| `Rayman3.def` | 1 | 1,4 Ko | liste des 98 « groupes » `.hxe` du projet Hxaudio (`A_BackLoops.hxe`…) : outil, inutile au jeu | — | — |

- Mêmes listes de banques que la PS3 et le Mac (le Mac a en plus `drivers/themeprog.hxc`, hors de ce dossier).
- Les fichiers de données sont des **flux XMA bruts mis bout à bout**, alignés sur 0x800 : les 7 498 sons distincts
  couvrent exactement les trois fichiers, sans trou ni recouvrement. Tous les en-têtes vivent dans les banques.
- Répartition : `Static.hsx` contient exactement les sons de `Data.hos` (1 816 appariés, plus un `Vide` en double), `Stream.h00`/`h01` ceux
  de `Data.hst`. La coupure entre H00 et H01 n'est pas la même que sur PS3 (313 sons de `STREAM.H00` PS3 sont dans
  `Stream.h01` Xbox).
- **Intégrité :** aucune entrée d'index tronquée (0 sur 62 banques, contre 58 sur PS3), `SoundBin.log` se termine
  par « End export project », les fins de fichier de données tombent sur la fin du dernier son.

## 2. Banques `.hxx`

### 2.1 Conteneur et objets communs

Exactement le conteneur des `.HX3` (`son_hd.md` §2.1) : tout gros-boutiste, index `XDNI` version 2, langues dans
l'ordre naturel. Les objets couvrent `[4, index[` sans trou. `hxxread.py` réutilise donc le lecteur PS3 (`hx3read.py`)
et ne remplace que les analyseurs des classes Xbox.

| Classe | Xbox | PS3 | Mac |
|---|---|---|---|
| `CEventResData` | 10 672 | 10 546 | 10 675 |
| `CXBoxWavResData` / `CPS3…` / `CPCWavResData` | 17 278 | 17 278 | 17 281 |
| `CRandomResData`, `CSwitchResData` | 1 729, 74 | idem | idem |
| `CProgramResData` | 803, **version 9** | 803, version 3 | 803 (+ `themeprog`), version 9 |
| `CXBoxStaticHWWaveFileIdObj` | 11 694 (1 817 distincts) | 11 694 | `CPCWaveFileIdObj` → `Data.hos` |
| `CXBoxStreamHWWaveFileIdObj` | 19 344 (5 681 distincts) | 19 344 | `CPCWaveFileIdObj` → `Data.hst` |

- **Événements.** 10 671 sur 10 672 sont identiques au Mac champ pour champ (même uuid). Celui en plus est lié à
  `VO_KN50_Ref1_01_05` ; il manque les 4 du Mac liés aux sons absents (ci-dessous). La PS3, elle, n'a pas
  **126 événements** que le Mac et la Xbox ont : `Play_VDr_GENE_*`, 6 par banque dans 21 banques.
- **Sons (`CXBoxWavResData`).** Identiques à la PS3 pour 17 276 sur 17 278 (version 1 avec nom, atténuation =
  −volume Mac, mêmes drapeaux **y compris le bit 0x10** des 563 sons, table de langues sans son par défaut). Les 2
  autres ne diffèrent que par le volume.
- **Sons en plus ou en moins** (par nom, banque par banque) :
  - en plus du Mac : `VO_KN50_Ref1_01_05` (SEA_10), comme sur PS3 ;
  - en moins par rapport au Mac : `MJ_Rm_01TrickC` (SEA_10), `VD_SW51_Razo_00_03b`, `_03c`, `_04a` (SWAMP_51) ;
  - par rapport à la PS3 : aucune différence de nom.
- **Programmes de thème.** Version 9 comme le Mac, entiers gros-boutistes, mêmes chaînes, mais plus longs de 151 à
  6 647 octets (comme ceux de la PS3) (les décalages internes changent). Non étudiés, comme sur PS3.

### 2.2 `CXBox{Static,Stream}HWWaveFileIdObj`

Après la classe et l'uuid (tout gros-boutiste) :

```
u32  décalage dans le fichier externe      u32  taille (multiple de 0x800)
u32  version (1)
f32  atténuation en dB (= PS3 ; 0 écrit 0x80ffffff)
u8   drapeaux : 1 externe, 2 flux, 4 (sens inconnu, 25 sons ; 26 sur PS3) → 1 817 × 1, 5 656 × 3, 25 × 7
WAVEFORMATEX (18 octets)
       u16 format = 5     u16 canaux     u32 fréquence (voir §3)     u32 octets/s     u16 alignement (2 × canaux)
       u16 bits = 16      u16 cbSize = 34
XMA2WAVEFORMATEX, la suite (34 octets)
       u16 NumStreams = 1         u32 ChannelMask = 0         u32 SamplesEncoded (multiple de 512)
       u32 BytesPerBlock = 0x800  u32 PlayBegin = 0           u32 PlayLength (= nombre d'échantillons Mac)
       u32 LoopBegin = 384        u32 LoopLength (multiple de 128 ; = longueur réelle du son)
       u8  LoopCount = 0xff       u8  EncoderVersion = 4      u16 BlockCount (= taille / 0x800)
u32  repères présents (0/1) ; si 1 : u32 n, { u32 position, str étiquette } × n
str  fichier : STATIC.HSX, STREAM.H00, STREAM.H01 ou ..\STREAM.H01 (banques de trans/)
```

- Les valeurs constantes sont vérifiées sur les 7 498 sons distincts.
- Le code de format 5 n'est pas un code Microsoft (XMA2 = 0x166) : c'est l'identifiant de codec d'Hxaudio (1 PCM et
  2 Ubi ADPCM sur Mac/PC). Le bloc d'extension est un `XMA2WAVEFORMATEX` standard.
- Les champs de boucle sont remplis pour **tous** les sons, bouclés ou non : la boucle réelle est décidée par le jeu
  (drapeaux du `CXBoxWavResData`), pas par l'en-tête.
- **Repères :** identiques à la PS3 pour 3 048 sons sur 3 054 (les 6 autres sont les dialogues que la PS3 a remplacés,
  §4). Ils sont donc, comme sur PS3, comptés **en échantillons à la fréquence Mac** (exemple : `VD_IN15_Murf_03_01`
  en, repère `2` à 69 031 pour 69 032 échantillons Mac et 68 992 échantillons Xbox). Identiques au Mac pour 2 287 sur
  3 054 ; ailleurs, il manque surtout le repère `2` de fin, comme sur PS3.

## 3. Codec : XMA2, aux fréquences du Mac

- **Paquets.** Flux XMA2 en paquets de 2 048 octets, un seul flux (mono ou stéréo), un paquet par bloc.
  - L'en-tête de chacun des 164 352 paquets est cohérent : nombre de trames non nul, métadonnées 1, aucun saut ; il
    annonce 1 277 077 trames en tout.
  - Pas de chiffrement.
- **Décodage.** ffmpeg 4.4 (décodeur `xma2`) suffit. On emballe le flux dans un RIFF WAVE au format 0x0166, avec le
  même `WAVEFORMATEX` (petit-boutiste) et les 34 octets de l'extension recopiés champ par champ. vgmstream lit aussi
  ces banques (format « Ubi HX ») ; non installé ni essayé ici.
- **Retard.** Dans la sortie de ffmpeg, le son commence à l'échantillon **576** (512 + 64), à toutes les fréquences.
  Mesuré par corrélation avec le Mac sur 149 sons sur 149 (hors les 5 `OI_Diamond*`, qui sont d'une autre source).
  `PlayBegin` vaut 0 et `LoopBegin` 384 partout : aucun des deux ne donne ce décalage.
- **Longueur et fréquence.** Hxaudio a **rééchantillonné chaque son** pour que sa longueur soit un multiple de 128
  échantillons (contrainte des boucles XMA), et il a corrigé la fréquence pour garder la durée et la hauteur :
  - `LoopLength` = nombre d'échantillons Mac arrondi au multiple de 128 le plus proche ;
  - `PlayLength` = nombre d'échantillons Mac (7 479 sons sur 7 497 appariés ; les autres sont les sons d'une autre
    version, §4) ;
  - fréquence = fréquence Mac × `LoopLength` / `PlayLength`, arrondie au hertz (7 484 sur 7 497).

  C'est ce qui donne les fréquences « bizarres » : 10 951 à 11 226 Hz et 22 019 à 22 283 Hz pour les sons
  ordinaires ; jusqu'à 9 621 Hz pour les sons de 440 échantillons (`Vide`, ramenés à 384) ; 282 240 Hz pour
  `MI_Con_02ExploInB05`, qui a 10 échantillons sur Mac et 128 ici.
  - Le son utile fait `LoopLength` échantillons à la fréquence de l'en-tête. `PlayLength` est un nombre d'échantillons
    Mac : couper à `PlayLength` rajoute jusqu'à 64 échantillons de bourrage.
  - Vérifié sur 30 sons bouclés : le saut au point de boucle (fin → début), avec la coupe [576, 576 + `LoopLength`[,
    reproduit celui du son Mac, son par son (médiane 0,67 contre 0,61, rapporté à la pente moyenne du signal). Avec
    un décalage de ±64 ou une coupe à `PlayLength`, l'accord disparaît.
- **Formats (sons distincts).**
  - Mono : 1 817 sons à ≈ 11 kHz, 3 739 à ≈ 22 kHz et 15 à 44 kHz. Parmi les sons à ≈ 11 kHz, 79 sont sous 10 kHz :
    ce sont des sons très courts, pour lesquels l'arrondi à 128 échantillons pèse lourd.
  - Stéréo : 8 dans `Static.hsx` (11 ou 22 kHz) et 1 919 à 22 kHz dans les flux.
- **Débits (XMA à qualité variable).** Médiane par son ; débit du fichier entre parenthèses :

  | Format | Xbox | PS3 (ATRAC3) |
  |---|---|---|
  | mono ≈ 11 kHz | 34 à 39 kbit/s (`Static.hsx` : 40,7 en moyenne) | 57 kbit/s (à 48 kHz) |
  | mono ≈ 22 kHz (voix, effets longs) | 55 à 59 kbit/s | 57 kbit/s |
  | stéréo 22 kHz (musiques) | 123 kbit/s (H00 : 89, H01 : 97,7 en moyenne) | 114 kbit/s |
  | mono 44 kHz | 82 à 91 kbit/s | 57 kbit/s |

- **Durée totale :** 30,4 + 314,3 + 160,5 min = 8,4 h, comme sur Mac et PS3. Données : 336,6 Mo.

## 4. Comparaison mesurée avec le Mac et la PS3

Outils :
- `tools/sound/hxxread.py mesure --mac --ps3`, sur toutes les banques ;
- des scripts d'analyse (numpy) restés hors du dépôt, sur un tirage de 154 sons : jusqu'à 40 par classe de format
  Mac, plus les sons détaillés de `son_hd.md`.

La « bande commune » est ici celle de la Xbox (90 % de sa fréquence de Nyquist) ; le Mac est rééchantillonné sur la
grille Xbox (`LoopLength` échantillons) ; la PS3 est coupée à la longueur Mac, remise en polarité Mac, puis
rééchantillonnée de même.

**Contenu.**
- Durée égale à celle du Mac (à l'arrondi de fréquence près, ≤ 23 ppm) pour **7 485 des 7 497** données appariées.
  Les 12 autres sont :
  - 9 dialogues **remontés, les mêmes que sur PS3** : `VD_ME20_Glob_00_02` (5 langues), `VD_IN20_Fees_04_04` (de, en,
    es) et `VD_IN20_Fees_02_09b` (en) ;
  - `BA_AirSpray01`/`04`, plus longs, comme sur PS3 ;
  - `OI_DiamondA03` : l'en-tête porte la longueur de `OI_DiamondA02` (88 812 échantillons, soit +10 ms), alors que
    les données sont bien celles d'`A03` (corrélation 0,91 avec le Mac). C'est une erreur de l'export Xbox.
- Face à la PS3 : mêmes durées partout sauf **6 dialogues que la PS3 a remplacés et que la Xbox a gardés comme sur
  Mac** : `VD_GENE_Glob_00_01*` (fr, 5 sons) et `VD_SW50_Razo_01_01` (de).
- Pour les sons de même durée : corrélation **0,995** en médiane (de 0,972 à 1,000), avec 149 sons sur 149. Le
  mixage est le même.
- **Polarité : la même que le Mac** (149 sur 149). C'est la PS3 qui est inversée.
- **Niveau (Xbox − Mac), mesuré par moindres carrés dans la bande commune :**
  - mono : **+2,0 dB** (97 sons sur 101 ; les 4 autres à 0 dB) ;
  - stéréo 22 kHz : +0,1 dB ;
  - stéréo 11 kHz (4 sons, PCM) : +2,0 dB.

  C'est le même écart que sur PS3 : les deux versions HD sont exportées des mêmes sources.
- **Sources.** On sépare les trois erreurs (XMA, ATRAC3, et l'écart du Mac à la source commune) à partir des trois
  écarts deux à deux. Sur les sons dont le Mac est en ADPCM, l'écart estimé du Mac à la source vaut −25 à −30 dB, et
  pas zéro. La Xbox a donc été encodée **depuis les sources**, ramenées aux fréquences Mac, et pas depuis les
  données Mac décodées. Pour les sons Mac en PCM 11 kHz, l'écart estimé du Mac est nul, comme attendu : le Mac y est
  exact.

**Bande passante** : plus haute fréquence à −60 dB du pic du spectre moyen. Médianes sur le tirage :

| Format Mac du son | Mac | Xbox | PS3 |
|---|---|---|---|
| PCM 11 025 Hz mono (bruitages de `Data.hos`, 40 sons) | 5,5 kHz | **5,1 kHz** | 9,8 kHz |
| PCM 22 050 Hz mono (bruitages) | 11 kHz | 10,0 kHz | 14 à 15 kHz |
| ADPCM 22 050 Hz stéréo (musiques, 40 sons) | 11 kHz | **10,3 kHz** | 15 kHz |
| ADPCM 22 050 Hz mono (effets longs) | 11 kHz | 8,3 kHz (6 à 11) | 11,5 kHz |
| Voix (39 sons, toutes langues) | 11 kHz | **10,4 kHz** | 15 kHz |
| PCM 44 100 Hz (`PC_Throw01`) | 8,2 kHz | 8,2 kHz | 7,9 kHz |
| `OI_Diamond*` (Mac PCM 22 kHz ; Xbox 44 kHz) | 11 kHz | **19,6 à 20,4 kHz** | 15 kHz |

- Le codeur XMA coupe vers 93 à 95 % de la fréquence de Nyquist : la Xbox perd le haut de la bande Mac
  (10,3 kHz contre 11 ; 5,1 contre 5,5).
- Sons à 44 kHz sur Xbox : les 6 sons à 44 kHz du Mac, plus `AWb_RiverMedium01` (Mac 11 kHz), `BA_AirSpray01`, `03`
  et `04` (Mac 11 kHz) et les 5 `OI_Diamond*` (Mac 22 kHz).
  - Les `OI_Diamond*` sont des **versions différentes** de celles du Mac : corrélation de 0,85 à 0,97, et un
    décalage de 65 échantillons en tête. Celles de la PS3 sont encore différentes.
  - Ce sont les seuls sons où la Xbox dépasse la PS3 en bande.

**Écart dans la bande commune.** On retire au son Xbox la meilleure copie du son de référence (gain ; aucun
changement de signe nécessaire). Le tableau reprend les sons de `son_hd.md` §4 :

| Son | Mac | Xbox | Xbox − Mac | < 4 kHz | < 2 kHz | Xbox − PS3 | PS3 − Mac |
|---|---|---|---|---|---|---|---|
| `MB_BallMap` (musique, 173 s) | ADPCM 22 kHz st. | 113 kbit/s | −18,6 dB | −20,4 | −22,2 | −15,0 | −15,7 |
| `MV_Rm_01SnipeA` (musique) | ADPCM 22 kHz st. | 104 kbit/s | −18,4 | −19,9 | −22,0 | −15,5 | −16,5 |
| `VD_IN20_Murf_03_01` fr / en | ADPCM 22 kHz | 54 / 62 kbit/s | −18,6 / −21,3 | −19,9 / −21,9 | −21,8 / −23,7 | −15,9 / −18,1 | −17,3 / −20,3 |
| `OI_PickUp01` (bruitage) | PCM 22 kHz | 41 kbit/s | −26,2 | −26,1 | −24,1 | −13,5 | −13,7 |
| `ARb_WindBig01` (vent) | PCM 11 kHz | 32 kbit/s | −18,1 | −18,4 | −19,1 | −16,5 | −21,0 |
| `PL_DarkLaugh02` | PCM 11 kHz | 45 kbit/s | −22,0 | −22,2 | −22,8 | −20,3 | −25,1 |
| `PC_Throw01` | PCM 44 kHz | 97 kbit/s | −29,5 | −30,1 | −32,9 | −23,3 | −24,7 |

Médianes par classe (tirage) : Xbox − Mac = −18,5 dB (PCM 11 kHz mono), −21,9 dB (musiques), −19,3 dB (voix),
−20,6 dB (ADPCM 22 kHz mono).

Lecture :
- quand le Mac est en PCM, l'écart est **l'erreur du codage XMA** : −18 à −30 dB selon le son. Dans la même bande,
  c'est du même ordre que l'ATRAC3 de la PS3, souvent un peu mieux (le XMA dépense ses bits sur une bande plus
  étroite) ;
- l'erreur XMA est perceptive, comme celle de l'ATRAC3 ; aucune écoute n'a été faite (pas de haut-parleurs).

**Bilan qualité.**
- Dans la bande du Mac, la Xbox n'est ni meilleure ni plus fidèle que le Mac : même source, même fréquence, moins
  de haut de bande, plus une erreur de codage avec perte. Les données Mac (PCM exact pour 1 817 bruitages, ADPCM
  4 bits ailleurs) restent la meilleure version « basse définition ».
- La PS3 garde l'avantage décisif de la bande (15 kHz) pour la musique, les voix et les bruitages.

## 5. Lecteur : `tools/sound/hxxread.py`

```
hxxread.py liste BANQUE [--tout]
hxxread.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--langue fr,en] [--brut]
hxxread.py mesure [--paquets] [--mac] [--ps3]
```

- Données : `$R3_SON_XBOX`, sinon la copie extraite du XBLA. Réutilise `hx3read.py` (conteneur, objets communs, et
  banques PS3 pour `--ps3`) et `hxread.py` (banques Mac pour `--mac`).
- Décodage : `ffmpeg` dans le PATH.
- `extraire` écrit du PCM 16 bits à la fréquence de l'en-tête, sans les 576 échantillons de tête et coupé à
  `LoopLength`. La polarité est déjà celle du Mac. `--brut` écrit le XMA tel quel dans un RIFF WAVE 0x0166.
- `mesure` : classes, formats, champs constants, couverture des fichiers. `--paquets` contrôle l'en-tête de chaque
  paquet XMA ; `--mac` / `--ps3` apparient par banque, nom et langue, puis comparent durées et repères. Le tout
  prend environ 4 s.

## 6. Recommandation pour le portage

**La meilleure source pour un mode « sons HD » reste la PS3** (`son_hd.md` §6) :

| Critère | Mac (référence) | PS3 | Xbox 360 |
|---|---|---|---|
| Fréquence | 11 / 22 kHz (6 sons à 44) | **48 kHz partout** | 11 / 22 kHz retouchées (15 sons à 44) |
| Bande utile | 5,5 / 11 kHz | **≈ 15 kHz** (≈ 10 kHz pour les bruitages à 11 kHz sur Mac) | 5,1 / 10,3 kHz |
| Codage | PCM exact (bruitages) ou ADPCM 4 bits | ATRAC3, 57 / 114 kbit/s | XMA2, ≈ 39 / 59 / 123 kbit/s |
| Erreur dans la bande Mac | 0 (PCM) | −14 à −25 dB | −18 à −30 dB |
| Polarité, niveau | référence | inversée ; mono +2 dB | **comme Mac** ; mono +2 dB |
| Sons différents du Mac | — | 17 | 12 (dont 9 en commun avec la PS3) |
| Copie de travail | intacte | fins de fichiers abîmées | **intacte** |

- **Xbox comme source HD : non.** Elle n'apporte aucune bande au-delà du Mac et ajoute une erreur de codage. Le
  rééchantillonnage à 128 échantillons près altère aussi, très légèrement, chaque son.
- **Usages utiles de la Xbox :**
  1. **Référence intacte des métadonnées HD** : sons, repères et drapeaux identiques à la PS3. Elle permet de
     contrôler ou de compléter ce que la copie PS3 déchiffrée a perdu en fin de fichier (dernière entrée d'index).
  2. **Quelques sons à 44 kHz**, en option seulement : les `OI_Diamond*` montent à 20 kHz, au-dessus de la PS3. Mais
     ce sont d'autres versions que sur Mac (attaque décalée de 1,5 ms, timbre différent), et l'en-tête
     d'`OI_DiamondA03` a une mauvaise longueur. Gain marginal : on les laisse au Mac ou à la PS3 par défaut.
  3. **Repli** si l'utilisateur n'a que la version Xbox : techniquement possible, mais sans bénéfice audible sur le
     Mac. Mieux vaut ne pas le proposer comme « HD ».
- **Corrections à l'import, si on lit quand même la Xbox** (par exemple pour les sons ci-dessus) :
  - retirer les **576** premiers échantillons de la sortie du décodeur, puis garder **`LoopLength`** échantillons :
    c'est le son entier, bouclable tel quel ;
  - jouer à la **fréquence de l'en-tête**, qui n'est pas standard : le mixeur rééchantillonne déjà (`son_banques.md`
    §6.1), sinon on convertit vers 48 kHz à l'import. Ne jamais forcer 11 025 ou 22 050 Hz : la hauteur serait
    faussée, jusqu'à 1,8 % pour les sons ordinaires et bien plus pour les très courts (§3) ;
  - **ne pas inverser la polarité** (contrairement à la PS3) ;
  - **gain** par son, calculé à l'import contre le Mac : en général −2 dB sur le mono, 0 sur la stéréo 22 kHz ;
  - **repères** : garder ceux du Mac et les convertir par position × `LoopLength` / `PlayLength` ; ceux de la Xbox
    sont en échantillons Mac ;
  - `OI_DiamondA03` : prendre la longueur du Mac (44 174 échantillons à 22 050 Hz, soit 88 366 à 44 109 Hz), pas
    `PlayLength` ;
  - pas de réencodage avec perte, pour les mêmes raisons que sur PS3.
- **Droits :** comme pour la PS3, rien n'est distribuable ; il ne s'agirait que d'un import depuis la copie de
  l'utilisateur.

## 7. Incertitudes

- **Origine du retard de 576 échantillons.** Mesuré avec ffmpeg 4.4. Ce décalage vient du flux (le codeur ajoute
  512 échantillons, plus 64 de décodage ?) ; un autre décodeur (vgmstream, matériel) pourrait déjà en retirer une
  partie. Il faut le remesurer si l'on change de décodeur.
- **`LoopBegin` = 384.** Son sens exact n'est pas établi. Il ne coïncide pas avec le début du son dans la sortie de
  ffmpeg ; la boucle réelle se lit comme indiqué au §3.
- **Drapeau 4 (25 sons)** des données : sens inconnu, comme sur PS3 (26 sons).
- **Bande des ambiances mono en ADPCM 22 kHz** (8,3 kHz en médiane) : seulement 10 sons dans cette classe ; le
  codeur XMA semble y couper plus bas.
- **Écoute non faite** : les artefacts du XMA à 30–40 kbit/s (bruitages mono à 11 kHz) restent à juger à l'oreille.
- La séparation des trois erreurs (§4) repose sur des médianes de petits tirages : c'est un ordre de grandeur, pas
  une mesure par son.

**Fichiers d'étude (hors dépôt, bloc-notes de la session) :**
- `audio_xbox/cmp/*_{Xbox,Mac,PS3}.wav` : sons alignés et en polarité Mac ;
- spectrogrammes `.png` de `MB_BallMap` et `VD_IN20_Murf_03_01` (fr) ;
- `sample2.jsonl` : mesures du tirage.
