# 5. Les données et leur chargement

## Un niveau est un vidage de mémoire

La plupart des moteurs modernes chargent un niveau en **désérialisant** : ils lisent un fichier, créent des
objets, les relient. Le moteur de Rayman 3 fait presque l'inverse. Un niveau, sur le disque, est une **image de
la mémoire du moteur** telle qu'elle était dans l'outil qui a fabriqué le niveau : les structures du monde, à
leur place, avec leurs pointeurs. Le chargeur lit ce bloc d'un coup, corrige les pointeurs, et le jeu s'en sert
**sur place**.

C'est rapide et simple, à une condition : que la machine qui lit ait la même idée de la taille d'un pointeur,
de l'ordre des octets et de la disposition des structures que celle qui a écrit. C'était vrai pour le PC de
2003. Ce n'est plus vrai pour un Mac de 2026 en 64 bits, et c'est ce qui fait de ce chapitre le plus long chantier
du portage.

> **Depuis Unity :** imaginez qu'au lieu de lire une scène sérialisée, Unity copie en mémoire un instantané
> binaire de tous ses objets C++ et se contente de recoller les adresses. C'est ce que fait ce moteur : le chargement
> lui-même se réduit à une lecture et à une correction d'adresses.

## Les zones : fixe, niveau, transition

Les données se répartissent en **zones**, chacune faite de deux fichiers :

- le **fixe** (`fix.lvl`, `fix.ptr`) : tout ce qui sert dans tous les niveaux. Rayman lui-même, ses
  comportements, la caméra, les menus, les polices, les entrées. Il est chargé une fois ;
- un **niveau** (`<niveau>.lvl`, `.ptr`) : le décor, les personnages, les scripts propres au niveau ;
- une **zone de transition** (`transit.lvl`, `.ptr`) : ce qui passe d'un niveau au suivant.

Dans les fichiers `.ptr`, les zones sont numérotées : 0 pour le fixe, 1 pour le niveau, 2 et 3 pour la
transition.

### Le .lvl et le .ptr

Le `.lvl` commence par le nombre de pointeurs « externes » (ceux qui désignent une autre zone), puis vient la
zone elle-même, lue d'un bloc. Le `.ptr` dit **où sont les pointeurs** : un nombre N, puis N entrées de 8 octets
(la zone visée, et le décalage du mot à corriger dans la zone chargée), puis des entrées de 16 octets pour les
pointeurs externes. Corriger un pointeur, c'est lui ajouter l'adresse de début de la zone qu'il vise : c'est un
**relogement**, comme celui d'un éditeur de liens.

```text
  fix.lvl  (vidage de la mémoire)            fix.ptr  (où sont les pointeurs)
  +----------------------------------+        N
  | ... 0x00001A40 ...  0x0003F210 ..|        (zone 0, décalage 0x0124)
  +----------------------------------+        (zone 1, décalage 0x0130)
        ^ décalage 0x0124                     ...
        valeur lue : 0x00001A40 = un décalage dans la zone 0
        valeur corrigée : début de la zone 0 + 0x00001A40
```

Le chargeur de l'original (`MNC_fn_pcLoadAreaWithAllocator`) ne fait que cela. Il ne retourne aucun octet,
même sur Mac : les données Mac ont été écrites directement en gros-boutiste.

### Le répertoire lu au curseur

Une fois la zone relogée, il faut savoir où sont les choses. Les fonctions `PLD_fn_vLoadFix` et
`PLD_fn_vLoadLevel` lisent un petit **répertoire** au début de la zone, avec un curseur qui avance mot par mot :
un pointeur vers la liste des textures, un autre vers les familles d'objets, une table de tailles, l'en-tête du
niveau, un chemin de vignette… Ce répertoire est minuscule : un peu plus de 20 Ko pour le fixe (0,5 % de la
zone), moins de 10 Ko pour un niveau. Une poignée de structures sont **recopiées** de la zone vers des globales
(les entrées du joueur, les polices, les tables de nombres aléatoires, la liste des vidéos…), moins de 25 Ko par
zone en tout. **Tout le reste est utilisé en place** : 99,5 % du fixe, 99,9 % d'un niveau.

Le projet l'a vérifié de la manière la plus directe : il a relogé un `.lvl` comme le jeu, puis comparé le résultat
à la mémoire d'un instantané pris dans le jeu au même endroit. Les deux sont **identiques**, à l'exception des
mots que le jeu a écrits ensuite (0,3 à 0,6 % de la zone, surtout des liens de la hiérarchie). Les zones sont
littéralement l'état vivant du jeu.

### Ce qu'il y a dedans

Mesurées sans types, les zones ont une silhouette très particulière :

- les pointeurs n'occupent que 2 % des octets environ ;
- **84 à 88 % des octets** sont en longues plages sans aucun pointeur : sommets, index, normales, coordonnées de
  texture, clés d'animation, arbres de collision. C'est le « vrac » ;
