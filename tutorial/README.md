# Travailler à la main sur Rayman 3 — un cours

*[English version](en/README.md)*

Ce cours sert à **changer le projet soi-même** : trouver où vit un comportement, lire la fonction de l'original
qui le porte, faire la modification, la voir dans le jeu natif, et la prouver au banc. Chaque leçon tient en une
séance, et chaque exercice est une vraie modification que tu fais, compiles, observes, puis défais.

Le projet est une **décompilation fonctionnelle** de Rayman 3 dans sa version Mac 1.0.2 (PowerPC, 2003) : du C
ordinaire, vérifié fonction par fonction contre l'exécutable d'origine émulé, et un **portage natif** arm64 de ce
même C (SDL3 pour la fenêtre et les entrées, Vulkan par MoltenVK pour le rendu, FFmpeg pour les films).

**À qui il s'adresse :** à quelqu'un qui connaît le C (pointeurs, structures, préprocesseur, édition de liens) et
le shell, et rien de Rayman 3, de son moteur ni de ce dépôt. Tu n'auras pas à lire d'assembleur PowerPC pour
suivre le cours : quand une leçon s'appuie sur l'original, elle te fait compter ou repérer, pas déchiffrer.

**Ce qu'il n'est pas :**
- ni le livre, `../book/`, qui raconte le moteur et le portage dans l'ordre, pour être lu ;
- ni le manuel, `../manual/`, qui décrit les outils et les options pour être consulté.

Ici, on fait : chaque leçon dit quoi ouvrir, quoi lancer, quelle ligne de sortie regarder, quoi changer.

## Comment une leçon est construite

Chaque leçon a les mêmes six parties :

| partie | ce qu'elle donne |
|---|---|
| **Objectif** | une phrase : ce que tu sais faire à la fin |
| **Lire** | les seuls fichiers et fonctions utiles à la leçon, dans l'ordre |
| **Lancer** | les commandes exactes, et les lignes de sortie à repérer |
| **Modifier** | une petite modification réelle, faite par toi |
| **Vérifier** | la preuve que la modification fait ce que tu crois : un banc, un relevé, une image, une comparaison |
| **Défaire** | le retour à l'arbre propre, et la preuve qu'il est propre |

Les sorties reproduites ont été obtenues en lançant les commandes sur l'arbre du commit `cd3b67b`, le
2026-12-12, sur un Mac Apple Silicon chargé par d'autres travaux. Seul le chemin du dossier de travail a été
remplacé par `/tmp/r3tuto`. Si tes sorties diffèrent, quelque chose a changé : c'est déjà une chose à comprendre
avant de continuer. Aucune durée ni cadence d'images citée ici n'est une valeur de référence : la machine
n'était pas au repos.

Les leçons nomment **des fonctions et des fichiers, pas des numéros de ligne** : les lignes bougent à chaque
commit, les noms rarement. Pour aller à une fonction : `grep -n 'NomDeFonction' fichier`.

## Les leçons

| n° | leçon | tu vas |
|---|---|---|
| 0 | [Installation et premier lancement](00-installation.md) | vérifier l'environnement, compiler le jeu natif dans ton dossier, le lancer 40 s sans fenêtre ni son |
| 1 | [L'arborescence](01-arborescence.md) | savoir ce que contiennent `src/`, `port/`, `tools/`, `docs/`, et suivre un nom de `src/` jusqu'à l'édition de liens |
| 2 | [Lire une fonction](02-lire-une-fonction.md) | aller d'une adresse de l'original à sa version C, et lire ce que le commentaire d'adresse promet |
| 3 | [Prouver une fonction au banc](03-prouver-au-banc.md) | faire passer `difftest2.py`, casser une fusion flottante, voir le banc ne rien voir à 50 cas puis la trouver à 3 000 |
| 4 | [La trame du moteur](04-la-trame.md) | suivre une trame de `fn_v_EngMain_MainLoop` à `fn_vOneTrame`, poser une trace de mise au point dans la colle |
| 5 | [L'IA : une procédure de la table](05-ia-procedures.md) | relever les procédures que joue l'écran-titre, et prouver que ta trace ne touche pas le code du banc |
| 6 | [Le rendu](06-rendu.md) | lire le relevé Direct3D 8, trouver l'étage de carte d'éclairage, casser `MODULATE2X` dans le nuanceur et le mesurer |
| 7 | [Le son](07-son.md) | suivre une requête de son jusqu'à son événement nommé, et casser le décodeur ADPCM sous `sndtest` |
| 8 | [Entrées scriptées et captures](08-entrees-captures.md) | piloter les menus par `R3_INPUT_SCRIPT`, capturer des images par `R3_RENDER_CAPTURE` |
| 9 | [Un dorsal dans `port/`](09-un-dorsal.md) | écrire un dorsal de rendu, le choisir à la construction, et vérifier la règle des appels de plate-forme |
| 10 | [Les pièges](10-les-pieges.md) | reconnaître par leur symptôme les erreurs qui ont déjà coûté du temps ici |
| 11 | [Synthèse](11-synthese.md) | trouver ce que l'IA du jeu fait quand on quitte l'écran-titre, de la touche au nom de la procédure |

## Quatre règles avant de commencer

1. **Les données du jeu et l'environnement émulé sont en lecture seule.** `$R3ENV` (racine Mac OS X,
   jeu installé, version PC) se monte avec `-readonly` ; rien de ce cours n'y écrit. Les sauvegardes (`*.sav`)
   et les dossiers partagés `build/jeu`, `build/play_user`, `build/asmsnap` ne sont pas à toi : le cours
   ne les touche jamais.
2. **Tout ce que tu produis va dans ton dossier de travail**, hors du dépôt : `T=/tmp/r3tuto` dans tout le
   cours. Exécutable, journaux, captures, dossier utilisateur du jeu, construction du banc.
3. **Le jeu ne se lance que par `tools/native/run.sh`**, borné en secondes, sans fenêtre et sans son par défaut,
   avec `R3_NATIVE_OUT=$T/build` et `R3_USER_DIR=$T/user`. Un lancement à la fois.
4. **Défaire, c'est restaurer le fichier ET reconstruire.** `git diff` doit être vide à la fin de
   chaque leçon, et l'exécutable de `$T/build` doit de nouveau correspondre à l'arbre : un binaire construit
   avant le retour en arrière garde ta modification (leçon 10).

Le cours tutoie son lecteur. Les noms de fonctions, d'adresses et d'événements cités viennent du jeu ou de son
exécutable ; aucune ligne d'assembleur, aucune donnée ni image du jeu n'est reproduite dans ces pages.
