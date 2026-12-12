# Leçon 5 — L'IA : une procédure de la table

## Objectif

Comprendre comment le jeu exécute ses comportements (des arbres de nœuds évalués par un interprète), relever
les procédures que l'écran-titre fait tourner, et prouver qu'une trace ajoutée dans `src/` n'existe qu'en natif :
le code que compare le banc reste identique à l'instruction près.

## Lire

* `src/ai/ai.c` en entier jusqu'à `fn_p_stEvalProcedure` (une centaine de lignes) : les quatre accesseurs de
  tables, `fn_p_stEvalTree`, les quatre `fn_p_stEval…`, et la macro `AI_M_NATIVE_MISSING`.
* `src/ai/ai.h` : `tdstNodeInterpret` (`lParam`, `ucType`, `ucDepth`) et `tdstGetSetParam`.
* `src/ai/globals.tsv` : les lignes `AI_g_a_stProcedureTable` et `AI_g_ucProcedureResult`.
* `src/ai_fn1/procedures4.c`, `fn_p_stSAV2SaveProcedure` : un exemple de procédure qui sert à plusieurs
  identifiants.

## Comment l'IA s'exécute

Le comportement d'un perso n'est pas du code compilé : c'est une **donnée** du niveau, un tableau de nœuds
`tdstNodeInterpret`, chacun avec un type (`ucType`), un paramètre (`lParam`) et une profondeur (`ucDepth`) qui
dit où s'arrêtent ses arguments. L'interprète est petit :

* `fn_p_stEvalTree` regarde le type du nœud et appelle `AI_g_a_fnEvalNode[type]` ;
* pour un nœud **procédure**, c'est `fn_p_stEvalProcedure` (`0x75310`) : elle prend la fonction C dans
  `AI_g_a_stProcedureTable[lParam]`, remet `AI_g_ucProcedureResult` à zéro, l'appelle sur les nœuds qui suivent
  (ses arguments), et rend le nœud d'après ;
* conditions, fonctions et opérateurs suivent le même schéma, avec leurs tables.

