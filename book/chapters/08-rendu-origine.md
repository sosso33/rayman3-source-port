<h1 class="part" id="partie-iii">Partie III — Images, sons et films</h1>

# 8. L'image d'origine : du GLI à Direct3D 8

## Trois étages

Le moteur ne parle jamais directement à la carte graphique. Entre ses objets et les pixels, il y a trois étages :

```text
  objets du monde (super-objets, géométrie, matériaux, lumières)
        |
        v
  GLI   le pilote d'affichage du moteur : visibilité, éclairage, matériaux, textures, effets
  GLD   les périphériques et les fenêtres de rendu (« viewports »)
        |
        v
  Direct3D 8, pipeline fixe     (sur PC : le vrai ; sur Mac : IndirectX, qui le traduit en OpenGL fixe)
```

Le code `GLI` qu'on a réécrit est celui de la version DirectX 8 du pilote. Sur Mac, il appelle les tables de
méthodes de Direct3D exactement comme sur PC ; c'est IndirectX, en dessous, qui traduit vers OpenGL. Le projet en a
tiré une règle de fidélité, écrite dans `docs/shaders_hd.md` : **la référence est Direct3D 8 en pipeline fixe**,
pas les versions Xbox ou HD du jeu, qui avaient leurs propres nuanceurs.

> **Depuis OpenGL :** si vous avez connu OpenGL avant les nuanceurs, vous connaissez ce monde : `glLight`,
> `glMaterial`, `glFog`, et des étages de texture combinés par `glTexEnv`. Direct3D 8 en pipeline fixe, c'est la
> même chose avec d'autres noms : des *render states*, des *texture stage states*, une structure de lumière et une
> de matériau. Aucun nuanceur n'est écrit par le jeu.

## Ce que le jeu demande vraiment

Avant d'écrire le rendu du portage, le projet a fait un **relevé** : il a fait tourner le jeu natif sur le menu
pendant 600 images avec une émulation de Direct3D qui compte tout, puis sur onze niveaux. Le résultat est
rassurant par sa sobriété.

- **Les dessins** : presque uniquement des primitives indexées, en listes et en bandes de triangles ; quelques
  dessins depuis la mémoire pour la 2D.
- **Les formats de sommets** : un format 2D déjà transformé (position à l'écran, couleur, une coordonnée de
  texture : environ deux cents dessins par image dans le menu), quelques formats 3D, un format sans couleur pour les
  volumes d'ombre, et une déclaration à deux flux (position, normale et trois jeux de coordonnées dans l'un, la
  couleur dans l'autre).
- **Les textures** : 24 et 32 bits, de 128 à 512 points de côté, avec plusieurs niveaux de réduction (mipmaps).
- **Les fusions** : opaque, transparence classique, multiplication par la couleur de destination, addition.
- **La profondeur** : « inférieur ou égal », « égal » et « toujours ».
- **Le gabarit** (*stencil*) : incrément et décrément, pour les ombres.
- **Les étages de texture** : au plus quelques opérations, toujours les mêmes. Le code du jeu ne pose que des
  constantes, `DISABLE`, `SELECTARG1` et `SELECTARG2`, `MODULATE`, `MODULATE2X`, `ADD` et `BLENDCURRENTALPHA`.
  Les opérations plus exotiques de Direct3D 8 (placage de relief, prémodulation) ne sont **jamais** demandées.
- **Le brouillard** : linéaire, calculé par sommet.
- **L'éclairage** : peu de lumières (une seule, directionnelle, dans le menu), jamais plus de huit à la fois.

Ce relevé a fixé le cahier des charges du rendu du portage (chapitre 9) : on n'émule pas tout Direct3D 8, on émule
**ce que ce jeu en utilise**, et on sait le prouver.

## La lumière : surtout précalculée

Le décor de Rayman 3 est éclairé **à l'avance**. Chaque sommet porte une couleur calculée hors du jeu (le code
l'appelle « RLI » ; le module `ISI` les gère, une table par niveau de détail), et une partie du décor reçoit en plus
une **carte d'éclairage** (*lightmap*), appliquée sur le deuxième étage de texture avec l'opération `MODULATE2X`.
Le moteur contient même, dans le module `RAY`, le calcul de cette radiosité précalculée ; les captures en jeu ne
l'ont jamais vu appelé.

Les lumières dynamiques s'ajoutent par-dessus, et la façon dont le GLI règle Direct3D dépend de l'objet :

| Cas | D'où vient la couleur | Les lumières |
|---|---|---|
| décor avec couleurs précalculées | diffuse et ambiante = couleur des sommets | diffuse divisée par deux |
| objet sans couleurs précalculées | tout vient du matériau | diffuse divisée par deux |
| personnage | comme un objet sans couleurs précalculées | divisée par deux, lumières ponctuelles ignorées |
| sprite du monde | éclairage coupé | — |

Pourquoi diviser les lumières par deux ? Parce que l'image finale passe par un `MODULATE2X`, qui multiplie par
deux. L'étude des nuanceurs de la version Xbox et HD a montré que ces versions font la même chose autrement : **les
deux familles partagent la même échelle de couleurs**. Pour un objet sans couleurs précalculées, la formule de
Direct3D et celle de la Xbox sont même identiques terme à terme.

