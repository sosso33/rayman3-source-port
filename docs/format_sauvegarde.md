# Format des sauvegardes de Rayman 3 (fichiers `.sav`, version Mac 1.0.2)

*[English version](en/format_sauvegarde.md)*

Établi d'après le code (`src/sav2/sav2.c` : `SAV2_fn_bSaveAllOnDisk`, `fn_vMyFinishWrite`, `SAV2_fn_bReadAllFromDisk`,
`SAV2_fn_bReadHeaderFromDisk`), la bibliothèque du portage (ZonicLib : `CByteSwap`), les gabarits de byte-swap du
portage (`include/r3_templates.json`) et les cinq sauvegardes du joueur. Outil : `tools/savetool.py` (`dump`,
`write`, `check`).

## Emplacement et nom

`<dossier des sauvegardes>\<nom>.sav` (`fn_szGetSaveGameDataPath`, format `"%s\\%s.sav"`) ; sur Mac :
`~/Library/Preferences/UbiSoft/Rayman 3/Saved/`. Le nom est celui de la partie (`M2D_g_szPlayerGameName`, saisi au
menu) : 9 caractères au plus (`SAV2_fn_bSaveAllOnDisk` refuse 10 ou plus), « ODI » s'il est vide. La liste des parties
est faite par `SAV2_fn_bActualizeExistingSave` (`*.sav`, noms sans extension).
Portage natif : `<R3_USER_DIR>/SaveGame/<nom>.sav`, même format que le Mac (les fichiers Mac s'y relisent tels
quels). La grille de saisie du menu n'a que 5 cases : le nom saisi fait 5 caractères au plus.

## Couche 1 : chiffrement et compression

```
+0   4 octets   clé ^ 0xA55AA55A, petit-boutiste
+4   paquets jusqu'à la fin du fichier
```

- **Clé** : `rand() | 0x80018001` à chaque écriture (`rand` de la MSL : 15 bits ; les bits 0, 15, 16 et 31 sont
  toujours posés). L'heure est lue (`GetLocalTime`) mais pas utilisée.
- **Chiffrement** : avant CHAQUE octet écrit ou lu après la clé (en-têtes de paquet compris), la clé est tournée de
  29 bits à gauche (3 à droite) ; l'octet est combiné par ou exclusif avec l'octet faible de la clé.
- **Paquets** (`fn_vMyFinishWrite`) : un octet d'en-tête `h` (chiffré), puis
  - `h & 0x80` posé : `h & 0x7f` octets de données, écrits **du dernier au premier** ;
  - sinon : `h` octets nuls à insérer (rien ne suit).
  L'écriture alterne strictement une plage d'octets nuls et une plage d'octets non nuls, en commençant par les nuls,
  127 octets au plus par paquet (une plage plus longue continue dans un paquet du même genre) ; une plage vide donne un
  paquet vide (`00` ou `80`). Le fichier se termine donc toujours par un paquet `80` vide. Ce découpage est
  déterministe : avec la même clé, le même contenu redonne exactement le même fichier.
- La lecture décode tout le fichier dans un tampon de 1024 octets **jamais agrandi** (bug : un contenu de plus de 1024
  octets déborde du tampon ; les sauvegardes du jeu se décodent en 510 octets).

Les fonctions `fn_vEncrypt`, `fn_vXorEncrypt`, `fn_vEncodeKey`, `fn_iAppendKey` (`src/ai_engine/menu.c`) ne servent
pas au fichier : elles fabriquent le **code de fin de partie** affiché au joueur (`M2D_g_szEndCode`), à partir des
scores, du nombre de cages et de la clé `aForKeyAlgo[3]` de l'en-tête ci-dessous.

## Couche 2 : contenu décodé

```
+0     232 octets   en-tête SAV2_tdstHeader (données fixes, SAV2_g_stList.stFixed)
+232   36 octets    options du jeu tdstGameOptions (GAM_g_stOptions)
+268   champs déclarés, l'un après l'autre
       1 octet nul (fin)
```

### Ordre des octets

Le portage Mac **garde le format du PC** : tous les entiers et réels sont en petit-boutiste. Il retourne les octets
par la classe `CByteSwap` de ZonicLib (méthodes statiques, écrites `R3_ByteSwap…` dans `src/platform/r3_port.h`) :

| Fonction | Effet (désassemblée dans ZonicLib) |
|---|---|
| `ByteSwapDataBlock(p, taille, nombre)` (0x93ee0) | retourne sur place `nombre` éléments de `taille` octets si `taille` vaut 2, 3, 4 ou 8 ; rien sinon (taille 1 comprise) |
| `fread(p, taille, nombre, f)` (0x94090) | `fread`, puis `ByteSwapDataBlock(p, taille, nombre)` ; rend le résultat de `fread` |
| `ApplyTemplate(p, gabarit, nombre, profondeur)` (0x94130) | retourne les champs de `nombre` structures d'après un gabarit (suite de mots : type, taille, nombre de chaque champ ; voir `tools/templates.py`) ; `profondeur` ne sert qu'au journal de la bibliothèque |