- la partie dense en structures fait 12 à 16 % des octets, soit un demi-mégaoctet à un mégaoctet par zone.

Cette silhouette va décider de la stratégie du portage.

## L'ordre des octets, les deux versions

### Détecter

Les données Mac sont gros-boutistes, les données PC petit-boutistes. La détection est triviale et vérifiée sur
les 460 fichiers `.lvl` et `.ptr` des deux versions : on prend le premier mot non nul parmi les deux premiers du
fichier ; il est petit dans un seul des deux ordres, et c'est celui du fichier. Une signature fixe dans l'en-tête
des niveaux sert de contrôle supplémentaire.

### Retourner, mais pas à l'aveugle

On pourrait croire qu'il suffit de retourner chaque mot de 32 bits. C'est faux : environ **30 % des mots** ne sont
pas des mots de 32 bits. Ce sont des index sur 16 bits, des couleurs en octets, des chaînes. Retourner une liste
d'index 16 bits comme une liste de mots de 32 bits échange les index deux par deux. La conversion doit être
**guidée par les types**, ce que faisait déjà `CByteSwap::ApplyTemplate` pour les données petit-boutistes du Mac.

Le Mac lui-même ne retourne que les formats restés petit-boutistes sur les deux plates-formes : les archives
`.cnt`, les images GF, les banques de sons et les sauvegardes.

### Ce qui diffère vraiment entre Mac et PC

`docs/donnees_jeu.md` a établi qu'une seule différence de **disposition** sépare les niveaux Mac et PC : le chemin
de la vignette de chargement, dans l'en-tête de chaque niveau, fait 1 024 octets sur Mac et 260 sur PC. La table
des tailles de types compilée dans l'exécutable (`PLD_g_stBinaryInfo`) est la même dans les deux exécutables, et
des milliers de structures se suivent ensuite sans décalage. Tout le reste est du **contenu** refabriqué pour le
Mac : menus en plus haute résolution, géométries refaites, textures découpées autrement (deux archives sur Mac,
une par CD sur PC), réels qui diffèrent au dernier chiffre. Une conséquence pratique : on ne mélange jamais le fixe
d'une version avec les niveaux de l'autre.

Les données ont aussi leurs défauts. Chaque niveau Mac contient une somme de contrôle censée être celle du fixe :
elle ne l'est jamais, parce que les niveaux refaits pour le Mac n'ont pas été remis à jour. Le jeu affiche un
message et continue. Dans les données PC d'un niveau de la tour, une liste d'arêtes de collision est trop courte
et le jeu PC lit des réels comme des index ; les données Mac, refaites, sont correctes. Un chargeur natif des
données PC doit borner ces index.

### Les autres ressources

| Ressource | Mac et PC | Pour un lecteur portable |
|---|---|---|
| Archives `.cnt` | même format, petit-boutiste sur les deux | un seul lecteur |
| Textures | deux archives sur Mac ; une par CD sur PC, avec des doublons | ouvrir les deux et fusionner, noms sans casse |
| Images GF | même format | un seul décodeur |
| Sons | identiques octet pour octet | lire tel quel (chapitre 10) |
| Vidéos | QuickTime et MPEG-4 sur Mac, Bink sur PC | une couche vidéo (chapitre 11) |
| Textes | Windows-1252 dans le fixe, sur les deux | aucune conversion |

Les noms de fichiers diffèrent par la casse d'une version à l'autre : le portage ouvre tout sans tenir compte de
la casse.

## Le problème du 64 bits

Sur une machine 64 bits, un pointeur fait 8 octets. Toute structure qui contient un pointeur change donc de
taille et de disposition : ses champs ne sont plus aux décalages écrits dans le fichier. Le vidage de mémoire
32 bits n'est plus une image valide de la mémoire native. Le projet a écarté d'emblée l'idée de garder le
programme sous 4 Go pour faire tenir les pointeurs sur 32 bits ; la décision, écrite dans `docs/donnees_jeu.md`,
est de **traduire une fois, au chargement**, de la disposition du fichier vers la disposition native, en
retournant les octets dans la même passe.

L'étude du 9 décembre (`docs/portage_natif.md`) a pesé trois stratégies :

| | (a) Tout traduire | (b) Hybride | (c) Poignées de 32 bits |
|---|---|---|---|
| Principe | copie native de chaque instance, vrac compris | vrac laissé dans le tampon, structures à pointeurs recopiées en disposition native | zones dans une arène de moins de 4 Go, pointeurs remplacés par des décalages |
| Code du jeu | inchangé | inchangé | des milliers d'accès à revoir |
| Mémoire | zone copiée en entier | 12 à 16 % de plus | inchangée |
| Risque | vrac mal borné | pointeur oublié, mais détecté | énorme différence dans `src/` |

