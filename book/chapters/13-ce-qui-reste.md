# 13. Ce qui reste ouvert

Un livre sur un projet en cours finit forcément sur une liste. Celle-ci reprend ce que les documents de `docs/`
disent eux-mêmes ne pas savoir, ou ne pas avoir vérifié ; elle ne leur ajoute rien. Elle est rangée par
nature : ce qu'il faut confirmer en jouant, ce qui n'est pas compris, ce qui n'est pas fait, et ce qui viendra
après la stabilité.

## À confirmer en jouant

Le portage a été corrigé en jouant les premiers niveaux. Plusieurs corrections ont été vérifiées contre l'original
sur des instantanés, mais leur effet en jeu reste à observer sur la durée, et `docs/portage_natif.md` les marque
« à confirmer en jouant » :

- l'accroche aux rebords, depuis la correction de l'opérateur d'affectation de l'IA ;
- le compteur de score à chiffres et l'écran de score de fin de niveau ;
- un lum manqué au premier passage de Murfy, qui devrait se reprendre au suivant ;
- la fin d'Intro_10, qui demande de piloter Murfy au bon embranchement de son graphe ;
- les bandes noires et le compteur pendant une cinématique d'Intro_15, signalés une fois, non reproduits depuis ;
- des voix de cinématique trop faibles au loin, signalées une fois, non reproduites ;
- le reflet de l'eau d'Intro_15, limité aux objets marqués pour lui : est-ce aussi le cas dans l'original ?
- la mise en pause du thème musical au passage au menu, à comparer à l'original.

Plus largement, le test des dix niveaux de la suite du jeu laisse Rayman immobile. Les ennemis, les mécanismes et
les cinématiques de la plus grande partie du jeu n'ont pas encore été joués dans le portage.

## Ce qui n'est pas compris

**Dans le code.** Le signe du type `char` sous CodeWarrior, pour les cas que le banc ne couvre pas. Les écarts au
dernier bit entre la bibliothèque mathématique de l'hôte et celle de CodeWarrior (une centaine d'appels à `sin`,
`cos`, `atan2`, `pow`…) : le `README.md` note dès le 4 décembre qu'il faudra décider de la bibliothèque
mathématique pour rester exact d'une plate-forme à l'autre.

**Dans les données.** Le rôle exact de plusieurs champs des banques de sons (des drapeaux, des réels de valeur fixe) ;
la destination de l'aléa des événements sonores (hauteur, volume, ou les deux) ; le déroulé du code-octet des thèmes
à plusieurs parties ; l'ordre gauche-droite de la stéréo sur Mac ; les noms de banques passés par deux procédures
de l'IA. Dans les sauvegardes, les bits qui décrivent les pouvoirs et les événements vus, et la frontière exacte
entre les environnements, déduite d'une table mais non lue dans le code.

**Dans usnd.** La condition exacte de libération d'un sémaphore de sons, et si un nouveau son coupe le précédent
sur un même canal : deux fonctions d'usnd qui n'ont pas été lues en entier.

**Dans le portage Mac.** Le rôle du booléen que reçoit la fonction de lecture des films, qui vit dans la
bibliothèque de Zonic, hors de l'exécutable.

## Ce qui n'est pas fait

**Le chargeur.** Une seule zone de transition à la fois ; la restauration des pointeurs externes se fait sans le test
de plage du déchargement d'origine ; les tailles de la table des types sont reprises du Mac pour les données PC.

**Les données PC.** Les deux archives de textures par CD sont à réunir ; un fichier de carte d'éclairage n'a pas été
trouvé dans l'arborescence PC ; l'ordre des octets des images source sur données PC est à vérifier.

**La mémoire.** Le gros bloc « binaire » de l'original sert peut-être moins avec le chargeur natif : à mesurer avant
d'y toucher. Le surcoût des données en 64 bits n'a pas été mesuré. Le pic de mémoire du pilote Metal à chaque
chargement est inexpliqué.

**Le rendu.** Ne pas écrire la profondeur en mémoire en fin de passe, pour économiser de la bande passante, demande
de savoir si la passe est la dernière de l'image sur sa cible. Pour les machines modestes : rendu interne à
résolution réduite, textures compressées.

