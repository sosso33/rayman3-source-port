# 9. L'image du portage : Direct3D 8 émulé, rendu par Vulkan

## Garder le code du jeu, remplacer ce qu'il y a dessous

Le code `GLI` du chapitre 8 est du code de référence : vérifié au banc, il appelle les tables de méthodes de
Direct3D 8 aux places exactes où l'original les appelait. Le portage ne le touche pas. Il lui donne un **faux
Direct3D 8**, et traduit ce qu'il reçoit vers une interface de rendu à lui, derrière laquelle un **dorsal** parle
à une vraie API graphique.

```text
  src/gli (code du jeu, inchangé)
      |  appels Direct3D 8 par les tables de méthodes
      v
  port/glue/d3d8.c          faux Direct3D 8 : ressources en mémoire, état du périphérique
      |  état compact + dessin
      v
  port/render/r3_render.h   interface de rendu du portage
      |
      +--> vulkan/   Vulkan 1.1 (MoltenVK sur macOS) : un uber-shader, un cache de pipelines
      +--> null/     ne dessine rien, compte les appels
```

**Le faux Direct3D** (`port/glue/d3d8.c`) garde les ressources (textures, surfaces, tampons de sommets et
d'index) en mémoire ordinaire : quand le jeu « verrouille » une texture, il reçoit un vrai pointeur et écrit
dedans. Il tient aussi l'état du périphérique : *render states*, états des étages de texture, matrices, lumières,
matériau. À chaque dessin, il construit un **état compact** et l'envoie, avec les sommets, à l'interface de rendu.
Les niveaux de texture modifiés sont convertis en `B8G8R8A8` et envoyés au premier dessin qui les utilise.

**L'interface de rendu** (`port/render/r3_render.h`) a été refondue le 10 décembre d'après le relevé du
chapitre 8. Elle garde les conventions de Direct3D, pour que la traduction reste mécanique : matrices en
« vecteur ligne », couleurs `0xAARRGGBB`, énumérations de Direct3D 8 avec leurs valeurs du SDK, centres des points
aux coordonnées entières. L'état compact tient en une structure : fusion, profondeur, faces cachées, gabarit, test
alpha, brouillard, éclairage, et quatre étages de texture avec leurs échantillonneurs.

> **Depuis OpenGL :** c'est la démarche des couches de traduction comme celles qui font tourner de vieux jeux
> Direct3D sur Vulkan : on n'a pas besoin de comprendre le jeu, seulement l'API qu'il appelle. La différence est
> qu'ici l'API à émuler est réduite à ce que le relevé a montré, ce qui rend le travail fini et vérifiable.

## Un uber-shader pour le pipeline fixe

Vulkan n'a pas de pipeline fixe. Le dorsal (`port/render/vulkan/`) l'émule avec **un seul couple de nuanceurs**,
`r3_fixed.vert` et `r3_fixed.frag`, qui reçoit pour chaque dessin un bloc de constantes décrivant l'état fixe :

- le nuanceur de sommets reproduit la transformation et la formule d'éclairage de Direct3D 8 : sources de la
  couleur du matériau, ambiante par lumière, portée, atténuation, cône des projecteurs, bornage, brouillard
  linéaire par sommet ou par table, coordonnées de texture générées (pour le chrome) ;
- le nuanceur de points exécute les étages de texture (`MODULATE`, `MODULATE2X` borné, `SELECTARG`, `ADD`…), le
  spéculaire, le brouillard et le test alpha.

Ce qui ne peut pas être une constante (fusion, profondeur, gabarit, faces, disposition des sommets, primitive)
choisit un **pipeline** Vulkan, gardé dans un cache par clé. Les sommets, les index et les blocs de constantes vont
dans des **tampons circulaires**, un jeu par image en vol (deux images en vol). Le jeu dessine dans un tampon
arrière hors écran, à sa résolution ; à la présentation, ce tampon est copié à l'échelle dans la chaîne d'échange.

Sans fenêtre, le dorsal dessine hors écran et peut écrire des captures PNG (`R3_RENDER_CAPTURE`), ce qui permet de
comparer automatiquement une image du portage à une capture de l'original. Le premier essai, sur le menu principal,
donnait un écart moyen de 2,6 sur 255 par rapport à l'image de l'original dans rppc ; 4,8 sur l'écran titre, dont le
fond 3D sortait alors un peu plus sombre que la référence.

## Trois écarts de fidélité, et leur leçon

### Les normales

Le premier écart sérieux a été trouvé **en lisant les nuanceurs de la version HD**, pas en jouant. Le nuanceur de
sommets transformait les normales par la matrice monde-vue. Direct3D 8, comme OpenGL fixe, les transforme par
l'**inverse transposée** de cette matrice, et le jeu coupe la renormalisation. Pour un objet agrandi d'un facteur s,
la normale d'origine a donc une longueur 1/s, et celle du portage s. Ajoutez la compensation du GLI, qui multiplie
les lumières par s (chapitre 8) : l'éclairage diffus du portage était faux d'un facteur **s²**. Un rocher agrandi
deux fois était éclairé quatre fois trop fort ; une lumière colorée y saturait au lieu de nuancer les couleurs
précalculées. C'était le premier suspect de la teinte bleutée des pierres d'Intro_10.

La correction calcule la matrice des normales sur le processeur, à chaque dessin, et la passe au nuanceur. Un
deuxième écart, plus petit, a suivi : un sommet sans normale doit avoir une normale **nulle** (seules l'ambiante et
l'émissive comptent), pas (0, 0, 1).

### Les passes multiples

Sur les piliers de la porte d'Intro_15, des triangles entiers basculaient d'une image à l'autre. Le jeu redessine
la même géométrie en plusieurs passes, avec une profondeur « inférieure ou égale » ou « égale » (chapitre 8). Sous
MoltenVK, le nuanceur de sommets, compilé séparément pour chaque pipeline avec des optimisations de calcul rapide,
ne produisait pas toujours **exactement** la même profondeur d'une passe à l'autre. Un seul mot a suffi :
`invariant gl_Position`, qui oblige le compilateur à calculer la position de la même façon dans tous les
nuanceurs. De fines stries restent là où les données ont des faces presque coplanaires distinctes.

> **Depuis Vulkan :** `invariant` est un qualificatif qu'on oublie volontiers, parce qu'il ne sert qu'aux
> techniques à plusieurs passes sur la même géométrie. Les moteurs de 2003 en vivaient ; dès qu'on les émule avec
> des pipelines distincts, il devient indispensable.

### L'orientation

Le passage des conventions de Direct3D à celles de Vulkan a été vérifié, orientation de la caméra comprise :
aucun retournement n'était nécessaire.

## La performance

### Mesurer

Le portage a un banc de performances à lui. `R3_RENDER_STATS=1` donne les images par seconde, le temps du
dorsal, et la **durée GPU** de chaque image, mesurée par deux horodatages Vulkan. Une variable (`R3_REFRESH_HZ`)
change la fréquence d'affichage annoncée au jeu, ce qui permet de lever ses propres limiteurs pour mesurer.

La première série de mesures, le 11 décembre, sur un MacBook Air M3 d'entrée de gamme, a donné un résultat net :
**la 4K tient 60 images par seconde**, de justesse dans le niveau le plus lourd quand la machine chauffe. Environ
380 dessins par image, 30 à 60 pipelines, une seule passe de rendu. Surtout, **tout le coût est au GPU**, et il suit
le nombre de pixels ; le processeur (le moteur et la traduction Direct3D) reste sous 1,3 ms par image.

### Le `discard`, sur un GPU à tuiles

Pourquoi le GPU peinait-il ? Parce que l'unique nuanceur de points contenait le **`discard` du test alpha**, pour
tous les dessins. Sur un GPU à tuiles (ceux d'Apple, et la plupart des GPU mobiles), un nuanceur qui peut rejeter un
point empêche l'élimination des surfaces cachées : chaque couche superposée est calculée en entier. Un essai sans
`discard` (faux, puisqu'il casse le test alpha) divisait le temps GPU par près de trois dans un niveau de forêt.

La première correction compile **deux variantes** du nuanceur de points depuis le même source, avec et sans
`discard`. La clé de pipeline prend la variante avec `discard` seulement quand le test alpha est actif avec une
fonction autre que « toujours » ; sinon le test ne rejette jamais rien, et l'image est inchangée **par
construction**. Le temps GPU du niveau de forêt en 4K a été divisé par deux.

### La spécialisation

La seconde correction est allée plus loin. Interpréter à chaque point les quatre étages de texture, d'après un bloc
de constantes, coûte cher : un essai avec un nuanceur réduit à « texture × couleur » (faux, lui aussi) montrait que
c'était l'essentiel du coût restant. Vulkan offre une solution propre : les **constantes de spécialisation**. Les
opérations et arguments des étages, le spéculaire et le brouillard deviennent des constantes fixées à la création
du pipeline, et entrent dans sa clé. Le compilateur ne garde que le chemin utile.

La vérification a suivi la méthode du projet : un essai temporaire décodait les constantes comme le nuanceur et
les comparait au bloc à chaque dessin, sur sept niveaux et le menu, sans un seul écart sur des centaines de milliers
de dessins ; puis des captures. Mesuré en 4K, en alternant les deux versions sur une machine chargée, le temps GPU
du niveau de forêt passe de 14 à 2,1 ms. Le nombre de pipelines augmente (de 44 à 65 dans ce niveau), mais leur
temps de création total ne change pas : un nuanceur spécialisé se compile plus vite.

> **Depuis Unity :** c'est le principe des variantes de nuanceurs et des mots-clés (`multi_compile`) : un source
> unique, compilé en autant de versions que de combinaisons utilisées. Vulkan le fait sans préprocesseur, à la
> création du pipeline, et seulement pour les combinaisons que le jeu demande vraiment.

### L'effacement

Dernier gain, plus modeste : le jeu efface sa cible une fois par image. MoltenVK traduit l'effacement explicite par
un dessin plein écran ; le dorsal reconnaît un effacement de toute la cible avant tout dessin, et le fait faire à
l'ouverture de la passe de rendu (`loadOp` à CLEAR). L'étape suivante, ne pas écrire la profondeur en mémoire à la
fin de la passe, n'est **pas** faite, et `docs/portage_natif.md` dit pourquoi : la passe ne sait pas, à son
ouverture, si elle sera la dernière de l'image sur cette cible (un miroir ou une cible de rendu texture peuvent
la couper et la rouvrir).

## La mémoire

Au départ, le portage occupait environ 450 Mo dans un niveau de forêt, pour un jeu conçu pour 128 à 256 Mo. La
répartition a désigné les coupables :

- les **tampons circulaires** du rendu, réservés d'avance à des tailles généreuses (176 Mo en tout), alors que le
  besoin mesuré au plus haut sur onze niveaux était bien moindre. Ils sont maintenant dimensionnés au besoin et
  **agrandis à la demande** ; auparavant, un tampon plein faisait perdre un dessin en silence ;
- les **tampons d'arguments Metal** de MoltenVK, désactivés au démarrage sur Apple : 45 Mo de moins, et un rendu un
  peu plus rapide ;
- les **copies des textures** dans le faux Direct3D, libérées dès que la texture est envoyée au GPU (le jeu réécrit
  toujours un niveau entier ; une relecture serait signalée, et n'a jamais été vue).

Résultat : environ 245 Mo dans le même niveau. Un pic interne au pilote Metal, à chaque chargement, reste
inexpliqué ; il est propre à macOS et sera à revoir sur un autre dorsal.

## La fenêtre et le plein écran

Le jeu rend toujours à **sa** résolution, celle choisie dans son menu. Le plein écran du portage est celui du
bureau, sans changement de mode de l'écran : l'image est mise à l'échelle à la présentation, proportions gardées,
avec des bandes noires. La couche hôte tient une « taille logique » que voit le jeu, et convertit la souris. Une
fenêtre plus grande que l'écran (une résolution en pixels d'écran Retina, par exemple) est réduite au lieu d'être
coupée.

## Ce qu'il faut retenir

- Le code de rendu du jeu reste intact ; un faux Direct3D 8 le traduit vers une interface de rendu à lui.
- Un uber-shader émule le pipeline fixe ; les états non programmables choisissent un pipeline gardé en cache.
- La fidélité se joue sur des détails : l'inverse transposée des normales, `invariant gl_Position`.
- Sur un GPU à tuiles, le `discard` et l'interprétation des étages coûtent le plus ; deux variantes, puis la
  spécialisation, divisent le temps GPU sans changer l'image.
- La mémoire se mesure et se répartit avant de s'optimiser.
