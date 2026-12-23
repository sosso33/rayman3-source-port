# Rayman 3 HD Xbox 360 (XBLA) : données comparées à la PS3 et au Mac (étude du 2026-12-11)

*[English version](en/hd_xbox360.md)*

**But.** Savoir ce que la copie Xbox 360 (`RaymanXBLA_Extracted`, extraite du paquet XBLA) apporte par rapport à
la copie PS3 déjà étudiée (`docs/format_dbg_hd.md`, `docs/shaders_hd.md`, `docs/son_hd.md`). Lecture seule ; rien
d'Ubisoft dans le dépôt.

**Résumé.**
- **Même jeu, même contenu que la PS3.** Mêmes 61 dossiers de niveaux, mêmes `.dbg`, mêmes 12 vidéos, mêmes nuanceurs, mêmes
  écrans de chargement. Les données de niveau ont été binarisées deux jours plus tôt (18 janvier 2012 contre le 20
  pour la PS3), avec la même structure.
- **La copie Xbox est intacte**, contrairement à la copie PS3 déchiffrée, dont les derniers octets de chaque fichier
  sont abîmés. Elle sert donc de **référence propre** pour tout ce qui est commun.
- **Textures : les mêmes, octet pour octet.** Les 1 458 textures utilisées par les niveaux Xbox sont identiques aux
  DDS PS3, au mot de 16 bits retourné près. La PS3 a 1 065 textures en plus, que les niveaux n'utilisent pas.
- **Vidéos : mêmes images.** Les Bink 1280×720 sont identiques. Seules diffèrent les fins abîmées côté PS3, et
  l'audio des vidéos de menu, encodé à part mais du même mixage (corrélation 0,99).
- **Nuanceurs : mêmes sources, sauf l'ombre portée.** Le `ShadowMap.cg` Xbox gère **4 cascades** (4 matrices
  lumière), contre une seule sur PS3. Les caches compilés sont propres à chaque console.
- **Son : XMA2** (codec Xbox) au lieu de l'ATRAC3 PS3, dans le même conteneur. Étude à part : voir §6.

## 1. Fichiers

| | PS3 (trial déchiffré) | Xbox 360 (XBLA) |
|---|---|---|
| Exécutable | `EBOOT.BIN` (chiffré) | `Default.xex` 9,1 Mo, plus `ArcadeInfo.xml` (succès, classement) |
| Niveaux `GAMEDATAbin` | `.lvl` `.ptr` `.dbg`, 797 Mo | les mêmes, **plus** `.btf`/`.bhf` (textures), 1,4 Go |
| Textures | `Gamedata/World/Graphics/TexturesDDS/`, 2 542 DDS, 584 Mo | dans `GAMEDATAbin` : 115 paires `.btf`/`.bhf` |
| Vidéos | 12 Bink 1280×720 | les mêmes 12 |
| Nuanceurs `psm` | 130 fichiers | 128 (sans `blendTexs.psh` ni `copy_quarter_depth.psh`) |
| Son `WORLD/SOUND` | `.HX3`, `STATIC.HSX`, `STREAM.H00/H01` (ATRAC3) | `.hxx`, `Static.hsx`, `Stream.h00/H01` (XMA2) |
| Réglages | `Ubi.ini` | aucun `.ini` |
| `Drivers` (thèmes son) | 6 fichiers | les mêmes 6 |

## 2. Niveaux et `.dbg`

- Mêmes 422 fichiers communs (`.lvl`, `.ptr`, `.dbg`, `.bnh`…), **de même taille**, sauf `fix.lvl` (PS3 plus gros
  de 43 Ko) et `fix.dbg`.
- En-tête des `.lvl` : version 0x36f (Xbox) contre 0x370 (PS3), dates de binarisation du 18 et du 20 janvier 2012.
- Dans un niveau, les relogements sont **aux mêmes positions** (3 981 pour `crush`, 49 348 pour `wood_10`). Les
  mots différents (0,05 à 0,1 %) sont surtout des pointeurs, dont la cible change parce que `fix` est disposé
  autrement, et des petits indices (`00xxff00`, sans doute des numéros de texture ou de canal). Le contenu des
  niveaux n'a pas été comparé plus finement.
- `.dbg` : `tools/hd/dbg.py` lit les `.dbg` Xbox sans changement. Le résumé par type de `wood_10` est identique à
  celui de la PS3 (155 lignes). Les noms de `build/hd/noms_*.json` valent donc pour les deux versions.

## 3. Textures `.btf` / `.bhf`

**Format.**
- `.bhf` (en-tête, gros-boutiste) : u32 nombre, puis des entrées de 276 octets :
  u32 taille du niveau 0, u32 décalage du niveau 0 dans le `.btf`, u32 taille des mipmaps, u32 décalage des
  mipmaps, puis le nom (`texts\typoray3.dds`, 260 octets avec zéros).
