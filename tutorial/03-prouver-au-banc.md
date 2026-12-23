# Leçon 3 — Prouver une fonction au banc

*[English version](en/03-prouver-au-banc.md)*

## Objectif

Faire passer une fonction au banc différentiel (`tools/difftest2.py`), savoir ce qu'il compare et avec quoi,
casser une fusion flottante, et voir de ses yeux qu'un banc à 50 cas peut ne rien voir.

## Lire

* `docs/decompilation.md`, « Bancs » : le premier paragraphe (comment le banc compile, charge et tire ses entrées), puis les
  entrées « cache » et « nombre de cas ». Le reste (vitesse, garde-fous) au besoin.
* `docs/decompilation.md`, « Règles de compilation » : pourquoi `-ffp-contract=off`, `-fwrapv`, `-fno-strict-aliasing`.
* `tools/difftest2.py`, la fonction `main` : les options, la boucle sur `dt.discover()` (c'est là qu'on lit
  les commentaires d'adresse de la leçon 2), la ligne finale.

## Ce que fait le banc

`difftest2.py` :

1. compile tout `src/` (ou les modules donnés par `--src`) pour **PowerPC 32 bits** avec clang
   (`--target=powerpc-unknown-linux-gnu -mcpu=7450`), sans `R3_NATIVE` ;
2. charge cette image **et** le fragment d'origine (`../mac/fragments/00_Rayman_3.pef`) dans le même
   émulateur, un Unicorn corrigé pour se comporter comme le G4 (`build/unicorn-g4/`) ;
3. pour chaque copie d'origine trouvée par les commentaires d'adresse, tire des entrées au hasard (une zone de
   test de 4 Ko, des pointeurs vers elle, des petits entiers, des flottants avec leurs cas limites, les globales
   que la fonction lit), exécute l'original, puis la version C, sur la même mémoire ;
4. compare **au bit près** la mémoire écrite, les globales, le résultat entier (r3) et flottant (f1).

Un tirage où l'original lui-même fait une faute (un pointeur tiré au hasard qu'il déréférence) ne compte pas :
c'est une entrée invalide. `-n` fixe le nombre de cas **sans faute** à obtenir.

Quand le C appelle une fonction pas encore écrite, un raccord appelle celle de l'original : les deux versions
exécutent le même code appelé. La ligne finale les liste (« raccords vers l'original »).

## Lancer

Toujours avec les trois options qui gardent le banc dans ton dossier :

* `--build $T/ppc` : la construction PowerPC (sinon `build/ppc`, partagé) ;
* `--json $T/dt.json` : les résultats (sinon `build/difftest.json`, que lit `tools/status.py` pour tout le
  monde) ;
* `--no-cache` : ne lit ni n'écrit le cache partagé `build/bench_cache/`. Sans elle, une fonction dont
  l'empreinte (son assembleur, celui de ce qu'elle appelle, la version du banc) n'a pas changé est reprise du
  cache, marquée `[cache]`, sans être rejouée : c'est ce qu'on veut au quotidien, pas pour apprendre.

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (50 cas sans faute sur 52 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (1 testée(s), 0 du cache)
```

À lire : `OK`, l'adresse de la copie testée, `50 cas sans faute sur 52 tirés` (deux tirages ont fait fauter
l'original et n'ont pas compté), `0 globales` (la fonction n'en lit aucune).

Tout le module, sans motif :

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2
```

```
21 copie(s) à tester, 0 reprise(s) du cache ; 2 processus
21 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (21 testée(s), 0 du cache)
```

Sans motif, seules les lignes qui ne sont pas `OK` s'affichent (`-v` pour tout voir). Trois verdicts possibles
par copie : `OK`, `ÉCHEC` (avec le premier cas qui diffère), et « non vérifiée » : aucun tirage n'a laissé
l'original s'exécuter sans faute, **rien n'a été comparé**. Une fonction non vérifiée n'est pas une fonction
juste ; elle a besoin d'un état réaliste.

## Modifier

Remplace la première fusion par une multiplication suivie d'une addition, dans `MTH3D_M_xDotProductVectorORG`
(`src/mth/mth.c`) :

```
sed -i '' 's/    xDot = R3_FMA(p_stA->xX, p_stB->xX, xDot);/    xDot = p_stA->xX * p_stB->xX + xDot;/' src/mth/mth.c
git diff --stat
```

```
 src/mth/mth.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
```

Deux arrondis au lieu d'un. Grâce à `-ffp-contract=off`, clang ne refusionne pas de lui-même : le code compilé
fait bien ce qui est écrit.

## Vérifier

D'abord avec le nombre de cas par défaut :

```
python3 tools/difftest2.py --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (50 cas sans faute sur 52 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 1 s (1 testée(s), 0 du cache)
```

**Le banc passe.** La fonction est fausse, et 50 cas ne l'ont pas vu : la différence entre un et deux arrondis
ne se voit que quand le produit tombe à un demi-ulp près, et cela n'arrive pas dans les 50 premiers tirages de
la graine par défaut. Monte le nombre de cas, comme le faisait la première preuve de ce module :

```
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
ÉCHEC MTH3D_M_xDotProductVectorORG @ 0x85d00 : 49/3000 ; cas 55 [('p', 1207959736), ('p', 1207961760)] : f1 : original -19025.38671875 / recompilé -19025.390625
0 fonction(s) d'origine identique(s), 1 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 2 s (1 testée(s), 0 du cache)
```

Comment lire la ligne : 49 cas sur 3 000 diffèrent ; le premier est le cas 55 ; ses deux arguments sont des
pointeurs (`'p'`) dans la zone de test ; le registre qui diffère est **f1**, le résultat flottant ; l'original
rend `-19025.38671875`, le C `-19025.390625`. L'écart est de deux unités du dernier rang de la mantisse (2 ulp).

Deux enseignements, qui valent pour tout le projet :

* **un banc qui passe dit « je n'ai rien vu », pas « c'est juste ».** 50 cas pendant le travail, 200 dans
  `tools/suite.py`, beaucoup plus pour une fonction de calcul flottant pur, qui coûte peu ;
* **le hasard ne couvre pas tout.** Les conditions inversées (lire un test de branchement à l'envers) ont
  souvent passé le banc aléatoire. Elles ont été trouvées par le banc sur **états de jeu réels** : des
  instantanés de la mémoire pris dans le jeu original sous rppc, rejoués fonction par fonction
  (`tools/snaptest.py`), et par la **greffe** (`tools/graft.py`), qui appelle n'importe quelle fonction sur la
  mémoire d'un instantané. Ces deux bancs lisent `$R3ENV/snap` ; ce cours ne les lance pas, mais
  `docs/decompilation.md`, « Banc sur états de jeu réels », et l'entrée « Greffe sur état réel » de la section « État »
  disent comment.

## Défaire

```
git checkout -- src/mth/mth.c
git status --short
python3 tools/difftest2.py -n 3000 --src mth --build $T/ppc --json $T/dt.json --no-cache -j 2 MTH3D_M_xDotProductVectorORG
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    MTH3D_M_xDotProductVectorORG @ 0x85d00 (3000 cas sans faute sur 3163 tirés, 0 globales)
1 fonction(s) d'origine identique(s), 0 en échec, 0 non vérifiée(s) ; raccords vers l'original : aucun
durée : 1 s (1 testée(s), 0 du cache)
```

Le banc rejoue la version restaurée à 3 000 cas : c'est la preuve que le retour en arrière est complet. Rien n'a
été écrit hors de `$T` : ni dans `build/difftest.json`, ni dans le cache.
