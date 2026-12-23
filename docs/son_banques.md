# Son : format des banques (usnd / Hxaudio), codecs, événements, thèmes (étude du 2026-12-10)

*[English version](en/son_banques.md)*

**But.** Décrire les données de son assez précisément pour écrire le dorsal audio prévu derrière
`port/sound/r3_sound.h` (voir `docs/son_usnd.md` pour la couche vue par le jeu). Ce qui est écrit ici est prouvé
par le lecteur de référence `tools/sound/hxread.py` sur **toutes** les banques, et, pour le codec, par la lecture
du code d'usnd dans le fragment Mac (`tools/disas.py`, `mac/Rayman 3.c`) puis par émulation de ce code.

**Résumé.**
- Conteneur `.hxc` : objets sérialisés à la suite, puis un index `INDX` en fin de fichier. Tout est petit-boutiste,
  et les fichiers sont identiques sur Mac et PC (usnd retourne les octets à la lecture sur Mac).
- 61 613 objets dans 63 banques. Tous sont découpés et tous leurs liens se résolvent. 98,7 % sont compris champ
  par champ ; le reste, ce sont les 804 programmes de thème (byte-code) et un acteur.
- Le son lui-même est **hors des banques**, dans deux fichiers de RIFF mis bout à bout :
  - `Data.hos` : PCM 16 bits, chargé en mémoire ;
  - `Data.hst` : « Ubi ADPCM » 4 bits, lu en flux. C'est un G.721 modifié (classe `TAdpcm` d'usnd).
- Les 7 513 sons distincts se décodent, soit 8,4 h de son. Le décodeur est **identique bit à bit** au code
  d'origine émulé, et il retrouve l'état du codeur rangé dans 99,5 % des en-têtes de trame.
- Événements : il n'existe que deux types dans les données, « jouer » (9 969) et « arrêter » (706). La ressource
  visée est un son, un tirage aléatoire, un commutateur (matériau du sol) ou un programme de thème.
- Thèmes musicaux : un **programme** compilé pour une petite machine virtuelle d'usnd. On a le source complet du
  gestionnaire de thème, et même son listing compilé avec les noms des opcodes (`drivers/themeprog.hxb`).

## 1. Inventaire

Dossier `GAMEDATABIN/World/Sound/`. Les noms sont à ouvrir sans tenir compte de la casse : `Data.hst` sur disque,
`DATA.HST` dans les banques, `..\DATA.HST` dans `TRANS/`, minuscules sur PC.

| Fichier | Nombre | Taille | Contenu |
|---|---|---|---|
| `<NIVEAU>.HXC` | 60 (58 niveaux, `FIXE`, et `SK8_00`/`SK8_20` identiques) | 19 Mo en tout (10 Ko à 870 Ko) | banque : événements, descriptions de sons, aléatoires, commutateurs, programmes |
| `<NIVEAU>.BNH` | 60 | 3,2 Mo | manifeste texte de la banque (voir §2.6) ; **inutile au jeu** |
| `TRANS/SWAMP_60.HXC`, `TRANS/SWAMP_83.HXC` (+ `.BNH`) | 2 | 12 Ko, 3 Ko | banques de transition (sons qui survivent au changement de niveau) |
| `Data.hst` | 1 | 510 Mo | 5 696 RIFF « WAVE » Ubi ADPCM mis bout à bout (flux) |
| `Data.hos` | 1 | 41,7 Mo | 1 817 RIFF PCM 16 bits mis bout à bout (mémoire) |
| `Data/drivers/themeprog.hxc` | 1 | 3 Ko | gestionnaire de thème : programme et acteur « Themeactor » |
| `Data/drivers/themeprog.hxb` | 1 | 32 Ko | version « éditeur » du même : **source** du script et listing compilé (§4.3) |

Les niveaux `BONUSTXT` et `ENDGAME` n'ont pas de banque. Les banques `.hxc`, `.bnh`, `.hst` et `.hos` sont
identiques octet pour octet sur PC (vérifié : `cmp`).

### Ce qui est chargé, et quand

Le jeu passe des **noms logiques** à usnd. `SND_fn_bLoadBank(nom)` (0x1de750) cherche `nom.hxc` dans les dossiers
de données, dans l'ordre : `<option>` ou le dossier courant, puis `<données>BIN\World\Sound\`. Si le fichier est
là, il est mis dans une liste d'attente ; sinon la fonction écrit « Can't find the '%s' bank ! » et rend 0, sans
autre effet. `SND_fn_vFinishLoad(groupe)` charge ensuite toute la liste d'attente sous le nom de groupe (un
`CBankDesc`) et y range chaque `CEventResData` lu. `SND_fn_bUnloadBank(groupe)` défait le groupe, vide les caches
du chargeur et oublie le thème.

Une variante, `nom.bnh`, existe dans le code mais sert seulement si un réglage interne est faux. Elle lit le
manifeste texte : c'est un mode éditeur.

| Moment (code du jeu) | `LoadBank` | `FinishLoad` | Fichier réel |
|---|---|---|---|
| Chargement du fixe (`pld_fix.c`) | `fixe` | `fixe` | `FIXE.HXC` |
| Chargement d'un niveau (`pld_load.c`) | `trans\<niveau>` | `transit1` ou `transit2` (bloc de transition) | `TRANS/<NIVEAU>.HXC`, seulement pour SWAMP_60 et SWAMP_83 |
| idem | `<niveau>` | — | `<NIVEAU>.HXC` |
| idem, familles chargées (`PLD_fn_vLoadFamiliesAndActors`) | `"%d"` (n° de famille) | — | **aucun** fichier : sans effet |
| idem, acteurs « charger banque » | `"I%d"` (n° de perso) | `GAME` | **aucun** fichier : sans effet |
| Procédures d'IA 781 / 782 | texte du script | — | selon le texte (non relevé) |
| Déchargements (`pld.c`) | — | `UnloadBank("GAME")`, `("fixe")`, `("transitN")`, `("I%d")` | — |
| Initialisation d'usnd | `drivers\themeprog.hxc` (chaîne relevée dans le code, à côté de `themeprog.hxb`) | — | toujours chargé |

