# Leçon 2 — Lire une fonction de l'original et sa version C

## Objectif

Aller d'une fonction de l'exécutable Mac à sa version C et retour, savoir ce que promet le commentaire
d'adresse qui la précède, et montrer qu'une retouche de lisibilité ne change pas le code que le banc compare,
alors qu'une retouche de l'ordre des calculs le change.

## Lire

* `docs/decompilation.md`, « Pourquoi la version Mac PowerPC plutôt que Windows » : pourquoi la référence est le Mac
  (noms décorés avec les types, structures décrites champ par champ, exécution fonction par fonction).
* `docs/decompilation.md`, la règle « Avant chaque fonction, un commentaire qui commence par les décalages… » et le
  paragraphe « Lisibilité ».
* `src/mth/mth.c` : l'en-tête du fichier et les quatre premières fonctions. C'est le module le plus simple du
  moteur (mathématiques), et le premier qui a été prouvé.
* `src/platform/r3_base.h` : `R3_FMA`, `R3_FMS`, `R3_CHECK_OFFSET`.

## Lancer

### Le commentaire d'adresse

```
grep -n '^/\* 0x' src/mth/mth.c | head -4
```

```
17:/* 0x82e50 */
23:/* 0x83a70 */
29:/* 0x85cc0 0x4ee0 */
35:/* 0x85d00 : y*y, puis + x*x, puis + z*z (deux fmadds) */
```

Chaque fonction C est précédée d'un commentaire qui **commence par les décalages de toutes ses copies dans la
section de code** du fragment Mac. `MTH_M_xAbs` a deux copies (le compilateur d'origine, CodeWarrior, a
dupliqué certaines fonctions en ligne) : `0x85cc0` et `0x4ee0`. Ce commentaire n'est pas décoratif : le banc
(`tools/difftest2.py`) et l'avancement (`tools/status.py`) le lisent pour savoir **quelles fonctions de
l'original comparer à quelle fonction C**. Une fonction sans lui n'est jamais testée.

Après les adresses, une phrase dit ce que fait la fonction, et ce qui n'est là que pour la fidélité. Pour le
produit scalaire : `y*y, puis + x*x, puis + z*z (deux fmadds)`.

### L'index des fonctions de l'original

```
cut -f1-3 build/functions.tsv | grep MTH3D_M_xDotProductVectorORG
```

```
0x085d00	144	MTH3D_M_xDotProductVectorORG__FP17MTH3D_tdstVector_P17MTH3D_tdstVector_
```

Décalage, taille, **nom décoré**. La décoration de CodeWarrior porte les types des paramètres :
`__F` (fonction), `P17MTH3D_tdstVector_` (pointeur vers un type dont le nom fait 17 caractères), deux fois.
C'est de là que viennent les signatures du C, et c'est ce que le banc lit pour savoir quoi mettre dans quels
registres. L'exécutable Windows du même jeu n'a qu'environ 200 noms, sans types ; le Mac en a près de 6 800.

Les correspondances d'adresses (`docs/decompilation.md`, paragraphe « Correspondance d'adresses », juste avant la section
« État ») :
section de code = décalage tel quel ; données = décalage + `0x2c5350` dans les outils d'IDA ; le TOC (registre
r2) pointe à données + `0x8000`. Les globales ont leur registre par module : `src/*/globals.tsv`, nom, décalage
dans la section de données, taille, type et rôle.

### L'original lui-même

```
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | head -1
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | wc -l
python3 tools/disas.py MTH3D_M_xDotProductVectorORG | grep -c fmadds
```

```
### MTH3D_M_xDotProductVectorORG__FP17MTH3D_tdstVector_P17MTH3D_tdstVector_ @ 0x85d00
      11
2
```

`tools/disas.py MOTIF` désassemble (par llvm-mc, mis en cache dans `build/`) les fonctions du fragment dont le
nom contient le motif, et annote les chargements par le TOC. Ici : un en-tête, dix instructions, dont **deux
fusions multiplication-addition**. Ce cours ne reproduit pas l'assembleur du jeu ; ouvre-le chez toi, il est
court. Ce qu'il faut y voir : l'ordre. Le produit Y×Y est fait d'abord, puis X×X lui est **ajouté en une seule
opération arrondie une fois** (`fmadds`), puis Z×Z de même.

