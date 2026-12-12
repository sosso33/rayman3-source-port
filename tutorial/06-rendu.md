# Leçon 6 — Le rendu : la colle Direct3D 8 et le nuanceur de points

## Objectif

Suivre un dessin du jeu depuis son appel Direct3D 8 jusqu'au nuanceur de points Vulkan, lire le relevé des
états que le jeu demande, y trouver l'étage qui applique la carte d'éclairage, le casser, et mesurer l'effet sur
une image capturée, en tenant compte de ce qui varie d'un lancement à l'autre.

## Lire

* `docs/portage_natif.md`, l'entrée **Rendu** de la section « Couche du portage » : l'interface, les deux
  dorsaux, les variables `R3_*` du rendu, et le paragraphe « Relevé du menu » (ce que le jeu demande vraiment).
* `port/render/r3_render.h` : la liste des fonctions `R3REN_…` (une cinquantaine de lignes utiles).
* `port/glue/d3d8.c` : `r3d_vSubmit` (un dessin du jeu devient un `R3REN_Submit`), puis le bloc
  `if (r3d_bStatsOn())` qui produit les lignes `ds:` du relevé, puis `r3d_vCapture`.
* `port/render/vulkan/r3_fixed.frag` en entier (190 lignes) : `op`, `arg`, `main`.
* `port/render/vulkan/r3_render_vulkan.c` : `r3v_vFragSpec`, seulement pour voir d'où viennent les
  constantes `SC_…`.

## Le chemin d'un dessin

1. Le moteur (`src/gli/`) appelle Direct3D 8 par des **tables de méthodes**, comme du COM :
   `SetTextureStageState`, `SetRenderState`, `DrawIndexedPrimitive`… Sur Mac, c'était IndirectX, l'imitation de
   DirectX 8 du portage d'origine.
2. `port/glue/d3d8.c` fournit ces tables (`src/gli/gli_dx8.h`). Il retient les états, convertit les textures
   (dont l'ordre des octets du Mac), et à chaque dessin construit un état compact `R3REN_State` puis appelle
   `R3REN_Submit`.
3. Le dorsal `vulkan` choisit (ou crée) une **pipeline** pour cette clé d'état, et dessine avec un nuanceur
   « uber » qui émule le pipeline fixe de Direct3D : `r3_fixed.vert` (transformations, éclairage, brouillard) et
   `r3_fixed.frag` (étages de texture, spéculaire, brouillard, test alpha).

Dans `r3_fixed.frag`, chaque étage combine deux arguments par une opération `D3DTOP_…` : c'est `op()`, un
`switch` sur le numéro d'opération. Depuis le commit `cd3b67b`, la configuration des étages est une
**constante de spécialisation** de la pipeline (`SC_C0`…, remplies par `r3v_vFragSpec`) : le compilateur de
nuanceurs ne garde que le chemin utile. `R3_VK_NOSPEC=1` revient à la lecture par point, pour comparer.

## Lancer

Le relevé des appels du jeu, `R3_D3D_STATS=1`, est écrit aux images 60, 600, 3000 puis toutes les 3000 :

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/l06.log R3_D3D_STATS=1
sed -n '/relevé à l.image 600/,$p' $T/l06.log | grep 'ds:etage1'
```

```
[d3d] ds:etage1               2        513 0x01000201  x1696
[d3d] ds:etage1               5        513 0x01000201  x71446
[d3d] ds:etage1               5     131333 0x01020102  x47192
[d3d] ds:etage1             274        513 0x01000201  x2883
[d3d] ds:etage1             324        513 0x01000201  x120009
[d3d] ds:etage1             324      66049 0x01010201  x23
[d3d] ds:etage1             850        513 0x01000201  x4
[d3d] ds:etage1             850      66049 0x01010201  x4
[d3d] ds:etage1             850     131333 0x01020102  x8846
```

Chaque ligne est un état distinct de **l'étage 1** (le deuxième étage de texture) et le nombre de dessins qui
l'ont utilisé jusqu'à l'image 600. Le premier nombre identifie le format des sommets (324 = 0x144, le format
des dessins 2D ; 850 = 0x352…). Le deuxième est l'opération couleur et ses arguments, empaquetés
`op | arg1 << 8 | arg2 << 16` (le bloc `r3d_bStatsOn` de `d3d8.c`) :

* 513 = 0x000201 : opération 1, **`D3DTOP_DISABLE`** : pas d'étage 1, le cas courant ;
* 131333 = 0x020105 : opération **5, `MODULATE2X`**, argument 1 = 1 (`D3DTA_CURRENT`, le résultat de
  l'étage 0), argument 2 = 2 (`D3DTA_TEXTURE`, la texture de l'étage 1).

`MODULATE2X` sur l'étage 1, c'est la **carte d'éclairage** du décor : la couleur de la texture de base,
multipliée par la lumière précalculée, multipliée par deux (pour pouvoir éclaircir aussi bien qu'assombrir).
`docs/portage_natif.md` le note dans le relevé du menu : « MODULATE2X (étage 1, carte d'éclairage) ».
47 192 + 8 846 dessins en 600 images : l'écran-titre en est fait.

## Modifier

Dans `port/render/vulkan/r3_fixed.frag`, fonction `op`, retire le facteur 2 :

```
    case 5: return a1 * a2;                                    // MODULATE2X
```

au lieu de `return a1 * a2 * 2.0;`. Les nuanceurs sont compilés par `glslc` pendant `build.sh`
(`port/render/vulkan/build.sh`, sortie dans `$T/build/gen/`) : reconstruis.

```
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

## Vérifier

Capture l'image 600 du jeu (l'écran-titre), films sautés. **Le dossier de capture doit exister** : sinon,
rien n'est écrit et rien ne le dit (leçon 10).