Sur un hôte petit-boutiste ces fonctions ne feraient rien. Exceptions propres au Mac (les fichiers Mac et PC ne sont
donc pas toujours échangeables) :
- **vecteurs** : copiés tels quels, sans retournement : gros-boutistes dans un fichier écrit sur Mac ;
- **noms et chaînes de 2 ou 4 octets** (zéro final compris, donc 1 ou 3 caractères) : la macro de copie d'une valeur
  retourne les valeurs de 1, 2 ou 4 octets, y compris les chaînes ; ces noms sont écrits à l'envers sur Mac (et relus
  correctement par le Mac). Aucun champ du jeu n'est concerné (noms de 13, 17 et 11 caractères).

### En-tête `SAV2_tdstHeader` (232 octets ; noms du gabarit du portage)

| Déc. | Champ | Type | Contenu (écriture : `SAV2_fn_bSaveAllOnDisk` ; lecture : `SAV2_fn_vActualizeMenuOptionsAfterLoad`) |
|---|---|---|---|
| 0x00 | `aEnvValue[10]` | `{ulNbCage, ulScore}` u32 ×2 | nombre de cages et score par environnement (`M2D_g_a_stEnvScore`) ; entrée 0 : total des entrées 1 à 9 |
| 0x50 | `aForKeyAlgo[4]` | u32 ×4 | `M2D_g_a4_ulEndCodeInfo` : clés du code de fin de partie |
| 0x60 | `EndOfGameIsDone` | u32 | fin du jeu atteinte (`M2D_g_ulEndOfGame`) |
| 0x64 | `MaxIndCurrentEnv` | s32 | plus grand environnement atteint (`M2D_g_lMaxEnvNumber`) |
| 0x68 | `stMenuOptions` | `SAV2_MenuOptionHeader` (64 octets) : | |
| 0x68 | `fCenteringX`, `fCenteringY` | réel ×2 | écrits 0, remis à 0 au chargement |
| 0x70 | `bWideScreen` | u8 | écrit 0, remis à 0 au chargement |
| 0x71 | `bVibration` | u8 | `SAV2_g_bVibrationsEnabled` |
| 0x72 | `bInversionHor` | u8 | `IPT_g_lPadInvertAxis1` |
| 0x73 | `bInversionVert` | u8 | `IPT_g_lPadInvertAxis0` |
| 0x74 | `aswRedefinedKey[13]` | u16 ×13 | touches redéfinies (codes DirectInput : 2e C, 39 Espace, 1d Ctrl…) |
| 0x8e | `aswRedefinedPad[13]` | u16 ×13 | boutons de manette redéfinis |
| 0xa8 | `ulWarnedUserAboutAutoSave` | u32 | joueur prévenu de la sauvegarde automatique (`SAV2_g_ulWarnedUserAboutAutoSave`) |
| 0xac | `RevisitMode` | s32 | en mode revisite (`M2D_g_bInRevisitMode`) |
| 0xb0 | `RevisitEnvScore` | u32 | `M2D_g_ulInitRevisitScore` (relu dans le score de revisite et sa valeur initiale) |
| 0xb4 | `RevisitGlobalScore` | u32 | `M2D_g_ulInitTotalScore` (relu dans le score total et sa valeur initiale) |
| 0xb8 | `RevisitEnvironment` | s32 | `M2D_g_ulRevisitEnvironmentNumber` (relu aussi dans `M2D_g_lCurrentEnvNumber`) |
| 0xbc | `RevisitOriginEnvironment` | s32 | `M2D_g_ulRevisitOriginEnvironment` |
| 0xc0 | `szLevelName[20]` | texte | **niveau chargé à la reprise** (`GAM_g_szSaveLevelName` ; `fn_vSpecificManageMenu2D` le passe à `GAM_fn_vAskToChangeLevel`) |
| 0xd4 | `szLevelNameAfterRevisit[20]` | texte | `GAM_g_szPlayerGameName` |

En C : `SAV2_tdstFixedData` (= `SAV2_tdstHeader`), `src/sav2/sav2.h`.

### Options `tdstGameOptions` (36 octets)

`ulDetails`, `ulScreenSize`, `ulPal60`, `ulScreenSizeLoad` (u32), puis les volumes `s32VolumeSound`,
`s32VolumeVoice`, `s32VolumeMusic`, `s32VolumeAmbiance`, `s32VolumeMenu` (s32, 0 à 127). Recopiées dans
`GAM_g_stOptions` au chargement, volumes appliqués.

### Champs

Variables de conception déclarées par l'IA des niveaux (procédures 714 et suivantes, `SAV2_fn_vDeclareAField` ;
options en lettres, `SAV2_fn_vFindGoodTypeAndOptionsFromString` : S/D sauvegardé ou non, O/N persistant ou non,
C/W/L/F/V/T octet, mot, long, réel, vecteur, texte). Seuls les champs **persistants** (bit 0x20) sont écrits, dans
l'ordre de la liste `SAV2_g_stList` :

```
1 octet          taille du nom, zéro final compris (0 : fin des champs)
n octets         nom (retourné sur Mac si 2 ou 4 octets)
1 octet          drapeaux : bits 0-3 type, 0x10 sauvegardé (S ou O), 0x20 persistant (O)
1 octet          nombre de valeurs N
valeurs          N = 1 : une valeur ; N > 1 : N valeurs
```

