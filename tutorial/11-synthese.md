# Leçon 11 — Exercice de synthèse

*[English version](en/11-synthese.md)*

## Objectif

Répondre sans guide à une question sur le jeu avec tout ce que le cours a montré : **que fait l'IA du jeu quand on
quitte l'écran-titre ?** De la touche pressée (leçon 8) aux procédures appelées (leçon 5), nommées dans la
table, lues dans leur source (leçon 2), avec la preuve que l'instrument ne touche pas le code du banc (leçons 2
et 5), et un retour en arrière vérifié (leçon 10).

La leçon donne la démarche et les résultats obtenus en la rédigeant. Fais-la d'abord sans regarder la partie
« Vérifier ».

## Lire

* Tes propres notes des leçons 5 et 8 ; `$T/procnames.py` et `$T/l05.log` (le relevé de 40 s d'écran-titre
  sans entrée), si tu les as gardés.
* `src/ai_fn1/procedures2.c` et `src/ai_fn1/procedures4.c` : seulement le commentaire d'adresse des fonctions
  que ton relevé fera apparaître.

## Lancer

Le plan, en cinq étapes :

1. **Un témoin.** Le relevé `[proc]` de la leçon 5 : l'écran-titre, 40 s, aucune touche (`$T/l05.log`). Si tu
   ne l'as plus, refais-le.
2. **L'instrument.** Remets la trace de la leçon 5 dans `fn_p_stEvalProcedure` (sous `#ifdef R3_NATIVE`, avec
   la déclaration de `printf`), et prouve par `asmdiff` qu'elle ne change rien pour le banc :

   ```
   python3 -c "
   import sys; sys.path.insert(0, 'tools/native'); import asmdiff
   asmdiff.OUT = '$T/asmsnap'; asmdiff.snap('l11'); sys.exit(asmdiff.diff('avant', 'l11'))"
   ```

3. **L'expérience.** Reconstruis, et lance le script de la leçon 8 qui ouvre les options (`$T/options.txt` :
   Échap à 15 s, Bas, Entrée, `quit` à 40 s) :

   ```
   tools/native/build.sh $T/build
   R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 50 $T/l11.log \
       R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/options.txt
   ```

4. **La différence.** Les procédures vues dans l'expérience et pas dans le témoin, et l'inverse :

   ```
   comm -13 <(grep '^\[proc\]' $T/l05.log | sort) <(grep '^\[proc\]' $T/l11.log | sort) > $T/nouvelles.txt
   comm -23 <(grep '^\[proc\]' $T/l05.log | sort) <(grep '^\[proc\]' $T/l11.log | sort) > $T/absentes.txt
   python3 $T/procnames.py $T/nouvelles.txt
   python3 $T/procnames.py $T/absentes.txt
   ```

5. **Le source.** Pour chaque nouvelle procédure, le commentaire d'adresse de sa fonction, et le cas qui
   correspond à son identifiant.

## Modifier

La seule modification du dépôt est l'instrument de l'étape 2 : dix lignes dans `src/ai/ai.c`, natives
seulement. Tout le reste (script, journaux, listes) vit dans `$T`.

## Vérifier

Étape 2 :

```
3695 fonctions, 0 fichier(s) en erreur
0 modifiée(s), 0 disparue(s), 0 nouvelle(s)
```

Étape 3, l'extrait du journal autour de la touche Échap :

```
[proc] 661
[proc] 174
[script] 15.01 s, frame 843: down 0x01
[proc] 718
[proc] 719
[proc] 871
[script] 15.10 s, frame 849: up 0x01
[script] 20.01 s, frame 1143: down 0xD0
[script] 20.11 s, frame 1149: up 0xD0
[script] 22.01 s, frame 1263: down 0x1C
[script] 22.11 s, frame 1269: up 0x1C
[script] 40.00 s, frame 2343: quit 0x00
```

(horodatages des lignes `[script]` ôtés). Trois procédures apparaissent **pendant** l'appui sur Échap, aucune
nouvelle après Bas ni après Entrée : la page des options réutilise des procédures déjà vues.

Étape 4, les nouvelles :

```
718 fn_p_stSAV2SaveProcedure
719 fn_p_stSAV2SaveProcedure
871 fn_p_st2DMenuProcedure
```

et les absentes (vues dans le témoin, pas dans l'expérience) :

```
118 fn_p_stChangeActivationChannelProcedure
149 fn_p_stKillPersoAndClearVariableProcedure
200 fn_p_SetMechanicSpeedVector
398 fn_p_stTemporalChangeSighting
467 fn_p_stSetSPOCoordinates
494 fn_p_stSPORotate
504 fn_p_stSPORotate
505 fn_p_stSPORotate
514 fn_p_stSPORotateToIdentity
536 fn_p_stChangePersoHorizSighting
78 fn_p_stChangeActionProcedure
81 fn_p_stChangeActionProcedure
```

Étape 5, le source :

* `fn_p_st2DMenuProcedure` (`src/ai_fn1/procedures2.c`) : `/* 0x4d7e0 — menus 2D en jeu : principal (870),
  départ (871), photo (872), bonus (873, 874) */`. L'identifiant 871 ouvre le **menu de départ** : c'est le
  menu principal que la leçon 8 a capturé ;
* `fn_p_stSAV2SaveProcedure` (`src/ai_fn1/procedures4.c`, `0x4eee0`, identifiants 714 à 732) : en tête du
  fichier, `AI_C_eProcSAV2SetSingleValue` vaut 718 et `AI_C_eProcSAV2SetValueAtIndex` 719. Le script écrit
  des **champs de sauvegarde** (une valeur, puis une valeur dans un tableau) au moment où il ouvre le menu.

Ce que cela dit du jeu : l'écran-titre n'est pas un écran à part, c'est le niveau `menumap` dont l'IA, à
l'appui sur Échap, renseigne l'état de sauvegarde en mémoire et ouvre le menu 2D de départ. Rien n'est écrit sur
disque :

```
ls -A $T/user
```

ne montre que `Preferences` (les réglages du premier lancement), aucune sauvegarde. Les procédures absentes, elles, sont celles du décor de l'écran-titre (rotations d'objets
`SPO`, visées de caméra, changements d'action des persos) qui n'ont pas eu le temps de commencer : l'expérience
a quitté l'écran-titre à 15 s, le témoin y est resté 40 s. Une différence de relevés n'est une cause que si les
deux lancements ne diffèrent que par elle ; ici ils diffèrent aussi par la durée passée sur l'écran-titre,
et les absentes s'expliquent par là, pas par la touche.

Pour pousser plus loin, au choix :

* lancer `R3_SOUND_TRACE=1` dans la même expérience et nommer (leçon 7) les sons demandés à l'ouverture du
  menu ;
* refaire l'expérience avec une sauvegarde dans un dossier utilisateur **copié** (jamais une sauvegarde de
  référence elle-même) et voir si les identifiants SAV2 changent quand Continue devient active.

## Défaire

```
git checkout -- src/ai/ai.c
git status --short
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 20 $T/final.log R3_NO_VIDEO=1
grep -c '^\[proc\]' $T/final.log
```

```
0
```

Puis, le cours fini, supprime ton dossier de travail, qui contient des images, des sons et un exécutable tirés
du jeu :

```
rm -rf /tmp/r3tuto
```

`git status --short` ne doit plus montrer que ce qui était là avant toi.