**Deux globales pour une adresse** restent en double : celles des micros. Une fonction qui changerait le personnage
d'un micro déréférencerait un pointeur nul.

**Les vidéos.** Vérifier sur le disque d'origine les fichiers mp3 abîmés de la copie utilisée ; construire FFmpeg
sous LGPL pour une distribution.

**Les plates-formes.** La couche système n'a qu'un dorsal POSIX ; Windows et les consoles dont les fils passent par
une API propriétaire sont annoncés dans son en-tête, pas écrits. Le rendu n'a qu'un dorsal réel, Vulkan, éprouvé sous
MoltenVK.

## Après la stabilité : rester fidèle, puis offrir plus

Le code de référence restera fidèle à l'original, bugs compris. Les améliorations se feront **à côté**, derrière des
options, et `docs/bugs_originaux.md` est écrit pour cela : il dit, pour chaque erreur de l'original, ce qui était sans
doute voulu, et rappelle que certaines erreurs sont compensées ailleurs.

Les versions HD de 2012 (PS3 et Xbox 360) ont été étudiées en lecture seule, et rien d'Ubisoft n'entre dans le dépôt :
les documents décrivent en leurs propres mots les formules et l'organisation des données.

- **L'image.** `docs/shaders_hd.md` liste ce qu'un mode « remaster » demanderait au rendu Vulkan : une cible
  intermédiaire où la profondeur se lit, un anticrénelage (SMAA, FXAA ou MSAA, à la place du MLAA des consoles), des
  ombres dynamiques en cascade pour les personnages, le halo lumineux, des particules douces, des corrections d'image,
  le filtrage anisotrope, une résolution interne libre.
- **Les textures et les films.** Les textures HD sont les mêmes sur PS3 et Xbox 360, et les films HD sont en
  1280 × 720.
- **Le son.** Les échantillons HD, de meilleure définition, en option et par substitution (chapitre 10).
- **Les noms.** Les niveaux HD gardent les noms des modèles, des comportements et des états ; reportés sur les
  données Mac, ils servent déjà aux traces de mise au point (chapitre 6).

## Les documents ne disent pas encore tout d'une seule voix

En rassemblant ce livre, quelques points sont apparus où deux sources du projet ne s'accordent pas, ou où un en-tête a
vieilli plus vite que la documentation. Ils sont signalés ici pour être tranchés dans `docs/`, qui fait foi :

- l'ordre des points des images de 24 bits : `docs/bugs_originaux.md` (section sur IndirectX) les dit « en B, G, R »,
  alors que `docs/portage_natif.md` et la correction du 10 décembre établissent qu'IndirectX les lisait comme un mot
  gros-boutiste, rouge et bleu échangés si on les traite comme le reste ;
- le nombre de programmes de thème : 803 thèmes de niveau dans `docs/son_banques.md`, 799 programmes dans le passage
  de `docs/portage_natif.md` sur la musique d'Intro_20 ;
- le premier mot de l'en-tête d'un niveau : « lien avec la somme de contrôle du fixe, à établir » dans
  `docs/donnees_jeu.md`, alors que `docs/bugs_originaux.md` le nomme et décrit sa valeur ;
- l'ouverture de `docs/portage_natif.md` (« aujourd'hui, `src/` ne compile pas en 64 bits ») date de l'inventaire du
  8 décembre, et précède tout ce que le même document raconte ensuite ;
- l'en-tête de `port/glue/d3d8.c` parle encore d'un dorsal de rendu « null aujourd'hui », et le schéma de
  `docs/son_usnd.md` d'un dorsal de son « null aujourd'hui » : les dorsaux Vulkan et SDL3 existent depuis.

## Le mot de la fin

On a commencé ce livre avec un exécutable de 2004 et une question : peut-on le réécrire sans rien perdre ? La réponse
du projet tient en une méthode plus qu'en un résultat. Lire l'assembleur, écrire du C qu'on peut lire, et ne jamais
croire ce C sur parole : le comparer à l'original, au bit près, d'abord sur des entrées tirées au hasard, puis sur des
états pris en jeu, puis sur des états construits, et enfin en jouant. Quand le C fait autre chose que l'original,
c'est le C qui a tort, même quand l'original a l'air d'avoir un bug ; et quand l'original a un bug, on le garde, et on
l'écrit.
