# Données du jeu (GAMEDATABIN) : Mac et PC

*[English version](en/donnees_jeu.md)*

Relevé du 2026-12-08, sur les données Mac 1.0.2 (`Applications/Rayman 3/Data/GAMEDATABIN`) et PC
(`$R3ENV/pc/Gamedatabin`).

## Ordre des octets

Les données Mac sont en **gros-boutiste**, les données PC en **petit-boutiste**. Le portage doit charger les deux :
- les données Mac servent aux tests, car le code de référence vient de la version Mac ;
- les données PC sont plus faciles à trouver, et la plupart des plateformes visées sont petit-boutistes.

**Détection par l'en-tête**, vérifiée sur les 460 `.lvl` et `.ptr` des deux versions, sans exception : on prend le
premier mot non nul parmi les deux premiers mots du fichier. Il est petit (< 0x10000) dans un seul des deux ordres, et
c'est celui du fichier.

| Fichier | Début | Exemple Mac |
|---|---|---|
| `fix.lvl` | 0, puis signature 0x36c, 0x1c3, 0xb2, 2, date de fabrication | `00000000 0000036c 000001c3` |
| `<niveau>.lvl` | nombre, adresse, puis la même signature 0x36c, 0x1c3 | `0000001f 0a0b00fd 0000036c` |
| `transit.lvl` | 0, 0x38, 0x4d4… | `00000000 00000038 000004d4` |
| `.ptr` | nombre d'entrées de 8 octets (`fix.ptr` : taille = 4 + 8 × nombre) | `00004883 00000000` |

La signature 0x36c / 0x1c3 des `.lvl` peut servir de contrôle supplémentaire.

## Différences de contenu

Les données Mac ne sont **pas** les données PC simplement retournées :
- même taille pour 59 `.lvl` sur 123 seulement ;
- nombre de pointeurs différent dans 46 `.ptr` sur 115 (Mac − PC : de −80 à +125) ;
- textures découpées autrement : Mac `tex16.cnt`, `tex32.cnt` ; PC `tex16_1/_2.cnt`, `tex32_1/_2.cnt` ;
- identiques octet pour octet : les banques de sons `.hxc` et `.bnh`, `.hst`, `.hos` ;
- `vignette.cnt` : même taille et mêmes 16 fichiers, au contenu identique une fois déchiffré, mais l'ordre des
  entrées change. La clé XOR dépend du rang, donc les octets bruts diffèrent.

### Cause des écarts des niveaux (analyse du 2026-12-08)

**Une seule différence de disposition** : dans l'en-tête de chaque niveau, le champ de chemin en zone+0x48
(« Random<loadingb_,1,8> ») occupe **1024 octets sur Mac** (`_MAX_PATH` de la couche Macdoze) contre **260 sur PC**,
d'où +764 octets dès l'en-tête de tous les niveaux. La table des tailles de types compilée dans l'exécutable
(`PLD_g_stBinaryInfo`, données+0x10fa0) est identique dans `Rayman3.exe` sur ses 241 premières entrées. Des milliers
de structures se suivent ensuite sans décalage (crush : seulement deux écarts sur tout le fichier).

**Tout le reste est du contenu** : niveaux refabriqués pour le Mac (fix.lvl et crush datés du 9 déc. 2003 sur Mac,
du 20 févr. 2003 sur PC) :
- menus en 512 × 384 sur Mac contre 320 × 240 sur PC ;
- champs de texture différents (0x235 contre 0x378 ; 5 à 9 contre 1, sans doute des niveaux de réduction) ;
- géométries refaites (tower_30 : un maillage de 380 Ko contre 224 Ko), listes de longueurs différentes ;
- réels à 1 ou 2 ULP près, calculés sur un autre processeur ;
- textes de fix.lvl réécrits pour le Mac (« To play, press Return. », messages de CD) et noms de touches.

Conséquences :
- la référence de test reste l'exécutable Mac avec les données Mac ; les données PC ne reproduiront pas le
  comportement Mac au bit près ;
- ne jamais mélanger un fix d'une version avec les niveaux de l'autre (pointeurs vers le fix, mot de contrôle) ;
- ~30 % des mots ne sont pas des mots de 32 bits (16 bits, octets, chaînes) : la conversion est guidée par les types,
  pas un retournement mot par mot.