- `.btf` : les données brutes, alignées sur 4 Ko.
- Le niveau 0 est **linéaire** (pas de tuilage Xenos) : ce sont les blocs DXT des DDS PS3, avec **chaque mot de
  16 bits retourné**.
- Les mipmaps sont rangées autrement que dans le DDS. Elles n'ont pas été décodées, mais on peut les recalculer.
- Ni dimensions ni format dans le `.bhf` : il faut les prendre dans le DDS PS3 de même nom, ou dans les
  structures de texture du niveau.
- Un niveau a un `<niveau>_2.btf` (ses textures) et un `transit_6.btf` (textures de transition). `fix.btf` contient
  166 textures, dont les menus.

**Comparaison avec la PS3** (outil de travail : niveau 0 retourné et comparé au DDS de même nom) :

| | Textures |
|---|---|
| Distinctes dans les `.bhf` Xbox | 1 463 (3 378 répétitions entre niveaux) |
| Identiques aux DDS PS3 (niveau 0, octet pour octet) | **1 458** |
| Même image retournée verticalement | 2 (`lan_backsky01`, ciel de Moor_19 ; `mar_plan_begoraz`, affiche « WANTED ») |
| Variantes d'une image d'interface | 3 (`controller_ps3`, `ps3_controller`, `leaderboard_background_ps3`) |
| DDS PS3 absents des `.bhf` Xbox | 1 065 : non référencés par les niveaux (restes PS2/GameCube : `*_ps2`, `gc_bonus/`…) |

- Formats : DXT1 (995) et DXT5 (468), aux **mêmes dimensions** que sur PS3. Les textures HD sont donc les mêmes
  sur les deux consoles.
- Pour un futur pack de textures, la PS3 et la Xbox se valent. La Xbox fournit en plus la **liste exacte des
  textures utilisées** par niveau.

## 4. Vidéos

| Vidéo | Résultat |
|---|---|
| `intro`, `outro`, `ubi` | identiques octet pour octet |
| `fact22`, `kna60`, `mount4x`, `swamp51`, `trailer`, `Logo_ESRB` | identiques sauf les 4 à 12 derniers octets, abîmés côté PS3 |
| `menu10`, `menu20`, `menu30` | images identiques (PSNR infini, même nombre d'images) ; les 5 pistes audio (langues) réencodées : même mixage, corrélation 0,99, niveau Xbox plus bas de 0,4 à 0,7 dB |

Pour un futur lecteur, les deux copies se valent. La copie Xbox est la seule à avoir des fichiers complets.

## 5. Nuanceurs `psm`

- 128 fichiers communs. 109 ne diffèrent que par les 16 derniers octets, abîmés côté PS3 : les sources Xbox sont
  **lisibles en entier**.
- `ShadowMap.cg` diffère vraiment. La version Xbox prend 4 matrices lumière (`lightViewProjMat1` à `4`, registres
  c8 à c23), sépare la vue et la projection inverses, et lit la scène (`SceneMap`, s2). C'est une ombre à **cascades**.
  La PS3 n'en a qu'une. À reprendre dans `docs/shaders_hd.md` §4 pour le mode remaster.
- Caches compilés : `pixelShaderCache_xenon.bin` et `vertexShaderCache_xenon.bin` (Xbox), `*_ps3.bin` (PS3). Les
  deux consoles ont les deux familles, qui diffèrent entre les copies.
- Absents sur Xbox : `blendTexs.psh` et `copy_quarter_depth.psh`, propres à la PS3.

## 6. Son

Étude détaillée : `docs/son_hd_xbox360.md` ; lecteur : `tools/sound/hxxread.py`.

- Banques `.hxx` (« Export project for XBOX »), même conteneur gros-boutiste que les `.HX3`. Sons en **XMA2**,
  paquets de 2 048 octets ; le format 5 de l'en-tête est le numéro de codec d'Hxaudio, pas le code Microsoft.
- **Mêmes enregistrements et même mixage que le Mac** (corrélation 0,995), aux fréquences du Mac (11 ou 22 kHz),
  rééchantillonnés pour une longueur multiple de 128 échantillons : d'où les fréquences « bizarres ».
- **Pas de gain de qualité** : bande utile 5,1 / 10,3 kHz (Mac 5,5 / 11 ; PS3 ≈ 15 kHz), plus une perte de codage.
  **La PS3 reste la source d'un mode « sons HD ».**
- La copie Xbox est intacte : elle sert de référence pour les métadonnées que la copie PS3 a perdues (fins d'index).
- Au passage : la PS3 n'a pas 126 événements `Play_VDr_GENE_*` que le Mac et la Xbox ont.

## 7. Incertitudes

- Le contenu des niveaux n'a été comparé qu'en surface : structure et positions des relogements. `fix.lvl` diffère
  plus nettement (43 Ko) et n'a pas été étudié.
- Les mipmaps Xbox n'ont pas été décodées.
- L'exécutable `Default.xex` n'a pas été ouvert. Il est chiffré et compressé comme tout XEX ; c'est du code
  Ubisoft, à garder hors du dépôt.
