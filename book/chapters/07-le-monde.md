# 7. Le monde, les personnages, la caméra

## Tout est un super-objet

Le monde de Rayman 3 est un **arbre**. Chaque nœud est un *super-objet* (`HIE_tdstSuperObject`), et un
super-objet ne fait presque rien par lui-même : il porte un **type** et un pointeur vers **l'objet lié** (un
personnage, un secteur, un objet géométrique…), il a un père, des frères et une liste de fils, une **matrice
locale** et une **matrice globale**, des volumes englobants (un pour l'affichage, un pour la collision), un masque
de modes de dessin et des drapeaux.

> **Depuis Unity :** un super-objet est très proche d'un `GameObject` avec son `Transform` : une position dans
> une hiérarchie, une matrice locale et une matrice monde, et un composant principal. La différence est qu'il n'a
> qu'un « composant » (l'objet lié, désigné par son type), et que ce composant, quand c'est un personnage, porte
> lui-même une douzaine de blocs.

Deux sous-arbres comptent plus que les autres. Le **monde dynamique** regroupe tout ce qui bouge : les
plates-formes en tête, puis les acteurs, dont les personnages et la caméra. Les **secteurs** découpent l'espace
statique du niveau. Le chapitre 4 a montré comment la trame parcourt le monde dynamique : les plates-formes
d'abord, puis le reste, en empilant les matrices le long de l'arbre.

## Les secteurs

Un niveau est découpé en **secteurs**. Chaque secteur sait quels personnages s'y trouvent, quelles lumières
statiques l'éclairent, quels secteurs voisins sont visibles depuis lui (ses « voisins graphiques »), avec quels
secteurs il est en interaction d'activité ou de son, à quelle distance s'arrête la vue (son plan lointain) et quel
type de caméra il préfère. Un secteur a aussi une **activité** : les personnages des secteurs inactifs ne sont pas
traités, et les objets temporaires qui s'y trouvent sont supprimés.

À chaque trame, chaque personnage teste s'il a changé de secteur. Quand le personnage principal change de
secteur, le moteur réinitialise les secteurs qui ne sont pas dans la liste d'activité du nouveau. L'affichage, de
son côté, part du secteur de la caméra et envoie ses voisins graphiques.

Ce découpage explique deux défauts du portage natif, tous deux venus de la même cause : une **vue partielle**
du secteur. Le code d'origine accédait souvent au secteur par des structures maison qui ne décrivaient que les
champs utiles, le reste étant rempli d'octets « inconnus ». En 32 bits, ces vues tombaient juste. En 64 bits, les
pointeurs du secteur grandissent, et une vue qui saute des octets inconnus lit au mauvais endroit :

- le **plan lointain** d'un secteur était lu dans la moitié basse d'un pointeur, ce qui donnait une distance
  d'environ −0,03 au lieu de 0 (« pas de limite »). Les secteurs voisins et leurs personnages, éliminés par le test
  de visibilité, n'apparaissaient qu'au dernier moment ;
- le **nombre de voisins graphiques** était lu dans la liste des lumières statiques : zéro voisin. Or Murfy, quand
  il vole, attrape les lums (les objets que le joueur ramasse) en cherchant « le personnage le plus proche »
  dans son secteur **et ses voisins**. Ne regardant plus que son propre secteur, il manquait la plupart des lums
  rangés dans un secteur voisin.

Dans les deux cas, la correction a remplacé la vue partielle par la vraie structure, avec une assertion statique,
sans changer l'assembleur PowerPC. Le projet en a tiré une règle : une seule définition par structure, et des vues
partielles remplacées une à une par des champs typés.

## Les personnages : un objet moteur et ses blocs

Un personnage est un **objet moteur** (`tdstEngineObject`), découpé en blocs que chaque module lit à sa façon :

