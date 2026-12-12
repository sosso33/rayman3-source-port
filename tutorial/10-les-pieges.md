# Leçon 10 — Les pièges

## Objectif

Reconnaître par leur **symptôme** les erreurs qui ont déjà coûté du temps dans ce dépôt (et pendant la
rédaction de ce cours). Leur point commun : chaque commande réussit, et ne fait pas ce que tu crois. La
défense est toujours la même : **vérifier l'effet, pas le code de sortie** (une ligne attendue dans le journal,
une image écrite, un compte).

## Lire

* `docs/portage_natif.md`, l'entrée « **Outil** : `build.sh` lance `gen_globals.py --apply` sur l'arbre
  partagé… » (`grep -n 'arbre partagé' docs/portage_natif.md`).
* `tools/native/build.sh`, les cinq dernières lignes.
* `docs/bugs_originaux.md`, la section « Données du jeu », premier point.

## Lancer : six pièges reproduits

### Piège 1 — l'exécutable qui a gardé la modification

C'est arrivé en écrivant ce cours. Après la leçon 5, le source a été restauré :

```
git checkout -- src/ai/ai.c
git status --short
```

(aucun fichier suivi modifié), puis, sans reconstruire, le lancement de la leçon 7 :

```
grep -c '^\[proc\]' $T/l07.log
grep -m2 '^\[proc\]' $T/l07.log
```

```
80
[proc] 188
[proc] 653
```

Quatre-vingts lignes d'une trace qui n'existe plus dans aucun fichier. `git diff` est vide,
et l'exécutable de `$T/build` exécute encore le code de la leçon 5. Si la modification avait été un changement de
comportement plutôt qu'une trace, toute mesure prise ensuite aurait porté sur du code introuvable.

`build.sh` n'utilise pas `make` : il efface son dossier et recompile tout, il n'y a donc pas de piège
d'horodatage. Le piège, c'est **de ne pas le lancer**. La parade : après chaque retour en arrière, reconstruire,
et vérifier sur un lancement que l'effet a disparu :

```
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 20 $T/propre.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/propre.log
```

```
0
```

### Piège 2 — la seconde passe sur l'arbre partagé

Les dernières lignes de `tools/native/build.sh` :

```
if [ -z "${R3_BUILD_PASS:-}" ] && grep -q '^globale	' "$ROOT/build/native_inventory.tsv"; then
    echo "globales manquantes : génération, puis seconde passe"
    python3 "$ROOT/tools/native/gen_globals.py" --apply | head -1
    R3_BUILD_PASS=2 exec "$0" "$O"
fi
```

Si l'édition de liens trouve une globale manquante et que `R3_BUILD_PASS` n'est pas mis, le script **récrit les
blocs de globales générées dans `src/`** (le dépôt, pas ton dossier). Il suffit d'un fichier qui ne compile pas
pour que ses globales manquent : c'est ce qu'a montré la leçon 5, avec `printf` non déclaré (« 8 symboles non
définis : {'fonction': 2, 'globale': 6} »). Ce cours ne reproduit pas ce piège-là ; il l'évite en mettant
`R3_BUILD_PASS=2` à chaque construction. **Le symptôme**, si cela t'arrive : `git status` montre des dizaines de
fichiers de `src/` modifiés que tu n'as pas ouverts. Ne les « restaure » pas en bloc si d'autres travaillent dans
le même arbre : demande d'abord.

### Piège 3 — des variables qui n'en font qu'une

Le shell de ce Mac est zsh, qui ne découpe pas une variable en mots :

```
V="R3_A=1 R3_B=2"
env $V sh -c 'echo "A=[$R3_A] B=[$R3_B]"'
env ${=V} sh -c 'echo "A=[$R3_A] B=[$R3_B]"'
```

```
A=[1 R3_B=2] B=[]
A=[1] B=[2]
```

Passé à `run.sh` sous la forme `$V`, ton jeu de variables devient **une seule** variable au contenu étrange, et
les autres ne sont pas mises. Le jeu ne se plaint pas : une variable `R3_*` absente, c'est une trace qui ne
s'allume pas. Écris `${=V}`, ou les variables elles-mêmes, et vérifie la ligne de journal attendue.

### Piège 4 — la capture qui n'a rien écrit

```
rm -rf $T/cap2      # le dossier de capture n'existe pas
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/sanscap.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap2
cat $T/sanscap.log
```

```
arrêté après 40 s
[vulkan] Apple M3 (API 1.1.357), hors écran
[chargeur] données gros-boutistes (Mac) (ordre des octets détecté sur fix)
level checksum doesn't match with fix checksum !!!
```

