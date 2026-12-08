# Données du jeu (GAMEDATABIN) : Mac et PC

Relevé du 2026-12-08, sur les données Mac 1.0.2 (`Applications/Rayman 3/Data/GAMEDATABIN`) et PC
(`/Volumes/r3env/pc/Gamedatabin`).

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
- identiques octet pour octet : `vignette.cnt`, les banques de sons `.hxc` et `.bnh`, `.hst`, `.hos`.

Les structures sont décrites d'après le code Mac ; avant de charger les données PC, il faudra établir d'où viennent ces
écarts (structures propres au portage Mac, ou fabrication différente des niveaux).

## Chargement natif (décision de portage)

Les structures sont traduites **une fois au chargement**, depuis la disposition du fichier (pointeurs de 32 bits, ordre
détecté ci-dessus) vers la disposition native 64 bits. Le retournement des octets se fait dans la même passe. On ne
cherche pas à garder le programme sous 4 Go.