**Conséquence pour le dorsal :**
- les banques de famille et d'acteur des anciennes versions ont été fondues dans la banque du niveau ;
- un nom introuvable doit être ignoré en silence ;
- un événement de niveau peut aussi exister dans `FIXE` : 493 cas, sous le même identifiant et avec les mêmes
  octets. L'identifiant est global. Une table « identifiant → objet » commune à tous les groupes chargés suffit,
  avec un compteur de références par groupe pour le déchargement.

## 2. Conteneur `.hxc`

### 2.1 Disposition

```
+0      u32  décalage de l'index (= fin des objets)
+4      objets, à la suite, sans bourrage (vérifié : ils couvrent exactement [4, index[)
index   "INDX"  u32 version (= 2)  u32 nombre
        entrée × nombre :
          str   classe                       (str = u32 longueur + octets, sans zéro final)
          uuid  identifiant                  (uuid = CUUID : u32 « haut », u32 « bas »)
          u32   décalage de l'objet, u32 taille
          u32   réservé (= 0 partout)
          u32   n liens,   uuid × n          (objets référencés : ressource d'un événement, éléments…)
          u32   n langues, { 4cc langue (octets retournés : "  ed" = "de  "), u32 k, uuid × k } × n
fin de fichier juste après l'index (vérifié sur les 63 banques)
```

Chaque objet commence par `str classe` et `uuid`, qui répètent l'index (vérifié). Viennent ensuite les champs de
la classe, lus par `fv_vReadFromFlow` de la classe.

**Identifiants (`CUUID`).**
- Mot haut 1 : événement, celui que portent les données du jeu et que demande `SND_fn_pstGetBlockEventFromId`.
- Mot haut 3 : ressource (son, aléatoire, commutateur, programme).
- Le mot bas vaut `groupe << 16 | rang`. FIXE a 14 groupes (0x0b = Rayman…). Le même mot bas sert à un événement
  et à une ressource (1 087 cas) : la clé est donc le couple.
- Les données d'un son (`CPCWaveFileIdObj`) ont un identifiant de 64 bits d'allure aléatoire (`5b1d61cc:13981ec2`).

Un même identifiant a toujours le même contenu dans toutes les banques. Les 23 exceptions ne diffèrent que par le
chemin `..\DATA.HST` des banques de `TRANS/`.

### 2.2 Classes présentes (toutes banques)

| Classe | Nombre | Rôle |
|---|---|---|
| `CPCWaveFileIdObj` | 31 049 (7 513 distincts) | données d'un son : en-tête RIFF et emplacement dans `Data.hst` / `Data.hos` |
| `CPCWavResData` | 17 281 | « son » : volume, drapeaux (boucle…), lien vers ses données (ou une par langue) |
| `CEventResData` | 10 675 | événement : type, ressource, variation aléatoire, sémaphore |
| `CRandomResData` | 1 729 | tirage pondéré parmi des ressources (avec une part de silence) |
| `CProgramResData` | 804 | programme de la machine virtuelle : thèmes musicaux, gestionnaire de thème |
| `CSwitchResData` | 74 | choix par valeur de commutateur (matériau du sol) |
| `CActorResData` | 1 | `Themeactor` (`themeprog.hxc`) : acteur qui porte le gestionnaire de thème |

### 2.3 Champs par classe (après `str classe`, `uuid`)

Les offsets en `+0x..` sont ceux de l'objet en mémoire, quand le code les montre.

**`CEventResData`** (version 2). Lecteur : `fv_vReadFromFlow__Q24usnd13CEventResData` (0x254200).

| Champ | Type | Mémoire | Valeurs, sens |
|---|---|---|---|
| version | u32 | +0x10 | 2 ; nom présent si > 1 |
| nom | str | +0x14 | `Play_RSb_Helico01`, `Stop_…` |
| type | u32 | +0x28 `lType` | 0 jouer (9 969), 1 arrêter (706). Les types 2 à 6 n'apparaissent jamais. |
| ressource | uuid | +0x2c `stResData` | genre 3 |
| aléa | f32 | +0x18 | 0, 0,05, 0,1, 0,2… `mfn_bPlay` (0x1e4aa0) tire `1 + aléa × (2·rand() − 32767) / 32767` (au moins 1e-7) et le passe à la ressource : c'est un facteur de lecture, sans doute la hauteur. Les noms en `…r_` l'utilisent. |
| sémaphore | f32 | +0x1c `xSemaphore` | 0 : aucun (7 437 événements « jouer »). Sinon, n° de groupe d'exclusion : 7 = voix (2 132 événements `VO…`), 10 = jingles et musiques de pouvoir (365, dont 320 programmes), 2 à 4 = minuteries, 5, 8, 9, 11, 12 = boucles isolées (hélice, ailes…). Valeur isolée : 273 (un programme). |
| f20, f24 | f32 | +0x20, +0x24 | 1,0 partout |

**`CPCWavResData`** (version 3). Lecteur : `fv_vReadFromFlow__Q24usnd11CWavResData`.

| Champ | Type | Mémoire | Valeurs, sens |
|---|---|---|---|
| version, nom | u32, str | +0x10, +0x14 | `RSb_Helico01` |
| volume | f32 | +0x18 | en dB : 0 (médiane), jusqu'à −10 pour 99 % des sons, −100 (muet) au plus bas |
| f38 | f32 | +0x38 | 0,5 partout |
| f1c | f32 | +0x1c | 1,0 partout |
| drapeaux | u8 | +0x3c | voir ci-dessous |
| données | uuid | +0x20 | `CPCWaveFileIdObj` (son par défaut) |
| si drapeaux & 2 | u32 n, { 4cc, uuid } × n | +0x28, table `smap` | un fichier par langue : de, en, es, fr, it (3 442 sons, toujours les 5) ; choix par `CLanguageMng::f_uiGetCurrentLanguage` |