| Bloc | Contenu |
|---|---|
| jeu standard | famille, modèle, identité, bits de personnalisation et drapeaux (gelé, sans mécanique, détruit en fin d'action…) |
| données 3D | état courant, famille, tables d'objets, canaux, animations |
| dynamique | la mécanique : vitesses, forces, carte d'identité mécanique, compte rendu de collision |
| cerveau | l'esprit de l'IA (chapitre 6) |
| informations de caméra | paramètres et données de travail, pour un personnage qui est une caméra |
| ensemble de collision | les zones de détection et leurs listes d'activation |
| chemin, lumière, son, micro, secteur | les points de passage suivis, la lumière portée, les sons attachés, l'auditeur, le secteur courant |

### Familles, états, animations

Les personnages d'une même **famille** partagent leurs **états**. Un état désigne une **animation**, et des
transitions vers d'autres états. Une animation agit sur des **canaux** (à peu près les os d'un squelette), et à
chaque image, une **table d'objets** dit quel objet géométrique afficher sur chaque canal. Le module `PLA` lit
l'animation, interpole entre les clés, gère les animations secondaires ; `MOR` fait le morphing d'un objet vers
un autre. Les animations peuvent porter des **événements** : un son à jouer, un « événement utilisateur » que l'IA
lit (c'est ainsi que les cagoulards savent quand tirer), un repère de cinématique.

### Les objets « always »

Certains objets n'existent pas au chargement : un projectile, les poings que lance Rayman. Le moteur les crée en
cours de jeu à partir d'un modèle, dans une réserve d'objets dits « always ». À la création, il recopie des blocs
du modèle. C'est là qu'une copie de 68 octets, écrite en dur, s'est révélée fausse en natif : elle s'arrêtait au
milieu des pointeurs de l'ensemble de collision. Le premier poing lancé après le chargement touchait le décor, les
suivants le traversaient, jusqu'à 18 mètres au-delà des vitraux de la tour d'Intro_17. La copie utilise maintenant
la vraie taille de la structure, et trois autres copies du même genre ont été corrigées dans la foulée.

## La mécanique

La **mécanique** d'un personnage est choisie par sa **carte d'identité** mécanique : un type, qui désigne une
fonction de dynamique dans une table, et des paramètres. Chaque trame, la fonction reçoit la dynamique du
personnage et le temps utile écoulé, en secondes. Le module `MEC` y gère les obstacles : le sol, les murs, les
plafonds, les falaises, l'escalade, la nage.

Un exemple chiffré, parce qu'il montre ce qu'on attend d'un moteur fidèle. Quand Rayman plane (son vol
« hélicoptère »), la gravité est nulle et la vitesse verticale est ramenée à chaque pas vers −4 m/s, avec une
décroissance géométrique de l'écart (le facteur, 0,95, vient du fixe). Dans le portage, Rayman retombait à peine :
−0,20 m/s à 60 images par seconde. Le champ « vitesse » que lit l'IA était pris dans la dynamique à un décalage
32 bits, et en natif, un pointeur placé avant le décalait de 4 octets : la composante verticale lue était la
vitesse horizontale. Après correction, la vitesse mesurée converge vers −4,0 m/s, comme dans l'original.

## Les collisions

La géométrie statique d'un niveau est rangée dans un **octree** : un arbre qui découpe l'espace en cubes, chaque
feuille listant les faces qu'elle contient, avec des index compactés sur un ou deux octets. Les personnages
testent leurs **sphères** contre les faces et les arêtes. Les obstacles rencontrés pendant une trame sont rangés
dans une table statique d'au plus 75 éléments, partagée avec la collision de la caméra.

Autour de chaque personnage, l'**ensemble de collision** décrit des **zones** de détection, que le code range en
quatre sortes (ZDD, ZDE, ZDM et ZDR) et active ou désactive selon l'état. Un poing, par exemple, marque une de ses
zones comme désactivée à son retour ; c'était justement ce que la copie de 68 octets ne remettait pas à zéro.

Les surfaces ont un **matériau de jeu**, qui réunit un matériau de collision et un matériau sonore. Ce dernier
sert au son : c'est lui qui choisit le bruit des pas selon la surface touchée (chapitre 10).

## Les points de passage et les graphes

Les déplacements scénarisés suivent des **points de passage** reliés en **graphes**. Les cagoulards cherchent
leur chemin par un plus court chemin dans un graphe. Le vol de Murfy dans Intro_10 suit un graphe de 143 nœuds, et
ses répliques, les textes du tutoriel et la cinématique de fin sont déclenchés par les **types** des nœuds qu'il
traverse.