La table des procédures a **876 entrées**, mais beaucoup moins de fonctions C : une même fonction sert
plusieurs identifiants et relit le sien dans le nœud qui la précède (`p_stNode[-1].lParam`).
`fn_p_stSAV2SaveProcedure` couvre ainsi les identifiants 714 à 732. Les entrées sont dans le bloc
`#ifdef R3_NATIVE` en fin de `src/ai/ai.c` ; quelques-unes valent `0` avec un commentaire
`pas en C` (fonctions jamais écrites, que les données n'appellent pas).

En natif, `AI_M_NATIVE_MISSING` protège contre une entrée nulle : l'appel est signalé une fois
(`R3N_fn_pvMissingAIEntry`, `port/glue/r3_zones.c`), ses arguments sont sautés, le résultat vaut 0. Le banc,
lui, compile la macro à vide : l'original n'avait pas ce garde.

## Lancer

Prends une photo de l'assembleur PowerPC de référence, si tu n'as plus celle de la leçon 2 :

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('avant')"
```

```
3695 fonctions, 0 fichier(s) en erreur
```

## Modifier

Dans `fn_p_stEvalProcedure`, juste après la ligne `AI_M_NATIVE_MISSING(p_fnProcedure, "procédure");`, ajoute :

```c
#ifdef R3_NATIVE
    {   /* tutoriel, leçon 05 : premier appel de chaque procédure */
        static ubiU8 a_bSeen[1024];
        int printf(const char *szFormat, ...);
        if (p_stNode->lParam >= 0 && p_stNode->lParam < 1024 && !a_bSeen[p_stNode->lParam]) {
            a_bSeen[p_stNode->lParam] = 1;
            printf("[proc] %ld\n", (long)p_stNode->lParam);
        }
    }
#endif
```

La déclaration de `printf` n'est pas une coquetterie : le code du jeu n'inclut aucun en-tête du système
(leçon 1), et `ai.h` ne déclare pas `printf`. Sans elle, la compilation native échoue :

```
compilation : 1 échec(s) ; tailles 32 bits figées : 0
39 alias
8 symboles non définis : {'fonction': 2, 'globale': 6}
```

avec, dans `$T/build/compile.log` :

```
/Volumes/Crucial_X8/decomp/rayman3/recomp/src/ai/ai.c:116:13: error: call to undeclared function 'printf'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
```

Remarque le bilan : un seul fichier en échec, et l'édition de liens signale huit symboles manquants, dont six
« globales ». Ce sont les définitions que ce fichier aurait dû fournir. C'est exactement le cas où, sans
`R3_BUILD_PASS=2`, `build.sh` aurait régénéré les globales de l'arbre partagé.

## Vérifier

### 1. Le banc ne voit rien

```
python3 -c "
import sys; sys.path.insert(0, 'tools/native'); import asmdiff
asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('apres'); sys.exit(asmdiff.diff('avant', 'apres'))"
```

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

Zéro fonction modifiée sur 3 695 : le bloc `#ifdef R3_NATIVE` n'existe pas pour la cible du banc. C'est le
garde-fou de toutes les passes de portage (`README.md`, « Passe 64 bits ») : « assembleur PowerPC
inchangé ». Pour voir qu'il mord, retire les deux lignes `#ifdef R3_NATIVE` / `#endif` (garde le reste) et refais
une photo :

```
2 modifiée(s), 0 disparue(s), 0 nouvelle(s)
  MODIFIÉE AI_fn_vFirstInit
  MODIFIÉE fn_p_stEvalProcedure
```

`fn_p_stEvalProcedure`, évidemment ; mais aussi `AI_fn_vFirstInit`, une fonction voisine que tu n'as pas
touchée : la nouvelle variable statique et la chaîne ont déplacé ce que le code compilé adresse. Remets les
deux lignes, et `asmdiff` revient à `0 modifiée(s)`.

Le banc aléatoire confirme, avec ses limites :

```
python3 tools/difftest2.py --src ai --build $T/ppc --json $T/dt.json --no-cache -j 2 fn_p_stEvalProcedure
```

```
1 copie(s) à tester, 0 reprise(s) du cache ; 1 processus
OK    fn_p_stEvalProcedure @ 0x75310 (3 cas sans faute sur 1001 tirés, 1 globales)
```

**3 cas sans faute sur 1 001 tirés** : un répartiteur qui appelle une fonction prise dans une table, à un
indice tiré au hasard, fait fauter l'original presque à chaque fois. Le verdict `OK` repose sur trois cas. Pour
ce genre de fonction, la vraie preuve est celle de la photo `asmdiff` : le code n'a pas changé du tout.

### 2. Le jeu, lui, parle

```
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l05.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/l05.log
```

```
80
```

Quatre-vingts procédures différentes en 40 secondes d'écran-titre, sans aucune entrée. Pour les nommer, lis la
table dans le source. Écris ce petit script dans `$T/procnames.py` :

```python
import re, sys
t = open("src/ai/ai.c").read()
corps = re.search(r"AI_g_a_stProcedureTable\[\d+\] = \{(.*?)\};", t, re.S).group(1)
noms = [re.search(r"r3n_(\w+)|(fn_\w+) : pas en C", e).group(1) or "(" + re.search(r"(fn_\w+) : pas en C", e).group(1) + ")"
        for e in re.findall(r"\{[^{}]*\}", corps)]
for ligne in open(sys.argv[1], errors="replace"):
    if ligne.startswith("[proc] "):
        i = int(ligne.split()[1]); print(i, noms[i])
```

```
python3 $T/procnames.py $T/l05.log | head -12
```

```
188 fn_p_stCustomBitsProc
653 fn_p_stAGOProcedure
681 fn_p_stMultiPlayerProcedure
754 fn_p_stSoundProcedureSendRequest
697 fn_p_stGcSetActiveMcSlot
372 fn_p_stSetComputationFrequency
102 fn_p_stMiscProcedure
74 fn_p_stChangeMyComportIntelligenceProcedure
89 fn_p_stLoopKeyWord
384 fn_p_stSetBooleanInArray
90 fn_p_stEndLoopKeyWord
850 fn_p_stR3SetValue
```

Dans l'ordre de leur premier appel : des bits de perso, un effet AGO, une procédure « multijoueur » (681, une
de celles qui manquaient au début du portage et bloquaient la caméra de l'écran-titre, `docs/portage_natif.md`,
« Premières parties jouées »), une requête de son (754, que tu retrouveras à la leçon 7), une boucle
(`LoopKeyWord`/`EndLoopKeyWord` : les mots-clés de contrôle sont aussi des procédures)…

Pour aller plus loin sans lancer le jeu : `tools/ai_usage.py` relève, dans les données de chaque niveau, quels
identifiants de procédure, fonction et condition les arbres de comportement utilisent.

## Défaire

```
git checkout -- src/ai/ai.c
git status --short
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

Garde `$T/procnames.py` : la leçon 11 s'en sert. Et ne saute pas la reconstruction : la leçon 10 montre ce que
coûte un exécutable qui a gardé `[proc]` après le retour en arrière du source.
