# Leçon 1 — L'arborescence

## Objectif

Savoir ce que contient chacun des quatre dossiers du dépôt (`src/`, `port/`, `tools/`, `docs/`), d'où vient un
nom que le jeu appelle, et lire le bilan d'une édition de liens qui échoue.

## Lire

* `README.md`, section « Code recompilé (`src/`) et banc différentiel », jusqu'à « Bancs » non compris : la
  règle du commentaire d'adresse, les règles de compilation, la lisibilité.
* `docs/portage_natif.md`, section « Couche du portage » (`grep -n '^## Couche' docs/portage_natif.md`, puis
  `sed -n` sur une centaine de lignes) : ce que contient `port/`, couche par couche.
* `tools/native/inventory.py` : la docstring seule, quinze lignes.

## Lancer

### Les quatre dossiers

```
ls src | wc -l
ls src/*/*.c | wc -l
cat src/*/*.c | wc -l
```

```
      68
     279
  137369
```

| dossier | ce qu'il contient | compilé pour |
|---|---|---|
| `src/` | le **code du jeu** décompilé : un dossier par module du moteur (`mth` mathématiques, `hie` hiérarchie, `col` collision, `cam` caméra, `gli` affichage, `snd` son côté jeu, `ai*` l'IA…), plus `src/platform/` (types de base, règles) | PowerPC 32 bits (le banc) **et** arm64 (le jeu natif) |
| `port/` | le **portage** : ce que fournissaient sous Mac les bibliothèques autour du moteur (Win32 imité, DirectInput, Direct3D 8, la couche son usnd, QuickTime), réécrit derrière des interfaces | arm64 seulement |
| `tools/` | les outils Python et shell : bancs, lecteurs de données, chargeur de référence, construction native | — |
| `docs/` | les études et les relevés, datés ; `docs/bugs_originaux.md` recense les bugs de l'original que le code reproduit | — |

`src/` est **une seule source pour deux cibles**. Tout ce qui n'a de sens qu'en natif (64 bits, chargeur
natif, traces) est sous `#ifdef R3_NATIVE` : le banc compile sans, le jeu natif avec. La leçon 5 montre comment
prouver qu'une modification native ne touche pas la version du banc.

Les noms de fichiers en `_v7`, `_v11`, `_v16`, `_v22`… (74 fichiers) disent dans quelle **vague** de travail le
code a été écrit (`README.md`, section « État ») : `src/main/main_v16.c` contient `WinMain`, écrit à la vague 16.
Ce n'est pas une version du fichier : `main.c` et `main_v16.c` vivent ensemble, avec des fonctions différentes.

### `port/`, couche par couche

```
ls port port/*/
```

Chaque couche a **une interface** et **un ou plusieurs dorsaux** :

| couche | interface | dorsaux | choisi par |
|---|---|---|---|
| système (fils, verrous, temps) | `port/sys/r3_sys.h` | `posix/` | `R3_SYS` |
| hôte (fenêtre, entrées) | `port/host/r3_host.h` | `sdl3/` | `R3_HOST` |
| rendu | `port/render/r3_render.h` | `vulkan/`, `null/` | `R3_RENDER` |
| son | `port/sound/r3_sound.h` | `sdl3/`, `null/` | `R3_SOUND` |
| vidéo | `port/video/r3_video.h` | `ffmpeg/`, `null/` | `R3_VIDEO` |

Au-dessus des interfaces, sans dorsal :

* `port/*.c` : les services Win32 et Mac que le jeu appelle par leur nom (`win32_sync.c` fils et sémaphores,
  `win32_files.c` fichiers, `r3_path.c` traduction des chemins Windows, `cpp_classes.c` les classes C++ du
  portage Mac réécrites en C…) ;
* `port/glue/` : la **colle côté jeu**, compilée avec les en-têtes de `src/` : `r3_glue.c` (le `main`),
  `d3d8.c` (Direct3D 8 émulé sur l'interface de rendu), `snd.c` (les 53 fonctions usnd que le jeu appelle),
  `r3_zones.c` (le chargeur branché dans le jeu), et les traces de mise au point ;
* `port/loader/` : le chargeur natif des niveaux.

La règle qui tient tout cela : **rien en dehors d'un dorsal n'appelle une API de plate-forme**. Ni SDL hors de
`*/sdl3/`, ni Vulkan hors de `render/vulkan/`, ni pthreads hors de `sys/posix/`. La leçon 9 la vérifie.

### D'où vient un nom

Ouvre `src/platform/r3_base.h` et `src/platform/r3_port.h`. Le code du jeu n'inclut **aucun en-tête du
système** : il déclare lui-même ce qu'il appelle. Exemple, `R3_MemMove` : l'original appelait
`BlockMoveData(source, destination, taille)` de la boîte à outils du Mac ; le C écrit
`R3_MemMove(destination, source, taille)`, et le portage le définit (`port/r3_services.c`). Combien de fichiers
de `src/` en dépendent :

```
grep -rl "R3_MemMove(" src | wc -l
```

```
      71
```

## Modifier

Casse ce lien exprès : dans `port/r3_services.c`, renomme la définition de `R3_MemMove` en `R3_MemMove_essai`
(une seule ligne, celle qui commence par `void R3_MemMove(`), puis reconstruis :

```
sed -i '' 's/^void R3_MemMove(void \*p_vDst/void R3_MemMove_essai(void *p_vDst/' port/r3_services.c
git diff --stat
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

```
 port/r3_services.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
compilation : 0 échec(s) ; tailles 32 bits figées : 0
39 alias
1 symboles non définis : {'portage': 1}

fonction (0) : 

système (0) : 

portage (1) : R3_MemMove

autre (0) : 

fonctions du jeu non écrites, par famille :
```

## Vérifier

Trois choses à lire dans ce bilan :

* `compilation : 0 échec(s)` : chaque fichier compile seul. Le défaut n'apparaît qu'à l'édition de liens ;
* `portage (1) : R3_MemMove` : `tools/native/inventory.py` a **classé** le symbole manquant. Les catégories
  disent quoi faire : `globale` (une variable de l'original à définir), `fonction` (une fonction du jeu pas
  encore écrite en C), `système` (un import des bibliothèques du Mac que le portage doit fournir), `portage`
  (un service `R3_…` de `r3_port.h`), `autre` (à examiner) ;
* il n'y a plus d'exécutable :

```
ls $T/build/r3
```

```
ls: /tmp/r3tuto/build/r3: No such file or directory
```

Le détail de l'éditeur de liens est dans `$T/build/link.log` : `"_R3_MemMove", referenced from:` suivi des
fichiers objets qui l'appellent. Quand une modification fait apparaître une liste plus longue, commence par la
catégorie, pas par le premier nom.

C'est ici que `R3_BUILD_PASS=2` te protège : sans elle, une ligne `globale` dans ce bilan aurait déclenché la
régénération des globales **dans l'arbre partagé**, puis une seconde construction.

## Défaire

```
git checkout -- port/r3_services.c
git status --short
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

```
compilation : 0 échec(s) ; tailles 32 bits figées : 0
39 alias
édition de liens réussie
0 symboles non définis : {}
```

`git checkout -- fichier` ne convient que si le fichier ne contient rien d'autre de toi ; sinon, remets la ligne
à la main. Dans les deux cas, reconstruis : l'exécutable ne suit pas tout seul.