Là aussi, le natif a buté sur une vue : deux fonctions de l'IA lisaient leur premier argument comme une liste de
types, alors que c'est un graphe. En 32 bits, les décalages coïncidaient ; en 64 bits, le type de chaque point valait
toujours zéro. Plus de répliques, plus de textes, et la fin d'Intro_10 n'arrivait jamais.

## La caméra est un personnage

La caméra de Rayman 3 n'est pas un objet à part : c'est un **personnage** (`StdCamer`), avec une famille, une
IA et des comportements. Ses comportements portent des noms comme `CHR_Mario` ou `ODA_Mario` (la caméra qui suit
Rayman de derrière) et `ODA_Look` (celle de la touche d'observation). Le module `CAM` lui fournit
ce qu'aucun script ne sait faire seul : les contraintes d'angle, les vitesses, l'évitement des obstacles par la
caméra, et plusieurs modes de caméra « de tir ».

Au-dessus d'elle, dans chaque niveau, un personnage invisible, le **directeur** (`ODA_Director`), peut imposer
sa volonté : il force la caméra pendant certaines séquences, et tient le compteur des cinématiques en cours
(chapitre 6). Une **cinématique**, enfin, peut imposer directement une matrice à la caméra active ; une échelle
négative sur l'axe X de cette matrice demande une image en miroir. Le moteur garde même, dans ses touches de mise au
point, la possibilité de taper « reverse » au clavier pour inverser le miroir de toutes les caméras.

C'est cette chaîne qui a figé la caméra d'Intro_15 dans le portage : le directeur, trompé par une condition
inversée, ne sortait plus de sa règle d'effet et imposait sa caméra à chaque trame (chapitre 3). Pour suivre ce
genre de problème, le portage écrit, sur demande, une ligne à chaque changement de comportement de chaque acteur,
avec les drapeaux et les variables de la caméra (`R3_TRACE_CAM=1`).

## Les cinématiques

Une cinématique (module `CINE`) est un ensemble d'**acteurs animés**, avec des sons de début et de fin. Les
cinématiques d'ouverture d'Intro_15 s'enchaînent par séquences, lancées par des personnages lanceurs ; la
dernière n'a pas de canal de caméra, et c'est l'IA (le directeur et Murfy) qui tient la caméra pendant ce temps.
Les **voix** sont synchronisées aux lèvres par des **phonèmes** : le son de la réplique porte des repères, et le
moteur lit le dernier phonème rencontré pour choisir la bouche à afficher.

## Les effets

Les particules et les petits effets 2D passent par le module `AGO`, en trois générations visibles dans le code :
des fonctions de création par type de particule, un allocateur de blocs à poignées (`AGO2`), et des classes C++
(`AGO3`), une trentaine, chacune avec ses méthodes de traitement, d'affichage et de destruction. Les étincelles,
la fumée des poings, les cibles visées, l'affichage « +10 » et le compteur de score en font partie. Les effets de
surface (eau, feu, herbe) sont d'autres classes C++, réécrites en C avec leurs tables de méthodes.

Le portage a montré que ces classes avaient aussi leurs bugs d'origine. La fumée des poings range ses sprites
avec un indice pris modulo 64, alors qu'elle n'en a que 50 par côté : les derniers sortent de l'objet. En natif,
avec des objets disposés autrement, cette écriture écrasait la table de méthodes de l'objet voisin, et le jeu plantait. En natif, les indices tournent
modulo 50 ; le code de référence garde le modulo 64 (`docs/bugs_originaux.md`).

## Sauver et restaurer en cours de partie

Le module `SAI` sauve et restaure des valeurs du moteur à des moments précis : au chargement d'un niveau, à la
mort du joueur. Ses entrées
désignent n'importe quel champ et en copient un nombre d'octets bruts ; en 64 bits, la taille change quand le champ
visé est un pointeur, et le chargeur doit le savoir.

## Ce qu'il faut retenir

- Le monde est un arbre de super-objets ; le monde dynamique est parcouru à chaque trame, plates-formes d'abord.
- Les secteurs découpent l'espace, décident de ce qui est actif et de ce qui est visible.
- Un personnage est un objet moteur fait de blocs : jeu standard, 3D, dynamique, cerveau, collision, son…
- La caméra est un personnage avec une IA ; un directeur et les cinématiques peuvent l'imposer.
- Les vues partielles de structures, justes en 32 bits, ont été la première source d'erreurs du natif.
