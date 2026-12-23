# Packs de données (tools/pack)

*[English version](en/packs.md)*

Un pack est un dossier de données pour le portage (`R3_DATA_DIR`), assemblé par `tools/pack/r3pack.py` à partir des
copies de l'utilisateur (Mac, PC, Xbox 2003, Rayman 3 HD, Better Rayman 3 HD). Il est écrit dans un dossier de
l'utilisateur, jamais dans le dépôt : il contient des données d'Ubisoft et de tiers. Choix des sources par élément :
`plan_ameliorations.md` §4.1.

## Utilisation

```
python3 tools/pack/r3pack.py --sources=SOURCES.json --profil=fidele|restaure|remaster --sortie=DOSSIER \
        [--ordre=gros|petit|source] [--liens] [--ecrans=mac|br3hd] [--jobs=N] [--verifier[=a,b]] \
        [--niveaux=a,b] [--sans=base,niveaux,textures,films,reglages,ecrans]
```

`SOURCES.json` donne les chemins (voir l'en-tête de `r3pack.py`) ; seule la source `mac` est obligatoire (base du
pack). `--liens` crée des liens symboliques vers les fichiers inchangés au lieu de les copier. `--niveaux` limite la
conversion à quelques niveaux (essai : pack incomplet). `--sans=base` complète un pack existant sans recopier le Mac
(par exemple `--sans=base,niveaux,textures,reglages,ecrans` n'ajoute que les films) ; son `pack.json` est fusionné. Dans
`Videos/`, les films Mac remplacés par `films/` (image et pistes `.mp3`) sont retirés ; restent les `.smil` (ouverts par
le jeu, le portage joue alors `films/`) et feral, zonic (propres au Mac). Le rapport `pack.json` donne la provenance de chaque élément.

| Élément | fidèle | restauré | remaster |
|---|---|---|---|
| niveaux | Mac | Mac | Mac |
| réglages `.spc` | — | Xbox 2003 | Xbox 2003 |
| textures | Mac | Mac + textures Xbox plus grandes | Better Rayman 3 HD → HD → Xbox → Mac |
| écrans de chargement | Mac | Mac | Mac (`--ecrans=br3hd` : écrans redessinés en 16:9) |
| films | PC (`.bik`) | Xbox 2003 (`.xmv`) | HD (`.bik`) → Xbox 2003 → PC |
| sons | Mac | Mac | Mac (sons HD : à venir, `son_hd.md` §6) |

## Ordre des octets

Seuls les niveaux (`.lvl`/`.ptr`) en dépendent : gros-boutistes sur Mac et HD, petit-boutistes sur PC et Xbox 2003.
Les archives `.cnt`, les images GF et les banques de sons sont petit-boutistes partout. `--ordre` choisit l'ordre des
niveaux du pack (`source` : celui du Mac, sans conversion).

Conversion (`tools/pack/niveaux.py`) :
1. **Retournement** champ par champ, d'après la carte de `tools/pack/carte_ordre.py` : exactement les intervalles
   que le traducteur de référence (`tools/loader/translate.py`) retourne quand il lit un fichier gros-boutiste
   (scalaires et pointeurs des instances typées, mots des champs inconnus, vrac typé ou par mot, variables de
   conception), plus le nombre de 16 bits en tête des listes de faces de l'octree, que le jeu lit dans l'ordre des
   données (`COL_M_xOctreeNbFaces`). Fichiers `.ptr` : tous leurs mots.
2. **Variante** : le portage déduit la longueur du chemin de l'en-tête de niveau de l'ordre des octets
   (`R3N_fn_ulLevelPathSize` : 1024 en gros-boutiste, 260 en petit). Passer d'un ordre à l'autre retire ou ajoute
   764 octets à cet endroit et recale les mots relogés, les cibles dans la zone niveau, les pointeurs externes et
   les décalages bruts d'événements sonores. Un chemin de plus de 259 caractères ne passe pas en petit-boutiste
   (erreur).

Contrôles (`niveaux.py convertir … --verifier`, ou `r3pack.py --verifier`) :
- **a.** retournement seul, relu par `translate.py --variante=<origine>` : image native identique octet pour octet à
  celle du fichier d'origine (aux nombres de l'octree près, gardés dans l'ordre du fichier par le chargeur) ;
- **b.** aller-retour (ordre visé, puis ordre d'origine) : fichiers identiques à l'origine ;
- **c.** `translate.py` sur le résultat : 0 erreur.

Résultats (14 décembre 2026) : a, b et c justes sur Mac → petit-boutiste (mount_4x, intro_15, crush) et PC →
gros-boutiste (mount_4x, intro_15), soit jusqu'à 390 000 contrôles par niveau sans erreur ; le portage charge le
fixe, menumap et mount_4x convertis en petit-boutiste et affiche la même scène qu'avec les données Mac. La carte d'un niveau se calcule
en 30 à 40 s (cache : `build/pack/`) ; `--jobs` convertit plusieurs niveaux à la fois.

## Textures remplaçantes

`remplacements/tex32/<dossier>/<nom>.gf` (et `remplacements/vignette/…`) : images GF complètes, au format du jeu
(`tools/pack/gfio.py`) :
- orientation choisie par comparaison avec la texture du Mac (quelques DDS HD sont retournées) ;
- points d'alpha nul recolorés par les voisins (pyramide « tirer-pousser »), comme les 108 textures du Mac qui le
  sont (pas de liseré sombre au filtrage) ;
- chaîne complète de mipmaps (moyennes 2 × 2), comme les données d'origine.

Choix de la source : la première de l'ordre du profil dont la texture est plus grande que celle du Mac **et**
ressemble à celle du Mac (écart moyen des couleurs prémultipliées, à la taille du Mac, au plus 20 sur 255) ; sinon la
suivante, sinon le Mac. Exclusions explicites (`EXCLUSIONS` de `r3pack.py`) : la police HD `texts\typoray3`
(boutons de manette à la place des symboles du PC). Résultat du profil remaster (14 décembre 2026) : 2 199 textures
(Better Rayman 3 HD 1 272, HD 926, Xbox 1), 2,1 Go, 15 min ; écart médian 2 ; 147 DDS de la HD retournées par
rapport au Mac (systématique dans la HD) ; 105 textures où une source est écartée, de vrais autres dessins : lum rouge
redessiné en étoile dans la HD, livret, balle de Razoff ou langue du chef des Lums noirs remplacés dans Better
Rayman 3 HD. Ces dessins nouveaux pourraient faire l'objet d'une option à part ; par défaut on garde le dessin
d'origine.

Le portage lit `remplacements/tex32` : à l'envoi d'une texture au pilote, l'image du pack la remplace si elle est plus
grande et de même proportion ; le jeu garde les dimensions d'origine dans ses structures (`TexturePack`, 1 par défaut ;
`portage_natif.md`, « Textures remplaçantes des packs »). `remplacements/vignette` (écrans de chargement,
`--ecrans=br3hd`) n'est pas encore lu : le jeu garde les écrans du Mac.

## Effets Xbox du pack

Sauf en fidèle, `reglages_pack.ini` active les effets Xbox. Trois n'ont besoin d'aucun fichier (`XboxScreenFx`,
`XboxLensDrops`, `XboxMirrorBlur`). `XboxGrading` prend dans le `.spc` la teinte du niveau ; sans lui, seule la retouche
commune reste. `XboxGlow` y prend la liste des textures qui brillent : sans `.spc`, aucun effet. Sans source `xbox`, le pack
active donc les quatre premiers et laisse `XboxGlow` de côté (avant le 23 décembre 2026, il faisait l'inverse pour
`XboxGrading` et `XboxGlow`).

`r3pack.py` n'écrit jamais à travers un lien : `pack.json` et `reglages_pack.ini` d'un pack pris comme base ne sont pas
repris, et un lien déjà présent dans la sortie est retiré avant l'écriture. Avant le 23 décembre 2026, `--liens` avec un
pack comme source `mac` écrasait le `pack.json` de cette source.

## Films

Copiés dans `films/` du pack, que le portage lit avant les films PC et Mac (`port/video/common/r3_movie.c` : `.mp4`,
puis `.bik`, puis `.xmv`). Le `.xmv` de la Xbox est lu par ffmpeg (avertissement « version 1 » sans effet ; essayé
avec `ubi.xmv`). Un film vient entier d'une seule source : les montages diffèrent (intro de 165,8 s sur
PC/Mac, 158,4 s sur Xbox, 156,7 s en HD).