| Type | Code | Valeur sur disque |
|---|---|---|
| octet | 1 | 1 octet |
| mot | 2 | u16 petit-boutiste |
| long | 3 | u32 petit-boutiste |
| réel | 4 | float petit-boutiste |
| vecteur | 5 | 3 float **sans retournement** (gros-boutistes sur Mac) ; pour N > 1, **N × 12 octets par vecteur** (bug : chaque vecteur recopie N × 12 octets depuis son bloc de 12, et la lecture fait de même) |
| texte | 6 | 1 octet de taille (zéro compris), puis le texte (retourné sur Mac si 2 ou 4 octets) |
| 0, 7-15 | | rien |

Au chargement (`SAV2_fn_bReadAllFromDisk`), les champs persistants en mémoire sont libérés (les autres signalés par
`printf("\nVar name: %s")`), puis chaque champ du fichier est redéclaré (sauvegardé, persistant : drapeaux
`type | 0x30`) et rempli.

Les sauvegardes du jeu contiennent trois champs : `save max life` (long, 40), `save current life` (long : points de
vie), `global save` (45 longs : 1 440 bits d'état de la partie, posés par l'IA ; sens non établi).

## Progression

Environnements (`aEnvValue`, `MaxIndCurrentEnv`, revisite) et premier niveau de chacun (table de la revisite dans le
code, 0x29d3a4) ; ordre complet des niveaux du jeu : table du code 0x29c33c.

| Env. | Premier niveau | Niveaux (ordre du jeu) |
|---|---|---|
| 1 | `Intro_10` | intro_10, intro_15, intro_17, intro_20, menu_00, sk8_00 |
| 2 | `Wood_11` | wood_11, wood_10, wood_19, wood_50, menu_10, sk8_10 |
| 3 | `Swamp_60` | swamp_60, swamp_82, swamp_81, swamp_83, swamp_50, swamp_51 |
| 4 | `Moor_00` | moor_00, moor_30, moor_60, moor_19, menu_20, sk8_20 |
| 5 | `Knaar_10` | knaar_10, knaar_20, knaar_30, knaar_45, knaar_60, knaar_69, knaar_70, menu_30 |
| 6 | `Flash_20` | flash_20, flash_30, flash_10 |
| 7 | `Sea_10` | sea_10, mount_50, mount_4x |
| 8 | `Fact_40` | fact_40, fact_50, fact_55, fact_34, fact_22 |
| 9 | `Tower_10` | tower_10, tower_20, tower_30, tower_40, lept_15, staff, endgame |

La répartition des niveaux entre environnements suit l'ordre de la table et les premiers niveaux de la revisite
(supposée : la frontière exacte n'est pas lue dans le code). Le numéro d'environnement est changé par l'IA
(`fn_vR3SetCurrentEnvNumber`) : la sauvegarde K (reprise en `Wood_11`) a encore `MaxIndCurrentEnv` = 1.

**Placer une partie à un autre point** (ex. 4e monde) : `savetool.py dump X.sav --json > x.json`, modifier
`header.szLevelName` (`"Moor_00"`), `header.MaxIndCurrentEnv` (4), éventuellement les scores et cages des
environnements 1 à 3 (`aEnvValue[1..3]`, total dans `aEnvValue[0]`), puis `savetool.py write x.json Y.sav`. Le
niveau est chargé tel quel ; mais l'état propre aux niveaux (pouvoirs, événements vus : très probablement les bits de
`global save`) n'est pas établi : pour un état cohérent, partir d'une sauvegarde faite à cet endroit du jeu, ou
comparer des sauvegardes successives pour identifier les bits.

## Origine d'un fichier (Mac ou PC) et chargement malgré tout

Les fichiers des deux versions ne diffèrent que par les **vecteurs** (gros-boutiens sur Mac, petit-boutiens sur PC)
et les **noms et textes de 2 ou 4 octets** (retournés sur Mac). Les sauvegardes réelles du jeu n'ont que trois
champs entiers (`long`) aux noms plus longs : elles ont **les mêmes octets sur Mac et sur PC** et se chargent de
part et d'autre sans conversion.

Pour un fichier qui contiendrait ces valeurs, l'origine se détecte sans ambiguïté pratique (`savetool.py origin`) :
on décode le fichier dans les deux interprétations ; si elles donnent le même contenu, il est « commun » ; sinon, la
mauvaise interprétation se trahit par des noms ou textes qui ne sont plus des chaînes C (zéro en tête, une fois
retournés) et des réels de vecteur démesurés, non finis ou dénormalisés. Un chargeur de portage peut donc lire les
deux formats : détecter, puis lire selon l'origine (`savetool.py dump --auto`), ou convertir le fichier
(`savetool.py convert ENTREE SORTIE --to mac|pc`, clé conservée). Vérifié sur une sauvegarde de synthèse (vecteur,
nom d'un caractère, texte de trois caractères) : Mac → PC → Mac redonne exactement les mêmes octets.