C'est exactement ce que dit le C :

```c
MTH_tdxReal xDot = p_stA->xY * p_stB->xY;
xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);
return R3_FMA(p_stA->xZ, p_stB->xZ, xDot);
```

`R3_FMA(a, b, c)` est `__builtin_fmaf` : `a * b + c` avec **un seul arrondi**. Le projet compile avec
`-ffp-contract=off` : le compilateur n'a pas le droit de fusionner de lui-même, donc chaque fusion de l'original
est écrite, et aucune autre n'apparaît. C'est ce qui rend le résultat identique **au bit près** sur PowerPC,
arm64 et x86-64.

### Deux mots à reconnaître

```
cat src/*/*.c | grep -c "supposé"
cat src/*/*.c | grep -cw "sic"
```

```
678
166
```

* « **supposé** » marque un nom ou un rôle deviné. Le code est exact ; le nom peut être faux. Exemple vécu à
  la leçon 4 : le mode moteur 9 s'appelle `MAIN_C_ucEngineModeChangeLevel` dans `src/main/main.c` et
  `R3GLUE_C_ucEngineModePlaying` dans `port/glue/r3_glue.c`.
* « **sic** » marque un comportement fautif de l'original reproduit exprès. Le code de référence reproduit les
  bugs ; ils sont recensés dans `docs/bugs_originaux.md`. Ne les « corrige » pas dans `src/` : ce serait une
  divergence que le banc signalerait, et le comportement du jeu changerait.

## Modifier

Deux retouches de `MTH3D_M_xDotProductVectorORG`, l'une après l'autre. D'abord, prends une photo de
l'assembleur PowerPC de tout `src/`, tel que le banc le compile. L'outil est `tools/native/asmdiff.py` ; il
range ses photos dans `build/asmsnap/`, qui est partagé : on le redirige vers ton dossier.

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('avant')"
```

```
3695 fonctions, 0 fichier(s) en erreur
```

**Retouche 1, de lisibilité** : renomme la variable `xDot` en `xSum` (trois occurrences) et ajoute un
commentaire `/* Y d'abord, comme l'original */` au bout de la première ligne.

**Retouche 2, de calcul** : ensuite, échange X et Y dans les deux premières lignes (X×X d'abord, puis Y×Y
fusionné). Mathématiquement, c'est la même somme.

## Vérifier

Après la retouche 1 :

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('l02'); sys.exit(asmdiff.diff('avant', 'l02', ['src/mth']))"
```

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

Le code compilé n'a pas bougé d'une instruction : la retouche est neutre, pour le banc comme pour le jeu.

Après la retouche 2 (photo `l02b`) :

```
3695 fonctions, 0 fichier(s) en erreur
2 modifiée(s), 0 disparue(s), 0 nouvelle(s)
  MODIFIÉE MTH3D_M_xDotProductVectorORG
  MODIFIÉE MTH_fn_vVectorPlaneProjection
```

Deux fonctions modifiées, pas une : `MTH_fn_vVectorPlaneProjection` appelle le produit scalaire, et clang l'a
mis en ligne. Une retouche locale peut changer le code d'une fonction voisine ; c'est pourquoi `asmdiff`
compare tout et pas seulement le fichier touché. Et le banc (leçon 3) confirme que ce n'est plus le même
calcul :

```
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
ÉCHEC MTH3D_M_xDotProductVectorORG @ 0x85d00 : 76/3000 ; cas 27 [('p', 1207962160), ('p', 1207961744)] : f1 : original 34376544256.0 / recompilé 34376548352.0
```

Un écart au dernier bit de la mantisse : l'ordre des additions flottantes compte.

## Défaire

```
git checkout -- src/mth/mth.c
git status --short
```

Le dépôt est revenu à l'état d'avant (seuls `book/`, `manual/` et `tutorial/` y apparaissent, écrits à côté de
toi). Pas de reconstruction native à faire : tu n'as rien compilé pour arm64 dans cette leçon. Les photos
d'`asmdiff` restent dans `$T/asmsnap` ; la leçon 5 s'en resservira.
