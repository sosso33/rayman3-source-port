# 3. Prouver qu'une fonction est la même

## Le problème

Vous venez d'écrire en C une fonction de soixante lignes, d'après un désassemblage de trois cents instructions.
Elle compile. Comment savoir qu'elle fait **exactement** ce que faisait l'originale, sur toutes les entrées, y
compris le dernier bit d'un réel, y compris la façon dont elle écrit dans une globale, y compris ce qu'elle fait
d'un pointeur nul ?

On ne peut pas lancer le jeu après chaque fonction. Il faut un moyen d'exécuter **une** fonction de l'original
et la même fonction en C, dans les mêmes conditions, et de comparer. C'est le **banc différentiel**, la pièce
maîtresse du projet. Ce chapitre décrit ses trois formes, du plus mécanique au plus proche du jeu réel : le banc
sur entrées aléatoires, le rejeu d'instantanés pris en jeu, et la greffe sur un état réel. Il se termine par la
quatrième forme de vérification, la moins attendue : le portage lui-même.

## Le banc aléatoire

![Le banc différentiel.](figures/fig01-banc.svg)
<p class="legende">Figure 3.1 — Le banc différentiel : la même entrée, deux exécutions dans le même processeur
émulé, une comparaison au bit près.</p>

### Deux versions dans un même processeur

L'outil principal s'appelle `tools/difftest2.py`. Il compile tout `src/` **pour PowerPC**, avec clang, en
visant le G4, et lie le résultat à une adresse fixe. Il charge ensuite dans **le même** Unicorn le fragment
d'origine et ce code recompilé. Cet Unicorn n'est pas le standard : c'est celui de rppc, corrigé pour se
comporter comme le 7447A (conversions de réels, registre d'état des flottants, AltiVec). Les deux versions
s'exécutent donc sur le même processeur, à quelques mégaoctets l'une de l'autre.

Pour chaque fonction, le banc **tire des cas** :

- une zone de test de 4 Ko, remplie de valeurs choisies pour être intéressantes : des pointeurs vers la zone
  elle-même, de petits entiers, des réels avec leurs cas limites ;
- les arguments, d'après le nom décoré (un pointeur pointe dans la zone, un réel va dans un registre flottant) ;
- les globales **que la fonction lit**, et seulement celles-là, tirées au hasard elles aussi.

Il exécute l'original, remet tout à zéro (pile, mémoire de test, et tous les registres : l'histoire du banc
montre que des registres « oubliés » fuyaient d'un tirage à l'autre), exécute la version recompilée, et compare
**au bit près** : la zone de test, les globales, `r3` (sur la largeur du type rendu) et `f1`. Par défaut, il répète
jusqu'à obtenir cinquante cas où l'original s'exécute sans faute pendant le travail, deux cents pour la suite
complète.

> **Depuis Vulkan :** c'est l'esprit des tests de conformité d'une API graphique : on ne relit pas le code du
> pilote, on lui donne des entrées et on compare la sortie à celle de la référence, sur tant de cas que la
> probabilité d'un écart caché devient faible. La différence, c'est qu'ici la référence est un binaire de 2004.

### Appeler ce qui n'existe pas encore

Une fonction en appelle d'autres. Si l'une d'elles n'est pas encore réécrite, le banc ne s'arrête pas : tout
appel du code recompilé vers une fonction absente passe par un **raccord** généré, qui traduit la convention
System V en convention CFM (chapitre 2) et appelle l'original. Les deux versions exécutent alors **le même code
appelé**. C'est ce qui a permis d'avancer module par module, dans n'importe quel ordre, en vérifiant chaque pas.

Les appels par pointeur de fonction reçoivent le même traitement. Le C reste du C ordinaire (`p_fn(…)`) ; au
banc seulement, l'appel indirect est redirigé vers une petite routine qui saute directement à une fonction
recompilée, ou recale les arguments pour un vecteur de transition de l'original. Et quand le C prend l'adresse
d'une fonction pour la ranger ou la comparer, le banc lui substitue le vecteur de transition d'origine, pour que
les pointeurs rangés en mémoire soient ceux du jeu.