La recommandation est (b), et c'est ce qui a été construit.

![Deux façons de charger une zone.](figures/fig03-chargement.svg)
<p class="legende">Figure 5.1 — En haut, le chargement de l'original ; en bas, le chargeur natif hybride.</p>

## Le .ptr, oracle de complétude

Pour recopier une structure en disposition native, il faut connaître son type. Pour connaître son type, il faut
suivre les pointeurs depuis les racines (le répertoire lu au curseur), en sachant à chaque pas quel type désigne
chaque champ. C'est un **parcours typé** du graphe de la zone.

La difficulté est d'être complet. Et c'est là que le `.ptr` devient précieux : il liste **chaque** mot relogé de
la zone. Un parcours correct doit donc vérifier deux propriétés, sans exception :

- chaque mot du `.ptr` tombe dans un **champ pointeur** d'une instance typée ;
- chaque champ pointeur d'une instance typée vaut zéro, ou un mot du `.ptr`.

Une seule exception est connue : la valeur `0xcdcdcdcd`, de la mémoire non initialisée
vidée telle quelle, à traduire par un pointeur nul. Avec ce contrôle de forme, **aucun oubli ne passe inaperçu** :
une instance qui ne le respecte pas est rejetée, et un pointeur non réclamé reste compté.

> **Depuis Vulkan :** c'est le principe d'un validateur : un invariant simple, vérifiable mécaniquement, qui
> signale toute faute sans qu'on ait à deviner où elle est. Ici, l'invariant est fourni gratuitement par un
> fichier que les auteurs du jeu avaient écrit pour une tout autre raison.

### Ce qui bloquait

Le premier essai, avec les seules dispositions des en-têtes de `src/`, n'atteignait que 10 à 18 % des pointeurs.
Les obstacles, par ordre d'effet :

- les **poignées `void *`** : près de 400 des 1 338 champs pointeurs des en-têtes n'avaient pas de type ; le vrai
  type figurait en commentaire ou dans un transtypage. Vingt-cinq annotations faisaient déjà passer un niveau de
  16 à 45 % ;
- les **champs polymorphes**, qui demandent un discriminant : l'objet lié à un super-objet selon son type, les
  éléments géométriques selon leur type, les nœuds de l'IA selon leur type, les volumes englobants (sphère ou
  boîte) ;
- les **longueurs des tableaux**, absentes des types C. Les deviner par le nom est dangereux : une erreur de compte
  et une mauvaise annotation ont produit un jour 665 000 instances fausses, que le contrôle de forme a aussitôt
  signalées ;
- les **en-têtes partiels**, avec des champs inconnus qui portaient en fait des pointeurs.

### Le schéma, en trois vagues

Le schéma de types vit dans `tools/loader/schema/`, en Python. Chaque annotation y cite la fonction du jeu qui lit
le champ. `tools/loader/walk.py` l'applique à une zone et mesure ce qu'il atteint.

- **Vague 17** : le fixe passe à 100 % de ses 18 563 pointeurs ; les niveaux à 99,9 %.
- **Vague 18** : 175 zones (fixe, 61 niveaux, leurs transitions), 99,996 % des 1,8 million de pointeurs relogés,
  aucune instance rejetée. Un **traducteur de référence**, `tools/loader/translate.py`, produit l'image native et se
  vérifie lui-même : retraduite vers 32 bits gros-boutiste, elle redonne la zone d'origine.
- **Vague 19** : les données PC sont lues par le même schéma (une seule différence, le chemin de 1 024 ou
  260 octets), et le chargeur passe en C.

Le travail a aussi corrigé `src/` sans changer son assembleur PowerPC : des champs inconnus nommés, une structure
d'entrées du joueur plus longue que son en-tête (le fixe en recopiait 6 876 octets dans une globale qui n'en
faisait que 5 848, un débordement qui ne se voyait qu'en natif), des tampons de variables de l'IA réagencés.

## Le chargeur C

Le chargeur natif (`port/loader/`) n'utilise que la bibliothèque C standard. Il est **généré** en grande partie :
`tools/loader/gen_loader.py` compile le schéma et les deux dispositions (celle du fichier, et la native pour ARM64
ou x86-64) en tables de types et de champs, plus une vingtaine de règles écrites à la main pour les annotations qui
demandent un calcul (`r3_loader_rules.c`). Si une règle Python change, la génération s'arrête et nomme la règle C
à relire.

Son fonctionnement suit la stratégie (b) :

1. le **tampon** de la zone garde le décalage de chaque octet ; ses scalaires sont retournés selon leur type si
   l'ordre des octets du fichier n'est pas celui de l'hôte ;
2. chaque instance dont la disposition native diffère (toute structure qui porte un pointeur) est **recopiée**
   champ par champ dans une arène, et ses octets dans le tampon sont mis à zéro ;