### Format .lvl / .ptr

- `.lvl` : nombre de pointeurs externes (u32), puis la zone, lue d'un bloc. Le chargeur la parcourt avec un curseur et
  les tailles de `PLD_g_stBinaryInfo`.
- `.ptr` : nombre N de pointeurs internes, N entrées de 8 octets (zone cible, décalage du mot dans la zone chargée ;
  le chargeur ajoute le début de la zone cible), puis les entrées externes de 16 octets (décalage, zone du pointeur,
  décalage cible, zone cible). Zones : 0 fix, 1 niveau, 2 et 3 transition. Les entrées ne sont pas triées et leur
  ordre diffère entre Mac et PC : à traiter comme un ensemble.
- Il existe des **tables de décalages non relogés** dans la zone, absentes du `.ptr` (crush, Mac 0xfda88) : en
  64 bits, ces décalages changent aussi et devront être traduits.
- En-tête de niveau (zone) : +0 `PLD_tdstLevelHeader.ulFixChecksum`, comparé à la somme de contrôle du fixe ; jamais
  égal dans les niveaux Mac, d'où le message « level checksum doesn't match » sans conséquence
  (`bugs_originaux.md`, « Données du jeu ») ;
  +4 signature 0x36c, 0x1c3, 0xb2, version 2 ; +0x14 date (44 octets) ; +0x3c tailles de mémoire ; +0x48 chemin.

## Autres ressources

| Ressource | Mac / PC | Chargeur portable |
|---|---|---|
| Archives `.cnt` | même format, **petit-boutiste sur les deux** (le Mac retourne à la lecture) | un seul lecteur |
| Textures | Mac `tex16.cnt`, `tex32.cnt` (2 451 entrées) ; PC une archive par CD, `tex*_1.cnt` (CD 1) et `tex*_2.cnt` (CD 2), 630 doublons identiques, 1 399 noms ; 1 052 entrées en plus sur Mac, aucune visée par les niveaux (relevé partiel) | ouvrir `_1` et `_2` et fusionner ; clé `dossier\nom` sans casse ; 16 ou 32 bits selon la configuration. **Fait** (2026-12-12) : archive virtuelle fusionnée, `port/r3_cnt.c` (`portage_natif.md`, « Données PC ») |
| Images GF | même format ; tramage 32→16 bits refait (±1 à 2 niveaux), quelques retouches | un seul décodeur ; sur hôte petit-boutiste, plans lus dans l'ordre |
| Sons (`.hxc`, `.bnh`, `.hst`, `.hos`) | identiques, petit-boutistes ; usnd retourne sur Mac ; casse des noms différente | lire tel quel, noms sans casse |
| Vidéos | PC Bink `.bik` 320×400 (1 piste audio, ou 5 pour les films parlés : une par langue, `portage_natif.md`, « Vidéos ») ; Mac MPEG-4/AAC `.mov`/`.mp4`, 7 vidéos multilingues en image seule + `_1.._5.mp3` + `.smil` | couche vidéo abstraite, nom logique `xxx.bik` résolu selon les fichiers présents (FFmpeg lit Bink) |
| Textes | Windows-1252 dans fix.lvl sur les deux, pas de MacRoman | aucune conversion |
| `Mac Strings` | interface du portage Zonic (fourche de ressources) | à ignorer |
| Configuration | PC `Ubi.ini` (`TexturesQuality`…) ; Mac registre émulé `Preferences Data` (XML) | fichier propre au portage |
| `drivers/themeprog.hxb/.hxc` | `.hxc` identique sur Mac et PC (dossier `Drivers` de l'installateur PC) ; `.hxb` (source et listing du gestionnaire) sur Mac seulement, inutile au jeu (vérifié le 2026-12-10, `son_banques.md`) | `.hxc` de l'une ou l'autre version |

Les noms de fichiers diffèrent par la casse (`Gamedatabin`/`GAMEDATABIN`) : ouvrir les fichiers sans tenir compte de
la casse.

## Chargement natif (décision de portage)

Les structures sont traduites **une fois au chargement**, depuis la disposition du fichier (pointeurs de 32 bits, ordre
détecté ci-dessus) vers la disposition native 64 bits. Le retournement des octets se fait dans la même passe. On ne
cherche pas à garder le programme sous 4 Go.