Pas de ligne `[d3d] image 600 capturée`, aucun message d'erreur : le dossier n'existait pas, l'écriture du
PNG a échoué en silence (`r3d_vCapture` n'écrit sa ligne qu'en cas de succès). La même absence a deux autres
causes : un délai trop court (l'image 600 n'est pas atteinte en 30 s avec les films), ou un `quit` scripté avant
l'image. **Le symptôme** : pas de ligne « capturée ». **La parade** : `mkdir -p` avant, et chercher la ligne.

### Piège 5 — trois compteurs d'images

| où | compte | exemple vu |
|---|---|---|
| `[vulkan] image N` (`R3_RENDER_STATS`) | tout ce que présente le dorsal, **films compris** | 780 « images/s » pendant un film, 1 dessin par image |
| `[d3d] image N` (`R3_RENDER_CAPTURE`, `R3_D3D_STATS`) | les `Present` du jeu | l'écran-titre à l'image 600 |
| `[script] …, image N` (`R3_INPUT_SCRIPT`) | les pompages d'événements | `image 655` à 15 s : un nombre voisin du compteur `[d3d]`, mais pas le même |

Et le numéro de trame du moteur (`ulTrameNumber`, leçon 4) **repart de 0 à chaque niveau**. Quand tu cites
« l'image 600 », dis de quel compteur.

### Piège 6 — le même instant n'est pas la même image

Deux lancements identiques, l'image 600 capturée deux fois (leçon 6) :

```
écart moyen par canal : 7.2 / 255
luminosité moyenne : 47.4 -> 47.7
```

La caméra de l'écran-titre avance avec le temps réel ; la machine, chargée, ne rend pas au même rythme d'un
lancement à l'autre. Avant de comparer deux images, mesure l'écart entre deux références ; prends une mesure que
ce bruit ne domine pas, ou une scène fixe (un menu 2D, une position imposée).

## Et ceux qu'il suffit de connaître

* **« level checksum doesn't match with fix checksum !!! »** : bug de l'original (données Mac), pas du
  portage. Cherche toujours un message inquiétant dans `docs/bugs_originaux.md` avant de le corriger.
* **Un banc vert à 50 cas** : « rien vu », pas « juste » (leçon 3 : une fusion retirée passe à 50 cas, tombe au
  cas 55).
* **« 3 cas sans faute sur 1001 tirés »** : un `OK` qui repose sur trois cas (leçon 5). Lis la parenthèse, pas
  seulement le mot.
* **Le dossier utilisateur change le jeu** : sans sauvegarde, Continue est désactivée et le même script mène
  ailleurs (leçon 8).
* **`run.sh` tue le jeu** : les bilans écrits à la fermeture (`R3_RENDER_STATS` du dorsal null,
  `R3_SOUND_STATS`) n'apparaissent qu'avec un `quit` scripté.
* **`build.sh` vide son dossier de sortie** : un `R3_USER_DIR` rangé dedans disparaît à la construction
  suivante. Garde-le à côté (`$T/user`).
* **Un nom marqué « supposé »** peut être faux, et deux fichiers peuvent nommer différemment la même valeur
  (le mode moteur 9, leçon 4).
* **Une retouche locale change une fonction voisine** : `asmdiff` a montré `MTH_fn_vVectorPlaneProjection`
  (leçon 2) et `AI_fn_vFirstInit` (leçon 5) modifiées par une retouche faite ailleurs.

## Modifier

Reproduis toi-même le piège 1, sur la leçon 4 : ajoute la trace `[tuto]` à la fin de `R3GLUE_vSyncHostState`
(`port/glue/r3_glue.c`), reconstruis, puis restaure le fichier **sans** reconstruire, et lance :

```
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
git checkout -- port/glue/r3_glue.c
git status --short
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 30 $T/l10a.log R3_NO_VIDEO=1 R3_TUTO_TRAME=1
grep '^\[tuto\]' $T/l10a.log
```

## Vérifier

`git status --short` ne montre que les dossiers non suivis qui étaient déjà là (`book/`, `manual/`,
`tutorial/`), et pourtant :

```
arrêté après 30 s
[tuto] trame 0 niveau  mode 1
[tuto] trame 300 niveau menumap mode 9
[tuto] trame 600 niveau menumap mode 9
[tuto] trame 900 niveau menumap mode 9
[tuto] trame 1200 niveau menumap mode 9
```

Reconstruis, relance la même commande dans `$T/l10b.log`, et compte :

```
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 30 $T/l10b.log R3_NO_VIDEO=1 R3_TUTO_TRAME=1
grep -c '^\[tuto\]' $T/l10b.log
```

```
0
```

Cinq lignes avant, zéro après : c'est la preuve écrite que ton retour en arrière est complet. Remarque au
passage que, sans `R3_LEVEL`, le jeu reste dans `menumap`, en mode 9 dès l'écran-titre.

## Défaire

```
git status --short
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

Rien dans le dépôt, un exécutable qui correspond au dépôt. Les journaux de cette leçon (`$T/*.log`) peuvent
partir avec le reste de `$T` à la fin du cours.
