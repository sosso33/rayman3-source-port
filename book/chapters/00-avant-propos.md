<div class="titre">

# Le moteur de Rayman 3, lu et reconstruit

<p><strong>La version Mac 1.0.2 (PowerPC), sa décompilation fonctionnelle et son portage natif</strong></p>
<p>Un livre pour développeurs, à lire dans l'ordre</p>
<p><em>Brouillon du 2026-12-12</em></p>

</div>

<!-- TDM -->

# Avant de commencer

## À qui s'adresse ce livre

Vous écrivez des jeux ou des outils. Vous connaissez sans doute Unity, vous avez écrit du C et un peu de
C++, vous avez déjà poussé des triangles dans OpenGL ou dans Vulkan, et peut-être lu quelques lignes
d'assembleur. Vous n'avez jamais ouvert un moteur de 2003 de l'intérieur, et vous aimeriez comprendre comment
on en reconstruit un : non pas la liste de ses formats de fichiers, mais la façon dont il est bâti, et ce qu'il
faut faire pour qu'il tourne de nouveau, à l'identique, sur des machines que ses auteurs n'ont jamais vues.

Ce livre suit un jeu, *Rayman 3*, dans une version précise : celle que Zonic a portée sur Mac à la fin de 2003,
mise à jour en 1.0.2. Il raconte comment le projet rayman3-source-port a lu son exécutable PowerPC, l'a réécrit en C
fonction par fonction en prouvant chaque fois que le C fait exactement la même chose, puis a sorti ce C de son
cocon pour en faire un programme natif 64 bits, avec un rendu Vulkan, un son SDL3 et des films décodés par
FFmpeg. C'est ce programme que le livre appelle le **portage natif**. Ce n'est pas une recompilation statique :
aucun code machine n'est traduit automatiquement, c'est le C réécrit qui est compilé.

## Ce que ce livre n'est pas

Ce dépôt a aussi un **manuel** (`../manual/`), rédigé en parallèle : c'est l'ouvrage de référence, celui
qu'on ouvre avec une question précise. Ce livre est l'autre chose : il se lit **de la première page à la
dernière**, chaque chapitre s'appuie sur les précédents, il garde peu de chiffres (seulement ceux qui portent
une idée) et il explique les mécanismes par des schémas et des comparaisons.

Les deux sont des récits **dérivés**. Les constats, avec leurs preuves, sont dans les documents de `../docs/`
et dans le `../docs/decompilation.md` du projet ; le code de `../src/` et de `../port/` est la vérité dernière. **Si ce livre
contredit `docs/`, c'est `docs/` qui a raison**, et le livre n'est jamais cité comme preuve de quoi que ce soit.
Quand les documents disent d'une chose qu'elle est « supposée » ou « à vérifier », le livre le dit aussi.

## Comment il est organisé

**La partie I** présente le jeu et la méthode : pourquoi la version Mac, comment on lit un exécutable
PowerPC, et comment on prouve qu'une fonction réécrite en C est la même que l'originale.

**La partie II** ouvre le moteur : ce que fait une trame, comment les niveaux sont chargés (et pourquoi c'est
le plus gros chantier du portage), le petit ordinateur qui exécute les scripts des personnages, et le monde
où ils vivent : hiérarchie, secteurs, collisions, caméras.

**La partie III** traite de ce qui sort de la machine : l'image telle que le jeu la demandait à Direct3D 8,
l'image telle que le portage la rend avec Vulkan, le son, et les films.

**La partie IV** rassemble l'architecture du portage (une interface abstraite par service, un dorsal par
plate-forme) et ce qui reste ouvert.

Au fil des chapitres, des encadrés comme celui-ci traduisent une idée dans des termes que vous connaissez
peut-être déjà :

> **Depuis Unity :** un encadré de ce genre rapproche un mécanisme du moteur de l'idée la plus proche dans
> Unity, OpenGL ou Vulkan. La correspondance n'est jamais exacte, et l'encadré dit où elle s'arrête.

## Un exemple qui revient

Un lieu revient souvent : **Intro_15**, le premier niveau où l'on contrôle vraiment Rayman. On y voit une
cinématique où Murfy, le petit personnage volant qui sert de guide, explique les commandes ; des plateaux
entourés d'une eau qui reflète le ciel ; une porte de bois flanquée de piliers ; un tutoriel qui affiche
« To jump, press the jump button. », sans empêcher Rayman de se déplacer. C'est aussi le niveau où le
portage natif a buté le plus souvent, et presque chaque partie du moteur y a laissé une trace : la caméra, l'IA
de Murfy, le son des répliques, le reflet de l'eau, le chargeur de données. Quand un chapitre présente un
mécanisme, il dira souvent où on le voit dans Intro_15.

## Conventions

Les noms de fonctions et de structures sont ceux du code (`fn_vOneTrame`, `HIE_tdstSuperObject`) : ils viennent
pour la plupart de l'exécutable Mac lui-même, qui les a gardés (chapitre 2). Les chemins de fichiers sont
relatifs à la racine du dépôt. Les variables d'environnement du portage commencent par `R3_`. Les dates sont
celles du journal du projet, en décembre 2026.