Les drapeaux, par bit :
- **1 = boucle**. Preuve : 531 des 579 sons qui bouclent sont visés par un événement « arrêter », contre 81 des
  16 702 autres. Leurs noms portent un `b` (`RSb_`, `ARb_WindBig`).
- **2 = multilingue** : le lecteur lit alors la table des langues.
- **4** : sens non établi.
- **8** : le volume 3D (atténuation par la distance) s'applique au son ; sans lui, le son n'est jamais atténué
  (`CWavResObj::f_vSet2DParams`, 0x26cd30, même test sur PC ; établi le 2026-12-11, `docs/portage_natif.md`,
  « Voix de cinématique muettes au loin » : les répliques `VD_` en 0x16 ou 0x6 ne sont pas atténuées).
- **0x10** : le panoramique s'applique au son (même fonction) ; mis à 1 par défaut pour les anciennes versions.
- **0x20** : la hauteur 3D (Doppler, `C2DParams[1]`) s'applique au son (même fonction) ; le PC l'applique sans condition
  (lu le 2026-12-11, §9).

Valeurs fréquentes : 0x1c (11 464), 0x1e (2 698), 0x14, 0x16, 0x1d…

**`CRandomResData`** (version 1).
- Champs : u32 version, **f32** (0, ou −3,04 dans 83 objets : sans doute un volume en dB), f32 part de silence,
  u32 n, puis n couples { f32 poids, uuid }.
- Les poids et la part de silence font 1 à 0,01 près, dans 1 635 objets sur 1 729.
- Une même ressource peut figurer deux fois.

**`CSwitchResData`** (version 1).
- Champs : u32 version, u32 (0), u32 n° de commutateur, u32 valeur par défaut, u32 n, puis n couples
  { u32 valeur, uuid }.
- Le commutateur vaut toujours 1 (matériau sonore) ; 35 ou 36 valeurs, défaut 33, 1, 4 ou 35.
- La valeur vient du rappel d'objet n° 8 (`fn_s32ObjectTypeAnimationSwitch`) : `mfn_bPlay` lit `SND_fn_vSetSwitchMaterial`
  ou le rappel, puis `f_poCreateResObjForValue`. C'est déjà `R3SND_PlayDesc.lSwitch`.

**`CPCWaveFileIdObj`** (version 3). Lecteur : `fv_vReadFromFlow__Q24usnd14CWaveFileIdObj`.
- Champs : u32 version, f32 volume en dB (0, −3,03 ou −4,07 ; borné par une constante du code), u8 drapeaux.
- Bit 0 = **données externes**. Il est mis partout. Le fichier suit alors, en `str` : `DATA.HOS`, `DATA.HST` ou
  `..\DATA.HST`.
- Bit 1 = **flux**. Il est mis sur tous les sons de `Data.hst` et sur aucun de `Data.hos`.
- Vient ensuite un **RIFF WAVE complet sans données**, avec ses blocs :
  - `fmt ` : codec 1 = PCM, ou 2 = **Ubi ADPCM** (et pas MS ADPCM malgré le numéro) ; canaux ; fréquence. Le reste
    décrit la sortie en PCM 16 bits.
  - `datx` : u32 taille et u32 décalage du bloc `data` dans le fichier externe ; il pointe sur les octets
    utiles.
  - `ump3` : présent pour l'ADPCM, il vaut (0, échantillons par canal).
  - `cue ` et `LIST`/`adtl` : repères (§3.3).

**`CProgramResData`** (version 9) et **`CActorResData`** (version 2) : voir §4.3.

### 2.4 Données externes

`Data.hst` et `Data.hos` sont des RIFF mis bout à bout. Chaque `datx` pointe sur le bloc `data` d'un de ces RIFF :
on vérifie que le `RIFF` commence toujours 0x2c octets plus tôt (`fmt ` puis `data` ; les repères éventuels
suivent les données), dans les 7 513 cas, et que les sons couvrent tout le fichier. Le dorsal n'a pas besoin de lire ces en-têtes RIFF : `fmt `, `datx` et les repères sont dans la
banque.

| Fichier | Sons | Formats (canaux, Hz) | Durée |
|---|---|---|---|
| `Data.hos` | 1 817 | PCM 16 bits petit-boutiste : mono 11 025 (1 783), mono 22 050 (25), stéréo 11 025 / 22 050 (8), mono 44 100 (1) | 30 min |
| `Data.hst` | 5 696 | Ubi ADPCM 4 bits : mono 22 050 (3 734), stéréo 22 050 (1 919), mono 11 025 (38), mono 44 100 (5) | 476 min |

En PCM, l'ordre des octets se vérifie ainsi : l'énergie de la différence première, rapportée à celle du signal,
vaut 0,42 en médiane si on lit en petit-boutiste, et 1,98 si on lit à l'envers. Un bruit blanc donne 2.

### 2.5 Ordre des octets

Tout est **petit-boutiste**, y compris les mots du flux ADPCM. Le Mac retourne les octets à la lecture :
`CFlowContextManager::f_bGetSwapWhenReading`, `ApplyTemplate`, `_USwapBlock32`.

### 2.6 Manifeste `.bnh`

Une ligne par événement ou ressource nommée (genres 1 et 3), par exemple :
`cuuid( 0x00000001, 0x000b0000 ) * fixe yes * level  no * transition  no * file Play_RSb_Helico01`.
- Les identifiants sont tous dans le `.hxc` (vérifié).
- Les drapeaux disent à quel groupe la banque appartient : `fixe` pour FIXE, `level` pour les niveaux,
  `transition` pour TRANS.

Le jeu ne s'en sert pas : voir le mode `.bnh` du §1.

## 3. Codecs

### 3.1 PCM (`Data.hos`)

Signé, 16 bits, petit-boutiste, entrelacé. Le nombre d'échantillons vaut taille / (2 × canaux). Les tailles sont
toutes cohérentes.

### 3.2 Ubi ADPCM 4 bits (`Data.hst`, classe `TAdpcm`)