## Jeu de niveaux HD (`--jeu=hd`, expérimental)

Source `hd_niveaux` : le dossier GAMEDATABIN de Rayman 3 HD (Xbox 360). Le jeu de niveaux HD se prend en entier,
fixe compris (un niveau pointe dans son fixe) ; il remplace celui du Mac. `tools/pack/niveaux_hd.py` enchaîne pour
chaque niveau le parcours typé HD (`walk.py --hd`, niveau et transition), la conversion en disposition Mac
(`tools/loader/hd_to_mac.py`) et, avec `--verifier`, la relecture par `translate.py`. Le résultat passe ensuite par
`niveaux.py` pour l'ordre des octets choisi. Les 64 textures que les niveaux HD demandent et que les archives du Mac
n'ont pas (menus et galerie d'art de la HD, 4 textures de niveaux) sont ajoutées aux remplacements depuis les DDS.

Mesures du 14 décembre 2026 :
- les 59 niveaux se convertissent et se relisent sans erreur (corrections en chemin : transitions vides sans `.ptr` ;
  nombre de l'octree petit-boutiste aussi dans les transitions, lu correctement par le schéma en variante HD) ;
- en jeu (40 s chacun, sans plantage, rendu juste) : Intro_10, Snipe_00, Fact_22, Knaar_60, Tower_40, Sk8_00,
  Moor_19 en gros-boutiste ; menumap, Mount_4x et Intro_10 en petit-boutiste depuis un pack (`--jeu=hd --ordre=petit`),
  contrôles a, b et c justes ;
- conversion d'un niveau : 30 à 60 s (parcours HD, conversion, relecture), puis la carte d'ordre.

Reste à faire avant un jeu HD présentable :
1. **textes** : illisibles dans les menus et les niveaux (bulles du didacticiel, consignes). Polices et poignées de
   textes du fixe HD (second jeu de polices, 207 poignées ramenées aux 131 du Mac par appariement approché) ;
2. **ombre des personnages** : la HD n'a pas les listes d'arêtes des volumes d'ombre ; les calculer à la conversion
   (ajout de données dans la zone et de pointeurs au `.ptr`) ;
3. **succès** : procédures HD 877 et 878 (et 97, fonction 451) vides ; à relier plus tard à des succès du portage ;
4. **textures** : les remplacements de `tex32` sont lus par le portage ; à vérifier pour les 64 textures propres à la HD,
   que les archives du Mac n'ont pas ;
5. **sons** : banques du Mac ; à vérifier que la HD n'appelle pas d'événements absents.