Un détail du GLI a beaucoup compté pour le portage. Quand un objet est agrandi, ses normales (transformées comme le
fait Direct3D, par l'inverse transposée de la matrice) raccourcissent, et l'éclairage baisse. Le GLI compense : il
**multiplie la couleur des lumières par l'échelle maximale** de la matrice de l'objet. Le chapitre suivant raconte
ce qui arrive quand on oublie l'inverse transposée et qu'on garde la compensation.

## Le brouillard

Le brouillard est **linéaire, par sommet**. Le début du brouillard est extrapolé pour que la densité soit nulle à
la caméra, et la couleur du brouillard est **réduite de moitié pour les personnages**. Ces deux comportements
paraissent arbitraires ; ce sont ceux de l'original, et le portage les garde.

## Plusieurs passes sur la même géométrie

Certaines surfaces sont dessinées **plusieurs fois** : une passe pour la texture, une autre pour l'étage suivant,
une pour la carte d'éclairage, parfois un second maillage, chaque fois avec une profondeur « inférieure ou égale » ou
« égale ». La technique suppose que chaque passe produise **exactement** la même profondeur pour le même sommet.
C'était vrai pour le pipeline fixe de 2003 ; ce ne l'est pas forcément pour un compilateur de nuanceurs de 2026
(chapitre 9).

## Les miroirs et l'eau

Les plateaux d'Intro_15 sont entourés d'une eau qui reflète le ciel. Cette eau est un **miroir** : quand une
surface de ce genre est visible, le moteur calcule une caméra symétrique par rapport à son plan, et envoie la scène
une seconde fois, vue de cette caméra.

Deux tests décident de ce qui entre dans le reflet. D'abord, le moteur projette la boîte englobante du miroir à
l'écran, et ne dessine le reflet que si cette boîte n'est pas vide. Ensuite, chaque module d'un objet porte un
masque de modes de dessin ; selon un bit du masque de la vue, le moteur retient l'un ou l'autre de deux modes, et le
reflet est envoyé avec ce bit retiré. Deux erreurs de décompilation, une dans chaque test,
ont fait de l'eau d'Intro_15 une flaque noire, puis une eau violet sombre qui ne reflétait que les particules ;
l'une d'elles faisait aussi clignoter des surfaces en double sur les piliers de la porte. Les deux ont été
corrigées, et vérifiées contre l'original sur les cinq fonctions qui font ce test de masque.

## Les ombres

Les ombres des personnages sont de la **géométrie** : le module `SHW` dessine sous les personnages des objets
d'ombre, et le jeu utilise aussi des **volumes d'ombre** marqués dans le gabarit (incrément, décrément), avec leurs
propres tampons de sommets. Rien n'est calculé par une carte d'ombre, contrairement à la version HD, qui ajoute des
ombres dynamiques en cascade (chapitre 13).

## Les effets d'eau et de chaleur, et les capacités d'IndirectX

Le pilote contient deux effets plus ambitieux : `WAT`, une texture de vagues animée pour l'eau, et `HEA`, une
déformation de l'image par la chaleur. Ils demandent à Direct3D des opérations de texture particulières, et le jeu
interroge d'abord les **capacités** du périphérique. Sur Mac, IndirectX ne les annonce pas toutes : les instantanés
de l'original montrent que les deux effets sont **désactivés** dans la version Mac, et que les ronds dans l'eau et
les reflets de lumière n'y apparaissent pas.

Le portage reproduit les capacités d'IndirectX, pour rester fidèle au Mac. Une variable (`R3_CAPS_PC=1`) donne au
jeu les capacités d'un PC, ce qui rallume ces effets.

## Ce qu'IndirectX a laissé dans le code

Le GLI de la version Mac appelle Direct3D 8 **tel qu'IndirectX le traduisait**, avec deux écarts qu'un vrai
Direct3D ne reproduirait pas, et que `docs/bugs_originaux.md` recense :

- un dessin depuis la mémoire avec un **pas de 0** entre les sommets : IndirectX prend la taille du format de
  sommets courant, alors que Direct3D répéterait le premier sommet (et le quad de copie serait invisible) ;
- les images de 32 bits passées à la fonction qui remplit une surface sont rangées **en mots du PowerPC** (octets
  A, R, G, B), alors que Direct3D attend des mots petit-boutistes.

Les images de 24 bits ont leur propre piège. Le chargeur d'images GF du Mac range les plans du fichier à rebours
dans chaque point, et IndirectX lisait le résultat comme un mot gros-boutiste. Le portage l'avait d'abord ignoré :
dans les premières parties jouées, la forêt était bleutée et les lums rouges étaient bleus, parce que le rouge et
le bleu étaient échangés dans la plupart des textures du décor et des personnages. Le logo d'Ubisoft et les
vignettes de chargement, eux, viraient au jaune, pour une raison voisine.

> **Depuis Vulkan :** ce sont exactement les problèmes de formats que vous rencontrez en écrivant un chargeur de
> textures : `B8G8R8A8` contre `R8G8B8A8`, mots contre octets. Ici, la difficulté est qu'il faut reproduire non pas
> le format du fichier, mais la façon dont une couche de traduction de 2003 l'interprétait.

## Et la 2D

Les menus, les textes, les barres de vie, les sprites et les effets à l'écran passent par le même pilote, avec des
sommets déjà transformés en coordonnées d'écran. Le générateur de sprites est une fonction impressionnante : elle
réserve plus de 400 Ko de variables locales sur la pile, ce qui a imposé au portage une pile minimale de 8 Mo pour
tous ses fils (chapitre 12).

## Ce qu'il faut retenir

- Le GLI programme Direct3D 8 en pipeline fixe ; c'est la référence de fidélité, même sur Mac.
- Le jeu n'utilise qu'une petite partie de Direct3D 8, et un relevé permet de le prouver.
- Le décor est éclairé à l'avance (couleurs par sommet, cartes d'éclairage) ; les lumières dynamiques sont
  divisées par deux puis doublées par `MODULATE2X`.
- Miroirs, passes multiples et volumes d'ombre reposent sur la profondeur et le gabarit, et demandent une
  profondeur exactement reproductible.
- La version Mac a ses particularités (capacités d'IndirectX, ordre des octets des images), et le portage les garde.