Code relu :
- `GetDataSample__6TAdpcm` (0x20e680) : trames, en-têtes, position ;
- `Decoder__6TAdpcm` (0x20f900) : sous-trame, stéréo ;
- `unpack_input_mac` (0x210220) et `unpack_input` (0x2107b0) : codes ;
- `my_g721_dec_mac_nonASM` (0x210370) : un code donne un échantillon.

Tables dans les données, de +0x1b278 à +0x1b538.

**Bloc `data` :**

```
en-tête 48 octets (u32 ×12) :
  +0x00 signature = 8          +0x04 nombre de valeurs int16 (échantillons × canaux)
  +0x08 nombre de sous-trames  +0x0c codes de la dernière sous-trame
  +0x10 codes par sous-trame (1536, tous canaux)    +0x14 sous-trames par trame (2)
  +0x18 non lu (déchet)        +0x1c 1 = stéréo en milieu/côté (M/S)
  +0x20 0                      +0x24 bits par code (4)
  +0x28 mode (1 : G.721 4 bits ; 2 : variante 6 bits ADPCM_fast_dec, absente des données)
  +0x2c canaux (1 ou 2 ; le code admet 4 et 6)
puis, pour chaque trame :
  en-tête de canal 52 octets × canaux  (état du codeur : s32 pas, s32 sez1, s32 sez2, s16 a1, s16 a2, 2×s16,
                                        s16 b[4], s16 sr1, s16 sr2, 2×s16, s16 dq[5], s16 ; +0 vaut 2)
  sous-trames (×2) : codes × 4 / 8 octets + 1 octet de réserve
taille = 48 + trames × 52 × canaux + Σ (codes × 4 / 8 + 1)
  (égale au bloc pour 5 675 sons ; les 21 autres, très courts, ont du bourrage en plus)
```

**Codes.**
- La sous-trame se lit en mots de 32 bits petit-boutistes, depuis le bit de poids fort : le 1er code est le quartet
  haut de l'octet +3.
- Un dernier mot incomplet de r octets est pris dans les r octets de poids fort du mot de 4 octets qui commence là.
  Les octets suivants sont lus tels quels : ils donnent le dernier code quand le nombre de codes est impair, et
  c'est à quoi sert l'octet de réserve.
- En stéréo, les codes alternent canal 0, canal 1.

**Échantillon** (`my_g721_dec`, état de 52 octets, `d = code − 7`) :

```
se  = (a1·sr1 + a2·sr2) >> 10            sez = (Σ b[i]·dq[i], i<4) >> 10
y   = pas + PAS[|d|]   e = y >> 8        dq = e>0 ? ±((MANT[(y−(e<<8))>>3] << e) >> 10) : 0   (signe de d)
sr  = sez + dq + se                      → sortie (tronquée à 16 bits)
pas = clamp((246·pas + ADAPT[|d|]) >> 8, 271, 2560)
p = dq + sez ; décalages : dq[4..1] ← dq[3..0], dq[0] ← dq ; sr2 ← sr1 ; sr1 ← sr
si p ≠ 0 : a1 = (255·a1 + 3072·sg(p)·sg(dq[1]+sez1)) >> 8
           a2 = (254·a2 + 2·(1024·sg(p)·sg(dq[2]+sez2) − sg(dq[1]+sez1)·f(a1)·sg(dq[0]+sez))) >> 8,  f(a1)=clamp(4·a1,±2048)
sinon      a1 = 255·a1 >> 8, a2 = 254·a2 >> 8
a2 = clamp(a2, ±768) ; a1 = min(a1, 960 − a2)  (la borne basse du code d'origine est sans effet : a2 < a2 − 960)
b[k] = clamp(255·b[k] + 2048·sg(dq[0])·sg(dq[k+1]), int16) >> 8 ;  sez2 ← sez1 ← sez ;  sg(0) = +1
PAS   = {−1e8, 8, 269, 425, 545, 645, 745, 850, −1536}     (|d| = 8 déborde sur la table suivante)
ADAPT = {−1536, 2314, 5243, 8192, 14336, 25354, 45445, 143626, −1e8}
MANT  = {1024, 1031, 1053, … 2007} (33 valeurs, ≈ 1024·2^(i/32))
```

**Trames.**
- L'état n'est chargé que du **premier** en-tête de trame (drapeau +121 de `TAdpcm`). Les en-têtes suivants sont
  lus puis ignorés, sauf après un `SetPosSmp`, c'est-à-dire un repositionnement : ce sont des points de reprise.
- Le 1er échantillon de chaque canal est remplacé par le mot +8 de son premier en-tête, qui vaut 0 en pratique.

**Stéréo.**
- Avec +0x1c = 1 (tous les sons stéréo) : G = sat(M + S), D = sat(M − S). M est le canal 0 décodé, S le canal 1.
- L'ordre G/D est déduit de la forme « petit-boutiste » des mots ; sur Mac, les paires d'int16 passent par des
  mots de 32 bits, ce qui n'a pas été suivi.

**Preuves.**
1. **Émulation du code d'origine** (unicorn, `tools/pefemu.py`) :
   - `my_g721_dec_mac_nonASM` : 3 072 codes réels et 20 000 états aléatoires donnent sortie et état identiques
     bit à bit ;
   - `unpack_input_mac` : 300 tampons de tailles 1 à 1 536 codes, tous les restes, dépaquetage identique.
   Les scripts sont dans le bloc-notes de l'étude ; `tools/pefemu.py` suffit pour les refaire.
2. **État du codeur.**
   - Le codeur a rangé son état au début de chaque trame. Le décodeur, en lecture continue, retrouve cet état bit à
     bit pour 517 989 des 520 355 en-têtes suivants, soit 99,55 %.
   - Les 2 366 autres (dans 831 sons) diffèrent de quelques unités sur a1, a2, sr1 et sr2, puis l'état se recale.
     C'est un écart du codeur : le code du jeu, émulé, donne le même résultat que le décodeur.
   - Avec un ordre de quartets ou d'octets faux, **tous** les en-têtes diffèrent.