Les bibliothèques du système (mémoire, chaînes, `rand`, mathématiques) sont servies **à l'identique** aux deux
versions par des gestionnaires écrits en Python, et le banc compare aussi le **journal des appels** : une
fonction qui appelle `sprintf` avec d'autres arguments que l'original échoue, même si son résultat visible est
le même. Une chaîne littérale du C n'est pas à l'adresse de celle du jeu ; elle est comparée par son texte.

### Ce que le banc tolère, et ce qu'il ne sait pas trancher

Quelques écarts sont admis, parce qu'ils ne sont pas portables de toute façon : la charge utile et le signe
d'un NaN quand plusieurs opérandes en sont ; une lecture de la page zéro par l'original seul, quand CodeWarrior
a avancé une lecture avant le test du pointeur ; une boucle sans fin des deux côtés, sur une liste chaînée tirée
au hasard qui se referme.

Un cas où **seul l'original fait une faute** est déclaré indécidable : c'était une entrée invalide pour lui, et
on ne compte que les tirages où il s'exécute proprement. Une faute du seul code recompilé, en revanche, reste un
échec. Et une fonction pour laquelle **aucun** tirage ne passe dans l'original est « non vérifiée » : rien n'a
été comparé, il lui faut un état réaliste. C'est le cas typique d'une fonction qui suit trois pointeurs
successifs dans des structures du moteur : au hasard, on ne tombe jamais sur une chaîne valide.

### Un banc qui doit être rapide

La suite complète rejoue plusieurs milliers de fonctions. Deux idées la rendent supportable. D'abord, un
**cache par empreinte** : une copie d'origine n'est rejouée que si quelque chose a changé dans ce qui la
concerne (l'assembleur normalisé de la fonction recompilée et de tout ce qu'elle appelle, les adresses
utilisées, la signature, le nombre de cas, la version du banc). Ensuite, le **parallélisme** : la compilation se
fait une fois, puis les fonctions sont réparties sur plusieurs processus, les plus longues d'abord. Une mesure
du 8 décembre donne l'ordre de grandeur : sur quatre modules, 385 secondes cumulées sont passées à 94, surtout
parce que les entrées sont prises dans une réserve de mots aléatoires générée une fois, au lieu d'être tirées
une à une en Python.

## Les états réels : capturer pendant une partie

Le banc aléatoire a une faiblesse structurelle, que le projet a mesurée très tôt : **une condition inversée sur
une valeur rare passe le banc**. Si une branche ne se prend que quand un octet vaut 7 ou 8, ou quand une souris
est branchée, quelques centaines de tirages ne la verront jamais. Il faut des entrées que le jeu produit
vraiment.

D'où la capture. Un ajout local à rppc remplace la première instruction de chaque fonction visée par une
**passerelle** native : quand le jeu entre dans la fonction, la passerelle prend un **instantané** (tous les
registres et toutes les pages de mémoire lisibles), puis exécute l'instruction d'origine dans un petit relais et
rend la main. En dehors des appels visés, le jeu ne ralentit pas. Les pages sont rangées par contenu : une page
identique n'est écrite qu'une fois, d'un instantané à l'autre.

`tools/snaptest.py` rejoue ensuite chaque instantané : il recharge la mémoire aux mêmes adresses, page par page
au premier accès (une fonction touche quelques centaines des quelque 73 000 pages), exécute l'original puis le C,
et compare les valeurs finales de toutes les adresses écrites hors de la pile, les appels natifs et les registres
de retour.