3. une **table** « décalage du fichier → adresse native » recible tous les pointeurs relogés, y compris ceux qui
   visent l'intérieur d'une structure.

Il se vérifie à trois niveaux : son image est comparée **octet pour octet** à celle du traducteur Python sur les
62 zones Mac et les 62 zones PC (sous AddressSanitizer et UBSan) ; le traducteur Python a lui-même été comparé aux
instantanés de rppc ; et le jeu natif tourne dessus. Il charge le fixe en une cinquantaine de millisecondes, le
plus gros niveau, transition comprise, en moins de cent.

### Brancher le chargeur dans le jeu

À la vague 20, le chargeur a été branché dans le jeu natif, sous `R3_NATIVE`, sans changer l'assembleur PowerPC :
les lecteurs au curseur gardent un curseur qui est un décalage du fichier, mais lisent un pointeur par la table ;
les structures recopiées vers des globales le sont à leur taille native ; le chemin d'en-tête fait 1 024 ou 260
octets selon la version.

Restaient les retouches que le jeu fait **sur place** après le chargement, et qu'il faut refaire sur les
structures natives :

- les **événements sonores** : certains champs contiennent, dans le fichier, un identifiant de 32 bits que le jeu
  remplace sur place par l'adresse de l'événement, d'après des tables de décalages absentes du `.ptr`. En 64 bits,
  l'adresse ne tient plus dans le champ : il a fallu élargir ces champs (une union identifiant / adresse) et traduire
  les tables ;
- les **pointeurs externes** du niveau, écrits dans la transition et dans le fixe, et restaurés au déchargement ;
- les **variables de conception** de l'IA (chapitre 6), dont les décalages, lus dans le fichier, supposaient des
  pointeurs de 4 octets : leurs tampons sont réagencés variable par variable.

### Ce que le jeu a révélé

Le contrôle de forme garantit que chaque pointeur est trouvé. Il ne garantit pas que chaque octet du **vrac** soit
retourné selon le bon type. Plusieurs défauts ne sont apparus qu'en jouant, et tous ont la même allure :

- deux tableaux de l'arbre de collision (un tableau de 16 bits, une liste d'index compactés sur un ou deux octets)
  n'avaient pas de longueur dans le schéma ; leurs octets étaient retournés par mots de 4 sur les données Mac.
  Effet : une lecture et une écriture hors d'un tableau dans la collision de la caméra, et un plantage quelques
  secondes après l'écran titre ;
- les tableaux de vecteurs des variables de l'IA étaient rangés un réel par mot de 8 octets, alors que le jeu lit
  trois réels contigus. Effet : chaque vecteur était lu (X, 0, Y), et des lums jaunes flottaient dans le ciel
  d'Intro_15.

Chaque fois, la correction est allée à la fois dans le schéma Python, dans le traducteur de référence et dans le
chargeur C, et la comparaison octet par octet a été refaite.

## Les sauvegardes : un autre format

Les sauvegardes (`.sav`) ne sont pas des vidages de mémoire. `docs/format_sauvegarde.md` décrit deux couches :

- une couche de **chiffrement et de compression** : une clé tirée au hasard à chaque écriture, tournée de quelques
  bits avant chaque octet et combinée par ou exclusif ; puis des paquets qui alternent des plages d'octets nuls et
  des plages d'octets écrits à l'envers. Avec la même clé, le même contenu redonne exactement le même fichier ;
- un **contenu** : un en-tête de 232 octets (nom du niveau de reprise, scores, environnement atteint), les options
  du jeu, puis une liste de champs déclarés.

Le portage Mac garde le format du PC, en petit-boutiste, à deux exceptions près (les vecteurs et les noms très
courts) qui n'affectent pas les sauvegardes réelles : elles ont les mêmes octets sur Mac et sur PC.
`tools/savetool.py` les lit, les réécrit à l'octet près, et a permis un essai parlant : une sauvegarde modifiée
pour reprendre au quatrième monde, que le jeu d'origine a listée, chargée, et lancée dans le bon niveau. Les bits
qui décrivent les pouvoirs et les événements déjà vus restent à identifier.

## Ce qu'il faut retenir

- Un niveau est un vidage de la mémoire du moteur ; le chargeur reloge les pointeurs et le jeu s'en sert en place.
- Les données Mac sont gros-boutistes, les PC petit-boutistes ; une seule différence de disposition les sépare.
- En 64 bits, toute structure à pointeurs change de forme : le portage traduit au chargement, structures recopiées
  et vrac laissé en place.
- Le `.ptr` liste chaque pointeur : il rend le typage vérifiable, et donc complet.
- Le vrac n'a pas d'oracle aussi fort ; ses erreurs de type se sont vues en jouant.