3. **Cohérence.**
   - Les 5 696 sons donnent exactement le nombre de valeurs de l'en-tête et de `ump3`.
   - Saturation : 499 échantillons sur 956 millions sont à ±32 767.
   - Crête médiane : 26 300.
   - Énergie de la différence première rapportée à l'énergie : médiane 0,135, 99ᵉ centile 0,66. Un bruit blanc
     donne 2, donc le spectre est bien celui de sons réels, avec peu d'aigus.
   - Un thème connu : les parties de `BALLMAP` (`MV_Rm_01SnipeA`…) sont des stéréo de 8 à 17 s.
4. **Les deux mises en œuvre concordent** : le C (`tools/sound/ubiadpcm.c`) et le Python (`hxread.py`) donnent
   les mêmes valeurs sur 85 sons sur 85.

### 3.3 Repères

Ils sont dans les blocs `cue ` et `LIST`/`adtl` du RIFF que porte la banque : position en échantillons et
étiquette `labl`.
- **Dialogues** (`VD_…`, 1 798 sons) : étiquettes `A` à `F` placées au fil de la phrase. Ce sont les phonèmes que
  le jeu lit dans `SND_g_cLastMarker` pour **synchroniser les lèvres** (`lips_v7.c`).
- **Musique** (`MG_…`, 1 407 sons) : étiquettes `1` et `2`, et quelques noms (`Mback001`). Ce sont les marqueurs
  musicaux que le gestionnaire de thème transmet par `hOnMarker` → `sMarker`.

## 4. Événements, ressources, thème

### 4.1 Chaîne de résolution

```
données du jeu : identifiant d'événement (genre 1)
  → SND_fn_pstGetBlockEventFromId → CEventResData (type, sémaphore, aléa)
    → ressource (genre 3) :
        CPCWavResData   → (langue) → CPCWaveFileIdObj → Data.hos (PCM, mémoire) | Data.hst (ADPCM, flux)
        CRandomResData  → tirage pondéré (ou silence) → une ressource
        CSwitchResData  → valeur du commutateur 1 (matériau) → une ressource
        CProgramResData → thème : programme lancé sur le gestionnaire de thème (§4.3)
```

Cibles des 10 675 événements : 8 037 sons, 1 785 aléatoires, 779 programmes, 74 commutateurs. Un « arrêter » vise
la même ressource que le « jouer » correspondant. **`mfn_bPlay` (0x1e4aa0) :**
- refuse si `fn_bIsResourcesAllowed` dit non ;
- résout un commutateur ;
- crée un objet de lecture (`CResObj`) qu'il chaîne au canal ;
- applique l'aléa ;
- le type 6, « jouer l'événement que désigne le jeu », est géré mais absent des données.

**Conventions de nom** (utiles pour le débogage, pas pour le dorsal) :
- `Play_`/`Stop_` + famille ;
- `RS` Rayman son, `VO` voix, `VD` dialogue, `MJ` jingle, `MV`/`MB`/`MS`/`MF` musiques, `A*` ambiances ;
- lettre de mode : `b` boucle, `r` aléa, `t` thème, `s` commutateur.

### 4.2 Ce que le dorsal doit rendre pour `R3SND_GetEventInfo`

- `lType` : le champ type.
- `xSemaphore` : le champ +0x1c.
- `ulResId` : le mot bas de la ressource, qui est unique parmi le genre 3.
- `bLoop` : drapeau 1 (bit 0) pour un son. Pour un aléatoire ou un commutateur, il dépend de l'élément tiré.
- `bIsTheme` : la ressource est un programme qui contient le gestionnaire `OnIsTheme`. C'est le cas des 803
  programmes de niveau (804 programmes en tout : ces 803 et le gestionnaire de `themeprog.hxc`).

### 4.3 Thèmes musicaux : programmes et gestionnaire

**La machine virtuelle d'usnd.**
- Un `CProgramResData` (version 9) contient :
  - un en-tête de 26 mots : tailles, sections `Init`/`Destroy`/`PreDestr`, nombre de gestionnaires, taille des
    globales…
  - du **byte-code** ;
  - une table de chaînes : noms des gestionnaires appelés ou fournis.
- Instruction : u16 opcode, puis des opérandes ; chaque opérande est un u16 de genre suivi de sa charge. Genres :
  - 7 : variable globale du programme, u32 décalage ;
  - 1 : entier littéral ;
  - 2 : flottant littéral ;
  - 4 : booléen littéral ;
  - 17 : pointeur de gestionnaire ;
  - 0x45 : **uuid littéral** d'une ressource, ce qui est la façon dont un thème désigne ses parties.
- `themeprog.hxb` donne le listing compilé `BinOutput` du gestionnaire. Exemples d'opcodes :
  - 3 `Jmp`, 5 `JmpFalse` ;
  - 16 `AssignInt`, 18 `AssignFloat`, 95 `AssignObj`, 98 `AssignBool`, 100 `AssignNULLObj` ;
  - 25 `MulFloat`, 28 `SubFloat`, 31 `DivFloat`, 33 `EqInt`, 35 `EqFloat`, 145 `EqBool`, 147 et 148 `EqNullObj` ;
  - 71 `PushInt`, 73 `PushFloat`, 77 `PushHandlerPtr`, 78 `PushObj`, 150 `PushRef` ;
  - 99 `ProgHdlrCall`, 109 `HdlrCall`, 110 `MethodCall`, 135 `RetHdlr` ;
  - 112 `Int2Float`, 122 `IncFloat`, 129 `AddSPImm`, 130 `SubSPImm`, 131 `StoreBPImm`.
  Il y en a une quarantaine, et le numéro de chaque instruction est celui du listing.

**Le gestionnaire de thème** (`drivers/themeprog.hxc`). Le source est dans `themeprog.hxb`, à côté du listing (environ
300 lignes, en clair).
- L'acteur `Themeactor` porte deux variables : `oThemeManager` (Program) et `sMarker` (string, valeur initiale
  `"Toto"`).