Les premières captures, le 4 décembre, ont tout de suite payé : deux vraies erreurs que le banc aléatoire
laissait passer, deux conditions inversées. Les suivantes en ont trouvé d'autres : un matériau dont la couleur
diffuse était écrite dans les mauvais champs, des tests de capacités matérielles inversés, une fin de fonction
prise pour du code mort. Quand un écart restait obscur, une **trace des écritures** (chaque écriture dans une
zone donnée, avec l'adresse de l'instruction et l'appelant, dans les deux exécutions) le tranchait.

### Quand capturer ne rapporte plus

Les captures se jouent à la main, dans le jeu émulé : on arme la capture une fois dans le niveau voulu, on joue,
on recommence. Le projet a écrit un plan de capture méthodique (`docs/plan_capture.md`) : pour chaque fonction
jamais capturée, remonter le graphe des appels jusqu'à un déclencheur (un identifiant de l'IA utilisé par un
niveau, une action de menu, un type d'effet) et en déduire une étape de jeu. Le bilan, honnête, est dans ce même
document : les étapes jouées ont très peu rapporté. Changer de niveau a capturé 2 fonctions sur 36 visées, mourir
sous les coups 0 sur 10. Le lien « supposé » entre une action du joueur et une fonction ne tient pas assez
souvent, parce que l'action ne prend pas la branche qui appelle la fonction. Les captures se sont arrêtées le
9 décembre.

## La greffe : construire l'état qu'on ne sait pas jouer

La dernière forme de banc combine les deux précédentes. `tools/graft.py` appelle **n'importe quelle** fonction,
l'original puis le C, sur la mémoire d'un instantané pris en jeu, même si cette fonction n'était pas en cours
d'appel à ce moment-là. On lui pose les arguments qu'on veut, on peut préparer plusieurs cas, remplacer par des
bouchons les fonctions qui feraient un appel au noyau, et mesurer la **couverture** : la part des instructions de
l'original effectivement exécutées.

Cette mesure de couverture, ajoutée au banc aléatoire aussi, a donné une liste nette : 355 fonctions jamais
capturées et mal couvertes. La vague 10 les a toutes vérifiées par greffe, la plupart à 90–100 % de l'original.
Pour les fonctions que les données du jeu n'utilisent jamais, il a fallu **construire** l'état : des arbres de
l'IA, une caméra en mode tir, des liens entre personnages, des lumières. Cette vague a corrigé douze conditions
inversées que ni le banc aléatoire ni les captures n'avaient vues.

```text
  banc aléatoire        rejeu d'instantanés          greffe sur état réel
  (entrées tirées)      (le jeu a appelé la          (on appelle la fonction
                         fonction, on rejoue)          sur un état pris en jeu)
  rapide, exhaustif     réaliste, mais limité        réaliste ET dirigé :
  sur les cas simples   à ce que le joueur a          arguments posés, couverture
                        fait déclencher               mesurée
```

## Les bugs de l'original

Un banc qui compare au bit près a une conséquence immédiate : **le C doit reproduire les erreurs de
l'original**. Corriger un bug changerait le comportement, et le banc le signalerait comme un écart. Le code de
référence les garde donc, avec un commentaire `sic`, et `docs/bugs_originaux.md` les recense pour qu'un portage
puisse décider en connaissance de cause de les garder ou de les corriger derrière une option.

Le document en compte des dizaines. Quelques exemples donnent le ton :

- une copie mémoire de la caméra qui, pour les derniers octets, avance de **quatre** octets à chaque fois au lieu
  d'un ;
- un masque de couleur du format 16 bits R5G6B5 où le rouge déborde dans le vert ;
- une remise à zéro des tailles de pile d'animation qui n'écrit zéro que dans les tailles **déjà** nulles, et
  n'a donc aucun effet ;
- une table de 32 masques de boutons lue jusqu'à 63 entrées ;
- un décodage de sauvegarde dans un tampon de 1 024 octets jamais agrandi (les sauvegardes du jeu se décodent en
  510 octets : le débordement n'arrive pas en pratique).

Le projet a appris à ne pas classer trop vite. Un audit indépendant de ce document, le 8 décembre, a relu chaque
entrée dans l'assembleur : deux entrées étaient fausses, et une troisième était en réalité une condition
inversée **du C**, prise pour un bug de l'original. Le même malentendu s'est reproduit plus tard pour deux
fonctions de la collision et de l'IA. La leçon est simple : un « bug de l'original » est une affirmation sur
l'assembleur, et elle se vérifie dans l'assembleur, pas dans le C.

## Le portage comme dernier banc

Restait un angle mort. Les bancs comparent ce qu'une fonction écrit en mémoire ; certaines erreurs ne se voient
qu'en jouant. Le cas le plus parlant vient d'Intro_15. Dans le portage natif, après la cinématique d'ouverture, la
caméra restait figée de côté et un triangle noir apparaissait en bas de l'écran. La cause était une condition de
l'IA, « le personnage est-il dans le rayon de ce point de passage ? », qui rendait l'inverse de l'original. Le banc
aléatoire n'atteignait la comparaison qu'une fois sur 4 001 tirages, et le rejeu des instantanés ne compare pas la
pile, où la fonction écrit son résultat. En natif, le personnage qui dirige les caméras entrait dès la quatrième
trame dans une règle dont il ne sortait plus, et imposait sa caméra à chaque trame.

Ce n'est pas un cas isolé. En jouant au portage, on a trouvé près d'une dizaine d'erreurs de décompilation de ce
genre : types de sons 0 et 2 intervertis (la caméra restait figée sur Murfy parce que l'IA attendait la fin d'une
réplique qui ne finissait jamais), écriture de champ réussie prise pour une erreur fatale, test de masque d'un
module d'affichage mal traduit (le reflet de l'eau perdait le décor). Chaque fois, la correction a été vérifiée
**contre l'original** : une greffe sur des instantanés réels où l'ancien C échoue et le nouveau est identique. Le
portage trouve le symptôme ; l'original reste le juge.

## Deux garde-fous pour la suite

Le portage natif (partie IV) a dû modifier `src/` pour le 64 bits : élargir des champs, remplacer des tailles
écrites en dur. Comment savoir qu'une de ces retouches ne change pas le comportement de référence ? Par
**`tools/native/asmdiff.py`** : après chaque passe de portage, on recompile tout `src/` pour PowerPC et on compare
l'assembleur, fonction par fonction, à celui d'avant. Une passe de portage réussie laisse l'assembleur PowerPC
**identique**. Le journal du projet le répète à chaque correction native : « assembleur PowerPC inchangé ».

L'autre garde-fou, `tools/check64.py`, compile `src/` pour x86-64 et ARM64 et dresse la liste des problèmes
64 bits (conversions entre pointeurs et entiers, troncatures) ; il compile aussi pour i386 pour vérifier que
toutes les assertions de disposition tiennent. Un problème nouveau est un échec.

## Où en est-on

À la date de ce brouillon, la suite complète donne **2 929 fonctions d'origine identiques au bit près**, et
3 en échec, toutes expliquées :

- une fonction qui lit de la mémoire non initialisée **dans l'original** (le résultat dépend de ce que le banc
  a tiré) ;
- une fonction dont le registre de retour est laissé indéfini par une racine carrée de la bibliothèque, et
  transmis tel quel par l'appelant ;
- une limite du banc : CodeWarrior passe un vecteur de 16 octets par valeur dans quatre registres, alors que la
  construction clang du banc passe un pointeur vers une copie.

## Ce qu'il faut retenir

- Le banc exécute l'original et le C dans le même processeur émulé, sur les mêmes entrées, et compare au bit près.
- Les fonctions pas encore écrites sont appelées dans l'original, ce qui permet d'avancer dans n'importe quel ordre.
- Les entrées aléatoires laissent passer les conditions inversées sur des valeurs rares ; les instantanés pris en
  jeu, puis la greffe sur état réel, les attrapent.
- Les bugs de l'original sont reproduits et recensés ; un bug se prouve dans l'assembleur.
- Le portage trouve des symptômes que les bancs ne voient pas ; chaque correction se vérifie encore contre
  l'original, et laisse l'assembleur PowerPC des autres fonctions inchangé.