```
mkdir -p $T/cap_mut
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l06m.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap_mut
grep capturée $T/l06m.log
```

```
[d3d] image 600 capturée : /tmp/r3tuto/cap_mut/image_00600.png
```

Il faut une image de référence prise de la même façon, donc **avec le nuanceur d'origine**. Fais-la après le
retour en arrière (partie « Défaire ») dans `$T/cap_ref`, puis compare avec ce petit script, `$T/imgdiff.py` :

```python
import sys
from PIL import Image, ImageChops, ImageStat
a = Image.open(sys.argv[1]).convert("RGB"); b = Image.open(sys.argv[2]).convert("RGB")
d = ImageChops.difference(a, b)
print("écart moyen par canal : %.1f / 255" % (sum(ImageStat.Stat(d).mean) / 3))
print("luminosité moyenne : %.1f -> %.1f" % (sum(ImageStat.Stat(a).mean) / 3, sum(ImageStat.Stat(b).mean) / 3))
```

```
python3 $T/imgdiff.py $T/cap_ref/image_00600.png $T/cap_mut/image_00600.png
```

```
écart moyen par canal : 21.7 / 255
luminosité moyenne : 47.7 -> 35.7
```

L'image est nettement plus sombre : un quart de luminosité en moins. Mais avant de conclure, il faut savoir
ce que vaut l'écart **entre deux lancements identiques**. Deux références prises avec le nuanceur d'origine
(l'une avec films, l'autre sans) :

```
écart moyen par canal : 7.2 / 255
luminosité moyenne : 47.4 -> 47.7
```

Deux images « identiques » diffèrent déjà de 7 sur 255 en moyenne. Si tu ouvres les deux PNG, tu vois
pourquoi : la caméra de l'écran-titre suit un trajet dans le décor, et elle avance **avec le temps réel**,
pas avec le numéro d'image. L'image 600 n'est pas prise au même endroit du trajet d'un lancement à l'autre.
L'écart pixel à pixel mélange donc ta modification et le mouvement de caméra ; la **luminosité moyenne**, elle,
ne bouge presque pas entre deux références (47,4 et 47,7) et chute nettement avec la modification (35,7).
Choisis toujours une mesure que le bruit du lancement ne domine pas, et mesure ce bruit d'abord.

Pour une comparaison au pixel près, il faut une scène fixe : un menu 2D (leçon 8), ou une position imposée
(`R3_TELEPORT`, `R3_DEBUG_TP`, `port/glue/r3_teleport.c` et `r3_hudtrace.c`).

## Défaire

```
git checkout -- port/render/vulkan/r3_fixed.frag
git status --short
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
mkdir -p $T/cap_ref
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l06r.log \
    R3_NO_VIDEO=1 R3_RENDER_CAPTURE=600 R3_RENDER_CAPTURE_DIR=$T/cap_ref
```

Ce dernier lancement sert deux fois : c'est la référence de la comparaison, et la preuve que l'exécutable a
retrouvé le nuanceur d'origine. Les PNG restent dans `$T` : ce sont des images du jeu, elles n'entrent jamais
dans le dépôt.