- Un thème joué appelle `oThemeManager.SetNewTheme(this)`. Le gestionnaire procède ainsi :
  - il demande au thème `GetNextPart(out Wave, out int transition)` (0 : fondu, 1 : fin de partie),
    `GetThemeVolume` et `GetFadeLength` (en dixièmes de seconde) ;
  - il joue la partie avec `SetEndNotif(OnEndPart)` et `SetAllSyncMarkers(hOnMarker)` ;
  - à la fin d'une partie, `DoTransition` enchaîne la suivante ;
  - pour changer de thème en mode fondu, une minuterie de 100 ms (`iSetTimer`) baisse le volume de
    `(5/n · pas)²` dB jusqu'à −25 dB, puis le thème change ;
  - `OnStop` joue la partie de sortie (`GetOutroPart`) si elle existe, sinon il arrête ;
  - `ReInit` coupe tout ;
  - un marqueur rencontré écrit son nom dans `sMarker`.
- Méthodes d'objet son que la VM doit fournir : `Play`, `Stop`, `Pause`, `SetVolume`, `SetEndNotif`,
  `SetAllSyncMarkers`, `DoTransition` (enchaînement sans trou) ; et sur `this` : `iSetTimer`, `KillTimer`.

**Les 803 thèmes de niveau** (803 programmes répartis dans 59 banques, 264 thèmes distincts : un même thème est
recopié dans chaque banque qui l'emploie ; recompté le 2026-12-12 avec `hxread.py`) sortent pour la plupart d'un
**même modèle** : 664 programmes le suivent exactement, 97 en sont une variante de 661 octets (une seule partie,
aucune donnée de partie dans le corps), et 42 sont écrits à la main, de 3 à 18 Ko (Intro_10 à Intro_20, Sk8_00 à
Sk8_20, Menu_00, Staff, Tower_40 ; par exemple `Play_MIt_Mur_01Flight`, ci-dessous). Le modèle :
- mêmes chaînes : `OnIsTheme`, `GetThemeVolume`, `GetFadeLength`, `GetNextPart`, `GetOutroPart`, `OnStop`,
  `oThemeManager`, `SetNewTheme` ;
- la taille ne dépend que du nombre de parties : 809 octets pour 1 ou 2 parties, puis 148 octets de plus par
  partie (3 029 octets pour 17 parties) ;
- d'un programme à l'autre de même taille, seuls changent les uuid des parties (au plus 7 octets variables pour
  1 partie), et un octet de paramètre (sur les thèmes d'une partie : 1 dans 387 cas, 0 dans 27). C'est sans
  doute le type de transition.
- Les parties sont les liens de l'index (des `CPCWavResData`, et 4 fois un aléatoire).

Le déroulé de `GetNextPart` pour plusieurs parties n'a pas été lu à la main : la machine virtuelle du dorsal SDL3
exécute le byte-code tel quel (les 803 programmes, y compris les 42 écrits à la main), ce qui dispense de le lire.


**Dorsal SDL3 (2026-12-10)** : il reprend ce gestionnaire. Un seul thème est audible. Un thème demandé pendant qu'un
autre joue attend, muet mais en cours pour le jeu. Selon la transition de la partie en cours : fondu (OnTimer :
100 ms × (GetFadeLength + 1), volume − (5/n·(j−1))² dB, puis arrêt et départ du nouveau) ou relève à la fin de la
partie (OnEndPart, sans trou). Un thème qui attendait est remplacé par le suivant. Arrêter le thème en attente ou le
thème audible arrête l'audible (OnStop). GetThemeVolume donne le volume du thème. Marqueurs : faits (sMarker). **Partie de sortie (2026-12-11)** :
`GetOutroPart` est vide (AssignNULLObj) dans 795 des 803 thèmes ; 8 thèmes (Ship_Map, Swamp_60) créent une sortie.
À l'arrêt du thème audible, comme `OnStop`/`OnOutro`/`OnEndOutro` de themeprog : le thème est fini pour le jeu, sa
partie en cours va à son terme, la sortie suit sans trou, puis la voix finit ; un thème demandé pendant la sortie
attend sa fin. Vérifié par tools/sound/sndtest.c (Swamp_60, 0x000a0024 : silence 7,1 s après l'arrêt). Pause générale du jeu (`SND_fn_vPauseSound` : menu de pause, perte du
focus) pendant la sortie : la sortie continue. La pause passe par les instances des acteurs (`r3snd_bExecuteExtra`),
et l'instance du thème a disparu à l'arrêt ; dans l'original aussi, la sortie appartient au gestionnaire de thème
et non à un acteur, donc rien n'indique qu'elle y était mise en pause : laissé tel quel (8 thèmes, quelques
secondes). Exemple : `Play_MIt_Mur_01Flight` (programme de 4 405 octets, hors modèle) enchaîne 27 états puis
revient à l'état 2 ; il ne finit jamais seul.
## 5. Lecteur de référence : `tools/sound/hxread.py`

```
tools/sound/hxread.py liste FIXE [--tout]          index et objets
tools/sound/hxread.py evenements BALLMAP           événements et leur chaîne de résolution
tools/sound/hxread.py extraire FIXE DOSSIER [--filtre MOTIF] [--max N]   WAV 16 bits (un par langue)
tools/sound/hxread.py programme BALLMAP [ID]       programmes : en-tête, chaînes, liens, octets
tools/sound/hxread.py mesure [--tout]              mesures ci-dessous
```

- Données : `$R3_SON`, sinon l'installation Mac de r3env. Les WAV vont dans le dossier donné ou `$R3_SON_SORTIE`,
  **pas dans le dépôt**.
- Le décodeur ADPCM existe en Python (lisible, lent) et en C, `tools/sound/ubiadpcm.c`. Le C est compilé à la volée
  dans `$TMPDIR` et chargé par ctypes ; il servira de base au dorsal.

**Mesure complète** (`mesure --tout`, 26 s) :

| Mesure | Résultat |
|---|---|
| Banques lues sans erreur, objets couvrant exactement le fichier | 63 / 63 |
| Objets découpés / compris champ par champ | 61 613 / 60 808 (98,7 %) ; reste : 804 programmes, 1 acteur |
| Liens de l'index et des langues résolus dans leur banque | 52 691 / 52 691 |
| Sons distincts décodés | 7 513 / 7 513 (5 696 ADPCM, 476 min ; 1 817 PCM, 30 min) |
| Longueur décodée = en-tête et `ump3` | 5 696 / 5 696 |
| En-têtes de trame égaux bit à bit à l'état décodé | 99,55 % (écarts : codeur, §3.2) |
| Saturation | 0,00005 % des échantillons |

Sons extraits pour écoute ultérieure, hors du dépôt : `extraire FIXE <dossier>`, 400 WAV (dont toutes les langues
des voix).

## 6. Plan du dorsal SDL3 (`port/sound/sdl3/`, derrière `r3_sound.h`)

### 6.1 Ce qu'il faut

| Bloc | Contenu | Taille estimée |
|---|---|---|
| Lecteur de banques | index, 7 classes, table globale `(genre, mot bas) → objet` avec compte par groupe (`fixe`, `transitN`, `GAME`), noms sans casse, banques absentes ignorées | 500 lignes C |
| Données | `Data.hos` lu une fois (42 Mo) ou à la demande avec un cache ; `Data.hst` ouvert en flux, avec un lecteur par voix | 150 |
| Décodeurs | PCM ; Ubi ADPCM d'après `ubiadpcm.c`, à mettre en flux : décoder sous-trame par sous-trame (1 536 codes), garder l'état ; repositionnement par l'en-tête de trame | 250 |
| Ressources | son (volume dB, boucle, langue), aléatoire (tirage, silence), commutateur (`lSwitch`), aléa de hauteur de l'événement | 200 |
| Mixeur | voix → rééchantillonnage (11 025, 22 050 ou 44 100 Hz vers 44 100 ; linéaire, ou SDL_AudioStream par voix) → gain (dB de l'objet, du son, de l'événement, du bus) → panoramique → somme en flottants → `SDL_AudioStream` de sortie. Le fil audio de SDL tire ; `R3SND_Update` pousse l'état sous verrou | 400 |
| Bus | 5 lignes en dB (`R3SND_SetBusVolume`), jingles déjà faits par la colle | 30 |
| 3D | gain par distance (8 → 64 par défaut, ou atténuation de l'objet), panoramique d'après la direction vue du micro le plus proche, `bAudible`, coupure du panoramique (`R3SND_SetPan`). Doppler inutile : vide dans le portage Mac | 150 |
| Repères | phonèmes `A`–`F` des dialogues, marqueurs musicaux : rendus par `R3SND_PollMarker` quand la position de lecture les passe | 80 |
| Thèmes | **option A, recommandée** : petite VM (≈ 40 opcodes connus par le listing, appels de gestionnaire, pile, minuteries) qui exécute `themeprog.hxc` et les programmes de niveau tels quels ; **option B** : gestionnaire réécrit en C d'après le source (300 lignes) et lecture des thèmes par motif (parties = liens, paramètre de transition) ; plus court, mais fragile si un modèle diffère | A : 700–900 ; B : 350 |
| Tests | relecture des banques, décodage comparé aux WAV de `hxread.py` (CRC), scénario « niveau » au banc | 200 |

**Estimation : 2 500 à 3 000 lignes de C, soit environ 2 à 3 semaines.** Ordre conseillé :
1. banques et PCM ;
2. ADPCM en flux ;
3. mixeur et bus ;
4. ressources ;
5. 3D ;
6. thèmes ;
7. repères.

Les sons « plats » (menus, musique en partie unique) sont audibles dès l'étape 3.

### 6.1 bis État (2026-12-10) : étape 1 faite

- `port/sound/common/` (C standard seulement) : `r3snd_bank` (banques, groupes, table des objets, cache compté des
  données, noms sans casse par un résolveur du dorsal), `r3snd_dec` (PCM et Ubi ADPCM **en flux**, sous-trame par
  sous-trame ; identique à `ubiadpcm.c` sur les 5 696 sons de `Data.hst`, lus par morceaux de 777 images),
  `r3snd_res` (événement → son : langue, tirage, commutateur, aléa, gain).
- `port/sound/sdl3/` : `R3_SOUND=sdl3`. Mixeur flottant dans le rappel d'un `SDL_AudioStream` ; voir l'en-tête du
  fichier. `port/sound/sdl3/r3snd_common.c` inclut la partie commune (build.sh ne compile que le dossier du dorsal).
- Thèmes : première partie (premier lien du programme) jouée en boucle jusqu'à l'arrêt. La VM est l'étape 2.
  **Dépassé** : la VM est faite depuis (§4.3, « Dorsal SDL3 (2026-12-10) » ; partie de sortie le 2026-12-11).
- Test : `tools/sound/sndtest.sh SORTIE` (hors ligne, sans haut-parleur ; Mac, PC, périphérique SDL `dummy`).

### 6.2 Ce qui manque à `r3_sound.h`

Ajouté le 2026-12-10 : `R3SND_SetLanguage`, `R3SND_StopVoiceMode` (doux / immédiat), `R3SND_StopAll`, contrat
« banque absente : 0 sans erreur » et règle du dossier `drivers`. Marqueurs musicaux faits le 2026-12-11 (ci-dessous).


- **Langue des voix** : il faut `R3SND_SetLanguage(fr|en|de|es|it)`, ou que le dorsal lise le réglage du jeu,
  pour choisir l'entrée `CPCWavResData` multilingue.
- **Identifiants de 64 bits** : `ulEventId` sur 32 bits suffit (genre 1 implicite, mot bas unique). `ulResId` doit
  rester « mot bas du genre 3 ». Les données des sons (uuid aléatoires de 64 bits) restent internes au dorsal.
- **Thème** : rien à ajouter pour lancer un thème (c'est un `R3SND_Play` sur un programme). Mais :
  - `bLoop` n'a pas de sens pour un thème, dont la fin n'arrive que par un arrêt ;
  - l'arrêt d'un thème doit passer par `OnStop` (sortie musicale), pas par une coupure : `R3SND_StopVoice` doit
    pouvoir être « doux » ;
  - `ReInit` correspond à l'arrêt général (`SND_fn_vKillAllObjectSound`). Il faut un `R3SND_StopAll`, ou un
    drapeau sur `StopVoice`.
- **Marqueurs musicaux** (fait le 2026-12-11) : `R3SND_Marker` porte l'étiquette (`szLabel`, 32 octets). Tout
  repère d'une partie du thème audible est un `R3SND_MARKER_MUSIC` (le gestionnaire range chaque repère dans
  `sMarker`, quelle que soit l'étiquette) ; un thème en attente n'en rend aucun avant son départ. Il n'y a pas de
  conversion en entier : le jeu reçoit la chaîne dans les tampons des emplacements (son_usnd.md, § Marqueurs).
- **Volume par événement** : `SND_fn_vChangeVolumeSound` est vide dans le portage Mac. Rien à ajouter.
- **Taux d'échantillonnage** des sons : interne au dorsal.
- **Chemins** : `R3SND_LoadBank` reçoit `trans\<niveau>` et des noms sans fichier (`12`, `I34`). Le contrat doit
  dire « 0 sans erreur si absent ». Il faut aussi le dossier `drivers` pour `themeprog.hxc`, qui n'est pas sous
  `World\Sound` : soit un `R3SND_AddDataDirectory` supplémentaire par la colle, soit une règle fixe du dorsal.
- **Fil** : `R3SND_Update` est appelé par le fil du jeu ; les fins de voix et les marqueurs doivent être relevés
  sous verrou depuis le fil audio de SDL. C'est prévu par le contrat (« un dorsal qui mixe dans son propre fil se
  protège lui-même »).

## Mac et PC : mêmes fichiers (vérifié le 2026-12-10)

Empreintes SHA-1 de tous les fichiers de son des deux versions (Mac 1.0.2 `Data/`, PC `Gamedatabin/` et le dossier
`Drivers` extrait de l'installateur PC) : les 122 fichiers `.hxc`, `.bnh`, `Data.hst` et `Data.hos` présents des deux
côtés sont **identiques octet pour octet**, ainsi que `drivers/themeprog.hxc` (3 261 octets). Seul
`themeprog.hxb` (source et listing du gestionnaire de thème) n'existe que sur Mac : l'installateur PC ne le contient
pas, alors que `Rayman3.exe` cite son nom ; le jeu PC fonctionne donc sans lui, et le dorsal ne doit pas en dépendre.
Le format est par conséquent le même ; seul le code de décodage diffère (ordre des paires d'échantillons en mémoire
sur Mac, §7), sans effet pour un décodeur qui lit les octets du fichier. Noms : casse mélangée sur PC
(`ballmap.bnh`, `Fact_22.bnh`, `Data.hos`), majuscules sur Mac : le portage doit ouvrir ces fichiers sans tenir compte
de la casse.

## 7. Particularités de l'original

À reporter dans `docs/bugs_originaux.md` si on le souhaite.
- `my_g721_dec` : la borne basse de a1 compare a2 à a2 − 960 et n'agit donc jamais.
- `unpack_input_mac` : pour une sous-trame finale de 4k + 1 ou 4k + 2 octets, le mot final est lu au-delà des
  octets de la sous-trame, dans un reste de tampon. Cela touche au plus les 2 à 4 derniers codes d'un son.
  `hxread.py` et `ubiadpcm.c` y mettent des zéros.
- `GetDataSample` : le 1er échantillon de chaque canal est remplacé par le mot +8 du 1er en-tête (0 en pratique).
- `TAdpcm::Decoder` sur Mac range deux int16 dans un mot de 32 bits par `a | b << 16`. Sur un processeur
  gros-boutiste, cela inverse l'ordre de chaque paire d'échantillons en mémoire, sauf traitement en aval, qui n'a
  pas été suivi. Le PC, lui, est dans l'ordre naturel.
- Le codeur a laissé dans 0,45 % des en-têtes de trame un état légèrement différent de celui que le décodeur
  calcule. C'est sans effet en lecture continue, et minime après un repositionnement.

## 8. Incertitudes

- Rôle exact de plusieurs champs :
  - drapeau 4 des sons (8, 0x10 et 0x20 sont établis, §2) ;
  - f38 = 0,5 et f1c = 1,0 des sons ;
  - f20 et f24 des événements ;
  - premier flottant des aléatoires.
  Leurs valeurs sont relevées sur toutes les banques, mais leur effet n'est lu qu'en partie.
- L'aléa des événements est-il une hauteur, un volume, ou les deux ? Le tirage est relu, pas sa destination
  (appel indirect).
- Le déroulé du byte-code des thèmes à plusieurs parties n'a pas été lu, mais il est exécuté tel quel par la VM
  (§4.3) : ce n'est plus un obstacle.
- L'ordre G/D de la stéréo sur Mac (voir §7).
- Les noms de banques passés par les procédures d'IA 781 et 782.

## 9. Version HD (PS3)

Les banques `.HX3` de Rayman 3 HD (mêmes objets, gros-boutistes, données en ATRAC3 48 kHz) et leur usage possible
pour un mode « sons HD » : `docs/son_hd.md`, lecteur `tools/sound/hx3read.py`.

**Drapeaux 3D de `CPCWavResData`** (`f_vSet2DParams`, 0x26cd30 ; PC vers 0x41C02x) : 8 = volume 3D appliqué (sans lui,
le son garde son volume à toute distance : répliques `VD_` en 0x6 ou 0x16, `RSb_Helico01` en 0x15) ; 0x10 =
panoramique 3D ; 0x20 = hauteur 3D (Doppler) sur Mac, appliquée sans condition sur PC. Une partie de thème peut durer
moins d'une image du jeu (`005b0131`, 10 échantillons, Intro_20) : le dorsal rend du silence en attendant la partie suivante
au lieu de finir le thème.
